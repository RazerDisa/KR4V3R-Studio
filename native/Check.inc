if(qEnvironmentVariable("KR4V3R_UI_CHECK")=="1"){
    QTimer::singleShot(6000,this,[this](){
        const auto least=minimumSizeHint();
        blog(LOG_INFO,"Studio window minimum %dx%d",least.width(),least.height());
        for(auto *dock:findChildren<QDockWidget *>(QString(),Qt::FindDirectChildrenOnly))
            if(!dock->isFloating()&&!dock->isHidden())blog(LOG_INFO,"Studio dock %s minimum %dx%d",dock->objectName().toUtf8().constData(),dock->minimumSizeHint().width(),dock->minimumSizeHint().height());
        if(least.height()<=720)blog(LOG_INFO,"Studio fits a small screen");
    });
    if(qEnvironmentVariableIsSet("GITHUB_ACTIONS")){
        {
            auto *testLink=new StudioLink::Link(this);
            testLink->disconnectNow();testLink->fixture=true;testLink->source="fake-ndi";
            auto *dir=new QTemporaryDir;
            auto *senderTest=new QProcess(testLink);
            const auto path=dir->filePath("fixture.txt");
            auto *waiterLink=new QTimer(testLink);
            connect(waiterLink,&QTimer::timeout,testLink,[testLink,waiterLink,path](){
                QFile data(path);if(!data.open(QIODevice::ReadOnly))return;
                auto fields=data.readAll().trimmed().split(' ');if(fields.size()!=2||fields.at(1).size()!=64)return;
                waiterLink->stop();
                testLink->host="127.0.0.1";testLink->port=fields.first().toUShort();
                testLink->pin=QString::fromLatin1(fields.last());testLink->enabled=true;testLink->pulse();
            });
            connect(&testLink->tick,&QTimer::timeout,testLink,[testLink](){
                if(!testLink->fresh()||testLink->rtt<0)return;
                QJsonObject choice;
                const QSet<QString> visible{"fake-ndi"};
                const bool valid=testLink->route(visible,choice)&&choice.value("sceneCategory").toObject().value("id")=="123";
                auto game=testLink->sample;
                game.remove("gameId");
                testLink->receive(game);
                QJsonObject first,second;
                const bool byName=testLink->route(visible,first)&&first.value("remote").toBool();
                game["title"]="Another game";
                testLink->receive(game);
                const bool changed=testLink->route(visible,second)&&second.value("linkTag")!=first.value("linkTag")&&second.value("exe")==first.value("exe");
                QJsonObject fixed{{"sceneCategory",QJsonObject{{"id","42"}}}};
                const bool priority=testLink->route(visible,fixed)&&fixed.value("sceneCategory").toObject().value("id")=="42";
                testLink->receive({{"kind","desktop"}});
                const bool idle=testLink->route(visible,choice=QJsonObject{})&&choice.value("desktop").toBool();
                testLink->age.invalidate();
                if(valid&&byName&&changed&&priority&&idle&&!testLink->route(visible,choice))
                    blog(LOG_INFO,"Studio Link TLS game desktop and outage verified");
                testLink->disconnectNow();
            });
            senderTest->start(testLink->root+"Link/KR4V3R-Link.exe",QStringList{"--fixture",path});
            waiterLink->start(100);
            QTimer::singleShot(16000,testLink,[testLink,dir,senderTest](){senderTest->kill();testLink->deleteLater();delete dir;});
        }
        const QJsonObject game{{"kind","game_capture"},{"hooked",true},{"exe","game.exe"},{"source","Test"}};
        if(StudioEngine::categoryFor("Test",QJsonArray{game},{}).value("exe")=="game.exe"&&
           StudioEngine::categoryFor("Test",{},{}).value("desktop").toBool()&&
           StudioEngine::categoryFor("Test",QJsonArray{game},QJsonObject{{"ignore",QJsonArray{"game.exe"}}}).value("desktop").toBool())
            blog(LOG_INFO,"Studio native category detection verified");
        QJsonObject sampleMoment{{"live",true},{"now",100000},{"events",70},{"settings",QJsonObject{{"enabled",true},{"maxPerStream",2},{"kinds",QJsonObject{{"event",true}}}}}};
        auto firstMoment=StudioEngine::momentDecision(sampleMoment);
        sampleMoment["pending"]=firstMoment.value("pending");sampleMoment["now"]=103000;
        if(!firstMoment.contains("fire")&&StudioEngine::momentDecision(sampleMoment).contains("fire")){
            sampleMoment["live"]=false;
            if(!StudioEngine::momentDecision(sampleMoment).contains("fire"))blog(LOG_INFO,"Studio native clip gating verified");
        }
        const auto speechCards=StudioEngine::serviceCards("tts",QJsonObject{{"voices",QJsonArray{"voice"}}});
        if(speechCards.size()==3&&speechCards.at(0).toObject().value("link")=="http://127.0.0.1:3000/player"&&
            StudioEngine::serviceCards("clips",{}).at(0).toObject().value("fields").toArray().size()==9&&
            StudioEngine::serviceCards("shout",{}).size()==2&&StudioEngine::serviceCards("category",{}).size()==1&&
            StudioEngine::serviceCards("donate",QJsonObject{{"goals",QJsonArray{QJsonObject{{"goalId","a b"}}}}}).at(0).toObject().value("link").toString().endsWith("a%20b"))
            blog(LOG_INFO,"Studio native service forms verified");
        {
            StudioChat::Buffer mock;
            auto icons=StudioChat::twitchCodes(QStringLiteral("🙂 Kappa"),"25:2-6");
            if(icons.value("Kappa").endsWith("/25/default/dark/2.0")&&StudioChat::allowedImage(QUrl(icons.value("Kappa")))&&
                !StudioChat::allowedImage(QUrl("https://cdn.7tv.app.invalid/icon.webp"))&&
                !StudioChat::allowedImage(QUrl("http://127.0.0.1/icon.webp")))
                blog(LOG_INFO,"Studio native emote parsing and host checks verified");
            mock.prefs=QJsonObject{{"channel","demo"}};
            mock.parse("@id=a :reader!u PRIVMSG #demo :Hello");
            mock.parse("@id=b :nightbot!u PRIVMSG #demo :Bot");
            mock.parse("@id=c;custom-reward-id=reward :viewer!u PRIVMSG #demo :Reward");
            mock.parse("@id=d;source-room-id=1;room-id=2 :viewer!u PRIVMSG #demo :Shared");
            const bool filtered=mock.messages.size()==1&&mock.messages.first().text=="Hello";
            mock.parse("@target-msg-id=a :server CLEARMSG #demo :Hello");
            OBSSourceAutoRelease chatTest=obs_source_create_private("kr4v3r_chat","Native chat test",nullptr);
            if(chatTest&&obs_source_get_width(chatTest)==420&&mock.messages.isEmpty()&&filtered)
                blog(LOG_INFO,"Studio native chat source and moderation verified");
        }
        QTemporaryDir temp;
        if(temp.isValid()){
            StudioEngine::StudioCounters sample(temp.path());
            const auto tid=sample.run("timers","add",{},{{"minutes",5},{"start",false}}).value("result").toString();
            sample.run("timers","start",tid);
            sample.run("timers","pause",tid);
            sample.run("goals","create",{},{{"name","a"},{"kind","goal"},{"target",2},{"source","subs"}});
            const auto reached=sample.run("goals","event",{},{{"kind","gift"},{"amount",2}});
            StudioEngine::StudioCounters restored(temp.path());
            {
                auto &bus=StudioNative::feed();
                bus.publish("timers",sample.run("timers"));
                bus.publish("goals",reached);
                OBSDataAutoRelease cfg=obs_data_create();
                obs_data_set_string(cfg,"record",tid.toUtf8().constData());
                OBSSourceAutoRelease timerSrc=obs_source_create_private("kr4v3r_timer","Native test timer",cfg);
                const auto goalId=reached.value("rows").toArray().at(0).toObject().value("id").toString();
                obs_data_set_string(cfg,"record",goalId.toUtf8().constData());
                OBSSourceAutoRelease goalSrc=obs_source_create_private("kr4v3r_goal","Native test goal",cfg);
                StudioNative::Display testDisplay;
                testDisplay.id=goalId;
                obs_enter_graphics();
                const auto now=QDateTime::currentMSecsSinceEpoch();
                testDisplay.paint(now);
                const bool shown=testDisplay.visible;
                testDisplay.paint(now+4000);
                const bool gone=!testDisplay.visible;
                testDisplay.timer=true;testDisplay.id=tid;
                testDisplay.paint(now);
                if(timerSrc&&goalSrc&&obs_source_get_width(timerSrc)==800&&obs_source_get_height(goalSrc)==144&&
                   shown&&gone&&testDisplay.visible&&testDisplay.previous.contains("00:05:00"))
                    blog(LOG_INFO,"Studio native timer and goal textures verified");
                if(testDisplay.texture)gs_texture_destroy(testDisplay.texture);
                obs_leave_graphics();
                StudioEngine::counters().run("timers");StudioEngine::counters().run("goals");
            }
            {
                OBSDataAutoRelease cfg=obs_data_create();
                obs_data_set_bool(cfg,"show_idle",true);
                OBSSourceAutoRelease wall=obs_source_create_private("kr4v3r_board","Native test board",cfg);
                StudioNative::Board board;board.idle=true;
                StudioNative::feed().publish("timers",sample.run("timers"));StudioNative::feed().publish("goals",reached);
                obs_enter_graphics();
                board.paint(QDateTime::currentMSecsSinceEpoch());
                const bool drawn=board.texture&&gs_texture_get_height(board.texture)==board.areaHeight;
                if(board.texture)gs_texture_destroy(board.texture);
                obs_leave_graphics();
                StudioEngine::counters().run("timers");StudioEngine::counters().run("goals");
                const auto link=temp.filePath("Startup.lnk");
                const bool on=StudioStartup::set(link,true)&&StudioStartup::enabled(link);
                if(wall&&obs_source_get_width(wall)==800&&drawn&&on&&StudioStartup::set(link,false)&&!QFileInfo::exists(link)&&!StudioStartup::place().isEmpty())
                    blog(LOG_INFO,"Studio common widget and startup shortcut verified");
            }
            if(!tid.isEmpty()&&restored.run("timers").value("rows").toArray().at(0).toObject().value("status")=="paused"&&reached.value("events").toArray().size()==1&&restored.run("goals","event",{},{{"kind","sub"}}).value("events").toArray().isEmpty())
                blog(LOG_INFO,"Studio native counters persisted and reached once");
            const auto gid=reached.value("rows").toArray().at(0).toObject().value("id").toString();
            auto testCards=[&](QString page,QString op,QString id){
                return StudioEngine::counterCards(page,op,id,{},&restored).value("cards").toArray();
            };
            const auto runningCards=testCards("timers","toggle",tid);
            const auto goalCards=testCards("goals","add",gid);
            if(runningCards.size()==2&&runningCards.at(1).toObject().value("running").toBool()&&
               goalCards.size()==2&&goalCards.at(1).toObject().value("link").toString()=="http://127.0.0.1:3000/goal.html?name=a"&&
               goalCards.at(1).toObject().value("fields").toArray().at(0).toObject().value("value").toInt()==4&&
               testCards("timers","remove",tid).size()==1&&testCards("goals","delete",gid).size()==1&&
               !restored.run("goals","delete",gid).value("error").toString().isEmpty())
                blog(LOG_INFO,"Studio native counter actions verified");
        }
    }
    // Overlays keep their earlier size, take a new one and remember it.
    QTimer::singleShot(12000,this,[](){
        struct Probe {const char *id;long long w,h;};
        QStringList wrong;
        for(const auto &probe:{Probe{"kr4v3r_chat",420,720},{"kr4v3r_timer",800,144},{"kr4v3r_goal",800,144},{"kr4v3r_donations",800,144},{"kr4v3r_board",800,144},
                {"kr4v3r_poll",800,600},{"kr4v3r_prediction",800,600},{"kr4v3r_tts_text",900,200},{"kr4v3r_fund",640,300},{"kr4v3r_alerts",800,600}}){
            OBSSourceAutoRelease overlay=obs_source_create_private(probe.id,"Size check",nullptr);
            long long w=0,h=0;
            bool good=StudioResize::size(overlay,w,h)&&w==probe.w&&h==probe.h;
            w+=120;h+=60;
            good=good&&StudioResize::size(overlay,w,h,true)&&w==probe.w+120&&h==probe.h+60&&
                obs_source_get_width(overlay)==uint32_t(w)&&obs_source_get_height(overlay)==uint32_t(h);
            OBSDataAutoRelease kept=obs_source_get_settings(overlay);
            OBSSourceAutoRelease copy=obs_source_create_private(probe.id,"Size check 2",kept);
            long long w2=0,h2=0;
            good=good&&StudioResize::size(copy,w2,h2)&&w2==w&&h2==h;
            if(!good)wrong<<probe.id;
        }
        if(wrong.isEmpty())blog(LOG_INFO,"Studio overlay sizes verified");
        else blog(LOG_WARNING,"Studio overlay sizes failed: %s",wrong.join(", ").toUtf8().constData());
    });
    // Every look on the real window: the menu entry works, the rail moves to its side, no long freeze.
    // Last of all checks: it takes seconds and must not overlap the ones that click and minimize.
    QTimer::singleShot(45000,this,[this,rail](){
        const auto before=StudioLook::current();
        bool good=true;
        for(const QString &name:QStringList{"Carbon","Minimal","Aurora"}){
            QAction *entry=nullptr;
            for(auto *a:findChildren<QAction *>())if(a->text()==name&&a->isCheckable())entry=a;
            if(!entry){good=false;break;}
            QElapsedTimer clock;clock.start();
            entry->trigger();
            const auto own=clock.elapsed();
            QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
            blog(LOG_INFO,"Studio look %s: %lld ms, drawn %lld ms",name.toUtf8().constData(),(long long)own,(long long)clock.elapsed());
            good=good&&StudioLook::current()==name&&toolBarArea(rail)==(name=="Aurora"?Qt::LeftToolBarArea:Qt::TopToolBarArea)&&rail->isVisible();
            grab().save("studio-look-"+name+".png");
        }
        for(auto *a:findChildren<QAction *>())if(a->text()==before&&a->isCheckable())a->trigger();
        if(good)blog(LOG_INFO,"Studio looks verified");
    });
    if(qEnvironmentVariable("KR4V3R_NATIVE_ONLY")=="1"){
        // Tavern belongs to one channel: switching there and back leaves nothing of another look.
        QTimer::singleShot(10000,this,[](){
            QList<StudioChat::Message> rows;
            for(const auto &one:{QStringLiteral("Наливай!"),QStringLiteral("Можно длинное сообщение? Рамка должна переносить строки, когда текста много")}){
                StudioChat::Message m;m.id=QString::number(rows.size());m.login=m.name=QStringLiteral("88_Khronos_88");m.text=one;m.role=QStringLiteral("Стример|#ff4d6d");m.at=QDateTime::currentMSecsSinceEpoch();rows<<m;
            }
            StudioChat::Paper paper;
            const auto draw=[&](const char *channel,const char *theme){
                const QJsonObject cfg{{"channel",channel},{"theme",theme},{"lifetime",0}};
                return paper.compose(rows,cfg,{},{},420,300,QDateTime::currentMSecsSinceEpoch());
            };
            const auto own=draw("88_khronos_88","tavern"),other=draw("somebody","tavern"),glass=draw("somebody","glass"),again=draw("88_khronos_88","tavern"),clover=draw("live_el","clover"),guest=draw("live_el","tavern");
            // The see-through chat above the game: the frame and the words stay, the one of the viewers does not change.
            StudioChat::Paper mine;mine.fill=0;mine.shade=.45;
            const auto bare=mine.compose(rows,{{"channel","88_khronos_88"},{"theme","tavern"},{"lifetime",0}},{},{},420,300,QDateTime::currentMSecsSinceEpoch());
            const auto solid=[](const QImage &pic){int n=0;for(int y=0;y<pic.height();++y)for(int x=0;x<pic.width();++x)n+=qAlpha(pic.pixel(x,y))>200;return n;};
            const int full=solid(own),left=solid(bare);
            const bool airy=left>500&&left<full/2&&draw("88_khronos_88","tavern")==own;
            blog(airy?LOG_INFO:LOG_WARNING,"Studio see-through chat %s: %d of %d",airy?"verified":"differs",left,full);
            QImage both(850,300,QImage::Format_RGB32);both.fill(QColor("#6f9a86"));{QPainter p(&both);p.drawImage(0,0,own);p.drawImage(430,0,bare);}
            both.save(QStringLiteral("studio-tavern.png"));
            const bool good=!own.isNull()&&own==again&&own!=glass&&other==glass&&guest!=own&&clover!=glass&&clover!=own;
            blog(good?LOG_INFO:LOG_WARNING,good?"Studio channel chat themes verified":"Studio channel chat themes differ");
            // ChatFlow: every mode moves, keeps the frame in its place and comes to rest.
            auto text=rows.last();text.role=QStringLiteral("Зритель|#c8d6e6");text.text=QStringLiteral("Длинное сообщение едет внутри рамки, сама рамка стоит на месте. Строк больше трёх, поэтому зритель дочитывает до конца: вот и последняя строка 🙂");
            QImage flow(860,420,QImage::Format_RGB32);flow.fill(QColor("#6f9a86"));
            const auto top=[](const QImage &pic){for(int y=0;y<pic.height();++y)for(int x=0;x<pic.width();++x)if(qAlpha(pic.pixel(x,y))>20)return y;return -1;};
            bool moves=true;int frames=0,at=0;double spent=0;
            for(const char *mode:{"smart","type","cinema","spot"}){
                for(const auto &look:{qMakePair("88_khronos_88","tavern"),qMakePair("live_el","clover"),qMakePair("somebody","manga"),qMakePair("somebody","glass")}){
                    const QJsonObject cfg{{"channel",look.first},{"theme",look.second},{"lifetime",0},{"flowMode",mode}};
                    StudioChat::Paper page;QElapsedTimer clock;clock.start();
                    const auto first=page.compose({text},cfg,{},{},420,200,text.at+200);
                    QImage later;for(int i=0;i<10;++i)later=page.compose({text},cfg,{},{},420,200,text.at+2000+i*33);
                    spent+=clock.nsecsElapsed()/1e6;frames+=11;
                    const bool going=page.step>0;const auto last=page.compose({text},cfg,{},{},420,200,text.at+60000);
                    const bool fine=going&&!page.step&&first!=later&&later!=last&&top(first)==top(later)&&top(later)==top(last);
                    if(!fine)blog(LOG_WARNING,"Studio ChatFlow differs: %s %s",mode,look.second);
                    moves&=fine;
                    if(QByteArray(look.second)=="tavern"){QPainter p(&flow);p.drawImage((at%2)*430,(at/2)*210,later);++at;}
                }
            }
            flow.save(QStringLiteral("studio-flow.png"));
            blog(moves?LOG_INFO:LOG_WARNING,"Studio ChatFlow %s: %.2f ms per picture",moves?"verified":"differs",spent/frames);
        });
        // The whole way on real sources: the hotkey of OBS, mute, the flag in the settings, lowering by a real sound, the VOD track.
        QTimer::singleShot(16000,this,[](){
            auto *link=StudioMusicLink::engine().data();
            auto *held=new QList<OBSSource>;
            {
                OBSSourceAutoRelease music=obs_source_create("kr4v3r_library","KR4V3R Music Player",nullptr,nullptr);
                OBSDataAutoRelease cfg=obs_data_create();
                obs_data_set_string(cfg,"local_file",StudioEngine::automation().director.chimeFile.toUtf8().constData());obs_data_set_bool(cfg,"looping",true);obs_data_set_bool(cfg,"restart_on_activate",false);
                OBSSourceAutoRelease voice=obs_source_create("ffmpeg_source","Test voice",cfg,nullptr);
                held->append(OBSSource(music));held->append(OBSSource(voice));
            }
            obs_source_t *music=held->at(0),*voice=held->at(1);
            if(!link||!music||!voice){blog(LOG_WARNING,"Studio music link: no sources");delete held;return;}
            struct Key {obs_hotkey_id id=OBS_INVALID_HOTKEY_ID;} key;
            obs_enum_hotkeys([](void *ctx,obs_hotkey_id id,obs_hotkey_t *one){
                if(QByteArray(obs_hotkey_get_name(one))!="KR4V3R.MusicStop")return true;
                static_cast<Key *>(ctx)->id=id;return false;
            },&key);
            if(key.id!=OBS_INVALID_HOTKEY_ID)obs_hotkey_trigger_routed_callback(key.id,true);
            const bool silent=obs_source_muted(music)&&!obs_source_muted(voice)&&link->stop.on&&link->prefs->value("stop/on").toBool();
            link->resume();
            const bool back=!obs_source_muted(music)&&!link->stop.on&&!link->prefs->contains("stop/on");
            obs_source_set_audio_mixers(music,0b1011);
            const auto track=link->vodTrack;link->vodTrack=[](){return 2;};
            link->setVod(true);const bool out=obs_source_get_audio_mixers(music)==0b1001;
            link->setVod(false);const bool in=obs_source_get_audio_mixers(music)==0b1011;
            link->vodTrack=track;
            const auto own="duckSources/"+QString::fromUtf8(obs_source_get_uuid(voice));
            const bool was=link->ducking;
            link->prefs->setValue(own,true);link->ducking=true;link->listen=0;link->look=0;
            obs_source_inc_active(voice);
            QTimer::singleShot(2500,link,[=](){
                const bool low=link->low&&link->duck.now<.5&&link->heard.contains("Test voice");
                obs_source_dec_active(voice);link->ducking=was;link->prefs->remove(own);link->listen=0;
                QTimer::singleShot(500,link,[=](){
                    const bool full=!link->lowered;
                    const bool good=silent&&back&&out&&in&&low&&full;
                    blog(good?LOG_INFO:LOG_WARNING,"Studio music link: key %d silent %d back %d track out %d in %d lowered %d full %d",int(key.id!=OBS_INVALID_HOTKEY_ID),int(silent),int(back),int(out),int(in),int(low),int(full));
                    if(good)blog(LOG_INFO,"Studio music emergency stop verified");
                    for(const auto &one:*held)obs_source_remove(one);
                    delete held;
                });
            });
        });
        {
            // A real media source decodes the chime; its sound has to come out of the alert source.
            auto *alertTest=new OBSSource;
            OBSSourceAutoRelease made=obs_source_create_private("kr4v3r_alerts","Test alerts",nullptr);
            *alertTest=OBSSource(made);
            QTimer::singleShot(1500,this,[alertTest](){
                std::lock_guard<std::mutex> lock(StudioAlerts::Source::listGuard());
                StudioAlerts::Cue cue;cue.title="Test";cue.text="Test";cue.serial=1;
                cue.sound=StudioEngine::automation().director.chimeFile;
                for(auto *source:StudioAlerts::Source::list())source->play(cue);
            });
            // A look of the streamer on a real source: the card comes up and the words are on it.
            auto *dressed=new OBSSource;
            OBSSourceAutoRelease second=obs_source_create_private("kr4v3r_alerts","Test alert look",nullptr);
            *dressed=OBSSource(second);
            QTimer::singleShot(8000,this,[dressed](){
                QString error;
                const auto task=QString::fromUtf8(qUncompress(StudioAlertTheme::guideData,int(sizeof(StudioAlertTheme::guideData))));const int from=task.indexOf("```json"),till=task.indexOf("```",from+7);
                const auto sample=StudioTheme::read(task.mid(from,till-from).toUtf8(),error,nullptr,nullptr,StudioAlertTheme::kind());
                const auto id=sample?StudioAlertTheme::library().save(sample->json,{},error):QString();
                StudioAlerts::Cue cue;cue.title=QStringLiteral("Донат");cue.text=QStringLiteral("Саша донатит 500 рублей!");cue.strong={{0,4},{13,10}};cue.serial=7;cue.theme=id;
                {
                    std::lock_guard<std::mutex> lock(StudioAlerts::Source::listGuard());
                    for(auto *source:StudioAlerts::Source::list())source->play(cue);
                }
                QTimer::singleShot(2500,qApp,[dressed,id](){
                    int ready=0;
                    {
                        std::lock_guard<std::mutex> lock(StudioAlerts::Source::listGuard());
                        for(auto *source:StudioAlerts::Source::list()){const auto pic=source->picture();ready+=!pic.isNull()&&source->wears()==id&&qAlpha(pic.pixel(pic.width()/2,pic.height()/2))>200&&qAlpha(pic.pixel(2,2))==0;source->close();}
                    }
                    const int looks=int(StudioAlerts::lookNames(false).size());
                    auto *editor=new StudioTheme::Editor(nullptr,StudioAlertTheme::desk(false));editor->setAttribute(Qt::WA_DeleteOnClose);
                    if(!id.isEmpty())editor->load(id);
                    editor->show();
                    QTimer::singleShot(700,editor,[editor,id,ready,looks,dressed]{
                        editor->grab().save(QStringLiteral("studio-alert-themes.png"));
                        const bool kept=editor->id==id&&editor->view->theme&&editor->view->theme->decor.size()==3;
                        StudioAlertTheme::library().remove(id);editor->stored=editor->json;editor->close();
                        if(kept&&ready&&looks>=17)blog(LOG_INFO,"Studio own alert theme verified");
                        else blog(LOG_WARNING,"Studio own alert theme: kept %d ready %d looks %d",int(kept),ready,looks);
                        delete dressed;
                    });
                });
            });
            QTimer::singleShot(6000,this,[alertTest](){
                bool heard=false,over=false;
                {
                    std::lock_guard<std::mutex> lock(StudioAlerts::Source::listGuard());
                    for(auto *source:StudioAlerts::Source::list()){heard|=source->played.load()>20000;over|=source->finished();source->close();}
                }
                if(*alertTest&&obs_source_get_width(*alertTest)==800&&heard&&over)blog(LOG_INFO,"Studio native alert picture and sound verified");
                else blog(LOG_WARNING,"Studio native alerts failed: heard %d over %d",int(heard),int(over));
                delete alertTest;
            });
        }
        {
            OBSSourceAutoRelease pollCard=obs_source_create_private("kr4v3r_poll","Test poll",nullptr);
            OBSSourceAutoRelease predictionCard=obs_source_create_private("kr4v3r_prediction","Test prediction",nullptr);
            OBSSourceAutoRelease musicCard=obs_source_create_private("kr4v3r_library","Test library",nullptr);
            if(pollCard&&predictionCard&&musicCard&&obs_source_get_width(pollCard)==800&&obs_source_get_height(predictionCard)==600&&(obs_source_get_output_flags(musicCard)&OBS_SOURCE_AUDIO))
                blog(LOG_INFO,"Studio native polls predictions and library verified");
        }
        if(StudioEngine::savedStep({{"type","source"}},false).isEmpty()&&!StudioEngine::savedStep({{"type","unknown"}},false).isEmpty())
            blog(LOG_INFO,"Studio native macro preflight verified");
        QString ruleProblem;
        const auto mapped=StudioEngine::Automation::sceneRules(QStringLiteral("Игра=123; Перерыв=509658"),ruleProblem);
        const auto chosen=StudioEngine::categoryFor(QStringLiteral("Игра"),{},{{"scenes",mapped}});
        StudioEngine::Automation::sceneRules("Broken",ruleProblem);
        if(!ruleProblem.isEmpty()&&chosen.value("sceneCategory").toObject().value("id")=="123"&&
            StudioEngine::savedStep({{"type","timer"},{"name","T"},{"op","restart"}},false).isEmpty()&&
            StudioEngine::savedStep({{"type","goal"},{"name","G"},{"op","sub"}},false).isEmpty()&&
            StudioEngine::savedStep({{"type","tts"},{"op","resume"}},false).isEmpty()&&
            !StudioEngine::savedStep({{"type","tts"},{"op","bad"}},false).isEmpty())
            blog(LOG_INFO,"Studio native scene rules and saved controls verified");
        QTemporaryDir donationFixture;
        if(donationFixture.isValid()){
            const auto tempPath=donationFixture.filePath("funds.json");
            OBSDataAutoRelease data=obs_data_create();
            obs_data_set_string(data,"record","main");
            OBSSourceAutoRelease donationSource=obs_source_create_private("kr4v3r_donations","Test donations",data);
            StudioFunds::Funds sampleFund(tempPath);
            sampleFund.section("manual","main",{{"amount",125.5}});
            StudioFunds::Funds reopened(tempPath);
            const auto rows=reopened.section("",{},{}).value("state").toObject().value("goals").toArray();
            if(donationSource&&obs_source_get_width(donationSource)==800&&rows.size()==1&&rows.at(0).toObject().value("total").toDouble()==125.5)
                blog(LOG_INFO,"Studio native donation source and manual entry verified");
            QImage donationFrame(640,300,QImage::Format_ARGB32_Premultiplied);
            donationFrame.fill(Qt::transparent);
            {
                StudioDonate::View donationView(StudioDonate::design);
                QPainter donationPainter(&donationFrame);
                donationView.frame(donationPainter,donationFrame.size(),rows.at(0).toObject(),"bar",1);
            }
            OBSSourceAutoRelease overlaySource=obs_source_create_private("kr4v3r_fund","Test donate goal",nullptr);
            bool donationPainted=false;
            for(int y=0;y<300&&!donationPainted;++y)for(int x=0;x<300;++x)if(qAlpha(donationFrame.pixel(x,y))>200){donationPainted=true;break;}
            if(StudioDonate::catalog().size()==30&&!StudioDonate::design("city").nodes.isEmpty()&&donationPainted&&overlaySource&&obs_source_get_width(overlaySource)==640)
                blog(LOG_INFO,"Studio native donate designs verified");
            StudioNative::feed().publish("funds",{{"rows",StudioFunds::funds().section("",{},{}).value("state").toObject().value("goals")}});
        }
        auto &runtime=StudioEngine::automation();
        QJsonObject donations{{"goal",QJsonObject{{"currency","RUB"},{"target",100}}},
           {"goals",QJsonArray{QJsonObject{{"id","side"},{"target",200},{"tags",QJsonArray{"#camera"}}}}},
           {"rates",QJsonObject{{"USD",90}}},
           {"donations",QJsonObject{{"one",QJsonObject{{"currency","USD"},{"amount",2},{"message","#camera"},{"at",1000}}},
                                    {"two",QJsonObject{{"currency","RUB"},{"amount",50},{"message","#camera2"},{"at",2000}}}}}};
        const auto calculated=StudioFunds::totals(donations);
        if(calculated.size()==2&&calculated.at(0).toObject().value("total").toInt()==50&&calculated.at(1).toObject().value("total").toInt()==180)
            blog(LOG_INFO,"Studio native donation tags and conversion verified");
        auto wave=QByteArray::fromHex("524946462600000057415645666d74201000000001000100c05d000080bb0000020010006461746102000000e803");
        if(StudioSpeech::silero().size()==5&&StudioSpeech::decodeSpeech(wave,1,50)==QByteArray::fromHex("f401")&&
           StudioSpeech::decodeSpeech(wave.left(45),1,100).isEmpty())blog(LOG_INFO,"Studio native neural voice PCM conversion verified");
        {
            StudioSpeech::Player testQueue;
            testQueue.enqueue("one",{},"1","user",5);
            testQueue.enqueue("two",{},"2","second",5);
            testQueue.enqueue("host",{});
            testQueue.moderate("1",{},false);
            const bool kept=testQueue.queue.size()==2&&testQueue.queue.head().id=="2";
            testQueue.moderate({}, {},true);
            if(kept&&testQueue.queue.size()==1&&testQueue.queue.head().text=="host")
                blog(LOG_INFO,"Studio native speech moderation verified");
            testQueue.stop(true);
        }
        const auto encoded=QByteArray::fromBase64("//NExAASeGp8P1gYAAu2SWgM7Z2w9d6p1juO8BfwznNJzOUxhLRopsTh+XyykpKSkpKTAEwfB8H31AhwfP5QMSnKB/h739Hv6Pf/DAPn6wICGgH+U9/QQQggwggAAACN//NExAkU6T6EV5toAMWe3U+6YWpHbFQwWnhgwNKjvisyUMLbPb18+BNQWkJ7+O4YYYYm/45RwmQ9h7f+Yl0umReL3/5iXS6kkZI/wVEQVBX/lgqCoiPArWBOM75gAQAi//NExAgUGFokAd8AAAIANMAQABzAWQPAwOIKOMBuBFzAyQWw0GUoKMUMBZzA3wOQwHUBuMB/APDACAB0wAYAHBwAalUwaBrP/+z/////1fp+z2f6vQqvDDW1AASAJgYD//NExAoQ4FocAO/0QEYekCb03yZHAKYECD4mj8LkZhSoIOfiYac2YoMWbRUVO1+HLeH/6bP7/9OmhFn+tSqtBT7Ow7//TooiWgGC9F3EU3LiGCYEmJQmHKjgGZomEITc//NExBkT6FocTu/0QGWIt0xgwQKQbPSYJUFyIoCTTXI7kDznaxutavJ0Wdzn61VaP7Pe7XGU9f0bGnvrdX0Cakk1rEWekzzr8GgAMSAMAMBdmFrgIBgigEmYE0GCmCAw//NExBwUsuoYAP7EaJOYB0DMmKxRgh+DR4RBaUzI4He2e4+v1///Vl6f9v1p/z/bSvX/t/rtpX6Tf/b9Je3+v0/41KGWxaBWbJIgYGjEQOTlh/zPUmDA4wowy6xtyMG///NExBwRKFYcAO/0QAVQ8HM0rIxhcChEqYKkMDTpu3/rrr+jt+zqWtdXT2o2d3r6y37f7d1ajUZdphqJxgICZhiOhvnkRm0UJgjgRWaTCtdmFeAjpy7AZ8VmNiBgwCik//NExCoRwFYcAO/2QPzKodpjOz3fWr6E+3271L/+1rWv5/16lFf+3ufuiblq7BABxgFAGGBYBQYIYcJhKFRmMWRSZnxbB9wRPGi2LKYHQLBgSAgGC4B0gFCoAIOATL3t//NExDYQ2F4oAV4AAD6Oxr////////29//LVAAghDQaDgkDgoAAMCAjCAwKApggfrpClkfeZIdmHHO8TdD4SHDOiEwoF/wOKwM4Q38L5BaMFw3FACgCIE2I5D5Q+Ecry//NExEUiIbp5vZuYAS5uYFxhcwrYho5o5v0U745QuYVsQ0c0ZX80sbppmhNEWIEUSKkVMv6DJpuggyZeJoxLpdMi8Xjf//HgCMeAIwWEVBclTEFNRTMuMTAwVVVVVVVV//NExA8AAANIAcAAAFVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVV");
        const auto decoded=StudioVoices::mp3(encoded);
        if(decoded.size()>6000&&decoded.count(char(0))<decoded.size()/2&&StudioVoices::applyEffect(decoded,"echo").size()>decoded.size()&&
           runtime.desk.find(QStringLiteral("бурундук")).engine=="online")blog(LOG_INFO,"Studio native online voices and effects verified");
        const auto voices=StudioSpeech::player().windowsVoices;
        if(!voices.isEmpty()){
            const auto buffer=StudioSpeech::pcm("Studio test",voices.first(),4,80);
            if(buffer.size()>1000&&buffer.count(char(0))<buffer.size())blog(LOG_INFO,"Studio native Windows speech waveform verified");
            else blog(LOG_WARNING,"Studio speech synthesis returned no audio");
        }else blog(LOG_INFO,"Studio speech voice unavailable on host");
        OBSSourceAutoRelease audioTest=obs_source_create_private("kr4v3r_tts","Speech test",nullptr);
        if(audioTest&&(obs_source_get_output_flags(audioTest)&OBS_SOURCE_AUDIO)&&
           runtime.section("tts","",{}).value("state").toObject().value("native").toBool()&&
           runtime.section("clips","",{}).contains("state")&&runtime.section("category","",{}).contains("state")&&
           runtime.section("shout","",{}).contains("state"))
            blog(LOG_INFO,"Studio native automation and speech source verified");
        QTimer::singleShot(3000,this,[this,localPanel,pageHost](){
            localPanel(false,false,"timers",QStringLiteral("Таймеры"));
            QTimer::singleShot(800,this,[this,pageHost](){
                auto *tab=pageHost->findChild<QDockWidget *>("NativeSection_timers");
                bool idle=true;
                for(auto *child:findChildren<QProcess *>())
                    if(child->objectName().startsWith("StudioLocal")&&child->state()!=QProcess::NotRunning)idle=false;
                if(idle&&tab&&tab->findChild<QLineEdit *>("Field_name")&&!obs_get_module("obs-browser")&&!cef)
                    blog(LOG_INFO,"Studio native-only startup verified");
            });
        });
    }else{
    if(qEnvironmentVariableIsSet("GITHUB_ACTIONS")) QTimer::singleShot(2300,this,[this,railMode,arrangeStudio](){
        showNormal();resize(1536,900);railMode(false);arrangeStudio();
    });
    QTimer::singleShot(22000,this,[this,mixKey](){
        const QStringList labels{QStringLiteral("Микрофон"),QStringLiteral("Игра"),"Discord",QStringLiteral("Заказы музыки"),QStringLiteral("Алерты"),QStringLiteral("Озвучка")};
        auto scene=GetCurrentScene();
        if(!scene || !qEnvironmentVariableIsSet("GITHUB_ACTIONS"))return;
        for(int i=0;i<labels.size();++i){
            OBSSourceAutoRelease src=obs_source_create("ffmpeg_source",labels.at(i).toUtf8().constData(),nullptr,nullptr);
            if(!src)continue;
            for(int j=0;j<3;++j) studio_set_gain(src,j,i==3?(j==0?15:j==1?60:0):i==4?(j==0?25:j==1?80:0):100-i*5);
            if(i==3||i==4){
                obs_source_set_audio_mixers(src,1);
                obs_source_set_monitoring_type(src,OBS_MONITORING_TYPE_MONITOR_AND_OUTPUT);
            }
            auto *testItem=obs_scene_add(scene,src);
            if(i==0&&testItem){
                QJsonObject data{{"sceneName",QString::fromUtf8(obs_source_get_name(obs_scene_get_source(scene)))},
                    {"sceneItemId",double(obs_sceneitem_get_id(testItem))},{"sceneItemEnabled",false},{"inputName",labels.at(i)}};
                auto direct=[&](QByteArray op){
                    QJsonObject reply;
                    return StudioEngine::directControl(op,data,reply)&&!reply.contains("error");
                };
                if(direct("SetSceneItemEnabled")&&!obs_sceneitem_visible(testItem)){
                    data["sceneItemEnabled"]=true;
                    const bool initial=obs_source_muted(src);
                    if(direct("SetSceneItemEnabled")&&obs_sceneitem_visible(testItem)&&direct("ToggleInputMute")&&
                       obs_source_muted(src)!=initial&&direct("ToggleInputMute")&&obs_source_muted(src)==initial&&
                       direct("GetStreamStatus")&&direct("GetSceneList")&&direct("GetSceneItemList"))
                        blog(LOG_INFO,"Studio direct source controls verified");
                }
            }
        }
        mixKey->click();
    });
    QTimer::singleShot(24900,this,[this,matrix,deckKey,buttons,pageHost,selectMacro,steps](){
        if(matrix->isVisible())grab().save("studio-router.png");
        selectMacro(0);
        if(steps[0]->findText(QStringLiteral("Показать / скрыть"),Qt::MatchStartsWith)>=0)blog(LOG_INFO,"Studio scene source list verified");
        const bool covered=ui->mixerDock->widget()->isHidden() && pageHost->geometry().bottom()+1==(statusBar()->isVisible()?statusBar()->geometry().top():height());
        deckKey->click();buttons->at(6)->click();
        if(covered && ui->mixerDock->widget()->isHidden())blog(LOG_INFO,"Studio live mixer isolated");
    });
    QTimer::singleShot(26800,this,[this,closePage,sceneKey](){
        grab().save("studio-deck.png");closePage();
        if(!ui->mixerDock->widget()->isHidden())blog(LOG_INFO,"Studio live mixer restored");
        sceneKey->click();
    });
    QTimer::singleShot(28500,this,[this,layoutKey](){
        grab().save("studio-editor.png");layoutKey->click();
    });

    if(qEnvironmentVariableIsSet("GITHUB_ACTIONS")){
        QTimer::singleShot(27400,this,[this,studioFilterButton](){
            ui->sources->selectionModel()->setCurrentIndex(ui->sources->selectionModel()->model()->index(0,0),QItemSelectionModel::ClearAndSelect|QItemSelectionModel::Rows);
            QTimer::singleShot(320,this,[this,studioFilterButton](){
                if(!GetCurrentSceneItem())return;
                studioFilterButton->click();
                QTimer::singleShot(300,this,[this](){
                    if(filters&&filters->isVisible()){
                        filters->close();
                        blog(LOG_INFO,"Studio inspector filters opened and closed");
                    }
                });
            });
        });
        QTimer::singleShot(30300,this,[this,mixKey,floatPage,pageHost,matrixDock](){
            auto &testKeys=StudioEngine::keys();
            if(testKeys.bind(0x43f0,"Ctrl+Alt+F23",[](){ blog(LOG_INFO,"Studio global key delivered"); })){
                if(!testKeys.bind(0x43f1,"Ctrl+Alt+F23",[](){}))blog(LOG_INFO,"Studio global collision verified");
                PostThreadMessageW(GetCurrentThreadId(),WM_HOTKEY,0x43f0,MAKELPARAM(MOD_CONTROL|MOD_ALT,VK_F23));
                QTimer::singleShot(1500,this,[](){StudioEngine::keys().clear(0x43f0,0x43f2);});
            }
            mixKey->click();
            if(!pageHost->isAncestorOf(matrixDock)||matrixDock->isFloating())return;
            floatPage->click();
            qApp->setProperty("studioKeepDocks",true);
            QTimer::singleShot(600,this,[this](){showMinimized();});
            QTimer::singleShot(1400,this,[this,matrixDock](){
#ifdef _WIN32
                const HWND h=reinterpret_cast<HWND>(matrixDock->winId());
                if(isMinimized()&&matrixDock->isFloating()&&IsWindowVisible(h)&&!IsIconic(h))
                    blog(LOG_INFO,"Studio independent dock verified");
#endif
                showNormal();
                qApp->setProperty("studioKeepDocks",false);
                matrixDock->hide();
            });
        });
        QTimer::singleShot(32400,this,[deckKey,pageHost,deck,floatPage,statsKey,homeKey](){
            deckKey->click();
            if(!pageHost->isAncestorOf(deck))return;
            floatPage->click();
            if(!deck->isFloating())return;
            deck->hide();
            statsKey->click();
            if(pageHost->isVisible())blog(LOG_INFO,"Studio page navigation verified");
            homeKey->click();
        });
#ifdef BROWSER_AVAILABLE
        QTimer::singleShot(33200,this,[this,studioOverlay](){
            auto scene=GetCurrentScene();
            if(!scene)return;
            const QUrl url(QStringLiteral("http://localhost:3000/timer.html?name=Test%20%26%20Demo"));
            auto approve=[this](){
                QTimer::singleShot(0,this,[this](){
                    if(auto *picker=findChild<QDialog *>("StudioScenePicker"))picker->accept();
                });
            };
            approve();
            const auto first=studioOverlay(url);
            if(first.isEmpty())return;
            auto *item=obs_scene_find_source_recursive(scene,first.toUtf8().constData());
            if(!item)return;
            auto *src=obs_sceneitem_get_source(item);
            OBSDataAutoRelease cfg=obs_source_get_settings(src);
            if(obs_data_get_int(cfg,"width")!=600||obs_data_get_int(cfg,"height")!=150)return;
            if(QUrl(QString::fromUtf8(obs_data_get_string(cfg,"url"))).host()!="127.0.0.1")return;
            obs_sceneitem_set_visible(item,false);
            approve();
            if(studioOverlay(url)!=first||!obs_sceneitem_visible(item))return;
            if(!studioOverlay(QUrl("https://example.org/player")).isEmpty())return;
            if(!studioOverlay(QUrl("http://localhost:3000/unknown")).isEmpty())return;
            obs_sceneitem_remove(item);
            blog(LOG_INFO,"Studio overlay creation and reuse verified");
        });
        QTimer::singleShot(14000,this,[this,localPanel,homeKey,pageHost](){
            localPanel(false,false,"timers",QStringLiteral("Таймеры"));
            QTimer::singleShot(2500,this,[this,homeKey,pageHost](){
                auto *d=pageHost->findChild<QDockWidget *>("NativeSection_timers");
                if(d&&d->isVisible()&&d->findChild<QLineEdit *>("Field_name")&&!extraBrowserDockNames.contains(QStringLiteral("Таймеры")))
                    blog(LOG_INFO,"Studio native timer without browser verified");
                homeKey->click();
            });
        });
        QTimer::singleShot(17500,this,[this,localPanel,homeKey,pageHost](){
            localPanel(false,false,"glass",QStringLiteral("Glass Chat"));
            // A busy PC may need more than one look before the section is on screen.
            auto *look=new QTimer(this);look->setInterval(600);
            connect(look,&QTimer::timeout,this,[this,look,homeKey,pageHost,tries=0]() mutable {
                auto *chatDock=pageHost->findChild<QDockWidget *>("NativeSection_glass");
                auto *themesBox=chatDock?chatDock->findChild<QComboBox *>("Field_theme"):nullptr;
                const bool shown=themesBox&&themesBox->isVisible(),web=extraBrowserDockNames.contains(QStringLiteral("Glass Chat"));
                const bool good=shown&&!web&&themesBox->findData("broadcast")>=0&&themesBox->count()>=(themesBox->findData("clover")>=0?15:14);
                if(!good&&++tries<10)return;
                if(good){
                    // The example of the task for ChatGPT goes the whole way: answer, file, list, preview.
                    auto *editor=new StudioTheme::Editor(this);editor->setAttribute(Qt::WA_DeleteOnClose);
                    const auto task=StudioTheme::instruction();const int from=task.indexOf("```json"),till=task.indexOf("```",from+7);
                    editor->stored=editor->json;
                    const bool taken=from>0&&till>from&&editor->accept_(task.mid(from,till-from+3).toUtf8(),false)&&editor->save();
                    const auto id=editor->id;editor->say({});editor->show();
                    QTimer::singleShot(700,editor,[editor,id,taken]{
                        editor->grab().save(QStringLiteral("studio-themes.png"));
                        const bool kept=taken&&StudioTheme::library().find(id)&&editor->view->theme&&editor->view->theme->decor.size()==3;
                        StudioTheme::library().remove(id);
                        if(kept&&!StudioTheme::library().find(id))blog(LOG_INFO,"Studio own chat theme verified");
                        else blog(LOG_WARNING,"Studio own chat theme: taken %d kept %d %s",int(taken),int(kept),qUtf8Printable(editor->said->text()));
                        editor->stored=editor->json;editor->close();
                    });
                }
                if(good)blog(LOG_INFO,"Studio native chat themes verified");
                else blog(LOG_WARNING,"Studio chat themes: dock %d field %d visible %d themes %d web %d",int(chatDock!=nullptr),int(themesBox!=nullptr),int(shown),themesBox?themesBox->count():0,int(web));
                look->stop();look->deleteLater();homeKey->click();
            });
            look->start();
        });
        // The chat above games: on top, clicks go through it, and a capture of the monitor does not see it.
        // Between the checks that click and the looks, on a plain background: the comparison needs a still screen.
        QTimer::singleShot(40500,this,[](){
            const QJsonObject cfg{{"on",true},{"private",false},{"opacity",100},{"w",420},{"h",420},{"key","Ctrl+Alt+F22"}};
            const bool bound=StudioChat::screenOn(cfg);
            auto *one=StudioChat::screen().data();
            if(!one){blog(LOG_WARNING,"Studio chat above games: no window");return;}
            auto *back=new QWidget(nullptr,Qt::Tool|Qt::FramelessWindowHint|Qt::WindowStaysOnTopHint|Qt::WindowDoesNotAcceptFocus);
            back->setAttribute(Qt::WA_ShowWithoutActivating);back->setStyleSheet("background:#3c6e50;");
            back->setGeometry(one->geometry().adjusted(-20,-20,20,20));back->show();
            one->samples=true;one->setup(cfg);one->pane.above();
            const auto grab=[]{
                const int w=GetSystemMetrics(SM_CXSCREEN),h=GetSystemMetrics(SM_CYSCREEN);
                QImage out(w,h,QImage::Format_RGB32);out.fill(Qt::black);
                HDC from=GetDC(nullptr),to=CreateCompatibleDC(from);HBITMAP map=CreateCompatibleBitmap(from,w,h);const auto old=SelectObject(to,map);
                BitBlt(to,0,0,w,h,from,0,0,SRCCOPY|CAPTUREBLT);SelectObject(to,old);
                BITMAPINFO info{};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);info.bmiHeader.biWidth=w;info.bmiHeader.biHeight=-h;info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;
                GetDIBits(to,map,0,h,out.bits(),&info,DIB_RGB_COLORS);DeleteObject(map);DeleteDC(to);ReleaseDC(nullptr,from);return out;
            };
            QTimer::singleShot(900,one,[one,cfg,grab,bound,back]{
                const auto window=one->pane.handle();RECT place{};GetWindowRect(window,&place);
                const auto style=GetWindowLongPtrW(window,GWL_EXSTYLE);
                const bool top=style&WS_EX_TOPMOST,through=(style&WS_EX_TRANSPARENT)&&(style&WS_EX_LAYERED),quiet=style&WS_EX_NOACTIVATE;
                const POINT low{(place.left+place.right)/2,place.bottom-60};
                const bool missed=WindowFromPoint(low)!=window&&GetForegroundWindow()!=window;
                const auto open=grab();open.save(QStringLiteral("studio-screen.png"));
                auto next=cfg;next["private"]=true;one->setup(next);
                QTimer::singleShot(900,one,[=]{
                    const auto closed=grab();const bool secret=one->secret;one->toggle();
                    QTimer::singleShot(900,one,[=]{
                        const auto bare=grab();
                        const QRect box=QRect(QPoint(place.left,place.top),QPoint(place.right-1,place.bottom-1)).intersected(bare.rect());
                        const auto differ=[&](const QImage &a){int n=0;for(int y=box.top();y<=box.bottom();++y)for(int x=box.left();x<=box.right();++x)n+=(a.pixel(x,y)&0xffffff)!=(bare.pixel(x,y)&0xffffff);return n;};
                        const int seen=differ(open),left=differ(closed);
                        const bool good=bound&&top&&through&&quiet&&missed&&secret&&seen>5000&&left<seen/10&&seen<box.width()*box.height()*7/10;      // the rest is transparent
                        blog(good?LOG_INFO:LOG_WARNING,"Studio chat above games: key %d top %d through %d quiet %d missed %d secret %d pixels %d captured %d",int(bound),int(top),int(through),int(quiet),int(missed),int(secret),seen,left);
                        if(good)blog(LOG_INFO,"Studio chat above games verified");
                        QTimer::singleShot(0,qApp,[]{StudioChat::screenOn({});delete StudioChat::screen().data();});
                        back->deleteLater();
                    });
                });
            });
        });
        QTimer::singleShot(33600,this,[this,openStudioDock,pageHost,webStack,homeKey](){
            openStudioDock(QStringLiteral("Stream Panel TTS"),QStringLiteral("http://127.0.0.1:3000/tts/"));
            const auto idx=extraBrowserDockNames.indexOf(QStringLiteral("Stream Panel TTS"));
            if(idx>=0 && pageHost->isAncestorOf(extraBrowserDocks[idx].get()))blog(LOG_INFO,"Studio embedded browser verified");
        QTimer::singleShot(400,this,[this,openStudioDock,webStack,pageHost,homeKey](){
            QTimer::singleShot(1200,this,[homeKey](){homeKey->click();});
            const auto ttsIndex=extraBrowserDockNames.indexOf(QStringLiteral("Stream Panel TTS"));
            if(ttsIndex<0)return;
            auto *tts=extraBrowserDocks[ttsIndex].get();
            blog(LOG_INFO,"Reuse start: selected %d window %d visible %d",int(webStack->currentWidget()==tts),int(tts->isWindow()),int(tts->isVisible()));
            if(webStack->currentWidget()!=tts||tts->isWindow()||!tts->isVisible())return;
            openStudioDock(QStringLiteral("Таймеры"),"http://127.0.0.1:3000/#studio-timers");
            blog(LOG_INFO,"Reuse switch: parent %d visible %d host %d window %d",int(tts->parentWidget()==webStack),int(tts->isVisible()),int(pageHost->isVisible()),int(webStack->currentWidget()->isWindow()));
            if(tts->parentWidget()!=webStack||tts->isVisible()||!pageHost->isVisible()||webStack->currentWidget()->isWindow())return;
            openStudioDock(QStringLiteral("Stream Panel TTS"),QString());
            blog(LOG_INFO,"Reuse return: selected %d visible %d floating %d title %d mixer %d",int(webStack->currentWidget()==tts),int(tts->isVisible()),int(tts->isFloating()),int(tts->titleBarWidget()!=nullptr),int(ui->mixerDock->widget()->isHidden()));
            if(webStack->currentWidget()==tts&&tts->isVisible()&&!tts->isFloating()&&tts->titleBarWidget()&&ui->mixerDock->widget()->isHidden())
                blog(LOG_INFO,"Studio inline section reuse verified");
        });
        });
#endif
    }
    }
}
