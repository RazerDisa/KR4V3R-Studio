// Resolve the current scene at click time. Keep the same source, gains and
// user-defined transform when a browser overlay already exists.
auto studioOverlay=[this,reloadStudio](QUrl link,bool wide=false)->QString {
    const auto host=link.host();
    if(!link.isValid()||link.scheme()!="http"||!link.userInfo().isEmpty()||link.hasFragment()||
       (host!="localhost"&&host!="127.0.0.1"))return {};
    const auto route=link.path();
    const auto query=QUrlQuery(link);
    const auto params=query.queryItems(QUrl::FullyDecoded);
    QString base;
    int w=600,h=150;
    const bool speech=route=="/player";
    if(link.port()==3000){
        link.setHost("127.0.0.1");
        if(route=="/timer.html"||route=="/goal.html"){
            const bool timer=route=="/timer.html";
            if(!timer)w=800;
            base=timer?QStringLiteral("Таймеры"):QStringLiteral("Цели и счётчики");
            if(!params.isEmpty()){
                if(params.size()!=1||params.first().first!="name")return {};
                const auto label=params.first().second.simplified();
                if(label.isEmpty()||label.size()>250)return {};
                base=(timer?QStringLiteral("Таймер • "):QStringLiteral("Цель • "))+label.left(90);
            }
        }else if(!params.isEmpty())return {};
        else if(speech){base="Stream Panel TTS";w=1920;h=1080;}
        else if(route=="/poll.html"){base=QStringLiteral("Опросы и прогнозы");w=wide?1150:600;h=wide?320:500;}
        else return {};
    }else if(link.port()==3777&&route=="/overlay"){
        link.setHost("localhost");
        if(query.allQueryItemValues("goal").size()>1||query.allQueryItemValues("view").size()>1)return {};
        base="Donate Goal";
        for(const auto &pair:params){
            if(pair.first=="view"&&(pair.second=="bar"||pair.second=="top")){
                base+=pair.second=="bar"?QStringLiteral(" • Шкала"):QStringLiteral(" • Топ");
            }else if(pair.first=="goal"&&QRegularExpression("^[a-zA-Z0-9_-]{1,100}$").match(pair.second).hasMatch()){
                base+=" • "+pair.second.left(32);
            }else return {};
        }
        w=640;h=300;
    }else return {};
    auto scene=GetCurrentScene();
    if(!scene){statusBar()->showMessage(QStringLiteral("Сначала выберите сцену"),5000);return {};}
    struct OverlayLookup {QUrl url;obs_scene_t *scene;QString match;};
    OverlayLookup lookup{link,scene,{}};
    obs_enum_sources([](void *data,obs_source_t *src){
        auto &search=*static_cast<OverlayLookup *>(data);
        if(QByteArray(obs_source_get_unversioned_id(src))!="browser_source")return true;
        OBSDataAutoRelease cfg=obs_source_get_settings(src);
        if(obs_data_get_bool(cfg,"is_local_file"))return true;
        QUrl other(QString::fromUtf8(obs_data_get_string(cfg,"url")));
        if(other.host()=="localhost"||other.host()=="127.0.0.1")other.setHost(search.url.host());
        if(other!=search.url)return true;
        const auto *name=obs_source_get_name(src);
        search.match=QString::fromUtf8(name);
        return obs_scene_find_source_recursive(search.scene,name)==nullptr;
    },&lookup);
    QString name=lookup.match;
    if(!name.isEmpty()){
        if(auto *item=obs_scene_find_source_recursive(scene,name.toUtf8().constData())){
            if(!obs_sceneitem_visible(item)){obs_sceneitem_set_visible(item,true);SaveProject();}
            statusBar()->showMessage(QStringLiteral("Уже на сцене • %1").arg(name),4500);
            return name;
        }
    }else{
        name=base;
        for(int i=2;;++i){
            OBSSourceAutoRelease used=obs_get_source_by_name(name.toUtf8().constData());
            if(!used)break;
            name=base+QStringLiteral(" (%1)").arg(i);
        }
    }
    OBSDataAutoRelease settings=obs_data_create();
    obs_data_set_string(settings,"url",link.toEncoded().constData());
    obs_data_set_int(settings,"width",w);
    obs_data_set_int(settings,"height",h);
    obs_data_set_bool(settings,"reroute_audio",true);
    obs_data_set_bool(settings,"shutdown",false);
    OBSSourceAutoRelease source=lookup.match.isEmpty()?obs_source_create("browser_source",name.toUtf8().constData(),settings,nullptr):obs_get_source_by_name(name.toUtf8().constData());
    if(!source||!obs_source_get_output_flags(source)){statusBar()->showMessage(QStringLiteral("Не удалось открыть браузерный источник"),5000);return {};}
    if(speech&&lookup.match.isEmpty()){
        obs_source_set_audio_mixers(source,3);
        studio_set_gain(source,0,25);studio_set_gain(source,1,80);studio_set_gain(source,2,0);
    }
    if(!obs_scene_add(scene,source)){statusBar()->showMessage(QStringLiteral("Не удалось добавить источник"),5000);return {};}
    SaveProject();
    reloadStudio();
    statusBar()->showMessage(QStringLiteral("Добавлено на сцену • %1").arg(name),4500);
    return name;
};
