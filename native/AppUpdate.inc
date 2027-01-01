{
    auto *updatesMenu=ui->menu_File->addAction(QStringLiteral("Обновления KR4V3R Studio…"));
    const auto startupLink=StudioStartup::place();
    if(!startupLink.isEmpty()){
        auto *withWindows=ui->menu_File->addAction(QStringLiteral("Запускать вместе с Windows"));
        withWindows->setObjectName("StudioStartup");withWindows->setCheckable(true);
        withWindows->setToolTip(QStringLiteral("Studio откроется свёрнутой в область уведомлений"));
        connect(ui->menu_File,&QMenu::aboutToShow,withWindows,[withWindows,startupLink](){withWindows->setChecked(StudioStartup::enabled(startupLink));});
        connect(withWindows,&QAction::triggered,this,[this,withWindows,startupLink](bool on){
            const bool saved=StudioStartup::set(startupLink,on);
            withWindows->setChecked(StudioStartup::enabled(startupLink));
            if(!saved)QMessageBox::warning(this,QStringLiteral("Автозапуск"),QStringLiteral("Windows не дала изменить автозапуск. Проверьте антивирус и папку «Автозагрузка»."));
            else statusBar()->showMessage(on?QStringLiteral("Studio будет запускаться вместе с Windows, свёрнутой в область уведомлений"):QStringLiteral("Автозапуск выключен"),6000);
        });
    }
    auto *box=new QDialog(this);
    box->setWindowTitle(QStringLiteral("Обновления KR4V3R Studio"));
    box->resize(580,420);
    auto *column=new QVBoxLayout(box);StudioLook::density(column,16,10);
    auto *info=new QLabel(QStringLiteral("Установлена версия 0.8.27"),box);
    info->setWordWrap(true);
    info->setTextFormat(Qt::PlainText);
    auto *automatic=new QCheckBox(QStringLiteral("Проверять обновления Studio при запуске"),box);
    automatic->setChecked(prefs->value("updates/startup",true).toBool());
    connect(automatic,&QCheckBox::toggled,box,[prefs](bool on){prefs->setValue("updates/startup",on);prefs->sync();});
    auto *notes=new QPlainTextEdit(box);
    notes->setReadOnly(true);
    auto *buttonsUpdate=new QHBoxLayout;
    auto *check=new QPushButton(QStringLiteral("Проверить"),box);
    auto *install=new QPushButton(QStringLiteral("Обновить"),box);
    auto *later=new QPushButton(QStringLiteral("Позже"),box);
    auto *busyLabel=new QLabel(QStringLiteral("Установка недоступна во время эфира или записи."),box);
    busyLabel->hide();
    auto *progress=new QProgressBar(box);
    progress->hide();
    column->addWidget(info);column->addWidget(automatic);
    column->addWidget(notes,1);column->addWidget(progress);column->addWidget(busyLabel);
    buttonsUpdate->addWidget(check);buttonsUpdate->addStretch();
    buttonsUpdate->addWidget(later);buttonsUpdate->addWidget(install);
    column->addLayout(buttonsUpdate);
    install->setEnabled(false);
    install->setAutoDefault(false);
    later->setDefault(true);
    connect(later,&QPushButton::clicked,box,&QDialog::hide);
    const auto rootStudio=QDir::cleanPath(StudioTransfer::root()+"/..");
    const auto runtimePath=QCoreApplication::applicationDirPath()+"/studio-runtime.exe";
    const auto stage=StudioTransfer::root()+"/studio-updates";
    const bool installed=!QDir(rootStudio).entryList(QStringList{"unins*.exe"},QDir::Files).isEmpty();
    const auto quitStudio=[this](){close();return isClosing();};
    const auto blocked=[this](){return StreamingActive()||RecordingActive()||obs_frontend_streaming_active()||obs_frontend_recording_active()||isClosing();};
    auto *job=new QProcess(box);
    job->setStandardErrorFile(QProcess::nullDevice());
    auto refresh=[=](){
        const bool busy=job->state()!=QProcess::NotRunning;
        busyLabel->setVisible(blocked());
        check->setEnabled(!busy);
        install->setEnabled(!busy&&!blocked()&&installed&&job->property("tag").isValid());
    };
    auto *watch=new QTimer(box);
    connect(watch,&QTimer::timeout,box,[box,refresh](){if(box->isVisible())refresh();});
    watch->start(500);
    auto runUpdate=[=](bool download,bool background){
        if(job->state()!=QProcess::NotRunning || (download&&blocked()))return;
        QStringList args{"update"};
        if(download){
            job->setProperty("retryTag",job->property("tag"));
            args<<job->property("tag").toString()<<job->property("digest").toString();
        }else{
            notes->clear();job->setProperty("tag",QVariant());
        }
        job->setProperty("background",background);
        job->setProperty("download",download);
        job->setProperty("answer",QByteArray());
        info->setText(download?QStringLiteral("Загрузка обновления…"):QStringLiteral("Проверяем GitHub…"));
        progress->setVisible(download);progress->setValue(0);
        job->start(runtimePath,args);
        refresh();
    };
    const auto readUpdate=[job,progress](){
        while(job->canReadLine()){
            const auto line=job->readLine();
            const auto data=QJsonDocument::fromJson(line).object();
            if(data.contains("progress"))progress->setValue(data.value("progress").toInt());
            else job->setProperty("answer",line);
        }
    };
    connect(job,&QProcess::readyReadStandardOutput,box,readUpdate);
    connect(job,&QProcess::errorOccurred,box,[=](QProcess::ProcessError reason){
        if(reason==QProcess::FailedToStart){info->setText(QStringLiteral("Не найден модуль обновления. Переустановите Studio."));progress->hide();refresh();}
    });
    connect(job,&QProcess::finished,box,[=](int code,QProcess::ExitStatus exitState){
        readUpdate();progress->hide();
        const auto data=QJsonDocument::fromJson(job->property("answer").toByteArray()).object();
        const auto error=data.value("error").toString();
        const auto tag=data.value("tag").toString();
        const auto digest=data.value("digest").toString();
        const auto file=data.value("name").toString();
        const bool download=job->property("download").toBool();
        refresh();
        if(code||exitState!=QProcess::NormalExit||!error.isEmpty()||data.value("current").toString()!="0.8.27"){
            job->setProperty("tag",QVariant());refresh();
            info->setText(error=="rate"?QStringLiteral("Превышен лимит запросов GitHub.") : error=="access"?QStringLiteral("GitHub не предоставил доступ к релизам Studio."):
                error=="integrity"||error=="format"?QStringLiteral("Не удалось проверить установщик. Установка отменена."):
                error=="changed"?QStringLiteral("Релиз изменился. Проверьте обновления ещё раз."):
                error=="disk"?QStringLiteral("Проверьте свободное место и доступ к папке Studio."):
                download?QStringLiteral("Не удалось скачать обновление. Проверьте соединение и повторите загрузку."):
                QStringLiteral("Не удалось проверить обновление. Повторите позже."));
            if(download&&error=="download"){
                job->setProperty("tag",tag.isEmpty()?job->property("retryTag"):QVariant(tag));
                notes->setPlainText(QStringLiteral("Можно скачать установщик вручную со страницы релиза.\nhttps://github.com/RazerDisa/KR4V3R-Studio/releases/latest"));
                refresh();
            }
            if(error=="access"||error=="rate")notes->setPlainText(QStringLiteral("Для публичных релизов вход в GitHub не требуется. Повторите проверку позже."));
            return;
        }
        if(tag.isEmpty()){
            info->setText(QStringLiteral("У вас актуальная версия Studio 0.8.27"));return;
        }
        if(!download){
            job->setProperty("tag",tag);job->setProperty("digest",digest);
            info->setText(QStringLiteral("Доступна KR4V3R Studio %1   •   Установлена 0.8.27   •   %2 МБ").arg(tag).arg(data.value("size").toInt()/1048576));
            notes->setPlainText(data.value("notes").toString());
            if(!installed)notes->appendPlainText(QStringLiteral("\nПортативная версия. Скачайте ZIP со страницы релиза и распакуйте в отдельную папку, сохранив config.\nhttps://github.com/RazerDisa/KR4V3R-Studio/releases/tag/")+tag);
            if(job->property("background").toBool()&&!blocked()&&!isMinimized()&&!QApplication::activeModalWidget())box->show();
            refresh();return;
        }
        if(tag!=job->property("tag").toString()||digest!=job->property("digest").toString()||file.isEmpty())return;
        if(blocked()||!box->isVisible()){
            QFile::remove(stage+"/"+file);
            info->setText(QStringLiteral("Установка отложена. Нажмите «Обновить», когда будете готовы."));return;
        }
        if(QMessageBox::question(box,QStringLiteral("Обновить Studio"),
            QStringLiteral("Установщик проверен. Закрыть Studio, установить %1 и запустить приложение снова?").arg(tag),
            QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes||blocked()){
            QFile::remove(stage+"/"+file);return;
        }
        box->hide();
        auto *handoff=new QObject(qApp);
        connect(qApp,&QCoreApplication::aboutToQuit,handoff,[runtimePath,file,digest](){
            const QStringList args{"install",QString::number(QCoreApplication::applicationPid()),file,digest};
            if(!QProcess::startDetached(runtimePath,args,QCoreApplication::applicationDirPath()))
                QMessageBox::warning(nullptr,QStringLiteral("KR4V3R Studio"),QStringLiteral("Не удалось передать обновление установщику."));
        });
        if(!quitStudio())delete handoff;
    });
    connect(check,&QPushButton::clicked,box,[runUpdate](){runUpdate(false,false);});
    connect(install,&QPushButton::clicked,box,[runUpdate](){runUpdate(true,false);});
    connect(updatesMenu,&QAction::triggered,box,[=](){
        box->show();box->raise();box->activateWindow();refresh();
        if(!job->property("tag").isValid())runUpdate(false,false);
    });
    if(qEnvironmentVariable("KR4V3R_UI_CHECK")=="1" && qEnvironmentVariableIsSet("GITHUB_ACTIONS")){
        QTimer::singleShot(36000,box,[updatesMenu](){updatesMenu->trigger();});
        QTimer::singleShot(39000,box,[box,automatic,install](){
            if(box->isVisible() && automatic->isVisible() && !install->isEnabled()){
                blog(LOG_INFO,"Studio updater UI verified");box->grab().save(QStringLiteral("studio-updates.png"));
            }
            box->hide();
        });
    }
    if(qEnvironmentVariable("KR4V3R_UI_CHECK")!="1")QTimer::singleShot(7500,box,[=](){
        if(automatic->isChecked()&&!box->isVisible()&&!blocked())runUpdate(false,true);
    });
}
