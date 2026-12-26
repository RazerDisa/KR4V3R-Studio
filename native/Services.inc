studioSection(QStringLiteral("Локальные сервисы"));
auto *servicesStudio = new QGridLayout;
layoutStudio->addLayout(servicesStudio);
auto *updatePrefs = new QSettings(QCoreApplication::applicationDirPath()+"/../../config/studio-updates.ini", QSettings::IniFormat, body);
for (int i = 0; i < 2; ++i) {
    const auto moduleName = i ? QStringLiteral("donate") : QStringLiteral("panel");
    auto *toggle = new QPushButton(i ? QStringLiteral("Donate Goal") : QStringLiteral("Stream Panel"), body);
    auto *status = new QLabel(QStringLiteral("Запустить"), body);
    auto *automatic = new QCheckBox(QStringLiteral("Автообновление"),body);
    automatic->setChecked(updatePrefs->value(moduleName,true).toBool());
    automatic->setToolTip(QStringLiteral("При следующем запуске. Выключите для встроенной версии. Для закрытого репозитория нужен вход в GitHub CLI."));
    connect(automatic,&QCheckBox::toggled,body,[moduleName,updatePrefs](bool on){updatePrefs->setValue(moduleName,on);updatePrefs->sync();});
    auto *updateInfo = new QLabel(body);
    updateInfo->setWordWrap(true);
    servicesStudio->addWidget(toggle, 3*i, 0);
    servicesStudio->addWidget(status, 3*i, 1);
    servicesStudio->addWidget(automatic, 3*i+1, 0,1,2);
    servicesStudio->addWidget(updateInfo, 3*i+2, 0,1,2);
    auto *worker = new QProcess(body);
    worker->setObjectName("StudioLocal"+moduleName);
    toggle->setObjectName("StudioStart"+moduleName);
    const auto baseDir = QCoreApplication::applicationDirPath() + "/../../services/";
    worker->setWorkingDirectory(baseDir);
    if(!i){
        auto *category = new QPushButton(QStringLiteral("Автокатегория Twitch"),body);
        category->setObjectName("StudioCategory");
        servicesStudio->addWidget(category,6,0,1,2);
        QFile saved(baseDir+"../config/studio-services/panel/data/auto-category.json");
        const bool active=saved.open(QIODevice::ReadOnly) && QJsonDocument::fromJson(saved.readAll()).object().value("settings").toObject().value("enabled").toBool();
        const bool smoke=qEnvironmentVariable("KR4V3R_UI_CHECK")=="1" && qEnvironmentVariableIsSet("GITHUB_ACTIONS");
        if(active || smoke) QTimer::singleShot(1800,toggle,[toggle,worker](){
            if(worker->state()==QProcess::NotRunning && !worker->property("stopping").toBool())toggle->click();
        });
        connect(worker,&QProcess::finished,worker,[worker](int,QProcess::ExitStatus){StudioEngine::detach(worker);});
    }
    worker->setStandardErrorFile(QProcess::nullDevice());
    connect(worker, &QProcess::readyReadStandardOutput, body, [worker, status, updateInfo]() {
        while (worker->canReadLine()) {
            const auto response = worker->readLine().trimmed();
            if(worker->objectName()=="StudioLocalpanel" && response.startsWith("ENGINE ")){
                StudioEngine::receive(worker,response.mid(7));
                continue;
            }
            if(response=="STUDIO_ENGINE_OK")blog(LOG_INFO,"Studio native panel IPC verified");
            if(response.startsWith("ENGINE_FAIL "))blog(LOG_WARNING,"Studio IPC test: %s",response.constData());
            if(response.startsWith("UPDATE ")) {
                const auto fields=response.split(' ');
                if(fields.size()!=3)continue;
                QString note=QStringLiteral("Не удалось проверить обновление");
                if(fields[1]=="CURRENT")note=QStringLiteral("Актуальная версия");
                if(fields[1]=="STAGED")note=QStringLiteral("Обновление готово. Перезапустите модуль после эфира");
                if(fields[1]=="REJECTED")note=QStringLiteral("Обновление отклонено");
                if(fields[1]=="ACCESS")note=QStringLiteral("Нет доступа к обновлениям GitHub");
                updateInfo->setText(QString::fromUtf8(fields[2])+" · "+note);
            }
            if(response.startsWith("ACCOUNT "))qApp->setProperty("studioUser",QJsonDocument::fromJson(response.mid(8)).object().toVariantMap());
            if (response == "STUDIO_READY") status->setText(QStringLiteral("Работает"));
            if (response == "STUDIO_READY") worker->setProperty("ready",true);
            if (response == "STUDIO_BUSY") status->setText(QStringLiteral("Порт занят"));
        }
    });
    connect(worker, &QProcess::errorOccurred, body, [status](QProcess::ProcessError) {
        status->setText(QStringLiteral("Ошибка запуска"));
    });
    connect(worker, &QProcess::finished, body, [status,moduleName,worker,updateInfo,baseDir](int code, QProcess::ExitStatus) {
        if(moduleName=="panel")qApp->setProperty("studioUser",QVariant());
        if(code==42 && !worker->arguments().contains("bundled") && !worker->property("stopping").toBool()){
            updateInfo->setText(QStringLiteral("Сбой обновления. Возврат к встроенной версии"));
            worker->start(baseDir+"node.exe",QStringList{baseDir+"services.mjs",moduleName,"bundled"});
            return;
        }
        if (code == 0) status->setText(QStringLiteral("Запустить"));
        else if (status->text() != QStringLiteral("Порт занят")) status->setText(QStringLiteral("Ошибка"));
    });
    connect(toggle, &QPushButton::clicked, body, [worker, status, moduleName, baseDir, automatic, updateInfo]() {
        if (worker->state() != QProcess::NotRunning) {
            worker->setProperty("stopping",true);
            worker->closeWriteChannel();
            status->setText(QStringLiteral("Остановка…"));
            return;
        }
        status->setText(QStringLiteral("Запуск…"));
        worker->setProperty("stopping",false);
        updateInfo->setText(automatic->isChecked()?QStringLiteral("Проверка обновлений…"):QStringLiteral("Встроенная версия"));
        worker->setProperty("ready",false);
        worker->start(baseDir + "node.exe", QStringList{baseDir + "services.mjs", moduleName, automatic->isChecked()?QStringLiteral("auto"):QStringLiteral("bundled")});
    });
    connect(qApp, &QCoreApplication::aboutToQuit, worker, [worker]() {
        StudioEngine::detach(worker);
        if (worker->state() != QProcess::NotRunning) {
            worker->setProperty("stopping",true);
            worker->closeWriteChannel();
            worker->waitForFinished(2500);
        }
    });
}
