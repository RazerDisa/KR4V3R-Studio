// Stream moments and "clip that" requests. Same file as Stream Panel (data/moments.json).
// A clip ends at the moment of the request: it is cut from the running VOD, not from what comes next.
namespace StudioMoments {
// "клип 15 секунд", "последние сорок пять", "клип на минуту", "полминуты". Zero when no length was named.
static int spokenSeconds(QString text){
    static const QHash<QString,int> tens{{"двадцать",20},{"тридцать",30},{"сорок",40},{"пятьдесят",50},{"шестьдесят",60}},
        teens{{"десять",10},{"одиннадцать",11},{"двенадцать",12},{"тринадцать",13},{"четырнадцать",14},{"пятнадцать",15},{"шестнадцать",16},{"семнадцать",17},{"восемнадцать",18},{"девятнадцать",19}},
        units{{"один",1},{"одну",1},{"одна",1},{"два",2},{"две",2},{"три",3},{"четыре",4},{"пять",5},{"шесть",6},{"семь",7},{"восемь",8},{"девять",9}};
    text=text.toLower().replace(QChar(0x451),QChar(0x435)).replace(QRegularExpression("[,.!?]")," ").simplified();
    if(text.isEmpty())return 0;
    const auto words=text.split(' ');
    QStringList out;
    for(int i=0;i<words.size();++i){
        const auto word=words.at(i),next=words.value(i+1);
        if(tens.contains(word)){
            if(units.contains(next)){out<<QString::number(tens[word]+units[next]);++i;}else out<<QString::number(tens[word]);
        }else if(teens.contains(word))out<<QString::number(teens[word]);
        else if(units.contains(word)&&(next.startsWith(QStringLiteral("сек"))||next==QStringLiteral("с")))out<<QString::number(units[word]);
        else out<<word;
    }
    text=out.join(' ');
    auto pick=[](double value){return value>0?int(qBound(5.,std::round(value),60.)):0;};
    auto find=[&](const QString &pattern){return QRegularExpression(pattern,QRegularExpression::UseUnicodePropertiesOption).match(text);};
    if(find(QStringLiteral("пол\\s*-?\\s*минут")).hasMatch())return pick(30);
    if(const auto m=find(QStringLiteral("(\\d+)\\s*(?:сек\\S*|с(?=\\s|$)|seconds?\\b|secs?\\b|s\\b)"));m.hasMatch())return pick(m.captured(1).toDouble());
    if(const auto m=find(QStringLiteral("(\\d+)\\s*минут"));m.hasMatch())return pick(m.captured(1).toDouble()*60);
    if(find(QStringLiteral("(?:^|\\s)минут[уаы]?(?!\\s+назад)(?:\\s|$)|(?:^|\\s)minute\\b")).hasMatch())return pick(60);
    if(const auto m=find(QStringLiteral("последни[еих]\\s+(\\d+)"));m.hasMatch())return pick(m.captured(1).toDouble());
    if(const auto m=find(QStringLiteral("(?:клип\\S*|clip\\S*)\\s+(?:на\\s+|в\\s+)?(\\d+)(?=\\s|$)"));m.hasMatch())return pick(m.captured(1).toDouble());
    return 0;
}
// Reactions of Stream Panel: whole words, long laughs and screams, plus the words of the channel ("words_funny" and so on).
static QStringList reactions(const QString &message,const QJsonObject &own={}){
    struct Rule {QSet<QString> words;QRegularExpression rx;};
    static const QMap<QString,Rule> rules=[](){
        QMap<QString,Rule> map;
        auto add=[&](const char *kind,const char *words,const char *rx){
            const auto list=QString::fromUtf8(words).split(' ');
            map[kind]={QSet<QString>(list.begin(),list.end()),QRegularExpression(QString::fromUtf8(rx),QRegularExpression::UseUnicodePropertiesOption)};
        };
        add("funny","kekw kekl lul lulw omegalul icant pepelaugh lmao lmfao xd хд lol лол ржу ржака угар угарно смешно кек кекв пхпх 😂 🤣","^(?:а?ха){2,}х?$|^(?:х[аеы]){2,}$|^(?:ха|ah|ha){2,}h?$|^ору+$|^ор{2,}$|\\){3,}|^пх{2,}|😂|🤣");
        add("epic","pog pogu pogchamp poggers pogo ez wow вау имба жесть мощно красава красавчик легенда гений клатч clutch нифига офигеть ого 🔥","^в+а+у+$|^ого+$|^w+o+w+$|!{3,}|^нифига+$|🔥");
        add("scary","monkas monkaw wutface d: страшно жуть жутко испугался испуг скример крипово капец боже 😱","^а{4,}!*$|^a{4,}!*$|^ой+$|😱");
        add("sad","f ф sadge biblethump pepehands sadcat жаль обидно грустно плачу rip рип 😭","^н+е+т+$|^н(?:е{3,})т+$|\\({3,}|^f+$|😭");
        add("clip","клип clip clipit","^(?:за)?клип\\S*$|^clip\\S*$");
        return map;
    }();
    static const QRegularExpression gap("[\\s,.?]+");
    const auto text=message.toLower().trimmed();
    const auto tokens=text.split(gap,Qt::SkipEmptyParts);
    QStringList found;
    for(auto it=rules.begin();it!=rules.end();++it){
        bool hit=false;
        for(const auto &token:tokens)hit=hit||it->words.contains(token)||it->rx.match(token).hasMatch();
        for(const auto &raw:own.value("words_"+it.key()).toString().toLower().split(',',Qt::SkipEmptyParts)){
            const auto word=raw.trimmed();
            if(!word.isEmpty())hit=hit||(word.contains(' ')?text.contains(word):tokens.contains(word));
        }
        if(hit)found<<it.key();
    }
    return found;
}
static bool asksClip(const QString &text,const QJsonObject &own={}){return reactions(text,own).contains("clip");}
static QString clock(qint64 ms){
    const auto s=qMax<qint64>(0,ms/1000);
    return QStringLiteral("%1:%2:%3").arg(s/3600).arg(s/60%60,2,10,QChar('0')).arg(s%60,2,10,QChar('0'));
}
static QString stamp(qint64 seconds){
    const auto s=qMax<qint64>(0,seconds);
    return QStringLiteral("%1h%2m%3s").arg(s/3600).arg(s/60%60,2,10,QChar('0')).arg(s%60,2,10,QChar('0'));
}
struct Clocks {bool live=false;qint64 stream=-1,record=-1;};
struct Wish {
    QString note,phrase,source;             // source: voice, chat, auto or empty for a button
    bool marker=true,replay=false,clip=false;
    int seconds=30,rewind=0;                // rewind: how long ago it really happened
    QJsonObject cause;                      // automatic moment: kind, score, reason
};
class Moments {
    struct Job {
        QString step;                       // marker, vod, cut, live, wait, ready
        qint64 due=0,deadline=0,at=0,stream=-1,offset=-1;
        int seconds=30,tries=0;
        bool clip=false,sent=false;
        QString vod,title;
    };
    QString path;
    QHash<QString,Job> jobs;
    QHash<QString,qint64> asked;
    qint64 saveAt=0;
    int find(const QString &id) const {
        for(int i=0;i<rows.size();++i)if(!id.isEmpty()&&rows.at(i).toObject().value("id").toString()==id)return i;
        return -1;
    }
    void put(const QString &id,const QString &key,const QJsonValue &value){
        const int i=find(id);if(i<0)return;
        auto row=rows.at(i).toObject();row[key]=value;rows.replace(i,row);touch();
    }
    void warn(const QString &id,const QString &text){
        const int i=find(id);if(i<0)return;
        auto list=rows.at(i).toObject().value("warnings").toArray();list.append(text);put(id,"warnings",list);
    }
    void touch(){dirty=true;if(!saveAt)saveAt=1;}
    void ask(const QString &id,Job job,const QString &step,qint64 now,qint64 delay=0){
        job.step=step;job.due=now+delay;job.sent=false;job.deadline=job.due+45000;jobs[id]=job;
        if(!delay)push(id,now);
    }
    void push(const QString &id,qint64 now){
        auto &job=jobs[id];
        job.sent=true;job.deadline=now+45000;
        const auto step=job.step;
        QJsonObject args{{"tag",id}};
        if(step=="marker"){args["text"]=job.title.isEmpty()?QStringLiteral("Момент"):job.title;call("marker",args);}
        else if(step=="vod")call("vod",args);
        else if(step=="cut"){args["vod"]=job.vod;args["offset"]=job.offset;args["duration"]=job.seconds;args["text"]=job.title;call("vodClip",args);}
        else if(step=="live"){args["duration"]=job.seconds;args["text"]=job.title;call("clip",args);}
        else if(step=="ready"){args["id"]=clipOf(id).value("id");call("getClip",args);}
    }
    QJsonObject clipOf(const QString &id) const {const int i=find(id);return i<0?QJsonObject{}:rows.at(i).toObject().value("clip").toObject();}
    void fallBack(const QString &id,Job job,const QString &why,qint64 now){
        if(settings.value("liveFallback").toBool(true)){
            warn(id,QStringLiteral("Клип снят с момента просьбы, а не до неё: ")+why);
            ask(id,job,"live",now);
        }else{warn(id,QStringLiteral("Клип не создан: ")+why);jobs.remove(id);}
    }
    void made(const QString &id,Job job,const QJsonObject &m,const QString &from,qint64 now){
        put(id,"clip",QJsonObject{{"id",m.value("id")},{"editUrl",m.value("edit")},{"duration",job.seconds},{"source",from},{"url",QJsonValue()},{"status","processing"}});
        job.tries=0;ask(id,job,"ready",now,4000);
    }
public:
    QJsonArray rows;
    QJsonObject settings;
    bool dirty=false;
    QString filter="all";
    std::function<void(QString,QJsonObject)> call;
    std::function<bool()> online;
    std::function<Clocks()> clocks;
    std::function<QString()> replay;                       // empty string or the reason
    std::function<void(QString)> open;
    explicit Moments(QString file):path(std::move(file)){
        QFile input(path);
        if(input.open(QIODevice::ReadOnly))
            for(const auto value:QJsonDocument::fromJson(input.readAll()).array())
                if(!value.toObject().value("id").toString().isEmpty())rows.append(value);
    }
    ~Moments(){if(saveAt)store();}
    bool store(){
        saveAt=0;
        QSaveFile file(path);
        return QDir().mkpath(QFileInfo(path).absolutePath())&&file.open(QIODevice::WriteOnly)&&file.write(QJsonDocument(rows).toJson())>0&&file.commit();
    }
    // Returns the id, or an empty string when the same request came twice (voice and chat).
    QString add(const Wish &wish,qint64 now){
        const bool request=wish.source=="voice"||wish.source=="chat";
        if(request){
            if(asked.contains("last")&&now-asked["last"]<15000)return {};
            asked["last"]=now;
        }
        const auto time=clocks();
        const auto back=qint64(qMax(0,wish.rewind))*1000,past=time.stream<0?-1:time.stream;
        const auto id=QUuid::createUuid().toString(QUuid::WithoutBraces);
        const bool live=time.live;
        QJsonObject row{{"id",id},{"at",now},{"note",wish.note.trimmed().left(200)},{"warnings",QJsonArray{}},{"rewindMs",back},{"replaySaved",false},{"clip",QJsonValue()},{"vodTime",QJsonValue()},
            {"streamTime",live&&past>=0?QJsonValue(qMax<qint64>(0,past-back)):QJsonValue()},{"recordTime",time.record>=0?QJsonValue(qMax<qint64>(0,time.record-back)):QJsonValue()},
            {"sessionStart",live&&past>=0?QJsonValue(now-past):QJsonValue()}};
        if(!wish.cause.isEmpty())row["auto"]=wish.cause;
        if(!wish.source.isEmpty()){row["source"]=wish.source;row["phrase"]=wish.phrase.trimmed().left(200);row["done"]=false;}
        rows.prepend(row);while(rows.size()>2000)rows.removeLast();
        touch();
        if(wish.replay){const auto problem=replay();if(problem.isEmpty())put(id,"replaySaved",true);else warn(id,QStringLiteral("Повтор: ")+problem);}
        if(!live){if(wish.clip)warn(id,QStringLiteral("Клип: эфир не идёт"));return id;}
        if(!online()){if(wish.clip||wish.marker)warn(id,QStringLiteral("Twitch не подключён"));return id;}
        Job job;
        const int said=spokenSeconds(wish.phrase);
        job.at=now;job.stream=past;job.clip=wish.clip;job.seconds=qBound(5,said?said:wish.seconds,60);
        job.title=(wish.note.isEmpty()&&!wish.phrase.isEmpty()?QStringLiteral("Клип: ")+wish.phrase:wish.note).trimmed().left(100);
        ask(id,job,wish.marker?"marker":"vod",now);
        return id;
    }
    bool receive(const QJsonObject &m,qint64 now){
        const auto id=m.value("tag").toString();
        if(!jobs.contains(id))return false;
        auto job=jobs.value(id);
        const auto why=m.value("detail").toString().isEmpty()?QStringLiteral("Twitch ответил %1").arg(m.value("status").toInt()):m.value("detail").toString();
        const bool failed=m.contains("failed");
        const auto row=rows.at(qMax(0,find(id))).toObject();
        const auto back=row.value("rewindMs").toInteger()/1000;
        if(find(id)<0){jobs.remove(id);return true;}
        if(job.step=="marker"){
            if(failed)warn(id,QStringLiteral("Маркер Twitch: ")+why);
            else if(m.contains("position")){job.offset=m.value("position").toInteger();put(id,"vodTime",qMax<qint64>(0,job.offset-back));}
            ask(id,job,"vod",now);
        }else if(job.step=="vod"){
            const auto started=QDateTime::fromString(m.value("createdAt").toString(),Qt::ISODate).toMSecsSinceEpoch();
            const bool have=!failed&&!m.value("vod").toString().isEmpty()&&started>0&&started<=job.at;
            if(have){
                if(job.offset<=0)job.offset=(job.stream>0?job.stream:job.at-started)/1000;
                job.vod=m.value("vod").toString();
                put(id,"vodUrl",m.value("url").toString()+"?t="+stamp(job.offset-back-30));
            }
            if(!job.clip)jobs.remove(id);
            else if(!have)fallBack(id,job,QStringLiteral("запись эфира недоступна. Включите в Twitch «Сохранять прошедшие трансляции»"),now);
            else if(job.offset<=job.seconds)fallBack(id,job,QStringLiteral("эфир идёт меньше, чем длина клипа"),now);
            else{job.tries=0;ask(id,job,"cut",now,3000);}
        }else if(job.step=="cut"){
            static const int delays[]{10000,20000,30000};
            if(!failed)made(id,job,m,"vod",now);
            else if(m.value("status").toInt()==401||m.value("status").toInt()==403)
                fallBack(id,job,QStringLiteral("нет права на клипы из записи. Войдите в Twitch заново"),now);
            else if(job.tries<3){const int wait=delays[job.tries];++job.tries;ask(id,job,"cut",now,wait);}
            else fallBack(id,job,why,now);
        }else if(job.step=="live"){
            if(failed){warn(id,QStringLiteral("Клип: ")+why);jobs.remove(id);}
            else made(id,job,m,"live",now);
        }else if(job.step=="ready"){
            if(!failed&&!m.value("url").toString().isEmpty()){
                auto clip=clipOf(id);clip["url"]=m.value("url");clip["status"]="ready";put(id,"clip",clip);
                if(!row.value("source").toString().isEmpty())put(id,"done",true);
                jobs.remove(id);
            }else if(++job.tries<15)ask(id,job,"ready",now,4000);
            else{
                auto clip=clipOf(id);clip["status"]="failed";put(id,"clip",clip);
                warn(id,QStringLiteral("Клип: Twitch не смог его обработать"));jobs.remove(id);
            }
        }
        return true;
    }
    void tick(qint64 now){
        for(const auto &id:jobs.keys()){
            auto &job=jobs[id];
            if(!job.sent&&now>=job.due&&online())push(id,now);
            else if(now>=job.deadline){warn(id,QStringLiteral("Twitch не ответил"));jobs.remove(id);}
        }
        if(saveAt==1)saveAt=now+1000;
        else if(saveAt&&now>=saveAt)store();
    }
    bool busy(const QString &id) const {return jobs.contains(id);}
    void forget(const QString &id){const int i=find(id);if(i>=0)rows.removeAt(i);jobs.remove(id);touch();}
    static QString title(const QJsonObject &row){
        const auto at=QDateTime::fromMSecsSinceEpoch(row.value("at").toInteger());
        const auto source=row.value("source").toString();
        const auto name=source=="voice"?QStringLiteral("Просьба голосом"):source=="chat"?QStringLiteral("Просьба в чате"):row.contains("auto")?QStringLiteral("Найдено автоматически"):QStringLiteral("Момент");
        return (row.value("done").toBool()?"✓  ":"")+name+"   ·   "+at.toString("dd.MM HH:mm");
    }
    QString describe(const QJsonObject &row) const {
        QStringList lines,places;
        if(row.value("streamTime").isDouble())places<<QStringLiteral("эфир ")+clock(row.value("streamTime").toInteger());
        if(row.value("recordTime").isDouble())places<<QStringLiteral("запись OBS ")+clock(row.value("recordTime").toInteger());
        if(row.value("vodTime").isDouble())places<<QStringLiteral("запись Twitch ")+clock(row.value("vodTime").toInteger()*1000);
        if(!places.isEmpty())lines<<places.join("   ·   ");
        if(!row.value("phrase").toString().isEmpty())lines<<QStringLiteral("«%1»").arg(row.value("phrase").toString());
        if(const auto reason=row.value("auto").toObject().value("reason").toString();!reason.isEmpty())lines<<reason;
        if(row.value("replaySaved").toBool())lines<<QStringLiteral("Повтор OBS сохранён");
        const auto clip=row.value("clip").toObject();
        if(!clip.isEmpty()){
            const auto state=clip.value("status").toString();
            lines<<QStringLiteral("Клип %1 с • ").arg(clip.value("duration").toInt())+(state=="ready"?QStringLiteral("готов"):state=="failed"?QStringLiteral("не создан"):QStringLiteral("обрабатывается"));
        }else if(busy(row.value("id").toString()))lines<<QStringLiteral("Отправляю в Twitch…");
        for(const auto text:row.value("warnings").toArray())lines<<"⚠ "+text.toString();
        return lines.join('\n');
    }
    // For editing after the stream: plain text for the clipboard or a table for Excel, oldest first.
    QString table(bool csv) const {
        QStringList out;
        auto day=[](const QJsonValue &v){return v.isDouble()?QDateTime::fromMSecsSinceEpoch(v.toInteger()).toString("dd.MM.yyyy HH:mm:ss"):QString();};
        auto time=[](const QJsonValue &v,int scale){return v.isDouble()?clock(v.toInteger()*scale):QString();};
        auto quote=[](QString v){
            if(!v.isEmpty()&&QStringLiteral("=+-@\t").contains(v.at(0)))v.prepend('\'');   // a chat phrase must not become a formula
            return '"'+v.replace('"',"\"\"")+'"';
        };
        if(csv)out<<QStringList{QStringLiteral("Эфир начался"),QStringLiteral("Дата и время"),QStringLiteral("Время эфира"),QStringLiteral("Время записи"),QStringLiteral("Время VOD"),QStringLiteral("Заметка"),QStringLiteral("Просьба"),QStringLiteral("Клип"),QStringLiteral("Запись Twitch")}.join(';');
        for(int i=int(rows.size())-1;i>=0;--i){
            const auto row=rows.at(i).toObject();
            const auto stream=time(row.value("streamTime"),1),record=time(row.value("recordTime"),1),vod=time(row.value("vodTime"),1000);
            const auto clip=row.value("clip").toObject().value("url").toString(),note=row.value("note").toString();
            if(csv){
                QStringList cells;
                for(const auto &cell:{day(row.value("sessionStart")),day(row.value("at")),stream,record,vod,note,row.value("phrase").toString(),clip,row.value("vodUrl").toString()})cells<<quote(cell);
                out<<cells.join(';');continue;
            }
            QStringList parts{day(row.value("at"))};
            if(!stream.isEmpty())parts<<QStringLiteral("эфир ")+stream;
            if(!record.isEmpty())parts<<QStringLiteral("запись ")+record;
            if(!vod.isEmpty())parts<<"VOD "+vod;
            if(!note.isEmpty())parts<<note;
            if(!clip.isEmpty())parts<<clip;
            out<<parts.join(QStringLiteral(" • "));
        }
        return (csv?QString(QChar(0xfeff)):QString())+out.join("\r\n");
    }
    QJsonObject section(const QString &op,const QString &id,const QJsonObject &f,qint64 now){
        using namespace StudioCards;
        const int index=find(id);
        const auto row=index<0?QJsonObject{}:rows.at(index).toObject();
        QString notice;
        if(op=="add"){
            Wish wish;wish.note=f.value("note").toString();wish.clip=f.value("clip").toBool();wish.replay=f.value("replay").toBool();wish.seconds=settings.value("clipDuration").toInt(30);
            add(wish,now);notice=QStringLiteral("Момент отмечен");
        }else if(op=="show")filter=f.value("filter").toString("all");
        else if(op=="note")put(id,"note",f.value("note").toString().trimmed().left(200));
        else if(op=="toggleDone")put(id,"done",!row.value("done").toBool());
        else if(op=="momentDelete")forget(id);
        else if(op=="momentsDone"||op=="momentsClear"){
            for(int i=int(rows.size())-1;i>=0;--i){
                const auto item=rows.at(i).toObject();
                if(op=="momentsClear"||item.value("done").toBool()){jobs.remove(item.value("id").toString());rows.removeAt(i);}
            }
            touch();
        }else if(op=="openClip"||op=="editClip"||op=="openVod"){
            const auto clip=row.value("clip").toObject();
            const auto link=op=="openVod"?row.value("vodUrl").toString():clip.value(op=="openClip"?"url":"editUrl").toString();
            const QUrl url(link);
            if(url.scheme()!="https"||!(url.host()=="twitch.tv"||url.host().endsWith(".twitch.tv")))return failure(QStringLiteral("Ссылка ещё не готова"));
            open(link);
        }
        QJsonArray cards{card(QStringLiteral("Отметить момент"),{field("note",QStringLiteral("Заметка"),""),field("clip",QStringLiteral("Создать клип Twitch"),false),field("replay",QStringLiteral("Сохранить повтор OBS"),false)},
                {action("add",QStringLiteral("Отметить сейчас"))}),
            card(QStringLiteral("Когда вы просите клип"),{field("clip",QStringLiteral("Создавать клип Twitch"),settings.value("clip").toBool(true)),number("clipDuration",QStringLiteral("Длина, если не названа, с"),settings.value("clipDuration").toInt(30),5,60),
                field("replay",QStringLiteral("Сохранять повтор OBS"),settings.value("replay").toBool()),field("chat",QStringLiteral("Слушать мои сообщения в чате"),settings.value("chat").toBool(true)),
                field("liveFallback",QStringLiteral("Если запись недоступна, клип с момента просьбы"),settings.value("liveFallback").toBool(true))},{action("saveClips",QStringLiteral("Сохранить"))}),
            card(QStringLiteral("Моментов: %1").arg(rows.size()),{choice("filter",QStringLiteral("Показать"),filter,{{"all",QStringLiteral("Все")},{"open",QStringLiteral("Просьбы без клипа")},{"requests",QStringLiteral("Все просьбы")},{"auto",QStringLiteral("Найденные автоматически")}})},
                {action("show",QStringLiteral("Показать")),action("momentsDone",QStringLiteral("Убрать готовые")),action("momentsCopy",QStringLiteral("Копировать")),action("momentsCsv",QStringLiteral("Таблица Excel")),action("momentsClear",QStringLiteral("Удалить все"))})};
        int shown=0;
        for(const auto value:rows){
            const auto item=value.toObject();
            const bool request=!item.value("source").toString().isEmpty();
            if((filter=="open"&&(!request||item.value("done").toBool()))||(filter=="requests"&&!request)||(filter=="auto"&&!item.contains("auto")))continue;
            if(++shown>50)break;
            const auto clip=item.value("clip").toObject();
            QJsonArray actions{action("note",QStringLiteral("Сохранить заметку"))};
            if(!clip.value("url").toString().isEmpty())actions.append(action("openClip",QStringLiteral("Открыть клип")));
            if(!clip.value("editUrl").toString().isEmpty())actions.append(action("editClip",QStringLiteral("Обрезать")));
            if(!item.value("vodUrl").toString().isEmpty())actions.append(action("openVod",QStringLiteral("Открыть запись")));
            if(request)actions.append(action("toggleDone",item.value("done").toBool()?QStringLiteral("Вернуть"):QStringLiteral("Готово")));
            actions.append(action("momentDelete",QStringLiteral("Удалить")));
            auto entry=card(title(item),{field("note",QStringLiteral("Заметка"),item.value("note").toString())},actions,item.value("id").toString());
            entry["text"]=describe(item);cards.append(entry);
        }
        QJsonObject reply{{"cards",cards}};
        reply["notice"]=notice.isEmpty()?rows.isEmpty()?QStringLiteral("Скажите «клип» или нажмите «Отметить сейчас»"):shown>50?QStringLiteral("Показаны последние 50"):QStringLiteral("Локально • Studio"):notice;
        return reply;
    }
};
}
