auto *musicDock=new QDockWidget(QStringLiteral("Музыка"),this);
musicDock->setObjectName("StudioMusicDock");
auto *musicScroll=new StudioMusic::Scroll(musicDock);
musicScroll->setWidgetResizable(true);musicScroll->setFrameShape(QFrame::NoFrame);
musicScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
auto *musicBody=new QWidget(musicScroll);
musicBody->setObjectName("StudioMusicBody");musicBody->setAttribute(Qt::WA_StyledBackground);
StudioLook::style(musicBody,StudioMusic::sheet());
musicScroll->setWidget(musicBody);musicDock->setWidget(musicScroll);
auto *musicLayout=new QVBoxLayout(musicBody);
StudioLook::density(musicLayout,13,11);
// Everything about the web panel and the browser. Shown on the "Settings" tab.
auto *webCard=new QFrame(musicBody);webCard->setObjectName("MusicCard");
auto *musicLinks=new QVBoxLayout(webCard);StudioLook::density(musicLinks,14,10);
musicLinks->addWidget(StudioMusic::label(QStringLiteral("Веб-панель и браузер"),"MusicHead",webCard));
auto addMusicButton=[webCard,musicLinks](QString title,auto callback){
    auto *btn=new QPushButton(title,webCard);
    musicLinks->addWidget(btn);QObject::connect(btn,&QPushButton::clicked,webCard,callback);return btn;
};
AddDockWidget(musicDock,Qt::RightDockWidgetArea);
musicDock->hide();
// Provider preferences are local. Only OBS scene settings hold a player's private URL.
auto *musicPrefs = new QSettings(QCoreApplication::applicationDirPath()+"/../../config/studio-music.ini",
                                 QSettings::IniFormat, musicBody);
const QStringList musicTitles{QStringLiteral("KR4V3R Music"),QStringLiteral("Trula"),
    QStringLiteral("VseStream"),QStringLiteral("Другой сервис"),QStringLiteral("Моя музыка")};
auto *providerBox = new QComboBox(musicBody);
providerBox->addItems(musicTitles);
providerBox->setCurrentIndex(qBound(0,musicPrefs->value("provider",StudioEngine::standalone()?4:0).toInt(),4));
providerBox->setAccessibleName(QStringLiteral("Музыкальный сервис"));

auto *musicTop=new QHBoxLayout;
auto *musicBrand=StudioMusic::label(QStringLiteral("♫  KR4V3R Music"),"MusicHead",musicBody);
auto *musicChannel=StudioMusic::label(QString(),"MusicMuted",musicBody);
auto *musicLink=StudioMusic::label(QString(),"MusicMuted",musicBody);
musicTop->addWidget(musicBrand);musicTop->addWidget(musicChannel);musicTop->addStretch();musicTop->addWidget(musicLink);musicTop->addWidget(providerBox);
musicLayout->addLayout(musicTop);
auto *providerHint = new QLabel(musicBody);
providerHint->setWordWrap(true);
musicLayout->addWidget(providerHint);
auto setProvider = [providerHint,musicPrefs](int idx) {
    musicPrefs->setValue("provider",idx);
    providerHint->setText(idx==4 ? QStringLiteral("Свои файлы без сервера. Для заказа укажите название без расширения. Первый запуск вручную.") : idx==0 ?
        QStringLiteral("Прямое управление очередью работает без открытой панели. Веб-плеер подключается отдельно.") :
        QStringLiteral("Заказы и баллы остаются в выбранном сервисе. Нужен совместимый браузерный плеер. Смена панели не переключает звук."));
};
connect(providerBox,&QComboBox::currentIndexChanged,musicBody,setProvider);
setProvider(providerBox->currentIndex());
auto openMusicPanelStudio = [this,openStudioDock,providerBox,musicTitles]() {
    const int idx = providerBox->currentIndex();if(idx==4)return;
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
auto *musicMix=new QWidget(musicBody);
auto *musicMixLayout=new QVBoxLayout(musicMix);
musicMixLayout->setContentsMargins(0,0,0,0);musicMixLayout->setSpacing(12);
auto musicSource=[this,providerBox,musicPrefs]()->obs_source_t *{
    if(providerBox->currentIndex()!=0)return nullptr;
    auto idx=extraBrowserDockNames.indexOf(QStringLiteral("KR4V3R Music"));
    const auto directHost=musicPrefs->value("queueHost").toString();
    if(directHost.isEmpty()&&(idx<0||idx>=extraBrowserDockTargets.size()))return nullptr;
    auto *src=obs_get_source_by_name("KR4V3R Music Player");
    if(!src)return nullptr;
    OBSDataAutoRelease cfg=obs_source_get_settings(src);
    const QUrl target(QString::fromUtf8(obs_data_get_string(cfg,"url")));
    const QUrl origin(directHost.isEmpty()?extraBrowserDockTargets.at(idx):directHost);
    if(QByteArray(obs_source_get_unversioned_id(src))=="browser_source"&&target.scheme()=="https"&&target.host()==origin.host()&&target.port(443)==origin.port(443)&&target.path()=="/overlay.html"&&QUrlQuery(target).queryItemValue("sound")=="1"&&obs_data_get_bool(cfg,"reroute_audio"))return src;
    obs_source_release(src);return nullptr;
};
auto *musicPulse=new QTimer(musicMix);
const QStringList musicRoutes{QStringLiteral("Я слышу"),QStringLiteral("Зрители"),QStringLiteral("Запись")};
// Three volume cards for any source of music. The source is looked up each time: it may be removed from the scenes.
auto addVolumes=[this,musicPulse,musicRoutes,providerBox](QBoxLayout *into,QWidget *parent,std::function<obs_source_t *()> source,QString hint){
    for(int bus=0;bus<3;++bus){
        auto *stack=StudioMusic::card(into,parent);
        auto *head=new QHBoxLayout;stack->addLayout(head);
        auto *readout=StudioMusic::label("—","MusicValue",parent);
        head->addWidget(StudioMusic::label(musicRoutes.at(bus),"MusicValue",parent));head->addStretch();head->addWidget(readout);
        auto *level=new QSlider(Qt::Horizontal,parent);
        level->setRange(0,100);level->setProperty("tone",QString::number(bus));level->setEnabled(false);
        level->setAccessibleName(musicRoutes.at(bus));stack->addWidget(level);
        connect(level,&QSlider::valueChanged,parent,[this,source,bus,readout](int value){
            OBSSourceAutoRelease src=source();
            if(!src)return;
            studio_set_gain(src,bus,value);
            readout->setText(QString::number(value)+"%");
            SaveProject();
        });
        connect(musicPulse,&QTimer::timeout,parent,[level,readout,bus,source,providerBox,hint](){
            if(!providerBox->isVisible()||level->isSliderDown())return;
            OBSSourceAutoRelease src=source();
            const QSignalBlocker block(level);
            level->setEnabled(!!src);
            level->setToolTip(src?QString():hint);
            level->setValue(src?studio_get_gain(src,bus):0);
            readout->setText(src?QString::number(level->value())+"%":QStringLiteral("—"));
        });
    }
};
addVolumes(musicMixLayout,musicMix,musicSource,QStringLiteral("Добавьте плеер на сцену, и громкость появится здесь"));
musicPulse->start(750);
auto *webPanel=addMusicButton(QStringLiteral("Открыть панель музыки"),openMusicPanelStudio);
auto *reloadMusic=new QPushButton(QStringLiteral("Перезагрузить панель"),webCard);
reloadMusic->setToolTip(QStringLiteral("Загрузить текущую версию с сервера. Воспроизведение внутри этой панели может прерваться."));
musicLinks->addWidget(reloadMusic);
auto refreshMusicButton=[reloadMusic](int index){reloadMusic->setVisible(index==0);};
refreshMusicButton(providerBox->currentIndex());
connect(providerBox,&QComboBox::currentIndexChanged,musicBody,refreshMusicButton);
connect(reloadMusic,&QPushButton::clicked,musicBody,[this,openMusicPanelStudio](){
    const auto index=extraBrowserDockNames.indexOf(QStringLiteral("KR4V3R Music"));
    if(index<0||index>=extraBrowserDocks.size()){openMusicPanelStudio();return;}
    auto *dock=extraBrowserDocks[index].get();
    openMusicPanelStudio();
    auto *action=dock->findChild<QAction *>("kr4ReloadMusic");
    if(!action){QMessageBox::information(this,QStringLiteral("Музыка"),QStringLiteral("Панель ещё не загрузилась."));return;}
    if(QMessageBox::question(this,QStringLiteral("Музыка"),QStringLiteral("Загрузить панель заново? Несохранённые изменения пропадут. Если музыка играет в самой панели, она прервётся."),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)==QMessageBox::Yes)action->trigger();
});

// The page: tabs on top, then the player with the queue on the left, volumes and playlists on the right.
auto *remoteMusic=new QWidget(musicBody);
auto *remoteLayout=new QVBoxLayout(remoteMusic);
remoteLayout->setContentsMargins(0,0,0,0);remoteLayout->setSpacing(12);
auto *tabRow=new QGridLayout;tabRow->setSpacing(4);remoteLayout->addLayout(tabRow);
auto *musicTabs=new QButtonGroup(remoteMusic);musicTabs->setExclusive(true);
QList<QWidget *> musicPages;
for(const auto &title:{QStringLiteral("Плеер"),QStringLiteral("Плейлисты"),QStringLiteral("История"),QStringLiteral("Баны"),QStringLiteral("Настройки"),QStringLiteral("Антибан")}){
    auto *tab=StudioMusic::button(title,"tab",remoteMusic);tab->setCheckable(true);tab->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
    musicTabs->addButton(tab,int(musicPages.size()));tabRow->addWidget(tab,0,tabRow->count());
    auto *page=new QWidget(remoteMusic);auto *stack=new QVBoxLayout(page);stack->setContentsMargins(0,0,0,0);stack->setSpacing(12);
    page->setVisible(musicPages.isEmpty());musicPages.append(page);
}
StudioLook::tabs(musicScroll->viewport(),tabRow);
musicTabs->button(0)->setChecked(true);
auto *musicStatus=StudioMusic::label(QStringLiteral("Откройте панель музыки и войдите в канал. Управление очередью появится здесь."),"MusicMuted",remoteMusic,true);
remoteLayout->addWidget(musicStatus);
for(auto *page:musicPages)remoteLayout->addWidget(page);
auto *columns=new QBoxLayout(QBoxLayout::LeftToRight);columns->setSpacing(12);
qobject_cast<QVBoxLayout *>(musicPages.at(0)->layout())->addLayout(columns);
auto *leftColumn=new QVBoxLayout;auto *rightColumn=new QVBoxLayout;
leftColumn->setSpacing(12);rightColumn->setSpacing(12);
columns->addLayout(leftColumn,2);columns->addLayout(rightColumn,1);
auto *playerPage=musicPages.at(0);
auto *nowRow=new QHBoxLayout;nowRow->setSpacing(20);leftColumn->addLayout(nowRow);
auto *coverArt=new QLabel(playerPage);coverArt->setAlignment(Qt::AlignTop);
auto *songInfo=new QVBoxLayout;songInfo->setSpacing(7);nowRow->addWidget(coverArt,0,Qt::AlignTop);nowRow->addLayout(songInfo,1);
auto *songBadge=StudioMusic::label(QStringLiteral("Сейчас играет"),"MusicBadge",playerPage);songInfo->addWidget(songBadge,0,Qt::AlignLeft);
auto *songHeading=StudioMusic::label(QStringLiteral("Нет трека"),"MusicTitle",playerPage,true);songHeading->setMinimumWidth(60);songInfo->addWidget(songHeading);
auto *songArtist=StudioMusic::label(QString(),"MusicArtist",playerPage,true);songArtist->setMinimumWidth(60);songInfo->addWidget(songArtist);
auto *songBy=StudioMusic::label(QString(),"MusicMuted",playerPage,true);songInfo->addWidget(songBy);
auto *mainKeys=new StudioMusic::Flow;songInfo->addLayout(mainKeys);
auto *songSeek=new QSlider(Qt::Horizontal,playerPage);
songSeek->setAccessibleName(QStringLiteral("Позиция трека"));songSeek->setEnabled(false);
auto *timeText=StudioMusic::label(QStringLiteral("— / —"),"MusicMuted",playerPage);
auto *timeline=new QHBoxLayout;
timeline->addWidget(songSeek,1);timeline->addWidget(timeText);songInfo->addLayout(timeline);songInfo->addStretch();
auto *moreKeys=new StudioMusic::Flow;leftColumn->addLayout(moreKeys);
auto *queueCard=StudioMusic::card(leftColumn,playerPage);
auto *queueHead=new QHBoxLayout;queueCard->addLayout(queueHead);
auto *queueTitle=StudioMusic::label(QStringLiteral("Очередь"),"MusicHead",playerPage);queueHead->addWidget(queueTitle);queueHead->addStretch();
auto *songList=StudioMusic::list(playerPage);songList->setObjectName("StudioMusicQueue");queueCard->addWidget(songList);
auto *addCard=StudioMusic::card(leftColumn,playerPage);
addCard->addWidget(StudioMusic::label(QStringLiteral("Добавить трек вручную"),"MusicHead",playerPage));
auto *addRow=new QHBoxLayout;addCard->addLayout(addRow);
auto *songQuery=new QLineEdit(playerPage);songQuery->setObjectName("StudioMusicQuery");songQuery->setMaxLength(500);
songQuery->setPlaceholderText(QStringLiteral("Ссылка на трек или плейлист, или «исполнитель — название»"));addRow->addWidget(songQuery,1);
rightColumn->addWidget(musicMix);
// Background playlists: beside the player, or alone on their own tab.
auto *musicSide=new QWidget(playerPage);
auto *sideStack=new QVBoxLayout(musicSide);sideStack->setContentsMargins(0,0,0,0);sideStack->setSpacing(8);
rightColumn->addWidget(musicSide);rightColumn->addStretch(1);leftColumn->addStretch(1);
auto *sideKeys=new QHBoxLayout;sideStack->addLayout(sideKeys);
auto *playlistCard=new QWidget(musicSide),*likedCard=new QWidget(musicSide);
auto *playlistBox=new QVBoxLayout(playlistCard),*likedBox=new QVBoxLayout(likedCard);
playlistBox->setContentsMargins(0,0,0,0);likedBox->setContentsMargins(0,0,0,0);
sideStack->addWidget(playlistCard);sideStack->addWidget(likedCard);likedCard->hide();
auto *sideGroup=new QButtonGroup(musicSide);
for(int i=0;i<2;++i){
    auto *tab=StudioMusic::button(i?QStringLiteral("♥ Понравившиеся"):QStringLiteral("Плейлисты"),"side",musicSide);tab->setCheckable(true);tab->setChecked(!i);
    sideGroup->addButton(tab,i);sideKeys->addWidget(tab,1);
    connect(tab,&QPushButton::clicked,musicSide,[playlistCard,likedCard,i](){playlistCard->setVisible(!i);likedCard->setVisible(i);});
}
auto *playlistStack=StudioMusic::card(playlistBox,playlistCard);
playlistStack->addWidget(StudioMusic::label(QStringLiteral("Фоновые плейлисты"),"MusicValue",playlistCard));
playlistStack->addWidget(StudioMusic::label(QStringLiteral("Играют, когда заказов нет. Ссылка на плейлист или альбом Яндекс Музыки или YouTube."),"MusicMuted",playlistCard,true));
auto *playlistRow=new QHBoxLayout;playlistStack->addLayout(playlistRow);
auto *playlistQuery=new QLineEdit(playlistCard);playlistQuery->setMaxLength(500);playlistQuery->setPlaceholderText(QStringLiteral("Ссылка на плейлист или альбом"));playlistRow->addWidget(playlistQuery,1);
auto *playlists=StudioMusic::list(playlistCard);playlists->setObjectName("StudioMusicPlaylists");playlistStack->addWidget(playlists);
auto *coverNetwork=new QNetworkAccessManager(coverArt);
auto setCover=[coverArt,coverNetwork](QString link){
    if(coverArt->property("link").toString()==link)return;
    coverArt->setProperty("link",link);coverArt->setProperty("image",QImage());coverArt->setPixmap(StudioMusic::cover({},coverArt->width()));
    const QUrl url(link,QUrl::StrictMode);
    const auto host=url.host().toLower();
    if(!url.isValid()||url.scheme()!="https"||url.port(443)!=443||!url.userInfo().isEmpty()||
       !(host=="avatars.yandex.net"||host=="avatars.mds.yandex.net"||host=="i.ytimg.com"||
         host.endsWith(".userapi.com")||host.endsWith(".vkuseraudio.net")||host.endsWith(".vk-cdn.net")))return;
    QNetworkRequest req(url);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::ManualRedirectPolicy);
    req.setTransferTimeout(6000);
    auto *reply=coverNetwork->get(req);
    QObject::connect(reply,&QNetworkReply::readyRead,reply,[reply](){if(reply->bytesAvailable()>2097152)reply->abort();});
    QObject::connect(reply,&QNetworkReply::finished,coverArt,[coverArt,link,reply](){
        reply->deleteLater();
        if(reply->error()!=QNetworkReply::NoError||coverArt->property("link").toString()!=link||reply->bytesAvailable()>2097152)return;
        QBuffer buf;buf.setData(reply->readAll());buf.open(QIODevice::ReadOnly);
        QImageReader reader(&buf);
        auto fmt=reader.format();
        if(fmt!="jpeg"&&fmt!="png"&&fmt!="webp")return;
        const auto size=reader.size();
        if(!size.isValid()||size.width()>2400||size.height()>2400)return;
        const auto img=reader.read();
        if(!img.isNull()){coverArt->setProperty("image",img);coverArt->setPixmap(StudioMusic::cover(img,coverArt->width()));}
    });
};
// Two columns in the page, one in a narrow dock.
auto *sceneKeys=new QGridLayout;
auto fitMusic=[columns,coverArt,sceneKeys,musicLink,musicChannel,musicBrand](int width){
    const bool wide=width>=StudioLook::metric(820,890,790);
    const int side=width>=640?StudioLook::metric(168,200,116):width>=460?StudioLook::metric(116,130,92):78;
    columns->setSpacing(StudioLook::metric(12,16,8));
    columns->setDirection(wide?QBoxLayout::LeftToRight:QBoxLayout::TopToBottom);
    // The channel and the state of the connection give way to the choice of the service.
    musicLink->setMaximumWidth(width<520?14:QWIDGETSIZE_MAX);musicChannel->setMaximumWidth(width<520?0:QWIDGETSIZE_MAX);
    musicBrand->setMaximumWidth(width<400?24:QWIDGETSIZE_MAX);
    if(const bool single=width<620;sceneKeys->count()==4&&sceneKeys->property("single")!=single){
        sceneKeys->setProperty("single",single);
        QList<QWidget *> keys;while(auto *item=sceneKeys->takeAt(0)){keys.append(item->widget());delete item;}
        std::sort(keys.begin(),keys.end(),[](QWidget *a,QWidget *b){return a->property("place").toInt()<b->property("place").toInt();});
        for(int i=0;i<keys.size();++i)sceneKeys->addWidget(keys.at(i),single?i:i/2,single?0:i%2);
    }
    if(coverArt->width()==side&&!coverArt->pixmap().isNull())return;
    coverArt->setFixedSize(side,side);coverArt->setPixmap(StudioMusic::cover(coverArt->property("image").value<QImage>(),side));
};
fitMusic(640);musicScroll->sized=fitMusic;
auto musicTime=[songSeek,timeText,remoteMusic](){
    auto stamp=[](int n){return QString("%1:%2").arg(n/60).arg(n%60,2,10,QChar('0'));};
    int pos=remoteMusic->property("position").toInt();
    auto age=qMax<qint64>(0,QDateTime::currentSecsSinceEpoch()-remoteMusic->property("updated").toLongLong());
    if(remoteMusic->property("playing").toBool())pos+=int(qMin<qint64>(age,20));
    if(!songSeek->isSliderDown())songSeek->setValue(pos);
    timeText->setText(songSeek->maximum()>0?stamp(songSeek->value())+" / "+stamp(songSeek->maximum()):QStringLiteral("— / —"));
};
auto *progressClock=new QTimer(remoteMusic);
connect(progressClock,&QTimer::timeout,remoteMusic,[remoteMusic,musicTime](){if(remoteMusic->isVisible())musicTime();});
songSeek->setRange(0,0);progressClock->start(500);
musicLayout->insertWidget(1,remoteMusic);
auto showRemote=[remoteMusic,musicBrand,musicChannel,musicLink,providerHint](int index){
    remoteMusic->setVisible(index==0);musicChannel->setVisible(index==0);musicLink->setVisible(index==0);providerHint->setVisible(index>0&&index<4);
    musicBrand->setText(index==0?QStringLiteral("♫  KR4V3R Music"):index==4?QStringLiteral("♫  Моя музыка"):QStringLiteral("♫  Музыка"));
};
showRemote(providerBox->currentIndex());
connect(providerBox,&QComboBox::currentIndexChanged,remoteMusic,showRemote);
// The commands are created further down, the rows are filled on answers of the server.
using MusicSend=std::function<void(QString,QJsonObject)>;
auto musicSend=std::make_shared<MusicSend>();
// The server refuses to ban a background playlist as a viewer, and nobody bans the owner of the channel.
auto musicViewer=[remoteMusic](const QJsonObject &row){
    const auto user=row.value("user").toString();
    return row.value("viewer").toBool(!user.isEmpty()&&user.compare(remoteMusic->property("channel").toString(),Qt::CaseInsensitive)!=0)?user:QString();
};
auto openBan=[remoteMusic,musicSend](QString uid,QString title,QString viewer){
    StudioMusic::askBan(remoteMusic,title,viewer,[musicSend,uid](QString type){if(*musicSend)(*musicSend)("ban",{{"type",type},{"item",uid}});});
};
auto renderQueue=[remoteMusic,musicStatus,songList,playlists,songHeading,songArtist,songBy,songBadge,queueTitle,musicChannel,musicLink,songSeek,musicTime,setCover,musicSend,musicViewer,openBan](const QJsonObject &state){
    if(state.isEmpty())return;
    if(state.contains("error")){
        remoteMusic->setProperty("synced",false);songSeek->setEnabled(false);remoteMusic->setProperty("playing",false);
        musicLink->setText(QStringLiteral("●  нет связи"));StudioLook::style(musicLink,"color:#ff9797;");
        musicStatus->setText(state.value("error").toString().left(160));musicStatus->show();return;
    }
    const bool wasSynced=remoteMusic->property("synced").toBool();
    remoteMusic->setProperty("synced",true);
    const auto uid=state.value("uid").toString();
    remoteMusic->setProperty("track",uid);
    remoteMusic->setProperty("channel",state.value("channel").toString());
    musicChannel->setText(state.value("channel").toString());
    musicLink->setText(QStringLiteral("●  подключено"));StudioLook::style(musicLink,"color:#4cecc8;");
    const auto name=StudioMusic::split(state.value("title").toString());
    const bool paused=state.value("paused").toBool();
    remoteMusic->setProperty("emergency",state.contains("emergency")?int(state.value("emergency").toBool()):-1);
    remoteMusic->setProperty("queued",state.value("items").toArray());
    songHeading->setText(name.second.isEmpty()?QStringLiteral("Нет трека"):name.second);
    songArtist->setText(name.first);songArtist->setVisible(!name.first.isEmpty());
    const auto by=state.value("user").toString();
    songBy->setText(state.value("fromBackground").toBool()?QStringLiteral("Фоновый плейлист"):by.isEmpty()?QString():QStringLiteral("Заказ от ")+by);
    songBy->setVisible(!songBy->text().isEmpty());
    songBadge->setText(uid.isEmpty()?QStringLiteral("Тишина"):paused?QStringLiteral("Пауза"):QStringLiteral("Сейчас играет"));
    StudioMusic::look(songBadge,"quiet",uid.isEmpty()||paused);
    setCover(state.value("cover").toString());
    if(!songSeek->isSliderDown()){
        const int duration=int(qBound(0.,state.value("duration").toDouble(),86400.));
        songSeek->setRange(0,duration);songSeek->setEnabled(duration>0&&!uid.isEmpty());
        remoteMusic->setProperty("position",int(qBound(0.,state.value("position").toDouble(),86400.)));
        remoteMusic->setProperty("playing",state.value("playing").toBool());
        remoteMusic->setProperty("updated",QDateTime::currentSecsSinceEpoch());musicTime();
    }
    // The regular refresh has no message of its own. It must not wipe the answer to an action at once.
    const auto said=state.value("feedback").toString();const auto now=QDateTime::currentSecsSinceEpoch();
    if(!said.isEmpty()){musicStatus->setText(said);musicStatus->setProperty("seen",said);musicStatus->setProperty("since",now);musicStatus->show();}
    else if(wasSynced&&!musicStatus->text().isEmpty()&&musicStatus->property("seen").toString()!=musicStatus->text()){
        musicStatus->setProperty("seen",musicStatus->text());musicStatus->setProperty("since",now);
    }else if(!wasSynced||now-musicStatus->property("since").toLongLong()>=6){musicStatus->clear();musicStatus->setProperty("seen",QString());musicStatus->hide();}
    auto key=[remoteMusic](const char *op){return remoteMusic->findChild<QPushButton *>(QStringLiteral("StudioMusic_")+QLatin1String(op));};
    if(auto *btn=key("pause")){btn->setText(paused?QStringLiteral("▶  Продолжить"):QStringLiteral("⏸  Пауза"));btn->setEnabled(!uid.isEmpty());}
    if(auto *btn=key("skip"))btn->setEnabled(!uid.isEmpty());
    if(auto *btn=key("restart"))btn->setEnabled(!uid.isEmpty());
    if(auto *btn=key("like")){btn->setEnabled(!uid.isEmpty());StudioMusic::look(btn,"on",state.value("liked").toBool());}
    const bool bans=state.value("api").toInt()>=2&&remoteMusic->property("direct").toBool();
    remoteMusic->setProperty("title",state.value("title").toString());remoteMusic->setProperty("viewer",musicViewer(state));
    if(auto *btn=key("ban")){btn->setVisible(bans);btn->setEnabled(!uid.isEmpty());}
    if(auto *btn=key("undo"))btn->setVisible(!state.contains("canUndo")||state.value("canUndo").toBool());
    if(auto *btn=key("open"))btn->setText(state.value("open").toBool()?QStringLiteral("Закрыть заказы"):QStringLiteral("Открыть заказы"));
    if(auto *btn=key("background"))btn->setText(state.value("background").toBool()?QStringLiteral("Фон включён"):QStringLiteral("Фон выключен"));
    if(auto *box=remoteMusic->findChild<QCheckBox *>("StudioMusic_playToEnd")){box->setVisible(state.contains("playToEnd"));box->setChecked(state.value("playToEnd").toBool());}
    if(auto *btn=key("clear")){btn->setEnabled(state.value("count").toInt()>0);btn->setVisible(remoteMusic->property("direct").toBool());}
    queueTitle->setText(state.value("count").toInt()?QStringLiteral("Очередь   ·   %1").arg(state.value("count").toInt()):QStringLiteral("Очередь"));
    QList<StudioMusic::Row> rows;
    for(const auto entry:state.value("items").toArray()){
        const auto row=entry.toObject();
        rows.append({row.value("uid").toString(),musicViewer(row),row.value("title").toString(),row.value("user").toString()});
    }
    auto command=[musicSend](QString op,QJsonObject extra){return [musicSend,op,extra](){if(*musicSend)(*musicSend)(op,extra);};};
    StudioMusic::fill(songList,rows,400,QStringLiteral("Заказов нет"),[command,openBan,bans](const StudioMusic::Row &row)->QList<StudioMusic::Key>{
        const QJsonObject item{{"item",row.id}};
        QList<StudioMusic::Key> keys{{QStringLiteral("↑"),QStringLiteral("Выше"),command("up",item)},{QStringLiteral("↓"),QStringLiteral("Ниже"),command("down",item)}};
        if(bans)keys.append({QStringLiteral("🚫"),QStringLiteral("Забанить"),[openBan,row](){openBan(row.id,row.title,row.type);}});
        keys.append({QStringLiteral("✕"),QStringLiteral("Убрать из очереди"),command("remove",item)});return keys;
    });
    rows.clear();
    for(const auto entry:state.value("playlists").toArray()){
        const auto row=entry.toObject();
        rows.append({row.value("id").toString(),QString::number(rows.size()),row.value("title").toString(),{},row.value("active").toBool()});
    }
    StudioMusic::fill(playlists,rows,260,QStringLiteral("Плейлистов пока нет"),[command](const StudioMusic::Row &row)->QList<StudioMusic::Key>{
        const QJsonObject item{{"index",row.type.toInt()},{"playlistId",row.id}};
        QList<StudioMusic::Key> keys;
        if(row.active)keys.append({QStringLiteral("⟳"),QStringLiteral("Обновить список треков"),command("reloadPlaylist",item)});
        else keys.append({QStringLiteral("▶"),QStringLiteral("Сделать фоном"),command("select",item)});
        keys.append({QStringLiteral("✕"),QStringLiteral("Убрать плейлист"),command("removePlaylist",item)});return keys;
    });
};
auto *networkMusic=new QNetworkAccessManager(remoteMusic);
auto *settingsPage=musicPages.at(4);
auto *settingsLayout=qobject_cast<QVBoxLayout *>(settingsPage->layout());
auto *linkCard=StudioMusic::card(settingsLayout,settingsPage);
linkCard->addWidget(StudioMusic::label(QStringLiteral("Подключение к серверу"),"MusicHead",settingsPage));
linkCard->addWidget(StudioMusic::label(QStringLiteral("Адрес вашего сервера KR4V3R Music, тот же, что и раньше. В браузере откроется страница: войдите через Twitch и нажмите «Подключить»."),"MusicMuted",settingsPage,true));
auto *pairMusic=StudioMusic::button(QStringLiteral("Подключить"),"main",settingsPage);
auto *forgetMusic=StudioMusic::button(QStringLiteral("Отключить на этом ПК"),"danger",settingsPage);
auto *endpointMusic=new QLineEdit(settingsPage);
endpointMusic->setPlaceholderText(QStringLiteral("https://адрес вашего музыкального сервера"));
endpointMusic->setText(musicPrefs->value("queueHost").toString());
auto *pairRow=new QHBoxLayout;linkCard->addLayout(pairRow);
pairRow->addWidget(endpointMusic,1);pairRow->addWidget(pairMusic);pairRow->addWidget(forgetMusic);
auto *connectNow=StudioMusic::button(QStringLiteral("Подключить сервер музыки"),"main",remoteMusic);
remoteLayout->insertWidget(2,connectNow,0,Qt::AlignLeft);
// The address is taken from the old panel or from the player that is already on a scene.
auto findMusicHost=[this]()->QString{
    const int index=extraBrowserDockNames.indexOf(QStringLiteral("KR4V3R Music"));
    if(index>=0&&index<extraBrowserDockTargets.size())return extraBrowserDockTargets.at(index);
    QString found;
    obs_enum_sources([](void *out,obs_source_t *src){
        if(QByteArray(obs_source_get_unversioned_id(src))!="browser_source")return true;
        OBSDataAutoRelease cfg=obs_source_get_settings(src);
        const QUrl url(QString::fromUtf8(obs_data_get_string(cfg,"url")));
        if(url.scheme()!="https"||url.path()!="/overlay.html"||!QUrlQuery(url).hasQueryItem("key"))return true;
        *static_cast<QString *>(out)=url.toString();return false;
    },&found);
    return found;
};
auto *tokenMusic=new QLineEdit(remoteMusic);
tokenMusic->setEchoMode(QLineEdit::Password);
tokenMusic->hide();
auto queueHost=[](QString text){
    // Any link of the server will do: the panel, the player or just the name. Only the address is kept.
    text=text.trimmed();if(!text.isEmpty()&&!text.contains("://"))text.prepend("https://");
    const QUrl u(text,QUrl::StrictMode);
    if(!u.isValid()||u.scheme()!="https"||u.host().isEmpty()||!u.userInfo().isEmpty())return QString();
    return u.adjusted(QUrl::RemovePath|QUrl::RemoveQuery|QUrl::RemoveFragment).toString();
};
auto musicCredential=[](QString host,QString action,QByteArray value=QByteArray())->QByteArray{
    if(host.isEmpty())return {};
    auto name=(QStringLiteral("KR4V3R-Queue/")+host).toStdWString();
    if(action=="delete"){CredDeleteW(name.c_str(),CRED_TYPE_GENERIC,0);return {};}
    if(action=="save"){
        CREDENTIALW item{};
        item.Type=CRED_TYPE_GENERIC;item.Persist=CRED_PERSIST_LOCAL_MACHINE;
        item.TargetName=name.data();item.CredentialBlobSize=DWORD(value.size());
        item.CredentialBlob=reinterpret_cast<LPBYTE>(value.data());
        return CredWriteW(&item,0)?value:QByteArray{};
    }
    PCREDENTIALW item=nullptr;
    if(!CredReadW(name.c_str(),CRED_TYPE_GENERIC,0,&item))return {};
    QByteArray stored(reinterpret_cast<const char *>(item->CredentialBlob),int(item->CredentialBlobSize));
    CredFree(item);return stored;
};
auto attachMusic=[=](QString host,QByteArray token){
    tokenMusic->setText(QString::fromLatin1(token));
    endpointMusic->setReadOnly(!token.isEmpty());
    connectNow->setVisible(token.isEmpty());pairMusic->setVisible(token.isEmpty());forgetMusic->setVisible(!token.isEmpty());
    remoteMusic->setProperty("direct",!token.isEmpty());
    remoteMusic->setProperty("synced",false);
    remoteMusic->setProperty("host",host);
    remoteMusic->setProperty("stale",true);
    // Counters of the previous server or channel must not stay on screen.
    if(auto *details=remoteMusic->findChild<QAction *>("StudioMusicDetails")){details->setData(QByteArray("{\"forget\":true}"));details->trigger();}
    renderQueue({{"title",""},{"items",QJsonArray{}}});remoteMusic->setProperty("synced",false);
    musicLink->setText(token.isEmpty()?QStringLiteral("●  не подключено"):QStringLiteral("●  подключение"));StudioLook::style(musicLink,"");musicStatus->show();
    songSeek->setRange(0,0);songSeek->setEnabled(false);remoteMusic->setProperty("playing",false);
    musicStatus->setText(token.isEmpty()?QStringLiteral("Укажите адрес сервера и подключите Studio."):QStringLiteral("Подключение к серверу…"));
};
const auto storedMusicHost=queueHost(endpointMusic->text());
attachMusic(storedMusicHost,musicCredential(storedMusicHost,"read"));
auto submitMusic=[this,remoteMusic,musicStatus,songList,songQuery,playlistQuery,musicTabs,networkMusic,renderQueue,tokenMusic,songSeek](QString op,QJsonObject extra=QJsonObject()){
    if(remoteMusic->property("pending").toBool()){if(op!="state"){musicStatus->setText(QStringLiteral("Дождитесь ответа сервера и повторите действие"));musicStatus->show();}return;}
    if(op=="state"&&extra.isEmpty()&&songSeek->isSliderDown())return;
    // The code for the browser stays on screen until the server is connected.
    if(op=="state"&&!remoteMusic->property("pairSecret").toString().isEmpty())return;
    if(op!="state"&&!remoteMusic->property("synced").toBool()){musicStatus->setText(QStringLiteral("Нет связи с музыкальным сервером."));musicStatus->show();return;}
    auto *typed=op=="playlist"?playlistQuery:songQuery;
    if((op=="add"||op=="playlist")&&typed->text().trimmed().isEmpty()){typed->setFocus();return;}
    if(op=="remove"&&QMessageBox::question(this,QStringLiteral("Очередь"),QStringLiteral("Убрать трек из очереди?"))!=QMessageBox::Yes)return;
    QJsonObject data{{"op",op},{"uid",remoteMusic->property("track").toString()},{"channel",remoteMusic->property("channel").toString()},
        {"item",songList->currentItem()?songList->currentItem()->data(Qt::UserRole).toString():QString()},
        {"query",op=="add"||op=="playlist"?typed->text().trimmed().left(500):QString()}};
    for(auto it=extra.begin();it!=extra.end();++it)data[it.key()]=QJsonValue(it.value());
    if(op=="seek"&&!extra.contains("pos")){
        if(songSeek->property("seekingUid")!=remoteMusic->property("track"))return;
        data["pos"]=songSeek->value();
    }
    if(op=="removePlaylist"&&QMessageBox::question(this,QStringLiteral("Фоновая музыка"),QStringLiteral("Убрать плейлист?"),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
    if(remoteMusic->property("direct").toBool()&&(op!="state"||musicTabs->checkedId()>0||remoteMusic->property("stale").toBool())){
        data["details"]=true;remoteMusic->setProperty("stale",false);
    }
    if(remoteMusic->property("direct").toBool()){
        const auto host=remoteMusic->property("host").toString();
        QNetworkRequest req{QUrl(host+"/studio/queue")};
        req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::ManualRedirectPolicy);
        req.setHeader(QNetworkRequest::ContentTypeHeader,"application/json");
        req.setRawHeader("Authorization","Bearer "+tokenMusic->text().toLatin1());
        req.setTransferTimeout(15000);
        remoteMusic->setProperty("pending",true);
        const QPointer<QLineEdit> sent=op=="add"||op=="playlist"?typed:nullptr;
        auto *reply=networkMusic->post(req,QJsonDocument(data).toJson(QJsonDocument::Compact));
        QObject::connect(reply,&QNetworkReply::readyRead,reply,[reply](){if(reply->bytesAvailable()>512000)reply->abort();});
        QObject::connect(reply,&QNetworkReply::finished,remoteMusic,[reply,remoteMusic,renderQueue,host,musicStatus,sent](){
            reply->deleteLater();remoteMusic->setProperty("pending",false);
            if(!remoteMusic->property("direct").toBool()||remoteMusic->property("host").toString()!=host)return;
            const int http=reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            const auto response=QJsonDocument::fromJson(reply->readAll()).object();
            if(auto *details=remoteMusic->findChild<QAction *>("StudioMusicDetails")){
                auto shown=response;
                if(http!=200&&!shown.contains("error"))shown["error"]=http==401?QStringLiteral("Подключение отозвано. Подключите сервер заново."):QStringLiteral("Музыкальный сервер не отвечает");
                details->setData(QJsonDocument(shown).toJson(QJsonDocument::Compact));details->trigger();
            }
            // A rejected action is not a lost connection: the queue stays on screen.
            if((http==400||http==200)&&response.contains("error")){musicStatus->setText(response.value("error").toString().left(160));musicStatus->show();return;}
            if(http!=200||!response.value("items").isArray()){
                renderQueue(QJsonObject{{"error",http==401?QStringLiteral("Подключение устарело. Нажмите «Отключить», затем «Подключить»."):response.value("error").toString(QStringLiteral("Сервер не отвечает или не поддерживает прямое подключение"))}});return;
            }
            if(sent)sent->clear();
            renderQueue(response);
        });return;
    }
    if(qApp->property("studioNoBrowser").toBool())return;
    const auto index=extraBrowserDockNames.indexOf(QStringLiteral("KR4V3R Music"));
    if(index<0||index>=extraBrowserDocks.size()||index>=extraBrowserDockTargets.size()){
        if(op!="state")musicStatus->setText(QStringLiteral("Подключите сервер музыки: вкладка «Настройки»."));
        return;
    }
    const QUrl origin(extraBrowserDockTargets.at(index));
    auto *cmd=extraBrowserDocks[index]->findChild<QAction *>("kr4PlayerRequest");
    if(!cmd||origin.scheme()!="https"){musicStatus->setText(QStringLiteral("Панель не готова. Откройте её и проверьте вход."));return;}
    const auto originText=origin.adjusted(QUrl::RemovePath|QUrl::RemoveQuery|QUrl::RemoveFragment|QUrl::RemoveUserInfo).toString();
    data["origin"]=originText;
    cmd->setData(QString::fromLatin1(QJsonDocument(data).toJson(QJsonDocument::Compact).toBase64()));
    cmd->trigger();cmd->setData(QVariant());
    if(op!="state")musicStatus->setText(QStringLiteral("Ожидание ответа музыкального сервера…"));
};

auto acceptMusicKey=[=](QString host,QByteArray token){
    if(musicCredential(host,"save",token).isEmpty()){musicStatus->setText(QStringLiteral("Windows не сохранила ключ"));musicStatus->show();return;}
    endpointMusic->setText(host);musicPrefs->setValue("queueHost",host);
    attachMusic(host,token);submitMusic("state");musicTabs->button(0)->click();
};
// A server without one-button pairing still gives a key on its page.
auto pairByHand=[=](QString host){
    QDesktopServices::openUrl(QUrl(host+"/studio"));
    bool ok=false;
    const auto token=QInputDialog::getText(remoteMusic,QStringLiteral("Подключение музыки"),QStringLiteral("Сервер старой версии. Выдайте ключ на %1/studio и вставьте его сюда").arg(host),QLineEdit::Password,{},&ok).trimmed();
    if(!ok)return;
    if(!QRegularExpression("^[0-9a-f]{64}$").match(token).hasMatch()){musicStatus->setText(QStringLiteral("Нужен ключ из раздела Studio"));musicStatus->show();return;}
    acceptMusicKey(host,token.toLatin1());
};
// The browser gets only the hash of the secret. The key comes back to the owner of the secret, once.
auto *pairWait=new QTimer(remoteMusic);pairWait->setSingleShot(true);
auto stopPairing=[=](QString text){
    pairWait->stop();
    for(const char *name:{"pairSecret","pairHost","pairOpened"})remoteMusic->setProperty(name,QVariant());
    pairMusic->setText(QStringLiteral("Подключить"));endpointMusic->setEnabled(true);connectNow->show();
    musicStatus->setText(text);musicStatus->show();
};
connect(pairWait,&QTimer::timeout,remoteMusic,[=](){
    const auto secret=remoteMusic->property("pairSecret").toString(),host=remoteMusic->property("pairHost").toString();
    if(secret.isEmpty())return;
    QNetworkRequest req{QUrl(host+"/studio/claim")};
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::ManualRedirectPolicy);
    req.setHeader(QNetworkRequest::ContentTypeHeader,"application/json");
    req.setTransferTimeout(15000);
    auto *reply=networkMusic->post(req,QJsonDocument(QJsonObject{{"secret",secret}}).toJson(QJsonDocument::Compact));
    connect(reply,&QNetworkReply::finished,remoteMusic,[=](){
        reply->deleteLater();
        if(remoteMusic->property("pairSecret").toString()!=secret)return;
        const int http=reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const auto answer=QJsonDocument::fromJson(reply->read(4096)).object();
        const auto opened=remoteMusic->property("pairOpened").toLongLong(),now=QDateTime::currentMSecsSinceEpoch();
        const auto key=answer.value("key").toString();
        if(http==200&&QRegularExpression("^[0-9a-f]{64}$").match(key).hasMatch()){
            stopPairing(QStringLiteral("Подключено"));acceptMusicKey(host,key.toLatin1());return;
        }
        if(!opened){
            if(!http){stopPairing(QStringLiteral("Сервер не отвечает. Проверьте адрес и интернет."));return;}
            if(http!=202){
                stopPairing(QStringLiteral("Сервер музыки нужно обновить"));
                if(http==302||http==404)pairByHand(host);
                return;
            }
            const auto code=QString::fromLatin1(QCryptographicHash::hash(secret.toLatin1(),QCryptographicHash::Sha256).toHex());
            remoteMusic->setProperty("pairOpened",now);
            musicStatus->setText(QStringLiteral("Нажмите «Подключить» в браузере. Код: %1").arg((code.left(3)+"-"+code.mid(3,3)).toUpper()));musicStatus->show();
            QDesktopServices::openUrl(QUrl(host+"/studio/connect?code="+code));
        }else if(now-opened>600000){stopPairing(QStringLiteral("Время вышло. Нажмите «Подключить» ещё раз."));return;}
        else if(http==403){stopPairing(QStringLiteral("Для этого аккаунта на сервере нет канала"));return;}
        pairWait->start(2000);
    });
});
connect(pairMusic,&QPushButton::clicked,remoteMusic,[=](){
    if(!remoteMusic->property("pairSecret").toString().isEmpty()){stopPairing(QStringLiteral("Подключение отменено"));return;}
    if(endpointMusic->text().trimmed().isEmpty())endpointMusic->setText(queueHost(findMusicHost()));
    const auto host=queueHost(endpointMusic->text());
    if(host.isEmpty()){musicStatus->setText(QStringLiteral("Укажите адрес сервера, например https://music.example"));musicStatus->show();endpointMusic->setFocus();return;}
    endpointMusic->setText(host);
    quint32 raw[8];QRandomGenerator::system()->fillRange(raw);
    remoteMusic->setProperty("pairHost",host);
    remoteMusic->setProperty("pairSecret",QString::fromLatin1(QByteArray(reinterpret_cast<const char *>(raw),sizeof raw).toHex()));
    endpointMusic->setEnabled(false);pairMusic->setText(QStringLiteral("Отменить"));connectNow->hide();
    musicStatus->setText(QStringLiteral("Связь с сервером…"));musicStatus->show();
    pairWait->start(0);
});
connect(connectNow,&QPushButton::clicked,remoteMusic,[=](){
    musicTabs->button(4)->click();
    if(remoteMusic->property("pairSecret").toString().isEmpty())pairMusic->click();
});
connect(forgetMusic,&QPushButton::clicked,remoteMusic,[=](){
    if(remoteMusic->property("pending").toBool())return;
    musicCredential(remoteMusic->property("host").toString(),"delete");
    musicPrefs->remove("queueHost");attachMusic({},{});
    musicStatus->setText(QStringLiteral("Музыка отключена на этом ПК"));
});
*musicSend=[submitMusic](QString op,QJsonObject extra){submitMusic(op,extra);};
auto musicButton=[&](QLayout *into,QString op,QString title,const char *kind){
    auto *key=StudioMusic::button(title,kind,playerPage);
    key->setObjectName("StudioMusic_"+op);into->addWidget(key);
    connect(key,&QPushButton::clicked,remoteMusic,[op,submitMusic,remoteMusic](){
        // While the music is stopped by the emergency key the sound comes back only together with the server.
        if(op=="pause"&&remoteMusic->property("halted").toBool()&&StudioMusicLink::command()){StudioMusicLink::command()("resume");return;}
        if(op=="restart")submitMusic("seek",{{"pos",0}});else submitMusic(op);});
    return key;
};
musicButton(mainKeys,"pause",QStringLiteral("⏸  Пауза"),"pill");musicButton(mainKeys,"like",QStringLiteral("♥  Нравится"),"like");musicButton(mainKeys,"skip",QStringLiteral("⏭  Пропустить"),"plain");
{
    auto *ban=StudioMusic::button(QStringLiteral("🚫"),"plain",playerPage);ban->setObjectName("StudioMusic_ban");ban->hide();
    ban->setToolTip(QStringLiteral("Забанить трек, исполнителя или зрителя"));ban->setAccessibleName(QStringLiteral("Забанить"));mainKeys->addWidget(ban);
    connect(ban,&QPushButton::clicked,remoteMusic,[remoteMusic,openBan](){openBan(remoteMusic->property("track").toString(),remoteMusic->property("title").toString(),remoteMusic->property("viewer").toString());});
}
{
    musicButton(moreKeys,"restart",QStringLiteral("⏮  Сначала"),"plain");musicButton(moreKeys,"open",QStringLiteral("Закрыть заказы"),"plain");
    musicButton(moreKeys,"background",QStringLiteral("Фон выключен"),"plain");musicButton(moreKeys,"undo",QStringLiteral("Вернуть трек"),"plain");
    auto *toEnd=new QCheckBox(QStringLiteral("Доигрывать фон до конца"),playerPage);toEnd->setObjectName("StudioMusic_playToEnd");moreKeys->addWidget(toEnd);
    connect(toEnd,&QCheckBox::clicked,remoteMusic,[submitMusic](){submitMusic("playToEnd");});
}
{
    auto *clear=StudioMusic::button(QStringLiteral("Очистить"),"danger",playerPage);clear->setObjectName("StudioMusic_clear");queueHead->addWidget(clear);
    connect(clear,&QPushButton::clicked,remoteMusic,[remoteMusic,submitMusic](){
        if(QMessageBox::question(remoteMusic,QStringLiteral("Очередь"),QStringLiteral("Убрать все заказы из очереди? Баллы зрителям вернутся. Отменить можно в течение 5 минут."),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)==QMessageBox::Yes)submitMusic("clear");
    });
}
musicButton(addRow,"add",QStringLiteral("Добавить"),"main");
musicButton(playlistRow,"playlist",QStringLiteral("Добавить"),"main");
connect(songQuery,&QLineEdit::returnPressed,remoteMusic,[submitMusic](){submitMusic("add");});
connect(playlistQuery,&QLineEdit::returnPressed,remoteMusic,[submitMusic](){submitMusic("playlist");});
connect(songSeek,&QSlider::sliderPressed,remoteMusic,[songSeek,remoteMusic](){songSeek->setProperty("seekingUid",remoteMusic->property("track"));});
connect(songSeek,&QSlider::sliderReleased,remoteMusic,[submitMusic](){submitMusic("seek");});
auto placeWeb=[webCard,providerBox,musicTabs](){
    const int service=providerBox->currentIndex();
    webCard->setVisible(service==0?musicTabs->checkedId()==4:service<4);
};
placeWeb();
connect(providerBox,&QComboBox::currentIndexChanged,webCard,placeWeb);
connect(musicTabs,&QButtonGroup::idClicked,remoteMusic,[=](int id){
    for(int i=0;i<musicPages.size();++i)musicPages.at(i)->setVisible(i==id);
    if(id==1)qobject_cast<QVBoxLayout *>(musicPages.at(1)->layout())->insertWidget(0,musicSide);
    else if(id==0)rightColumn->insertWidget(1,musicSide);
    placeWeb();remoteMusic->setProperty("stale",true);submitMusic("state");
});
auto *musicRefresh=new QTimer(remoteMusic);
connect(musicRefresh,&QTimer::timeout,remoteMusic,[remoteMusic,submitMusic](){
    if(!remoteMusic->isVisible()||remoteMusic->visibleRegion().isEmpty())return;
    const int ticks=remoteMusic->property("ticks").toInt()+1;
    // A tab that was opened while another request was running gets its lists at once.
    const bool due=ticks>=7||(remoteMusic->property("stale").toBool()&&!remoteMusic->property("pending").toBool());
    remoteMusic->setProperty("ticks",due?0:ticks);
    if(due)submitMusic("state");
});
musicRefresh->start(1000);
connect(musicDock,&QDockWidget::visibilityChanged,musicBody,[submitMusic,providerBox,remoteMusic](bool shown){
    if(shown&&providerBox->currentIndex()==0){remoteMusic->setProperty("stale",true);submitMusic("state");}
});
