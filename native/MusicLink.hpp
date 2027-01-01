// The rules of MusicRules.hpp at work with the sources of OBS.
namespace StudioMusicLink {
static std::function<QString(QString)> &command(){static std::function<QString(QString)> run;return run;}
struct Engine final:QObject {
    using Answer=std::function<void(int,const QJsonObject &)>;
    QSettings *prefs;
    std::function<QString()> host;                            // of the connected server, may be empty
    std::function<bool()> linked;                             // is there a key for the server
    std::function<void(QString,QJsonObject,Answer)> send;     // does not wait for other requests
    std::function<int()> vodTrack;                            // 0 when the VOD track is off in the settings of OBS
    std::function<void()> save;
    std::function<void(QString)> tell,refused;
    Stop stop;
    Duck duck;
    FarDuck far_;
    Scene scene;
    QHash<QString,Levels> sceneLevels;
    QHash<QString,std::shared_ptr<KrStudio::Meter>> ears;
    QStringList heard;
    QString problem;                                          // the last answer of the server to stop or resume
    bool low=false,ducking=false,profiles=false,vod=false,lowered=false;
    int level=30,threshold=-40;
    bool recordToo=true;
    QTimer beat;
    QElapsedTimer clock;
    qint64 second=0,look=0,listen=0;
    QList<OBSSource> found;
    Engine(QSettings *settings,QObject *parent):QObject(parent),prefs(settings){
        clock.start();
        stop.on=prefs->value("stop/on").toBool();stop.confirmed=stop.on&&prefs->value("stop/confirmed").toBool();
        ducking=prefs->value("duck/on").toBool();threshold=qBound(-60,prefs->value("duck/threshold",-40).toInt(),-5);
        level=qBound(0,prefs->value("duck/level",30).toInt(),100);recordToo=prefs->value("duck/record",true).toBool();
        profiles=prefs->value("scenes/on").toBool();vod=prefs->value("vod/on").toBool();
        prefs->beginGroup("sceneLevels");
        for(const auto &key:prefs->childKeys())if(const auto got=parse(prefs->value(key).toString()))sceneLevels.insert(key,*got);
        prefs->endGroup();
        if(const auto base=parse(prefs->value("scenes/base").toString())){scene.base=*base;scene.own=true;}
        beat.setTimerType(Qt::PreciseTimer);
        connect(&beat,&QTimer::timeout,this,[this](){tick();});
    }
    ~Engine() override {command()=nullptr;if(lowered)lower(1);}
    void begin(){
        if(stop.on)silence();
        beat.start(ducking?30:100);
    }
    static std::optional<Levels> parse(const QString &text){
        const auto parts=text.split('/');
        if(parts.size()!=3)return std::nullopt;
        Levels out{};
        for(int i=0;i<3;++i)out[size_t(i)]=qBound(0,parts.at(i).toInt(),100);
        return out;
    }
    static QString pack(const Levels &v){return QStringLiteral("%1/%2/%3").arg(v[0]).arg(v[1]).arg(v[2]);}
    // The player of KR4V3R Music and every other source that plays it.
    QList<OBSSource> players() const {
        struct Search {QString host;QList<OBSSource> named,rest;} search{host?host():QString(),{},{}};
        obs_enum_sources([](void *data,obs_source_t *src){
            auto &out=*static_cast<Search *>(data);
            if(obs_source_removed(src))return true;
            if(QByteArray(obs_source_get_name(src))=="KR4V3R Music Player"){out.named.append(OBSSource(src));return true;}
            if(QByteArray(obs_source_get_unversioned_id(src))!="browser_source")return true;
            OBSDataAutoRelease cfg=obs_source_get_settings(src);
            if(playerLink(QString::fromUtf8(obs_data_get_string(cfg,"url")),out.host))out.rest.append(OBSSource(src));
            return true;
        },&search);
        return search.named+search.rest;
    }
    void silence(){
        found=players();
        auto mine=prefs->value("stop/muted").toStringList();
        bool added=false;
        for(const auto &src:found){
            if(obs_source_muted(src))continue;
            obs_source_set_muted(src,true);
            const auto id=QString::fromUtf8(obs_source_get_uuid(src));
            if(!mine.contains(id)){mine.append(id);added=true;}
        }
        if(added)prefs->setValue("stop/muted",mine);
    }
    void keep(){
        prefs->setValue("stop/on",stop.on);prefs->setValue("stop/confirmed",stop.confirmed);prefs->sync();
    }
    void halt(){
        const bool again=stop.on;
        // A second press while the first one is being delivered changes nothing.
        if(!again||stop.wanted||stop.confirmed)stop.press();
        silence();
        problem.clear();keep();
        if(!again&&save)save();
        if(tell)tell(QStringLiteral("Музыка аварийно остановлена"));
        blog(LOG_INFO,"Studio music emergency stop: %d sources silent",int(found.size()));
        tick();
    }
    void sound(){
        stop.release();problem.clear();
        const auto mine=prefs->value("stop/muted").toStringList();
        for(const auto &id:mine){
            OBSSourceAutoRelease src=obs_get_source_by_uuid(id.toUtf8().constData());
            if(src)obs_source_set_muted(src,false);
        }
        prefs->remove("stop");prefs->sync();
        if(save)save();
        blog(LOG_INFO,"Studio music emergency stop released");
    }
    void resume(){
        problem.clear();
        if(!linked||!linked()){if(stop.on)sound();return;}
        stop.want();tick();
    }
    void talk(Stop::Ask ask){
        if(ask==Stop::Halt){
            if(!linked||!linked()){stop.halting=false;return;}
            send("emergencyStop",{},[this](int http,const QJsonObject &answer){
                const bool good=http==200&&answer.value("emergency").toBool();
                stop.halted(good,http>0&&http<500&&!good,clock.elapsed());
                problem=good?QString():http>0&&http<500?answer.value("error").toString(QStringLiteral("код %1").arg(http)).left(160):QStringLiteral("-");
                keep();
            });
        }else if(ask==Stop::Resume)send("resume",{},[this](int http,const QJsonObject &answer){
            const bool good=http==200&&!answer.contains("error")&&!answer.value("emergency").toBool();
            const bool mine=stop.wanted,muted=stop.on;
            if(stop.resumed(good)){if(muted)sound();return;}
            if(!mine||good)return;
            const bool said=http>0&&http<500;
            problem=said?answer.value("error").toString(QStringLiteral("код %1").arg(http)).left(160):QStringLiteral("-");
            if(said&&muted&&refused)refused(problem);
        });
    }
    bool listens(obs_source_t *src) const {
        const QByteArray kind=obs_source_get_unversioned_id(src);
        return prefs->value("duckSources/"+QString::fromUtf8(obs_source_get_uuid(src)),kind=="kr4v3r_tts"||kind=="kr4v3r_alerts").toBool();
    }
    // Everything with sound except the music itself.
    QList<OBSSource> voices() const {
        QList<OBSSource> all;
        obs_enum_sources([](void *data,obs_source_t *src){
            if((obs_source_get_output_flags(src)&OBS_SOURCE_AUDIO)&&!obs_source_removed(src)&&QByteArray(obs_source_get_unversioned_id(src))!="kr4v3r_library")
                static_cast<QList<OBSSource> *>(data)->append(OBSSource(src));
            return true;
        },&all);
        for(const auto &src:found)all.removeAll(src);
        return all;
    }
    void lower(double part){
        lowered=part<1;
        for(const auto &src:found){
            studio_set_duck(src,1,int(std::lround(part*1000)));
            studio_set_duck(src,2,recordToo?int(std::lround(part*1000)):1000);
        }
    }
    void hear(qint64 t){
        if(!ducking){
            if(!ears.isEmpty())ears.clear();
            heard.clear();
            if(lowered||low){low=false;duck=Duck{};lower(1);if(far_.ask(false,t)==0)distant(0);}
            return;
        }
        if(t>=listen){
            listen=t+2000;
            QHash<QString,std::shared_ptr<KrStudio::Meter>> next;
            for(const auto &src:voices())if(listens(src)){
                const auto id=QString::fromUtf8(obs_source_get_uuid(src));
                next.insert(id,ears.contains(id)?ears.value(id):std::make_shared<KrStudio::Meter>(src));
            }
            ears=next;
        }
        bool loud=false;
        QStringList names;
        for(auto it=ears.cbegin();it!=ears.cend();++it){
            const float peak=it.value()->level.exchange(0.f);
            if(peak<=0)continue;
            OBSSourceAutoRelease src=obs_get_source_by_uuid(it.key().toUtf8().constData());
            if(!src||obs_source_muted(src))continue;
            const bool mic=QByteArray(obs_source_get_unversioned_id(src)).contains("input_capture");
            if(20*std::log10(peak)<(mic?threshold:-50))continue;
            loud=true;names.append(QString::fromUtf8(obs_source_get_name(src)));
        }
        low=duck.hear(loud,t);
        if(loud)heard=names;else if(!low)heard.clear();
        if(!found.isEmpty()){lower(duck.step(low,level/100.,t));return;}
        if(linked&&linked())if(const int sec=far_.ask(low,t);sec>=0)distant(sec);
    }
    void distant(int sec){
        if(!send)return;
        send("duck",{{"value",sec}},[this](int http,const QJsonObject &answer){
            if(http==200&&!answer.contains("error")){farNote.clear();return;}
            farNote=answer.value("error").toString(QStringLiteral("Сервер не отвечает")).left(160);
            far_.refused(clock.elapsed());
        });
    }
    QString farNote;
    QString sceneId() const {
        OBSSourceAutoRelease now=obs_frontend_get_current_scene();
        return now?QString::fromUtf8(obs_source_get_uuid(now)):QString();
    }
    static Levels gains(obs_source_t *src){return {studio_get_gain(src,0),studio_get_gain(src,1),studio_get_gain(src,2)};}
    void level_(qint64 t){
        if((!profiles&&!scene.own&&!scene.fading)||found.isEmpty())return;
        obs_source_t *src=found.first();
        const auto id=sceneId();
        if(id.isEmpty())return;
        const auto wish=sceneLevels.constFind(id);
        const bool was=scene.own;
        Levels out{};
        if(scene.tick(t,id,profiles&&wish!=sceneLevels.cend()?&wish.value():nullptr,gains(src),out)){
            for(int bus=0;bus<3;++bus)studio_set_gain(src,bus,out[size_t(bus)]);
            if(!scene.fading&&save)save();
        }
        if(was!=scene.own){if(scene.own)prefs->setValue("scenes/base",pack(scene.base));else prefs->remove("scenes/base");}
    }
    // An empty value forgets the scene.
    void setScene(const QString &id,std::optional<Levels> value){
        if(value){sceneLevels.insert(id,*value);prefs->setValue("sceneLevels/"+id,pack(*value));}
        else{sceneLevels.remove(id);prefs->remove("sceneLevels/"+id);}
    }
    void tracks(){
        const int track=vod&&vodTrack?vodTrack():0;
        for(const auto &src:found){
            const auto key="vodMarks/"+QString::fromUtf8(obs_source_get_uuid(src));
            const auto saved=prefs->value(key).toString().split('/');
            VodMark mark{saved.value(0).toInt(),saved.value(1)=="1"};
            const auto was=mark;
            const auto mask=obs_source_get_audio_mixers(src);
            bool hand=false;
            const auto next=vodMask(mask,track,mark,hand);
            if(was.track!=mark.track||was.had!=mark.had){
                if(mark.track)prefs->setValue(key,QStringLiteral("%1/%2").arg(mark.track).arg(int(mark.had)));else prefs->remove(key);
            }
            if(next!=mask){obs_source_set_audio_mixers(src,next);if(save)save();}
            if(hand){
                vod=false;prefs->setValue("vod/on",false);
                if(tell)tell(QStringLiteral("Дорожка VOD включена вручную: галочка «Не писать в VOD» снята"));
                return;
            }
        }
    }
    void setVod(bool on){vod=on;prefs->setValue("vod/on",on);found=players();tracks();}
    void tick(){
        const auto t=clock.elapsed();
        if(t>=look){
            look=t+(stop.on?250:1000);
            if(stop.on)silence();else found=players();
        }
        if(const auto ask=stop.tick(t);ask!=Stop::Nothing)talk(ask);
        hear(t);
        level_(t);
        if(t>=second){second=t+1000;tracks();}
        const int pace=ducking||scene.fading?30:100;
        if(beat.isActive()&&beat.interval()!=pace)beat.setInterval(pace);
    }
};
static QPointer<Engine> &engine(){static QPointer<Engine> one;return one;}
}
