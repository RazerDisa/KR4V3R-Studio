// The browser plugin and frontend are separate Qt modules. Dispatch only on the GUI thread.
auto musicPlayerValid=[](obs_source_t *src,const QUrl &origin){
    if(!src||QString::fromUtf8(obs_source_get_unversioned_id(src))!="browser_source")return false;
    OBSDataAutoRelease data=obs_source_get_settings(src);
    const QUrl target(QString::fromUtf8(obs_data_get_string(data,"url")));
    return target.scheme()=="https" && target.host()==origin.host() && target.port(443)==origin.port(443)
        && target.path()=="/overlay.html" && obs_data_get_bool(data,"reroute_audio") && QUrlQuery(target).queryItemValue("sound")=="1";
};
auto *levelSync=new QTimer(body);
connect(levelSync,&QTimer::timeout,body,[this,musicPlayerValid](){
    const auto i=extraBrowserDockNames.indexOf(QStringLiteral("KR4V3R Music"));
    if(i<0||i>=extraBrowserDocks.size()||i>=extraBrowserDockTargets.size()||!extraBrowserDocks[i]->isVisible())return;
    auto *sync=extraBrowserDocks[i]->findChild<QAction *>("kr4MusicLevels");
    if(!sync)return;
    OBSSourceAutoRelease src=obs_get_source_by_name("KR4V3R Music Player");
    const bool ready=musicPlayerValid(src,QUrl(extraBrowserDockTargets.at(i)));
    const QString levels=ready?QStringLiteral("%1,%2,%3").arg(studio_get_gain(src,0)).arg(studio_get_gain(src,1)).arg(studio_get_gain(src,2)):QStringLiteral("-1,-1,-1");
    if(sync->data().toString()!=levels){sync->setData(levels);sync->trigger();}
});
levelSync->start(850);
auto addMusicSource=[this,pickStudioScenes,reloadStudio](QUrl origin,QUrl url,bool overlay,bool all){
    const QString title=QStringLiteral("KR4V3R Music");
    auto warn=[this,title](QString text){QMessageBox::warning(this,title,text);};
    if(qApp->property("studioNoBrowser").toBool()){
        warn(QStringLiteral("Для воспроизведения и веб-оверлея включите Chromium и перезапустите Studio. Управление очередью доступно без Chromium."));
        return;
    }
    const auto trusted=[origin](const QUrl &link){
        return origin.isValid()&&origin.scheme()=="https"&&!origin.host().isEmpty()&&link.isValid()&&
            link.scheme()=="https"&&link.host()==origin.host()&&link.port(443)==origin.port(443)&&link.userInfo().isEmpty();
    };
    const auto name=(overlay?QStringLiteral("KR4V3R • Сейчас играет"):QStringLiteral("KR4V3R Music Player")).toUtf8();
    OBSSourceAutoRelease existing=obs_get_source_by_name(name.constData());
    const QUrlQuery query(url);
    if (!trusted(url) || url.path()!="/overlay.html" || url.hasFragment() ||
        query.queryItemValue("key").isEmpty() || query.queryItems().size()!=(overlay?1:3) ||
        (!overlay && (query.queryItemValue("sound")!="1" || query.queryItemValue("view")!="0"))) {
        warn(QStringLiteral("Проверьте ссылку и домен музыкальной панели."));
        return;
    }
    if (existing) {
        OBSDataAutoRelease old = obs_source_get_settings(existing);
        if (QString::fromUtf8(obs_source_get_unversioned_id(existing))!="browser_source" ||
            QUrl(QString::fromUtf8(obs_data_get_string(old,"url")))!=url) {
            warn(QStringLiteral("Имя уже занято другим источником. Проверьте источник перед сменой канала."));
            return;
        }
    }
    auto scenes=pickStudioScenes(QString::fromUtf8(name),all);
    if(scenes.empty())return;
    OBSDataAutoRelease settings = obs_data_create();
    obs_data_set_string(settings,"url",url.toEncoded().constData());
    obs_data_set_int(settings,"width",overlay?600:640);
    obs_data_set_int(settings,"height",overlay?140:360);
    obs_data_set_bool(settings,"reroute_audio",true);
    obs_data_set_bool(settings,"shutdown",false);
    OBSSourceAutoRelease created = existing ? nullptr : obs_source_create("browser_source",name.constData(),settings,nullptr);
    obs_source_t *source = existing;
    if (!source) {
        source = created;
        if (!source || !obs_source_get_output_flags(source)) { warn(QStringLiteral("Не удалось создать браузерный источник.")); return; }
        obs_source_set_audio_mixers(source,overlay?0:3);
        if (overlay) obs_source_set_muted(source,true);
        else {
            studio_set_gain(source,0,15);
            studio_set_gain(source,1,60);
            studio_set_gain(source,2,0);
        }
    }
    int added=0, failed=0, skipped=0;
    for (auto &scene : scenes) {
        if (obs_scene_find_source_recursive(scene,name.constData())) ++skipped;
        else if (obs_scene_add(scene,source)) ++added;
        else ++failed;
    }
    if (added) SaveProject();
    reloadStudio();
    QMessageBox::information(this,title,QStringLiteral("Добавлено в сцен — %1. Уже есть — %2. Ошибок — %3.").arg(added).arg(skipped).arg(failed));
};
auto *sceneCard=StudioMusic::card(leftColumn,playerPage,"MusicCardStudio");
leftColumn->removeWidget(sceneCard->parentWidget());leftColumn->insertWidget(leftColumn->count()-1,sceneCard->parentWidget());
sceneCard->addWidget(StudioMusic::label(QStringLiteral("KR4V3R Studio   ·   Сцены и звук"),"MusicAccent",playerPage));
sceneCard->addLayout(sceneKeys);
{
    auto update=[frame=sceneCard->parentWidget(),remoteMusic](){frame->setVisible(remoteMusic->property("direct").toBool());};
    update();connect(musicPulse,&QTimer::timeout,remoteMusic,update);
    auto *mix=StudioMusic::button(QStringLiteral("Настроить разделение громкости"),"left",playerPage);sceneKeys->addWidget(mix,1,1);mix->setProperty("place",3);
    connect(mix,&QPushButton::clicked,remoteMusic,[this](){if(auto *key=findChild<QToolButton *>("StudioMixerKey"))key->click();});
}
sceneCard->addWidget(StudioMusic::label(QStringLiteral("Один плеер для всех сцен. Оверлей показывает трек без звука."),"MusicMuted",playerPage,true));
struct SceneKey {const char *title;bool overlay,all;};
int scenePlace=0;
for(const SceneKey &kind:{SceneKey{"Добавить плеер на сцену",false,false},SceneKey{"Добавить «Сейчас играет» на сцену",true,false},SceneKey{"Добавить плеер во все сцены",false,true}}){
    const bool overlay=kind.overlay,all=kind.all;
    auto *add=StudioMusic::button(QString::fromUtf8(kind.title),scenePlace?"left":"leftMain",playerPage);
    sceneKeys->addWidget(add,scenePlace/2,scenePlace%2);add->setProperty("place",scenePlace++);
    connect(add,&QPushButton::clicked,remoteMusic,[remoteMusic,overlay,all,addMusicSource,networkMusic,tokenMusic,add](){
        const auto host=remoteMusic->property("host").toString();
        if(host.isEmpty()||!remoteMusic->property("direct").toBool())return;
        QNetworkRequest req{QUrl(host+"/studio/sources")};
        req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::ManualRedirectPolicy);
        req.setHeader(QNetworkRequest::ContentTypeHeader,"application/json");
        req.setRawHeader("Authorization","Bearer "+tokenMusic->text().toLatin1());
        req.setTransferTimeout(15000);
        add->setEnabled(false);
        auto *reply=networkMusic->post(req,QByteArray("{}"));
        QObject::connect(reply,&QNetworkReply::finished,remoteMusic,[reply,remoteMusic,overlay,all,addMusicSource,host,add](){
            reply->deleteLater();add->setEnabled(true);
            if(remoteMusic->property("host").toString()!=host||!remoteMusic->property("direct").toBool())return;
            auto link=QJsonDocument::fromJson(reply->read(65536)).object().value(overlay?"overlay":"player").toString();
            if(link.isEmpty()){
                // An older server cannot hand out links: ask for one from its web panel.
                bool ok=false;
                link=QInputDialog::getText(remoteMusic,QStringLiteral("KR4V3R Music"),
                    overlay?QStringLiteral("Вставьте ссылку оверлея с подключённого сервера"):QStringLiteral("Вставьте ссылку плеера с подключённого сервера"),
                    QLineEdit::Password,{},&ok).trimmed();
                if(!ok)return;
            }
            if(!link.isEmpty()&&remoteMusic->property("host").toString()==host)addMusicSource(QUrl(host),QUrl(link,QUrl::StrictMode),overlay,all);
        });
    });
}
fitMusic(musicScroll->viewport()->width());
auto *musicBridge = new QAction(qApp);
musicBridge->setObjectName("kr4MusicBridge");
connect(body,&QObject::destroyed,musicBridge,&QObject::deleteLater);
connect(musicBridge,&QAction::triggered,body,[this,renderQueue,remoteMusic,studioOverlay,addMusicSource,musicPlayerValid,musicBridge,panel,showPacSetting,inputsStudio,scrollStudio,reloadStudio]() {
    const auto args = musicBridge->data().toList();
    if(args.size()!=3)return;
    const auto request=args.at(2).toString();
    if(request.startsWith("goal|")||request.startsWith("local|")||request.startsWith("wide|")){
        auto *senderView=qobject_cast<QWidget *>(args.at(0).value<QObject *>());
        if(!senderView||!senderView->isVisible())return;
        const int port=request.startsWith("goal|")?3777:3000;
        const auto local=[port](const QUrl &u){
            return u.isValid() && u.scheme()=="http" && u.port()==port &&
                (u.host()=="localhost"||u.host()=="127.0.0.1") && u.userInfo().isEmpty();
        };
        const QUrl origin(args.at(1).toString(),QUrl::StrictMode);
        const QUrl link(request.mid(request.indexOf('|')+1),QUrl::StrictMode);
        if(!local(origin)||!local(link))return;
        for(int i=0;i<extraBrowserDocks.size()&&i<extraBrowserDockTargets.size();++i){
            if(!extraBrowserDocks[i]->isAncestorOf(senderView))continue;
            const QUrl expectedUrl(extraBrowserDockTargets.at(i));
            if(!local(expectedUrl)||origin.host()!=expectedUrl.host())return;
            if(expectedUrl.path()!="/glass/settings.html"&&expectedUrl.path()!="/"&&expectedUrl.path()!="/tts/"&&expectedUrl.path()!="/tts")return;
            studioOverlay(link,request.startsWith("wide|"));
            return;
        }
        return;
    }
    const QString title=QStringLiteral("KR4V3R Music");
    const auto idx = extraBrowserDockNames.indexOf(title);
    if (args.size()!=3 || idx<0 || idx>=extraBrowserDocks.size() || idx>=extraBrowserDockTargets.size()) return;
    auto *senderWidget = qobject_cast<QWidget *>(args.at(0).value<QObject *>());
    if (!senderWidget || !extraBrowserDocks[idx]->isAncestorOf(senderWidget)) return;
    const QUrl expected(extraBrowserDockTargets.at(idx));
    auto trusted = [expected](const QUrl &u) {
        return expected.scheme()=="https" && u.isValid() && u.scheme()=="https" && !u.host().isEmpty() &&
            u.host()==expected.host() && u.port(443)==expected.port(443) && u.userInfo().isEmpty();
    };
    auto warn = [this,title](const QString &msg){ QMessageBox::warning(this,title,msg); };
    if (!trusted(QUrl(args.at(1).toString()))) {
        warn(QStringLiteral("Адрес панели отличается от адреса док-панели. Проверьте домен."));
        return;
    }
    if(request.startsWith("playerState|")){
        auto state=QJsonDocument::fromJson(request.mid(12).toUtf8()).object();
        if(!remoteMusic->property("direct").toBool())renderQueue(state);
        return;
    }
    const auto parts = args.at(2).toString().split('|');
    if (parts.size()!=2) return;
    const auto action = parts.first();
    const QUrl url(parts.last(),QUrl::StrictMode);
    auto confirm = [this,title](const QString &msg) {
        return QMessageBox::question(this,title,msg,QMessageBox::Yes|QMessageBox::No,QMessageBox::No)==QMessageBox::Yes;
    };
    if (action=="pac") {
        if (!trusted(url) || url.hasQuery() || url.hasFragment() || url.path()!="/proxy.pac" || url.toEncoded().size()>=1024) {
            warn(QStringLiteral("Нужен адрес /proxy.pac на сервере панели."));
            return;
        }
        if (!confirm(QStringLiteral("Разрешить %1 задавать правила прокси для всех веб-панелей и браузерных источников Studio после перезапуска?").arg(url.authority()))) return;
        auto *cfg = App()->GetUserConfig();
        config_set_string(cfg,"Studio","MusicPAC",url.toEncoded().constData());
        if (config_save_safe(cfg,"tmp",nullptr)!=0) warn(QStringLiteral("Не удалось сохранить адрес PAC."));
        else QMessageBox::information(this,title,QStringLiteral("Адрес сохранён. Перезапустите Studio для применения."));
        showPacSetting();
        return;
    }
    const bool overlay = action=="overlay";
    const bool all = action=="all";
    const QByteArray name = (overlay ? QStringLiteral("KR4V3R • Сейчас играет") : QStringLiteral("KR4V3R Music Player")).toUtf8();
    OBSSourceAutoRelease existing = obs_get_source_by_name(name.constData());
    if(action=="music0"||action=="music1"||action=="music2"){
        bool ok=false;
        const int percent=parts.last().toInt(&ok);
        if(ok && percent>=0 && percent<=100 && musicPlayerValid(existing,expected)){
            studio_set_gain(existing,action=="music0"?0:(action=="music1"?1:2),percent);
            SaveProject();
            if(inputsStudio->isVisible())reloadStudio();
        }
        if(auto *sync=senderWidget->findChild<QAction *>("kr4MusicLevels"))sync->setData(QVariant());
        return;
    }
    auto selectPlayer = [=](obs_source_t *src) {
        reloadStudio();
        inputsStudio->setCurrentIndex(inputsStudio->findData(QString::fromUtf8(obs_source_get_uuid(src))));
        panel->show();
        panel->raise();
        scrollStudio->ensureWidgetVisible(inputsStudio,0,45);
    };
    if (action=="mix") {
        if (existing) {selectPlayer(existing); if(auto *key=findChild<QToolButton *>("StudioMixerKey"))key->click();}
        else warn(QStringLiteral("Сначала добавьте плеер на сцену."));
        return;
    }
    if (!overlay && !all && action!="player") return;
    addMusicSource(expected,url,overlay,all);
});
