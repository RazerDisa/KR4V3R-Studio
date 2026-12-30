// Qt main thread is the sole writer. Mobile clients and browser overlays receive snapshots.
class StudioCounters {
    QString root;
    bool primary=false;
    QJsonObject update(QString page,QString op,QString id,QJsonObject p,qint64 now){
        const bool timer=page=="timers";
        auto error=[](QString message){return QJsonObject{{"error",message}};};
        if(!timer&&page!="goals")return error("Unknown collection");
        const auto path=root+"/"+page+".json";
        QFile file(path);
        QJsonArray rows,events;
        QJsonValue result;
        if(file.exists()){
            if(!file.open(QIODevice::ReadOnly))return error(file.errorString());
            const auto doc=QJsonDocument::fromJson(file.readAll());
            if(!doc.isArray())return error(QStringLiteral("Ошибка чтения ")+page+".json");
            rows=doc.array();file.close();
        }
        const auto original=rows;
        auto number=[](QJsonValue v,double fallback=0.0){
            bool valid=false;
            const double n=v.toVariant().toString().replace(',','.').toDouble(&valid);
            return valid&&std::isfinite(n)?n:fallback;
        };
        auto setValue=[&](QJsonObject &g,double value){
            const auto target=g.value("target").toDouble();
            const auto prev=g.value("value").toDouble();
            g["value"]=std::floor(qBound(-1.e9,value,1.e9)*100+0.5)/100;
            if(g.value("kind")=="goal"&&prev<target&&target>0&&g.value("value").toDouble()>=target)events.append(g);
        };
        int index=-1;
        for(int i=0;i<rows.size();++i){
            auto row=rows.at(i).toObject();
            if(row.value("id").toString().isEmpty())return error(QStringLiteral("Повреждён идентификатор"));
            if(timer&&row.value("status")=="running"&&row.value("endsAt").toInteger()<=now){
                row["status"]="done";row["left"]=0;row["doneAt"]=row.value("endsAt");
                if(op!="init")events.append(row);
                rows[i]=row;
            }
            if(!timer&&(op=="event"||op=="totals")){
                const auto source=row.value("source").toString(),kind=p.value("kind").toString();
                if(op=="totals"){
                    if((source=="followers"||source=="subscribers")&&p.value(source).isDouble())setValue(row,number(p.value(source)));
                }else{
                    double step=0;
                    if(kind=="follow"&&(source=="follows"||source=="followers"))step=1;
                    if((source=="subs"||source=="subscribers")&&(kind=="sub"||kind=="gift"))step=kind=="gift"?number(p.value("amount"),1):1;
                    if(kind=="resub"&&source=="subs")step=1;
                    if(kind=="cheer"&&source=="bits")step=number(p.value("amount"));
                    if(step>0)setValue(row,row.value("value").toDouble()+step);
                }
                rows[i]=row;
            }
            if(id.isEmpty()&&!timer?row.value("name").toString().compare(p.value("name").toString().simplified(),Qt::CaseInsensitive)==0:row.value("id")==id)index=i;
        }
        if(!op.isEmpty()&&op!="init"&&op!="tick"&&op!="event"&&op!="totals"){
            const bool create=op==(timer?"add":"create");
            if(create){
                if(rows.size()>=50)return error(QStringLiteral("Достигнут лимит в 50 записей"));
                id=QUuid::createUuid().toString(QUuid::WithoutBraces);
                if(!timer)id=id.left(8);
                index=int(rows.size());rows.append(QJsonObject{{"id",id}});
            }
            if(index<0)return error(QStringLiteral("Запись не найдена"));
            auto row=rows.at(index).toObject();
            if(op==(timer?"remove":"delete"))rows.removeAt(index);
            else if(op=="move"){
                const int dest=index+(number(p.value("dir"))<0?-1:1);
                if(dest>=0&&dest<rows.size()){rows.removeAt(index);rows.insert(dest,row);}
            }else if(timer){
                bool running=row.value("status")=="running";
                auto reset=[&](){row["status"]="idle";row["left"]=row.value("duration");row["doneAt"]=QJsonValue();row["endsAt"]=QJsonValue();};
                auto start=[&](qint64 left){row["endsAt"]=now+left;row["status"]="running";row["doneAt"]=QJsonValue();};
                if(create||op=="update"){
                    auto label=p.value("name").toString().trimmed().left(40);
                    if(!label.isEmpty()||create)row["name"]=label.isEmpty()?QStringLiteral("Таймер %1").arg(index+1):label;
                    if(create||(!p.value("minutes").isNull()&&p.contains("minutes"))){
                        const auto minutes=number(p.value("minutes"));
                        if(minutes<=0)return error(QStringLiteral("Укажите время в минутах"));
                        const auto duration=qRound64(qBound(0.05,minutes,1440.0)*60000);
                        row["duration"]=duration;reset();
                        if(create?p.value("start").toBool(true):running)start(duration);
                    }
                    if(create)result=id;
                }else if(op=="reset")reset();
                else if(op=="toggle"||op=="pause"||op=="start"){
                    if(running&&op!="start"){
                        row["left"]=row.value("endsAt").toInteger()-now;row["status"]="paused";row["endsAt"]=QJsonValue();
                    }else if(!running&&op!="pause"){
                        const auto left=row.value("left").toInteger();
                        start(left>0?left:row.value("duration").toInteger());
                    }
                }else if(op=="adjust"){
                    const auto delta=qRound64(qBound(-1440.,number(p.value("delta")),1440.)*60000);
                    if(running)row["endsAt"]=qMax(now+1000,row.value("endsAt").toInteger()+delta);
                    else if(row.value("status")=="done"){if(delta>0)start(delta);}
                    else row["left"]=qMax<qint64>(1000,row.value("left").toInteger()+delta);
                }else return error("Unknown timer action");
                rows[index]=row;
            }else{
                if(create||op=="update"){
                    const auto patch=create?p:p.value("patch").toObject();
                    if(create||patch.contains("name")){
                        auto label=patch.value("name").toString().simplified().left(60);
                        if(label.isEmpty())return error(QStringLiteral("Введите название"));
                        for(int i=0;i<rows.size();++i)if(i!=index&&!rows.at(i).toObject().value("name").toString().compare(label,Qt::CaseInsensitive))return error(QStringLiteral("Название занято"));
                        row["name"]=label;
                    }
                    if(create||patch.contains("kind"))row["kind"]=patch.value("kind")=="goal"?"goal":"counter";
                    if(create||patch.contains("source")){
                        const auto source=patch.value("source").toString();
                        row["source"]=QStringList{"manual","follows","subs","bits","followers","subscribers"}.contains(source)?source:QStringLiteral("manual");
                    }
                    if(create||patch.contains("target"))row["target"]=qMax(0.,number(patch.value("target")));
                    if(row.value("kind")=="goal"&&row.value("target").toDouble()<=0)return error(QStringLiteral("Укажите план"));
                    if(create){row["createdAt"]=now;row["value"]=number(patch.value("value"));}
                    else if(patch.contains("value"))setValue(row,number(patch.value("value")));
                    result=row;
                }else{
                    if(op=="set")setValue(row,number(p.value("value")));
                    else if(op=="add")setValue(row,row.value("value").toDouble()+number(p.value("step"),1));
                    else if(op=="reset")row["value"]=0;
                    else return error("Unknown goal action");
                    result=row.value("value");
                }
                rows[index]=row;
            }
        }
        const bool changed=rows!=original;
        if(changed){
            QSaveFile out(path);
            const auto bytes=QJsonDocument(rows).toJson();
            if(!QDir().mkpath(root)||!out.open(QIODevice::WriteOnly)||out.write(bytes)!=bytes.size()||!out.commit())
                return error(QStringLiteral("Не удалось сохранить ")+page+".json");
        }
        if(timer)for(int i=0;i<rows.size();++i){
            auto row=rows.at(i).toObject();
            if(row.value("status")=="running")row["left"]=row.value("endsAt").toInteger()-now;
            else row["endsAt"]=QJsonValue();
            rows[i]=row;
        }
        return {{"page",page},{"rows",rows},{"events",events},{"changed",changed},{"result",result}};
    }

    QTimer alarm;
    QPointer<QProcess> bridge;
public:
    std::function<void(QString)> timeUp;           // name of the finished timer
    explicit StudioCounters(QString path,bool live=false):root(path),primary(live){
        alarm.setSingleShot(true);
        QObject::connect(&alarm,&QTimer::timeout,&alarm,[this](){run("timers","tick");});
        run("timers","init");
        run("goals","init");
    }
    void attach(QProcess *worker){bridge=worker;}
    QJsonObject run(QString page,QString op={},QString id={},QJsonObject p={},int seq=0){
        auto msg=update(page,op,id,p,QDateTime::currentMSecsSinceEpoch());
        if(page=="timers"&&!msg.contains("error")){
            alarm.stop();
            for(auto item:msg.value("rows").toArray()){
                const auto row=item.toObject();
                if(row.value("status")!="running")continue;
                const int ms=int(qBound(qint64(1),row.value("endsAt").toInteger()-QDateTime::currentMSecsSinceEpoch(),qint64(60000)));
                if(!alarm.isActive()||alarm.remainingTime()>ms)alarm.start(ms);
            }
        }
        if(bridge&&bridge->state()==QProcess::Running&&(seq||msg.value("changed").toBool())){
            msg["seq"]=seq;msg["page"]=page;
            bridge->write("COUNTERS "+QJsonDocument(msg).toJson(QJsonDocument::Compact)+'\n');
        }
        if(primary)StudioNative::feed().publish(page,msg);
        if(page=="timers"&&op!="init"&&timeUp)for(const auto row:msg.value("events").toArray())timeUp(row.toObject().value("name").toString());
        return msg;
    }
};
static StudioCounters &counters(){
    static StudioCounters model(QCoreApplication::applicationDirPath()+"/../../config/studio-services/panel/data",true);
    return model;
}
static QJsonObject counterCards(QString key,QString op,QString id,QJsonObject fields,StudioCounters *model=nullptr){
    const bool timer=key=="timers";
    if(timer&&op=="adjust")fields["delta"]=1;
    if(!timer&&op=="update")fields=QJsonObject{{"patch",fields}};
    auto state=(model?*model:counters()).run(key,op,id,fields);
    if(state.contains("error"))return state;
    auto action=[](QString k,QString title){return QJsonObject{{"key",k},{"label",title}};};
    auto field=[&](QString k,QString label,QJsonValue value,QJsonObject options=QJsonObject{}){
        auto f=action(k,label);f["value"]=value;f["options"]=options;return f;
    };
    QJsonArray rows{field("name",QStringLiteral("Название"),QStringLiteral(""))};
    if(timer){
        rows.append(field("minutes",QStringLiteral("Минуты"),5));
        rows.append(field("start",QStringLiteral("Запустить сразу"),true));
    }else{
        rows.append(field("kind",QStringLiteral("Тип"),"goal",{{"goal",QStringLiteral("Цель")},{"counter",QStringLiteral("Счётчик")}}));
        rows.append(field("source",QStringLiteral("Источник"),"manual",{{"manual",QStringLiteral("Вручную")},{"follows",QStringLiteral("Новые фолловеры")},{"subs",QStringLiteral("Подписки")},{"bits",QStringLiteral("Биты")},{"followers",QStringLiteral("Всего фолловеров")},{"subscribers",QStringLiteral("Всего подписчиков")}}));
        rows.append(field("target",QStringLiteral("План"),100));
        rows.append(field("value",QStringLiteral("Начальное значение"),0));
    }
    QJsonArray cards{QJsonObject{{"title",timer?QStringLiteral("Новый таймер"):QStringLiteral("Новая цель или счётчик")},{"fields",rows},{"actions",QJsonArray{action(timer?"add":"create",QStringLiteral("Создать"))}}}};
    for(const auto item:state.value("rows").toArray()){
        const auto row=item.toObject();
        auto title=row.value("name").toString();
        QJsonObject card{{"id",row.value("id")},{"link",QStringLiteral("http://127.0.0.1:3000/")+(timer?"timer":"goal")+".html?name="+QString::fromLatin1(QUrl::toPercentEncoding(title))}};
        QJsonArray buttons;
        if(timer){
            const bool running=row.value("status")=="running";
            card["left"]=row.value("left");card["running"]=running;
            buttons.append(action("toggle",running?QStringLiteral("Пауза"):QStringLiteral("Старт")));
            buttons.append(action("adjust",QStringLiteral("+1 мин")));
        }else{
            title+="   ·   "+row.value("value").toVariant().toString();
            QJsonArray inputs{field("value",QStringLiteral("Значение"),row.value("value"))};
            if(row.value("kind")=="goal"){
                title+=" / "+row.value("target").toVariant().toString();
                inputs.append(field("target",QStringLiteral("План"),row.value("target")));
            }
            card["fields"]=inputs;
            buttons.append(action("update",QStringLiteral("Применить")));
            buttons.append(action("add","+1"));
        }
        buttons.append(action("reset",QStringLiteral("Сбросить")));
        buttons.append(action(timer?"remove":"delete",QStringLiteral("Удалить")));
        card["title"]=title;card["actions"]=buttons;
        cards.append(card);
    }
    return {{"cards",cards}};
}
