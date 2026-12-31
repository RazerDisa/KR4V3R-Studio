#pragma once
#include <QJsonObject>
#include <QRegularExpression>
#include <QSet>
#include <QStringList>
// Which chat messages are not shown in the overlays: bots and the answers of the streamer's own projects.
// The answers are known by their words, because they are often sent from the account of the streamer.
namespace StudioChat {
// Invisible characters and "@name, " in front of an answer are not a part of it.
inline QString plainText(QString text){
    static const QRegularExpression hidden(QStringLiteral("[\\p{Cf}\\x{034f}\\x{fe0e}\\x{fe0f}]"),QRegularExpression::UseUnicodePropertiesOption);
    return text.remove(hidden).trimmed();
}
// Familiars (Live_el): the same beginnings as in its own chat overlay, chat.html.
inline bool familiarAnswer(const QString &text){
    static const QRegularExpression mention(QStringLiteral("^(?:@\\w{1,25}(?:\\s*[,:]\\s*|\\s+))+"),QRegularExpression::UseUnicodePropertiesOption);
    static const QStringList starts{
        QStringLiteral("📖 Летопись · "),QStringLiteral("🔮 Лунный маяк · "),QStringLiteral("📜 Квест · "),
        QStringLiteral("🐾 Королевство фамильяров."),QStringLiteral("🐾 !мойфамильяр "),QStringLiteral("🎭 !спать/"),QStringLiteral("💰 !статистика/"),
        QStringLiteral("👑 !стиль фонарик "),QStringLiteral("⚔ !атака/"),QStringLiteral("🛡 Стример и модераторы могут вызвать "),
        QStringLiteral("🐾 Твой фамильяр — "),QStringLiteral("🌙 Твой фамильяр — "),QStringLiteral("🐾 Твой фамильяр проснулся."),
        QStringLiteral("🐾 Твой фамильяр уже бодрствует."),QStringLiteral("🐾 Уровень: "),QStringLiteral("🐾 Используй !"),QStringLiteral("🐾 Фамильяр @"),
        QStringLiteral("🎵 Массовый танец: "),QStringLiteral("⚔ Массовая атака: "),QStringLiteral("⚔ Нет активного рейда."),
        QStringLiteral("⚔ Сейчас нет активного босса!"),QStringLiteral("✨ Ультимативную способность можно использовать "),
        QStringLiteral("⏳ Ультимативная способность ещё восстанавливается!"),QStringLiteral("⏳ Фамильяр ещё сыт!"),
        QStringLiteral("🍓 Фамильяр покормлен!"),QStringLiteral("🍓 Недостаточно золота: нужно "),
        QStringLiteral("🎒 Ранее приобретённые украшения — "),QStringLiteral("✨ Аксессуар снят."),QStringLiteral("👑 Такого украшения нет."),
        QStringLiteral("🪙 Для «"),QStringLiteral("🛍 Куплен и надет предмет «"),QStringLiteral("✨ Повторно надет предмет «"),
        QStringLiteral("🪙 Используй !"),QStringLiteral("🪙 Нельзя переводить золото самому себе."),QStringLiteral("🪙 Получатель не найден "),
        QStringLiteral("🪙 Недостаточно золота. Баланс:"),QStringLiteral("🪙 Перевод невозможен:"),QStringLiteral("🪙 Передано "),
        QStringLiteral("🪙 Фамильяр не найден "),QStringLiteral("🪙 Начисление невозможно:"),QStringLiteral("⛔ Команда доступна только "),
        QStringLiteral("👑 Используй !"),QStringLiteral("👑 Фамильяр не найден "),
        QStringLiteral("⚔ Начался рейд! Босс — «"),QStringLiteral("🏆 Рейд завершён! Босс «"),QStringLiteral("⌛ Рейд завершён. Босс «")};
    static const QRegularExpression about(QStringLiteral("^(?:🐾 @\\w+: уровень |👑 @\\w+: уровень изменён с |🪙 @\\w+: начислено )"),
        QRegularExpression::UseUnicodePropertiesOption|QRegularExpression::CaseInsensitiveOption);
    auto body=text;body.remove(mention);
    for(const auto &start:starts)if(body.startsWith(start))return true;
    return about.match(body).hasMatch();
}
// KR4V3R Music (twitch-music-requests): commands.js, channel.js, resolver.js, playlists.js, twitch/index.js.
inline bool musicAnswer(const QString &text){
    const auto options=QRegularExpression::UseUnicodePropertiesOption|QRegularExpression::DotMatchesEverythingOption;
    static const QSet<QString> exact{QStringLiteral("Сейчас ничего не играет."),QStringLiteral("Очередь пуста."),QStringLiteral("Нечего пропускать."),
        QStringLiteral("Заказы музыки открыты! 🎵"),QStringLiteral("Заказы музыки закрыты.")};
    static const QRegularExpression notice(QStringLiteral(
        "^(?:🎵 KR4V3R music — |🎵 Проверка: бот заказа музыки|Сейчас играет: .+ — .+ \\((?:фоновый плейлист|заказал\\(а\\) )|В очереди \\d+: 1\\. "
        "|Пропущено: .+ — |Заказы музыки уже (?:открыты|закрыты)\\.|Очередь очищена, баллы за |Фоновый плейлист (?:уже )?(?:включён|выключен)"
        "|Заказ музыки — награда «|⏭ @\\S+ пропустил\\(а\\) «)"),options);
    static const QRegularExpression refund(QStringLiteral("^@[^,\\s]+, .+\\. Баллы (?:возвращены|вернутся)\\.$"),options);
    static const QRegularExpression answer(QStringLiteral(
        "^@[^,\\s]+, (?:добавлено: .+ — |добавлено \\d+ тр\\. из «|ваш трек «|удалено из очереди: |ваших треков в очереди нет\\."
        "|музыку заказывают через награду «|заказывать музыку (?:командой|могут) |напишите \\S*sr и ссылку на трек|следующий заказ можно через "
        "|заказы сейчас закрыты\\.|очередь переполнена \\(|у вас уже \\d+ трек\\(а\\) в очереди|пришлите ссылку на трек |поддерживаются ссылки на треки "
        "|вам запрещено заказывать музыку|этот трек (?:запрещён правилами канала|нельзя заказать)|эту версию может добавить только модератор"
        "|треки «.+» запрещены на этом канале|у видео «.+» мало просмотров|трек «.+» слишком длинный \\(|в тексте песни «|текст песни «.+» не удалось проверить"
        "|«.+» (?:недоступен для прослушивания|уже в очереди|запрещён на этом канале|с пометкой 18\\+|нельзя включить:)"
        "|трек(?: по ссылке(?: VK)?)? не найден\\.|плейлист не найден\\.|можно заказать только один трек|видео YouTube не найдено|заказ с YouTube не настроен"
        "|исчерпан дневной лимит запросов YouTube|ключ YouTube API |YouTube не (?:отдал плейлист|настроен)|музыкальные сервисы не отвечают"
        "|(?:Яндекс Музыка|VK|YouTube) не отвечает|ссылки VK не работают|токен (?:VK|Яндекс) |VK (?:временно ограничил|требует подтвердить|не даёт доступ|отказал:|не настроен)"
        "|фоновый плейлист не |в эту награду нужна ссылка на плейлист|плейлисты заказываются через награду|заказ плейлистов на этом канале"
        "|это не ссылка на плейлист|в «.+» нет треков, которые|сейчас ничего не играет\\.|фоновые треки пропускать нельзя)"),options);
    return exact.contains(text)||notice.match(text).hasMatch()||refund.match(text).hasMatch()||answer.match(text).hasMatch();
}
inline QSet<QString> ownBots(const QString &list){
    static const QRegularExpression gap("[\\s,;]+");
    QSet<QString> out;
    for(auto name:list.toLower().split(gap,Qt::SkipEmptyParts)){
        name.remove('@');const auto slash=name.lastIndexOf('/');if(slash>=0)name=name.mid(slash+1);   // a link to the channel works too
        if(!name.isEmpty())out.insert(name);
    }
    return out;
}
inline bool isBot(const QString &login,const QString &name,const QString &own){
    static const QSet<QString> bots{"nightbot","streamelements","streamlabs","moobot","fossabot","wizebot","deepbot","phantombot","botisimo","coebot","ankhbot","vivbot","sery_bot","botrixoficial","kofistreambot","creatisbot","own3d","soundalerts","streamlootsbot","blerp","pokemoncommunitygame","frostytoolsdotcom","commanderroot","stay_hydrated_bot","songlistbot","buttsbot","dixperbot","pretzelrocks","tangiabot","supibot","streamstickers","playwithviewers","lolrankbot","tipeeestreambot","donationalerts","memealerts","electricallongboard","drapsnatt","lurxx","regressz","aliceydra","anotherttvviewer","streamholics","mixitupbot","firebot","botbear1110","potatbotat"};
    if(bots.contains(login)||login.endsWith("bot"))return true;
    if(own.trimmed().isEmpty())return false;
    const auto mine=ownBots(own);return mine.contains(login)||mine.contains(name.toLower());
}
inline bool skipped(const QString &login,const QString &name,const QString &text,const QJsonObject &prefs){
    if(prefs.value("hideBots").toBool(true)&&isBot(login,name,prefs.value("bots").toString()))return true;
    if(!prefs.value("hideProjects").toBool(true))return false;
    const auto body=plainText(text);return familiarAnswer(body)||musicAnswer(body);
}
}
