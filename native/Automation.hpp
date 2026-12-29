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
    QHash<QString,QString> selected;
    QHash<QString,qint64> spoken;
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
    void meter(bool enabled){
        auto name=clips.value("micName").toString().trimmed();
        auto *src=enabled&&clips.value("useMic").toBool()&&!name.isEmpty()?obs_get_source_by_name(name.toUtf8().constData()):nullptr;
        if(src==meterSource){if(src)obs_source_release(src);return;}
        if(meterSource){obs_source_remove_audio_capture_callback(meterSource,listen,this);obs_source_release(meterSource);}
        meterSource=src;micLevels=QJsonArray{};micPeak.store(0);
        if(src)obs_source_add_audio_capture_callback(src,listen,this);
    }
    ~Automation() override {meter(false);}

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
    void report(QString text){
        note=text;
        if(hint)hint->setText((account.isEmpty()?QString():account+" • ")+text);
    }
    void call(QString op,QJsonObject args={}){
        if(api.state()!=QProcess::Running||account.isEmpty()){report(QStringLiteral("Подключите Twitch для автоматизации"));return;}
        args["op"]=op;args["created"]=QDateTime::currentSecsSinceEpoch();
        api.write(QJsonDocument(args).toJson(QJsonDocument::Compact)+'\n');
    }
    void start(bool login){
        if(api.state()!=QProcess::NotRunning)return;
        if(!login&&!QFile::exists(root+"config/twitch-broadcast/automation.bin"))return;
        if(auth)auth->setText(QStringLiteral("Отключить автоматизацию Twitch"));
        report(QStringLiteral("Подключение Twitch…"));
        api.start(root+"services/voice/python.exe",QStringList{"-I",root+"services/automation.py",login?(prefs.value("deck/extended",false).toBool()?"extended":"login"):"resume"});
    }
    void clip(int duration=0){
        if(!obs_frontend_streaming_active())return;
        call("clip",{{"duration",qBound(5,duration?duration:clips.value("clipDuration").toInt(30),60)}});
    }
    void message(const QJsonObject &m){
        const auto text=m.value("chat").toString().trimmed(),user=m.value("user").toString();
        if(text.isEmpty()||user.isEmpty()||user.endsWith("bot"))return;
        ++messages;
        if(live&&clips.value("enabled").toBool()){
            static const QMap<QString,QRegularExpression> patterns{
                {"funny",QRegularExpression(QStringLiteral("ахах|хаха|лол|kekw|lmao|😂|🤣"))},
                {"epic",QRegularExpression(QStringLiteral("офигеть|вау|имба|pogchamp|🔥"))},
                {"scary",QRegularExpression(QStringLiteral("страшно|испуг|скример|😱"))},
                {"sad",QRegularExpression(QStringLiteral("грустно|плачу|😭"))}};
            for(auto it=patterns.begin();it!=patterns.end();++it)
                if(it.value().match(text.toLower()).hasMatch())responses[it.key()][user]=QDateTime::currentSecsSinceEpoch();
        }
        if(text.contains(QStringLiteral("клип"),Qt::CaseInsensitive)||text.contains("clip",Qt::CaseInsensitive))clipTimes.insert(user,QDateTime::currentSecsSinceEpoch());
        const auto cmd=shout.value("command").toString();
        if(m.value("mod").toBool()&&!cmd.isEmpty()&&text.startsWith(cmd+" ")){
            recommend(text.mid(cmd.size()+1).trimmed().remove('@').toLower());return;
        }
        if(!speech.value("enabled").toBool())return;
        const auto prefix=speech.value("prefix").toString(),voiceCmd=speech.value("voiceCommand").toString();
        auto &player=StudioSpeech::player();
        if(!voiceCmd.isEmpty()&&text.startsWith(voiceCmd+" ")){
            auto voice=text.mid(voiceCmd.size()+1).trimmed();
            for(const auto &name:player.available)
                if(!name.compare(voice,Qt::CaseInsensitive)||!StudioSpeech::silero().value(name,"-").compare(voice,Qt::CaseInsensitive))
                    {selected[user]=name;break;}
            return;
        }
        if(prefix.isEmpty()||!text.startsWith(prefix)||player.output().isEmpty())return;
        const auto now=QDateTime::currentSecsSinceEpoch();
        if(now-spoken.value(user)<qBound(0,speech.value("userCooldown").toInt(5),600))return;
        const QString phrase=text.mid(prefix.size()).trimmed();
        if(phrase.isEmpty()||phrase.size()>qBound(1,speech.value("messageLimit").toInt(300),400))return;
        for(QString blocked:speech.value("excludedUsers").toString().split(',',Qt::SkipEmptyParts))
            if(blocked.trimmed().remove('@').compare(user,Qt::CaseInsensitive)==0)return;
        spoken[user]=now;
        player.enqueue(phrase,selected.value(user,speech.value("defaultVoice").toString()));
    }
    void recommend(QString login){
        if(QRegularExpression("^[a-z0-9_]{1,25}$").match(login).hasMatch())call("shout",{{"login",login},{"tag",login}});
    }
    void handle(QJsonObject m){
        if(m.contains("code")){
            report(QStringLiteral("Код Twitch • ")+m.value("code").toString());
            QDesktopServices::openUrl(QUrl("https://www.twitch.tv/activate"));return;
        }
        if(m.contains("connected")){
            grants=m.value("grants").toArray();account=m.value("connected").toString();nextTotals=0;report(QStringLiteral("Twitch подключён"));return;
        }
        if(m.contains("disconnected")){account.clear();applied.clear();waiting.clear();report(QStringLiteral("Переподключение Twitch…"));return;}
        if(m.contains("error")){report(QStringLiteral("Ошибка входа Twitch. Повторите подключение."));return;}
        if(m.contains("kind")){
            counters().run("goals","event",{},m);
            if(m.value("kind")=="gift"||m.value("kind")=="cheer")eventScore=qMax(eventScore,qMin(70,m.value("amount").toInt()));
        }
        if(m.contains("totals"))counters().run("goals","totals",{},m.value("totals").toObject());
        if(m.contains("raid")){
            eventScore=70;
            if(shout.value("autoRaid").toBool())recommend(m.value("raid").toString());
        }
        if(m.contains("chat"))message(m);
        const auto done=m.value("done").toString(),tag=m.value("tag").toString();
        if(done=="category"){
            waiting.clear();applied=tag;
            if(category.value("announce").toBool())call("announce",{{"text",category.value("announceText").toString().replace("{game}",gameTitle)}});
        }
        if(done=="shout"&&shout.value("announce").toBool())call("announce",{{"text",shout.value("text").toString().replace("{login}",tag)}});
        if(!done.isEmpty())report(QStringLiteral("Выполнено • ")+done);
        if(m.contains("failed")){
            if(m.value("failed")=="category"){waiting.clear();retry=QDateTime::currentSecsSinceEpoch()+60;}
            report(QStringLiteral("Ошибка Twitch • ")+m.value("failed").toString()+" "+QString::number(m.value("status").toInt()));
        }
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
    void detect(bool check=false){
        if(!check&&!category.value("enabled").toBool())return;
        OBSSourceAutoRelease current=obs_frontend_get_current_scene();
        if(!current)return;
        auto *scene=obs_scene_from_source(current);
        Snapshot snap;snap.walk(scene);
        if(!scene||!snap.valid)return;
        QString invalidRule;
        auto rules=sceneRules(category.value("sceneRules").toString(),invalidRule);
        QJsonArray ignored{"obs64.exe","chrome.exe","firefox.exe","msedge.exe","explorer.exe","discord.exe","vtube studio.exe","steam.exe","telegram.exe"};
        for(auto exe:category.value("ignoreApps").toString().split(',',Qt::SkipEmptyParts))ignored.append(exe.trimmed().toLower());
        auto match=categoryFor(QString::fromUtf8(obs_source_get_name(current)),snap.sources,{{"ignore",ignored},{"scenes",rules}});
        auto boundId=match.value("sceneCategory").toObject().value("id").toString();
        auto exe=match.value("exe").toString();
        const bool desktop=match.value("desktop").toBool();
        const auto now=QDateTime::currentSecsSinceEpoch();
        if(detected!=exe){detected=exe;since=now;retry=0;}
        gameTitle=desktop?QStringLiteral("Общение"):match.value("title").toString().section(" - ",0,0).trimmed();
        if(gameTitle.isEmpty())gameTitle=exe.section('.',0,0);
        if(check||!waiting.isEmpty()||applied==exe||now<retry||account.isEmpty()||
           (category.value("onlyLive").toBool()&&!obs_frontend_streaming_active())||
           now-since<category.value(desktop?"desktopSeconds":"gameSeconds").toInt())return;
        waiting=exe;
        call("category",{{"title",gameTitle},{"game",desktop?QStringLiteral("509658"):!boundId.isEmpty()?boundId:category.value("gameId").toString()},{"tag",exe}});
    }
    void step(){
        meter(!account.isEmpty()&&clips.value("enabled").toBool()&&obs_frontend_streaming_active());
        if(account.isEmpty())return;
        const auto now=QDateTime::currentMSecsSinceEpoch();
        if(now>=nextTotals){nextTotals=now+120000;call("totals");}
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
        pending=result.value("pending").toObject();
        if(result.contains("fire")&&live){
            ++count;lastFire=now;
            if(clips.value("clip").toBool())clip();
            if(clips.value("marker").toBool())call("marker");
            if(clips.value("replay").toBool()&&obs_frontend_replay_buffer_active())obs_frontend_replay_buffer_save();
        }
    }
    explicit Automation(QObject *parent):QObject(parent){
        auto &player=StudioSpeech::player();
        player.windowsVoices=StudioSpeech::voices();player.refresh();
        speech=read("tts",{{"enabled",false},{"volume",80},{"prefix","!!!"},{"voiceCommand","!voice"},{"maxDuration",20},{"userCooldown",5},{"messageLimit",300},{"excludedUsers",""},{"defaultVoice",player.available.value(0)}});
        clips=read("clips",{{"enabled",false},{"clip",true},{"marker",false},{"replay",false},{"clipDuration",30},{"sensitivity",5},{"hype",true},{"event",true},{"loud",true},{"epic",true},{"funny",true},{"scary",false},{"sad",false},{"useMic",false},{"micName",""},{"cooldown",90},{"maxPerStream",10},
            {"kinds",QJsonObject{{"hype",true},{"event",true},{"loud",true},{"epic",true},{"funny",true}}}});
        shout=read("shout",{{"command","!so"},{"autoRaid",false},{"announce",false},{"text",QStringLiteral("Загляните к https://twitch.tv/{login}")}});
        category=read("category",{{"enabled",false},{"onlyLive",true},{"gameSeconds",0},{"desktopSeconds",15},{"gameId",""},{"sceneRules",""},{"ignoreApps",""},{"announce",false},{"announceText",QStringLiteral("Категория • {game}")}});
        player.volume=speech.value("volume").toInt();player.limit=speech.value("maxDuration").toInt();
        connect(qApp,&QCoreApplication::aboutToQuit,this,[this](){tick.stop();meter(false);});
        connect(&tick,&QTimer::timeout,this,[this](){step();});tick.start(1000);
        connect(&api,&QProcess::readyReadStandardOutput,this,[this](){while(api.canReadLine())handle(QJsonDocument::fromJson(api.readLine()).object());});
        connect(&api,&QProcess::finished,this,[this](int code,QProcess::ExitStatus){
            account.clear();waiting.clear();applied.clear();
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
    QJsonObject section(QString key,QString op,QJsonObject fields){
        auto &player=StudioSpeech::player();
        if(key=="tts"&&op.isEmpty()){
            player.refresh();
            if(!player.available.contains(speech.value("defaultVoice").toString()))speech["defaultVoice"]=player.available.value(0);
        }
        auto &cfg=key=="tts"?speech:key=="category"?category:key=="clips"?clips:shout;
        auto error=[](QString message){return QJsonObject{{"error",message}};};
        if(op=="save"){
            if(key=="tts"&&fields.value("prefix").toString().trimmed().isEmpty())return error(QStringLiteral("Укажите префикс озвучки"));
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
            player.volume=speech.value("volume").toInt();player.limit=speech.value("maxDuration").toInt();
        }
        if(op=="send"){if(account.isEmpty())return error(QStringLiteral("Подключите Twitch"));recommend(fields.value("login").toString());}
        if(op=="check")detect(true);
        if(op=="undo"){applied=detected;call("undo");}
        if(op=="togglePause"){player.paused=!player.paused;player.timestamp=0;}
        if(op=="skip"||op=="clear")player.stop(op=="clear");
        if(op=="say"){
            if(player.output().isEmpty())return error(QStringLiteral("Сначала добавьте KR4V3R TTS на активную сцену"));
            player.enqueue(fields.value("text").toString(),fields.value("voiceId").toString());
        }
        return {{"state",QJsonObject{{"settings",cfg},{"title",gameTitle},{"native",true},{"queue",int(player.queue.size())},
            {"players",player.output().isEmpty()?0:1},{"paused",player.paused},{"voices",QJsonArray::fromStringList(player.available)}}},
            {"notice",key=="tts"&&!player.error.isEmpty()?player.error:note.isEmpty()?QStringLiteral("Локально • Studio"):note}};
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
            if(!player.available.contains(voice))return QStringLiteral("Голос недоступен • ")+voice;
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
            if(!local)runtime.call("marker",{{"text",a.value("text")}});
            if(t=="clip")runtime.clip(a.value("duration").toVariant().toInt());
            if(t=="moment"&&a.value("replay").toString()=="yes")obs_frontend_replay_buffer_save();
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
static QJsonObject savedDeck(QString op,QString id,QLabel *status){
    QFile file(QCoreApplication::applicationDirPath()+"/../../config/studio-services/panel/data/macros.json");
    auto fail=[](QString err){return QJsonObject{{"error",err}};};
    if(!file.open(QIODevice::ReadOnly))return fail(QStringLiteral("Сохранённых кнопок Stream Panel нет. Создайте кнопку в Пульте."));
    const auto doc=QJsonDocument::fromJson(file.readAll());
    const auto rows=doc.isArray()?doc.array():doc.object().value("macros").toArray();
    QString notice=QStringLiteral("Кнопки Stream Panel • локально");
    if(op=="run"){
        QJsonArray steps;
        for(auto row:rows)if(!id.isEmpty()&&row.toObject().value("id").toString()==id){steps=row.toObject().value("actions").toArray();break;}
        if(steps.isEmpty()||steps.size()>100)return fail(QStringLiteral("Проверьте список действий кнопки"));
        for(auto step:steps){
            auto err=savedStep(step.toObject(),false);
            if(!err.isEmpty())return fail(err+QStringLiteral(" • кнопка не запущена"));
        }
        if(status->property("macroBusy").toBool())return fail(QStringLiteral("Дождитесь завершения кнопки"));
        status->setProperty("macroBusy",true);
        notice=QStringLiteral("Выполняется…");
        status->setText(notice);
        continueSavedSteps(steps,status);
        notice=status->text();
    }
    return {{"state",QJsonObject{{"macros",rows}}},{"notice",notice}};
}
}

namespace StudioEngine {
static void bindSavedKeys(QLabel *status){
    keys().clear(0x4400,0x4800);
    QFile file(QCoreApplication::applicationDirPath()+"/../../config/studio-services/panel/data/macros.json");
    if(!file.open(QIODevice::ReadOnly))return;
    const auto doc=QJsonDocument::fromJson(file.readAll());
    const auto rows=doc.isArray()?doc.array():doc.object().value("macros").toArray();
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
