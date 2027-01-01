#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTcpServer>
#include <QTcpSocket>
#include <QHostAddress>
#include <QImageReader>
namespace StudioFunds {
static QString normalized(QString text){return text.toLower().replace(QChar(0x451),QChar(0x435));}
static QString destination(const QJsonObject &d,const QJsonArray &extra){
    const auto fixed=d.value("goalId").toString();
    if(fixed=="main")return fixed;
    const auto message=normalized(d.value("message").toString());
    QString best="main";
    qsizetype first=message.size()+1;
    for(const auto item:extra){
        const auto g=item.toObject();
        const auto id=g.value("id").toString();
        if(id==fixed)return id;
        for(auto entry:g.value("tags").toArray()){
            auto tag=normalized(entry.toString()).trimmed();
            if(tag.isEmpty())continue;
            const auto expr=(tag.startsWith('#')?QString():QStringLiteral("(?<![\\p{L}\\p{N}_#])"))+QRegularExpression::escape(tag)+QStringLiteral("(?![\\p{L}\\p{N}_])");
            const auto hit=QRegularExpression(expr).match(message);
            if(hit.hasMatch()&&hit.capturedStart()<first){first=hit.capturedStart();best=id;}
        }
    }
    return best;
}
static const QStringList &services(){static const QStringList list{"donationalerts","donatepay","donatex"};return list;}
static QString serviceTitle(const QString &id){return id=="donationalerts"?"DonationAlerts":id=="donatepay"?"DonatePay":id=="donatex"?"DonateX":QStringLiteral("Другое");}
static double convert(const QJsonObject &state,double amount,const QString &from,const QString &to){
    auto rate=[&](const QString &code){return code=="RUB"?1.:state.value("rates").toObject().value(code).toDouble();};
    return rate(to)>0?amount*rate(from)/rate(to):0;
}
static qint64 startOf(const QJsonObject &goal){
    const auto at=QDateTime::fromString(goal.value("startAt").toString(),Qt::ISODate);
    return at.isValid()?at.toMSecsSinceEpoch():0;
}
static QString donorKey(const QString &name){
    auto key=normalized(name.normalized(QString::NormalizationForm_KC)).remove(QRegularExpression(QStringLiteral("[\\x{200b}-\\x{200d}\\x{feff}]"))).trimmed();
    while(key.startsWith('@'))key.remove(0,1);
    return key.simplified();
}
// One person on several services is a single row. Case, spaces and a leading @ do not matter.
static QJsonArray topDonors(const QJsonObject &state,const QList<QJsonObject> &list,const QString &currency){
    static const QSet<QString> nobody{"",QStringLiteral("аноним"),QStringLiteral("анонимно"),QStringLiteral("анонимус"),"anonymous","anon",QStringLiteral("неизвестный"),QStringLiteral("гость")};
    struct Person {double amount=0;int count=0;QStringList services;qint64 first=0;QHash<QString,QPair<int,qint64>> spellings;};
    QHash<QString,Person> people;
    for(const auto &d:list){
        const auto key=donorKey(d.value("name").toString());
        if(nobody.contains(QString(key).remove(QRegularExpression("[.!]+$"))))continue;
        auto &p=people[key];
        const auto at=d.value("at").toInteger();
        p.first=p.count?qMin(p.first,at):at;
        p.amount+=convert(state,d.value("amount").toDouble(),d.value("currency").toString("RUB"),currency);++p.count;
        const auto service=d.value("service").toString();
        if(!p.services.contains(service))p.services<<service;
        auto spelling=d.value("name").toString().simplified();
        while(spelling.startsWith('@'))spelling.remove(0,1);
        auto &seen=p.spellings[spelling.left(40)];
        ++seen.first;seen.second=qMax(seen.second,at);
    }
    QList<Person> order;
    for(const auto &p:people)if(p.amount>0)order<<p;
    std::sort(order.begin(),order.end(),[](const Person &a,const Person &b){return a.amount!=b.amount?a.amount>b.amount:a.first<b.first;});
    QJsonArray result;
    for(const auto &p:order){
        if(result.size()==5)break;
        auto neat=[](const QString &s){return s.isEmpty()||s.at(0)==s.at(0).toLower()?0:s==s.toUpper()&&s.size()>1?1:2;};
        QString best;QPair<int,qint64> bestSeen;
        for(auto it=p.spellings.cbegin();it!=p.spellings.cend();++it){
            const bool better=best.isNull()||(it->first!=bestSeen.first?it->first>bestSeen.first:neat(it.key())!=neat(best)?neat(it.key())>neat(best):it->second>bestSeen.second);
            if(better){best=it.key();bestSeen=*it;}
        }
        result.append(QJsonObject{{"name",best},{"amount",qRound64(p.amount*100.)/100.},{"count",p.count},{"services",QJsonArray::fromStringList(p.services)}});
    }
    return result;
}
static QJsonArray totals(const QJsonObject &state){
    auto primary=state.value("goal").toObject();
    primary["id"]="main";primary["baselines"]=state.value("baselines");
    const auto currency=primary.value("currency").toString("RUB");
    const auto extra=state.value("goals").toArray();
    auto all=extra;all.prepend(primary);
    const auto dx=state.value("services").toObject().value("donatex").toObject();
    const bool fromGoal=dx.value("enabled").toBool()&&dx.value("countMode")=="goal";
    const bool everyone=primary.value("topScope")=="all";
    QHash<QString,QHash<QString,double>> sums;
    QHash<QString,qint64> starts;
    qint64 earliest=std::numeric_limits<qint64>::max();
    for(auto item:all){
        const auto row=item.toObject();const auto id=row.value("id").toString();
        starts[id]=startOf(row);earliest=qMin(earliest,starts[id]);
        const auto baseline=row.value("baselines").toObject();
        for(auto it=baseline.begin();it!=baseline.end();++it)sums[id][it.key()]+=it.value().toDouble();
    }
    if(fromGoal)sums["main"]["donatex"]+=convert(state,dx.value("lastGoal").toObject().value("currentAmount").toDouble(),"RUB",currency);
    QHash<QString,QList<QJsonObject>> donors;
    for(auto item:state.value("donations").toObject()){
        const auto d=item.toObject();
        const auto id=destination(d,extra),service=d.value("service").toString();
        const auto at=d.value("at").toInteger();
        if(everyone&&at>=earliest)donors[""]<<d;
        if(at<starts.value(id))continue;
        if(!everyone)donors[id]<<d;
        if(fromGoal&&id=="main"&&service=="donatex")continue;
        sums[id][service]+=convert(state,d.value("amount").toDouble(),d.value("currency").toString("RUB"),currency);
    }
    for(auto item:state.value("manual").toArray()){
        const auto m=item.toObject();
        sums[m.value("goalId").toString("main")]["manual"]+=m.value("amount").toDouble();
    }
    QJsonArray result;
    for(auto item:all){
        const auto row=item.toObject();
        const auto id=row.value("id").toString();
        double total=0;QJsonArray breakdown;
        for(const auto &service:services()+QStringList{"manual"}){
            const double part=sums.value(id).value(service);
            total+=part;
            if(part>0)breakdown.append(QJsonObject{{"id",service},{"title",serviceTitle(service)},{"amount",double(qRound64(part))}});
        }
        for(auto it=sums[id].cbegin();it!=sums[id].cend();++it)if(it.key()!="manual"&&!services().contains(it.key()))total+=it.value();
        const auto amount=qRound64(total*100.)/100.;
        result.append(QJsonObject{{"goalId",id},{"id",id},{"kind","goal"},{"title",row.value("title")},{"name",row.value("title")},
            {"target",row.value("target")},{"value",amount},{"total",amount},{"currency",currency},{"design",row.value("design").toString("jug")},
            {"breakdown",breakdown},{"top",topDonors(state,donors.value(everyone?QString():id),currency)}});
    }
    return result;
}
// «#камера, cam; #КАМЕРА» → ["#камера","cam"]
static QStringList parseTags(const QString &text){
    QStringList out;
    for(const auto &part:text.split(QRegularExpression("[,;\\n]+"))){
        const auto tag=normalized(part).simplified().left(32);
        if(!tag.isEmpty()&&tag!="#"&&!out.contains(tag)&&out.size()<10)out<<tag;
    }
    return out;
}
class Funds final:public QObject {
    static constexpr quint16 loginPort=3777;
    std::unique_ptr<QNetworkAccessManager> owned;
    QNetworkAccessManager &network;
    QTimer clock;
    QTcpServer login;
    QTimer loginLimit;
    QString loginState;
    QJsonObject state;
    QString file;
    QByteArray original;
    QSet<QString> busy;
    QHash<QString,QString> problems;
    QHash<QString,qint64> due,synced;
    QHash<QString,int> backfill;
    QHash<QString,QJsonObject> events;
    qint64 serial=0,imageStamp=0;
    Realtime live;
    Centrifugo alertsLine{network,false},payLine{network,true};
    qint64 paidAsk=0;                      // the last request to DonatePay
    int awaited=0;                         // DonatePay told about a donation that the history does not show yet
    QString backlog;
    bool valid=false;

    static QJsonObject defaults(){
        return {{"goal",QJsonObject{{"title",QStringLiteral("Основной сбор")},{"target",50000},{"currency","RUB"},{"startAt",QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs)},
                {"design","jug"},{"showTitle",true},{"showAmount",true},{"showPercent",true},{"showBreakdown",false},{"showLastDonation",true},
                {"textColor","#ffffff"},{"showTop",true},{"topInterval",60},{"topScope","goal"}}},
            {"services",QJsonObject{
                {"donationalerts",QJsonObject{{"enabled",false},{"clientId",""},{"clientSecret",""},{"accessToken",""},{"refreshToken",""},{"expiresAt",0},{"userName",""},{"channel",false}}},
                {"donatepay",QJsonObject{{"enabled",false},{"apiKey",""},{"host","donatepay.ru"}}},
                {"donatex",QJsonObject{{"enabled",false},{"token",""},{"countMode","donations"},{"userName",""},{"lastGoal",QJsonValue::Null}}}}},
            {"baselines",QJsonObject{{"donationalerts",0},{"donatepay",0},{"donatex",0}}},
            {"goals",QJsonArray()},{"manual",QJsonArray()},{"customDesigns",QJsonArray()},
            {"rates",QJsonObject{{"RUB",1},{"USD",95},{"EUR",103},{"KZT",.19},{"UAH",2.3},{"BYN",29},{"BRL",17},{"TRY",2.8},{"PLN",24}}},
            {"donations",QJsonObject()}};
    }
    // Same rule as the Donate Goal store: missing keys are filled, saved values always win.
    static QJsonObject merge(QJsonObject base,const QJsonObject &saved){
        for(auto it=saved.begin();it!=saved.end();++it)
            base[it.key()]=base.value(it.key()).isObject()&&it.value().isObject()?QJsonValue(merge(base.value(it.key()).toObject(),it.value().toObject())):QJsonValue(it.value());
        return base;
    }
    QJsonObject service(const QString &id) const {return state.value("services").toObject().value(id).toObject();}
    QString uploads() const {return QFileInfo(file).absolutePath()+"/uploads";}
    static QString secretKey(const QString &id){return id=="donatepay"?"apiKey":id=="donationalerts"?"accessToken":"token";}
    bool save(QJsonObject next){
        if(!valid)return false;
        QFile previous(file);
        if(previous.exists()){
            if(!previous.open(QIODevice::ReadOnly)||previous.readAll()!=original)return false;
            previous.close();
        }else if(!original.isEmpty())return false;
        QSaveFile out(file);
        const auto bytes=QJsonDocument(next).toJson();
        if(!QDir().mkpath(QFileInfo(file).absolutePath())||!out.open(QIODevice::WriteOnly)||out.write(bytes)!=bytes.size()||!out.commit())return false;
        original=bytes;state=next;publish();return true;
    }
    bool patchService(const QString &id,const QJsonObject &patch){
        auto next=state;
        auto all=next.value("services").toObject();
        auto cfg=all.value(id).toObject();
        for(auto it=patch.begin();it!=patch.end();++it)cfg[it.key()]=it.value();
        all[id]=cfg;next["services"]=all;
        return save(next);
    }
    void publish(){
        const auto goal=state.value("goal").toObject();
        QJsonObject options;
        for(const auto *key:{"showTitle","showAmount","showPercent","showBreakdown","showLastDonation","textColor","showTop","topInterval","topScope"})options[key]=goal.value(key);
        auto rows=totals(state);
        for(int i=0;i<rows.size();++i){
            auto row=rows.at(i).toObject();
            row["options"]=options;row["designStamp"]=imageStamp;
            if(events.contains(row.value("id").toString()))row["event"]=events.value(row.value("id").toString());
            for(const auto entry:state.value("customDesigns").toArray()){
                const auto d=entry.toObject();
                if(d.value("id")!=row.value("design"))continue;
                auto path=[this](const QString &name){return name.isEmpty()?QString():uploads()+"/"+QFileInfo(name).fileName();};
                const double w=d.value("width").toDouble(),h=d.value("height").toDouble();
                auto layout=d.value("layout").toString("auto");
                if(layout=="auto")layout=h>0&&w/h>1.6?"column":"row";
                row["custom"]=QJsonObject{{"full",path(d.value("full").toString())},{"empty",path(d.value("empty").toString())},{"direction",d.value("direction")},{"layout",layout}};
            }
            rows[i]=row;
        }
        StudioNative::feed().publish("funds",{{"rows",rows}});
    }
    void celebrate(const QString &goal,const QString &name,double amount,bool test=false){
        events[goal]=QJsonObject{{"seq",++serial},{"name",name},{"amount",amount},{"test",test}};
    }
    static inline const QString wideScope=QStringLiteral("oauth-user-show oauth-donation-index oauth-donation-subscribe");
    QNetworkRequest request(const QUrl &url,const QString &token={}) const {
        QNetworkRequest req(url);
        req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::ManualRedirectPolicy);
        req.setTransferTimeout(15000);
        req.setRawHeader("Accept","application/json");
        if(!token.isEmpty())req.setRawHeader("Authorization","Bearer "+token.toUtf8());
        return req;
    }
    // Never quotes the address: the DonatePay key travels in the query string.
    static QString trouble(const QString &id,QNetworkReply *reply,const QJsonObject &body){
        const int http=reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if(http==401||http==403)return id=="donationalerts"?QStringLiteral("доступ отозван, подключите аккаунт заново"):id=="donatepay"?QStringLiteral("ключ API не подошёл"):QStringLiteral("токен не подошёл, скопируйте его заново");
        if(http==429)return QStringLiteral("слишком много запросов, Studio повторит позже");
        const auto text=body.value("message").toString().simplified().left(120);
        if(!text.isEmpty())return text;
        return http?QStringLiteral("ответ сервера %1").arg(http):QStringLiteral("нет связи с сервисом");
    }
    void fetchGoal(){
        const auto token=service("donatex").value("token").toString();
        if(token.isEmpty()||busy.contains("goal"))return;
        busy.insert("goal");
        auto *reply=network.get(request(QUrl("https://donatex.gg/api/v1/goals/current"),token));
        connect(reply,&QNetworkReply::finished,this,[this,reply,token](){
            busy.remove("goal");reply->deleteLater();
            const int http=reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            const auto body=QJsonDocument::fromJson(reply->readAll()).object();
            if((http!=200&&http!=404&&http!=204)||service("donatex").value("token").toString()!=token)return;
            const QJsonValue goal=body.contains("goalAmount")?QJsonValue(body):QJsonValue(QJsonValue::Null);
            if(service("donatex").value("lastGoal")!=goal)patchService("donatex",{{"lastGoal",goal}});
        });
    }
    void fetchUser(const QString &id){
        const bool da=id=="donationalerts";
        const auto token=service(id).value(secretKey(id)).toString();
        if(token.isEmpty()||id=="donatepay")return;
        auto *reply=network.get(request(QUrl(da?"https://www.donationalerts.com/api/v1/user/oauth":"https://donatex.gg/api/v1/user/me"),token));
        connect(reply,&QNetworkReply::finished,this,[this,reply,id,da,token](){
            reply->deleteLater();
            const auto body=QJsonDocument::fromJson(reply->readAll()).object();
            const auto name=da?body.value("data").toObject().value("name").toString():body.value("username").toString();
            if(!name.isEmpty()&&service(id).value(secretKey(id)).toString()==token)patchService(id,{{"userName",name.left(60)}});
            if(onChange)onChange();
        });
    }
    void tokens(const QByteArray &form,bool connecting){
        busy.insert("donationalerts");
        auto req=request(QUrl("https://www.donationalerts.com/oauth/token"));
        req.setHeader(QNetworkRequest::ContentTypeHeader,"application/x-www-form-urlencoded");
        const auto client=service("donationalerts").value("clientId").toString();
        auto *reply=network.post(req,form);
        connect(reply,&QNetworkReply::finished,this,[this,reply,connecting,client](){
            busy.remove("donationalerts");reply->deleteLater();
            const auto body=QJsonDocument::fromJson(reply->readAll()).object();
            const auto access=body.value("access_token").toString();
            if(service("donationalerts").value("clientId").toString()!=client)return;
            if(access.isEmpty()){
                problems["donationalerts"]=trouble("donationalerts",reply,body);
                if(connecting&&onChange)onChange();
                return;
            }
            QJsonObject patch{{"accessToken",access},{"expiresAt",QDateTime::currentMSecsSinceEpoch()+qint64(body.value("expires_in").toInt(3600))*1000}};
            if(!body.value("refresh_token").toString().isEmpty())patch["refreshToken"]=body.value("refresh_token");
            if(connecting){patch["enabled"]=true;patch["channel"]=true;}   // signed in with the right for instant donations
            if(!patchService("donationalerts",patch)){problems["donationalerts"]=QStringLiteral("не удалось сохранить доступ на диск");return;}
            problems.remove("donationalerts");
            if(connecting)fetchUser("donationalerts");
            poll("donationalerts");
        });
    }
    static QByteArray form(const QList<QPair<QString,QString>> &pairs){
        QByteArray out;
        for(const auto &pair:pairs)out+=(out.isEmpty()?"":"&")+pair.first.toUtf8()+"="+QUrl::toPercentEncoding(pair.second);
        return out;
    }
    static QString loginAddress(){return QStringLiteral("http://localhost:%1/auth/donationalerts/callback").arg(loginPort);}
    // The registered redirect is the same as in Donate Goal, so an existing application keeps working.
    QString startLogin(){
        const auto cfg=service("donationalerts");
        if(cfg.value("clientId").toString().isEmpty()||cfg.value("clientSecret").toString().isEmpty())return QStringLiteral("Сначала укажите и сохраните ID и секрет приложения DonationAlerts");
        if(!login.isListening()&&!login.listen(QHostAddress::LocalHost,loginPort))return QStringLiteral("Порт %1 занят. Закройте отдельный Donate Goal и повторите").arg(loginPort);
        loginState=QUuid::createUuid().toString(QUuid::WithoutBraces);
        loginLimit.start(300000);
        QUrl url("https://www.donationalerts.com/oauth/authorize");
        url.setQuery(QString::fromLatin1(form({{"client_id",cfg.value("clientId").toString()},{"redirect_uri",loginAddress()},{"response_type","code"},{"scope",wideScope},{"state",loginState}})),QUrl::StrictMode);
        if(open)open(url);
        return {};
    }
    void acceptLogin(){
        while(auto *socket=login.nextPendingConnection()){
            connect(socket,&QTcpSocket::disconnected,socket,&QObject::deleteLater);
            QTimer::singleShot(10000,socket,[socket](){socket->abort();});
            connect(socket,&QTcpSocket::readyRead,socket,[this,socket](){
                if(socket->bytesAvailable()>16384){socket->abort();return;}
                if(!socket->canReadLine())return;
                const auto parts=socket->readLine().trimmed().split(' ');
                socket->readAll();
                const QUrl url=parts.size()==3&&parts.at(0)=="GET"?QUrl(QString::fromLatin1("http://localhost"+parts.at(1)),QUrl::StrictMode):QUrl();
                const QUrlQuery query(url);
                const auto code=query.queryItemValue("code",QUrl::FullyDecoded);
                const bool ours=url.path()=="/auth/donationalerts/callback"&&!loginState.isEmpty()&&query.queryItemValue("state")==loginState;
                const auto text=!ours?QStringLiteral("Эта ссылка входа не подходит. Начните подключение в Studio заново."):
                    code.isEmpty()?QStringLiteral("DonationAlerts не выдал доступ. Вернитесь в Studio и повторите."):QStringLiteral("Готово. DonationAlerts подключается, вкладку можно закрыть.");
                const auto page=(QStringLiteral("<!DOCTYPE html><meta charset=utf-8><title>KR4V3R Studio</title><body style='font:20px Segoe UI,sans-serif;background:#0d1116;color:#edf6fa;padding:40px'>")+text).toUtf8();
                socket->write(QByteArray("HTTP/1.1 ")+(ours?"200 OK":"404 Not Found")+"\r\nContent-Type: text/html; charset=utf-8\r\nCache-Control: no-store\r\nReferrer-Policy: no-referrer\r\nConnection: close\r\nContent-Length: "+QByteArray::number(page.size())+"\r\n\r\n"+page);
                socket->disconnectFromHost();
                if(!ours)return;
                stopLogin();
                const auto cfg=service("donationalerts");
                if(!code.isEmpty())tokens(form({{"grant_type","authorization_code"},{"client_id",cfg.value("clientId").toString()},{"client_secret",cfg.value("clientSecret").toString()},{"redirect_uri",loginAddress()},{"code",code}}),true);
                else{problems["donationalerts"]=QStringLiteral("доступ не выдан");if(onChange)onChange();}
            });
        }
    }
    void stopLogin(){loginState.clear();loginLimit.stop();login.close();}
    // One way for a page of the history and for an instant donation. False: the disk refused.
    bool record(const QString &id,const QJsonArray &records,int &known){
        const bool pay=id=="donatepay",da=id=="donationalerts";
        auto donations=state.value("donations").toObject();
        const auto recent=QDateTime::currentMSecsSinceEpoch()-900000;
        QList<QJsonObject> fresh;
        bool changed=false;
    for(auto entry:records){
        const auto row=entry.toObject();
        const auto number=row.value("id").toVariant().toString();
        if(number.isEmpty()||row.value("isTest").toBool())continue;
        const auto key=id+":"+number;
        if(donations.contains(key)){++known;continue;}
        const auto raw=row.value(pay||da?"created_at":"timestamp");
        auto date=(raw.isObject()?raw.toObject().value("date"):raw).toString().replace(' ','T');
        if(!QRegularExpression("(Z|[+-][0-9]{2}:[0-9]{2})$").match(date).hasMatch())date+=pay&&raw.toObject().value("timezone")!="UTC"?"+03:00":"Z";
        const auto at=QDateTime::fromString(date,Qt::ISODate);
        const bool rub=row.value("amountInRub").isDouble();
        const auto amount=row.value(pay?"sum":rub?"amountInRub":"amount").toVariant().toDouble();
        if(!at.isValid()||!std::isfinite(amount)||amount<=0)continue;
        const auto vars=row.value("vars").toObject();
        const auto currency=rub?QStringLiteral("RUB"):row.value("currency").toString(pay&&service(id).value("host")=="donatepay.eu"?"EUR":"RUB").toUpper();
        auto name=pay?vars.value("name").toString(row.value("name").toString()):row.value("username").toString();
        if(name.isEmpty())name=QStringLiteral("Аноним");
        const QJsonObject donation{{"service",id},{"key",key},{"id",number},{"currency",currency},{"amount",amount},{"at",at.toMSecsSinceEpoch()},{"name",name},
            {"message",pay?vars.value("comment").toString(row.value("comment").toString()):row.value("message").toString()}};
        donations[key]=donation;changed=true;
        // Old history fills the totals silently, only a live donation pops up.
        if(at.toMSecsSinceEpoch()>recent)fresh.prepend(donation);
    }
    if(changed){
        auto next=state;next["donations"]=donations;
        const auto extra=state.value("goals").toArray();
        for(const auto &d:fresh){
            const auto goal=destination(d,extra);
            if(d.value("at").toInteger()<startOf(goalObject(goal)))continue;
            celebrate(goal,d.value("name").toString(),convert(state,d.value("amount").toDouble(),d.value("currency").toString(),state.value("goal").toObject().value("currency").toString("RUB")));
        }
        if(!save(next)){problems[id]=QStringLiteral("не удалось записать донаты на диск");return false;}
        for(const auto &d:fresh)if(onDonation){
            auto told=d;told["rub"]=convert(state,d.value("amount").toDouble(),d.value("currency").toString(),"RUB");
            told["serviceName"]=serviceTitle(id);onDonation(told);
        }
    }
        return true;
    }
    void poll(const QString &id,int page=0,const QString &cursor={}){
        const auto cfg=service(id);
        if(!valid||busy.contains(id)||!cfg.value("enabled").toBool())return;
        const bool pay=id=="donatepay",da=id=="donationalerts";
        const auto token=cfg.value(secretKey(id)).toString();
        if(token.isEmpty())return;
        if(da&&!cfg.value("refreshToken").toString().isEmpty()&&cfg.value("expiresAt").toInteger()<QDateTime::currentMSecsSinceEpoch()+300000){
            tokens(form({{"grant_type","refresh_token"},{"refresh_token",cfg.value("refreshToken").toString()},{"client_id",cfg.value("clientId").toString()},{"client_secret",cfg.value("clientSecret").toString()},{"scope",cfg.value("channel").toBool()?wideScope:QStringLiteral("oauth-user-show oauth-donation-index")}}),false);
            return;
        }
        QUrl url;
        if(pay){
            const auto host=cfg.value("host").toString("donatepay.ru").toLower();
            if(host!="donatepay.ru"&&host!="donatepay.eu"){problems[id]=QStringLiteral("неизвестный адрес сервиса");return;}
            url=QUrl("https://"+host+"/api/v1/transactions");
            QUrlQuery q;q.addQueryItem("access_token",token);q.addQueryItem("type","donation");q.addQueryItem("status","success");
            q.addQueryItem("limit","100");q.addQueryItem("order","DESC");
            if(!cursor.isEmpty())q.addQueryItem("before",cursor);
            url.setQuery(q);
        }else if(da)url=QUrl(QStringLiteral("https://www.donationalerts.com/api/v1/alerts/donations?page=%1").arg(page+1));
        else url=QUrl(QStringLiteral("https://donatex.gg/api/v1/donations?take=100&hideTest=true&sortOrder=NewestFirst&skip=%1").arg(page*100));
        busy.insert(id);if(pay)paidAsk=QDateTime::currentMSecsSinceEpoch();
        auto *reply=network.get(request(url,pay?QString():token));
        connect(reply,&QNetworkReply::finished,this,[this,reply,id,pay,da,page,cursor,token](){
            busy.remove(id);reply->deleteLater();
            const auto doc=QJsonDocument::fromJson(reply->readAll());
            const auto body=doc.object();
            // The account was changed while the request was on its way.
            if(service(id).value(secretKey(id)).toString()!=token||!service(id).value("enabled").toBool())return;
            if(reply->error()!=QNetworkReply::NoError||doc.isNull()||body.value("status")=="error"||reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt()!=200){
                problems[id]=trouble(id,reply,body);
                if(page)backfill[id]=page;
                if(!cursor.isEmpty())backlog=cursor;
                if(pay&&awaited>0)due[id]=paidAsk+payGap;
                return;
            }
            const auto records=doc.isArray()?doc.array():body.value("data").toArray();
            int known=0;
            const auto before=state.value("donations").toObject().size();
            if(!record(id,records,known))return;
            if(pay&&cursor.isEmpty()&&awaited>0){
                if(state.value("donations").toObject().size()>before)awaited=0;else{--awaited;due[id]=paidAsk+payGap;}
            }
            problems.remove(id);synced[id]=QDateTime::currentMSecsSinceEpoch();
            const bool more=page?known<records.size():known==0;
            if(!more||records.isEmpty()||page>=19)return;
            if(da&&!body.value("links").toObject().value("next").toString().isEmpty())poll(id,page+1);
            if(!da&&records.size()==100){
                if(!pay)poll(id,page+1);
                else backlog=records.last().toObject().value("id").toVariant().toString();
            }
        });
    }
    void tick(){
        const auto now=QDateTime::currentMSecsSinceEpoch();
        // DonatePay accepts one request in 20 seconds.
        const auto dx=service("donatex");
        const bool wanted=dx.value("enabled").toBool()&&!hub.isEmpty();
        live.use(wanted?hub:QUrl(),wanted?dx.value("token").toString():QString());
        const auto da=service("donationalerts"),dp=service("donatepay");
        // An expired key is renewed by the poll first.
        const bool daOn=da.value("enabled").toBool()&&!alertsHub.isEmpty()&&(da.value("refreshToken").toString().isEmpty()||da.value("expiresAt").toInteger()>now);
        alertsLine.use(QUrl("https://www.donationalerts.com"),daOn?alertsHub:QUrl(),daOn?da.value("accessToken").toString():QString());
        const auto payHost=dp.value("host").toString()=="donatepay.eu"?QStringLiteral("donatepay.eu"):QStringLiteral("donatepay.ru");
        const bool dpOn=dp.value("enabled").toBool()&&!payHub.isEmpty();
        payLine.use(QUrl("https://"+payHost),dpOn?QUrl(QString(payHub).replace("%1",payHost)):QUrl(),dpOn?dp.value("apiKey").toString():QString());
        // A service that tells about a donation at once is polled only as a safety net.
        const QList<QPair<QString,int>> plan{{"donationalerts",alertsLine.ready()?60000:15000},{"donatepay",payLine.ready()&&backlog.isEmpty()?120000:25000},{"donatex",live.ready()?120000:10000}};
        for(const auto &entry:plan){
            const auto &id=entry.first;
            if(due.value(id)>now||!service(id).value("enabled").toBool())continue;
            due[id]=now+entry.second;
            if(id=="donatepay"&&!awaited){const auto cursor=backlog;backlog.clear();poll(id,0,cursor);}
            else if(id=="donatepay")poll(id);
            else poll(id,backfill.take(id));
        }
        if(due.value("goal")<=now){due["goal"]=now+(live.ready()?120000:30000);if(service("donatex").value("enabled").toBool())fetchGoal();}
    }
    QJsonObject goalObject(const QString &id) const {
        if(id=="main")return state.value("goal").toObject();
        for(const auto g:state.value("goals").toArray())if(g.toObject().value("id")==id)return g.toObject();
        return {};
    }
    static void putGoal(QJsonObject &next,const QString &id,const QJsonObject &goal){
        if(id=="main"){next["goal"]=goal;return;}
        auto list=next.value("goals").toArray();
        for(int i=0;i<list.size();++i)if(list.at(i).toObject().value("id")==id)list[i]=goal;
        next["goals"]=list;
    }
    bool designExists(const QString &id) const {
        for(const auto &pair:designList())if(pair.first==id)return true;
        return false;
    }
    QList<QPair<QString,QString>> designList() const {
        auto list=builtIn;
        for(const auto d:state.value("customDesigns").toArray())list.append({d.toObject().value("id").toString(),QStringLiteral("Свой • ")+d.toObject().value("name").toString()});
        return list;
    }
    // Returns a problem text. Unknown keys are ignored, so a card may send only its own fields.
    QString fillGoal(QJsonObject &goal,const QString &id,const QJsonObject &fields) const {
        if(fields.contains("title")){
            const auto title=fields.value("title").toString().simplified().left(80);
            if(title.isEmpty())return QStringLiteral("Укажите название сбора");
            goal["title"]=title;
        }
        if(fields.contains("target")){
            if(fields.value("target").toDouble()<1)return QStringLiteral("Укажите сумму сбора больше нуля");
            goal["target"]=fields.value("target").toDouble();
        }
        if(fields.contains("startAt")){
            const auto at=QDateTime::fromString(fields.value("startAt").toString().simplified(),"dd.MM.yyyy HH:mm");
            if(!at.isValid())return QStringLiteral("Дата начала нужна в виде 31.12.2026 18:30");
            goal["startAt"]=at.toUTC().toString(Qt::ISODate);
        }
        if(fields.contains("design")){
            if(!designExists(fields.value("design").toString()))return QStringLiteral("Дизайн не найден");
            goal["design"]=fields.value("design");
        }
        if(fields.contains("tags")&&id!="main"){
            const auto tags=parseTags(fields.value("tags").toString());
            for(const auto other:state.value("goals").toArray()){
                const auto g=other.toObject();
                if(g.value("id")==id)continue;
                for(const auto &tag:tags)if(g.value("tags").toArray().contains(tag))return QStringLiteral("Метка %1 уже занята сбором «%2»").arg(tag,g.value("title").toString());
            }
            goal["tags"]=QJsonArray::fromStringList(tags);
        }
        return {};
    }
    // Checks the content, not the extension, and copies the picture into the Studio folder.
    QString importImage(const QString &source,const QString &base,QString &stored,QSize &size) const {
        QFile input(source);
        if(!input.open(QIODevice::ReadOnly))return QStringLiteral("Не удалось открыть картинку");
        if(input.size()>10*1024*1024)return QStringLiteral("Картинка больше 10 МБ");
        QImageReader reader(&input);
        reader.setDecideFormatFromContent(true);
        const auto format=reader.format();
        if(format!="png"&&format!="jpeg"&&format!="gif"&&format!="webp")return QStringLiteral("Подходят только PNG, JPG, GIF и WebP");
        size=reader.size();
        if(!size.isValid()||size.width()>8000||size.height()>8000||!reader.canRead())return QStringLiteral("Не удалось прочитать картинку");
        input.seek(0);
        const auto bytes=input.readAll();
        stored=base+"-"+QUuid::createUuid().toString(QUuid::Id128).left(8)+"."+(format=="jpeg"?QByteArray("jpg"):format);
        QSaveFile out(uploads()+"/"+stored);
        if(!QDir().mkpath(uploads())||!out.open(QIODevice::WriteOnly)||out.write(bytes)!=bytes.size()||!out.commit())return QStringLiteral("Не удалось сохранить картинку");
        return {};
    }
    void removeImage(const QString &name) const {if(!name.isEmpty())QFile::remove(uploads()+"/"+QFileInfo(name).fileName());}
    QString change(const QString &op,const QString &id,const QJsonObject &fields,QString &notice){
        const auto failed=QStringLiteral("Не удалось сохранить сборы. Проверьте файл Donate Goal: его мог изменить другой экземпляр.");
        auto next=state;
        if(op=="service"||op=="connect"||op=="forget"){
            if(!services().contains(id))return QStringLiteral("Сервис не найден");
            auto cfg=service(id);
            const auto before=cfg;
            if(op=="forget"){
                cfg=defaults().value("services").toObject().value(id).toObject();
                if(id=="donationalerts"){cfg["clientId"]=before.value("clientId");cfg["clientSecret"]=before.value("clientSecret");stopLogin();}
                if(id=="donatex")cfg["countMode"]=before.value("countMode");
                if(id=="donatepay")cfg["host"]=before.value("host");
            }else for(const auto *key:{"enabled","clientId","clientSecret","apiKey","token","host","countMode"}){
                if(!fields.contains(key)||!cfg.contains(key))continue;
                const auto value=fields.value(key);
                // An empty secret means «leave as is».
                if((key==QLatin1String("clientSecret")||key==QLatin1String("apiKey")||key==QLatin1String("token"))&&value.toString().trimmed().isEmpty())continue;
                if(key==QLatin1String("host")&&value!="donatepay.ru"&&value!="donatepay.eu")continue;
                if(key==QLatin1String("countMode")&&value!="donations"&&value!="goal")continue;
                cfg[key]=value.isString()?QJsonValue(value.toString().trimmed()):value;
            }
            const auto secret=secretKey(id);
            if(op=="service"&&cfg.value("enabled").toBool()&&cfg.value(secret).toString().isEmpty()&&id!="donationalerts")return id=="donatepay"?QStringLiteral("Вставьте ключ API DonatePay"):QStringLiteral("Вставьте токен DonateX");
            const bool changed=cfg.value(secret)!=before.value(secret);
            if(changed&&op=="service"&&id!="donationalerts"){cfg["enabled"]=true;cfg["userName"]="";}
            if(changed&&id=="donatepay")cfg.remove("userName");
            auto all=next.value("services").toObject();all[id]=cfg;next["services"]=all;
            if(!save(next))return failed;
            problems.remove(id);backfill.remove(id);if(id=="donatepay")backlog.clear();
            if(op=="connect"){
                const auto error=startLogin();
                if(!error.isEmpty())return error;
                notice=QStringLiteral("Разрешите доступ в открывшемся браузере. Ожидание входа — 5 минут");
                return {};
            }
            if(changed&&op=="service")fetchUser(id);
            // The next tick polls at once; DonatePay keeps its own pause between requests.
            if(id!="donatepay")due.remove(id);
            due.remove("goal");tick();
            notice=op=="forget"?QStringLiteral("%1 отключён, ключ удалён из Studio").arg(serviceTitle(id)):QStringLiteral("%1: сохранено").arg(serviceTitle(id));
            return {};
        }
        if(op=="importGoal"){
            const auto dx=service("donatex").value("lastGoal").toObject();
            if(service("donatex").value("token").toString().isEmpty())return QStringLiteral("Сначала подключите DonateX");
            if(dx.isEmpty()){fetchGoal();return QStringLiteral("Активная цель DonateX не найдена. Studio проверяет её ещё раз, повторите через пару секунд");}
            auto goal=state.value("goal").toObject();
            const auto currency=goal.value("currency").toString("RUB");
            goal["title"]=dx.value("name").toString().simplified().left(80);
            goal["target"]=qMax(1.,std::round(convert(state,dx.value("goalAmount").toDouble(),"RUB",currency)));
            next["goal"]=goal;
        }else if(op=="save"){
            auto goal=goalObject(id);
            if(goal.isEmpty())return QStringLiteral("Сбор не найден");
            const auto error=fillGoal(goal,id,fields);
            if(!error.isEmpty())return error;
            auto baselines=(id=="main"?next.value("baselines"):goal.value("baselines")).toObject();
            for(const auto &name:services())if(fields.contains("base_"+name))baselines[name]=fields.value("base_"+name).toDouble();
            if(id=="main")next["baselines"]=baselines;else goal["baselines"]=baselines;
            putGoal(next,id,goal);
        }else if(op=="create"){
            auto list=next.value("goals").toArray();
            if(list.size()>=20)return QStringLiteral("Не больше 20 дополнительных сборов");
            const auto created="g-"+QUuid::createUuid().toString(QUuid::Id128).left(8);
            QJsonObject goal{{"id",created},{"title",QStringLiteral("Новый сбор")},{"target",10000},{"startAt",QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs)},{"design","ring"},{"tags",QJsonArray()},{"baselines",QJsonObject()}};
            const auto error=fillGoal(goal,created,fields);
            if(!error.isEmpty())return error;
            if(goal.value("tags").toArray().isEmpty())return QStringLiteral("Добавьте метку, например #камера: по ней донаты попадают в этот сбор");
            list.append(goal);next["goals"]=list;
        }else if(op=="delete"){
            auto list=next.value("goals").toArray();
            for(auto i=list.size()-1;i>=0;--i)if(list.at(i).toObject().value("id")==id)list.removeAt(i);
            if(list.size()==state.value("goals").toArray().size())return QStringLiteral("Сбор не найден");
            next["goals"]=list;
            auto manual=next.value("manual").toArray();
            for(auto i=manual.size()-1;i>=0;--i)if(manual.at(i).toObject().value("goalId")==id)manual.removeAt(i);
            next["manual"]=manual;
            auto donations=next.value("donations").toObject();
            for(auto it=donations.begin();it!=donations.end();++it){auto d=it.value().toObject();if(d.value("goalId")==id){d.remove("goalId");it.value()=d;}}
            next["donations"]=donations;events.remove(id);
        }else if(op=="reset"){
            auto goal=goalObject(id);
            if(goal.isEmpty())return QStringLiteral("Сбор не найден");
            goal["startAt"]=QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs);
            const QJsonObject zero{{"donationalerts",0},{"donatepay",0},{"donatex",0}};
            if(id=="main")next["baselines"]=zero;else goal["baselines"]=zero;
            putGoal(next,id,goal);
            auto manual=next.value("manual").toArray();
            for(auto i=manual.size()-1;i>=0;--i)if(manual.at(i).toObject().value("goalId").toString("main")==id)manual.removeAt(i);
            next["manual"]=manual;
        }else if(op=="manual"){
            if(goalObject(id).isEmpty())return QStringLiteral("Сбор не найден");
            const auto amount=fields.value("amount").toDouble();
            if(amount<=0)return QStringLiteral("Укажите сумму взноса");
            const auto note=fields.value("note").toString().simplified().left(80);
            auto manual=next.value("manual").toArray();
            manual.append(QJsonObject{{"id",QUuid::createUuid().toString(QUuid::WithoutBraces)},{"goalId",id},{"amount",amount},{"at",QDateTime::currentMSecsSinceEpoch()},{"note",note.isEmpty()?QStringLiteral("Studio"):note}});
            next["manual"]=manual;
            celebrate(id,note.isEmpty()?QStringLiteral("Донат"):note,amount);
        }else if(op=="removeManual"){
            auto manual=next.value("manual").toArray();
            for(auto i=manual.size()-1;i>=0;--i)if(manual.at(i).toObject().value("id")==fields.value("entry"))manual.removeAt(i);
            next["manual"]=manual;
        }else if(op=="test"){
            if(goalObject(id).isEmpty())return QStringLiteral("Сбор не найден");
            celebrate(id,QStringLiteral("Тест"),qMax(1.,fields.value("amount").toDouble()>0?fields.value("amount").toDouble():500.),true);
            publish();notice=QStringLiteral("Тестовый донат показан на оверлее, сумма не изменилась");return {};
        }else if(op=="view"){
            auto goal=next.value("goal").toObject();
            for(const auto *key:{"showTitle","showAmount","showPercent","showBreakdown","showLastDonation","showTop"})if(fields.contains(key))goal[key]=fields.value(key).toBool();
            const auto tint=fields.value("textColor").toString().trimmed();
            if(!QRegularExpression("^#[0-9a-fA-F]{6}$").match(tint).hasMatch())return QStringLiteral("Цвет текста нужен в виде #ffffff");
            goal["textColor"]=tint;
            goal["topInterval"]=qBound(10,fields.value("topInterval").toInt(60),600);
            goal["topScope"]=fields.value("topScope")=="all"?"all":"goal";
            if(!next.value("rates").toObject().contains(fields.value("currency").toString()))return QStringLiteral("Для этой валюты нет курса");
            goal["currency"]=fields.value("currency");
            next["goal"]=goal;
        }else if(op=="rates"){
            auto rates=next.value("rates").toObject();
            for(auto it=fields.begin();it!=fields.end();++it)if(rates.contains(it.key())&&it.value().toDouble()>0)rates[it.key()]=it.value().toDouble();
            rates["RUB"]=1;next["rates"]=rates;
        }else if(op=="assign"){
            auto donations=next.value("donations").toObject();
            const auto key=fields.value("entry").toString(),target=fields.value("goal").toString();
            auto d=donations.value(key).toObject();
            if(d.isEmpty())return QStringLiteral("Выберите донат");
            if(target=="auto")d.remove("goalId");
            else if(goalObject(target).isEmpty())return QStringLiteral("Сбор не найден");
            else d["goalId"]=target;
            donations[key]=d;next["donations"]=donations;
        }else if(op=="designAdd"){
            const auto created="custom-"+QUuid::createUuid().toString(QUuid::Id128).left(10);
            if(fields.value("full").toString().isEmpty())return QStringLiteral("Выберите картинку заполненной полоски");
            QString full,empty;QSize size,other;
            auto error=importImage(fields.value("full").toString(),created+"-full",full,size);
            if(error.isEmpty()&&!fields.value("empty").toString().isEmpty())error=importImage(fields.value("empty").toString(),created+"-empty",empty,other);
            if(!error.isEmpty()){removeImage(full);return error;}
            const auto name=fields.value("name").toString().simplified().left(60);
            auto list=next.value("customDesigns").toArray();
            list.append(QJsonObject{{"id",created},{"name",name.isEmpty()?QStringLiteral("Свой дизайн"):name},{"direction",fields.value("direction").toString("up")},{"layout",fields.value("layout").toString("auto")},
                {"full",full},{"empty",empty.isEmpty()?QJsonValue():QJsonValue(empty)},{"width",size.width()},{"height",size.height()}});
            next["customDesigns"]=list;++imageStamp;
            if(!save(next)){removeImage(full);removeImage(empty);return failed;}
            notice=QStringLiteral("Дизайн добавлен. Выберите его в карточке сбора");return {};
        }else if(op=="designRemove"){
            const auto gone=fields.value("entry").toString();
            auto list=next.value("customDesigns").toArray();
            QJsonObject old;
            for(auto i=list.size()-1;i>=0;--i)if(list.at(i).toObject().value("id")==gone){old=list.at(i).toObject();list.removeAt(i);}
            if(old.isEmpty())return QStringLiteral("Дизайн не найден");
            next["customDesigns"]=list;
            auto goal=next.value("goal").toObject();
            if(goal.value("design")==gone){goal["design"]="jug";next["goal"]=goal;}
            auto extra=next.value("goals").toArray();
            for(int i=0;i<extra.size();++i){auto g=extra.at(i).toObject();if(g.value("design")==gone){g["design"]="jug";extra[i]=g;}}
            next["goals"]=extra;++imageStamp;
            if(!save(next))return failed;
            removeImage(old.value("full").toString());removeImage(old.value("empty").toString());
            return {};
        }else return QStringLiteral("Неизвестное действие");
        if(!save(next))return failed;
        notice=QStringLiteral("Сохранено");
        return {};
    }
    QJsonArray cards() const {
        QJsonArray out;
        auto action=[](const QString &key,const QString &label){return QJsonObject{{"key",key},{"label",label}};};
        auto field=[](const QString &key,const QString &label,const QJsonValue &value,const QJsonObject &more=QJsonObject()){
            QJsonObject f{{"key",key},{"label",label},{"value",value}};
            for(auto it=more.begin();it!=more.end();++it)f[it.key()]=it.value();
            return f;
        };
        auto choices=[](const QList<QPair<QString,QString>> &list){
            QJsonArray rows;for(const auto &pair:list)rows.append(QJsonArray{pair.first,pair.second});
            return QJsonObject{{"choices",rows}};
        };
        auto card=[&](const QString &title,const QJsonArray &fields,const QJsonArray &actions,const QString &id=QString(),const QString &link=QString()){
            QJsonObject c{{"title",title},{"fields",fields},{"actions",actions},{"id",id}};
            if(!link.isEmpty())c["link"]=link;
            out.append(c);
        };
        const auto cents=QJsonObject{{"decimals",2}};
        const auto main=state.value("goal").toObject();
        const auto currency=main.value("currency").toString("RUB");
        const auto rows=totals(state);
        QList<QPair<QString,QString>> goals;
        for(const auto value:rows){
            const auto row=value.toObject();
            const auto id=row.value("id").toString();
            const auto goal=goalObject(id);
            goals.append({id,row.value("title").toString()});
            const auto baselines=(id=="main"?state.value("baselines"):goal.value("baselines")).toObject();
            QJsonArray fields{field("title",QStringLiteral("Название"),row.value("title")),field("target",QStringLiteral("Сколько собрать, %1").arg(currency),row.value("target")),
                field("startAt",QStringLiteral("Считать донаты с"),QDateTime::fromMSecsSinceEpoch(startOf(goal)).toString("dd.MM.yyyy HH:mm")),
                field("design",QStringLiteral("Дизайн"),row.value("design"),choices(designList()))};
            if(id!="main"){
                QStringList tags;for(const auto tag:goal.value("tags").toArray())tags<<tag.toString();
                fields.append(field("tags",QStringLiteral("Метки в сообщении, через запятую"),tags.join(", ")));
            }
            for(const auto &name:services())fields.append(field("base_"+name,QStringLiteral("Уже собрано на %1").arg(serviceTitle(name)),baselines.value(name).toDouble(),cents));
            fields.append(field("amount",QStringLiteral("Взнос вручную или сумма теста"),0,cents));
            fields.append(field("note",QStringLiteral("От кого"),""));
            QJsonArray actions{action("save",QStringLiteral("Сохранить")),action("manual",QStringLiteral("Зачислить взнос")),action("test",QStringLiteral("Тестовый донат")),action("reset",QStringLiteral("Начать с нуля"))};
            if(id=="main"&&!service("donatex").value("token").toString().isEmpty())actions.append(action("importGoal",QStringLiteral("Взять цель DonateX")));
            if(id!="main")actions.append(action("delete",QStringLiteral("Удалить сбор")));
            card(QStringLiteral("%1   ·   %2 / %3 %4").arg(row.value("title").toString(),row.value("total").toVariant().toString(),row.value("target").toVariant().toString(),currency),
                fields,actions,id,"http://localhost:3777/overlay?goal="+QString::fromLatin1(QUrl::toPercentEncoding(id)));
        }
        card(QStringLiteral("Новый сбор"),{field("title",QStringLiteral("Название"),""),field("target",QStringLiteral("Сколько собрать, %1").arg(currency),10000),
            field("tags",QStringLiteral("Метки, например #камера"),""),field("design",QStringLiteral("Дизайн"),"ring",choices(designList()))},{action("create",QStringLiteral("Создать"))});
        for(const auto &id:services()){
            const auto cfg=service(id);
            const bool linked=!cfg.value(secretKey(id)).toString().isEmpty();
            const auto user=cfg.value("userName").toString();
            QString status=!linked?QStringLiteral("не подключён"):!cfg.value("enabled").toBool()?QStringLiteral("выключен"):problems.contains(id)?QStringLiteral("ошибка: ")+problems.value(id):
                instant(id)?QStringLiteral("донаты приходят мгновенно"):synced.contains(id)?QStringLiteral("работает, проверка в ")+QDateTime::fromMSecsSinceEpoch(synced.value(id)).toString("HH:mm:ss"):QStringLiteral("подключение…");
            if(!linked&&problems.contains(id))status=QStringLiteral("ошибка: ")+problems.value(id);
            if(linked&&!user.isEmpty())status=user+QStringLiteral(" • ")+status;
            auto secret=[&](const QString &key,const QString &label){return field(key,label,"",QJsonObject{{"secret",true},{"hint",cfg.value(key).toString().isEmpty()?QString():QStringLiteral("сохранён")}});};
            QJsonArray fields{field("enabled",QStringLiteral("Учитывать донаты"),cfg.value("enabled").toBool())},actions{action("service",QStringLiteral("Сохранить"))};
            if(id=="donationalerts"&&linked&&cfg.value("enabled").toBool()&&alertsLine.refused()&&!problems.contains(id))
                status=(user.isEmpty()?QString():user+QStringLiteral(" • "))+QStringLiteral("проверка каждые 15 с. Для мгновенных донатов нажмите «Подключить заново»");
            if(id=="donationalerts"){
                fields.append(field("clientId",QStringLiteral("ID приложения"),cfg.value("clientId").toVariant().toString()));
                fields.append(secret("clientSecret",QStringLiteral("Секрет приложения (API key)")));
                fields.append(field("redirect",QStringLiteral("Адрес перенаправления для приложения"),loginAddress(),QJsonObject{{"readOnly",true}}));
                actions.append(action("connect",linked?QStringLiteral("Подключить заново"):QStringLiteral("Войти в DonationAlerts")));
            }else if(id=="donatepay"){
                fields.append(secret("apiKey",QStringLiteral("Ключ API")));
                fields.append(field("host",QStringLiteral("Сайт"),cfg.value("host"),choices({{"donatepay.ru","donatepay.ru"},{"donatepay.eu","donatepay.eu"}})));
            }else{
                fields.append(secret("token",QStringLiteral("Токен (Настройки → API и доступ)")));
                fields.append(field("countMode",QStringLiteral("Как считать основной сбор"),cfg.value("countMode"),choices({{"donations",QStringLiteral("По донатам с даты начала")},{"goal",QStringLiteral("По сумме активной цели DonateX")}})));
            }
            if(linked)actions.append(action("forget",QStringLiteral("Отключить")));
            QJsonObject c{{"title",serviceTitle(id)+QStringLiteral("   ·   ")+status},{"fields",fields},{"actions",actions},{"id",id}};
            c["site"]=id=="donationalerts"?"https://www.donationalerts.com/application/clients":id=="donatepay"?"https://"+cfg.value("host").toString("donatepay.ru"):QStringLiteral("https://donatex.gg");
            out.append(c);
        }
        QList<QPair<QString,QString>> codes;
        QJsonArray rateFields;
        const auto rates=state.value("rates").toObject();
        for(auto it=rates.begin();it!=rates.end();++it){
            codes.append({it.key(),it.key()});
            if(it.key()!="RUB")rateFields.append(field(it.key(),QStringLiteral("1 %1 в рублях").arg(it.key()),it.value(),cents));
        }
        QJsonArray view;
        for(const auto &pair:QList<QPair<QString,QString>>{{"showTitle",QStringLiteral("Название")},{"showAmount",QStringLiteral("Сумма")},{"showPercent",QStringLiteral("Проценты")},{"showBreakdown",QStringLiteral("Разбивка по сервисам")},
            {"showLastDonation",QStringLiteral("Всплывающее «+сумма»")},{"showTop",QStringLiteral("Чередовать с топом донатеров")}})view.append(field(pair.first,pair.second,main.value(pair.first).toBool()));
        view.append(field("topInterval",QStringLiteral("Менять страницу каждые, с"),main.value("topInterval").toInt(60),{{"min",10},{"max",600}}));
        view.append(field("topScope",QStringLiteral("Топ считать"),main.value("topScope").toString("goal"),choices({{"goal",QStringLiteral("По этому сбору")},{"all",QStringLiteral("По всем сборам")}})));
        view.append(field("textColor",QStringLiteral("Цвет текста"),main.value("textColor").toString("#ffffff")));
        view.append(field("currency",QStringLiteral("Валюта сборов"),currency,choices(codes)));
        card(QStringLiteral("Вид на стриме • для всех сборов"),view,{action("view",QStringLiteral("Сохранить"))});
        card(QStringLiteral("Свой дизайн из картинок"),{field("name",QStringLiteral("Название"),""),field("full",QStringLiteral("Заполненная полоска"),"",{{"file",true}}),field("empty",QStringLiteral("Пустая (можно не выбирать)"),"",{{"file",true}}),
            field("direction",QStringLiteral("Заполнение"),"up",choices({{"up",QStringLiteral("Снизу вверх")},{"down",QStringLiteral("Сверху вниз")},{"right",QStringLiteral("Слева направо")},{"left",QStringLiteral("Справа налево")},{"center",QStringLiteral("Из центра")},{"radial",QStringLiteral("По кругу")}})),
            field("layout",QStringLiteral("Текст"),"auto",choices({{"auto",QStringLiteral("Автоматически")},{"row",QStringLiteral("Справа от картинки")},{"column",QStringLiteral("Над картинкой")}}))},{action("designAdd",QStringLiteral("Добавить"))});
        QList<QPair<QString,QString>> custom;
        for(const auto d:state.value("customDesigns").toArray())custom.append({d.toObject().value("id").toString(),d.toObject().value("name").toString()});
        if(!custom.isEmpty())card(QStringLiteral("Удалить свой дизайн"),{field("entry",QStringLiteral("Дизайн"),custom.first().first,choices(custom))},{action("designRemove",QStringLiteral("Удалить"))});
        QList<QJsonObject> recent;
        for(const auto d:state.value("donations").toObject())recent<<d.toObject();
        std::sort(recent.begin(),recent.end(),[](const QJsonObject &a,const QJsonObject &b){return a.value("at").toInteger()>b.value("at").toInteger();});
        const auto names=QHash<QString,QString>(goals.begin(),goals.end());
        QList<QPair<QString,QString>> entries;
        const auto extra=state.value("goals").toArray();
        for(const auto &d:recent.mid(0,50))entries.append({d.value("key").toString(),QStringLiteral("%1 • %2 • %3 %4 → %5").arg(QDateTime::fromMSecsSinceEpoch(d.value("at").toInteger()).toString("dd.MM HH:mm"),
            d.value("name").toString().left(30),d.value("amount").toVariant().toString(),d.value("currency").toString(),names.value(destination(d,extra)).left(30))});
        if(!entries.isEmpty()){
            auto targets=goals;targets.prepend({"auto",QStringLiteral("Автоматически, по метке")});
            card(QStringLiteral("Последние донаты • перенести в другой сбор"),{field("entry",QStringLiteral("Донат"),entries.first().first,choices(entries)),field("goal",QStringLiteral("Сбор"),"auto",choices(targets))},{action("assign",QStringLiteral("Перенести"))});
        }
        QList<QPair<QString,QString>> manual;
        for(const auto m:state.value("manual").toArray()){
            const auto o=m.toObject();
            manual.prepend({o.value("id").toString(),QStringLiteral("%1 • %2 • %3 → %4").arg(QDateTime::fromMSecsSinceEpoch(o.value("at").toInteger()).toString("dd.MM HH:mm"),o.value("note").toString().left(30),o.value("amount").toVariant().toString(),names.value(o.value("goalId").toString("main")).left(30))});
        }
        if(!manual.isEmpty())card(QStringLiteral("Взносы вручную"),{field("entry",QStringLiteral("Взнос"),manual.first().first,choices(manual))},{action("removeManual",QStringLiteral("Удалить взнос"))});
        card(QStringLiteral("Курсы валют"),rateFields,{action("rates",QStringLiteral("Сохранить курсы"))});
        return out;
    }
public:
    std::function<void()> onChange;
    std::function<void(QUrl)> open;
    QUrl hub;                              // instant donations of DonateX, empty: only the poll
    QUrl alertsHub;                        // the same of DonationAlerts
    int payGap=21000;                      // DonatePay accepts one request in 20 seconds
    QString payHub;                        // and of DonatePay, %1 is its site
    std::function<void(QJsonObject)> onDonation;       // every new donation, for the alert
    bool instant(const QString &id="donatex") const {return id=="donationalerts"?alertsLine.ready():id=="donatepay"?payLine.ready():live.ready();}
    QList<QPair<QString,QString>> builtIn{{"jug",QStringLiteral("Кувшин с водой")},{"ring",QStringLiteral("Неоновое кольцо")}};
    explicit Funds(QString path,QObject *parent=nullptr,QNetworkAccessManager *manager=nullptr)
        :QObject(parent),owned(manager?nullptr:new QNetworkAccessManager),network(manager?*manager:*owned),file(path){
        QFile input(file);
        if(input.exists()){
            if(!input.open(QIODevice::ReadOnly))return;
            original=input.readAll();state=QJsonDocument::fromJson(original).object();
            if(!state.value("goal").isObject())return;
        }
        state=merge(defaults(),state);
        valid=true;publish();
        if(!manager){
            hub=QUrl("https://donatex.gg/api/public-donations-hub?affectsOnline=false");
            alertsHub=QUrl("wss://centrifugo.donationalerts.com/connection/websocket");
            payHub="wss://centrifugo.%1/connection/websocket";
        }
        alertsLine.onState=[this](bool on){due["donationalerts"]=0;if(on)problems.remove("donationalerts");if(onChange)onChange();};
        payLine.onState=[this](bool){due["donatepay"]=qMax(paidAsk+payGap,QDateTime::currentMSecsSinceEpoch());if(onChange)onChange();};
        alertsLine.onPush=[this](QJsonObject row){
            if(!service("donationalerts").value("enabled").toBool())return;
            int known=0;
            if(row.value("id").toVariant().toString().isEmpty()){due["donationalerts"]=0;tick();return;}
            // It has come this very moment, whatever time zone the message has.
            row["created_at"]=QDateTime::currentDateTimeUtc().toString("yyyy-MM-dd HH:mm:ss");
            if(record("donationalerts",{row},known))synced["donationalerts"]=QDateTime::currentMSecsSinceEpoch();
        };
        // The number in the channel may not be the one of the history, so a donation is taken only from there.
        payLine.onPush=[this](QJsonObject row){
            const auto inner=row.value("data").toObject().value("notification").toObject(),note=row.contains("notification")?row.value("notification").toObject():inner.isEmpty()?row:inner;
            if(!note.value("type").toString("donation").startsWith("donation"))return;
            awaited=3;due["donatepay"]=qMax(paidAsk+payGap,QDateTime::currentMSecsSinceEpoch());tick();
        };
        live.onState=[this](bool on){
            // Whatever came during the break is read from the history at once.
            due["donatex"]=0;due["goal"]=0;
            if(on)problems.remove("donatex");
            if(onChange)onChange();
        };
        live.onDonation=[this](QJsonObject row){
            if(!service("donatex").value("enabled").toBool())return;
            if(row.value("timestamp").toString().isEmpty())row["timestamp"]=QDateTime::currentDateTimeUtc().toString(Qt::ISODate);
            int known=0;
            if(record("donatex",{row},known))synced["donatex"]=QDateTime::currentMSecsSinceEpoch();
        };
        live.onGoal=[this](QJsonObject row){
            const QJsonValue goal=row.contains("goalAmount")?QJsonValue(row):QJsonValue(QJsonValue::Null);
            if(service("donatex").value("lastGoal")!=goal)patchService("donatex",{{"lastGoal",goal}});
        };
        loginLimit.setSingleShot(true);
        connect(&loginLimit,&QTimer::timeout,this,[this](){stopLogin();});
        connect(&login,&QTcpServer::newConnection,this,[this](){acceptLogin();});
        connect(&clock,&QTimer::timeout,this,[this](){tick();});clock.start(1000);
    }
    QJsonObject section(QString op,QString id,QJsonObject fields){
        if(!valid)return {{"error",QStringLiteral("Не удалось прочитать сборы. Проверьте файл Donate Goal.")}};
        QString notice;
        if(!op.isEmpty()){
            const auto error=change(op,id,fields,notice);
            if(!error.isEmpty())return {{"error",error}};
        }
        if(notice.isEmpty()){
            QStringList bad;
            for(auto it=problems.cbegin();it!=problems.cend();++it)bad<<serviceTitle(it.key())+": "+it.value();
            notice=bad.isEmpty()?QStringLiteral("Сборы • донаты приходят сами, пока Studio открыта"):bad.join(QStringLiteral(" • "));
        }
        return {{"state",QJsonObject{{"goals",totals(state)},{"native",true}}},{"cards",cards()},{"notice",notice}};
    }
};
static Funds &funds(){
    static auto *service=[]{
        auto *made=new Funds(QCoreApplication::applicationDirPath()+"/../../config/studio-services/donate/state.json",qApp);
        made->open=[](QUrl url){QDesktopServices::openUrl(url);};
        made->builtIn=StudioDonate::catalog();
        return made;
    }();
    return *service;
}
}
