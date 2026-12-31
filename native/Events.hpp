// Channel events of the current session: who followed, subscribed, raided or used a reward.
// Rewards made by Studio wait here for the streamer: done, or the points go back.
namespace StudioEvents {
class Feed {
    QJsonArray rows;                       // newest first: at, text, state (wait, sent, done, refund or empty), request, reward
    static QString who(const QJsonObject &m){const auto name=m.value("by").toString();return name.isEmpty()?QStringLiteral("Аноним"):name;}
public:
    std::function<QString(QString,QJsonObject)> call;   // empty string or the reason of refusal
    std::function<void()> onChange;
    QJsonArray rewards;                    // channel rewards with "own"
    int waiting() const {int n=0;for(const auto r:rows)if(r.toObject().value("state")=="wait")++n;return n;}
    int size() const {return int(rows.size());}
    static QString describe(const QJsonObject &m){
        const auto kind=m.value("kind").toString();
        const auto amount=m.value("amount").toInt(1),months=m.value("months").toInt();
        const auto tier=m.value("tier").toString("1");
        const auto level=tier=="1"||tier.isEmpty()?QString():QStringLiteral(", уровень ")+tier;
        const auto said=m.value("message").toString().trimmed();
        const auto tail=said.isEmpty()?QString():QStringLiteral(" • «")+said.left(160)+QStringLiteral("»");
        if(m.contains("raid"))return QStringLiteral("Рейд • ")+who(m)+QStringLiteral(", зрителей: %1").arg(m.value("viewers").toInt());
        if(kind=="follow")return QStringLiteral("Новый фолловер • ")+who(m);
        if(kind=="sub")return QStringLiteral("Подписка • ")+who(m)+level;
        if(kind=="resub")return QStringLiteral("Продление • ")+who(m)+QStringLiteral(", месяцев: %1").arg(months)+level+tail;
        if(kind=="gift")return QStringLiteral("Подарочные подписки • ")+who(m)+QStringLiteral(", штук: %1").arg(amount)+level;
        if(kind=="cheer")return QStringLiteral("Битсы • ")+who(m)+QStringLiteral(", %1").arg(amount)+tail;
        const auto prize=m.contains("reaction")?m.value("reaction").toObject():m;
        if(prize.contains("redemption")){
            const auto input=prize.value("input").toString().trimmed();
            return QStringLiteral("Награда «%1» • ").arg(prize.value("redemption").toString())+who(prize)+(input.isEmpty()?QString():QStringLiteral(" • «")+input.left(160)+QStringLiteral("»"));
        }
        return {};
    }
    void add(const QJsonObject &m,qint64 now){
        const auto text=describe(m);
        if(text.isEmpty())return;
        const auto request=m.value("requestId").toString();
        if(!request.isEmpty())for(const auto r:rows)if(r.toObject().value("request")==request)return;
        rows.prepend(QJsonObject{{"at",now},{"text",text},{"request",request},{"reward",m.value("rewardId")},{"state",request.isEmpty()?"":"wait"}});
        while(rows.size()>200)rows.removeLast();
        if(onChange)onChange();
    }
    void note(const QString &text,qint64 now){
        rows.prepend(QJsonObject{{"at",now},{"text",text},{"state",""}});
        while(rows.size()>200)rows.removeLast();
        if(onChange)onChange();
    }
    // The music library settles its own rewards, so the answer may also come from there.
    void settled(const QString &request,const QString &state){
        for(int i=0;i<rows.size();++i){
            auto row=rows.at(i).toObject();
            if(request.isEmpty()||row.value("request")!=request||row.value("state")==state)continue;
            row["state"]=state;rows.replace(i,row);if(onChange)onChange();return;
        }
    }
    bool receive(const QJsonObject &m){
        const bool failed=m.value("failed")=="rewardSettle";
        if(!failed&&m.value("done")!="rewardSettle")return false;
        settled(m.value("tag").toString(),failed?"wait":m.value("refund").toBool()?"refund":"done");
        return !failed;                    // a refusal is also shown as a Twitch error
    }
    QJsonObject section(const QString &op,const QString &id,bool online){
        using namespace StudioCards;
        if(op=="eventsClear"){
            for(int i=int(rows.size())-1;i>=0;--i)if(rows.at(i).toObject().value("state")!="wait")rows.removeAt(i);
        }else if(op=="rewardDone"||op=="rewardRefund"){
            for(const auto r:rows){
                const auto row=r.toObject();
                if(row.value("request")!=id||row.value("state")!="wait")continue;
                const auto problem=call("rewardSettle",{{"requestId",id},{"rewardId",row.value("reward")},{"refund",op=="rewardRefund"},{"tag",id}});
                if(!problem.isEmpty())return failure(problem);
                settled(id,"sent");break;
            }
        }
        QJsonArray cards;
        QStringList lines;
        int asks=0;
        for(const auto r:rows){
            const auto row=r.toObject();
            const auto state=row.value("state").toString();
            const auto time=QDateTime::fromMSecsSinceEpoch(row.value("at").toInteger()).toString("HH:mm");
            bool own=true;                 // Twitch lets an application settle only the rewards it has created
            for(const auto prize:rewards)if(prize.toObject().value("id")==row.value("reward"))own=prize.toObject().value("own").toBool();
            if(state=="wait"&&own&&asks<20){
                ++asks;
                auto entry=card(time+"   ·   "+row.value("text").toString(),{},{action("rewardDone",QStringLiteral("Выполнено")),action("rewardRefund",QStringLiteral("Вернуть баллы"))},row.value("request").toString());
                cards.append(entry);continue;
            }
            if(lines.size()<100)lines<<time+"   "+row.value("text").toString()+(state=="done"?QStringLiteral("  ✓"):state=="refund"?QStringLiteral("  • баллы возвращены"):QString());
        }
        auto list=card(QStringLiteral("Лента событий"),{},lines.isEmpty()?QJsonArray{}:QJsonArray{action("eventsClear",QStringLiteral("Очистить ленту"))});
        list["text"]=lines.isEmpty()?QStringLiteral("Здесь появятся фолловы, отписки, подписки, подарки, битсы, рейды и награды за баллы."):lines.join('\n');
        cards.append(list);
        return {{"cards",cards},{"notice",online?QStringLiteral("События с запуска Studio"):QStringLiteral("Подключите Twitch, чтобы приходили события")}};
    }
};
}
