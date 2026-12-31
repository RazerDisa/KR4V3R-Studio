// Broadcast statistics. Same files as Stream Panel: streams.json, followers.json, unfollows.json.
// Twitch does not report unfollows: the list of followers is compared with the previous one twice an hour.
namespace StudioStats {
class Stats {
    QString dir;
    qint64 saveAt=0,sampleAt=0,checkAt=0,pageDeadline=0;
    QString lastGame,openId;
    QMap<QString,QJsonValue> found;             // followers collected page by page
    bool collecting=false;
    static QJsonDocument read(const QString &path){
        QFile file(path);
        return file.open(QIODevice::ReadOnly)?QJsonDocument::fromJson(file.readAll()):QJsonDocument();
    }
    static bool write(const QString &path,const QJsonDocument &data){
        QSaveFile file(path);
        return QDir().mkpath(QFileInfo(path).absolutePath())&&file.open(QIODevice::WriteOnly)&&file.write(data.toJson(QJsonDocument::Compact))>0&&file.commit();
    }
    static qint64 startOf(const QJsonObject &s){return QDateTime::fromString(s.value("startedAt").toString(),Qt::ISODate).toMSecsSinceEpoch();}
    int find(const QString &id) const {
        for(int i=0;i<sessions.size();++i)if(!id.isEmpty()&&sessions.at(i).toObject().value("id").toString()==id)return i;
        return -1;
    }
    int current() const {
        const int last=int(sessions.size())-1;
        return last>=0&&sessions.at(last).toObject().value("endedAt").toDouble()<=0?last:-1;
    }
    void touch(qint64 now,int delay=5000){if(!saveAt||saveAt>now+delay)saveAt=now+delay;}
    QHash<QString,int> talk;                   // chat since the last settle(): the record of a broadcast is too big to copy for each message
    QThreadPool disk;
    void append(int index,const QString &key,const QJsonValue &value,qint64 now){
        auto s=sessions.at(index).toObject();auto list=s.value(key).toArray();list.append(value);s[key]=list;sessions.replace(index,s);touch(now);
    }
    void close(int index,qint64 at,qint64 now){
        settle();
        auto s=sessions.at(index).toObject();s["endedAt"]=at;sessions.replace(index,s);touch(now);
        const auto id=s.value("id").toString();
        call("totals",{});ending=id;clips(id,now);checkAt=now+1000;
    }
    void clips(const QString &id,qint64 now){
        const int i=find(id);if(i<0)return;
        const auto s=sessions.at(i).toObject();
        const auto end=s.value("endedAt").toDouble()>0?s.value("endedAt").toInteger():now;
        auto iso=[](qint64 ms){return QDateTime::fromMSecsSinceEpoch(ms).toUTC().toString(Qt::ISODate);};
        call("clipsBetween",{{"tag","stats:"+id},{"from",iso(startOf(s))},{"to",iso(end)}});
    }
    void finish(qint64 now,bool complete){
        collecting=false;pageDeadline=0;
        const auto old=read(dir+"followers.json").object();
        const auto before=old.value("users").toObject();
        QJsonArray gone;
        if(old.value("channel")==channel&&complete&&old.value("complete").toBool(true))
            for(auto it=before.begin();it!=before.end();++it)if(!found.contains(it.key())){
                const auto who=it.value().toArray();
                gone.append(QJsonObject{{"id",it.key()},{"login",who.at(0)},{"name",who.at(1)},{"followedAt",who.at(2)},{"detectedAt",now}});
            }
        // Nothing is lost when Twitch answers with an empty list by mistake.
        if(found.isEmpty()&&before.size()>5){problem=QStringLiteral("Twitch вернул пустой список фолловеров. Проверю позже");return;}
        QJsonObject users;
        for(auto it=found.cbegin();it!=found.cend();++it)users.insert(it.key(),it.value());
        write(dir+"followers.json",QJsonDocument(QJsonObject{{"channel",channel},{"at",now},{"complete",complete},{"users",users}}));
        checkedAt=now;followers=int(found.size());
        problem=complete?QString():QStringLiteral("Проверены первые %1 фолловеров. Для большого канала отписки не ищутся").arg(limit);
        if(!gone.isEmpty()){
            for(const auto row:gone)unfollows.append(row);
            while(unfollows.size()>1000)unfollows.removeFirst();
            write(dir+"unfollows.json",QJsonDocument(unfollows));
            int i=current();
            if(i<0&&!sessions.isEmpty()&&now-sessions.last().toObject().value("endedAt").toInteger()<35*60000)i=int(sessions.size())-1;
            if(i>=0)for(const auto value:gone){auto row=value.toObject();row["at"]=row.take("detectedAt");row.remove("id");append(i,"unfollows",row,now);}
            if(lost)lost(gone);
        }
        found.clear();
    }
    QString ending;
public:
    QJsonArray sessions,unfollows;
    QString channel,problem;
    qint64 checkedAt=0;
    int followers=-1,limit=50000;
    std::function<void(QString,QJsonObject)> call;
    std::function<void()> onChange;
    std::function<void(QJsonArray)> lost;       // who unfollowed since the previous check
    QString notify="window";                    // window, windows or none
    static QString nameOf(const QJsonObject &row){const auto name=row.value("name").toString();return name.isEmpty()?row.value("login").toString():name;}
    static QString farewell(const QJsonObject &row){
        const auto at=row.value("followedAt");
        const auto since=at.isString()?QDateTime::fromString(at.toString(),Qt::ISODate):at.toInteger()>0?QDateTime::fromMSecsSinceEpoch(at.toInteger()):QDateTime();
        return QStringLiteral("Отписка • ")+nameOf(row)+(since.isValid()?QStringLiteral(", с вами с ")+since.toLocalTime().toString("dd.MM.yyyy"):QString());
    }
    explicit Stats(QString folder):dir(std::move(folder)){
        disk.setMaxThreadCount(1);disk.setExpiryTimeout(5000);
        for(const auto value:read(dir+"streams.json").array())if(!value.toObject().value("id").toString().isEmpty())sessions.append(value);
        unfollows=read(dir+"unfollows.json").array();
        const auto snap=read(dir+"followers.json").object();
        if(!snap.isEmpty()){checkedAt=snap.value("at").toInteger();followers=int(snap.value("users").toObject().size());}
    }
    // Chat goes into the record of the current broadcast.
    void settle(){
        const int i=current();
        if(i>=0&&!talk.isEmpty()){
            auto s=sessions.at(i).toObject();auto people=s.take("chatters").toObject();
            int said=0;
            for(auto it=talk.cbegin();it!=talk.cend();++it){said+=it.value();people[it.key()]=people.value(it.key()).toInt()+it.value();}
            s["chatMessages"]=s.value("chatMessages").toInt()+said;s["chatters"]=people;sessions.replace(i,s);
        }
        talk.clear();
    }
    // The file holds up to a hundred broadcasts and is written in the background.
    void store(bool wait=false){
        if(saveAt){
            saveAt=0;settle();
            disk.start([path=dir+"streams.json",copy=sessions](){write(path,QJsonDocument(copy));});
        }
        if(wait)disk.waitForDone();
    }
    // Twitch says whether the broadcast is on. A restarted Studio continues the same record.
    void info(const QJsonObject &now_,qint64 now){
        settle();
        const bool live=now_.value("live").toBool();
        const auto started=now_.value("startedAt").toString();
        int i=current();
        if(live&&!started.isEmpty()){
            if(i<0||sessions.at(i).toObject().value("startedAt").toString()!=started){
                if(i>=0)close(i,sessions.at(i).toObject().value("lastSeenAt").toInteger(now),now);
                i=-1;
                for(int k=0;k<sessions.size();++k)if(sessions.at(k).toObject().value("startedAt").toString()==started)i=k;
                if(i>=0){
                    auto s=sessions.takeAt(i).toObject();s["endedAt"]=QJsonValue();sessions.append(s);
                }else{
                    const auto begin=QDateTime::fromString(started,Qt::ISODate).toMSecsSinceEpoch();
                    sessions.append(QJsonObject{{"id",QString::number(begin>0?begin:now)},{"startedAt",started},{"endedAt",QJsonValue()},{"title",now_.value("title")},{"game",now_.value("game")},{"peak",0},{"viewerSum",0},{"viewerCount",0},
                        {"samples",QJsonArray{}},{"followersStart",QJsonValue()},{"followersEnd",QJsonValue()},{"follows",QJsonArray{}},{"unfollows",QJsonArray{}},{"subs",QJsonArray{}},{"bits",0},{"cheers",QJsonArray{}},{"raids",QJsonArray{}},
                        {"clips",QJsonArray{}},{"chatMessages",0},{"chatters",QJsonObject{}}});
                    while(sessions.size()>100)sessions.removeFirst();
                    call("totals",{});
                }
                i=int(sessions.size())-1;sampleAt=0;
            }
            auto s=sessions.at(i).toObject();
            s["lastSeenAt"]=now;
            if(now>=sampleAt){
                sampleAt=now+55000;
                const int viewers=now_.value("viewers").toInt();
                s["peak"]=qMax(s.value("peak").toInt(),viewers);s["viewerSum"]=s.value("viewerSum").toInteger()+viewers;s["viewerCount"]=s.value("viewerCount").toInt()+1;
                auto samples=s.value("samples").toArray();samples.append(QJsonArray{now,viewers});while(samples.size()>1440)samples.removeFirst();s["samples"]=samples;
            }
            const auto game=now_.value("game").toString();
            auto games=s.value("game").toString().split(QStringLiteral(" → "),Qt::SkipEmptyParts);
            if(!game.isEmpty()&&!games.contains(game)){games<<game;s["game"]=games.join(QStringLiteral(" → "));}
            sessions.replace(i,s);touch(now);
        }else if(!live&&i>=0)close(i,now,now);
        if(onChange)onChange();
    }
    void totals(const QJsonObject &t,qint64 now){
        if(!t.contains("followers"))return;
        if(const int i=current();i>=0&&!sessions.at(i).toObject().value("followersStart").isDouble()){auto s=sessions.at(i).toObject();s["followersStart"]=t.value("followers");sessions.replace(i,s);touch(now);}
        if(const int i=find(ending);i>=0){auto s=sessions.at(i).toObject();s["followersEnd"]=t.value("followers");sessions.replace(i,s);ending.clear();touch(now);}
    }
    void event(const QJsonObject &m,qint64 now){
        const int i=current();if(i<0)return;
        if(m.contains("chat")){
            const auto login=m.value("user").toString();if(login.isEmpty())return;
            ++talk[login];touch(now,60000);return;
        }
        QJsonObject who{{"name",m.value("by").toString()},{"login",m.value("login").toString()},{"at",now}};
        if(m.contains("raid")){who["login"]=m.value("raid");who["viewers"]=m.value("viewers");append(i,"raids",who,now);return;}
        const auto kind=m.value("kind").toString();
        if(kind=="follow")append(i,"follows",who,now);
        else if(kind=="sub"||kind=="resub"||kind=="gift"){
            who["kind"]=kind;who["tier"]=m.value("tier");
            if(kind=="resub")who["months"]=m.value("months");
            if(kind=="gift")who["amount"]=m.value("amount");
            append(i,"subs",who,now);
        }else if(kind=="cheer"){
            who["amount"]=m.value("amount");append(i,"cheers",who,now);
            auto s=sessions.at(i).toObject();s["bits"]=s.value("bits").toInteger()+m.value("amount").toInteger();sessions.replace(i,s);
        }
    }
    void check(qint64 now){if(collecting)return;collecting=true;problem.clear();found.clear();checkAt=now+30*60000;pageDeadline=now+60000;call("followers",{{"tag","stats:page"}});}
    bool receive(const QJsonObject &m,qint64 now){
        const auto tag=m.value("tag").toString();
        if(!tag.startsWith("stats:"))return false;
        const auto detail=m.value("detail").toString();
        if(tag=="stats:page"){
            if(!collecting)return true;
            if(m.contains("failed")){collecting=false;problem=QStringLiteral("Не удалось проверить фолловеров • ")+(detail.isEmpty()?QString::number(m.value("status").toInt()):detail);}
            else{
                const auto page=m.value("rows").toObject();
                for(auto it=page.begin();it!=page.end();++it)found[it.key()]=it.value();
                const auto next=m.value("after").toString();
                if(next.isEmpty())finish(now,true);
                else if(found.size()>=limit)finish(now,false);
                else{pageDeadline=now+60000;call("followers",{{"tag","stats:page"},{"after",next}});}
            }
        }else if(const int i=find(tag.mid(6));i>=0&&m.contains("rows")){auto s=sessions.at(i).toObject();s["clips"]=m.value("rows");sessions.replace(i,s);touch(now);}
        if(onChange&&!collecting)onChange();
        return true;
    }
    void tick(qint64 now,bool online){
        if(!checkAt)checkAt=now+60000;
        if(online&&now>=checkAt)check(now);
        if(collecting&&now>pageDeadline){collecting=false;problem=QStringLiteral("Проверка фолловеров прервана. Повторю через полчаса");}
        if(saveAt&&now>=saveAt)store();
    }
    static QString span(qint64 ms){const auto m=qMax<qint64>(0,ms)/60000;return m>=60?QStringLiteral("%1 ч %2 мин").arg(m/60).arg(m%60):QStringLiteral("%1 мин").arg(m);}
    static int gifts(const QJsonObject &s){int n=0;for(const auto v:s.value("subs").toArray())n+=v.toObject().value("kind")=="gift"?qMax(1,v.toObject().value("amount").toInt()):1;return n;}
    static QString brief(const QJsonObject &s,qint64 now){
        const auto end=s.value("endedAt").toDouble()>0?s.value("endedAt").toInteger():now;
        const int count=s.value("viewerCount").toInt();
        QStringList lines{QStringLiteral("Длился %1   ·   зрителей в среднем %2, максимум %3").arg(span(end-startOf(s))).arg(count?qRound(s.value("viewerSum").toDouble()/count):0).arg(s.value("peak").toInt())};
        auto follows=QStringLiteral("Новых фолловеров %1, отписок %2").arg(s.value("follows").toArray().size()).arg(s.value("unfollows").toArray().size());
        if(s.value("followersStart").isDouble()&&s.value("followersEnd").isDouble()){const int d=s.value("followersEnd").toInt()-s.value("followersStart").toInt();follows+=QStringLiteral("   ·   итог %1%2").arg(d>0?"+":"").arg(d);}
        lines<<follows<<QStringLiteral("Подписок %1   ·   битс %2   ·   рейдов %3   ·   клипов %4").arg(gifts(s)).arg(s.value("bits").toInteger()).arg(s.value("raids").toArray().size()).arg(s.value("clips").toArray().size())
            <<QStringLiteral("Сообщений в чате %1 от %2 зрителей").arg(s.value("chatMessages").toInt()).arg(s.value("chatters").toObject().size());
        if(!s.value("game").toString().isEmpty())lines.prepend(s.value("game").toString());
        return lines.join('\n');
    }
    static QString details(const QJsonObject &s){
        auto names=[&](const QString &key,auto extra){
            QStringList list;
            for(const auto v:s.value(key).toArray()){const auto o=v.toObject();auto name=o.value("name").toString();if(name.isEmpty())name=o.value("login").toString();if(name.isEmpty())name=QStringLiteral("Аноним");list<<name+extra(o);}
            const auto all=list.size();
            if(all>40)list=list.mid(0,40);
            return list.join(", ")+(all>40?QStringLiteral(" и ещё %1").arg(all-40):QString());
        };
        auto plain=[](const QJsonObject &){return QString();};
        QStringList lines;
        auto add=[&](const QString &title,const QString &text){if(!text.isEmpty())lines<<title+": "+text;};
        add(QStringLiteral("Фолловеры"),names("follows",plain));
        add(QStringLiteral("Отписались"),names("unfollows",plain));
        add(QStringLiteral("Подписки"),names("subs",[](const QJsonObject &o){return o.value("kind")=="gift"?QStringLiteral(" (подарок ×%1)").arg(qMax(1,o.value("amount").toInt())):o.value("kind")=="resub"?QStringLiteral(" (%1 мес.)").arg(o.value("months").toInt()):QString();}));
        add(QStringLiteral("Битсы"),names("cheers",[](const QJsonObject &o){return QStringLiteral(" (%1)").arg(o.value("amount").toInt());}));
        add(QStringLiteral("Рейды"),names("raids",[](const QJsonObject &o){return QStringLiteral(" (%1)").arg(o.value("viewers").toInt());}));
        QList<QPair<int,QString>> top;
        const auto people=s.value("chatters").toObject();
        for(auto it=people.begin();it!=people.end();++it)top.append({it.value().toInt(),it.key()});
        std::sort(top.begin(),top.end(),[](const auto &a,const auto &b){return a.first!=b.first?a.first>b.first:a.second<b.second;});
        QStringList best;for(const auto &pair:top.mid(0,10))best<<QStringLiteral("%1 (%2)").arg(pair.second).arg(pair.first);
        add(QStringLiteral("Самые активные в чате"),best.join(", "));
        QStringList films;for(const auto &v:s.value("clips").toArray().toVariantList().mid(0,20)){const auto o=v.toMap();films<<QStringLiteral("%1 • %2 просмотров • %3").arg(o.value("title").toString()).arg(o.value("views").toInt()).arg(o.value("url").toString());}
        if(!films.isEmpty())lines<<QStringLiteral("Клипы:")<<films;
        return lines.isEmpty()?QStringLiteral("Подробностей нет"):lines.join('\n');
    }
    QJsonObject section(const QString &op,const QString &id,qint64 now,bool online){
        settle();
        using namespace StudioCards;
        QString notice;
        if(op=="checkFollowers"){if(!online)return failure(QStringLiteral("Подключите Twitch"));check(now);}
        else if(op=="unfollowsClear"){unfollows=QJsonArray{};write(dir+"unfollows.json",QJsonDocument(unfollows));}
        else if(op=="details")openId=openId==id?QString():id;
        else if(op=="refreshClips"){if(!online)return failure(QStringLiteral("Подключите Twitch"));clips(id,now);notice=QStringLiteral("Загружаю клипы…");}
        QStringList left;
        for(int i=int(unfollows.size())-1;i>=0&&left.size()<30;--i){
            const auto row=unfollows.at(i).toObject();
            left<<QDateTime::fromMSecsSinceEpoch(row.value("detectedAt").toInteger()).toString("dd.MM HH:mm")+"   "+nameOf(row);
        }
        auto people=card(QStringLiteral("Фолловеры")+(followers>=0?QStringLiteral("   ·   %1").arg(followers):QString()),{},{action("checkFollowers",QStringLiteral("Проверить сейчас")),action("unfollowsClear",QStringLiteral("Очистить список отписок"))});
        people["text"]=(collecting?QStringLiteral("Проверяю…"):!problem.isEmpty()?problem:checkedAt?QStringLiteral("Проверено ")+QDateTime::fromMSecsSinceEpoch(checkedAt).toString("dd.MM HH:mm")+QStringLiteral(". Проверка каждые полчаса"):QStringLiteral("Первая проверка через минуту после входа в Twitch"))+
            (left.isEmpty()?QStringLiteral("\nОтписок не найдено"):QStringLiteral("\nОтписались:\n")+left.join('\n'));
        auto tell=card(QStringLiteral("Уведомление об отписке"),{choice("notify",QStringLiteral("Показывать"),notify,{{"window",QStringLiteral("В окне Studio")},{"windows",QStringLiteral("В окне Studio и уведомлением Windows")},{"none",QStringLiteral("Не показывать")}})},
            {action("saveNotify",QStringLiteral("Сохранить")),action("testNotify",QStringLiteral("Проверить"))},"notify");
        tell["text"]=QStringLiteral("На стрим, в чат и в оверлеи ничего не отправляется. Уведомление Windows зрители увидят, если вы показываете весь экран, а его звук попадёт в звук компьютера.");
        QJsonArray cards{people,tell};
        for(int i=int(sessions.size())-1;i>=0&&cards.size()<32;--i){
            const auto s=sessions.at(i).toObject();
            const auto sid=s.value("id").toString();
            const bool open=sid==openId;
            auto entry=card((s.value("endedAt").toDouble()>0?QString():QStringLiteral("В эфире   ·   "))+QDateTime::fromMSecsSinceEpoch(startOf(s)).toString("dd.MM.yyyy HH:mm")+"   ·   "+s.value("title").toString(),{},
                {action("details",open?QStringLiteral("Свернуть"):QStringLiteral("Подробно")),action("refreshClips",QStringLiteral("Обновить клипы"))},sid);
            entry["text"]=brief(s,now)+(open?"\n\n"+details(s):QString());
            cards.append(entry);
        }
        return {{"cards",cards},{"notice",!notice.isEmpty()?notice:sessions.isEmpty()?QStringLiteral("Статистика появится после первого эфира со входом в Twitch"):QStringLiteral("Локально • Studio")}};
    }
};
}
