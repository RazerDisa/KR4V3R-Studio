studioSection(QStringLiteral("Локальные сервисы"));
auto *servicesStudio = new QGridLayout;
layoutStudio->addLayout(servicesStudio);
if(StudioEngine::standalone()){
    StudioFunds::funds();studio_mark("funds");
    auto *authButton=new QPushButton(QStringLiteral("Подключить Twitch для автоматизации"),body);
    auto *authHint=new QLabel(QStringLiteral("Отдельный доступ для событий канала, клипов и категории"),body);
    authHint->setWordWrap(true);authHint->setTextFormat(Qt::PlainText);
    layoutStudio->addWidget(authButton);layoutStudio->addWidget(authHint);
    StudioEngine::automation();studio_mark("automation");
    StudioFunds::funds().onDonation=[](QJsonObject d){
        StudioEngine::automation().alerts.raise("donation",{{"by",d.value("name")},{"login",d.value("name")},{"sum",d.value("amount")},{"currency",d.value("currency")},{"rub",d.value("rub")},{"service",d.value("serviceName")},{"message",d.value("message")}});
    };
    StudioEngine::automation().bind(authButton,authHint);studio_mark("automation bound");
    StudioEngine::bindSavedKeys(authHint);studio_mark("saved keys");
}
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
    if(moduleName=="panel"){
        auto environment=QProcessEnvironment::systemEnvironment();
        environment.insert("STUDIO_COUNTERS","1");
        worker->setProcessEnvironment(environment);
        StudioEngine::counters().attach(worker);
    }
    if(qApp->property("studioNoNode").toBool()){
        toggle->setEnabled(false);automatic->setEnabled(false);
        toggle->hide();automatic->hide();status->hide();updateInfo->hide();
        status->setText(QStringLiteral("Node.js отключён в настройках"));
    }
    worker->setObjectName("StudioLocal"+moduleName);
    toggle->setObjectName("StudioStart"+moduleName);
    const auto baseDir = QCoreApplication::applicationDirPath() + "/../../services/";
    worker->setWorkingDirectory(baseDir);
    if(!i){
        auto *listen=new QCheckBox(QStringLiteral("Голосовые клипы Twitch"),body);
        listen->setEnabled(true);
        listen->setObjectName("StudioVoiceClips");
        auto *mic=new QComboBox(body);
        auto *refreshMic=new QPushButton(QStringLiteral("Обновить список"),body);
        auto *word=new QLineEdit(updatePrefs->value("voice/word",QStringLiteral("клип")).toString(),body);
        word->setMaxLength(32);
        auto *hint=new QLabel(body);
        hint->setWordWrap(true);
        auto *voice=new StudioEngine::VoiceCapture(worker,hint,baseDir);
        servicesStudio->addWidget(listen,7,0,1,2);
        servicesStudio->addWidget(mic,8,0);
        servicesStudio->addWidget(refreshMic,8,1);
        servicesStudio->addWidget(new QLabel(QStringLiteral("Слово активации"),body),9,0);
        servicesStudio->addWidget(word,9,1);
        servicesStudio->addWidget(hint,10,0,1,2);
        listen->setToolTip(QStringLiteral("Локальное распознавание в эфире. Нужен вход в Twitch. Любой голос с этого входа может создать клип. Для изменения настроек снимите галочку."));
        auto reloadMic=[mic,updatePrefs](){
            const QString selected=mic->currentData().toString().isEmpty()?updatePrefs->value("voice/mic").toString():mic->currentData().toString();
            mic->clear();
            mic->addItem(QStringLiteral("Выберите микрофон"));
            obs_enum_sources([](void *data,obs_source_t *src){
                if(QByteArray(obs_source_get_unversioned_id(src))=="wasapi_input_capture")
                    static_cast<QComboBox *>(data)->addItem(QString::fromUtf8(obs_source_get_name(src)),QString::fromUtf8(obs_source_get_uuid(src)));
                return true;
            },mic);
            mic->setCurrentIndex(qMax(0,mic->findData(selected)));
        };
        reloadMic();
        connect(refreshMic,&QPushButton::clicked,body,reloadMic);
        connect(listen,&QCheckBox::toggled,body,[listen,mic,word,refreshMic,voice,updatePrefs,worker,toggle](bool on){
            const auto key=word->text().trimmed().toLower();
            if(on && (!mic->currentIndex() || !QRegularExpression(QStringLiteral("^[а-яё]{2,32}$")).match(key).hasMatch())){
                listen->setChecked(false);
                listen->setText(QStringLiteral("Укажите микрофон и одно русское слово"));
                return;
            }
            listen->setText(QStringLiteral("Голосовые клипы Twitch"));
            mic->setEnabled(!on);
            refreshMic->setEnabled(!on);
            word->setEnabled(!on);
            updatePrefs->setValue("voice/on",on);
            if(on){
                updatePrefs->setValue("voice/mic",mic->currentData());
                updatePrefs->setValue("voice/word",key);
                if(worker->state()==QProcess::NotRunning)toggle->click();
            }
            updatePrefs->sync();
            voice->configure(on,mic->currentData().toString(),key);
        });
        if(listen->isEnabled()&&updatePrefs->value("voice/on",false).toBool())
            QTimer::singleShot(2200,listen,[listen,reloadMic](){reloadMic();listen->setChecked(true);});
        auto *category = new QPushButton(QStringLiteral("Автокатегория Twitch"),body);
        category->setObjectName("StudioCategory");
        servicesStudio->addWidget(category,6,0,1,2);
        QFile saved(baseDir+"../config/studio-services/panel/data/auto-category.json");
        const bool active=saved.open(QIODevice::ReadOnly) && QJsonDocument::fromJson(saved.readAll()).object().value("settings").toObject().value("enabled").toBool();
        const bool smoke=qEnvironmentVariable("KR4V3R_UI_CHECK")=="1" && qEnvironmentVariableIsSet("GITHUB_ACTIONS");
        QFile macroFile(baseDir+"../config/studio-services/panel/data/macros.json");
        bool needsKeys=false;
        if(macroFile.open(QIODevice::ReadOnly)){
            for(const auto item:QJsonDocument::fromJson(macroFile.readAll()).object().value("macros").toArray()){
                if(item.toObject().value("global").toBool()&&!item.toObject().value("key").toString().isEmpty())needsKeys=true;
            }
        }
        QTimer::singleShot(1800,toggle,[toggle,worker,active,smoke,needsKeys](){
            bool glass=false;
            obs_enum_sources([](void *data,obs_source_t *src){
                if(QByteArray(obs_source_get_unversioned_id(src))!="browser_source")return true;
                OBSDataAutoRelease cfg=obs_source_get_settings(src);
                const QUrl link(QString::fromUtf8(obs_data_get_string(cfg,"url")));
                if(link.port()!=3000||(link.host()!="localhost"&&link.host()!="127.0.0.1")||
                   !QStringList{"/glass/index.html","/goal.html","/timer.html","/player"}.contains(link.path()))return true;
                *static_cast<bool *>(data)=true;
                return false;
            },&glass);
            bool needsTwitch=false;
            for(auto entry:StudioEngine::counters().run("goals").value("rows").toArray())
                if(entry.toObject().value("source").toString("manual")!="manual")needsTwitch=true;
            if(!glass&&!active&&!smoke&&!needsKeys&&!needsTwitch)return;
            if(worker->state()==QProcess::NotRunning && !worker->property("stopping").toBool())toggle->click();
        });
        connect(worker,&QProcess::finished,worker,[worker](int,QProcess::ExitStatus){StudioEngine::detach(worker);});
    }
    worker->setStandardErrorFile(QProcess::nullDevice());
    connect(worker, &QProcess::readyReadStandardOutput, body, [worker, status, updateInfo]() {
        while (worker->canReadLine()) {
            const auto response = worker->readLine().trimmed();
            if(worker->objectName()=="StudioLocalpanel"&&response.startsWith("COUNTERS ")){
                const auto msg=QJsonDocument::fromJson(response.mid(9)).object();
                const auto page=msg.value("page").toString();
                const auto params=msg.value("p").toObject();
                StudioEngine::counters().run(page,msg.value("op").toString(),params.value(page=="timers"?"timerId":"goalId").toString(),params,msg.value("seq").toInt());
                continue;
            }
            if(response.startsWith("SECTION ")){
                const auto bytes=response.mid(8);
                const auto id=QJsonDocument::fromJson(bytes).object().value("page").toString();
                if(auto *receiver=worker->findChild<QAction *>("NativeReply_"+id)){
                    receiver->setData(bytes);receiver->trigger();
                }
                continue;
            }
            if(worker->objectName()=="StudioLocalpanel" && response.startsWith("ENGINE ")){
                StudioEngine::receive(worker,response.mid(7));
                continue;
            }
            if(response=="COUNTER_READY timers"||response=="COUNTER_READY goals")
                blog(LOG_INFO,"Studio native bridge verified %s",response.mid(14).constData());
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
            if (response == "STUDIO_READY") {
                worker->setProperty("ready",true);
                if(worker->objectName()=="StudioLocalpanel")obs_enum_sources([](void *,obs_source_t *src){
                    if(QByteArray(obs_source_get_unversioned_id(src))!="browser_source")return true;
                    OBSDataAutoRelease cfg=obs_source_get_settings(src);
                    const QUrl link(QString::fromUtf8(obs_data_get_string(cfg,"url")));
                    if(link.port()==3000&&(link.host()=="localhost"||link.host()=="127.0.0.1")&&
                       QStringList{"/glass/index.html","/goal.html","/timer.html","/player"}.contains(link.path()))
                        {
                            auto *props=obs_source_properties(src);
                            if(props){
                                if(auto *refresh=obs_properties_get(props,"refreshnocache"))obs_property_button_clicked(refresh,src);
                                obs_properties_destroy(props);
                            }
                        }
                    return true;
                },nullptr);
            }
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
        if(qApp->property("studioNoNode").toBool())return;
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
