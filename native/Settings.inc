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
