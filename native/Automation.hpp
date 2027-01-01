#include <tlhelp32.h>
#include <QDesktopServices>
namespace StudioEngine {
static bool standalone(){return qApp->property("studioNoNode").toBool();}
class Automation final:public QObject {
public:
    QSettings prefs{QCoreApplication::applicationDirPath()+"/../../config/studio-native.ini",QSettings::IniFormat};
    QProcess api;
    QTimer tick;
    QString root=QCoreApplication::applicationDirPath()+"/../../";
    QString account,note,detected,applied,waiting,gameTitle;
    QJsonObject speech,clips,category,shout,pending;
    QJsonArray history,grants;
    QHash<QString,qint64> clipTimes;
    QHash<QString,QHash<QString,qint64>> responses;
    std::atomic<int> micPeak{0};
    QJsonArray micLevels;
    obs_source_t *meterSource=nullptr;
    static void listen(void *ctx,obs_source_t *,const audio_data *buf,bool muted){
        if(muted||!buf||!buf->data[0])return;
        auto *self=static_cast<Automation *>(ctx);
        const auto *pcm=reinterpret_cast<const float *>(buf->data[0]);
        float peak=0;
        for(uint32_t i=0;i<buf->frames;++i)peak=qMax(peak,std::abs(pcm[i]));
        const int value=int(qMin(peak,1.f)*100000.f);
        if(value>self->micPeak.load())self->micPeak.store(value);
    }
    // A microphone that nobody has chosen is recognised by its name.
    static QString guessMic(){
        QString name;
        obs_enum_sources([](void *ctx,obs_source_t *item){
            static const QRegularExpression mic(QStringLiteral("mic|микро|мик\\b|голос|voice|rode|shure|blue yeti|fifine|hyperx"),QRegularExpression::CaseInsensitiveOption|QRegularExpression::UseUnicodePropertiesOption);
            const auto title=QString::fromUtf8(obs_source_get_name(item));
            if(!(obs_source_get_output_flags(item)&OBS_SOURCE_AUDIO)||title.startsWith("KR4V3R")||!mic.match(title).hasMatch())return true;
            *static_cast<QString *>(ctx)=title;return false;
        },&name);
        return name;
    }
    void meter(bool enabled){
        auto name=clips.value("micName").toString().trimmed();
        if(enabled&&name.isEmpty()&&clips.value("useMic").toBool())name=guessMic();
        auto *src=enabled&&clips.value("useMic").toBool()&&!name.isEmpty()?obs_get_source_by_name(name.toUtf8().constData()):nullptr;
        if(src==meterSource){if(src)obs_source_release(src);return;}
        if(meterSource){obs_source_remove_audio_capture_callback(meterSource,listen,this);obs_source_release(meterSource);}
        meterSource=src;micLevels=QJsonArray{};micPeak.store(0);
        if(src)obs_source_add_audio_capture_callback(src,listen,this);
    }
    ~Automation() override {meter(false);watchTalk(false);}

    static QString panelData(const QString &name){return QCoreApplication::applicationDirPath()+"/../../config/studio-services/panel/data/"+name;}
    StudioBot::Bot bot{panelData("chatbot.json")};
    StudioAlerts::Alerts alerts{panelData("tts/settings.json")};
    StudioAlerts::Director director;
    StudioChannel::Channel channel;
    StudioMoments::Moments moments{panelData("moments.json")};
    StudioStats::Stats stats{panelData("")};
    StudioEvents::Feed feed;
    std::function<void(QStringList,bool)> onUnfollow;   // names, also by Windows
    int heat=0,heatLimit=0;                                // current score of the moment and its threshold
    QStringList spokenByStudio;                            // own chat messages must not trigger anything
    QTimer stageTick;
    QHash<QString,std::function<void()>> refresh;       // open pages, by section key
    qint64 nextInfo=0;
    void redraw(const QString &key){if(refresh.value(key))refresh.value(key)();}
    void syncAlerts(){
        alerts.blocked=speech.value("bannedWords").toString().split(',',Qt::SkipEmptyParts);
        alerts.ignored.clear();
        for(const auto &name:speech.value("excludedUsers").toString().split(',',Qt::SkipEmptyParts))alerts.ignored<<name.trimmed().remove('@');
        director.together=alerts.together();director.fanfare=alerts.option("alertChime");
    }
    void prepareAlerts(){
        alerts.show=[this](StudioAlerts::Cue cue){director.add(cue);};
        alerts.looks=[](){
            QSettings prefs(QCoreApplication::applicationDirPath()+"/../../config/studio-glass.ini",QSettings::IniFormat);
            return StudioAlerts::lookNames(StudioClover::allowed(QJsonDocument::fromJson(prefs.value("chat").toByteArray()).object().value("channel").toString()));
        };
        alerts.askRewards=[this](){call("rewards");};
        auto &stage=director.stage;
        stage.play=[](const StudioAlerts::Cue &cue){
            std::lock_guard<std::mutex> lock(StudioAlerts::Source::listGuard());
            bool any=false;
            for(auto *source:StudioAlerts::Source::list())if(source->active()){source->play(cue);any=true;}
            return any;
        };
        stage.close=[](){
            std::lock_guard<std::mutex> lock(StudioAlerts::Source::listGuard());
            for(auto *source:StudioAlerts::Source::list())source->close();
        };
        stage.mediaOver=[](){
            std::lock_guard<std::mutex> lock(StudioAlerts::Source::listGuard());
            for(auto *source:StudioAlerts::Source::list())if(!source->finished())return false;
            return true;
        };
        stage.say=[this](const QString &text,const QString &id){
            auto &player=StudioSpeech::player();
            if(StudioSpeech::Player::output().isEmpty())return false;
            auto voice=alerts.voice();
            if(!desk.find(voice,true).ok())voice=alerts.shared().value("alertVoice").toString();
            if(!desk.find(voice,true).ok())voice=speech.value("defaultVoice").toString();
            if(!desk.find(voice,true).ok())return false;
            player.enqueue(text,voice,id,{},0,alerts.option("alertsFirst"));return true;
        };
        stage.talking=[](const QString &id){return StudioSpeech::player().pending(id);};
        const auto wave=panelData("tts/studio-chime.wav");
        if(!QFileInfo::exists(wave)&&QDir().mkpath(QFileInfo(wave).absolutePath())){
            QSaveFile file(wave);if(file.open(QIODevice::WriteOnly)){file.write(StudioAlerts::chime());file.commit();}
        }
        director.chimeFile=wave;
        bot.goal=[](const QString &name)->QString{
            for(const auto value:counters().run("goals").value("rows").toArray()){
                const auto row=value.toObject();
                if(row.value("name").toString().simplified().compare(name.simplified(),Qt::CaseInsensitive))continue;
                const auto now=QString::number(row.value("value").toDouble(),'g',12);
                return row.value("kind")=="goal"?now+"/"+QString::number(row.value("target").toDouble(),'g',12):now;
            }
            return {};
        };
        channel.call=[this](QString op,QJsonObject args)->QString{
            if(account.isEmpty()||api.state()!=QProcess::Running)return QStringLiteral("Подключите Twitch");
            const auto scope=op.startsWith("poll")?"channel:manage:polls":op.startsWith("prediction")?"channel:manage:predictions":op=="ban"||op=="unban"?"moderator:manage:banned_users":
                op.startsWith("reward")&&op!="rewards"?"channel:manage:redemptions":op=="notice"?"moderator:manage:announcements":op=="chatMode"?"moderator:manage:chat_settings":
                op=="clearChat"?"moderator:manage:chat_messages":op=="ad"?"channel:edit:commercial":"";
            if(*scope&&!grants.contains(QLatin1String(scope)))return QStringLiteral("Нужен расширенный доступ Twitch. Включите его в «Пульте» и войдите в Twitch заново.");
            if(op=="rewards"&&!grants.contains("channel:manage:redemptions")&&!grants.contains("channel:read:redemptions"))return {};
            call(op,args);return {};
        };
        channel.onChange=[this](){alerts.twitchRewards=channel.rewards;feed.rewards=channel.rewards;redraw("channel");redraw("alerts");};
        feed.call=channel.call;feed.onChange=[this](){redraw("events");};
        syncAlerts();
        stageTick.setInterval(100);
        connect(&stageTick,&QTimer::timeout,this,[this](){
            const auto now=QDateTime::currentMSecsSinceEpoch();
            alerts.pulse(now);director.tick(now);moments.tick(now);
            // An open page follows the clip, but never while a note is being typed.
            if(moments.dirty){moments.dirty=false;if(!qobject_cast<QLineEdit *>(QApplication::focusWidget()))redraw("moments");}
        });
        stageTick.start();
    }
    QString alertStatus(){
        if(!director.problem.isEmpty())return director.problem;
        if(account.isEmpty())return QStringLiteral("Подключите Twitch, чтобы приходили события. Проверка работает и без входа.");
        if((!alerts.rewards().isEmpty()||!speech.value("rewardName").toString().trimmed().isEmpty())&&!grants.contains("channel:manage:redemptions")&&!grants.contains("channel:read:redemptions"))
            return QStringLiteral("Чтобы приходили награды, войдите в Twitch заново");
        return QStringLiteral("Уведомлений в очереди: %1").arg(director.waiting());
    }

    int count=0,messages=0,eventScore=0;
    bool live=false;
    qint64 since=0,lastFire=0,retry=0,nextTotals=0;
    QPointer<QLabel> hint;
    QPointer<QPushButton> auth;
    QJsonObject read(QString key,QJsonObject def){
        const auto saved=QJsonDocument::fromJson(prefs.value(key).toByteArray()).object();
        for(auto it=saved.begin();it!=saved.end();++it)if(def.contains(it.key()))def.insert(it.key(),it.value());
        return def;
    }
    // Settings of the stream analyser from config.json of Stream Panel, both old and new.
    static QJsonObject panelClips(const QJsonObject &from,QJsonObject to){
        for(const char *key:{"enabled","marker","replay","clip","useMic"})if(from.value(QLatin1String(key)).isBool())to[QLatin1String(key)]=from.value(QLatin1String(key));
        auto number=[&](const char *key,int low,int high){if(from.value(QLatin1String(key)).isDouble())to[QLatin1String(key)]=qBound(low,qRound(from.value(QLatin1String(key)).toDouble()),high);};
        number("sensitivity",1,10);number("clipDuration",5,60);number("cooldown",20,3600);number("maxPerStream",1,500);
        if(from.value("mic").isString())to["micName"]=from.value("mic").toString().left(200);
        const auto kinds=from.value("kinds").toObject(),words=from.value("words").toObject();
        for(auto it=kinds.begin();it!=kinds.end();++it)if(it->isBool()&&to.value(it.key()).isBool())to[it.key()]=it.value();
        for(auto it=words.begin();it!=words.end();++it){
            const auto key="words_"+it.key();
            if(!to.contains(key))continue;
            QStringList list;
            if(it->isString())list=it->toString().split(QRegularExpression("[,\\n]"),Qt::SkipEmptyParts);
            else for(const auto word:it->toArray())list<<word.toString();
            for(auto &word:list)word=word.simplified();
            list.removeAll(QString());
            to[key]=list.join(", ");
        }
        return to;
    }
    // Empty text or the reason why nothing was taken.
    QString importClips(const QString &path){
        QFile in(path);
        if(!in.open(QIODevice::ReadOnly)||in.size()>4*1024*1024)return QStringLiteral("Не удалось прочитать файл настроек");
        const auto config=QJsonDocument::fromJson(in.readAll()).object();
        const auto from=config.value("highlights").toObject(),wish=config.value("clipRequests").toObject();
        if(from.isEmpty()&&wish.isEmpty())return QStringLiteral("В этом файле нет настроек автомоментов");
        clips=panelClips(from,clips);
        prefs.setValue("clips",QJsonDocument(clips).toJson(QJsonDocument::Compact));
        for(auto it=wish.begin();it!=wish.end();++it)if(moments.settings.contains(it.key())&&moments.settings.value(it.key()).type()==it->type())moments.settings[it.key()]=it.value();
        prefs.setValue("moments",QJsonDocument(moments.settings).toJson(QJsonDocument::Compact));prefs.sync();
        return prefs.status()==QSettings::NoError?QString():QStringLiteral("Ошибка сохранения");
    }
    static QStringList panelConfigs(){
        return {panelData("../config.json"),qEnvironmentVariable("APPDATA")+"/Stream Panel/config.json",qEnvironmentVariable("APPDATA")+"/Stream Panel Lite/config.json"};
    }
    void report(QString text){
        note=text;
        if(hint)hint->setText((account.isEmpty()?QString():account+" • ")+text);
    }
    void call(QString op,QJsonObject args={}){
        if(api.state()!=QProcess::Running||account.isEmpty()){report(QStringLiteral("Подключите Twitch для автоматизации"));return;}
        if(op=="musicSettle")feed.settled(args.value("requestId").toString(),args.value("refund").toBool()?"refund":"done");
        args["op"]=op;args["created"]=QDateTime::currentSecsSinceEpoch();
        if(op=="announce"){spokenByStudio.append(args.value("text").toString().simplified());if(spokenByStudio.size()>20)spokenByStudio.removeFirst();}
        api.write(QJsonDocument(args).toJson(QJsonDocument::Compact)+'\n');
    }
    void start(bool login){
        if(api.state()!=QProcess::NotRunning)return;
        if(!login&&!QFile::exists(root+"config/twitch-broadcast/automation.bin"))return;
        if(auth)auth->setText(QStringLiteral("Отключить автоматизацию Twitch"));
        report(QStringLiteral("Подключение Twitch…"));
        QStringList args{"automation",login?(prefs.value("deck/extended",false).toBool()?"extended":"login"):"resume"};
        if(prefs.value("music/readRewards",false).toBool())args<<"--music";
        if(!login||!alerts.rewards().isEmpty()||!speech.value("rewardName").toString().trimmed().isEmpty())args<<"--rewards";
        if(prefs.value("deck/votes",false).toBool())args<<"--votes";
        if(args.contains("--music")&&prefs.value("music/manage",false).toBool())args<<"--manage-music";
        api.start(QCoreApplication::applicationDirPath()+"/studio-runtime.exe",args);
    }
    void requestClip(const QString &phrase,const QString &source){
        StudioMoments::Wish wish;
        const auto &cfg=moments.settings;
        wish.phrase=phrase;wish.source=source;wish.clip=cfg.value("clip").toBool();wish.replay=cfg.value("replay").toBool();wish.seconds=cfg.value("clipDuration").toInt();
        if(!moments.add(wish,QDateTime::currentMSecsSinceEpoch()).isEmpty()){report(QStringLiteral("Просьба клипа записана в «Моменты»"));redraw("moments");}
    }
    // "!!клип" or "!!клип 45" of the streamer and moderators: a clip of what was before the command, by the settings of auto clips.
    bool clipCommand(const QString &text,const QString &user,const QJsonObject &m){
        const auto command=clips.value("chatCommand").toString().simplified();
        if(command.isEmpty()||!text.startsWith(command,Qt::CaseInsensitive)||(text.size()>command.size()&&!text.at(command.size()).isSpace()))return false;
        if(!m.value("mod").toBool()&&!m.value("owner").toBool())return true;
        StudioMoments::Wish wish;
        wish.source="chat";wish.phrase=text;wish.note=QStringLiteral("Клип по команде %1").arg(user);
        wish.clip=clips.value("clip").toBool();wish.marker=clips.value("marker").toBool();wish.replay=clips.value("replay").toBool();wish.seconds=clips.value("clipDuration").toInt(30);
        const bool added=!moments.add(wish,QDateTime::currentMSecsSinceEpoch()).isEmpty();
        report(added?QStringLiteral("%1 просит клип • смотрите «Моменты»").arg(user):QStringLiteral("Клип уже создаётся, повтор команды через 15 секунд"));
        if(added)redraw("moments");
        return true;
    }
    void prepareMoments(){
        moments.settings=read("moments",{{"clip",true},{"clipDuration",clips.value("clipDuration").toInt(30)},{"replay",false},{"chat",true},{"liveFallback",true}});
        moments.call=[this](QString op,QJsonObject args){call(op,args);};
        moments.online=[this](){return !account.isEmpty()&&api.state()==QProcess::Running;};
        moments.clocks=[](){
            auto elapsed=[](obs_output_t *raw)->qint64{
                OBSOutputAutoRelease output=raw;
                if(!output||!obs_output_active(output))return -1;
                video_t *video=obs_output_video(output);
                const auto rate=video?video_output_get_frame_rate(video):0.;
                return rate>0?qint64(obs_output_get_total_frames(output)/rate*1000.):-1;
            };
            StudioMoments::Clocks now;
            now.live=obs_frontend_streaming_active();
            if(now.live)now.stream=elapsed(obs_frontend_get_streaming_output());
            if(obs_frontend_recording_active())now.record=elapsed(obs_frontend_get_recording_output());
            return now;
        };
        moments.replay=[]()->QString{
            if(!obs_frontend_replay_buffer_active())return QStringLiteral("буфер повтора выключен");
            obs_frontend_replay_buffer_save();return {};
        };
        stats.call=[this](QString op,QJsonObject args){call(op,args);};
        stats.onChange=[this](){redraw("stats");};
        stats.notify=prefs.value("unfollowNotify","window").toString();
        // Only for the streamer: the list of events and the main window. Nothing goes to the chat, alerts or overlays.
        stats.lost=[this](QJsonArray gone){
            const auto now=QDateTime::currentMSecsSinceEpoch();
            if(gone.size()>20)feed.note(QStringLiteral("И ещё отписок: %1. Полный список в «Аналитике»").arg(gone.size()-20),now);
            for(int i=0;i<gone.size()&&i<20;++i)feed.note(StudioStats::Stats::farewell(gone.at(i).toObject()),now);
            QStringList names;for(const auto row:gone)names<<StudioStats::Stats::nameOf(row.toObject());
            if(onUnfollow&&stats.notify!="none")onUnfollow(names,stats.notify=="windows");
        };
        moments.open=[](QString link){QDesktopServices::openUrl(QUrl(link));};
    }
    void message(const QJsonObject &m){
        const auto text=m.value("chat").toString().trimmed(),user=m.value("user").toString();
        if(text.isEmpty()||user.isEmpty())return;
        if(clipCommand(text,user,m)||user.endsWith("bot"))return;
        if(const auto reply=bot.chat(m,QDateTime::currentMSecsSinceEpoch());!reply.isEmpty())call("announce",{{"text",reply}});
        ++messages;
        if(m.value("owner").toBool()&&moments.settings.value("chat").toBool()&&StudioMoments::asksClip(text,clips)&&!spokenByStudio.contains(text.simplified()))requestClip(text,"chat");
        if(live&&clips.value("enabled").toBool()){
            for(const auto &kind:StudioMoments::reactions(text,clips)){
                if(kind=="clip")clipTimes.insert(user,QDateTime::currentSecsSinceEpoch());
                else responses[kind][user]=QDateTime::currentSecsSinceEpoch();
            }
        }
        const auto cmd=shout.value("command").toString();
        if(m.value("mod").toBool()&&!cmd.isEmpty()&&text.startsWith(cmd+" ")){
            recommend(text.mid(cmd.size()+1).trimmed().remove('@').toLower());return;
        }
        desk.chat(m,QDateTime::currentMSecsSinceEpoch());
    }
    QString control(const QString &op,const QString &value){
        auto &player=StudioSpeech::player();
        auto keep=[this](){prefs.setValue("tts",QJsonDocument(speech).toJson(QJsonDocument::Compact));applySpeech();redraw("tts");};
        auto set=[&](const char *key,int low,int high,const QString &name)->QString{
            bool good=false;
            const auto k=QLatin1String(key);
            int n=value.toInt(&good);
            if(!value.isEmpty()&&!good)return QStringLiteral("нужно число");
            if(good){if(op=="vol"&&(value.startsWith('+')||value.startsWith('-')))n+=speech.value(k).toInt();speech[k]=qBound(low,n,high);keep();}
            return name.arg(speech.value(k).toInt());
        };
        if(op=="on"||op=="off"){speech["enabled"]=op=="on";keep();return op=="on"?QStringLiteral("озвучка включена"):QStringLiteral("озвучка выключена");}
        if(op=="pause"||op=="resume"){player.paused=op=="pause";player.timestamp=0;redraw("tts");return op=="pause"?QStringLiteral("пауза"):QStringLiteral("озвучка продолжена");}
        if(op=="skip"||op=="clear"){player.stop(op=="clear");return op=="skip"?QStringLiteral("сообщение пропущено"):QStringLiteral("очередь очищена");}
        if(op=="vol")return set("volume",0,100,QStringLiteral("громкость %1%"));
        if(op=="speed")return set("rate",-50,100,QStringLiteral("скорость %1%"));
        if(op=="cooldown")return set("userCooldown",0,3600,QStringLiteral("пауза на зрителя %1 с"));
        if(op=="access"){
            static const QMap<QString,QString> levels{{"everyone","everyone"},{"followers","followers"},{"subscribers","subs"},{"subs","subs"},{"vip","vip"},{"moderators","mods"},{"mods","mods"}};
            if(!levels.contains(value))return QStringLiteral("варианты: everyone, followers, subs, vip, mods");
            speech["accessLevel"]=levels.value(value);keep();return QStringLiteral("доступ: ")+value;
        }
        if(op=="ban"||op=="unban"){
            if(value.isEmpty())return QStringLiteral("пример: !tts ban ник");
            QStringList list;
            for(const auto &name:speech.value("excludedUsers").toString().split(',',Qt::SkipEmptyParts))if(name.trimmed().remove('@').compare(value,Qt::CaseInsensitive))list<<name.trimmed();
            if(op=="ban"){list<<value;player.moderate({},value,false);}
            speech["excludedUsers"]=list.join(", ");keep();syncAlerts();
            return value+(op=="ban"?QStringLiteral(" больше не может пользоваться озвучкой"):QStringLiteral(" снова может пользоваться озвучкой"));
        }
        return QStringLiteral("озвучка %1, громкость %2%, в очереди %3. Команды: on, off, pause, resume, skip, clear, vol, speed, cooldown, access, ban, unban, voice, unlock")
            .arg(speech.value("enabled").toBool()?QStringLiteral("включена"):QStringLiteral("выключена")).arg(speech.value("volume").toInt()).arg(player.queue.size());
    }
    // ---- the queue waits while the streamer is talking ----
    obs_source_t *talkSource=nullptr;
    std::atomic<qint64> talkedAt{0},heardAt{0};
    std::atomic<float> talkLevel{0.01f};
    static void talk(void *ctx,obs_source_t *,const audio_data *buf,bool muted){
        if(!buf||!buf->data[0])return;
        auto *self=static_cast<Automation *>(ctx);
        const auto now=qint64(os_gettime_ns()/1000000);
        self->heardAt.store(now);
        if(muted)return;
        const auto *samples=reinterpret_cast<const float *>(buf->data[0]);
        const auto level=self->talkLevel.load();
        for(uint32_t i=0;i<buf->frames;++i)if(std::abs(samples[i])>level){self->talkedAt.store(now);return;}
    }
    void watchTalk(bool enabled){
        obs_source_t *src=nullptr;
        if(enabled&&speech.value("enabled").toBool()&&speech.value("waitSilence").toBool()){
            auto name=speech.value("silenceMic").toString();
            if(name.isEmpty())name=guessMic();
            if(!name.isEmpty())src=obs_get_source_by_name(name.toUtf8().constData());
            talkLevel.store(float(std::pow(10.,speech.value("silenceDb").toInt(-40)/20.)));
        }
        if(src==talkSource){if(src)obs_source_release(src);return;}
        if(talkSource){obs_source_remove_audio_capture_callback(talkSource,talk,this);obs_source_release(talkSource);}
        talkSource=src;talkedAt.store(0);heardAt.store(0);
        if(src)obs_source_add_audio_capture_callback(src,talk,this);
    }
    bool talking() const {
        const auto now=qint64(os_gettime_ns()/1000000);
        return talkSource&&speech.value("waitSilence").toBool()&&now-heardAt.load()<3000&&talkedAt.load()&&now-talkedAt.load()<qint64(speech.value("silenceSeconds").toInt(2))*1000;
    }
    StudioVoices::Desk desk;
    StudioCategory::Games games{panelData("auto-category.json")};
    QProcess piperJob;
    QString piperNote;
    static QStringList piperModels(){
        QStringList list;
        const QDir dir(panelData("piper/voices"));
        for(const auto &file:dir.entryList({"*.onnx"},QDir::Files))if(dir.exists(file+".json"))list<<file.chopped(5);
        return list;
    }
    void applySpeech(){
        auto &player=StudioSpeech::player();
        player.capacity=qBound(1,speech.value("maxQueue").toInt(30),200);player.volume=speech.value("volume").toInt();player.limit=speech.value("maxDuration").toInt();player.rate=speech.value("rate").toInt();player.signal=speech.value("chime").toBool();
    }
    void prepareSpeech(){
        auto &player=StudioSpeech::player();
        desk.settings=&speech;desk.file=&alerts.shared();
        desk.store=[this](){return alerts.keep();};
        desk.local=[](){return StudioSpeech::player().local;};
        desk.full=[](){auto &p=StudioSpeech::player();return p.queue.size()>=p.capacity||StudioSpeech::Player::output().isEmpty();};
        desk.say=[](QString text,QString voice,QString id,QString user,int delay){if(!StudioSpeech::Player::output().isEmpty())StudioSpeech::player().enqueue(text,voice,id,user,delay);};
        desk.reply=[this](QString text){call("announce",{{"text",text.left(450)}});};
        desk.control=[this](QString op,QString value){return control(op,value);};
        desk.askFollow=[this](QString login){call("followedAt",{{"login",login},{"tag","follow:"+login}});};
        player.more=[this](){return desk.names();};
        player.resolve=[this](QString name){auto pick=desk.find(name,true);return pick.ok()?pick:desk.find(speech.value("defaultVoice").toString(),true);};
        player.request=[this](StudioVoices::Pick pick,QString text){return desk.request(pick,text,piperModels());};
        player.hold=[this](){return talking();};
        player.refresh();applySpeech();
        piperJob.setStandardErrorFile(QProcess::nullDevice());
        connect(&piperJob,&QProcess::finished,this,[this](int,QProcess::ExitStatus){
            const auto reply=QJsonDocument::fromJson(piperJob.readAllStandardOutput()).object();
            piperNote=reply.contains("installed")?QStringLiteral("Piper • готово"):QStringLiteral("Piper • ")+reply.value("error").toString(QStringLiteral("загрузка прервана"));
            redraw("tts");
        });
    }
    void downloadPiper(const QString &model){
        if(piperJob.state()!=QProcess::NotRunning)return;
        piperNote=QStringLiteral("Piper • загрузка идёт, это может занять несколько минут");
        piperJob.start(QCoreApplication::applicationDirPath()+"/studio-runtime.exe",QStringList{"speech"});
        piperJob.write(QJsonDocument(QJsonObject{{"id",1},{"op","piper"},{"voice",model}}).toJson(QJsonDocument::Compact)+'\n');piperJob.closeWriteChannel();
    }
    void recommend(QString login){
        if(QRegularExpression("^[a-z0-9_]{1,25}$").match(login).hasMatch())call("shout",{{"login",login},{"tag",login}});
    }
    std::function<void(QJsonObject)> musicRequest;
    void handle(QJsonObject m){
        if(m.contains("voteCard")){StudioVotes::state().update(m["voteCard"]=="prediction"?1:0,m);return;}
        if(games.receive(m)){redraw("category");return;}
        if(const auto tag=m.value("tag").toString();tag.startsWith("follow:")){desk.followed(tag.mid(7),m.value("since").toInteger(),QDateTime::currentMSecsSinceEpoch());return;}
        if(moments.receive(m,QDateTime::currentMSecsSinceEpoch()))return;
        if(stats.receive(m,QDateTime::currentMSecsSinceEpoch()))return;
        if(channel.receive(m)){if(m.contains("info")){bot.context=channel.info;stats.info(channel.info,QDateTime::currentMSecsSinceEpoch());}return;}
        if(feed.receive(m))return;
        feed.add(m,QDateTime::currentMSecsSinceEpoch());
        stats.event(m,QDateTime::currentMSecsSinceEpoch());
        alerts.event(m,QDateTime::currentMSecsSinceEpoch());
        if(m.contains("redemption")||m.contains("reaction"))desk.reward(m.contains("reaction")?m.value("reaction").toObject():m,QDateTime::currentMSecsSinceEpoch());
        if(m.contains("redemption"))return;
        if(m.contains("localSong")||m["done"].toString().startsWith("music")||m["failed"].toString().startsWith("music")){if(musicRequest)musicRequest(m);return;}
        if(m.contains("code")){
            report(QStringLiteral("Код Twitch • ")+m.value("code").toString());
            QDesktopServices::openUrl(QUrl("https://www.twitch.tv/activate"));return;
        }
        if(m.contains("connected")){
            grants=m.value("grants").toArray();account=m.value("connected").toString();stats.channel=m.value("uid").toString();nextTotals=0;nextInfo=0;report(QStringLiteral("Twitch подключён"));return;
        }
        if(m.contains("disconnected")){StudioVotes::clear();account.clear();applied.clear();waiting.clear();report(QStringLiteral("Переподключение Twitch…"));return;}
        if(m.contains("error")){report(QStringLiteral("Ошибка входа Twitch. Повторите подключение."));return;}
        if(m.contains("kind")){
            counters().run("goals","event",{},m);
            if(m.value("kind")=="gift"||m.value("kind")=="cheer")eventScore=qMax(eventScore,qMin(70,m.value("amount").toInt()));
        }
        if(m.contains("totals"))stats.totals(m.value("totals").toObject(),QDateTime::currentMSecsSinceEpoch());
        if(m.contains("totals"))counters().run("goals","totals",{},m.value("totals").toObject());
        if(m.contains("raid")){
            eventScore=70;
            if(shout.value("autoRaid").toBool())recommend(m.value("raid").toString());
        }
        if(speech.value("syncModeration").toBool()&&(m.contains("deleted")||m.contains("purged")||m.contains("clearChat")))
            StudioSpeech::player().moderate(m.value("deleted").toString(),m.value("purged").toString(),m.value("clearChat").toBool());
        if(m.contains("chat"))message(m);
        const auto done=m.value("done").toString(),tag=m.value("tag").toString();
        if(done=="category"){
            waiting.clear();applied=tag;
            if(category.value("announce").toBool())call("announce",{{"text",category.value("announceText").toString().replace("{game}",gameTitle)}});
        }
        if(done=="shout"&&shout.value("announce").toBool())call("announce",{{"text",shout.value("text").toString().replace("{login}",tag).replace("{name}",m.value("name").toString().isEmpty()?tag:m.value("name").toString()).replace("{game}",m.value("game").toString().isEmpty()?QStringLiteral("—"):m.value("game").toString())}});
        if(!done.isEmpty())report(QStringLiteral("Выполнено • ")+done);
        if(m.contains("failed")){
            if(m.value("failed")=="category"){waiting.clear();retry=QDateTime::currentSecsSinceEpoch()+60;}
            report(QStringLiteral("Ошибка Twitch • ")+m.value("failed").toString()+" "+QString::number(m.value("status").toInt())+(m.value("detail").toString().isEmpty()?QString():" • "+m.value("detail").toString()));
        }
    }
    static QStringList sceneNames(){
        QStringList names;
        obs_frontend_source_list scenes{};
        obs_frontend_get_scenes(&scenes);
        for(size_t i=0;i<scenes.sources.num;++i)names<<QString::fromUtf8(obs_source_get_name(scenes.sources.array[i]));
        obs_frontend_source_list_free(&scenes);
        return names;
    }
    static QJsonObject sceneRules(QString input,QString &error){
        QJsonObject result;
        for(auto rule:input.split(';',Qt::SkipEmptyParts)){
            if(rule.trimmed().isEmpty())continue;
            int pos=int(rule.lastIndexOf('='));
            auto label=rule.left(pos).trimmed(),id=rule.mid(pos+1).trimmed();
            if(pos<=0||label.isEmpty()||result.contains(label)||!QRegularExpression("^[1-9][0-9]{0,14}$").match(id).hasMatch()){
                error=QStringLiteral("Проверьте привязки сцен • Игра=123; Перерыв=509658");return {};
            }
            result[label]=QJsonObject{{"id",id}};
        }
        return result;
    }
    // Known games among the running programs, for a capture of the whole screen.
    QJsonArray processes;
    qint64 processesAt=0;
    QJsonArray running(const QJsonArray &sources){
        bool screen=false;
        for(const auto src:sources)screen=screen||src.toObject().value("kind")=="monitor_capture"||src.toObject().value("any").toBool();
        const auto now=QDateTime::currentMSecsSinceEpoch();
        if(!screen||now-processesAt<10000)return processes;
        processesAt=now;processes={};
        const auto all=games.games();
        HANDLE list=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);
        if(list==INVALID_HANDLE_VALUE)return processes;
        PROCESSENTRY32W item{};item.dwSize=sizeof(item);
        for(BOOL more=Process32FirstW(list,&item);more;more=Process32NextW(list,&item)){
            const auto exe=QString::fromWCharArray(item.szExeFile).toLower();
            const auto game=all.value(exe).toObject();
            if(!game.value("category").toObject().isEmpty())processes.append(QJsonObject{{"exe",exe},{"title",game.value("title")}});
        }
        CloseHandle(list);
        return processes;
    }
    void detect(bool check=false){
        if(!check&&!category.value("enabled").toBool())return;
        OBSSourceAutoRelease current=obs_frontend_get_current_scene();
        if(!current)return;
        auto *scene=obs_scene_from_source(current);
        Snapshot snap;snap.walk(scene);
        if(!scene||!snap.valid)return;
        QString invalidRule;
        auto rules=sceneRules(category.value("sceneRules").toString(),invalidRule);
        auto ignored=QJsonArray::fromStringList(StudioCategory::programs()),known=QJsonArray::fromStringList(games.games().keys());
        for(auto exe:category.value("ignoreApps").toString().split(',',Qt::SkipEmptyParts))ignored.append(exe.trimmed().toLower());
        auto match=categoryFor(QString::fromUtf8(obs_source_get_name(current)),snap.sources,{{"ignore",ignored},{"scenes",rules},{"known",known},{"useProcesses",true},{"running",running(snap.sources)}});
        if(!StudioLink::link().route(snap.visibleNdi,match)){
            gameTitle=QStringLiteral("Нет сигнала игрового ПК • категория сохранена");detected.clear();return;
        }
        auto boundId=match.value("sceneCategory").toObject().value("id").toString();
        auto exe=match.value("linkTag").toString(match.value("exe").toString());
        const bool desktop=match.value("desktop").toBool();
        const auto now=QDateTime::currentSecsSinceEpoch();
        if(detected!=exe){detected=exe;since=now;retry=0;}
        gameTitle=desktop?QStringLiteral("Общение"):match.value("remote").toBool()?match.value("title").toString():match.value("title").toString().section(" - ",0,0).trimmed();
        if(gameTitle.isEmpty())gameTitle=exe.section('.',0,0);
        if(check||!waiting.isEmpty()||applied==exe||now<retry||account.isEmpty()||
           (category.value("onlyLive").toBool()&&!obs_frontend_streaming_active())||
           now-since<category.value(desktop?"desktopSeconds":"gameSeconds").toInt())return;
        if(boundId.isEmpty()){
            QJsonObject chosen;
            if(desktop)chosen=games.desktop();
            else if(const auto fixed=category.value("gameId").toString();!fixed.isEmpty())chosen=QJsonObject{{"id",fixed},{"name",gameTitle}};
            else if(!games.decide(match.value("exe").toString(),match.value("title").toString(),chosen,QDateTime::currentMSecsSinceEpoch()))return;
            if(chosen.value("id").toString().isEmpty()){applied=exe;return;}
            boundId=chosen.value("id").toString();gameTitle=chosen.value("name").toString();
        }
        waiting=exe;
        call("category",{{"title",gameTitle},{"game",boundId},{"tag",exe}});
    }
    void step(){
        watchTalk(true);
        meter(!account.isEmpty()&&clips.value("enabled").toBool()&&obs_frontend_streaming_active());
        if(account.isEmpty())return;
        const auto now=QDateTime::currentMSecsSinceEpoch();
        stats.tick(now,true);
        if(now>=nextTotals){nextTotals=now+120000;call("totals");}
        if(now>=nextInfo){nextInfo=now+60000;call("info");}
        if(const auto text=bot.tick(now);!text.isEmpty())call("announce",{{"text",text}});
        detect();
        const bool active=obs_frontend_streaming_active();
        if(active!=live){live=active;count=0;lastFire=0;pending=QJsonObject{};history=QJsonArray{};messages=0;clipTimes.clear();responses.clear();}
        history.append(messages);messages=0;
        if(history.size()>360)history.removeFirst();
        int recent=0;
        QJsonArray windows;
        for(int i=int(history.size())-1;i>=0;--i){
            if(i>=history.size()-12)recent+=history.at(i).toInt();
            if(i<history.size()-42&&i>=11){
                int sum=0;for(int j=0;j<12;++j)sum+=history.at(i-j).toInt();
                windows.append(sum);i-=11;
            }
        }
        for(auto it=clipTimes.begin();it!=clipTimes.end();)
            if(it.value()<=now/1000-12)it=clipTimes.erase(it);else ++it;
        QJsonObject data{{"msgs",recent},{"windows",windows},{"counts",QJsonObject{{"clip",int(clipTimes.size())}}},{"events",eventScore},
            {"live",live},{"now",now},{"settings",clips},{"pending",pending},{"lastFire",lastFire},{"count",count}};
        eventScore=0;
        auto clipCfg=clips;
        auto kinds=clips.value("kinds").toObject();
        for(const auto &kind:QStringList{"hype","event","epic","funny","sad","scary","loud"})kinds[kind]=clips.value(kind);
        clipCfg["kinds"]=kinds;data["settings"]=clipCfg;
        auto counts=data.value("counts").toObject();
        for(auto it=responses.begin();it!=responses.end();++it){
            auto &times=it.value();
            for(auto pos=times.begin();pos!=times.end();)if(pos.value()<=now/1000-12)pos=times.erase(pos);else ++pos;
            counts[it.key()]=int(times.size());
        }
        data["counts"]=counts;
        data["levels"]=micLevels;
        const double peak=double(micPeak.exchange(0))/100000.;
        if(peak>0){
            const auto db=20.*std::log10(peak);
            data["recent"]=db;micLevels.append(db);
            if(micLevels.size()>120)micLevels.removeFirst();
        }
        const auto result=momentDecision(data);
        heat=result.value("score").toInt();heatLimit=result.value("threshold").toInt();
        pending=result.value("pending").toObject();
        if(result.contains("fire")&&live){
            ++count;lastFire=now;
            static const QMap<QString,QString> titles{{"funny",QStringLiteral("😂 Смешной момент")},{"epic",QStringLiteral("🔥 Эпичный момент")},{"scary",QStringLiteral("😱 Неожиданный момент")},
                {"sad",QStringLiteral("😢 Грустный момент")},{"hype",QStringLiteral("💬 Чат взорвался")},{"loud",QStringLiteral("🎙 Громкий момент")},{"event",QStringLiteral("🎉 Событие")}};
            const auto fire=result.value("fire").toObject();
            StudioMoments::Wish wish;
            wish.note=titles.value(fire.value("kind").toString());wish.source="";wish.cause={{"kind",fire.value("kind")},{"score",fire.value("score")},{"reason",fire.value("reason")}};
            wish.clip=clips.value("clip").toBool();wish.marker=clips.value("marker").toBool();wish.replay=clips.value("replay").toBool();wish.seconds=clips.value("clipDuration").toInt(30);wish.rewind=8;
            moments.add(wish,now);
        }
    }
    explicit Automation(QObject *parent):QObject(parent){
        auto &player=StudioSpeech::player();
        studio_mark("before voices");player.windowsVoices=StudioSpeech::voices();player.refresh();studio_mark("after voices");
        speech=read("tts",{{"enabled",false},{"volume",80},{"prefix","!!!"},{"voiceCommand","!voice"},{"maxDuration",20},{"userCooldown",5},{"messageLimit",300},{"globalCooldown",0},{"maxQueue",30},{"delaySeconds",0},{"modsBypassCooldown",false},{"readUsername",false},{"removeLinks",true},{"removeEmotes",false},{"syncModeration",true},{"bannedWords",""},{"accessLevel","everyone"},{"excludedUsers",""},{"defaultVoice",player.available.value(0)},
            {"viewerVoice",true},{"inlineVoice",true},{"effects",true},{"voicesCommand",QStringLiteral("!голоса")},{"modCommand","!tts"},{"replyInChat",false},{"rewardName",""},{"minBits",0},{"paidBypass",true},{"followMinutes",0},
            {"maxRepeatChars",3},{"maxRepeatWords",3},{"bannedWordsAction","block"},{"rate",0},{"waitSilence",true},{"silenceMic",""},{"silenceSeconds",2},{"silenceDb",-40},{"detectLanguage",true},{"chime",false}});
        clips=read("clips",{{"enabled",false},{"clip",true},{"marker",false},{"replay",false},{"clipDuration",30},{"sensitivity",5},{"hype",true},{"event",true},{"loud",true},{"epic",true},{"funny",true},{"scary",false},{"sad",false},{"useMic",false},{"micName",""},{"cooldown",90},{"maxPerStream",10},{"words_funny",""},{"words_epic",""},{"words_scary",""},{"words_sad",""},{"words_clip",""},{"chatCommand",QStringLiteral("!!клип")},
            {"kinds",QJsonObject{{"hype",true},{"event",true},{"loud",true},{"epic",true},{"funny",true}}}});
        shout=read("shout",{{"command","!so"},{"autoRaid",false},{"announce",false},{"text",QStringLiteral("Загляните к https://twitch.tv/{login}")}});
        category=read("category",{{"enabled",false},{"onlyLive",true},{"gameSeconds",0},{"desktopSeconds",15},{"gameId",""},{"sceneRules",""},{"ignoreApps",""},{"announce",false},{"announceText",QStringLiteral("Категория • {game}")}});
        counters().timeUp=[this](QString name){
            report(QStringLiteral("Таймер завершён • ")+name);
            if(prefs.value("timers/sound",true).toBool())MessageBeep(MB_ICONASTERISK);
        };
        games.call=[this](QString op,QJsonObject args){call(op,args);};games.notice=[this](QString text){report(text);};
        prepareSpeech();studio_mark("prepareSpeech");
        prepareAlerts();studio_mark("prepareAlerts");
        const bool firstClips=!prefs.contains("clips");
        prepareMoments();studio_mark("prepareMoments");
        // Whoever comes from Stream Panel gets the same analyser at the first start.
        if(firstClips&&QFileInfo::exists(panelConfigs().first()))importClips(panelConfigs().first());
        connect(qApp,&QCoreApplication::aboutToQuit,this,[this](){tick.stop();stageTick.stop();meter(false);watchTalk(false);moments.store();stats.store(true);});
        connect(&tick,&QTimer::timeout,this,[this](){step();});tick.start(1000);
        connect(&api,&QProcess::readyReadStandardOutput,this,[this](){while(api.canReadLine())handle(QJsonDocument::fromJson(api.readLine()).object());});
        connect(&api,&QProcess::finished,this,[this](int code,QProcess::ExitStatus){
            StudioVotes::clear();account.clear();waiting.clear();applied.clear();
            if(auth)auth->setText(QStringLiteral("Подключить Twitch для автоматизации"));
            report(code?QStringLiteral("Ошибка подключения Twitch"):QStringLiteral("Twitch отключён"));
        });
        connect(&api,&QProcess::errorOccurred,this,[this](QProcess::ProcessError){report(QStringLiteral("Ошибка запуска интеграции Twitch"));});
    }
    void bind(QPushButton *button,QLabel *label){
        hint=label;auth=button;
        connect(button,&QPushButton::clicked,this,[this](){
            if(api.state()==QProcess::NotRunning){start(true);return;}
            if(account.isEmpty()){api.kill();return;}
            if(QMessageBox::question(auth,"Twitch",QStringLiteral("Отключить автоматизацию и отозвать её доступ к Twitch?"))==QMessageBox::Yes)call("logout");
        });
        start(false);
    }
    QJsonObject section(QString key,QString op,QJsonObject fields,QString id={}){
        auto &player=StudioSpeech::player();
        if(key=="bot")return bot.section(op,id,fields,[this](QString text){if(account.isEmpty())return false;call("announce",{{"text",text}});return true;},QDateTime::currentMSecsSinceEpoch());
        if(key=="channel")return channel.section(op,id,fields);
        if(key=="events")return feed.section(op,id,!account.isEmpty());
        if(key=="stats"&&(op=="saveNotify"||op=="testNotify")){
            const auto value=fields.value("notify").toString();
            if(QStringList{"window","windows","none"}.contains(value)){stats.notify=value;prefs.setValue("unfollowNotify",value);prefs.sync();}
            if(op=="testNotify"&&onUnfollow&&stats.notify!="none")onUnfollow({QStringLiteral("Проверка")},stats.notify=="windows");
        }
        if(key=="stats")return stats.section(op,id,QDateTime::currentMSecsSinceEpoch(),!account.isEmpty());
        if(key=="moments"){
            if(op=="saveClips"){
                for(auto it=fields.begin();it!=fields.end();++it)if(moments.settings.contains(it.key()))moments.settings.insert(it.key(),it.value());
                prefs.setValue("moments",QJsonDocument(moments.settings).toJson(QJsonDocument::Compact));prefs.sync();
            }
            auto reply=moments.section(op,id,fields,QDateTime::currentMSecsSinceEpoch());
            if(op=="momentsCopy"){QGuiApplication::clipboard()->setText(moments.table(false));reply["notice"]=QStringLiteral("Список скопирован");}
            if(op=="momentsCsv"){
                const auto path=QFileDialog::getSaveFileName(QApplication::activeWindow(),QStringLiteral("Таблица моментов"),QDir::homePath()+"/moments-"+QDate::currentDate().toString("yyyy-MM-dd")+".csv","CSV (*.csv)");
                if(!path.isEmpty()){
                    QSaveFile out(path);
                    const bool saved=out.open(QIODevice::WriteOnly)&&out.write(moments.table(true).toUtf8())>=0&&out.commit();
                    if(!saved)return {{"error",QStringLiteral("Не удалось сохранить файл")}};
                    reply["notice"]=QStringLiteral("Сохранено • ")+QFileInfo(path).fileName();
                }
            }
            moments.dirty=false;return reply;
        }
        if(key=="alerts"){
            if(op=="load"&&account.isEmpty())return {{"error",QStringLiteral("Подключите Twitch")}};
            player.refresh();
            auto reply=alerts.section(op,id,fields,player.available,alertStatus());
            syncAlerts();return reply;
        }
        if(key=="tts"&&op.isEmpty()){
            player.refresh();
            if(!desk.find(speech.value("defaultVoice").toString(),true).ok())speech["defaultVoice"]=player.available.value(0);
        }
        if(key=="tts"){
            if(op=="piperInstall"||op=="piperVoice")downloadPiper(op=="piperVoice"?fields.value("model").toString():QString());
            const auto problem=desk.edit(op,fields);
            if(!problem.isEmpty())return {{"error",problem}};
            if(op=="saveOnline")prefs.setValue("tts",QJsonDocument(speech).toJson(QJsonDocument::Compact));
            if(op=="voiceTry"){op="say";fields={{"text",QStringLiteral("Привет! Так звучит этот голос.")},{"voiceId",desk.editing}};}
            player.refresh();
        }
        if(key=="category"){
            if(op=="search"){
                if(account.isEmpty())return {{"error",QStringLiteral("Подключите Twitch")}};
                games.searched=fields.value("query").toString().trimmed();
                if(!games.searched.isEmpty())call("findCategory",{{"query",games.searched},{"tag","search"}});
            }
            if(op=="assignCategory"||op=="forgetGame"){
                auto target=fields.value("exe").toString().trimmed().toLower();
                if(target.isEmpty())target=fields.value("target").toString();
                const auto wanted=fields.value("categoryId").toString();
                QJsonObject chosen;
                for(const auto row:games.found)if(row.toObject().value("id")==wanted)chosen=row.toObject();
                if(target.startsWith("scene:")){
                    QStringList rules;
                    for(const auto &rule:category.value("sceneRules").toString().split(';',Qt::SkipEmptyParts))if(rule.left(rule.lastIndexOf('=')).trimmed()!=target.mid(6))rules<<rule.trimmed();
                    if(op=="assignCategory"&&!wanted.isEmpty())rules<<target.mid(6)+"="+wanted;
                    category["sceneRules"]=rules.join("; ");
                    prefs.setValue("category",QJsonDocument(category).toJson(QJsonDocument::Compact));
                }else if(op=="forgetGame")games.remove(target);
                else if(!games.set(target,{},chosen))return {{"error",QStringLiteral("Укажите программу игры, например game.exe")}};
                applied.clear();retry=0;
            }
        }
        auto &cfg=key=="tts"?speech:key=="category"?category:key=="clips"?clips:shout;
        auto error=[](QString message){return QJsonObject{{"error",message}};};
        if(op=="save"){
            if(key=="tts"&&fields.contains("prefix")&&fields.value("prefix").toString().trimmed().isEmpty())return error(QStringLiteral("Укажите префикс озвучки"));
            if(key=="category"&&!QRegularExpression("^[0-9]{0,15}$").match(fields.value("gameId").toString()).hasMatch())return error(QStringLiteral("ID категории должен содержать только цифры"));
            if(key=="category"){
                QString bad;
                sceneRules(fields.value("sceneRules").toString(),bad);
                if(!bad.isEmpty())return error(bad);
            }
            for(auto it=fields.begin();it!=fields.end();++it)if(cfg.contains(it.key()))cfg.insert(it.key(),it.value());
            prefs.setValue(key,QJsonDocument(cfg).toJson(QJsonDocument::Compact));prefs.sync();
            if(prefs.status()!=QSettings::NoError)return error(QStringLiteral("Ошибка сохранения"));
            if(key=="category"){applied.clear();retry=0;detected.clear();}
            syncAlerts();
            applySpeech();
        }
        if(op=="send"){if(account.isEmpty())return error(QStringLiteral("Подключите Twitch"));recommend(fields.value("login").toString());}
        if(key=="clips"&&op=="clipsImport"){
            QString path;
            for(const auto &known:panelConfigs())if(path.isEmpty()&&QFileInfo::exists(known))path=known;
            if(path.isEmpty())path=QFileDialog::getOpenFileName(QApplication::activeWindow(),QStringLiteral("Файл config.json от Stream Panel"),QDir::homePath(),"JSON (*.json)");
            if(path.isEmpty())return error(QStringLiteral("Отменено"));
            if(const auto problem=importClips(path);!problem.isEmpty())return error(problem);
            note=QStringLiteral("Настройки взяты из Stream Panel • ")+QDir::toNativeSeparators(path);
        }
        if(key=="clips"&&op=="testMoment"){
            StudioMoments::Wish wish;
            wish.note=QStringLiteral("Проверка автомоментов");wish.cause={{"kind","test"},{"score",100},{"reason",QStringLiteral("проверка анализатора")}};
            wish.clip=clips.value("clip").toBool();wish.marker=clips.value("marker").toBool();wish.replay=clips.value("replay").toBool();wish.seconds=clips.value("clipDuration").toInt(30);
            moments.add(wish,QDateTime::currentMSecsSinceEpoch());note=QStringLiteral("Пробный момент записан в «Моменты»");
        }
        if(op=="check")detect(true);
        if(op=="undo"){applied=detected;call("undo");}
        if(op=="togglePause"){player.paused=!player.paused;player.timestamp=0;}
        if(op=="skip"||op=="clear")player.stop(op=="clear");
        if(op=="say"){
            if(player.output().isEmpty())return error(QStringLiteral("Сначала добавьте KR4V3R TTS на активную сцену"));
            player.enqueue(fields.value("text").toString(),fields.value("voiceId").toString());
        }
        QJsonObject reply{{"state",QJsonObject{{"settings",cfg},{"title",gameTitle},{"native",true},{"queue",int(player.queue.size())},
            {"players",player.output().isEmpty()?0:1},{"paused",player.paused},{"voices",QJsonArray::fromStringList(player.available)}}},
            {"notice",key=="tts"&&!piperNote.isEmpty()?piperNote:key=="tts"&&!player.error.isEmpty()?player.error:key=="tts"&&!player.queue.isEmpty()&&talking()?QStringLiteral("Жду паузу в вашей речи"):note.isEmpty()?QStringLiteral("Локально • Studio"):note}};
        if(key=="tts"){
            QStringList sources;
            obs_enum_sources([](void *ctx,obs_source_t *src){if(obs_source_get_output_flags(src)&OBS_SOURCE_AUDIO)static_cast<QStringList *>(ctx)->append(QString::fromUtf8(obs_source_get_name(src)));return true;},&sources);
            auto cards=serviceCards("tts",reply.value("state").toObject());
            for(const auto card:desk.cards(sources,piperModels(),QFileInfo::exists(panelData("piper/bin/piper/piper.exe"))))cards.append(card);
            reply["cards"]=cards;
            if(piperJob.state()==QProcess::NotRunning)piperNote.clear();
        }
        if(key=="category"){
            auto cards=serviceCards("category",reply.value("state").toObject());
            for(const auto card:games.cards(sceneNames()))cards.append(card);
            reply["cards"]=cards;
        }
        return reply;
    }
};
static Automation &automation(){static auto *runtime=new Automation(qApp);return *runtime;}
}

namespace StudioEngine {
static QString savedStep(QJsonObject a,bool execute)
{
    const QString t=a.value("type").toString(),m=a.value("mode").toString();
    QJsonObject data;
    auto run=[&](QByteArray cmd,QJsonObject args=QJsonObject{})->QString{
        if(!execute)return {};
        QJsonObject reply;
        if(!directControl(cmd,args,reply))return QStringLiteral("Нет команды Studio • ")+QString::fromUtf8(cmd);
        data=reply.value("data").toObject();
        return reply.value("error").toString();
    };
    
    if(t=="delay")return {};
    const auto op=a.value("op").toString();
    auto invalid=[](){return QStringLiteral("Неизвестная команда кнопки");};
    if(t=="timer"||t=="goal"){
        const bool timer=t=="timer";
        const QString label=a.value("name").toString().simplified();
        QString cmd=op.isEmpty()?(timer?"start":"add"):op;
        const QStringList allowed=timer?QStringList{"start","restart","pause","toggle","reset","adjust","remove"}:QStringList{"add","sub","set","reset"};
        if(label.isEmpty()||!allowed.contains(cmd))return invalid();
        if(!execute)return {};
        if(!timer){
            auto step=a.value("step").toVariant().toDouble();
            if(!step)step=1;
            if(cmd=="sub"){cmd="add";step=-std::abs(step);}
            return counters().run("goals",cmd,{},{{"name",label},{"value",a.value("value")},{"step",step}}).value("error").toString();
        }
        QString id;
        const auto all=counters().run("timers");
        if(all.contains("error"))return all.value("error").toString();
        for(auto item:all.value("rows").toArray()){
            const auto row=item.toObject();
            if(!row.value("name").toString().simplified().compare(label,Qt::CaseInsensitive)){id=row.value("id").toString();break;}
        }
        auto minutes=a.value("minutes").toVariant().toDouble();
        if(id.isEmpty()){
            if(cmd!="start"&&cmd!="toggle"&&cmd!="restart")return QStringLiteral("Таймер не найден • ")+label;
            return counters().run("timers","add",{},{{"minutes",minutes>0?minutes:5.},{"name",label},{"start",true}}).value("error").toString();
        }
        if(cmd=="restart"){
            auto result=minutes>0?counters().run("timers","update",id,{{"minutes",minutes}}):counters().run("timers","reset",id);
            if(result.contains("error"))return result.value("error").toString();
            cmd="start";
        }
        return counters().run("timers",cmd,id,{{"delta",minutes==0?1.:minutes}}).value("error").toString();
    }
    if(t=="tts"){
        QString cmd=op.isEmpty()?QStringLiteral("togglePause"):op;
        if(!QStringList{"say","skip","clear","pause","resume","togglePause","volume","enable","disable","toggle","on","off","toggleEnabled"}.contains(cmd))return invalid();
        if(cmd=="say"&&a.value("text").toString().trimmed().isEmpty())return invalid();
        if(!execute)return {};
        auto &runtime=automation();
        auto &player=StudioSpeech::player();
        if(cmd=="pause"||cmd=="resume"){player.paused=cmd=="pause";player.timestamp=0;return {};}
        if(cmd=="say"){
            auto voice=a.value("voice").toString();
            if(voice.isEmpty())voice=runtime.speech.value("defaultVoice").toString();
            for(auto name:player.available)if(StudioSpeech::silero().value(name,"-")==voice||"silero:"+StudioSpeech::silero().value(name,"-")==voice)voice=name;
            if(!runtime.desk.find(voice,true).ok())return QStringLiteral("Голос недоступен • ")+voice;
            return runtime.section("tts","say",{{"text",a.value("text")},{"voiceId",voice}}).value("error").toString();
        }
        if(cmd=="skip"||cmd=="clear"||cmd=="togglePause")return runtime.section("tts",cmd,{}).value("error").toString();
        auto fields=runtime.speech;
        if(cmd=="volume")fields["volume"]=qBound(0,a.value("volume").toVariant().toInt(),100);
        else fields["enabled"]=cmd=="enable"||cmd=="on"?true:cmd=="disable"||cmd=="off"?false:!fields.value("enabled").toBool();
        return runtime.section("tts","save",fields).value("error").toString();
    }
    if(t=="hotkey"){
        const auto name=a.value("hotkey").toString().toUtf8();
        if(name.isEmpty())return invalid();
        if(!execute)return {};
        struct Lookup { QByteArray key;obs_hotkey_id id; } lookup{name,OBS_INVALID_HOTKEY_ID};
        obs_enum_hotkeys([](void *ctx,obs_hotkey_id id,obs_hotkey_t *key){
            auto *target=static_cast<Lookup *>(ctx);
            if(target->key!=obs_hotkey_get_name(key))return true;
            target->id=id;return false;
        },&lookup);
        if(lookup.id==OBS_INVALID_HOTKEY_ID)return QStringLiteral("Горячая клавиша OBS не найдена");
        obs_hotkey_trigger_routed_callback(lookup.id,true);
        obs_hotkey_trigger_routed_callback(lookup.id,false);return {};
    }
    if(QStringList{"chat","marker","moment","clip","shoutout","title","announce","ad","chatMode","clearChat","reward"}.contains(t)){
        const bool local=t=="moment"&&a.value("marker").toString()=="no";
        if((t=="title"||t=="chat"||t=="announce")&&a.value("text").toString().trimmed().isEmpty())return invalid();
        if(t=="chatMode"&&!QStringList{"emote","followers","slow","subs","unique"}.contains(m))return invalid();
        if(t=="ad"&&!QList<int>{30,60,90,120,150,180}.contains(a.value("length").toVariant().toInt()?a.value("length").toVariant().toInt():30))return invalid();
        auto &runtime=automation();
        if(!local&&runtime.account.isEmpty())return QStringLiteral("Подключите Twitch для автоматизации");
        const QMap<QString,QString> scope{{"announce","moderator:manage:announcements"},{"chatMode","moderator:manage:chat_settings"},{"clearChat","moderator:manage:chat_messages"},{"reward","channel:manage:redemptions"},{"ad","channel:edit:commercial"}};
        if(scope.contains(t)&&!runtime.grants.contains(scope.value(t)))return QStringLiteral("Для этой кнопки нужен расширенный доступ Twitch в Пульте");
        if((t=="clip"||t=="marker"||(t=="moment"&&!local))&&!obs_frontend_streaming_active())return QStringLiteral("Нет активного эфира");
        if(t=="moment"&&a.value("replay").toString()=="yes"&&!obs_frontend_replay_buffer_active())return QStringLiteral("Буфер повтора выключен");
        if(!execute)return {};
        if(t=="moment"||t=="clip"){
            StudioMoments::Wish wish;
            wish.note=a.value("text").toString();wish.marker=!local;wish.clip=t=="clip";wish.replay=t=="moment"&&a.value("replay").toString()=="yes";
            if(const int length=a.value("duration").toVariant().toInt();length>0)wish.seconds=length;
            runtime.moments.add(wish,QDateTime::currentMSecsSinceEpoch());
        }else if(t=="shoutout")runtime.recommend(a.value("login").toString().trimmed().remove('@').toLower());
        else{
            a["choice"]=op;
            runtime.call(t=="chat"?"announce":t=="announce"?"notice":t,a);
        }
        return {};
    }
    if(t=="scene"||t=="preview")return run(t=="scene"?"SetCurrentProgramScene":"SetCurrentPreviewScene",{{"sceneName",a.value("scene")}});
    if(t=="transition")return run("TriggerStudioModeTransition");
    if(t=="source"||t=="filter"){
        const bool src=t=="source";
        QJsonObject args{{"sourceName",a.value("source")}};
        if(src)args["sceneName"]=a.value("scene");else args["filterName"]=a.value("filter");
        QString err=run(src?"GetSceneItemId":"GetSourceFilter",args);
        if(!err.isEmpty())return err;
        if(src)args["sceneItemId"]=data.value("sceneItemId");
        const QString flag=src?"sceneItemEnabled":"filterEnabled";
        args[flag]=m=="show"||m=="on"?true:m=="hide"||m=="off"?false:!data.value(flag).toBool();
        return run(src?"SetSceneItemEnabled":"SetSourceFilterEnabled",args);
    }
    QJsonObject args{{"inputName",a.value("input")}};
    if(t=="mute"){
        if(m=="mute"||m=="unmute"){args["inputMuted"]=m=="mute";return run("SetInputMute",args);}
        return run("ToggleInputMute",args);
    }
    if(t=="volume"){args["inputVolumeDb"]=qBound(-100.,a.value("db").toVariant().toDouble(),26.);return run("SetInputVolume",args);}
    if(t=="media"){
        args["mediaAction"]="OBS_WEBSOCKET_MEDIA_INPUT_ACTION_"+a.value("action").toString("RESTART");
        return run("TriggerMediaInputAction",args);
    }
    if(t=="text"||t=="counter"){
        QString value=a.value("text").toString();
        if(t=="counter"){
            QString err=run("GetInputSettings",args);
            if(!err.isEmpty())return err;
            value=data.value("inputSettings").toObject().value("text").toString();
            const auto match=QRegularExpression("-?[0-9]+(?![\\s\\S]*[0-9])").match(value);
            double step=a.value("step").toVariant().toDouble();
            if(match.hasMatch())value.replace(match.capturedStart(),match.capturedLength(),QString::number(step==0?0:match.captured().toDouble()+step));
            else value+=(value.isEmpty()?QString():QStringLiteral(" "))+QString::number(step);
        }
        args["inputSettings"]=QJsonObject{{"text",value}};
        return run("SetInputSettings",args);
    }
    if(t=="record"&&m=="pause")return run("ToggleRecordPause");
    if(t=="stream"||t=="record"){
        if(!m.isEmpty()&&m!="start"&&m!="stop"&&m!="toggle")return QStringLiteral("Неизвестный режим • ")+m;
        return run(QByteArray(m=="start"?"Start":m=="stop"?"Stop":"Toggle")+(t=="stream"?"Stream":"Record"));
    }
    if(t=="music"){
        if(op!="stop"&&op!="resume")return invalid();
        if(!execute)return {};
        return StudioMusicLink::command()?StudioMusicLink::command()(op):QStringLiteral("Раздел музыки ещё не открыт");
    }
    if(t=="replay")return run(m=="toggle"?"ToggleReplayBuffer":"SaveReplayBuffer");
    if(t=="vcam")return run("ToggleVirtualCam");
    return QStringLiteral("Недоступный шаг • ")+t;
}
static void continueSavedSteps(QJsonArray steps,QPointer<QLabel> status){
    if(!status)return;
    while(!steps.isEmpty()){
        const auto step=steps.takeAt(0).toObject();
        if(step.value("type").toString()=="delay"){
            const int ms=qBound(0,step.value("ms").toVariant().toInt(),60000);
            QTimer::singleShot(ms,status.data(),[steps,status](){continueSavedSteps(steps,status);});
            return;
        }
        const auto err=savedStep(step,true);
        if(!err.isEmpty()){
            if(status){status->setProperty("macroBusy",false);status->setText(err);}
            return;
        }
        if(!status)return;
    }
    status->setProperty("macroBusy",false);
    status->setText(QStringLiteral("Выполнено"));
}
static QJsonArray savedRows(){
    QFile file(QCoreApplication::applicationDirPath()+"/../../config/studio-services/panel/data/macros.json");
    QJsonArray rows;
    if(file.open(QIODevice::ReadOnly)){
        const auto doc=QJsonDocument::fromJson(file.readAll());
        rows=doc.isArray()?doc.array():doc.object().value("macros").toArray();
    }
    const auto custom=QJsonDocument::fromJson(automation().prefs.value("deck/overrides").toByteArray()).array();
    for(auto val:custom){
        int index=-1;
        const auto id=val.toObject().value("id").toString();
        if(id.isEmpty())continue;
        for(int i=0;i<rows.size();++i)if(rows.at(i).toObject().value("id")==id){index=i;break;}
        if(val.toObject().value("hidden").toBool()){if(index>=0)rows.removeAt(index);continue;}
        if(index<0)rows.append(val);else rows.replace(index,val);
    }
    // The order chosen in Studio. Buttons that are not in the list keep their place at the end.
    const auto order=automation().prefs.value("deck/order").toStringList();
    if(!order.isEmpty()){
        QList<QPair<int,QJsonValue>> places;
        for(const auto row:rows){const int at=int(order.indexOf(row.toObject().value("id").toString()));places.append({at<0?int(order.size()):at,row});}
        std::stable_sort(places.begin(),places.end(),[](const auto &a,const auto &b){return a.first<b.first;});
        rows={};for(const auto &place:places)rows.append(place.second);
    }
    return rows;
}
// Pages of Stream Panel, then the pages made in Studio. Buttons without a page go to the first one.
static QJsonArray savedPages(const QJsonArray &rows){
    QFile file(QCoreApplication::applicationDirPath()+"/../../config/studio-services/panel/data/macros.json");
    QJsonArray pages;
    if(file.open(QIODevice::ReadOnly))pages=QJsonDocument::fromJson(file.readAll()).object().value("pages").toArray();
    if(pages.isEmpty())pages.append(QJsonObject{{"id","main"},{"name",QStringLiteral("Основные")}});
    QStringList known;for(const auto page:pages)known<<page.toObject().value("id").toString();
    for(const auto row:rows)if(const auto id=row.toObject().value("page").toString();!id.isEmpty()&&!known.contains(id)){known<<id;pages.append(QJsonObject{{"id",id},{"name",id}});}
    return pages;
}
// 1: the button is lit, 0: not, -1: it has nothing to show.
static int macroLit(const QJsonObject &item){
    auto spec=item.value("state").toObject();
    auto type=spec.value("type").toString("auto");
    if(type=="none")return -1;
    if(type.isEmpty()||type=="auto"){
        spec=item.value("actions").toArray().at(0).toObject();
        const auto action=spec.value("type").toString(),op=spec.value("op").toString("togglePause");
        static const QMap<QString,QString> same{{"mute","muted"},{"source","sourceVisible"},{"filter","filterOn"},{"scene","scene"},{"stream","streaming"},{"record","recording"},{"vcam","vcam"}};
        type=same.value(action);
        if(action=="replay"&&spec.value("mode")=="toggle")type="replay";
        if(action=="tts")type=QStringList{"pause","resume","togglePause"}.contains(op)?"ttsPaused":QStringList{"enable","disable","toggle","toggleEnabled"}.contains(op)?"ttsOff":"";
    }
    if(type=="muted"||type=="filterOn"){
        OBSSourceAutoRelease src=obs_get_source_by_name(spec.value(type=="muted"?"input":"source").toString().toUtf8().constData());
        if(!src)return -1;
        if(type=="muted")return obs_source_muted(src);
        OBSSourceAutoRelease filter=obs_source_get_filter_by_name(src,spec.value("filter").toString().toUtf8().constData());
        return filter?int(obs_source_enabled(filter)):-1;
    }
    if(type=="sourceVisible"){
        OBSSourceAutoRelease src=obs_get_source_by_name(spec.value("scene").toString().toUtf8().constData());
        auto *scene=src?obs_scene_from_source(src):nullptr;
        auto *entry=scene?obs_scene_find_source(scene,spec.value("source").toString().toUtf8().constData()):nullptr;
        return entry?int(obs_sceneitem_visible(entry)):-1;
    }
    if(type=="scene"){OBSSourceAutoRelease src=obs_frontend_get_current_scene();return src&&spec.value("scene").toString()==QString::fromUtf8(obs_source_get_name(src));}
    if(type=="streaming")return obs_frontend_streaming_active();
    if(type=="recording")return obs_frontend_recording_active();
    if(type=="replay")return obs_frontend_replay_buffer_active();
    if(type=="vcam")return obs_frontend_virtualcam_active();
    if(type=="ttsPaused")return StudioSpeech::player().paused;
    if(type=="ttsOff")return !automation().speech.value("enabled").toBool();
    return -1;
}
// Ready buttons of Stream Panel. Names of scenes and sources are guessed from the current collection.
// The emergency stop must not wait for another button, a question or an open window.
static bool musicStop(const QString &id){
    for(const auto row:savedRows())if(!id.isEmpty()&&row.toObject().value("id").toString()==id)
        for(const auto step:row.toObject().value("actions").toArray())
            if(step.toObject().value("type")=="music"&&step.toObject().value("op")=="stop"){
                if(StudioMusicLink::command())StudioMusicLink::command()("stop");
                return row.toObject().value("actions").toArray().size()==1;
            }
    return false;
}
static QJsonArray macroTemplates(){
    struct Lists {QStringList sound,texts,all;} lists;
    obs_enum_sources([](void *ctx,obs_source_t *src){
        auto &out=*static_cast<Lists *>(ctx);
        const auto name=QString::fromUtf8(obs_source_get_name(src));
        out.all<<name;
        if(obs_source_get_output_flags(src)&OBS_SOURCE_AUDIO)out.sound<<name;
        if(QByteArray(obs_source_get_unversioned_id(src)).startsWith("text_"))out.texts<<name;
        return true;
    },&lists);
    const auto scenes=Automation::sceneNames();
    auto find=[](const QStringList &list,const QString &pattern){
        const QRegularExpression rx(pattern,QRegularExpression::CaseInsensitiveOption|QRegularExpression::UseUnicodePropertiesOption);
        for(const auto &name:list)if(rx.match(name).hasMatch())return name;
        return list.value(0);
    };
    const auto mic=find(lists.sound,QStringLiteral("mic|микро|aux")),desk=find(lists.sound,QStringLiteral("desktop|рабоч|стол|пк")),cam=find(lists.all,QStringLiteral("cam|веб|камер")),deaths=find(lists.texts,QStringLiteral("смерт|death|сч[её]т"));
    QString now;{OBSSourceAutoRelease src=obs_frontend_get_current_scene();if(src)now=QString::fromUtf8(obs_source_get_name(src));}
    QJsonArray list;
    auto add=[&](const char *icon,const char *name,const char *color,QJsonArray actions,const char *active="",bool ask=false,const char *state="auto"){
        list.append(QJsonObject{{"icon",QString::fromUtf8(icon)},{"name",QString::fromUtf8(name)},{"color",color},{"activeColor",active},{"confirm",ask},{"actions",actions},{"state",QJsonObject{{"type",state}}}});
    };
    auto say=[](const char *text){return QJsonObject{{"type","chat"},{"text",QString::fromUtf8(text)}};};
    auto scene=[&](const QString &pattern){return QJsonObject{{"type","scene"},{"scene",find(scenes,pattern)}};};
    auto sound=[](const QString &input,const char *mode){return QJsonObject{{"type","mute"},{"input",input},{"mode",mode}};};
    const QJsonObject wait{{"type","delay"},{"ms",15000}};
    add("🎙️","Микрофон","#065f46",{sound(mic,"toggle")},"#b91c1c");
    add("⛔","Стоп музыка","#b91c1c",{QJsonObject{{"type","music"},{"op","stop"}}});
    add("🔈","Звук ПК","#155e75",{sound(desk,"toggle")},"#b91c1c");
    add("🎬","Начало стрима","#6d28d9",{scene(QStringLiteral("начал|старт|start|intro|скоро")),QJsonObject{{"type","stream"},{"mode","start"}},wait,say("Стрим начался! Всем привет 👋")},"",true,"streaming");
    add("☕","Перерыв","#b45309",{scene(QStringLiteral("перерыв|break|brb|отош")),sound(mic,"mute"),say("Небольшой перерыв, скоро вернусь!")});
    add("▶️","Вернулся","#15803d",{scene(QStringLiteral("игра|game|основ|main")),sound(mic,"unmute")});
    add("👋","Конец стрима","#374151",{scene(QStringLiteral("конец|end|outro|финал")),say("Спасибо, что были с нами! До встречи 💜"),wait,QJsonObject{{"type","stream"},{"mode","stop"}}},"",true,"none");
    add("📷","Вебка","#0e7490",{QJsonObject{{"type","source"},{"scene",now},{"source",cam},{"mode","toggle"}}});
    add("💀","Смерть +1","#991b1b",{QJsonObject{{"type","counter"},{"input",deaths},{"step",1}}});
    add("↩️","Смерть −1","#57534e",{QJsonObject{{"type","counter"},{"input",deaths},{"step",-1}}});
    add("📍","Момент","#7c3aed",{QJsonObject{{"type","moment"},{"marker","yes"},{"replay","no"}}});
    add("✂️","Клип 30 с","#1e3a8a",{QJsonObject{{"type","clip"},{"duration",30}}});
    add("🔴","Запись","#7f1d1d",{QJsonObject{{"type","record"},{"mode","toggle"}}},"#dc2626");
    add("💾","Сохранить повтор","#334155",{QJsonObject{{"type","replay"},{"mode","save"}}},"",false,"replay");
    add("📢","Реклама 60 с","#854d0e",{QJsonObject{{"type","ad"},{"length","60"}}},"",true);
    return list;
}
static void bindSavedKeys(QLabel *status);
static QString editSteps(QLabel *status,QJsonObject item,bool restore){
    auto &prefs=automation().prefs;
    const bool hide=restore&&!item.value("custom").toBool();
    auto custom=QJsonDocument::fromJson(prefs.value("deck/overrides").toByteArray()).array();
    const auto id=item.value("id").toString(QUuid::createUuid().toString(QUuid::WithoutBraces));
    for(int i=0;i<custom.size();++i)if(custom.at(i).toObject().value("id")==id){custom.removeAt(i);break;}
    if(hide)custom.append(QJsonObject{{"id",id},{"hidden",true}});
    if(!restore){
        QDialog dlg(status);
        dlg.setWindowTitle(QStringLiteral("Кнопка Studio"));
        auto *box=new QVBoxLayout(&dlg);
        auto *name=new QLineEdit(item.value("name").toString(),&dlg);
        name->setPlaceholderText(QStringLiteral("Название кнопки"));name->setMaxLength(60);box->addWidget(name);
        auto *look=new QHBoxLayout;box->addLayout(look);
        auto *icon=new QLineEdit(item.value("icon").toString(),&dlg);icon->setPlaceholderText(QStringLiteral("Значок 🎮"));icon->setMaxLength(8);look->addWidget(icon);
        auto *page=new QComboBox(&dlg);page->setEditable(true);
        for(const auto value:savedPages(savedRows())){page->addItem(value.toObject().value("name").toString(),value.toObject().value("id").toString());if(value.toObject().value("id")==item.value("page"))page->setCurrentIndex(page->count()-1);}
        page->setToolTip(QStringLiteral("Страница пульта. Новое название создаёт страницу"));look->addWidget(page,1);
        QString shade=item.value("color").toString("#2a2a30"),glow=item.value("activeColor").toString();
        auto swatch=[&dlg,look](const QString &text,QString *value){
            auto *btn=new QPushButton(text,&dlg);btn->setAutoDefault(false);look->addWidget(btn);
            auto show=[btn,value](){btn->setStyleSheet(value->isEmpty()?QString():QString("border-bottom:4px solid %1;").arg(*value));};
            show();
            QObject::connect(btn,&QPushButton::clicked,&dlg,[&dlg,value,show](){const auto c=QColorDialog::getColor(QColor(value->isEmpty()?QStringLiteral("#2a2a30"):*value),&dlg);if(c.isValid()){*value=c.name();show();}});
        };
        swatch(QStringLiteral("Цвет"),&shade);swatch(QStringLiteral("Цвет, когда активна"),&glow);
        auto *lamp=new QCheckBox(QStringLiteral("Подсвечивать, когда действие активно"),&dlg);
        lamp->setChecked(item.value("state").toObject().value("type").toString()!="none");box->addWidget(lamp);
        auto *combo=new QLineEdit(item.value("key").toString(),&dlg);
        combo->setPlaceholderText(QStringLiteral("Глобальная клавиша, например Ctrl+Shift+F8"));box->addWidget(combo);
        auto *global=new QCheckBox(QStringLiteral("Работает в других приложениях"),&dlg);
        global->setChecked(item.value("global").toBool());box->addWidget(global);
        auto *ask=new QCheckBox(QStringLiteral("Спрашивать перед выполнением"),&dlg);
        ask->setChecked(item.value("confirm").toBool(true));box->addWidget(ask);
        auto *list=new QListWidget(&dlg);box->addWidget(list);
        auto rows=item.value("actions").toArray();
        auto reload=[&](int row){
            list->clear();
            for(auto val:rows){
                auto step=val.toObject();
                QStringList desc{step.value("type").toString()};
                for(auto it=step.begin();it!=step.end();++it)if(it.key()!="type")desc<<it.value().toVariant().toString();
                list->addItem(desc.join("  •  "));
            }
            list->setCurrentRow(row);
        };
        reload(0);
        auto *line=new QHBoxLayout;box->addLayout(line);
        auto button=[&](QString text,auto fn){
            auto *btn=new QPushButton(text,&dlg);btn->setAutoDefault(false);line->addWidget(btn);
            QObject::connect(btn,&QPushButton::clicked,&dlg,fn);
        };
        auto edit=[&](int row){
            const QStringList commands{"scene","preview","transition","source","mute","volume","filter","text","counter","media","stream","record","replay","vcam","hotkey","delay","moment","clip","timer","goal","tts","chat","marker","title","ad","shoutout","announce","chatMode","clearChat","reward","music"};
            const QStringList labels{QStringLiteral("Сцена"),QStringLiteral("Предпросмотр"),QStringLiteral("Переход"),QStringLiteral("Источник"),QStringLiteral("Микрофон"),QStringLiteral("Громкость"),QStringLiteral("Фильтр"),QStringLiteral("Текст"),QStringLiteral("Счётчик"),QStringLiteral("Медиа"),QStringLiteral("Эфир"),QStringLiteral("Запись"),QStringLiteral("Повтор"),QStringLiteral("Виртуальная камера"),QStringLiteral("Клавиша OBS"),QStringLiteral("Задержка"),QStringLiteral("Момент"),QStringLiteral("Клип"),QStringLiteral("Таймер"),QStringLiteral("Цель"),QStringLiteral("Озвучка"),QStringLiteral("Чат"),QStringLiteral("Маркер"),QStringLiteral("Заголовок"),QStringLiteral("Реклама"),QStringLiteral("Шаут-аут"),QStringLiteral("Объявление"),QStringLiteral("Режим чата"),QStringLiteral("Очистка чата"),QStringLiteral("Награда"),QStringLiteral("Музыка")};
            const QStringList args{"scene","scene","","scene source mode","input mode","input db","source filter mode","input text","input step","input action","mode","mode","mode","","hotkey","ms","text marker replay","text duration","name op minutes","name op step value","op text voice volume","text","text","text","length","login","text color","mode op seconds minutes","","reward op","op"};
            auto step=row<rows.size()?rows.at(row).toObject():QJsonObject{};
            bool accepted=false;
            auto label=QInputDialog::getItem(&dlg,QStringLiteral("Действие"),QStringLiteral("Тип"),labels,qMax(0,int(commands.indexOf(step.value("type").toString()))),false,&accepted);
            if(!accepted)return;
            int idx=int(labels.indexOf(label));
            auto type=commands.at(idx);
            if(step.value("type")!=type)step=QJsonObject{{"type",type}};
            QDialog editor(&dlg);editor.setWindowTitle(label);
            auto *fields=new QFormLayout(&editor);
            const QMap<QString,QString> names{{"scene","Сцена"},{"input","Источник"},{"source","Источник"},{"name","Название"},{"ms","Миллисекунды"},{"db","дБ"},{"filter","Фильтр"},{"text","Текст"},{"duration","Секунд"},{"minutes","Минуты"},{"step","Шаг"},{"value","Значение"},{"mode","Режим"},{"op","Действие"},{"voice","Голос"},{"volume","Громкость"},{"reward","Награда"},{"length","Секунд"},{"login","Канал"},{"action","Команда"},{"hotkey","Клавиша OBS"},{"marker","Маркер"},{"replay","Повтор"},{"seconds","Секунды"},{"color","Цвет"}};
            const QMap<QString,QString> presets{{"source.mode","toggle show hide"},{"mute.mode","toggle mute unmute"},{"filter.mode","toggle on off"},{"media.action","RESTART PLAY PAUSE STOP NEXT PREVIOUS"},{"stream.mode","toggle start stop"},{"record.mode","toggle start stop pause"},{"replay.mode","save toggle"},{"timer.op","start pause restart toggle reset adjust"},{"goal.op","add sub set reset"},{"tts.op","say togglePause pause resume skip clear volume enable disable toggleEnabled"},{"chatMode.mode","slow followers subs emote unique"},{"chatMode.op","toggle on off"},{"reward.op","toggle on off pause unpause togglePause"},{"music.op","stop resume"},{"moment.marker","yes no"},{"moment.replay","no yes"},{"announce.color","primary blue green orange purple"},{"ad.length","30 60 90 120 150 180"}};
            for(auto key:args.at(idx).split(' ',Qt::SkipEmptyParts)){
                auto choices=presets.value(type+"."+key).split(' ',Qt::SkipEmptyParts);
                const bool editable=key=="scene"||key=="source"||key=="input"||key=="voice"||key=="name";
                if(key=="scene"){
                    obs_frontend_source_list scenes{};
                    obs_frontend_get_scenes(&scenes);
                    for(size_t i=0;i<scenes.sources.num;++i)choices<<QString::fromUtf8(obs_source_get_name(scenes.sources.array[i]));
                    obs_frontend_source_list_free(&scenes);
                }else if(key=="source"||key=="input"){
                    obs_enum_sources([](void *ctx,obs_source_t *src){
                        static_cast<QStringList *>(ctx)->append(QString::fromUtf8(obs_source_get_name(src)));return true;
                    },&choices);
                }else if(key=="voice")choices=StudioSpeech::player().available;
                else if(key=="name"){
                    const auto entries=counters().run(type=="goal"?"goals":"timers").value("rows").toArray();
                    for(auto entry:entries)choices<<entry.toObject().value("name").toString();
                }
                if(editable)choices.prepend(QString());
                if(!choices.isEmpty()){
                    auto *picker=new QComboBox(&editor);picker->setEditable(editable);picker->addItems(choices);
                    picker->setCurrentText(step.value(key).toVariant().toString());
                    step[key]=picker->currentText();
                    QObject::connect(picker,&QComboBox::currentTextChanged,&editor,[&step,key](QString value){step[key]=value;});
                    fields->addRow(names.value(key),picker);
                }else{
                    auto *input=new QLineEdit(step.value(key).toVariant().toString(),&editor);
                    QObject::connect(input,&QLineEdit::textChanged,&editor,[&step,key](QString value){step[key]=value;});
                    fields->addRow(names.value(key),input);
                }
            }
            auto *accept=new QPushButton(QStringLiteral("Применить"),&editor);
            fields->addRow(accept);QObject::connect(accept,&QPushButton::clicked,&editor,&QDialog::accept);
            if(editor.exec()!=QDialog::Accepted)return;
            if(row<rows.size())rows.replace(row,step);else rows.append(step);
            reload(row);
        };
        button(QStringLiteral("Добавить"),[&](){if(rows.size()<40)edit(int(rows.size()));});
        button(QStringLiteral("Изменить"),[&](){if(list->currentRow()>=0)edit(list->currentRow());});
        button(QStringLiteral("Убрать"),[&](){int i=list->currentRow();if(i>=0){rows.removeAt(i);reload(qMin(i,int(rows.size())-1));}});
        auto move=[&](int delta){int i=list->currentRow();if(i<0||i+delta<0||i+delta>=rows.size())return;auto val=rows.takeAt(i);rows.insert(i+delta,val);reload(i+delta);};
        button("↑",[&](){move(-1);});button("↓",[&](){move(1);});
        auto *save=new QPushButton(QStringLiteral("Сохранить в Studio"),&dlg);box->addWidget(save);
        QObject::connect(save,&QPushButton::clicked,&dlg,[&](){
            if(rows.isEmpty()||name->text().trimmed().isEmpty()){
                QMessageBox::information(&dlg,"Studio",QStringLiteral("Введите название и добавьте действие"));return;
            }
            dlg.accept();
        });
        dlg.resize(580,450);
        if(dlg.exec()!=QDialog::Accepted)return QStringLiteral("Отменено");
        item["id"]=id;item["name"]=name->text().trimmed();item["actions"]=rows;item["confirm"]=ask->isChecked();item["global"]=global->isChecked();item["key"]=combo->text().trimmed();item["custom"]=true;
        item["icon"]=icon->text().trimmed();item["color"]=shade;item["activeColor"]=glow;
        const auto typed=page->currentText().trimmed();const int known=page->findText(typed);
        item["page"]=known>=0?page->itemData(known).toString():typed;
        if(!lamp->isChecked())item["state"]=QJsonObject{{"type","none"}};
        else if(item.value("state").toObject().value("type")=="none")item["state"]=QJsonObject{{"type","auto"}};
        custom.append(item);
    }
    prefs.setValue("deck/overrides",QJsonDocument(custom).toJson(QJsonDocument::Compact));prefs.sync();
    if(prefs.status()!=QSettings::NoError)return QStringLiteral("Не удалось сохранить кнопку");
    bindSavedKeys(automation().hint?automation().hint.data():status);
    return {};
}
// Copy, order and backup of the buttons. The file has the same format as in Stream Panel.
static QJsonObject deckFile(const QJsonArray &rows){
    return {{"app","stream-panel"},{"version",1},{"exportedAt",QDateTime::currentDateTimeUtc().toString(Qt::ISODate)},{"pages",savedPages(rows)},{"macros",rows}};
}
static bool storeDeck(const QJsonArray &custom,QLabel *status){
    auto &prefs=automation().prefs;
    prefs.setValue("deck/overrides",QJsonDocument(custom).toJson(QJsonDocument::Compact));prefs.sync();
    bindSavedKeys(automation().hint?automation().hint.data():status);
    return prefs.status()==QSettings::NoError;
}
static QString loadDeck(const QByteArray &bytes,bool replace,QLabel *status,int &count){
    const auto file=QJsonDocument::fromJson(bytes).object();
    const auto incoming=file.value("macros").toArray();
    if(incoming.isEmpty()||incoming.size()>500)return QStringLiteral("В файле нет кнопок Stream Panel или Studio");
    QHash<QString,QString> pages;
    for(const auto page:file.value("pages").toArray())pages[page.toObject().value("id").toString()]=page.toObject().value("name").toString().trimmed().left(40);
    const auto present=savedRows(),known=savedPages(present);
    auto custom=QJsonDocument::fromJson(automation().prefs.value("deck/overrides").toByteArray()).array();
    if(replace){
        // Old buttons are hidden, so "Вернуть удалённые" can still bring back the ones of Stream Panel.
        QJsonArray hidden;
        for(const auto row:present)hidden.append(QJsonObject{{"id",row.toObject().value("id")},{"hidden",true}});
        for(const auto row:custom)if(row.toObject().value("hidden").toBool())hidden.append(row);
        custom=hidden;
    }
    count=0;
    for(const auto value:incoming){
        auto row=value.toObject();
        if(!row.value("actions").isArray()||row.value("name").toString().trimmed().isEmpty())continue;
        const auto page=row.value("page").toString(),name=pages.value(page,page);
        row["page"]=name;
        for(const auto old:known)if(old.toObject().value("name")==name||old.toObject().value("id")==page)row["page"]=old.toObject().value("id");
        row["id"]=QUuid::createUuid().toString(QUuid::WithoutBraces);row["custom"]=true;
        if(!replace)row.remove("key");     // the same keys already belong to the present buttons
        custom.append(row);++count;
    }
    if(!count)return QStringLiteral("В файле нет кнопок Stream Panel или Studio");
    return storeDeck(custom,status)?QString():QStringLiteral("Не удалось сохранить кнопки");
}
static QJsonObject savedDeck(QString op,QString id,QLabel *status,const QJsonObject &fields={}){
    auto fail=[](QString err){return QJsonObject{{"error",err}};};
    auto rows=savedRows();
    if(op=="restoreHidden"){
        auto &prefs=automation().prefs;QJsonArray kept;
        for(const auto value:QJsonDocument::fromJson(prefs.value("deck/overrides").toByteArray()).array())if(!value.toObject().value("hidden").toBool())kept.append(value);
        prefs.setValue("deck/overrides",QJsonDocument(kept).toJson(QJsonDocument::Compact));bindSavedKeys(automation().hint?automation().hint.data():status);
        rows=savedRows();
    }
    if(op=="edit"||op=="remove"||op=="new"){
        if(id.isEmpty()&&op!="new")id=fields.value("pick").toString();
        if(id.isEmpty()&&op=="remove")return fail(QStringLiteral("Выберите кнопку"));
        QJsonObject item;
        if(const auto sample=fields.value("sample").toString();op=="new"&&!sample.isEmpty())item=macroTemplates().at(sample.toInt()).toObject();
        for(auto row:rows)if(!id.isEmpty()&&row.toObject().value("id").toString()==id)item=row.toObject();
        auto problem=editSteps(status,item,op=="remove");
        if(!problem.isEmpty())return fail(problem);
        rows=savedRows();
    }
    QString notice=QStringLiteral("Кнопки Stream Panel • локально");
    if(op=="deckCopy"||op=="deckBack"||op=="deckNext"){
        id=fields.value("pick").toString();
        int index=-1;
        for(int i=0;i<rows.size();++i)if(!id.isEmpty()&&rows.at(i).toObject().value("id")==id)index=i;
        if(index<0)return fail(QStringLiteral("Выберите кнопку"));
        auto item=rows.at(index).toObject();
        if(op=="deckCopy"){
            item["id"]=QUuid::createUuid().toString(QUuid::WithoutBraces);item["custom"]=true;item.remove("key");
            item["name"]=(item.value("name").toString()+QStringLiteral(" (копия)")).left(60);
            auto custom=QJsonDocument::fromJson(automation().prefs.value("deck/overrides").toByteArray()).array();
            custom.append(item);
            if(!storeDeck(custom,status))return fail(QStringLiteral("Не удалось сохранить кнопку"));
            rows.insert(index+1,item);
        }else{
            const int step=op=="deckBack"?-1:1;
            int next=index+step;
            while(next>=0&&next<rows.size()&&rows.at(next).toObject().value("page")!=item.value("page"))next+=step;
            if(next>=0&&next<rows.size()){const auto other=rows.at(next);rows.replace(next,item);rows.replace(index,other);}
        }
        QStringList order;for(const auto row:rows)order<<row.toObject().value("id").toString();
        automation().prefs.setValue("deck/order",order);rows=savedRows();
    }
    if(op=="deckMove"){
        // The button takes the place of the one it was dropped on, and its page as well.
        const auto place=fields.value("place").toString();
        int from=-1,to=-1;
        for(int i=0;i<rows.size();++i){const auto key=rows.at(i).toObject().value("id").toString();if(key==id)from=i;if(key==place)to=i;}
        if(id.isEmpty()||place.isEmpty()||from<0||to<0)return fail(QStringLiteral("Кнопка не найдена. Обновите страницу"));
        auto item=rows.at(from).toObject();
        const auto page=rows.at(to).toObject().value("page");
        if(item.value("page")!=page){
            item["page"]=page;
            auto custom=QJsonDocument::fromJson(automation().prefs.value("deck/overrides").toByteArray()).array();
            for(int i=int(custom.size())-1;i>=0;--i)if(custom.at(i).toObject().value("id")==id)custom.removeAt(i);
            custom.append(item);
            if(!storeDeck(custom,status))return fail(QStringLiteral("Не удалось сохранить кнопку"));
        }
        rows.removeAt(from);rows.insert(to,item);
        QStringList order;for(const auto row:rows)order<<row.toObject().value("id").toString();
        automation().prefs.setValue("deck/order",order);rows=savedRows();
    }
    if(op=="deckExport"){
        const auto path=QFileDialog::getSaveFileName(status,QStringLiteral("Сохранить кнопки"),QDir::homePath()+"/studio-buttons.json","JSON (*.json)");
        if(path.isEmpty())return fail(QStringLiteral("Отменено"));
        QSaveFile out(path);
        const bool saved=out.open(QIODevice::WriteOnly)&&out.write(QJsonDocument(deckFile(rows)).toJson())>=0&&out.commit();
        if(!saved)return fail(QStringLiteral("Не удалось сохранить файл"));
        notice=QStringLiteral("Кнопок сохранено: %1").arg(rows.size());
    }
    if(op=="deckImport"){
        const auto path=QFileDialog::getOpenFileName(status,QStringLiteral("Загрузить кнопки"),QDir::homePath(),"JSON (*.json)");
        if(path.isEmpty())return fail(QStringLiteral("Отменено"));
        QFile in(path);
        if(!in.open(QIODevice::ReadOnly)||in.size()>8*1024*1024)return fail(QStringLiteral("Не удалось прочитать файл"));
        QMessageBox ask(QMessageBox::Question,QStringLiteral("Кнопки"),QStringLiteral("Добавить кнопки из файла к вашим или заменить ими все?"),QMessageBox::NoButton,status);
        auto *more=ask.addButton(QStringLiteral("Добавить"),QMessageBox::AcceptRole);
        auto *all=ask.addButton(QStringLiteral("Заменить все"),QMessageBox::DestructiveRole);
        ask.addButton(QStringLiteral("Отмена"),QMessageBox::RejectRole);
        ask.exec();
        if(ask.clickedButton()!=more&&ask.clickedButton()!=all)return fail(QStringLiteral("Отменено"));
        int count=0;
        if(const auto problem=loadDeck(in.readAll(),ask.clickedButton()==all,status,count);!problem.isEmpty())return fail(problem);
        rows=savedRows();notice=QStringLiteral("Кнопок загружено: %1").arg(count);
    }
    if(op=="run"&&!musicStop(id)){
        QJsonArray steps;
        bool confirmRun=false;
        for(auto row:rows)if(!id.isEmpty()&&row.toObject().value("id").toString()==id){steps=row.toObject().value("actions").toArray();confirmRun=row.toObject().value("confirm").toBool();break;}
        if(steps.isEmpty()||steps.size()>100)return fail(QStringLiteral("Проверьте список действий кнопки"));
        for(auto step:steps){
            auto err=savedStep(step.toObject(),false);
            if(!err.isEmpty())return fail(err+QStringLiteral(" • кнопка не запущена"));
        }
        if(status->property("macroBusy").toBool())return fail(QStringLiteral("Дождитесь завершения кнопки"));
        if(confirmRun&&QMessageBox::question(status,QStringLiteral("Пульт"),QStringLiteral("Выполнить действия сохранённой кнопки?"),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)
            return fail(QStringLiteral("Отменено"));
        status->setProperty("macroBusy",true);
        notice=QStringLiteral("Выполняется…");
        status->setText(notice);
        continueSavedSteps(steps,status);
        notice=status->text();
    }
    const auto pages=savedPages(rows);
    QStringList ids,samples;
    for(const auto page:pages)ids<<page.toObject().value("id").toString();
    for(int i=0;i<rows.size();++i)if(auto row=rows.at(i).toObject();!ids.contains(row.value("page").toString())){row["page"]=ids.first();rows.replace(i,row);}
    for(const auto sample:macroTemplates())samples<<sample.toObject().value("icon").toString()+" "+sample.toObject().value("name").toString();
    return {{"state",QJsonObject{{"macros",rows},{"pages",pages},{"templates",QJsonArray::fromStringList(samples)},{"native",true}}},{"notice",notice}};
}
}

namespace StudioEngine {
static void bindSavedKeys(QLabel *status){
    keys().clear(0x4400,0x4800);
    const auto rows=savedRows();
    int number=0x4400;
    QStringList conflicts;
    for(const auto item:rows){
        const auto row=item.toObject();
        const auto id=row.value("id").toString(),combo=row.value("key").toString();
        if(id.isEmpty()||combo.isEmpty()||!row.value("global").toBool())continue;
        if(number>=0x4800||!keys().bind(number++,combo,[id,hint=QPointer<QLabel>(status)](){
            if(!hint)return;
            auto reply=savedDeck("run",id,hint.data());
            if(reply.contains("error")&&hint)hint->setText(reply.value("error").toString());
        }))conflicts.append(combo);
    }
    if(!conflicts.isEmpty())status->setText(QStringLiteral("Не удалось назначить • ")+conflicts.join(", "));
}
}
