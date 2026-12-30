auto *layoutDock=new QDockWidget(QStringLiteral("Панели"),this);
layoutDock->setObjectName("StudioLayoutDock");
AddDockWidget(layoutDock,Qt::RightDockWidgetArea);
layoutDock->hide();
auto *layoutKey=nav(12,QStringLiteral("Панели"),QStringLiteral("Редактор рабочего пространства"),[this,prefs,arrangeStudio,openStudioDock,layoutDock,openPage,closePage,pageHost](){
    if(auto *existing=findChild<QDialog *>("StudioLayoutWindow")){openPage(layoutDock);existing->show();return;}
    auto &dialog=*new QDialog(layoutDock);
    dialog.setWindowFlags(Qt::Widget);
    layoutDock->setWidget(&dialog);
    connect(&dialog,&QDialog::finished,layoutDock,[layoutDock,pageHost,closePage](int){
        if(pageHost->isAncestorOf(layoutDock))closePage();
        layoutDock->hide();
    });
    dialog.setObjectName("StudioLayoutWindow");dialog.setAttribute(Qt::WA_DeleteOnClose);
    dialog.setWindowTitle(QStringLiteral("Рабочее пространство"));
    dialog.resize(qMin(width()-40,1100),qMin(height()-50,670));
    StudioLook::style(&dialog,"QDialog#StudioLayoutWindow {background:#0d1116;color:white;} QCheckBox{padding:10px;font-size:15px;border-bottom:1px solid #2b343d;} QCheckBox:checked{color:#4cecc8;} QScrollArea{border:1px solid #2b343d;border-radius:10px;} QPushButton{padding:9px 13px;}");
    auto *v=new QVBoxLayout(&dialog);StudioLook::density(v,15,10);
    auto *title=new QLabel(QStringLiteral("Редактор рабочего пространства"));
    StudioLook::style(title,"font-size:23px;font-weight:700;");
    v->addWidget(title);
    auto *hint=new QLabel(QStringLiteral("Выберите панели. Перетащите их за заголовки в основном окне, затем сохраните раскладку."));
    hint->setWordWrap(true);v->addWidget(hint);
    auto *line=new QHBoxLayout;
    auto *layouts=new QComboBox;
    line->addWidget(new QLabel(QStringLiteral("Макет")));
    auto refresh=[prefs,layouts](){
        layouts->clear();prefs->beginGroup("studioLayouts");layouts->addItems(prefs->childKeys());prefs->endGroup();
    };
    layouts->setPlaceholderText(QStringLiteral("Текущая раскладка"));refresh();
    line->addWidget(layouts,1);
    auto add=[line](QString text,auto action){
        auto *b=new QPushButton(text);line->addWidget(b);
        QObject::connect(b,&QPushButton::clicked,b,action);
    };
    add(QStringLiteral("Применить"),[this,layouts,prefs,&dialog](){
        if(!layouts->currentText().isEmpty()&&restoreState(prefs->value("studioLayouts/"+layouts->currentText()).toByteArray()))dialog.accept();
    });
    add(QStringLiteral("Сохранить как…"),[this,prefs,refresh,layouts,&dialog](){
        const auto key=QInputDialog::getText(&dialog,QStringLiteral("Раскладка"),QStringLiteral("Название")).trimmed();
        if(key.isEmpty()||key.contains('/')||key.contains('\\'))return;
        if(layouts->findText(key)>=0&&QMessageBox::question(&dialog,QStringLiteral("Раскладка"),QStringLiteral("Обновить сохранённое расположение?"))!=QMessageBox::Yes)return;
        prefs->setValue("studioLayouts/"+key,saveState());prefs->sync();refresh();layouts->setCurrentText(key);
    });
    add(QStringLiteral("Стандартная"),[arrangeStudio,&dialog](){arrangeStudio();dialog.accept();});
    v->addLayout(line);
    auto *columns=new QHBoxLayout;
    auto *screenPreview=new QLabel;
    screenPreview->setMinimumSize(320,210);screenPreview->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Ignored);
    screenPreview->setAlignment(Qt::AlignCenter);
    const auto layoutSnapshot=grab();
    auto update=[layoutSnapshot,screenPreview](){screenPreview->setPixmap(layoutSnapshot.scaled(qMax(350,screenPreview->width()-10),qMax(250,screenPreview->height()-10),Qt::KeepAspectRatio,Qt::SmoothTransformation));};
    update();columns->addWidget(screenPreview,2);
    auto *area=new QScrollArea;area->setWidgetResizable(true);
    auto *choices=new QWidget;auto *list=new QVBoxLayout(choices);
    list->addWidget(new QLabel(QStringLiteral("Видимые панели")));
    for(auto *w:findChildren<QDockWidget *>(QString(),Qt::FindDirectChildrenOnly)){
        if(w==layoutDock||w->windowTitle().isEmpty())continue;
        auto *check=new QCheckBox(w->windowTitle());
        check->setChecked(!w->isHidden());list->addWidget(check);
        connect(check,&QCheckBox::clicked,w,[w](bool on){w->setVisible(on);if(on)w->raise();});
        connect(check,&QCheckBox::clicked,&dialog,[&dialog,update](){QTimer::singleShot(90,&dialog,update);});
    }
    list->addStretch();area->setWidget(choices);columns->addWidget(area,1);v->addLayout(columns,1);
    auto *web=new QPushButton(QStringLiteral("+   Добавить веб-панель"));
    StudioLook::style(web,"background:#1b423d;color:#4cecc8;font-size:15px;font-weight:600;border:1px solid #4cecc8;");
    v->addWidget(web);
    connect(web,&QPushButton::clicked,&dialog,[this,&dialog,openStudioDock](){
        QDialog form(&dialog);form.setWindowTitle(QStringLiteral("Добавить веб-панель"));
        auto *stack=new QVBoxLayout(&form);
        auto *name=new QLineEdit;name->setPlaceholderText(QStringLiteral("Название"));
        auto *address=new QLineEdit;address->setPlaceholderText("https://");
        auto *buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);
        stack->addWidget(name);stack->addWidget(address);stack->addWidget(buttons);
        connect(buttons,&QDialogButtonBox::accepted,&form,&QDialog::accept);
        connect(buttons,&QDialogButtonBox::rejected,&form,&QDialog::reject);
        form.resize(420,180);
        if(form.exec()!=QDialog::Accepted)return;
        const QUrl url(address->text().trimmed(),QUrl::StrictMode);
        const auto caption=name->text().trimmed();
        if(caption.isEmpty()||extraBrowserDockNames.contains(caption)||!url.isValid()||url.host().isEmpty()||
           !url.userInfo().isEmpty()||!(url.scheme()=="https"||(url.scheme()=="http"&&(url.host()=="localhost"||url.host()=="127.0.0.1")))){
            QMessageBox::information(&dialog,QStringLiteral("Веб-панель"),QStringLiteral("Введите уникальное имя и адрес HTTPS или локальный HTTP."));return;
        }
        openStudioDock(caption,url.toString());dialog.accept();
    });
    if(qEnvironmentVariable("KR4V3R_UI_CHECK")=="1")QTimer::singleShot(750,&dialog,[&dialog](){dialog.grab().save("studio-layout.png");dialog.accept();});
    openPage(layoutDock);dialog.show();QTimer::singleShot(100,&dialog,update);
});
