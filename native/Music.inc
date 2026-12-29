// Provider preferences are local. Only OBS scene settings hold a player's private URL.
auto *musicPrefs = new QSettings(QCoreApplication::applicationDirPath()+"/../../config/studio-music.ini",
                                 QSettings::IniFormat, body);
const QStringList musicTitles{QStringLiteral("KR4V3R Music"),QStringLiteral("Trula"),
    QStringLiteral("VseStream"),QStringLiteral("Другой сервис")};
auto *providerBox = new QComboBox(body);
providerBox->addItems(musicTitles);
providerBox->setCurrentIndex(qBound(0,musicPrefs->value("provider",0).toInt(),3));
providerBox->setAccessibleName(QStringLiteral("Музыкальный сервис"));
studioSection(QStringLiteral("Музыка и заказы"));
layoutStudio->addWidget(providerBox);
auto *providerHint = new QLabel(body);
providerHint->setWordWrap(true);
layoutStudio->addWidget(providerHint);
auto setProvider = [providerHint,musicPrefs](int idx) {
    musicPrefs->setValue("provider",idx);
    providerHint->setText(idx==0 ?
        QStringLiteral("Панель загружается с вашего сервера. После обновления сервера перезагрузите панель.") :
        QStringLiteral("Заказы и баллы остаются в выбранном сервисе. Нужен совместимый браузерный плеер. Смена панели не переключает звук."));
};
connect(providerBox,&QComboBox::currentIndexChanged,body,setProvider);
setProvider(providerBox->currentIndex());
auto openMusicPanelStudio = [this,openStudioDock,providerBox,musicTitles]() {
    const int idx = providerBox->currentIndex();
    const QString title = musicTitles.at(idx);
    if (extraBrowserDockNames.contains(title)) {
        openStudioDock(title, QString());
        return;
    }
    const QStringList defaults{QString(), QStringLiteral("https://trula.io/"),
        QStringLiteral("https://vsestream.live/"),QString()};
    bool accepted = false;
    const auto textUrl = QInputDialog::getText(this,title,
        QStringLiteral("HTTPS-адрес панели управления без ключей и параметров.\nДля смены адреса используйте меню «Док-панели» → веб-панели."),
        QLineEdit::Normal,defaults.at(idx),&accepted);
    if (!accepted) return;
    const QUrl url(textUrl.trimmed(),QUrl::StrictMode);
    if (!url.isValid() || url.host().isEmpty() || url.scheme()!="https" || url.hasQuery() ||
        url.hasFragment() || !url.userInfo().isEmpty() || url.path().endsWith("/overlay.html")) {
        QMessageBox::warning(this,title,QStringLiteral("Укажите адрес панели. Секретная ссылка плеера добавляется отдельно."));
        return;
    }
    openStudioDock(title,url.toString());
};
auto *musicMix=new QFrame(body);
auto *musicGrid=new QGridLayout(musicMix);
layoutStudio->addWidget(musicMix);
auto musicSource=[this,providerBox]()->obs_source_t *{
    if(providerBox->currentIndex()!=0)return nullptr;
    auto idx=extraBrowserDockNames.indexOf(QStringLiteral("KR4V3R Music"));
    if(idx<0||idx>=extraBrowserDockTargets.size())return nullptr;
    auto *src=obs_get_source_by_name("KR4V3R Music Player");
    if(!src)return nullptr;
    OBSDataAutoRelease cfg=obs_source_get_settings(src);
    const QUrl target(QString::fromUtf8(obs_data_get_string(cfg,"url")));
    const QUrl origin(extraBrowserDockTargets.at(idx));
    if(QByteArray(obs_source_get_unversioned_id(src))=="browser_source"&&target.scheme()=="https"&&target.host()==origin.host()&&target.port(443)==origin.port(443)&&target.path()=="/overlay.html"&&QUrlQuery(target).queryItemValue("sound")=="1"&&obs_data_get_bool(cfg,"reroute_audio"))return src;
    obs_source_release(src);return nullptr;
};
auto *musicPulse=new QTimer(musicMix);
const QStringList musicRoutes{QStringLiteral("Я слышу"),QStringLiteral("Зрители"),QStringLiteral("Запись")};
for(int bus=0;bus<3;++bus){
    auto *level=new QSlider(Qt::Horizontal,musicMix);
    level->setRange(0,100);
    level->setAccessibleName(musicRoutes.at(bus));
    auto *readout=new QLabel(musicMix);
    musicGrid->addWidget(new QLabel(musicRoutes.at(bus),musicMix),bus,0);
    musicGrid->addWidget(level,bus,1);
    musicGrid->addWidget(readout,bus,2);
    connect(level,&QSlider::valueChanged,musicMix,[this,musicSource,bus,readout](int value){
        OBSSourceAutoRelease src=musicSource();
        if(!src)return;
        studio_set_gain(src,bus,value);
        readout->setText(QString::number(value)+"%");
        SaveProject();
    });
    connect(musicPulse,&QTimer::timeout,musicMix,[level,readout,bus,musicSource,providerBox,musicMix](){
        if(!providerBox->isVisible()||level->isSliderDown())return;
        OBSSourceAutoRelease src=musicSource();
        musicMix->setVisible(!!src);
        if(!src)return;
        const QSignalBlocker block(level);
        level->setValue(studio_get_gain(src,bus));
        readout->setText(QString::number(level->value())+"%");
    });
}
musicMix->hide();
musicPulse->start(750);
addStudioButton(QStringLiteral("Открыть панель музыки"),openMusicPanelStudio);
auto *reloadMusic=new QPushButton(QStringLiteral("Перезагрузить панель"),body);
reloadMusic->setToolTip(QStringLiteral("Загрузить текущую версию с сервера. Воспроизведение внутри этой панели может прерваться."));
layoutStudio->addWidget(reloadMusic);
auto refreshMusicButton=[reloadMusic](int index){reloadMusic->setVisible(index==0);};
refreshMusicButton(providerBox->currentIndex());
connect(providerBox,&QComboBox::currentIndexChanged,body,refreshMusicButton);
connect(reloadMusic,&QPushButton::clicked,body,[this,openMusicPanelStudio](){
    const auto index=extraBrowserDockNames.indexOf(QStringLiteral("KR4V3R Music"));
    if(index<0||index>=extraBrowserDocks.size()){openMusicPanelStudio();return;}
    auto *dock=extraBrowserDocks[index].get();
    openMusicPanelStudio();
    auto *action=dock->findChild<QAction *>("kr4ReloadMusic");
    if(!action){QMessageBox::information(this,QStringLiteral("Музыка"),QStringLiteral("Панель ещё не загрузилась."));return;}
    if(QMessageBox::question(this,QStringLiteral("Музыка"),QStringLiteral("Загрузить панель заново? Несохранённые изменения пропадут. Если музыка играет в самой панели, она прервётся."),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)==QMessageBox::Yes)action->trigger();
});
