// Native Studio shell. Keep OBS actions, render surface and dock ownership intact.
panel->setWindowTitle(QStringLiteral("Сервисы"));
deck->setWindowTitle(QStringLiteral("Пульт"));
ui->scenesDock->setWindowTitle(QStringLiteral("Сцены"));
ui->sourcesDock->setWindowTitle(QStringLiteral("Источники"));
ui->mixerDock->setWindowTitle(QStringLiteral("Микшер звука"));
ui->transitionsDock->setWindowTitle(QStringLiteral("Переходы"));
controlsDock->setWindowTitle(QStringLiteral("Управление"));
StudioLook::style(this,styleSheet() + QStringLiteral(R"QSS(
QMainWindow { background:#0b0f14; }
QDockWidget QPushButton {border-radius:9px;padding:7px;background:#303a45;border:1px solid #36414b;color:#eef4f8;}
QDockWidget QPushButton:hover {border-color:#4cecc8;}
QDockWidget QToolBar{background:#151b22;border:0;}
QDockWidget QToolButton:hover {background:#3b4855;}
QDockWidget QToolButton{padding:4px;border-radius:9px;}
QMainWindow::separator { background:#0b0f14; width:6px; height:6px; }
QMainWindow::separator:hover { background:#1b423d; }
QDockWidget { color:#eef4f8; background:#151b22; border:1px solid #2b343d; }
QDockWidget::title { background:#1b242d; padding:10px 12px; text-align:left;font-size:15px;font-weight:bold;border-top-left-radius:9px;border-top-right-radius:9px; }
QDockWidget QAbstractItemView { background:#151b22; alternate-background-color:#1b242d;
 color:#eef4f8; selection-background-color:#1b423d; selection-color:#4cecc8; border:none; }
QDockWidget QAbstractItemView::item:hover { background:#303a45; }
QDockWidget QAbstractItemView::item:selected { background:#1b423d; color:#80f5da; }
QTabBar::tab { background:#151b22; color:#c3ced6; padding:7px; border-bottom:2px solid #2b343d; }
QTabBar::tab:selected { background:#1b423d; color:#4cecc8; border-bottom:2px solid #4cecc8; }
QToolBar#StudioTop, QToolBar#StudioRail { background:#0d1116; border:none; spacing:2px; padding:4px; }
QWidget#StudioHead { background:#0d1116; color:#c3ced6; }
QWidget#StudioHead QLabel { background:transparent; color:#c3ced6; }
QWidget#StudioHead QPushButton, QWidget#StudioHome QPushButton {
 background:#303a45; color:#eef4f8; border:1px solid #36414b; border-radius:9px; padding:7px 11px; }
QWidget#StudioHead QPushButton:hover, QWidget#StudioHome QPushButton:hover { background:#3b4855; border-color:#4cecc8; }
QWidget#StudioHead QPushButton:disabled { color:#66737e; }
QWidget#StudioHome {background:#151b22; color:#eef4f8;}
QWidget#StudioHome QLabel {background:transparent;color:#c3ced6;}
QToolBar#StudioRail QToolButton {background:transparent;color:#c3ced6;border:none;border-radius:9px;padding:5px;}
QToolBar#StudioRail QToolButton:hover {background:#3b4855;color:white;}
QToolBar#StudioRail QToolButton:checked {background:#1b423d;color:#4cecc8;border:1px solid #4cecc8;border-left:4px solid #4cecc8;}
QToolBar#StudioRail {background:#0d1116;border-right:1px solid #2b343d;spacing:4px;}
QToolBar#StudioTop {background:#0d1116;border-bottom:1px solid #2b343d;}
QToolBar#StudioRail QScrollArea, QToolBar#StudioRail QWidget#StudioRailList {background:#0d1116;border:0;}
QFrame#contextContainer {background:#151b22;border:1px solid #2b343d;border-radius:9px;}
QFrame#contextContainer QLabel {background:transparent;color:#c3ced6;}
QFrame#contextContainer QPushButton {background:#303a45;color:#eef4f8;border:1px solid #36414b;border-radius:9px;}
QFrame#contextContainer QPushButton:hover {background:#3b4855;border-color:#4cecc8;}
QFrame#contextContainer QPushButton:disabled {background:#1d252d;border-color:#1d252d;color:#66737e;}
QWidget#StudioHead {background:#0d1116;font-size:15px;}
QWidget#StudioHead QPushButton {font-weight:600;padding:8px 13px;}
QWidget#StudioHome QPushButton {min-height:20px;}
QWidget#StudioHome QLineEdit {background:#0b0f14;border:1px solid #36414b;border-radius:8px;padding:10px;color:white;}
QDockWidget QAbstractItemView {font-size:14px;}
QDockWidget::title {font-size:17px;background:#151b22;}
QDockWidget {border-radius:8px;background:#0d1116;}
/* Preserve source colors, native indicators and calibrated meter colors. */
QDockWidget#sourcesDock SourceTree, QDockWidget#scenesDock SceneTree {background:#151b22;border:0;}
QDockWidget#sourcesDock SourceTree::item {border:1px solid transparent;border-radius:6px;}
QDockWidget#sourcesDock SourceTree::item:selected {border-color:#4cecc8;background:#1b423d;}
QDockWidget#sourcesDock SourceTree::item:hover:!selected {background:#1b242d;border-color:#36414b;}
QDockWidget#sourcesDock SourceTreeItem QCheckBox:hover {background:#36414b;border-radius:4px;}
QDockWidget#sourcesDock SourceTreeItem QCheckBox:focus {background:#1b423d;}
QToolBar#scenesToolbar, QToolBar#sourcesToolbar {border-top:1px solid #2b343d;background:#151b22;padding:2px;spacing:2px;}
QToolBar#scenesToolbar QToolButton, QToolBar#sourcesToolbar QToolButton {padding:3px;border:1px solid transparent;border-radius:6px;}
QToolBar#scenesToolbar QToolButton:hover, QToolBar#sourcesToolbar QToolButton:hover {background:#303a45;border-color:#36414b;}
QToolBar#scenesToolbar QToolButton:pressed, QToolBar#sourcesToolbar QToolButton:pressed {background:#1b423d;border-color:#4cecc8;}
QDockWidget#mixerDock QWidget#hVolumeWidgets, QDockWidget#mixerDock QWidget#vVolumeWidgets {background:#0d1116;}
QDockWidget#mixerDock VolumeControl {background:#151b22;border:1px solid #2b343d;border-radius:9px;}
QDockWidget#mixerDock VolumeControl:hover {border-color:#36414b;background:#1b242d;}
QDockWidget#mixerDock VolumeControl QLabel#volLabel {color:#80f5da;font-weight:600;background:transparent;}
QDockWidget#mixerDock VolumeControl VolumeName {color:#eef4f8;font-weight:600;}
QDockWidget#mixerDock VolumeControl QLabel[class~="mixer-category"] {color:#97a6b2;background:transparent;}
QDockWidget#mixerDock VolumeSlider::groove:vertical {width:6px;border-radius:3px;background:#303a45;}
QDockWidget#mixerDock VolumeSlider::handle:vertical {height:13px;margin:0 -4px;border-radius:6px;background:#eef4f8;}
QDockWidget#mixerDock VolumeSlider::handle:hover, QDockWidget#mixerDock VolumeSlider::handle:pressed {background:#80f5da;}
QDockWidget#mixerDock VolumeSlider::handle:disabled {background:#66737e;}
QDockWidget#mixerDock QToolButton:hover {background:#303a45;}
QTabBar::tab:hover:!selected {background:#303a45;color:#eef4f8;}
QToolBar#StudioRail QToolButton:pressed, QDockWidget QPushButton:pressed, QFrame#contextContainer QPushButton:pressed {background:#1b423d;color:#80f5da;}
QToolBar#StudioRail QToolButton:focus, QDockWidget QPushButton:focus, QFrame#contextContainer QPushButton:focus {border:1px solid #4cecc8;}
QDockWidget QPushButton:disabled, QToolBar#StudioRail QToolButton:disabled {color:#97a6b2;background:#1d252d;}
)QSS"));
StudioLook::style(ui->scenes,QStringLiteral("QListWidget::item:hover:!selected {background:#1b242d;border-color:#36414b;} QListWidget::item:selected {border:1px solid #4cecc8;background:#1b423d;} QListWidget::item { padding:5px; border:1px solid #2b343d; border-radius:8px; margin:3px; font-size:14px; }"));
auto *headBar = new QToolBar(QStringLiteral("Строка эфира"), this);
headBar->setObjectName("StudioTop");
headBar->setMovable(false);
headBar->setFloatable(false);
headBar->toggleViewAction()->setVisible(false);
addToolBar(Qt::TopToolBarArea, headBar);
auto *headRow = new QWidget(headBar);
headRow->setObjectName("StudioHead");
headRow->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
auto *headLayout = new QHBoxLayout(headRow);
headLayout->setContentsMargins(12,6,12,6);
headLayout->setSpacing(10);
headBar->addWidget(headRow);
auto *brandMark=new QLabel(headRow);
QPixmap brandLogo(76,76);brandLogo.fill(Qt::transparent);
{
    QPainter draw(&brandLogo);draw.setRenderHint(QPainter::Antialiasing);
    draw.setPen(QPen(QColor("#4cecc8"),10,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
    draw.drawLine(11,8,11,68);draw.drawLine(11,68,67,38);draw.drawLine(67,38,11,8);
}
brandLogo.setDevicePixelRatio(2);brandMark->setPixmap(brandLogo);
headLayout->addWidget(brandMark);
auto *studioBrand = new QLabel(QStringLiteral("KR4V3R <span style='color:#4cecc8'>Studio</span>"),headRow);
StudioLook::style(studioBrand,"font: bold 23px 'Segoe UI'; color:#eef4f8;");
headLayout->addWidget(studioBrand);
headLayout->addSpacing(12);
auto *channelBadge=new QPushButton(headRow);
channelBadge->setText(QStringLiteral("Twitch  ▾"));
channelBadge->setIconSize(QSize(30,30));
headLayout->addWidget(channelBadge);
auto *watchers=new QLabel(headRow);
auto *connection=new QLabel(QStringLiteral("○  Twitch"),headRow);
auto *sceneBadge = new QLabel(headRow);
sceneBadge->setTextFormat(Qt::PlainText);
sceneBadge->setMinimumWidth(0);
sceneBadge->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
headLayout->addWidget(sceneBadge,1);
auto *fpsBadge = new QLabel(headRow);
headLayout->addWidget(fpsBadge);
auto *liveBadge = new QLabel(headRow);
headLayout->addWidget(liveBadge);headLayout->addWidget(watchers);headLayout->addWidget(connection);
auto *btnRec = new QPushButton(headRow);
auto *btnLive = new QPushButton(headRow);
headLayout->addWidget(btnRec);
headLayout->addWidget(btnLive);
connect(btnRec, &QPushButton::clicked, this, [this]() { RecordActionTriggered(); });
connect(btnLive, &QPushButton::clicked, this, [this]() { StreamActionTriggered(); });
auto *beat = new QTimer(headRow);
beat->setInterval(1000);
auto updateHead = [this, headRow, sceneBadge, fpsBadge, liveBadge, btnRec, btnLive,
                   channelBadge,connection,watchers,prefs,elapsedStudio=QElapsedTimer(), stateStudio=-1]() mutable {
    if (!outputHandler || isMinimized() || !isVisible()) return;
    const bool liveNow = StreamingActive();
    const auto accountStatus=qApp->property("studioUser").toMap();
    const auto account=accountStatus.value("name").toString();
    const auto login=account.isEmpty()?prefs->value("workspace/channel").toString():account;
    if(channelBadge->property("displayLogin").toString()!=login||channelBadge->icon().isNull()){
        channelBadge->setProperty("displayLogin",login);
        QPixmap portrait(64,64);portrait.fill(Qt::transparent);
        QPainter pen(&portrait);pen.setRenderHint(QPainter::Antialiasing);
        pen.setBrush(QColor("#1b423d"));pen.setPen(QPen(QColor("#4cecc8"),3));pen.drawEllipse(2,2,60,60);
        QFont initials("Segoe UI");initials.setBold(true);initials.setPixelSize(27);pen.setFont(initials);
        pen.drawText(portrait.rect(),Qt::AlignCenter,login.isEmpty()?"?":login.left(2).toUpper());pen.end();
        channelBadge->setIcon(QIcon(portrait));
    }
    channelBadge->setText((login.isEmpty()?QStringLiteral("Канал"):login.left(18))+QStringLiteral("  ▾"));
    channelBadge->setVisible(headRow->width()>860);
    connection->setVisible(headRow->width()>1020);
    connection->setText(accountStatus.value("online").toBool()?QStringLiteral("<font color='#4cecc8'>●</font> Twitch"):QStringLiteral("○ Twitch"));
    watchers->setVisible(headRow->width()>1130 && liveNow && !accountStatus.value("viewers").isNull() && prefs->value("workspace/audience",false).toBool());
    watchers->setText(QString::number(accountStatus.value("viewers").toInt())+QStringLiteral(" зрителей"));
    const bool recNow = RecordingActive();
    const bool busy = streamingStarting || streamingStopping;
    if (liveNow && !elapsedStudio.isValid()) elapsedStudio.start();
    if (!liveNow) elapsedStudio.invalidate();
    const auto secs = liveNow ? elapsedStudio.elapsed()/1000 : 0;
    const auto time = QStringLiteral("%1:%2:%3").arg(secs/3600,2,10,QChar('0')).arg((secs/60)%60,2,10,QChar('0')).arg(secs%60,2,10,QChar('0'));
    const auto activeScene = GetCurrentSceneSource();
    if (activeScene) {
        const auto label = (IsPreviewProgramMode() ? QStringLiteral("Предпросмотр  /  ") : QStringLiteral("Сцена  /  ")) +
            QString::fromUtf8(obs_source_get_name(activeScene));
        sceneBadge->setText(sceneBadge->fontMetrics().elidedText(label,Qt::ElideRight,sceneBadge->width()));
    } else sceneBadge->clear();
    fpsBadge->setVisible(headRow->width() >= 780);
    fpsBadge->setText(QString::number(obs_get_active_fps(),'f',1) + " FPS");
    liveBadge->setText(busy ? (streamingStarting ? QStringLiteral("Запуск…") : QStringLiteral("Остановка…")) :
        (liveNow ? QStringLiteral("●  В ЭФИРЕ   ") + time : QStringLiteral("○  Вне эфира")));
    const int flags = 8*int(!StudioTwitchSlot().isEmpty()) + int(liveNow) + 2*int(recNow) + 4*int(busy);
    if (stateStudio != flags) {
        btnLive->setEnabled(!busy);
        btnLive->setText(liveNow ? QStringLiteral("Завершить эфир") : (StudioTwitchSlot().isEmpty()?QStringLiteral("Начать эфир"):QStringLiteral("Эфир Twitch")));
        btnRec->setText(recNow ? QStringLiteral("■  Стоп записи") : QStringLiteral("●  Запись"));
        StudioLook::style(btnLive,liveNow ? "QPushButton {color:#eef4f8;border:2px solid #4cecc8;background:#303a45;}" :
            "QPushButton {background:#4cecc8;color:#07211c;font-weight:bold;} QPushButton:hover {background:#80f5da;}");
        StudioLook::style(liveBadge,liveNow ? "QLabel {background:#a81d38;color:white;padding:6px;border-radius:5px;font-weight:bold;}" :
            "QLabel {color:#97a6b2;padding:6px;}");
        StudioLook::style(btnRec,recNow ? "QPushButton {color:#ff808d;}" : "");
        stateStudio = flags;
    }
};
updateHead();
connect(beat, &QTimer::timeout, headRow, updateHead);
beat->start();

auto *homeDock = new QDockWidget(QStringLiteral("Чат"), this);
homeDock->setObjectName("StudioQuick");
auto *home = new QWidget(homeDock);
home->setObjectName("StudioHome");
// The buttons scroll: otherwise they do not let the main window fit a 768 pixel high screen.
auto *homeScroll = new QScrollArea(homeDock);
homeScroll->setObjectName("StudioHomeScroll");
homeScroll->setFrameShape(QFrame::NoFrame);
homeScroll->setWidgetResizable(true);
homeScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
homeScroll->setMinimumHeight(120);
homeScroll->setWidget(home);
homeDock->setWidget(homeScroll);
auto *homeLayout = new QVBoxLayout(home);
StudioLook::density(homeLayout,12,9);
auto *homeTitle = new QLabel(QStringLiteral("<b style='font-size:18px;color:#eef4f8'>Чат Twitch</b>"), home);
homeLayout->addWidget(homeTitle);
auto *channelBox = new QLineEdit(home);
channelBox->setMaxLength(25);
channelBox->setPlaceholderText(QStringLiteral("Логин канала"));
channelBox->setText(prefs->value("workspace/channel").toString());
StudioLook::style(channelBox,"QLineEdit {background:#0b0f14;color:white;border:1px solid #36414b;border-radius:8px;padding:8px;} QLineEdit:focus {border-color:#4cecc8;}");
homeLayout->addWidget(channelBox);
auto quickButton = [home,homeLayout](const QString &caption, auto callback) {
    auto *button = new QPushButton(caption, home);
    homeLayout->addWidget(button);
    QObject::connect(button, &QPushButton::clicked, home, callback);
    return button;
};
auto showDockStudio = [](QDockWidget *widget) {
    widget->show();
    widget->raise();
    if (widget->isFloating()) widget->activateWindow();
};
#ifdef BROWSER_AVAILABLE
auto showChat = [this,channelBox,homeDock,prefs,openStudioDock]() {
    if(qApp->property("studioNoBrowser").toBool()){statusBar()->showMessage(QStringLiteral("Веб-чат отключён в настройках"),4500);return;}
    const auto login = channelBox->text().trimmed().toLower();
    if (!QRegularExpression("^[a-z0-9_]{1,25}$").match(login).hasMatch()) {
        channelBox->setFocus();
        QMessageBox::information(this,QStringLiteral("Чат Twitch"),QStringLiteral("Введите логин канала без @. Допустимы латинские буквы, цифры и знак _. "));
        channelBox->show();
        return;
    }
    const auto dockTitle = QStringLiteral("Twitch • ") + login;
    const bool newChat = !extraBrowserDockNames.contains(dockTitle);
    openStudioDock(dockTitle, QStringLiteral("https://www.twitch.tv/popout/") + login + "/chat?popout=&darkpopout");
    const auto chatIndex = extraBrowserDockNames.indexOf(dockTitle);
    if (chatIndex < 0 || chatIndex >= extraBrowserDocks.size()) return;
    auto *chat = extraBrowserDocks.at(chatIndex).get();
    if (newChat) {
        chat->setFloating(false);
        tabifyDockWidget(homeDock,chat);
    }
    chat->show();
    chat->raise();
    prefs->setValue("workspace/channel",login);
};
auto *startChat=quickButton(QStringLiteral("Открыть чат Twitch"), showChat);
StudioLook::style(startChat,"QPushButton{background:#4cecc8;color:#07211c;font-weight:600;border:0;padding:9px;}QPushButton:hover{background:#80f5da;}");
connect(channelBadge,&QPushButton::clicked,home,[homeDock,showDockStudio,channelBox](){showDockStudio(homeDock);channelBox->setFocus();});
auto *countOption=new QCheckBox(QStringLiteral("Число зрителей в шапке"),home);
countOption->setChecked(prefs->value("workspace/audience",false).toBool());
homeLayout->addWidget(countOption);
connect(countOption,&QCheckBox::toggled,home,[prefs](bool on){prefs->setValue("workspace/audience",on);});
connect(channelBox,&QLineEdit::returnPressed,home,showChat);
#else
channelBox->setEnabled(false);
#endif
homeLayout->addSpacing(8);
auto *quickTitle=new QLabel(QStringLiteral("Быстрые действия"),home);
StudioLook::style(quickTitle,"font-weight:600;font-size:16px;color:#eef4f8;border-top:1px solid #2b343d;padding-top:12px;");
homeLayout->addWidget(quickTitle);
quickButton(QStringLiteral("Снимок эфира"), [this]() { ScreenshotProgram(); });
auto *modeButton = quickButton(QStringLiteral("Режим студии"), [this]() { TogglePreviewProgramMode(); });
modeButton->setCheckable(true);
modeButton->setChecked(IsPreviewProgramMode());
connect(this,&OBSBasic::PreviewProgramModeChanged,modeButton,&QPushButton::setChecked);
auto *replayQuick=quickButton(QStringLiteral("Сохранить повтор"), [this]() {
    if (ReplayBufferActive()) ReplayBufferSave();
    else QMessageBox::information(this,QStringLiteral("Повтор"),QStringLiteral("Сначала запустите буфер повтора в разделе «Управление»."));
});
quickButton(QStringLiteral("Мониторинг и сервисы"), [panel,showDockStudio,reloadStudio]() {reloadStudio();showDockStudio(panel);});
quickButton(QStringLiteral("Переходы"), [this,showDockStudio]() { showDockStudio(ui->transitionsDock); });
quickButton(QStringLiteral("Управление"), [this,showDockStudio]() { showDockStudio(controlsDock); });
homeLayout->addStretch();
AddDockWidget(homeDock, Qt::RightDockWidgetArea);

auto *rail = new QToolBar(QStringLiteral("Разделы студии"),this);
rail->setObjectName("StudioRail");
rail->setMovable(false);
rail->setFloatable(false);
rail->toggleViewAction()->setVisible(false);
addToolBar(Qt::LeftToolBarArea,rail);
auto *sectionScroll=new QScrollArea(rail);
sectionScroll->setFrameShape(QFrame::NoFrame);
sectionScroll->setWidgetResizable(true);
sectionScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
sectionScroll->setMinimumHeight(60);
sectionScroll->setSizePolicy(QSizePolicy::Fixed,QSizePolicy::Expanding);
auto *railList=new QWidget;
railList->setObjectName("StudioRailList");
auto *sectionButtons=new QVBoxLayout(railList);
sectionButtons->setContentsMargins(0,0,0,0);sectionButtons->setSpacing(2);
sectionButtons->setAlignment(Qt::AlignTop);
sectionScroll->setWidget(railList);
rail->addWidget(sectionScroll);
auto *railGroup = new QButtonGroup(rail);
// STUDIO_ICONS
for(auto *action:{ui->actionAddScene,ui->actionAddSource})action->setIcon(studioIcon(27));
for(auto *action:{ui->actionRemoveScene,ui->actionRemoveSource})action->setIcon(studioIcon(28));
for(auto *action:{ui->actionSceneUp,ui->actionSourceUp})action->setIcon(studioIcon(29));
for(auto *action:{ui->actionSceneDown,ui->actionSourceDown})action->setIcon(studioIcon(30));
ui->actionSourceProperties->setIcon(studioIcon(7));
ui->actionSceneFilters->setIcon(studioIcon(31));
auto *collapse=new QToolButton(rail);
collapse->setText(QStringLiteral("☰"));
collapse->setToolTip(QStringLiteral("Свернуть или развернуть меню"));
collapse->setFixedHeight(31);rail->addWidget(collapse);
// STUDIO_THUMBS
auto nav = [rail,railGroup,studioIcon,sectionButtons](int glyph,const QString &shortName,const QString &label,auto callback) {
    auto *key = new QToolButton(rail);
    key->setProperty("studioGlyph",glyph);
    key->setProperty("studioInline",glyph==4||glyph==5||glyph==11||(glyph>=15&&glyph<=23));
    key->setFixedSize(132,40);
    key->setAccessibleName(label);
    key->setToolTip(label);
    key->setIcon(studioIcon(glyph));
    key->setIconSize(QSize(24,24));
    key->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    StudioLook::style(key,"font: 16px 'Segoe UI';text-align:left;");
    key->setText("  "+shortName);
    key->setCheckable(true);
    railGroup->addButton(key);
    sectionButtons->addWidget(key);
    QObject::connect(key,&QToolButton::clicked,rail,callback);
    return key;
};
auto *homeKey = nav(0,QStringLiteral("Эфир"),QStringLiteral("Эфир и чат"),[this,homeDock,showDockStudio,prefs]() {
#ifdef BROWSER_AVAILABLE
    const auto login=prefs->value("workspace/channel").toString();
    const auto idx=extraBrowserDockNames.indexOf(QStringLiteral("Twitch • ")+login);
    if(!login.isEmpty()&&idx>=0&&idx<extraBrowserDocks.size()){
        showDockStudio(extraBrowserDocks[idx].get());return;
    }
#endif
    showDockStudio(homeDock);
});
homeKey->setChecked(true);
// STUDIO_EDITOR
// STUDIO_PAGES
// STUDIO_PREVIEW
nav(10,QStringLiteral("Записи"),QStringLiteral("Открыть папку записей"),[this](){ui->actionShow_Recordings->trigger();});
#ifdef BROWSER_AVAILABLE
// NATIVE_CONTROLS
auto localPanel=[openNativeSection,showEmbedded,body,openStudioDock,openPage,panel,epoch](bool donate,bool category=false,QString card={},QString caption={}){
    const QString service=donate?"donate":"panel";
    auto *worker=body->findChild<QProcess *>("StudioLocal"+service);
    auto *start=body->findChild<QPushButton *>("StudioStart"+service);
    if(!worker||!start)return;
    auto advanced=[donate,openStudioDock,category,card,caption,body](){
        if(qApp->property("studioNoBrowser").toBool()||qApp->property("studioNoNode").toBool()){
            QMessageBox::information(body,caption,QStringLiteral("Расширенная веб-панель требует Chromium и локального сервиса."));return;
        }
        auto *button=body->findChild<QPushButton *>(donate?"StudioStartdonate":"StudioStartpanel");
        auto *process=body->findChild<QProcess *>(donate?"StudioLocaldonate":"StudioLocalpanel");
        if(button&&process&&process->state()==QProcess::NotRunning)button->click();
        if(card=="glass"){openStudioDock(caption,"http://127.0.0.1:3000/glass/settings.html");return;}
        if(!card.isEmpty()){openStudioDock(caption,"http://127.0.0.1:3000/#studio-"+card);return;}
        if(category){openStudioDock(QStringLiteral("Автокатегория Twitch"),QStringLiteral("http://127.0.0.1:3000/#studio-category"));return;}
        if(donate)openStudioDock(QStringLiteral("Donate Goal"),QStringLiteral("http://localhost:3777/"));
        else openStudioDock(QStringLiteral("Stream Panel TTS"),QStringLiteral("http://127.0.0.1:3000/tts/"));
    };
    auto open=[advanced,worker,openNativeSection,card,category,donate,caption](){
        const QString key=donate?"donate":category?"category":card.isEmpty()?QStringLiteral("tts"):card;
        const QString title=!caption.isEmpty()?caption:category?QStringLiteral("Автокатегория Twitch"):donate?QStringLiteral("Сборы"):QStringLiteral("Озвучка и алерты");
        openNativeSection(worker,key,title,advanced);
    };
    if(StudioEngine::standalone()||card=="glass"||card=="timers"||card=="goals"){
        // Local sources and editor work without a running overlay server.
        open();return;
    }
    if(worker->state()==QProcess::Running&&worker->property("ready").toBool()){open();return;}
    showEmbedded(nullptr,!caption.isEmpty()?caption:category?QStringLiteral("Автокатегория Twitch"):donate?QStringLiteral("Сборы"):QStringLiteral("Озвучка и алерты"));
    if(worker->state()==QProcess::NotRunning)start->click();
    const unsigned ticket=++*epoch;

    auto *waiter=new QTimer(worker);
    connect(waiter,&QTimer::timeout,worker,[open,worker,waiter,openPage,panel,ticket,epoch,retries=50]()mutable{
        if(ticket!=*epoch){waiter->stop();waiter->deleteLater();return;}
        if(worker->state()!=QProcess::NotRunning&&!worker->property("ready").toBool()&&--retries>0)return;
        waiter->stop();waiter->deleteLater();
        if(worker->state()==QProcess::Running&&worker->property("ready").toBool())open();
        else openPage(panel);
    });
    waiter->start(200);
};
if(auto *categoryButton=body->findChild<QPushButton *>("StudioCategory"))
    connect(categoryButton,&QPushButton::clicked,body,[localPanel](){localPanel(false,true);});
auto *moreActions=new QPushButton(QStringLiteral("Пульт Stream Panel • кнопки и оверлеи"),deckBody);
keys->addWidget(moreActions,5,0,1,4);
connect(moreActions,&QPushButton::clicked,deckBody,[localPanel](){localPanel(false,false,"deck",QStringLiteral("Пульт Stream Panel"));});
nav(19,QStringLiteral("Чат OBS"),QStringLiteral("Glass Chat • оформление чата Twitch"),[localPanel](){localPanel(false,false,"glass",QStringLiteral("Glass Chat"));});
nav(20,QStringLiteral("Автоклипы"),QStringLiteral("Автоклипы, моменты и голосовая команда"),[localPanel](){localPanel(false,false,"clips",QStringLiteral("Автоклипы"));});
nav(15,QStringLiteral("Таймеры"),QStringLiteral("Таймеры и оверлеи"),[localPanel](){localPanel(false,false,"timers",QStringLiteral("Таймеры"));});
nav(16,QStringLiteral("Шаут-ауты"),QStringLiteral("Шаут-ауты и модерация"),[localPanel](){localPanel(false,false,"shout",QStringLiteral("Шаут-ауты"));});
nav(17,QStringLiteral("Цели и счётчики"),QStringLiteral("Цели и счётчики"),[localPanel](){localPanel(false,false,"goals",QStringLiteral("Цели и счётчики"));});
nav(18,QStringLiteral("Автокатегория"),QStringLiteral("Автосмена категории Twitch"),[localPanel](){localPanel(false,true);});
nav(11,QStringLiteral("TTS и алерты"),QStringLiteral("Озвучка, алерты и награды"),[localPanel](){localPanel(false);});
if(StudioEngine::standalone()){
    nav(21,QStringLiteral("Уведомления"),QStringLiteral("Фолловы, подписки, рейды, битсы, донаты и награды на стриме"),[localPanel](){localPanel(false,false,"alerts",QStringLiteral("Уведомления"));});
    nav(22,QStringLiteral("Бот чата"),QStringLiteral("Команды чата и сообщения по таймеру"),[localPanel](){localPanel(false,false,"bot",QStringLiteral("Бот чата"));});
    nav(23,QStringLiteral("Канал"),QStringLiteral("Название, категория, опросы, прогнозы, баны и награды"),[localPanel](){localPanel(false,false,"channel",QStringLiteral("Канал Twitch"));});
    nav(26,QStringLiteral("События"),QStringLiteral("Фолловы, подписки, рейды и награды • подтвердить или вернуть баллы"),[localPanel](){localPanel(false,false,"events",QStringLiteral("События"));});
    nav(24,QStringLiteral("Моменты"),QStringLiteral("Отметки эфира и клипы по вашей просьбе"),[localPanel](){localPanel(false,false,"moments",QStringLiteral("Моменты"));});
    auto *statsKey=nav(25,QStringLiteral("Аналитика"),QStringLiteral("Эфиры, зрители, фолловеры и отписки"),[localPanel](){localPanel(false,false,"stats",QStringLiteral("Статистика эфиров"));});
    auto *leaveBadge=new QPushButton(headRow);
    leaveBadge->setObjectName("StudioLeaveBadge");leaveBadge->hide();
    StudioLook::style(leaveBadge,"QPushButton{background:#303a45;color:#f1f6f9;border:1px solid #4b5a68;border-radius:8px;padding:6px 10px;font-weight:600;}QPushButton:hover{background:#3b4855;}");
    headLayout->insertWidget(headLayout->indexOf(liveBadge),leaveBadge);
    connect(leaveBadge,&QPushButton::clicked,this,[leaveBadge,statsKey](){leaveBadge->hide();leaveBadge->setProperty("names",QStringList());statsKey->click();});
    // The badge collects names until it is pressed.
    StudioEngine::automation().onUnfollow=[this,badge=QPointer<QPushButton>(leaveBadge)](QStringList names,bool windows){
        if(!badge||names.isEmpty())return;
        const auto fresh=names.size()==1?QStringLiteral("Отписка: ")+names.first():QStringLiteral("Отписок: %1").arg(names.size());
        const auto all=badge->property("names").toStringList()+names;
        badge->setProperty("names",all);
        badge->setText(badge->fontMetrics().elidedText(all.size()==1?QStringLiteral("Отписка: ")+all.first():QStringLiteral("Отписок: %1").arg(all.size()),Qt::ElideRight,240));
        badge->setToolTip(QStringList(all.mid(0,20)).join('\n')+(all.size()>20?QStringLiteral("\n…"):QString())+QStringLiteral("\n\nНажмите, чтобы открыть список"));
        badge->show();
        if(windows)SysTrayNotify(fresh+(names.size()>1?"\n"+QStringList(names.mid(0,5)).join(", ")+(names.size()>5?QStringLiteral("…"):QString()):QString()),QSystemTrayIcon::Information);
    };
}
nav(4,QStringLiteral("Сборы"),QStringLiteral("Сборы Donate Goal"),[localPanel](){localPanel(true);});
auto configureMusic=[musicDock,openPage]() {
    if(musicDock->isFloating()&&musicDock->isVisible()){
        musicDock->raise();musicDock->activateWindow();
    }else openPage(musicDock);
};
connect(musicOptions,&QPushButton::clicked,pageHost,configureMusic);
auto *musicKey=nav(5,QStringLiteral("Музыка"),QStringLiteral("Музыка и заказы"),configureMusic);
#endif
auto *statsKey=nav(6,QStringLiteral("Состояние"),QStringLiteral("Техническая статистика эфира"),[this,openPage]() {openPage(statsDock);});
Q_UNUSED(statsKey);
// PERFORMANCE_UI
nav(7,QStringLiteral("Настройки"),QStringLiteral("Настройки"),[this]() {ui->action_Settings->trigger();});

auto arrangeStudio = [this,homeDock,panel,deck,inspector]() {
    inspector->hide();inspector->setFloating(false);removeDockWidget(inspector);
    setDockCornersVertical(true);
    for (QDockWidget *w : QList<QDockWidget *>{ui->scenesDock,ui->sourcesDock,ui->mixerDock,
                                              ui->transitionsDock,controlsDock.data(),deck,panel,homeDock}) {
        w->setFloating(false);
        removeDockWidget(w);
    }
    addDockWidget(Qt::LeftDockWidgetArea,ui->scenesDock);
    splitDockWidget(ui->scenesDock,ui->sourcesDock,Qt::Vertical);
    addDockWidget(Qt::BottomDockWidgetArea,ui->mixerDock);
    addDockWidget(Qt::RightDockWidgetArea,homeDock);
    tabifyDockWidget(homeDock,panel);
    tabifyDockWidget(ui->mixerDock,deck);
    tabifyDockWidget(ui->mixerDock,ui->transitionsDock);
    tabifyDockWidget(homeDock,controlsDock);
    tabifyDockWidget(homeDock,inspector);
    inspector->hide();
    for (QDockWidget *w : QList<QDockWidget *>{ui->scenesDock,ui->sourcesDock,ui->mixerDock,
                                              ui->transitionsDock,controlsDock.data(),deck,panel,homeDock}) w->show();
    ui->mixerDock->raise();
    homeDock->raise();
    resizeDocks({ui->scenesDock,homeDock},{qBound(192,width()*18/100,325),qBound(302,width()*23/100,420)},Qt::Horizontal);
    resizeDocks({ui->scenesDock,ui->sourcesDock},{height()*44/100,height()*56/100},Qt::Vertical);
    resizeDocks({ui->mixerDock},{qBound(145,height()/4,290)},Qt::Vertical);
};
// STUDIO_LAYOUT
auto railMode=[this,railGroup,collapse,sectionScroll,sectionButtons,rail,headLayout,studioIcon](bool compact){
    const auto theme=StudioLook::current();
    const bool horizontal=theme!="Aurora", minimal=theme=="Minimal";
    const auto area=horizontal?Qt::TopToolBarArea:Qt::LeftToolBarArea;
    if(toolBarArea(rail)!=area){
        removeToolBarBreak(rail);
        removeToolBar(rail);
        if(horizontal)addToolBarBreak(area);
        addToolBar(area,rail);
        rail->show();
    }
    sectionButtons->setDirection(horizontal?QBoxLayout::LeftToRight:QBoxLayout::TopToBottom);
    sectionButtons->setAlignment(horizontal?Qt::AlignLeft:Qt::AlignTop);
    sectionScroll->setMinimumSize(0,0);
    sectionScroll->setMaximumSize(QWIDGETSIZE_MAX,QWIDGETSIZE_MAX);
    sectionScroll->setHorizontalScrollBarPolicy(horizontal?Qt::ScrollBarAsNeeded:Qt::ScrollBarAlwaysOff);
    sectionScroll->setVerticalScrollBarPolicy(horizontal?Qt::ScrollBarAlwaysOff:Qt::ScrollBarAsNeeded);
    sectionScroll->setSizePolicy(horizontal?QSizePolicy::Expanding:QSizePolicy::Fixed,
                                 horizontal?QSizePolicy::Fixed:QSizePolicy::Expanding);
    headLayout->setContentsMargins(12,minimal?3:6,12,minimal?3:6);
    const int compactWidth=qBound(33,(width()-64)/qMax(1,int(railGroup->buttons().size()))-2,minimal?36:42);
    for(auto *btn:railGroup->buttons()){
        auto *key=qobject_cast<QToolButton *>(btn);
        if(!key)continue;
        key->setIcon(studioIcon(key->property("studioGlyph").toInt()));
        const int iconSide=minimal?18:horizontal&&compact?qMin(22,compactWidth-12):22;
        key->setIconSize(QSize(iconSide,iconSide));
        key->setToolButtonStyle(compact?Qt::ToolButtonIconOnly:Qt::ToolButtonTextBesideIcon);
        if(horizontal){
            key->setFixedSize(compact?compactWidth:key->fontMetrics().horizontalAdvance(key->text())+56,minimal?32:38);
        }else key->setFixedSize(compact?50:192,qBound(28,(height()-180)/qMax(1,int(railGroup->buttons().size()))-3,42));
    }
    if(horizontal)sectionScroll->setFixedHeight(minimal?42:48);
    else sectionScroll->setFixedWidth(compact?66:208);
    collapse->setFixedWidth(horizontal?44:compact?66:208);
    sectionButtons->activate();
    sectionScroll->widget()->updateGeometry();
    QTimer::singleShot(0,sectionScroll,[sectionScroll,railGroup](){
        if(auto *active=railGroup->checkedButton())sectionScroll->ensureWidgetVisible(active,4,4);
    });
};
auto *appearance=ui->viewMenu->addMenu(QStringLiteral("Оформление Studio"));
auto *looks=new QActionGroup(appearance);
looks->setExclusive(true);
auto compactRail=[prefs](){
    return prefs->value("workspace/compact/"+StudioLook::current(),
        StudioLook::current()=="Aurora"?prefs->value("workspace/compact",true).toBool():true).toBool();
};
for(const QString &name:QStringList{"Carbon","Aurora","Minimal"}){
    auto *choice=appearance->addAction(name);
    QPixmap sample(32,32);
    sample.fill(Qt::transparent);
    {
        QPainter ink(&sample);
        ink.setRenderHint(QPainter::Antialiasing);
        ink.setPen(Qt::NoPen);
        ink.setBrush(QColor(name=="Aurora"?"#41365e":name=="Carbon"?"#344251":"#26332f"));
        ink.drawRoundedRect(0,0,32,32,7,7);
        ink.setBrush(QColor(name=="Aurora"?"#bba4ff":"#55ebca"));
        if(name=="Aurora")ink.drawRoundedRect(5,5,6,22,2,2);
        else ink.drawRoundedRect(5,5,22,name=="Minimal"?3:7,1,1);
    }
    choice->setIcon(QIcon(sample));
    looks->addAction(choice);
    choice->setCheckable(true);
    choice->setChecked(StudioLook::current()==name);
    connect(choice,&QAction::triggered,rail,[railMode,compactRail,name](){
        StudioLook::select(name);
        railMode(compactRail());
    });
}
railMode(compactRail());
connect(collapse,&QToolButton::clicked,rail,[prefs,railMode,compactRail](){
    const bool compact=!compactRail();
    prefs->setValue("workspace/compact/"+StudioLook::current(),compact);
    railMode(compact);
});
quickButton(QStringLiteral("Вернуть раскладку Studio"), [this,arrangeStudio]() {
    if (QMessageBox::question(this,QStringLiteral("Раскладка"),QStringLiteral("Вернуть стандартное расположение панелей Studio?"),
        QMessageBox::Yes|QMessageBox::No,QMessageBox::No)==QMessageBox::Yes) arrangeStudio();
});
if (!prefs->value("workspace/layout21",false).toBool()) {
    arrangeStudio();
    if(config_get_bool(App()->GetUserConfig(),"BasicWindow","VerticalVolumeControl"))toggleMixerLayout();
    prefs->setValue("workspace/layout21",true);
} else {
    const auto saved = QByteArray::fromBase64(config_get_string(App()->GetUserConfig(),"BasicWindow","DockState") ?
        config_get_string(App()->GetUserConfig(),"BasicWindow","DockState") : "");
    if (saved.isEmpty() || !restoreState(saved)) arrangeStudio();
}
// Saved OBS window state can restore the toolbar area from another theme.
railMode(compactRail());
// CI launches a clean portable profile and collects a single window-only layout check.
if (qEnvironmentVariable("KR4V3R_UI_CHECK") == "1") {
#ifdef BROWSER_AVAILABLE
    QTimer::singleShot(10000,this,[this,musicKey,providerBox,musicDock,panel,floatPage,pageHost,songList,renderQueue,songSeek,playlists]() {
        musicKey->click();

        QTimer::singleShot(500,this,[this,providerBox,musicDock,panel,floatPage,pageHost,songList,renderQueue,songSeek,playlists]() {
            if (providerBox->isVisible() && providerBox->count()==5)
                grab().save(QStringLiteral("studio-music.png"));
            if(!qEnvironmentVariableIsSet("GITHUB_ACTIONS")||!pageHost->isAncestorOf(musicDock))return;
            renderQueue({{"title","Dock check"},{"uid","test"},{"duration",180},{"position",17},
                {"items",QJsonArray{QJsonObject{{"uid","next"},{"title","Queue check"}}}},
                {"playlists",QJsonArray{QJsonObject{{"id","abc"},{"title","Playlist"}}}}});
            floatPage->click();
            if(musicDock->isFloating()&&musicDock->isVisible()&&musicDock->isAncestorOf(songList)&&
                !musicDock->isAncestorOf(panel)&&songList->count()==1&&songSeek->value()==17&&playlists->count()==1)
                blog(LOG_INFO,"Studio independent music queue dock verified");
            musicDock->hide();
        });
    });
#endif
    QTimer::singleShot(4000,this,[this,headBar,rail,homeDock]() {
        if (!isVisible() || !headBar->isVisible() || !rail->isVisible() || !homeDock->isVisible())
            return;
        blog(LOG_INFO,"Studio workspace %dx%d, preview %dx%d",width(),height(),ui->preview->width(),ui->preview->height());
        grab().save(QStringLiteral("studio-ui-check.png"));
        auto *settingsCheck = new OBSBasicSettings(this);
        settingsCheck->show();
        if(auto *tabs=settingsCheck->findChild<QListWidget *>("listWidget"))tabs->setCurrentRow(2);
        if(auto *choice=settingsCheck->findChild<QComboBox *>("service"))choice->setCurrentText("Twitch");
        QTimer::singleShot(1700,settingsCheck,[this,settingsCheck]() {
            if(auto *login=settingsCheck->findChild<QPushButton *>("StudioSettingsTwitch");login&&login->isVisible()&&login->isEnabled())blog(LOG_INFO,"Studio Twitch settings visible");
            settingsCheck->grab().save(QStringLiteral("studio-settings.png"));
            settingsCheck->hide();
            settingsCheck->deleteLater();
            OBSSourceAutoRelease swatch = obs_source_create_private("color_source_v3","Studio",nullptr);
            if (!swatch) return;
            OBSSource refStudio = swatch.Get();
            auto *propsCheck = new OBSBasicProperties(this,refStudio);
            propsCheck->Init();
            QTimer::singleShot(1500,propsCheck,[propsCheck]() {
                propsCheck->grab().save(QStringLiteral("studio-properties.png"));
                propsCheck->hide();
                propsCheck->deleteLater();
            });
        });
    });
}
