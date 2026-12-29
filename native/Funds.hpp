#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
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
            const auto expr=(tag.startsWith('#')?QString():QStringLiteral("(?<![\\p{L}\\p{N}_])"))+QRegularExpression::escape(tag)+QStringLiteral("(?![\\p{L}\\p{N}_])");
            const auto hit=QRegularExpression(expr).match(message);
            if(hit.hasMatch()&&hit.capturedStart()<first){first=hit.capturedStart();best=id;}
        }
    }
    return best;
}
static QJsonArray totals(const QJsonObject &state){
    auto primary=state.value("goal").toObject();
    primary["id"]="main";primary["baselines"]=state.value("baselines");
    const auto currency=primary.value("currency").toString("RUB");
    auto rate=[&](QString code){return code=="RUB"?1.:state.value("rates").toObject().value(code).toDouble();};
    const auto extra=state.value("goals").toArray();
    auto all=extra;all.prepend(primary);
    const auto dx=state.value("services").toObject().value("donatex").toObject();
    const bool fromGoal=dx.value("enabled").toBool()&&dx.value("countMode")=="goal";
    QHash<QString,double> sums;
    QHash<QString,qint64> starts;
    for(auto item:all){
        auto row=item.toObject();const auto id=row.value("id").toString();
        starts[id]=QDateTime::fromString(row.value("startAt").toString(),Qt::ISODate).toMSecsSinceEpoch();
        auto baseline=row.value("baselines").toObject();
        sums[id]=0;
        for(auto val:baseline)sums[id]+=val.toDouble();
    }
    const double divisor=rate(currency);
    if(fromGoal&&divisor>0)sums["main"]+=dx.value("lastGoal").toObject().value("currentAmount").toDouble()/divisor;
    for(auto item:state.value("donations").toObject()){
        const auto d=item.toObject();
        const auto id=destination(d,extra);
        if(d.value("at").toInteger()<starts.value(id)||(fromGoal&&id=="main"&&d.value("service")=="donatex"))continue;
        if(divisor>0)sums[id]+=d.value("amount").toDouble()*rate(d.value("currency").toString("RUB"))/divisor;
    }
    for(auto item:state.value("manual").toArray()){
        const auto m=item.toObject();
        sums[m.value("goalId").toString("main")]+=m.value("amount").toDouble();
    }
    QJsonArray result;
    for(auto item:all){
        const auto row=item.toObject();
        const auto id=row.value("id").toString();
        const auto amount=qRound64(sums.value(id)*100.)/100.;
        result.append(QJsonObject{{"goalId",id},{"id",id},{"kind","goal"},{"title",row.value("title")},{"name",row.value("title")},
            {"target",row.value("target")},{"value",amount},{"total",amount},{"currency",currency}});
    }
    return result;
}
class Funds final:public QObject {
    QNetworkAccessManager network;
    QTimer clock;
    QJsonObject state;
    QString file;
    QByteArray original;
    QSet<QString> busy,failed;
    bool valid=false;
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
    void publish(){StudioNative::feed().publish("funds",{{"rows",totals(state)}});}
    void poll(QString service,int page=0,QString cursor={}){
        const auto cfg=state.value("services").toObject().value(service).toObject();
        if(!valid||busy.contains(service)||!cfg.value("enabled").toBool())return;
        const bool pay=service=="donatepay",da=service=="donationalerts";
        const bool goal=!pay&&!da&&cfg.value("countMode")=="goal";
        const auto token=cfg.value(pay?"apiKey":da?"accessToken":"token").toString();
        if(token.isEmpty())return;
        const bool refresh=da&&!cfg.value("refreshToken").toString().isEmpty()&&cfg.value("expiresAt").toInteger()<QDateTime::currentMSecsSinceEpoch()+300000;
        QUrl url;
        if(pay){
            auto host=cfg.value("host").toString("donatepay.ru").toLower();
            if(host!="donatepay.ru"&&host!="donatepay.eu"){failed.insert(service);return;}
            url=QUrl("https://"+host+"/api/v1/transactions");
            QUrlQuery q;q.addQueryItem("access_token",token);q.addQueryItem("type","donation");q.addQueryItem("status","success");
            q.addQueryItem("limit","100");q.addQueryItem("order","DESC");
            if(!cursor.isEmpty())q.addQueryItem("before",cursor);
            url.setQuery(q);
        }else if(da)url=QUrl(refresh?QStringLiteral("https://www.donationalerts.com/oauth/token"):QStringLiteral("https://www.donationalerts.com/api/v1/alerts/donations?page=%1").arg(page+1));
        else url=QUrl(goal?QStringLiteral("https://donatex.gg/api/v1/goals/current"):QStringLiteral("https://donatex.gg/api/v1/donations?take=100&hideTest=true&sortOrder=NewestFirst&skip=%1").arg(page*100));
        QNetworkRequest req(url);
        req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::ManualRedirectPolicy);
        req.setTransferTimeout(15000);
        req.setRawHeader("Accept","application/json");
        busy.insert(service);
        QNetworkReply *reply=nullptr;
        if(refresh){
            req.setHeader(QNetworkRequest::ContentTypeHeader,"application/x-www-form-urlencoded");
            QByteArray form="grant_type=refresh_token&scope=oauth-user-show%20oauth-donation-index";
            for(const auto &pair:QList<QPair<QString,QString>>{{"refresh_token","refreshToken"},{"client_id","clientId"},{"client_secret","clientSecret"}})
                form+="&"+pair.first.toUtf8()+"="+QUrl::toPercentEncoding(cfg.value(pair.second).toString());
            reply=network.post(req,form);
        }else{
            if(!pay)req.setRawHeader("Authorization","Bearer "+token.toUtf8());
            reply=network.get(req);
        }
        connect(reply,&QNetworkReply::finished,this,[this,reply,service,refresh,pay,da,goal,cfg,page](){
            busy.remove(service);reply->deleteLater();
            const auto doc=QJsonDocument::fromJson(reply->readAll());
            const auto body=doc.object();
            if(reply->error()!=QNetworkReply::NoError||doc.isNull()||body.value("status")=="error"||reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt()!=200){failed.insert(service);return;}
            auto next=state;
            if(goal||refresh){
                auto services=state.value("services").toObject(),updated=cfg;
                if(refresh){
                    if(body.value("access_token").toString().isEmpty()){failed.insert(service);return;}
                    updated["accessToken"]=body.value("access_token");
                    if(!body.value("refresh_token").toString().isEmpty())updated["refreshToken"]=body.value("refresh_token");
                    updated["expiresAt"]=QDateTime::currentMSecsSinceEpoch()+qint64(body.value("expires_in").toInt(3600))*1000;
                }else updated["lastGoal"]=body;
                services[service]=updated;next["services"]=services;
                if(!save(next)){failed.insert(service);return;}
                failed.remove(service);return;
            }
            const auto records=doc.isArray()?doc.array():body.value("data").toArray();
            auto donations=state.value("donations").toObject();
            bool known=false,changed=false;
            for(auto entry:records){
                const auto row=entry.toObject();
                auto id=row.value("id").toVariant().toString();
                if(id.isEmpty()||row.value("isTest").toBool())continue;
                const auto key=service+":"+id;
                if(donations.contains(key)){known=true;continue;}
                auto raw=row.value(pay||da?"created_at":"timestamp");
                auto date=(raw.isObject()?raw.toObject().value("date"):raw).toString().replace(' ','T');
                if(!QRegularExpression("(Z|[+-][0-9]{2}:[0-9]{2})$").match(date).hasMatch())date+=pay&&raw.toObject().value("timezone")!="UTC"?"+03:00":"Z";
                const auto at=QDateTime::fromString(date,Qt::ISODate);
                const bool rub=row.value("amountInRub").isDouble();
                const auto amount=row.value(pay?"sum":rub?"amountInRub":"amount").toVariant().toDouble();
                if(!at.isValid()||!std::isfinite(amount)||amount<=0)continue;
                const auto vars=row.value("vars").toObject();
                auto currency=rub?QStringLiteral("RUB"):row.value("currency").toString(pay&&cfg.value("host")=="donatepay.eu"?"EUR":"RUB").toUpper();
                donations[key]=QJsonObject{{"service",service},{"key",key},{"id",id},{"currency",currency},{"amount",amount},{"at",at.toMSecsSinceEpoch()},
                    {"name",pay?vars.value("name").toString(row.value("name").toString()):row.value("username").toString()},
                    {"message",pay?vars.value("comment").toString(row.value("comment").toString()):row.value("message").toString()}};
                changed=true;
            }
            next["donations"]=donations;
            if(changed&&!save(next)){failed.insert(service);return;}
            failed.remove(service);
            if(!known&&!records.isEmpty()&&page<19){
                if(da&&!body.value("links").toObject().value("next").toString().isEmpty())poll(service,page+1);
                if(!da&&records.size()==100){
                    if(!pay)poll(service,page+1);
                    else backlog=records.last().toObject().value("id").toVariant().toString();
                }
            }
        });
    }
    QString backlog;
public:
    explicit Funds(QString path,QObject *parent=nullptr):QObject(parent),file(path){
        QFile input(file);
        if(input.exists()){
            if(!input.open(QIODevice::ReadOnly))return;
            original=input.readAll();state=QJsonDocument::fromJson(original).object();
            if(!state.value("goal").isObject())return;
        }else state["goal"]=QJsonObject{{"title",QStringLiteral("Основной сбор")},{"target",50000},{"currency","RUB"},{"startAt",QDateTime::currentDateTimeUtc().toString(Qt::ISODate)}};
        valid=true;publish();
        auto sync=[this](){poll("donationalerts");poll("donatex");const auto cursor=backlog;backlog.clear();poll("donatepay",0,cursor);};
        connect(&clock,&QTimer::timeout,this,sync);clock.start(30000);sync();
    }
    QJsonObject section(QString op,QString id,QJsonObject fields){
        auto error=[](){return QJsonObject{{"error",QStringLiteral("Не удалось прочитать или сохранить сборы. Проверьте файл Donate Goal.")}};};
        if(!valid)return error();
        if(op=="save"||op=="manual"){
            auto next=state;
            auto list=state.value("goals").toArray();
            int pos=-1;
            for(int i=0;i<list.size();++i)if(list.at(i).toObject().value("id")==id)pos=i;
            if(pos<0&&id!="main")return error();
            if(op=="manual"){
                const auto amount=fields.value("amount").toDouble();
                if(amount<=0)return {{"error",QStringLiteral("Укажите сумму взноса")}};
                auto manual=next.value("manual").toArray();
                manual.append(QJsonObject{{"id",QUuid::createUuid().toString(QUuid::WithoutBraces)},{"goalId",id},{"amount",amount},{"at",QDateTime::currentMSecsSinceEpoch()},{"note","Studio"}});
                next["manual"]=manual;
            }else{
                auto row=pos<0?state.value("goal").toObject():list.at(pos).toObject();
                row["title"]=fields.value("title").toString().trimmed();row["target"]=fields.value("target");
                if(pos<0)next["goal"]=row;
                else{list[pos]=row;next["goals"]=list;}
            }
            if(!save(next))return error();
        }
        return {{"state",QJsonObject{{"goals",totals(state)},{"native",true}}},{"notice",failed.isEmpty()?QStringLiteral("Сборы • синхронизация подключённых сервисов каждые 30 с"):QStringLiteral("Ошибка синхронизации • ")+QStringList(failed.values()).join(", ")}};
    }
};
static Funds &funds(){
    static auto *service=new Funds(QCoreApplication::applicationDirPath()+"/../../config/studio-services/donate/state.json",qApp);
    return *service;
}
}
