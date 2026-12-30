// Chat commands and timed messages. Same file and rules as Stream Panel (data/chatbot.json).
namespace StudioCards {
static QJsonObject action(QString key,QString label){return {{"key",key},{"label",label}};}
static QJsonObject field(QString key,QString label,QJsonValue value){return {{"key",key},{"label",label},{"value",value}};}
static QJsonObject number(QString key,QString label,QJsonValue value,int low,int high){return {{"key",key},{"label",label},{"value",value},{"min",low},{"max",high},{"decimals",0}};}
static QJsonObject choice(QString key,QString label,QJsonValue value,QList<QPair<QString,QString>> list){
    QJsonArray rows;
    for(const auto &pair:list)rows.append(QJsonArray{pair.first,pair.second});
    return {{"key",key},{"label",label},{"value",value},{"choices",rows}};
}
static QJsonObject card(QString title,QJsonArray fields,QJsonArray actions,QString id={}){
    return {{"title",title},{"fields",fields},{"actions",actions},{"id",id}};
}
static QJsonObject failure(QString text){return {{"error",text}};}
}
namespace StudioBot {
static QString clean(const QJsonValue &value,int limit){return value.toString().simplified().left(limit);}
static QString trigger(QString text){
    text=text.simplified().left(30).toLower().section(' ',0,0);
    if(text.isEmpty())return {};
    return QStringLiteral("!?.#").contains(text.at(0))?text:"!"+text;
}
static QString uptime(qint64 ms){
    const auto minutes=ms/60000,hours=minutes/60;
    return hours?QStringLiteral("%1 ч %2 мин").arg(hours).arg(minutes%60):QStringLiteral("%1 мин").arg(minutes);
}
class Bot {
    QString path;
    QHash<QString,qint64> used,sentAt;
    QHash<QString,int> lines;
    QStringList recent;
    qint64 lastTimed=0;
    static QString newId(){return QUuid::createUuid().toString(QUuid::WithoutBraces).left(8);}
    static int rank(const QJsonObject &m){return m.value("mod").toBool()?3:m.value("vip").toBool()?2:m.value("sub").toBool()?1:0;}
    static int needed(const QString &access){return QStringList{"all","sub","vip","mod"}.indexOf(access);}
    QString remember(const QString &text){recent.append(text);if(recent.size()>20)recent.removeFirst();return text;}
    bool store(){
        QSaveFile file(path);
        return QDir().mkpath(QFileInfo(path).absolutePath())&&file.open(QIODevice::WriteOnly)&&
            file.write(QJsonDocument(QJsonObject{{"commands",commands},{"timers",timers}}).toJson())>0&&file.commit();
    }
    static int find(const QJsonArray &rows,const QString &id){
        for(int i=0;i<rows.size();++i)if(!id.isEmpty()&&rows.at(i).toObject().value("id").toString()==id)return i;
        return -1;
    }
public:
    QJsonArray commands,timers;
    QJsonObject context;                                   // live, startedAt, viewers, title, game
    std::function<QString(const QString &)> goal;          // "12/50" for {goal:Name}
    explicit Bot(QString file,qint64 now=QDateTime::currentMSecsSinceEpoch()):path(std::move(file)){
        QFile input(path);
        if(input.open(QIODevice::ReadOnly)){
            const auto saved=QJsonDocument::fromJson(input.readAll()).object();
            for(const auto value:saved.value("commands").toArray()){
                const auto row=value.toObject();
                if(!row.value("id").toString().isEmpty()&&!row.value("trigger").toString().isEmpty())commands.append(row);
            }
            for(const auto value:saved.value("timers").toArray()){
                const auto row=value.toObject();
                if(!row.value("id").toString().isEmpty()&&!row.value("text").toString().isEmpty()){timers.append(row);sentAt[row.value("id").toString()]=now;}
            }
        }
    }
    QString render(QString text,const QString &user,const QStringList &args,int count,qint64 now) const {
        QStringList open;
        for(const auto value:commands){
            const auto row=value.toObject();
            if(row.value("enabled").toBool(true)&&row.value("access").toString("all")=="all")open<<row.value("trigger").toString();
        }
        const auto started=QDateTime::fromString(context.value("startedAt").toString(),Qt::ISODate);
        const QHash<QString,QString> vars{
            {"user",user},{"touser",QString(args.isEmpty()?user:args.first()).remove(QRegularExpression("^@"))},{"args",args.join(' ')},{"count",QString::number(count)},
            {"uptime",context.value("live").toBool()&&started.isValid()?uptime(now-started.toMSecsSinceEpoch()):QStringLiteral("стрим не идёт")},
            {"viewers",QString::number(context.value("viewers").toInt())},{"title",context.value("title").toString()},{"game",context.value("game").toString()},
            {"commands",open.join(' ')},{"random",QString::number(QRandomGenerator::global()->bounded(1,101))}};
        // One pass: a viewer's own text with braces is never expanded.
        static const QRegularExpression mark(QStringLiteral("\\{(?:goal:([^}]+)|(\\w+))\\}"),QRegularExpression::CaseInsensitiveOption|QRegularExpression::UseUnicodePropertiesOption);
        QString result;qsizetype at=0;
        for(auto it=mark.globalMatch(text);it.hasNext();){
            const auto m=it.next();
            result+=text.mid(at,m.capturedStart()-at);at=m.capturedEnd();
            if(!m.captured(1).isEmpty()){const auto value=goal?goal(m.captured(1).trimmed()):QString();result+=value.isEmpty()?QStringLiteral("?"):value;}
            else result+=vars.value(m.captured(2).toLower(),m.captured());
        }
        return (result+text.mid(at)).left(500);
    }
    // Returns the reply, or an empty string.
    QString chat(const QJsonObject &m,qint64 now){
        const auto text=m.value("chat").toString().simplified();
        if(text.isEmpty())return {};
        if(recent.removeOne(text))return {};
        for(const auto value:timers)++lines[value.toObject().value("id").toString()];
        auto args=text.split(' ',Qt::SkipEmptyParts);
        const auto word=args.takeFirst().toLower();
        for(int i=0;i<commands.size();++i){
            auto row=commands.at(i).toObject();
            if(!row.value("enabled").toBool(true)||(row.value("trigger").toString()!=word&&!row.value("aliases").toArray().contains(word)))continue;
            const auto id=row.value("id").toString();
            const int level=rank(m);
            if(level<needed(row.value("access").toString("all")))return {};
            if(level<3&&used.contains(id)&&now-used.value(id)<qint64(row.value("cooldown").toInt())*1000)return {};
            used[id]=now;
            const int count=row.value("uses").toInt()+1;
            row["uses"]=count;commands.replace(i,row);store();
            const auto name=m.value("name").toString();
            return remember(render(row.value("response").toString(),name.isEmpty()?m.value("user").toString():name,args,count,now).simplified());
        }
        return {};
    }
    // At most one message a minute, one at a time.
    QString tick(qint64 now){
        if(lastTimed&&now-lastTimed<60000)return {};
        for(const auto value:timers){
            const auto row=value.toObject();
            const auto id=row.value("id").toString();
            if(!row.value("enabled").toBool(true)||(row.value("onlyLive").toBool(true)&&!context.value("live").toBool()))continue;
            if(now-sentAt.value(id,now)<qint64(row.value("interval").toInt(15))*60000||lines.value(id)<row.value("minLines").toInt())continue;
            return timed(row,now);
        }
        return {};
    }
    QString timed(const QJsonObject &row,qint64 now){
        const auto id=row.value("id").toString();
        sentAt[id]=now;lines[id]=0;lastTimed=now;
        return remember(render(row.value("text").toString(),{},{},0,now).simplified());
    }
    QJsonObject section(const QString &op,const QString &id,const QJsonObject &f,std::function<bool(QString)> send,qint64 now){
        using namespace StudioCards;
        QString notice;
        const bool command=op.startsWith("command");
        auto &rows=command?commands:timers;
        const int index=find(rows,id);
        const auto before=rows;
        if(!op.isEmpty()&&!id.isEmpty()&&index<0)return failure(QStringLiteral("Запись не найдена"));
        if(op=="commandSave"){
            const auto old=index<0?QJsonObject{}:rows.at(index).toObject();
            const auto word=trigger(f.value("trigger").toString());
            if(word.size()<2)return failure(QStringLiteral("Введите команду, например !дс"));
            QStringList aliases;
            for(const auto &part:f.value("aliases").toString().split(QRegularExpression("[\\s,]+"),Qt::SkipEmptyParts)){
                const auto alias=trigger(part);
                if(!alias.isEmpty()&&alias!=word&&!aliases.contains(alias)&&aliases.size()<10)aliases<<alias;
            }
            const auto response=clean(f.value("response"),450);
            if(response.isEmpty())return failure(QStringLiteral("Введите ответ бота"));
            for(int i=0;i<rows.size();++i){
                if(i==index)continue;
                const auto other=rows.at(i).toObject();
                for(const auto &name:QStringList{word}+aliases)
                    if(other.value("trigger").toString()==name||other.value("aliases").toArray().contains(name))return failure(QStringLiteral("Команда %1 уже есть").arg(name));
            }
            if(index<0&&rows.size()>=200)return failure(QStringLiteral("Не больше 200 команд"));
            const auto access=f.value("access").toString();
            const QJsonObject row{{"id",index<0?newId():id},{"trigger",word},{"aliases",QJsonArray::fromStringList(aliases)},{"response",response},
                {"access",needed(access)<0?QStringLiteral("all"):access},{"cooldown",qBound(0,f.value("cooldown").toInt(10),3600)},
                {"enabled",f.value("enabled").toBool(true)},{"uses",old.value("uses").toInt()}};
            if(index<0)rows.append(row);else rows.replace(index,row);
        }else if(op=="timerSave"){
            const auto text=clean(f.value("text"),450);
            if(text.isEmpty())return failure(QStringLiteral("Введите текст сообщения"));
            if(index<0&&rows.size()>=30)return failure(QStringLiteral("Не больше 30 сообщений"));
            const auto key=index<0?newId():id;
            const bool on=f.value("enabled").toBool(true);
            if(index<0||(on&&!rows.at(index).toObject().value("enabled").toBool(true))){sentAt[key]=now;lines[key]=0;}
            const QJsonObject row{{"id",key},{"text",text},{"interval",qBound(1,f.value("interval").toInt(15),720)},{"minLines",qBound(0,f.value("minLines").toInt(5),1000)},
                {"onlyLive",f.value("onlyLive").toBool(true)},{"enabled",on}};
            if(index<0)rows.append(row);else rows.replace(index,row);
        }else if(op=="commandDelete"||op=="timerDelete"){if(index>=0)rows.removeAt(index);}
        else if(op=="timerSend"&&index>=0){
            if(!send||!send(timed(rows.at(index).toObject(),now)))return failure(QStringLiteral("Подключите Twitch"));
            notice=QStringLiteral("Отправлено в чат");
        }else if(op=="commandTry"){
            const auto text=clean(f.value("response"),450);
            if(text.isEmpty())return failure(QStringLiteral("Введите ответ бота"));
            notice=QStringLiteral("Бот ответит • ")+render(text,QStringLiteral("Зритель"),{QStringLiteral("Друг")},1,now);
        }
        if(rows!=before&&!store()){rows=before;return failure(QStringLiteral("Не удалось сохранить настройки бота"));}
        auto commandFields=[](const QJsonObject &c){
            QStringList names;for(const auto a:c.value("aliases").toArray())names<<a.toString();
            return QJsonArray{field("trigger",QStringLiteral("Команда"),c.value("trigger").toString()),field("aliases",QStringLiteral("Другие названия"),names.join(' ')),
                field("response",QStringLiteral("Ответ бота"),c.value("response").toString()),
                choice("access",QStringLiteral("Кому доступна"),c.value("access").toString("all"),{{"all",QStringLiteral("Всем")},{"sub",QStringLiteral("Сабам и выше")},{"vip",QStringLiteral("VIP и выше")},{"mod",QStringLiteral("Модераторам")}}),
                number("cooldown",QStringLiteral("Пауза, с"),c.value("cooldown").toInt(10),0,3600),field("enabled",QStringLiteral("Включена"),c.value("enabled").toBool(true))};
        };
        auto timerFields=[](const QJsonObject &t){
            return QJsonArray{field("text",QStringLiteral("Текст"),t.value("text").toString()),number("interval",QStringLiteral("Каждые, мин"),t.value("interval").toInt(15),1,720),
                number("minLines",QStringLiteral("Не раньше чем через, сообщений"),t.value("minLines").toInt(5),0,1000),
                field("onlyLive",QStringLiteral("Только в эфире"),t.value("onlyLive").toBool(true)),field("enabled",QStringLiteral("Включено"),t.value("enabled").toBool(true))};
        };
        QJsonArray cards{card(QStringLiteral("Новая команда чата"),commandFields({}),{action("commandSave",QStringLiteral("Создать")),action("commandTry",QStringLiteral("Проверить ответ"))}),
            card(QStringLiteral("Новое сообщение по таймеру"),timerFields({}),{action("timerSave",QStringLiteral("Создать"))})};
        for(const auto value:commands){
            const auto c=value.toObject();
            cards.append(card(QStringLiteral("%1   ·   использована: %2").arg(c.value("trigger").toString()).arg(c.value("uses").toInt()),commandFields(c),
                {action("commandSave",QStringLiteral("Сохранить")),action("commandTry",QStringLiteral("Проверить ответ")),action("commandDelete",QStringLiteral("Удалить"))},c.value("id").toString()));
        }
        for(const auto value:timers){
            const auto t=value.toObject();
            cards.append(card(QStringLiteral("По таймеру   ·   ")+t.value("text").toString().left(50),timerFields(t),
                {action("timerSave",QStringLiteral("Сохранить")),action("timerSend",QStringLiteral("Отправить сейчас")),action("timerDelete",QStringLiteral("Удалить"))},t.value("id").toString()));
        }
        return {{"cards",cards},{"notice",notice.isEmpty()?QStringLiteral("В ответе работают {user} {touser} {args} {count} {uptime} {viewers} {title} {game} {goal:Название} {commands} {random}"):notice}};
    }
};
}
