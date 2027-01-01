// A page borrows its widget from a scrollable dock. Returning to the live layout
// puts the very same controls back, so state and shortcuts survive a move.
auto *matrixDock=new QDockWidget(QStringLiteral("Микшер • Маршрутизация"),this);
matrixDock->setObjectName("StudioRoutes");
auto *matrixSlot=new QScrollArea(matrixDock);
matrixSlot->setWidgetResizable(true);
matrixDock->setWidget(matrixSlot);
auto *matrix=new KrStudio::Routing(prefs,[this,inputsStudio,reloadStudio](){
    SaveProject();
    if(inputsStudio->isVisible())reloadStudio();
},[this,refreshDevice](QString name,QString id){
    config_set_string(activeConfiguration,"Audio","MonitoringDeviceName",name.toUtf8().constData());
    config_set_string(activeConfiguration,"Audio","MonitoringDeviceId",id.toUtf8().constData());
    config_save_safe(activeConfiguration,"tmp",nullptr);
    refreshDevice();
});
// The music has its own row on top, with everything about its sound in one place.
matrix->first=[](obs_source_t *src){
    auto *link=StudioMusicLink::engine().data();
    return link&&link->found.contains(OBSSource(src));
};
matrix->extra=[this,matrix](obs_source_t *src)->QWidget *{
    auto *link=StudioMusicLink::engine().data();
    if(!link||!link->found.contains(OBSSource(src)))return nullptr;
    const auto id=QByteArray(obs_source_get_uuid(src));
    auto *box=new QWidget;auto *stack=new QVBoxLayout(box);stack->setContentsMargins(0,0,0,0);stack->setSpacing(5);
    auto *keys=new QHBoxLayout;keys->setSpacing(5);stack->addLayout(keys);
    auto button=[&](QString text,QString tip){auto *key=new QPushButton(text,box);key->setToolTip(tip);key->setAccessibleName(tip);StudioLook::style(key,"padding:5px 4px;");keys->addWidget(key);return key;};
    auto *mute=button(QStringLiteral("Звук"),QStringLiteral("Выключить или включить музыку целиком"));
    connect(button(QStringLiteral("Фильтры"),QStringLiteral("Фильтры музыки")),&QPushButton::clicked,this,[this,id](){OBSSourceAutoRelease one=obs_get_source_by_uuid(id.constData());if(one)CreateFiltersWindow(one);});
    connect(button(QStringLiteral("Дорожки"),QStringLiteral("Все дорожки и мониторинг в расширенных свойствах звука")),&QPushButton::clicked,this,[this](){on_actionAdvAudioProperties_triggered();});
    auto *vod=new QCheckBox(QStringLiteral("Не писать в VOD"),box);vod->setObjectName("MusicVod");stack->addWidget(vod);
    auto *note=new QLabel(box);note->setWordWrap(true);StudioLook::style(note,"color:#97a6b2;font-size:12px;");stack->addWidget(note);
    auto sync=[mute,vod,note,id](){
        auto *now=StudioMusicLink::engine().data();OBSSourceAutoRelease one=obs_get_source_by_uuid(id.constData());
        if(!now||!one)return;
        const bool silent=obs_source_muted(one);
        mute->setText(silent?QStringLiteral("Без звука"):QStringLiteral("Звук"));mute->setEnabled(!now->stop.on);
        vod->setChecked(now->vod);
        const int track=now->vodTrack?now->vodTrack():0;
        note->setText(now->stop.on?QStringLiteral("Аварийная остановка: включите звук на вкладке «Музыка»."):
            !now->vod?QString():!track?QStringLiteral("В настройках эфира OBS не включена дорожка Twitch VOD."):QStringLiteral("Дорожка %1 без музыки. Если её пишет и локальная запись, музыки не будет и там.").arg(track));
        note->setVisible(!note->text().isEmpty());
    };
    connect(mute,&QPushButton::clicked,box,[this,id,sync](){OBSSourceAutoRelease one=obs_get_source_by_uuid(id.constData());if(one)obs_source_set_muted(one,!obs_source_muted(one));SaveProject();sync();});
    connect(vod,&QCheckBox::clicked,box,[sync](bool on){if(auto *now=StudioMusicLink::engine().data())now->setVod(on);sync();});
    auto *pulse=new QTimer(box);connect(pulse,&QTimer::timeout,box,sync);pulse->start(500);sync();
    return box;
};
matrixSlot->setWidget(matrix);
AddDockWidget(matrixDock,Qt::BottomDockWidgetArea);
matrixDock->hide();
auto *pageHost=new QFrame(this);
pageHost->setObjectName("StudioPage");
pageHost->setAttribute(Qt::WA_StyledBackground);
pageHost->setAttribute(Qt::WA_NativeWindow);
pageHost->hide();
StudioLook::style(pageHost,"QFrame#StudioPage{background:#0d1116;border:1px solid #2b343d;border-radius:0;} QFrame#StudioPage QLabel{color:#eef4f8;} QFrame#StudioPage QPushButton,QFrame#StudioPage QComboBox{background:#303a45;border-radius:9px;border:1px solid #36414b;padding:7px;color:#eef4f8;} QFrame#StudioPage QPushButton:hover{border-color:#4cecc8;} QScrollArea{border:0;}");
auto *pageLayout=new QVBoxLayout(pageHost);
StudioLook::density(pageLayout,10,8);
auto *pageTop=new QHBoxLayout;
auto *backPage=new QPushButton(QStringLiteral("‹   Эфир"));
auto *floatPage=new QPushButton(QStringLiteral("В отдельное окно   ↗"));
pageTop->addWidget(backPage);pageTop->addStretch();auto *voicePage=new QPushButton(QStringLiteral("Голосовая команда"));
pageTop->addWidget(voicePage);
pageTop->addWidget(floatPage);
pageLayout->addLayout(pageTop);
auto *pageName=new QLabel(pageHost);
StudioLook::style(pageName,"font-weight:700;font-size:18px;color:#4cecc8;");
pageName->setTextFormat(Qt::PlainText);
pageTop->insertWidget(1,pageName);
pageName->setWordWrap(true);
new StudioLook::LayoutWatch(pageHost,pageTop,[pageTop](int width){
    pageTop->setSpacing(StudioLook::metric(10,14,6));
    pageTop->setDirection(width<555?QBoxLayout::TopToBottom:QBoxLayout::LeftToRight);
});
floatPage->setText(QStringLiteral("Открыть док-панель  ↗"));
floatPage->setObjectName("StudioOpenDock");
auto *pages=new QSplitter(Qt::Horizontal,pageHost);
pageLayout->addWidget(pages,1);
auto *webStack=new QStackedWidget(pageHost);
webStack->setObjectName("StudioEmbeddedPages");
auto *waiting=new QLabel(QStringLiteral("Загрузка…"),webStack);
waiting->setAlignment(Qt::AlignCenter);
webStack->addWidget(waiting);
webStack->hide();
pageLayout->addWidget(webStack,1);
auto *musicOptions=new QPushButton(QStringLiteral("Настройки музыки"));
pageTop->insertWidget(3,musicOptions);
musicOptions->hide();
auto *pageTimer=new QTimer(pageHost);
auto positionPage=[this,pageHost,rail,headBar]() {
    const int left=rail->geometry().right()+1, top=headBar->geometry().bottom()+1;
    const auto *bar=statusBar();
    const int bottom=bar && bar->isVisible()?bar->geometry().top():height();
    const QRect r(left,top,qMax(1,width()-left),qMax(1,bottom-top));
    if(pageHost->geometry()!=r)pageHost->setGeometry(r);

};
connect(pageTimer,&QTimer::timeout,pageHost,positionPage);
// Keep each browser inside its original dock. The CEF bridge validates its ancestry.
struct BorrowedStudioDock {
    QPointer<QDockWidget> dock;
    QDockWidget::DockWidgetFeatures features;
    Qt::DockWidgetArea area;
    bool floating,shown;
    QRect geometry;
};
auto borrowed=std::make_shared<std::vector<BorrowedStudioDock>>();
auto closePage=[this,pageHost,pageTimer,borrowed,webStack,pages,floatPage,musicOptions]() {
    webStack->hide();pages->setVisible(false);floatPage->setEnabled(true);musicOptions->hide();
    pageTimer->stop();
    pageHost->hide();
    if(pageHost->property("restoreLiveMixer").toBool()){
        pageHost->setProperty("restoreLiveMixer",false);
        if(auto *content=ui->mixerDock->widget())content->show();
    }
    for(const auto &item:*borrowed){
        auto *d=item.dock.data();
        if(!d)continue;
        d->hide();
        d->setParent(this,Qt::Widget);
        d->setFeatures(item.features);
        if(!restoreDockWidget(d))addDockWidget(item.area==Qt::NoDockWidgetArea?Qt::RightDockWidgetArea:item.area,d);
        d->setFloating(item.floating);
        if(item.floating)d->setGeometry(item.geometry);
        d->setVisible(item.shown);
    }
    borrowed->clear();
};
auto showPage=[this,borrowed,pages,pageHost,positionPage,closePage,pageTimer,pageName,voicePage](QString title,QList<QDockWidget *> docks){
    closePage();
    voicePage->setVisible(title==QStringLiteral("Автоклипы"));
    pageName->setText(title);
    for(auto *d:docks){
        if(!d)continue;
        borrowed->push_back({d,d->features(),dockWidgetArea(d),d->isFloating(),!d->isHidden(),d->geometry()});
        d->hide();
        if(d->isFloating())d->setFloating(false);
        removeDockWidget(d);
        d->setParent(pages,Qt::Widget);
        d->setFeatures(QDockWidget::NoDockWidgetFeatures);
        pages->addWidget(d);
        d->show();
    }
    if(borrowed->empty())return;
    // Only hide the live UI. The source audio and monitor routing keep running.
    auto *liveContent=ui->mixerDock->widget();
    if(liveContent && !ui->mixerDock->isFloating() && !liveContent->isHidden()){
        pageHost->setProperty("restoreLiveMixer",true);
        liveContent->hide();
    }
    pages->show();
    positionPage();
    pageHost->show();pageHost->raise();
    pageTimer->start(125);
};
auto openPage=[showPage](QDockWidget *d){
    if(d)showPage(d->windowTitle(),{d});
};
connect(voicePage,&QPushButton::clicked,pageHost,[openPage,panel,body,scrollStudio](){
    openPage(panel);
    QTimer::singleShot(0,body,[body,scrollStudio](){
        if(auto *listen=body->findChild<QCheckBox *>("StudioVoiceClips")){
            scrollStudio->ensureWidgetVisible(listen,20,110);
            listen->setFocus();
        }
    });
});
auto showEmbedded=[this,pageHost,webStack,waiting,pages,borrowed,closePage,positionPage,pageTimer,pageName,voicePage,floatPage,musicOptions](QDockWidget *dock,QString title){
    if(!borrowed->empty())closePage();
    pages->hide();
    pageName->setText(title);
    voicePage->setVisible(title==QStringLiteral("Автоклипы"));
    musicOptions->setVisible(dock&&dock->property("studioMusic").toBool());
    floatPage->setEnabled(dock!=nullptr);
    if(dock&&webStack->indexOf(dock)<0){
        dock->hide();
        removeDockWidget(dock);
        dock->setParent(webStack,Qt::Widget);
        auto *blank=new QWidget(dock);
        blank->setFixedHeight(0);
        dock->setTitleBarWidget(blank);
        dock->toggleViewAction()->setVisible(false);
        webStack->addWidget(dock);
    }
    webStack->setCurrentWidget(dock?static_cast<QWidget *>(dock):waiting);
    webStack->show();
    if(dock)dock->show();
    auto *liveContent=ui->mixerDock->widget();
    if(liveContent&&!ui->mixerDock->isFloating()&&!liveContent->isHidden()){
        pageHost->setProperty("restoreLiveMixer",true);
        liveContent->hide();
    }
    positionPage();
    pageHost->show();pageHost->raise();
    pageTimer->start(125);
};
auto releaseEmbedded=[this,webStack](QDockWidget *dock){
    dock->hide();
    webStack->removeWidget(dock);
    auto *blank=dock->titleBarWidget();
    dock->setTitleBarWidget(nullptr);
    if(blank)blank->deleteLater();
    dock->toggleViewAction()->setVisible(true);
    dock->setParent(this,Qt::Widget);
    addDockWidget(Qt::RightDockWidgetArea,dock);
    dock->hide();
};
auto epoch=std::make_shared<unsigned>();
connect(railGroup,&QButtonGroup::buttonPressed,pageHost,[closePage,epoch,webStack](QAbstractButton *key){++*epoch;if(!key->property("studioInline").toBool()||webStack->isHidden())closePage();});
connect(backPage,&QPushButton::clicked,pageHost,[homeKey](){homeKey->click();});
connect(floatPage,&QPushButton::clicked,pageHost,[this,closePage,borrowed,homeKey,epoch,webStack,releaseEmbedded](){
    QPointer<QDockWidget> target;
    if(!webStack->isHidden()){
        target=qobject_cast<QDockWidget *>(webStack->currentWidget());
        if(target)releaseEmbedded(target);
    }else if(!borrowed->empty())target=borrowed->front().dock;
    if(!target)return;
    ++*epoch;
    closePage();homeKey->setChecked(true);
    target->setFloating(true);
    target->resize(qMin(width()-45,1180),qMin(height()-65,720));
    target->move(mapToGlobal(QPoint(24,22)));target->show();target->raise();
});
auto *sceneKey=nav(1,QStringLiteral("Сцены"),QStringLiteral("Редактор сцены"),[this,showPage,inspector]() {
    showPage(QStringLiteral("Сцены"),{ui->scenesDock,ui->sourcesDock,inspector});
});
sceneKey->setObjectName("StudioScenesKey");
nav(9,QStringLiteral("Источники"),QStringLiteral("Управление источниками"),[this,showPage,inspector](){
    showPage(QStringLiteral("Источники"),{ui->sourcesDock,inspector});
});
auto *mixKey=nav(2,QStringLiteral("Микшер"),QStringLiteral("Микшер • Я слышу, зрители, запись"),[openPage,matrixDock](){openPage(matrixDock);});
mixKey->setObjectName("StudioMixerKey");
auto *deckKey=nav(3,QStringLiteral("Пульт"),QStringLiteral("Пульт и макросы"),[openPage,deck](){openPage(deck);});
deckKey->setObjectName("StudioDeckKey");
#ifdef BROWSER_AVAILABLE
*studioWebPage=[showEmbedded,musicTitles](QDockWidget *dock){
    if(!dock)return;
    const auto title=dock->windowTitle();
    dock->setProperty("studioMusic",musicTitles.contains(title));
    showEmbedded(dock,title);
};
#endif
auto *studioWindows=new StudioDockPolicy(this);
studioWindows->beforeClose=[closePage,releaseEmbedded,webStack](){
    closePage();
    while(webStack->count()>1){
        auto *dock=qobject_cast<QDockWidget *>(webStack->widget(1));
        if(!dock)break;
        releaseEmbedded(dock);
    }
};
studioWindows->relayout=[pageHost,positionPage](){if(pageHost->isVisible())positionPage();};
installEventFilter(studioWindows);
