{
    const auto available=screen()->availableGeometry();
    resize(qMin(1230,available.width()-52),qMin(810,available.height()-78));
    ui->listWidget->setMaximumWidth(244);
    ui->listWidget->setMinimumWidth(192);
    ui->listWidget->setIconSize(QSize(21,21));
    ui->listWidget->setSpacing(3);
    auto *studioHeading=new QWidget(this);
    auto *studioHeadingRow=new QHBoxLayout(studioHeading);
    studioHeadingRow->setContentsMargins(10,6,16,12);
    auto *studioIndex=new QLabel(QStringLiteral("Настройки"),studioHeading);
    studioIndex->setMinimumWidth(184);
    studioIndex->setStyleSheet("font-size:22px;font-weight:700;color:white;");
    auto *studioSectionName=new QLabel(studioHeading);
    studioSectionName->setTextFormat(Qt::PlainText);
    studioSectionName->setStyleSheet("font-size:22px;font-weight:600;color:#55eac9;");
    studioHeadingRow->addWidget(studioIndex);
    studioHeadingRow->addWidget(studioSectionName,1);
    auto *studioCaption=new QLabel(QStringLiteral("KR4V3R Studio"),studioHeading);
    studioCaption->setStyleSheet("color:#9eafb9;font-weight:600;");
    auto *keepDocks=new QCheckBox(QStringLiteral("Не сворачивать плавающие док-панели вместе со Studio"),studioHeading);
    keepDocks->setObjectName("StudioKeepDocks");
    keepDocks->setToolTip(QStringLiteral("Отдельные окна остаются видимыми при обычном сворачивании. Закреплённые панели сворачиваются вместе с главным окном."));
    keepDocks->setChecked(qApp->property("studioKeepDocks").toBool());
    studioHeadingRow->addWidget(keepDocks);
    studioHeadingRow->addWidget(studioCaption);
    connect(keepDocks,&QCheckBox::toggled,this,[this](){ui->buttonBox->button(QDialogButtonBox::Apply)->setEnabled(true);});
    ui->verticalLayout_32->setContentsMargins(16,12,16,16);
    ui->verticalLayout_32->insertWidget(0,studioHeading);
    connect(ui->listWidget,&QListWidget::currentTextChanged,studioSectionName,&QLabel::setText);
    if(auto *selected=ui->listWidget->currentItem())studioSectionName->setText(selected->text());
    if(auto *commit=ui->buttonBox->button(QDialogButtonBox::Ok)){
        commit->setText(QStringLiteral("Сохранить настройки"));
        commit->setStyleSheet("background:#4cebc6;color:#0b211d;font-weight:600;padding:10px 20px;");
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
