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
        QStringLiteral("Прямое управление очередью работает без открытой панели. Веб-плеер подключается отдельно.") :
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

auto *remoteMusic=new QFrame(body);
auto *remoteLayout=new QVBoxLayout(remoteMusic);
auto *musicStatus=new QLabel(QStringLiteral("Откройте панель музыки и войдите в канал. Управление очередью появится здесь."),remoteMusic);
musicStatus->setTextFormat(Qt::PlainText);musicStatus->setWordWrap(true);
auto *songList=new QListWidget(remoteMusic);songList->setMinimumHeight(125);
auto *songQuery=new QLineEdit(remoteMusic);
songQuery->setPlaceholderText(QStringLiteral("Название, ссылка на трек или плейлист"));
auto *controlsGrid=new QGridLayout;
remoteLayout->addWidget(musicStatus);remoteLayout->addWidget(songList);remoteLayout->addWidget(songQuery);remoteLayout->addLayout(controlsGrid);
layoutStudio->addWidget(remoteMusic);
auto showRemote=[remoteMusic](int index){remoteMusic->setVisible(index==0);};
showRemote(providerBox->currentIndex());
connect(providerBox,&QComboBox::currentIndexChanged,remoteMusic,showRemote);
auto renderQueue=[remoteMusic,musicStatus,songList](const QJsonObject &state){
        if(state.isEmpty())return;
        if(state.contains("error")){
            remoteMusic->setProperty("synced",false);
            musicStatus->setText(state.value("error").toString().left(160));return;
        }
        remoteMusic->setProperty("synced",true);
        remoteMusic->setProperty("track",state.value("uid").toString());
        remoteMusic->setProperty("channel",state.value("channel").toString());
        QString currentTitle=state.value("title").toString();
        if(currentTitle.isEmpty())currentTitle=QStringLiteral("Нет трека");
        musicStatus->setText(currentTitle+QStringLiteral("   •   В очереди %1").arg(state.value("count").toInt())+"  "+state.value("feedback").toString());
        auto renameKey=[remoteMusic](QString op,QString label){
            if(auto *key=remoteMusic->findChild<QPushButton *>("StudioMusic_"+op))key->setText(label);
        };
        renameKey("pause",state.value("paused").toBool()?QStringLiteral("Продолжить"):QStringLiteral("Пауза"));
        renameKey("open",state.value("open").toBool()?QStringLiteral("Закрыть заказы"):QStringLiteral("Открыть заказы"));
        renameKey("background",state.value("background").toBool()?QStringLiteral("Выключить фон"):QStringLiteral("Включить фон"));
        const auto selected=songList->currentItem()?songList->currentItem()->data(Qt::UserRole).toString():QString();
        const int offset=songList->verticalScrollBar()->value();
        songList->clear();
        for(auto entry:state.value("items").toArray()){
            const auto row=entry.toObject();
            auto *item=new QListWidgetItem(row.value("title").toString()+"  ·  "+row.value("user").toString(),songList);
            item->setData(Qt::UserRole,row.value("uid").toString());
            if(!selected.isEmpty()&&row.value("uid").toString()==selected)songList->setCurrentItem(item);
        }
        songList->verticalScrollBar()->setValue(offset);return;
    };
auto *networkMusic=new QNetworkAccessManager(remoteMusic);
auto *pairMusic=new QPushButton(QStringLiteral("Подключить напрямую"),remoteMusic);
auto *forgetMusic=new QPushButton(QStringLiteral("Отключить на этом ПК"),remoteMusic);
auto *pairRow=new QHBoxLayout;
pairRow->addWidget(pairMusic);pairRow->addWidget(forgetMusic);
remoteLayout->insertLayout(0,pairRow);
auto *endpointMusic=new QLineEdit(remoteMusic);
endpointMusic->setPlaceholderText(QStringLiteral("https://адрес вашего музыкального сервера"));
endpointMusic->setText(musicPrefs->value("queueHost").toString());
remoteLayout->insertWidget(0,endpointMusic);
auto *tokenMusic=new QLineEdit(remoteMusic);
tokenMusic->setEchoMode(QLineEdit::Password);
tokenMusic->hide();
auto queueHost=[](QString text){
    QUrl u(text.trimmed(),QUrl::StrictMode);
    if(!u.isValid()||u.scheme()!="https"||u.host().isEmpty()||!u.userInfo().isEmpty()||u.hasQuery()||u.hasFragment()||(!u.path().isEmpty()&&u.path()!="/"))return QString();
    u.setPath(QString());return u.toString();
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
    pairMusic->setVisible(token.isEmpty());forgetMusic->setVisible(!token.isEmpty());
    remoteMusic->setProperty("direct",!token.isEmpty());
    remoteMusic->setProperty("synced",false);
    remoteMusic->setProperty("host",host);
    songList->clear();
    musicStatus->setText(token.isEmpty()?QStringLiteral("Укажите адрес сервера и подключите Studio."):QStringLiteral("Подключение к серверу…"));
};
const auto storedMusicHost=queueHost(endpointMusic->text());
attachMusic(storedMusicHost,musicCredential(storedMusicHost,"read"));
auto submitMusic=[this,remoteMusic,musicStatus,songList,songQuery,networkMusic,renderQueue,tokenMusic](QString op){
    if(remoteMusic->property("pending").toBool()){if(op!="state")musicStatus->setText(QStringLiteral("Дождитесь ответа сервера и повторите действие"));return;}
    if(op!="state"&&!remoteMusic->property("synced").toBool()){musicStatus->setText(QStringLiteral("Нажмите «Обновить очередь»."));return;}
    if((op=="add"||op=="playlist")&&songQuery->text().trimmed().isEmpty()){songQuery->setFocus();return;}
    if((op=="remove"||op=="up"||op=="down")&&!songList->currentItem())return;
    if(op=="remove"&&QMessageBox::question(this,QStringLiteral("Очередь"),QStringLiteral("Убрать выбранный трек из очереди?"))!=QMessageBox::Yes)return;
    QJsonObject data{{"op",op},{"uid",remoteMusic->property("track").toString()},{"channel",remoteMusic->property("channel").toString()},
        {"item",songList->currentItem()?songList->currentItem()->data(Qt::UserRole).toString():QString()},
        {"query",op=="add"||op=="playlist"?songQuery->text().trimmed().left(500):QString()}};
    if(remoteMusic->property("direct").toBool()){
        const auto host=remoteMusic->property("host").toString();
        QNetworkRequest req{QUrl(host+"/studio/queue")};
        req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::ManualRedirectPolicy);
        req.setHeader(QNetworkRequest::ContentTypeHeader,"application/json");
        req.setRawHeader("Authorization","Bearer "+tokenMusic->text().toLatin1());
        req.setTransferTimeout(15000);
        remoteMusic->setProperty("pending",true);
        auto *reply=networkMusic->post(req,QJsonDocument(data).toJson(QJsonDocument::Compact));
        QObject::connect(reply,&QNetworkReply::readyRead,reply,[reply](){if(reply->bytesAvailable()>512000)reply->abort();});
        QObject::connect(reply,&QNetworkReply::finished,remoteMusic,[reply,remoteMusic,renderQueue,host](){
            reply->deleteLater();remoteMusic->setProperty("pending",false);
            if(!remoteMusic->property("direct").toBool()||remoteMusic->property("host").toString()!=host)return;
            const int http=reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            const auto response=QJsonDocument::fromJson(reply->readAll()).object();
            if(http!=200||!response.value("items").isArray()){
                renderQueue(QJsonObject{{"error",http==401?QStringLiteral("Проверьте ключ Studio. Отключите и подключите сервер заново."):response.value("error").toString(QStringLiteral("Сервер не отвечает или не поддерживает прямое подключение"))}});return;
            }
            renderQueue(response);
        });return;
    }
    if(qApp->property("studioNoBrowser").toBool())return;
    const auto index=extraBrowserDockNames.indexOf(QStringLiteral("KR4V3R Music"));
    if(index<0||index>=extraBrowserDocks.size()||index>=extraBrowserDockTargets.size()){
        musicStatus->setText(QStringLiteral("Сначала подключите панель KR4V3R Music."));return;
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

connect(pairMusic,&QPushButton::clicked,remoteMusic,[=](){
    const auto host=queueHost(endpointMusic->text());
    if(host.isEmpty()){musicStatus->setText(QStringLiteral("Нужен адрес HTTPS без пути и параметров"));return;}
    QDesktopServices::openUrl(QUrl(host+"/studio"));
    bool ok=false;
    const auto token=QInputDialog::getText(remoteMusic,QStringLiteral("Подключение очереди"),QStringLiteral("Выдайте ключ на %1/studio и вставьте его сюда").arg(host),QLineEdit::Password,{},&ok).trimmed();
    if(!ok)return;
    if(!QRegularExpression("^[0-9a-f]{64}$").match(token).hasMatch()){musicStatus->setText(QStringLiteral("Нужен ключ очереди из раздела Studio"));return;}
    if(musicCredential(host,"save",token.toLatin1()).isEmpty()){musicStatus->setText(QStringLiteral("Windows не сохранила ключ"));return;}
    endpointMusic->setText(host);musicPrefs->setValue("queueHost",host);
    attachMusic(host,token.toLatin1());submitMusic("state");
});
connect(forgetMusic,&QPushButton::clicked,remoteMusic,[=](){
    if(remoteMusic->property("pending").toBool())return;
    musicCredential(remoteMusic->property("host").toString(),"delete");
    musicPrefs->remove("queueHost");attachMusic({},{});
    musicStatus->setText(QStringLiteral("Чтобы отозвать ключ на сервере, откройте /studio и нажмите «Отключить Studio»."));
});
int remoteIndex=0;
auto musicButton=[&](QString op,QString title){
    auto *key=new QPushButton(title,remoteMusic);
    key->setObjectName("StudioMusic_"+op);
    controlsGrid->addWidget(key,remoteIndex/3,remoteIndex%3);++remoteIndex;
    connect(key,&QPushButton::clicked,remoteMusic,[op,submitMusic](){submitMusic(op);});
};
musicButton("state",QStringLiteral("Обновить очередь"));musicButton("pause",QStringLiteral("Пауза"));musicButton("skip",QStringLiteral("Пропустить"));
musicButton("up",QStringLiteral("Выше"));musicButton("down",QStringLiteral("Ниже"));musicButton("remove",QStringLiteral("Убрать"));
musicButton("like",QStringLiteral("В избранное"));musicButton("open",QStringLiteral("Заказы"));musicButton("undo",QStringLiteral("Отменить пропуск"));
musicButton("add",QStringLiteral("Добавить в очередь"));musicButton("playlist",QStringLiteral("Добавить плейлист"));musicButton("background",QStringLiteral("Фон"));
auto *musicRefresh=new QTimer(remoteMusic);
connect(musicRefresh,&QTimer::timeout,remoteMusic,[remoteMusic,submitMusic](){
    if(remoteMusic->isVisible()&&remoteMusic->visibleRegion().isEmpty()==false)submitMusic("state");
});
musicRefresh->start(7000);
