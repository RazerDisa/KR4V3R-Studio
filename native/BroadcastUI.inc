auto *twitchAccount=quickButton(QStringLiteral("Войти в Twitch для эфира"),[this,channelBox,prefs](){
    if(StreamingActive()||studioTwitchBusy){
        QMessageBox::information(this,"Twitch",QStringLiteral("Сначала завершите эфир или дождитесь ответа Twitch."));
        return;
    }
    auto slot=StudioTwitchSlot();
    if(!slot.isEmpty()){
        if(QMessageBox::question(this,"Twitch",QStringLiteral("Отключить аккаунт от эфира и вернуться к прежним настройкам трансляции?"),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
        auto reply=StudioTwitchCall("logout",slot,{});
        if(!reply.contains("done")&&QFile::exists(QCoreApplication::applicationDirPath()+"/../../config/twitch-broadcast/"+slot+".bin"))return;
        if(StudioTwitchSlot()!=slot)return;
        config_remove_value(Config(),"StudioTwitch","Session");
        config_remove_value(Config(),"StudioTwitch","Login");
    }else{
        QFile panelConfig(QCoreApplication::applicationDirPath()+"/../../config/studio-services/panel/config.json");
        auto client=prefs->value("workspace/twitchClient").toString();
        if(client.isEmpty()&&panelConfig.open(QIODevice::ReadOnly))
            client=QJsonDocument::fromJson(panelConfig.readAll()).object().value("twitch").toObject().value("clientId").toString();
        if(client.isEmpty())client=QStringLiteral("hqdrqrfpns9xf36wmmtau0r95eyg89");
        if(QApplication::keyboardModifiers().testFlag(Qt::ShiftModifier)){
            client=QInputDialog::getText(this,"Twitch",QStringLiteral("Укажите публичный Client ID приложения Twitch (Public).\nНе вводите ключ эфира или Client Secret."),QLineEdit::Normal,client).trimmed();
            if(client.isEmpty())return;
        }
        if(!QRegularExpression("^[a-zA-Z0-9]{10,64}$").match(client).hasMatch()){
            QMessageBox::warning(this,"Twitch",QStringLiteral("Неверный формат Client ID."));return;
        }
        slot=QUuid::createUuid().toString(QUuid::Id128);
        const auto login=StudioTwitchCall("login",slot,client).value("login").toString();
        if(login.isEmpty())return;
        prefs->setValue("workspace/twitchClient",client);
        config_set_string(Config(),"StudioTwitch","Session",slot.toUtf8().constData());
        config_set_string(Config(),"StudioTwitch","Login",login.toUtf8().constData());
        if(channelBox->text().isEmpty()){channelBox->setText(login);prefs->setValue("workspace/channel",login);}
    }
    config_save_safe(Config(),"tmp",nullptr);
});
twitchAccount->setToolTip(QStringLiteral("Авторизация только для эфира. Shift + нажатие при входе позволяет изменить Client ID."));
twitchAccount->setObjectName("StudioTwitchAccount");
auto refreshTwitchAccount=[this,twitchAccount](){
    auto *login=config_get_string(Config(),"StudioTwitch","Login");
    twitchAccount->setProperty("linked",!StudioTwitchSlot().isEmpty());
    twitchAccount->setText(StudioTwitchSlot().isEmpty()?QStringLiteral("Войти в Twitch для эфира"):QStringLiteral("Twitch • %1 · Выйти").arg(QString::fromUtf8(login?login:"")));
    twitchAccount->setEnabled(!StreamingActive()&&!studioTwitchBusy);
};
connect(twitchAccount,&QPushButton::clicked,twitchAccount,refreshTwitchAccount);
refreshTwitchAccount();
auto *accountTimer=new QTimer(twitchAccount);
connect(accountTimer,&QTimer::timeout,twitchAccount,refreshTwitchAccount);
accountTimer->start(1000);

auto *validateBroadcast=new QTimer(twitchAccount);
auto *validation=new QProcess(twitchAccount);
validation->setStandardErrorFile(QProcess::nullDevice());
auto validateAccount=[this,validation](){
    const auto slot=StudioTwitchSlot();
    if(slot.isEmpty()||studioTwitchBusy||validation->state()!=QProcess::NotRunning)return;
    const auto base=QCoreApplication::applicationDirPath()+"/../../services/";
    validation->setProperty("slot",slot);
    validation->start(base+"voice/python.exe",QStringList{"-I",base+"twitch-broadcast.py","validate",slot});
};
connect(validation,&QProcess::finished,twitchAccount,[this,validation](int,QProcess::ExitStatus){
    auto result=QJsonDocument::fromJson(validation->readAllStandardOutput()).object();
    if(validation->property("slot").toString()==StudioTwitchSlot()&&result.contains("error"))
        statusBar()->showMessage(QStringLiteral("Не удалось подтвердить сессию Twitch. Перед эфиром Studio проверит её повторно."),7000);
});
connect(validateBroadcast,&QTimer::timeout,twitchAccount,validateAccount);
validateBroadcast->start(3500000);
QTimer::singleShot(4000,twitchAccount,validateAccount);
