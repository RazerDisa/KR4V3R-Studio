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
    QJsonArray history;
    QHash<QString,qint64> clipTimes;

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
        api.start(root+"services/voice/python.exe",QStringList{"-I",root+"services/automation.py",login?"login":"resume"});
    }
    void clip(){
        if(!obs_frontend_streaming_active())return;
        call("clip");
    }
    void message(const QJsonObject &m){
        const auto text=m.value("chat").toString().trimmed(),user=m.value("user").toString();
        if(text.isEmpty()||user.isEmpty()||user.endsWith("bot"))return;
        ++messages;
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
            account=m.value("connected").toString();nextTotals=0;report(QStringLiteral("Twitch подключён"));return;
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
    void detect(bool check=false){
        if(!check&&!category.value("enabled").toBool())return;
        OBSSourceAutoRelease current=obs_frontend_get_current_scene();
        if(!current)return;
        auto *scene=obs_scene_from_source(current);
        Snapshot snap;snap.walk(scene);
        if(!scene||!snap.valid)return;
        auto match=categoryFor(QString::fromUtf8(obs_source_get_name(current)),snap.sources,
            {{"ignore",QJsonArray{"obs64.exe","chrome.exe","firefox.exe","msedge.exe","explorer.exe","discord.exe","vtube studio.exe","steam.exe","telegram.exe"}}});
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
        call("category",{{"title",gameTitle},{"game",desktop?QStringLiteral("509658"):category.value("gameId").toString()},{"tag",exe}});
    }
    void step(){
        if(account.isEmpty())return;
        const auto now=QDateTime::currentMSecsSinceEpoch();
        if(now>=nextTotals){nextTotals=now+120000;call("totals");}
        detect();
        const bool active=obs_frontend_streaming_active();
        if(active!=live){live=active;count=0;lastFire=0;pending=QJsonObject{};history=QJsonArray{};messages=0;clipTimes.clear();}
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
        clips=read("clips",{{"enabled",false},{"clip",true},{"marker",false},{"replay",false},{"sensitivity",5},{"cooldown",90},{"maxPerStream",10},
            {"kinds",QJsonObject{{"hype",true},{"event",true},{"loud",true},{"epic",true},{"funny",true}}}});
        shout=read("shout",{{"command","!so"},{"autoRaid",false},{"announce",false},{"text",QStringLiteral("Загляните к https://twitch.tv/{login}")}});
        category=read("category",{{"enabled",false},{"onlyLive",true},{"gameSeconds",0},{"desktopSeconds",15},{"gameId",""},{"announce",false},{"announceText",QStringLiteral("Категория • {game}")}});
        player.volume=speech.value("volume").toInt();player.limit=speech.value("maxDuration").toInt();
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
