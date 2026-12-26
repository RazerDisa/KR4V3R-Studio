studioSection(QStringLiteral("Локальные сервисы"));
auto *servicesStudio = new QGridLayout;
layoutStudio->addLayout(servicesStudio);
for (int i = 0; i < 2; ++i) {
    const auto moduleName = i ? QStringLiteral("donate") : QStringLiteral("panel");
    auto *toggle = new QPushButton(i ? QStringLiteral("Donate Goal") : QStringLiteral("Stream Panel"), body);
    auto *status = new QLabel(QStringLiteral("Запустить"), body);
    servicesStudio->addWidget(toggle, i, 0);
    servicesStudio->addWidget(status, i, 1);
    auto *worker = new QProcess(body);
    worker->setObjectName("StudioLocal"+moduleName);
    toggle->setObjectName("StudioStart"+moduleName);
    const auto baseDir = QCoreApplication::applicationDirPath() + "/../../services/";
    worker->setWorkingDirectory(baseDir);
    worker->setStandardErrorFile(QProcess::nullDevice());
    connect(worker, &QProcess::readyReadStandardOutput, body, [worker, status]() {
        while (worker->canReadLine()) {
            const auto response = worker->readLine().trimmed();
            if(response.startsWith("ACCOUNT "))qApp->setProperty("studioUser",QJsonDocument::fromJson(response.mid(8)).object().toVariantMap());
            if (response == "STUDIO_READY") status->setText(QStringLiteral("Работает"));
            if (response == "STUDIO_READY") worker->setProperty("ready",true);
            if (response == "STUDIO_BUSY") status->setText(QStringLiteral("Порт занят"));
        }
    });
    connect(worker, &QProcess::errorOccurred, body, [status](QProcess::ProcessError) {
        status->setText(QStringLiteral("Ошибка запуска"));
    });
    connect(worker, &QProcess::finished, body, [status,moduleName](int code, QProcess::ExitStatus) {
        if(moduleName=="panel")qApp->setProperty("studioUser",QVariant());
        if (code == 0) status->setText(QStringLiteral("Запустить"));
        else if (status->text() != QStringLiteral("Порт занят")) status->setText(QStringLiteral("Ошибка"));
    });
    connect(toggle, &QPushButton::clicked, body, [worker, status, moduleName, baseDir]() {
        if (worker->state() != QProcess::NotRunning) {
            worker->closeWriteChannel();
            status->setText(QStringLiteral("Остановка…"));
            return;
        }
        status->setText(QStringLiteral("Запуск…"));
        worker->setProperty("ready",false);
        worker->start(baseDir + "node.exe", QStringList{baseDir + "services.mjs", moduleName});
    });
    connect(qApp, &QCoreApplication::aboutToQuit, worker, [worker]() {
        if (worker->state() != QProcess::NotRunning) {
            worker->closeWriteChannel();
            worker->waitForFinished(2500);
        }
    });
}
