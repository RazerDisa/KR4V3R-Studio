{
    const auto available=screen()->availableGeometry();
    resize(qMin(1230,available.width()-52),qMin(810,available.height()-78));
    ui->listWidget->setMaximumWidth(244);
    ui->listWidget->setMinimumWidth(210);
    ui->listWidget->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    ui->listWidget->setTextElideMode(Qt::ElideRight);
    ui->listWidget->setIconSize(QSize(21,21));
    ui->listWidget->setSpacing(3);
    auto *studioHeading=new QWidget(this);
    auto *studioHeadingRow=new QHBoxLayout(studioHeading);
    studioHeadingRow->setContentsMargins(10,6,16,12);
    auto *studioIndex=new QLabel(QStringLiteral("Настройки"),studioHeading);
    studioIndex->setMinimumWidth(184);
    StudioLook::style(studioIndex,"font-size:22px;font-weight:700;color:white;");
    auto *studioSectionName=new QLabel(studioHeading);
    studioSectionName->setTextFormat(Qt::PlainText);
    studioSectionName->setWordWrap(true);
    StudioLook::style(studioSectionName,"font-size:22px;font-weight:600;color:#4cecc8;");
    studioHeadingRow->addWidget(studioIndex);
    studioHeadingRow->addWidget(studioSectionName,1);
    auto *studioCaption=new QLabel(QStringLiteral("KR4V3R Studio"),studioHeading);
    StudioLook::style(studioCaption,"color:#97a6b2;font-weight:600;");
    auto *keepDocks=new QCheckBox(QStringLiteral("Оставлять док-панели открытыми"),studioHeading);
    keepDocks->setObjectName("StudioKeepDocks");
    keepDocks->setToolTip(QStringLiteral("Отдельные окна остаются видимыми при обычном сворачивании. Закреплённые панели сворачиваются вместе с главным окном."));
    keepDocks->setChecked(qApp->property("studioKeepDocks").toBool());
    studioHeadingRow->addWidget(keepDocks);
    auto *pcOptions=new QPushButton(QStringLiteral("Два ПК • NDI"),studioHeading);
    pcOptions->setAutoDefault(false);
    studioHeadingRow->addWidget(pcOptions);
    connect(pcOptions,&QPushButton::clicked,this,[this](){
        if(main)if(auto *openLink=main->findChild<QPushButton *>("StudioTwoPC"))openLink->click();
    });
    studioHeadingRow->addWidget(studioCaption);
    connect(keepDocks,&QCheckBox::toggled,this,[this](){ui->buttonBox->button(QDialogButtonBox::Apply)->setEnabled(true);});
    StudioLook::density(ui->verticalLayout_32,14,9);
    ui->verticalLayout_32->insertWidget(0,studioHeading);
    auto *runtimeBar=new QWidget(this);
    auto *runtimeRow=new QHBoxLayout(runtimeBar);
    runtimeRow->setContentsMargins(16,0,16,5);
    new StudioLook::LayoutWatch(runtimeBar,runtimeRow,[runtimeRow](int width){
        runtimeRow->setDirection(width<790?QBoxLayout::TopToBottom:QBoxLayout::LeftToRight);
    });
    runtimeRow->addWidget(new QLabel(QStringLiteral("После перезапуска"),runtimeBar));
    QSettings runtimePrefs(QCoreApplication::applicationDirPath()+"/../../config/studio-deck.ini",QSettings::IniFormat);
    auto option=[&](QString name,QString key,QString label,QString hint){
        auto *choice=new QCheckBox(label,runtimeBar);
        choice->setObjectName(name);
        const bool nativeOnly=(key=="runtime/noBrowser"&&!QFileInfo::exists(QCoreApplication::applicationDirPath()+"/../../obs-plugins/64bit/obs-browser.dll"))||key=="runtime/noNode"&&!QFileInfo::exists(QCoreApplication::applicationDirPath()+"/../../services/node.exe");
        choice->setChecked(nativeOnly||runtimePrefs.value(key,false).toBool());
        choice->setEnabled(!nativeOnly);
        choice->setToolTip(hint);
        runtimeRow->addWidget(choice);
        connect(choice,&QCheckBox::toggled,this,[this](){ui->buttonBox->button(QDialogButtonBox::Apply)->setEnabled(true);});
    };
    option("StudioNoBrowser","runtime/noBrowser",QStringLiteral("Без Chromium (веб-источники и веб-панели недоступны)"),
        QStringLiteral("Браузерные оверлеи и веб-чат не появятся в эфире. Включите Chromium и перезапустите Studio, чтобы вернуть их."));
    option("StudioNoNode","runtime/noNode",QStringLiteral("Без Node.js (встроенные функции)"),
        QStringLiteral("Встроенная автоматизация Twitch требует отдельного входа. Голоса Windows работают без Python."));
    runtimeRow->addStretch();
    ui->verticalLayout_32->insertWidget(1,runtimeBar);
    connect(ui->listWidget,&QListWidget::currentTextChanged,studioSectionName,&QLabel::setText);
    if(auto *selected=ui->listWidget->currentItem())studioSectionName->setText(selected->text());
    if(auto *commit=ui->buttonBox->button(QDialogButtonBox::Ok)){
        commit->setText(QStringLiteral("Сохранить настройки"));
        StudioLook::style(commit,"background:#4cecc8;color:#07211c;font-weight:600;padding:10px 20px;");
    }
}

if(main){
    auto *account=new QPushButton(QStringLiteral("Войти через Twitch"),this);
    account->setObjectName("StudioSettingsTwitch");
    account->setAutoDefault(false);
    account->setToolTip(QStringLiteral("Вход и выход применяются сразу для текущего профиля. Для ручного ввода ключа выйдите из аккаунта."));
    ui->destinationLayout->addRow(account);
    auto syncAccount=[this,account](){
        auto *action=main->findChild<QPushButton *>("StudioTwitchAccount");
        const bool linked=action&&action->property("linked").toBool();
        const bool twitch=ui->service->currentText()=="Twitch";
        account->setVisible(twitch||linked);
        account->setEnabled(action&&action->isEnabled());
        account->setText(linked?action->text():QStringLiteral("Войти через Twitch"));
        if(linked&&!account->property("locked").toBool()){
            account->setProperty("serviceEnabled",ui->service->isEnabled());
            account->setProperty("locked",true);
            ui->service->setEnabled(false);
        }else if(!linked&&account->property("locked").toBool()){
            ui->service->setEnabled(account->property("serviceEnabled").toBool());
            account->setProperty("locked",false);
            ui->streamKeyWidget->show();ui->streamKeyLabel->show();
        }
        if(linked){
            ui->streamKeyWidget->hide();ui->streamKeyLabel->hide();
            if(!twitch)account->setText(QStringLiteral("Эфир через %1").arg(action->text()));
        }
    };
    connect(account,&QPushButton::clicked,this,[this,syncAccount](){
        if(auto *action=main->findChild<QPushButton *>("StudioTwitchAccount"))action->click();
        syncAccount();
    });
    auto *syncTimer=new QTimer(account);
    connect(syncTimer,&QTimer::timeout,account,syncAccount);
    syncTimer->start(300);
    QTimer::singleShot(0,account,syncAccount);
}
