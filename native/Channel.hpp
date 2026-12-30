// Channel management: title and category, polls, predictions, bans and channel point rewards.
namespace StudioChannel {
class Channel {
    QString chosenTitle,chosenWinner;
public:
    QJsonObject info,votes;
    QJsonArray games,rewards;
    std::function<QString(QString,QJsonObject)> call;    // empty string or the reason of refusal
    std::function<void()> onChange;
    bool receive(const QJsonObject &m){
        if(m.contains("info")){info=m.value("info").toObject();return true;}
        bool mine=true;
        if(m.contains("votesState"))votes=m.value("votesState").toObject();
        else if(m.contains("games"))games=m.value("games").toArray();
        else if(m.contains("rewards"))rewards=m.value("rewards").toArray();
        else mine=false;
        if(mine&&onChange)onChange();
        return mine;
    }
    static QJsonObject rewardArgs(const QJsonObject &f){
        return {{"title",f.value("title").toString()},{"cost",f.value("cost").toInt(1)},{"prompt",f.value("prompt").toString()},{"input",f.value("input").toBool()},
            {"enabled",f.value("enabled").toBool(true)},{"paused",f.value("paused").toBool()},{"cooldown",f.value("cooldown").toInt()}};
    }
    QJsonObject section(const QString &op,const QString &id,const QJsonObject &f){
        using namespace StudioCards;
        QString problem,notice;
        auto run=[&](QString command,QJsonObject args,QString done){problem=call(command,args);notice=done;};
        const auto sent=QStringLiteral("Отправлено в Twitch");
        const auto poll=votes.value("poll").toObject(),prediction=votes.value("prediction").toObject();
        if(op=="load"){for(const auto what:{"info","votes","rewards"})if(problem.isEmpty())problem=call(what,{});notice=QStringLiteral("Загружаю данные канала…");}
        else if(op=="setTitle"){
            if(f.value("title").toString().trimmed().isEmpty())return failure(QStringLiteral("Введите название трансляции"));
            run("title",{{"text",f.value("title")}},sent);
            if(problem.isEmpty())info["title"]=f.value("title");
        }else if(op=="find"){
            if(f.value("query").toString().trimmed().isEmpty())return failure(QStringLiteral("Введите название категории"));
            run("games",{{"text",f.value("query")}},QStringLiteral("Ищу категорию…"));
        }else if(op=="setGame"){
            const auto game=f.value("game").toString();
            if(game.isEmpty())return failure(QStringLiteral("Сначала найдите категорию"));
            run("setGame",{{"game",game}},sent);
            if(problem.isEmpty())for(const auto g:games)if(g.toObject().value("id")==game)info["game"]=g.toObject().value("name");
        }else if(op=="pollCreate"||op=="predictionCreate"){
            QStringList rows;
            for(const auto &part:f.value("rows").toString().split(';'))if(!part.trimmed().isEmpty())rows<<part.trimmed();
            if(f.value("title").toString().trimmed().isEmpty())return failure(QStringLiteral("Введите вопрос"));
            if(rows.size()<2)return failure(QStringLiteral("Нужно минимум два варианта через точку с запятой"));
            const int most=op=="pollCreate"?5:10;
            if(rows.size()>most)return failure(QStringLiteral("Вариантов может быть не больше %1").arg(most));
            for(const auto &row:rows)if(row.size()>25)return failure(QStringLiteral("Вариант длиннее 25 символов • ")+row);
            run(op,{{"text",f.value("title")},{"rows",QJsonArray::fromStringList(rows)},{"seconds",f.value("seconds").toInt(120)},{"points",f.value("points").toInt()}},sent);
        }else if(op=="pollEnd"||op=="pollCancel")run("pollEnd",{{"id",poll.value("id")},{"status",op=="pollEnd"?"TERMINATED":"ARCHIVED"}},sent);
        else if(op=="predictionLock"||op=="predictionCancel")run("predictionEnd",{{"id",prediction.value("id")},{"status",op=="predictionLock"?"LOCKED":"CANCELED"}},sent);
        else if(op=="predictionResolve"){
            if(f.value("winner").toString().isEmpty())return failure(QStringLiteral("Выберите победивший исход"));
            run("predictionEnd",{{"id",prediction.value("id")},{"status","RESOLVED"},{"winner",f.value("winner")}},sent);
        }else if(op=="say"||op=="notice"){
            if(f.value("text").toString().trimmed().isEmpty())return failure(QStringLiteral("Введите сообщение"));
            run(op=="say"?"announce":"notice",{{"text",f.value("text").toString().trimmed()},{"color",f.value("color").toString("primary")}},sent);
        }else if(op=="modeOn"||op=="modeOff"){
            run("chatMode",{{"mode",f.value("mode").toString("emote")},{"choice",op=="modeOn"?"on":"off"},{"seconds",f.value("wait").toInt(30)},{"minutes",f.value("follow").toInt()}},sent);
        }else if(op=="clearChat")run("clearChat",{},sent);
        else if(op=="ad")run("ad",{{"length",f.value("length").toString("30").toInt()}},QStringLiteral("Реклама запрошена"));
        else if(op=="ban"||op=="timeout"||op=="unban"){
            const auto login=f.value("login").toString().trimmed().toLower().remove('@');
            if(!QRegularExpression("^[a-z0-9_]{1,25}$").match(login).hasMatch())return failure(QStringLiteral("Укажите логин Twitch латиницей"));
            run(op=="unban"?"unban":"ban",{{"login",login},{"text",f.value("reason")},{"seconds",op=="timeout"?qMax(1,f.value("minutes").toInt(10))*60:0}},sent);
        }else if(op=="rewardSave"){
            if(f.value("title").toString().trimmed().isEmpty())return failure(QStringLiteral("Введите название награды"));
            auto args=rewardArgs(f);if(!id.isEmpty())args["rewardId"]=id;
            run("rewardSave",args,sent);
        }else if(op=="rewardDelete")run("rewardDelete",{{"rewardId",id}},sent);
        if(!problem.isEmpty())return failure(problem);
        QList<QPair<QString,QString>> found{{"",games.isEmpty()?QStringLiteral("Сначала нажмите «Найти»"):QStringLiteral("Выберите")}};
        for(const auto g:games)found.append({g.toObject().value("id").toString(),g.toObject().value("name").toString()});
        const auto game=info.value("game").toString();
        QJsonArray cards{card(info.value("live").toBool()?QStringLiteral("В эфире   ·   зрителей: %1").arg(info.value("viewers").toInt()):QStringLiteral("Трансляция"),
            {field("title",QStringLiteral("Название"),info.value("title").toString())},{action("setTitle",QStringLiteral("Изменить название")),action("load",QStringLiteral("Загрузить с Twitch"))}),
            card(QStringLiteral("Категория")+(game.isEmpty()?QString():"   ·   "+game),{field("query",QStringLiteral("Найти"),""),choice("game",QStringLiteral("Найдено"),found.size()>1?found.at(1).first:"",found)},
                {action("find",QStringLiteral("Найти")),action("setGame",QStringLiteral("Поставить"))})};
        auto results=[](const QJsonObject &vote){
            QStringList rows;
            for(const auto o:vote.value("options").toArray())rows<<o.toObject().value("title").toString()+": "+QString::number(o.toObject().value("amount").toInteger());
            return vote.value("title").toString()+"   ·   "+rows.join(QStringLiteral(" / "));
        };
        if(poll.value("status")=="ACTIVE")cards.append(card(QStringLiteral("Опрос идёт   ·   ")+results(poll),{},{action("pollEnd",QStringLiteral("Завершить и показать")),action("pollCancel",QStringLiteral("Убрать опрос")),action("load",QStringLiteral("Обновить"))}));
        else cards.append(card(QStringLiteral("Новый опрос"),{field("title",QStringLiteral("Вопрос"),""),field("rows",QStringLiteral("Варианты через ;"),""),number("seconds",QStringLiteral("Длится, с"),120,15,1800),
            number("points",QStringLiteral("Доп. голос за баллы (0 — нет)"),0,0,1000000)},{action("pollCreate",QStringLiteral("Запустить опрос"))}));
        const auto state=prediction.value("status").toString();
        if(state=="ACTIVE"||state=="LOCKED"){
            QList<QPair<QString,QString>> outcomes{{"",QStringLiteral("Выберите исход")}};
            for(const auto o:prediction.value("options").toArray())outcomes.append({o.toObject().value("id").toString(),o.toObject().value("title").toString()});
            QJsonArray buttons{action("predictionResolve",QStringLiteral("Выплатить победителям"))};
            if(state=="ACTIVE")buttons.append(action("predictionLock",QStringLiteral("Закрыть ставки")));
            buttons.append(action("predictionCancel",QStringLiteral("Отменить и вернуть баллы")));
            cards.append(card((state=="ACTIVE"?QStringLiteral("Прогноз идёт   ·   "):QStringLiteral("Ставки закрыты   ·   "))+results(prediction),{choice("winner",QStringLiteral("Победил"),"",outcomes)},buttons));
        }else cards.append(card(QStringLiteral("Новый прогноз"),{field("title",QStringLiteral("Вопрос"),""),field("rows",QStringLiteral("Исходы через ;"),""),number("seconds",QStringLiteral("Приём ставок, с"),120,30,1800)},
            {action("predictionCreate",QStringLiteral("Запустить прогноз"))}));
        cards.append(card(QStringLiteral("Сообщение в чат"),{field("text",QStringLiteral("Текст"),""),choice("color",QStringLiteral("Цвет объявления"),"primary",{{"primary",QStringLiteral("Как у канала")},{"blue",QStringLiteral("Синий")},{"green",QStringLiteral("Зелёный")},{"orange",QStringLiteral("Оранжевый")},{"purple",QStringLiteral("Фиолетовый")}})},
            {action("say",QStringLiteral("Отправить")),action("notice",QStringLiteral("Объявление"))}));
        cards.append(card(QStringLiteral("Режимы чата"),{choice("mode",QStringLiteral("Режим"),"emote",{{"emote",QStringLiteral("Только смайлы")},{"followers",QStringLiteral("Только фолловеры")},{"slow",QStringLiteral("Медленный")},{"subs",QStringLiteral("Только подписчики")},{"unique",QStringLiteral("Без повторов")}}),
            number("wait",QStringLiteral("Медленный режим, с"),30,3,120),number("follow",QStringLiteral("Фолловер не меньше, мин"),0,0,129600)},
            {action("modeOn",QStringLiteral("Включить")),action("modeOff",QStringLiteral("Выключить")),action("clearChat",QStringLiteral("Очистить чат"))}));
        cards.append(card(QStringLiteral("Реклама"),{choice("length",QStringLiteral("Длина"),"30",{{"30",QStringLiteral("30 секунд")},{"60",QStringLiteral("1 минута")},{"90",QStringLiteral("1,5 минуты")},{"120",QStringLiteral("2 минуты")},{"150",QStringLiteral("2,5 минуты")},{"180",QStringLiteral("3 минуты")}})},
            {action("ad",QStringLiteral("Запустить рекламу"))}));
        cards.append(card(QStringLiteral("Модерация"),{field("login",QStringLiteral("Логин зрителя"),""),number("minutes",QStringLiteral("Тайм-аут, мин"),10,1,20160),field("reason",QStringLiteral("Причина"),"")},
            {action("timeout",QStringLiteral("Тайм-аут")),action("unban",QStringLiteral("Разбанить")),action("ban",QStringLiteral("Забанить"))}));
        auto rewardFields=[](const QJsonObject &r,bool existing){
            QJsonArray rows{field("title",QStringLiteral("Название"),r.value("title").toString()),number("cost",QStringLiteral("Цена, баллов"),r.value("cost").toInt(100),1,1000000000),
                field("prompt",QStringLiteral("Подсказка"),r.value("prompt").toString()),field("input",QStringLiteral("Зритель вводит текст"),r.value("input").toBool()),
                number("cooldown",QStringLiteral("Пауза между активациями, с"),r.value("cooldown").toInt(),0,604800),field("enabled",QStringLiteral("Включена"),r.value("enabled").toBool(true))};
            if(existing)rows.append(field("paused",QStringLiteral("На паузе"),r.value("paused").toBool()));
            return rows;
        };
        cards.append(card(QStringLiteral("Новая награда за баллы"),rewardFields({},false),{action("rewardSave",QStringLiteral("Создать награду"))}));
        for(const auto value:rewards){
            const auto r=value.toObject();
            // Twitch lets an application change only the rewards it has created.
            if(r.value("own").toBool())cards.append(card(QStringLiteral("Награда   ·   ")+r.value("title").toString(),rewardFields(r,true),{action("rewardSave",QStringLiteral("Сохранить")),action("rewardDelete",QStringLiteral("Удалить"))},r.value("id").toString()));
        }
        return {{"cards",cards},{"notice",notice}};
    }
};
}
