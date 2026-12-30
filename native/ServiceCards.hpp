// The integration layer sends data only. Controls and allowed ranges live in Qt.
static QJsonArray serviceCards(const QString &page,const QJsonObject &state)
{
    QJsonArray cards,fields;
    const auto settings=state.value("settings").toObject();
    auto action=[](QString key,QString label){return QJsonObject{{"key",key},{"label",label}};};
    auto field=[&](QString key,QString label,QJsonValue val){
        auto obj=action(key,label);obj["value"]=val;return obj;
    };
    auto setting=[&](QString key,QString label,int low=0,int high=0){
        auto obj=field(key,label,settings.value(key));
        if(high){obj["min"]=low;obj["max"]=high;}
        return obj;
    };
    auto card=[&](QString title,QJsonArray inputs,QJsonArray actions,QString id={},QString link={}){
        QJsonObject obj{{"title",title},{"fields",inputs},{"actions",actions},{"id",id}};
        if(!link.isEmpty())obj["link"]=link;
        cards.append(obj);
    };
    const auto save=action("save",QStringLiteral("Сохранить"));
    if(page=="category"){
        fields.append(setting("enabled",QStringLiteral("Автосмена категории")));
        fields.append(setting("onlyLive",QStringLiteral("Только в эфире")));
        fields.append(setting("gameSeconds",QStringLiteral("Задержка игры, с"),0,1800));
        fields.append(setting("desktopSeconds",QStringLiteral("До «Общения», с"),0,1800));
        if(state.value("native").toBool())fields.append(setting("gameId",QStringLiteral("ID для всех игр (пусто — по списку ниже)")));
        else fields.append(setting("useProcesses",QStringLiteral("Учитывать процессы")));
        if(state.value("native").toBool()){
            fields.append(setting("sceneRules",QStringLiteral("Сцена=ID Twitch • через ;")));
            fields.append(setting("ignoreApps",QStringLiteral("Исключить .exe через запятую")));
        }
        fields.append(setting("announce",QStringLiteral("Объявлять в чате")));
        fields.append(setting("announceText",QStringLiteral("Текст сообщения")));
        auto title=state.value("title").toString();
        card(title.isEmpty()?QStringLiteral("Категория Twitch"):title,fields,{save,action("check",QStringLiteral("Проверить")),action("undo",QStringLiteral("Отменить смену"))});
    }else if(page=="shout"){
        fields.append(setting("autoRaid",QStringLiteral("После рейда")));
        fields.append(setting("announce",QStringLiteral("Писать в чат")));
        fields.append(setting("command",QStringLiteral("Команда")));
        fields.append(setting("text",QStringLiteral("Текст • {name} {login} {game}")));
        card(QStringLiteral("Рекомендовать канал"),{field("login",QStringLiteral("Логин Twitch"),"")},{action("send",QStringLiteral("Отправить"))});
        card(QStringLiteral("Автоматические шаут-ауты"),fields,{save});
    }else if(page=="clips"){
        fields.append(setting("enabled",QStringLiteral("Автомоменты")));
        fields.append(setting("clip",QStringLiteral("Публиковать клипы Twitch")));
        fields.append(setting("clipDuration",QStringLiteral("Длина клипа, с"),5,60));
        fields.append(setting("marker",QStringLiteral("Добавлять маркер")));
        fields.append(setting("replay",QStringLiteral("Сохранять повтор")));
        fields.append(setting("useMic",QStringLiteral("Учитывать микрофон")));
        if(state.value("native").toBool()){
            fields.append(setting("chatCommand",QStringLiteral("Команда клипа в чате для вас и модераторов")));
            fields.append(setting("micName",QStringLiteral("Микрофон")));
            fields.append(setting("loud",QStringLiteral("Громкая реакция")));
            fields.append(setting("hype",QStringLiteral("Активность чата")));
            fields.append(setting("event",QStringLiteral("Рейды, подарки и биты")));
            fields.append(setting("funny",QStringLiteral("Смех")));
            fields.append(setting("epic",QStringLiteral("Восторг")));
            fields.append(setting("scary",QStringLiteral("Испуг")));
            fields.append(setting("sad",QStringLiteral("Грусть")));
            fields.append(setting("words_funny",QStringLiteral("Свои слова смеха через запятую")));
            fields.append(setting("words_epic",QStringLiteral("Свои слова восторга")));
            fields.append(setting("words_scary",QStringLiteral("Свои слова испуга")));
            fields.append(setting("words_sad",QStringLiteral("Свои слова грусти")));
            fields.append(setting("words_clip",QStringLiteral("Свои фразы «сделай клип»")));
        }
        fields.append(setting("sensitivity",QStringLiteral("Чувствительность 1–10"),1,10));
        fields.append(setting("cooldown",QStringLiteral("Интервал, с"),20,3600));
        fields.append(setting("maxPerStream",QStringLiteral("Лимит за эфир"),1,500));
        if(state.value("native").toBool())card(QStringLiteral("Автоклипы и моменты"),fields,{save,action("testMoment",QStringLiteral("Проверить")),action("clipsImport",QStringLiteral("Взять из Stream Panel"))});
        else card(QStringLiteral("Автоклипы и моменты"),fields,{save});
    }else if(page=="tts"){
        fields.append(setting("enabled",QStringLiteral("Озвучивать сообщения")));
        fields.append(setting("volume",QStringLiteral("Громкость, %"),0,100));
        fields.append(setting("prefix",QStringLiteral("Префикс")));
        fields.append(setting("voiceCommand",QStringLiteral("Команда голоса")));
        if(state.value("native").toBool()){
            auto access=setting("accessLevel",QStringLiteral("Кому доступна озвучка"));
            access["options"]=QJsonObject{{"everyone",QStringLiteral("Всем")},{"followers",QStringLiteral("Фолловерам")},{"mods",QStringLiteral("Модераторам и стримеру")},{"subs",QStringLiteral("Подписчикам и модераторам")},{"vip",QStringLiteral("VIP и модераторам")}};
            fields.append(access);
            fields.append(setting("userCooldown",QStringLiteral("Пауза на зрителя, с"),0,3600));
            fields.append(setting("globalCooldown",QStringLiteral("Общая пауза, с"),0,600));
            fields.append(setting("modsBypassCooldown",QStringLiteral("Модераторы без паузы")));
            fields.append(setting("maxQueue",QStringLiteral("Лимит очереди"),1,200));
            fields.append(setting("delaySeconds",QStringLiteral("Задержка до озвучки, с"),0,120));
            fields.append(setting("syncModeration",QStringLiteral("Отменять удалённые сообщения")));
            fields.append(setting("readUsername",QStringLiteral("Произносить ник")));
            fields.append(setting("chime",QStringLiteral("Короткий сигнал перед сообщением")));
            fields.append(setting("removeLinks",QStringLiteral("Заменять адреса словом «ссылка»")));
            fields.append(setting("removeEmotes",QStringLiteral("Убирать эмоуты Twitch")));
            fields.append(setting("bannedWords",QStringLiteral("Блокировать фразы через запятую")));
            fields.append(setting("messageLimit",QStringLiteral("Лимит символов"),1,500));
            fields.append(setting("excludedUsers",QStringLiteral("Игнорировать ники через запятую")));
        }
        fields.append(setting("maxDuration",QStringLiteral("Длительность, с"),3,120));
        const auto queue=state.value("queue").toInt(),players=state.value("players").toInt();
        card(QStringLiteral("Очередь · %1    Плееры · %2").arg(queue).arg(players),{},
            {action("togglePause",state.value("paused").toBool()?QStringLiteral("Продолжить"):QStringLiteral("Пауза")),
             action("skip",QStringLiteral("Пропустить")),action("clear",QStringLiteral("Очистить"))},{},"http://127.0.0.1:3000/player");
        auto voice=setting("defaultVoice",QStringLiteral("Голос"));
        QJsonObject voices;
        for(const auto item:state.value("voices").toArray())voices.insert(item.toString(),item);
        voice["options"]=voices;
        fields.append(voice);
        card(QStringLiteral("Озвучка чата"),fields,{save});
        voice["key"]="voiceId";
        card(QStringLiteral("Проверка в эфире"),{field("text",QStringLiteral("Фраза"),""),voice},{action("say",QStringLiteral("В очередь"))});
    }else if(page=="deck"){
        const auto all=state.value("macros").toArray();
        if(state.value("native").toBool()){
            QJsonArray picks,samples{QJsonArray{"",QStringLiteral("Пустая кнопка")}};
            for(auto value:state.value("pages").toArray()){
                const auto page=value.toObject();
                QJsonArray tiles;
                for(auto item:all)if(item.toObject().value("page")==page.value("id")){tiles.append(item);picks.append(QJsonArray{item.toObject().value("id"),page.value("name").toString()+"   ·   "+item.toObject().value("name").toString()});}
                if(!tiles.isEmpty())cards.append(QJsonObject{{"title",page.value("name")},{"tiles",tiles}});
            }
            int index=0;
            for(auto name:state.value("templates").toArray())samples.append(QJsonArray{QString::number(index++),name});
            card(QStringLiteral("Новая кнопка"),{QJsonObject{{"key","sample"},{"label",QStringLiteral("Шаблон")},{"value",""},{"choices",samples}}},{action("new",QStringLiteral("Создать"))});
            if(!picks.isEmpty())card(QStringLiteral("Изменить кнопку"),{QJsonObject{{"key","pick"},{"label",QStringLiteral("Кнопка")},{"value",""},{"choices",picks}}},{action("edit",QStringLiteral("Изменить")),action("remove",QStringLiteral("Удалить")),action("deckCopy",QStringLiteral("Дублировать")),action("deckBack",QStringLiteral("← Раньше")),action("deckNext",QStringLiteral("Позже →"))});
            card(QStringLiteral("Резервная копия"),{},{action("deckExport",QStringLiteral("Сохранить в файл")),action("deckImport",QStringLiteral("Загрузить из файла")),action("restoreHidden",QStringLiteral("Вернуть удалённые"))});
        }else for(auto item:all){
            auto m=item.toObject();
            QJsonArray actions{action("run",QStringLiteral("Выполнить"))};
            card(m.value("name").toString()+"  "+m.value("key").toString(),{},actions,m.value("id").toString());
        }
    }else if(page=="donate"){
        for(auto item:state.value("goals").toArray()){
            const auto goal=item.toObject();
            const auto id=goal.value("goalId").toString();
            const auto title=goal.value("title").toString();
            const auto header=QStringLiteral("%1   ·   %2 / %3 %4").arg(title,goal.value("total").toVariant().toString(),goal.value("target").toVariant().toString(),goal.value("currency").toString());
            QJsonArray rows{field("title",QStringLiteral("Название"),title),field("target",QStringLiteral("План"),goal.value("target"))};
            QJsonArray buttons{save};
            if(state.value("native").toBool()){
                rows.append(field("amount",QStringLiteral("Ручной взнос"),0));
                buttons.append(action("manual",QStringLiteral("Зачислить взнос")));
            }
            card(header,rows,buttons,id,
                "http://localhost:3777/overlay?goal="+QString::fromLatin1(QUrl::toPercentEncoding(id)));
        }
    }
    return cards;
}
