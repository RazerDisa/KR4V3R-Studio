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
matrixSlot->setWidget(matrix);
AddDockWidget(matrixDock,Qt::BottomDockWidgetArea);
matrixDock->hide();
auto *pageHost=new QFrame(this);
pageHost->setObjectName("StudioPage");
pageHost->setAttribute(Qt::WA_StyledBackground);
pageHost->setAttribute(Qt::WA_NativeWindow);
pageHost->hide();
pageHost->setStyleSheet("QFrame#StudioPage{background:#0d1116;border:1px solid #263139;border-radius:12px;} QFrame#StudioPage QLabel{color:#eaf1f6;} QFrame#StudioPage QPushButton,QFrame#StudioPage QComboBox{background:#1b242c;border-radius:7px;border:1px solid #35424a;padding:7px;color:#eff8fa;} QFrame#StudioPage QPushButton:hover{border-color:#48efc4;} QScrollArea{border:0;}");
auto *pageLayout=new QVBoxLayout(pageHost);
pageLayout->setContentsMargins(10,8,10,8);
auto *pageTop=new QHBoxLayout;
auto *backPage=new QPushButton(QStringLiteral("‹   Эфир"));
auto *floatPage=new QPushButton(QStringLiteral("В отдельное окно   ↗"));
pageTop->addWidget(backPage);pageTop->addStretch();pageTop->addWidget(floatPage);
pageLayout->addLayout(pageTop);
auto *pages=new QStackedWidget(pageHost);
pageLayout->addWidget(pages,1);
auto *pageTimer=new QTimer(pageHost);
auto positionPage=[this,pageHost,rail,headBar]() {
    const int left=rail->geometry().right()+5, top=headBar->geometry().bottom()+5;
    const QRect r(left,top,width()-left-5,height()-top-26);
    if(pageHost->geometry()!=r)pageHost->setGeometry(r);
};
connect(pageTimer,&QTimer::timeout,pageHost,positionPage);
auto closePage=[pageHost,pageTimer,pages,matrix,matrixSlot,deckScroll]() {
    auto *w=pages->currentWidget();
    if(!w)return;
    pageTimer->stop();
    pageHost->hide();
    pages->removeWidget(w);
    auto *owner=w==matrix?matrixSlot:deckScroll;
    owner->setWidget(w);
    w->show();
};
auto openPage=[pages,pageHost,positionPage,closePage,pageTimer,matrixDock,deck,matrixSlot,deckScroll](bool mixer) {
    closePage();
    auto *dockWidget=mixer?matrixDock:deck;
    auto *owner=mixer?matrixSlot:deckScroll;
    dockWidget->hide();
    auto *page=owner->takeWidget();
    if(!page)return;
    pages->addWidget(page);
    positionPage();
    pageHost->show();pageHost->raise();page->show();
    pageTimer->start(125);
};
connect(railGroup,&QButtonGroup::buttonPressed,pageHost,[closePage](QAbstractButton *){closePage();});
connect(backPage,&QPushButton::clicked,pageHost,[homeKey,closePage](){closePage();homeKey->click();});
connect(floatPage,&QPushButton::clicked,pageHost,[this,closePage,pages,matrix,matrixDock,deck](){
    auto *target=pages->currentWidget()==matrix?matrixDock:deck;
    closePage();target->setFloating(true);
    target->resize(qMin(width()-45,1180),qMin(height()-65,720));
    target->move(mapToGlobal(QPoint(24,22)));target->show();target->raise();
});
for(auto *dockWidget:{matrixDock,deck})connect(dockWidget,&QDockWidget::visibilityChanged,pageHost,[closePage,pageHost](bool shown){
    if(shown&&pageHost->isVisible())closePage();
});
auto *mixKey=nav(2,QStringLiteral("Микшер"),QStringLiteral("Микшер • Я слышу, зрители, запись"),[openPage](){openPage(true);});
mixKey->setObjectName("StudioMixerKey");
auto *deckKey=nav(3,QStringLiteral("Пульт"),QStringLiteral("Пульт и макросы"),[openPage](){openPage(false);});
deckKey->setObjectName("StudioDeckKey");
