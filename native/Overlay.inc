auto pickStudioScenes=[this](const QString &title,bool all=false){
    std::vector<OBSScene> scenes;
    obs_enum_scenes([](void *data,obs_source_t *src){
        if(auto *scene=obs_scene_from_source(src);scene&&!obs_source_is_group(src))
            static_cast<std::vector<OBSScene> *>(data)->emplace_back(scene);
        return true;
    },&scenes);
    if(scenes.empty()){statusBar()->showMessage(QStringLiteral("Сначала создайте сцену"),5000);return scenes;}
    QDialog box(this);
    box.setObjectName("StudioScenePicker");
    box.setWindowTitle(QStringLiteral("Добавить на сцены • %1").arg(title));
    auto *layout=new QVBoxLayout(&box);
    auto *list=new QListWidget(&box);
    list->setSelectionMode(QAbstractItemView::NoSelection);
    auto current=GetCurrentScene();
    for(auto &scene:scenes){
        auto *src=obs_scene_get_source(scene);
        auto *row=new QListWidgetItem(QString::fromUtf8(obs_source_get_name(src)),list);
        row->setCheckState(all||(current&&src==obs_scene_get_source(current))?Qt::Checked:Qt::Unchecked);
    }
    auto *buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel,&box);
    auto *ok=buttons->button(QDialogButtonBox::Ok);
    buttons->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("Отмена"));
    auto *every=new QPushButton(QStringLiteral("На все сцены"),&box);
    every->setAutoDefault(false);
    layout->addWidget(list);
    layout->addWidget(every);
    layout->addWidget(buttons);
    auto refresh=[list,ok](){
        int n=0;
        for(int i=0;i<list->count();++i)if(list->item(i)->checkState()==Qt::Checked)++n;
        ok->setEnabled(n>0);
        ok->setText(QStringLiteral("Добавить (%1)").arg(n));
    };
    connect(list,&QListWidget::itemChanged,&box,refresh);
    connect(every,&QPushButton::clicked,&box,[list,&box](){
        for(int i=0;i<list->count();++i)list->item(i)->setCheckState(Qt::Checked);
        box.accept();
    });
    connect(buttons,&QDialogButtonBox::accepted,&box,&QDialog::accept);
    connect(buttons,&QDialogButtonBox::rejected,&box,&QDialog::reject);
    refresh();
    box.resize(410,390);
    const bool accepted=box.exec()==QDialog::Accepted;
    for(int i=list->count()-1;i>=0;--i)
        if(!accepted||list->item(i)->checkState()!=Qt::Checked||obs_source_removed(obs_scene_get_source(scenes[i])))
            scenes.erase(scenes.begin()+i);
    return scenes;
};
// Resolve the current scene at click time. Keep the same source, gains and
// user-defined transform when a browser overlay already exists.
auto studioOverlay=[this,reloadStudio,pickStudioScenes](QUrl link,bool wide=false,bool nativeChat=false,QString recordId={})->QString {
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
            base=recordId=="board"?QStringLiteral("Таймеры и цели"):timer?QStringLiteral("Таймеры"):QStringLiteral("Цели и счётчики");
            if(!params.isEmpty()){
                if(params.size()!=1||params.first().first!="name")return {};
                const auto label=params.first().second.simplified();
                if(label.isEmpty()||label.size()>250)return {};
                base=(timer?QStringLiteral("Таймер • "):QStringLiteral("Цель • "))+label.left(90);
            }
        }else if(!params.isEmpty()&&!(nativeChat&&route=="/glass/index.html"))return {};
        else if(route=="/glass/index.html"){base="Glass Chat";w=420;h=720;}
        else if(speech){
            const bool alerts=recordId=="alerts";
            base=alerts?"KR4V3R Alerts":"Stream Panel TTS";w=alerts?800:1920;h=alerts?600:1080;
        }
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
    if((qApp->property("studioNoBrowser").toBool()||qApp->property("studioNoNode").toBool())&&recordId.isEmpty()){
        statusBar()->showMessage(QStringLiteral("Для веб-оверлея нужны Chromium и локальный сервис"),6000);return {};
    }
    auto targets=pickStudioScenes(base);
    if(targets.empty())return {};
    auto &scene=targets.front();
    const bool nativeRecord=!recordId.isEmpty()&&link.port()==3000&&(route=="/timer.html"||route=="/goal.html");
    const bool nativeMessages=recordId=="studio_chat"&&route=="/glass/index.html";
    const bool localSpeech=speech&&recordId=="speech",localAlerts=speech&&recordId=="alerts";
    const bool nativeFund=route=="/overlay"&&!recordId.isEmpty()&&link.port()==3777;
    const QByteArray sourceType=nativeFund?"kr4v3r_fund":localSpeech?"kr4v3r_tts":localAlerts?"kr4v3r_alerts":nativeMessages?"kr4v3r_chat":nativeRecord?recordId=="board"?"kr4v3r_board":(route=="/timer.html"?"kr4v3r_timer":"kr4v3r_goal"):"browser_source";
    struct OverlayLookup {QUrl url;obs_scene_t *scene;QString match;QByteArray type;QString record;};
    OverlayLookup lookup{link,scene,{},sourceType,recordId};
    obs_enum_sources([](void *data,obs_source_t *src){
        auto &search=*static_cast<OverlayLookup *>(data);
        if(QByteArray(obs_source_get_unversioned_id(src))!=search.type)return true;
        OBSDataAutoRelease cfg=obs_source_get_settings(src);
        if(search.type!="browser_source"){
            if(QString::fromUtf8(obs_data_get_string(cfg,"record"))!=search.record)return true;
            const auto *label=obs_source_get_name(src);
            search.match=QString::fromUtf8(label);
            return obs_scene_find_source_recursive(search.scene,label)==nullptr;
        }
        if(obs_data_get_bool(cfg,"is_local_file"))return true;
        QUrl other(QString::fromUtf8(obs_data_get_string(cfg,"url")));
        if(other.host()=="localhost"||other.host()=="127.0.0.1")other.setHost(search.url.host());
        if(other!=search.url)return true;
        const auto *name=obs_source_get_name(src);
        search.match=QString::fromUtf8(name);
        return obs_scene_find_source_recursive(search.scene,name)==nullptr;
    },&lookup);
    QString name=lookup.match;
    if(name.isEmpty()){
        name=base;
        for(int i=2;;++i){
            OBSSourceAutoRelease used=obs_get_source_by_name(name.toUtf8().constData());
            if(!used)break;
            name=base+QStringLiteral(" (%1)").arg(i);
        }
    }
    OBSDataAutoRelease settings=obs_data_create();
    if(nativeRecord||nativeMessages||localSpeech||localAlerts||nativeFund)obs_data_set_string(settings,"record",recordId.toUtf8().constData());
    else obs_data_set_string(settings,"url",link.toEncoded().constData());
    obs_data_set_int(settings,"width",w);
    obs_data_set_int(settings,"height",h);
    obs_data_set_bool(settings,"reroute_audio",true);
    obs_data_set_bool(settings,"shutdown",false);
    OBSSourceAutoRelease source=lookup.match.isEmpty()?obs_source_create(sourceType.constData(),name.toUtf8().constData(),settings,nullptr):obs_get_source_by_name(name.toUtf8().constData());
    if(!source||!obs_source_get_output_flags(source)){statusBar()->showMessage(QStringLiteral("Не удалось создать источник"),5000);return {};}
    if(speech&&lookup.match.isEmpty()){
        obs_source_set_audio_mixers(source,3);
        studio_set_gain(source,0,25);studio_set_gain(source,1,80);studio_set_gain(source,2,0);
    }
    int added=0,found=0,failed=0;
    for(auto &target:targets){
        if(auto *item=obs_scene_find_source_recursive(target,name.toUtf8().constData())){
            if(!obs_sceneitem_visible(item))obs_sceneitem_set_visible(item,true);
            ++found;
        }else if(obs_scene_add(target,source))++added;
        else ++failed;
    }
    SaveProject();
    reloadStudio();
    statusBar()->showMessage(QStringLiteral("%1 • Добавлено: %2 • Уже есть: %3 • Ошибок: %4").arg(name).arg(added).arg(found).arg(failed),6000);
    return added+found?name:QString();
};
