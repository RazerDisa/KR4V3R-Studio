// Instant donations of DonationAlerts and DonatePay against a real Centrifugo 2. Argument: its address, 127.0.0.1:8000
#include <QtCore>
#include <QtGui>
#include <cmath>
#include <QtNetwork>
#include <memory>
#include <functional>
#include <limits>
namespace StudioNative{struct Feed{QJsonArray rows;void publish(const QString&,const QJsonObject&m){rows=m.value("rows").toArray();}};static Feed&feed(){static Feed f;return f;}}
namespace StudioDonate{static const QList<QPair<QString,QString>>&catalog(){static QList<QPair<QString,QString>> l;return l;}}
#include "../native/Realtime.hpp"
#include "../native/Centrifugo.hpp"
#include "../native/Funds.hpp"
static int bad=0,all=0;
#define OK(x) do{++all;if(!(x)){++bad;qWarning("FAIL %d: %s",__LINE__,#x);}}while(0)
static void spin(int ms){QEventLoop l;QTimer::singleShot(ms,&l,&QEventLoop::quit);l.exec();}
template<class F> static bool until(F f,int ms=8000){QElapsedTimer t;t.start();while(!f()&&t.elapsed()<ms)spin(10);return f();}
static QByteArray sign(const QJsonObject &claims){
    const auto f=QByteArray::Base64UrlEncoding|QByteArray::OmitTrailingEquals;
    const auto head=QByteArray("{\"alg\":\"HS256\",\"typ\":\"JWT\"}").toBase64(f)+"."+QJsonDocument(claims).toJson(QJsonDocument::Compact).toBase64(f);
    return head+"."+QMessageAuthenticationCode::hash(head,"secret",QCryptographicHash::Sha256).toBase64(f);
}
static QString when(int ago=0,int zone=0){return QDateTime::currentDateTimeUtc().addSecs(zone-ago).toString("yyyy-MM-dd HH:mm:ss");}
// Both web sites in one small server
struct Net:QNetworkAccessManager{
    QTcpServer srv;QJsonArray alerts,paid;QHash<QString,int> seen;QStringList paths,scopes;bool mayListen=true,leak=false;
    QList<qint64> payTimes;
    Net(){srv.listen(QHostAddress::LocalHost);connect(&srv,&QTcpServer::newConnection,this,[this]{auto*s=srv.nextPendingConnection();connect(s,&QTcpSocket::disconnected,s,&QObject::deleteLater);
        connect(s,&QTcpSocket::readyRead,s,[this,s]{
            auto all=s->property("in").toByteArray()+s->readAll();s->setProperty("in",all);
            const auto cut=all.indexOf("\r\n\r\n");if(cut<0)return;
            int size=0;QByteArray auth;for(const auto&l:all.left(cut).split('\n')){if(l.toLower().startsWith("content-length:"))size=l.mid(15).trimmed().toInt();if(l.toLower().startsWith("authorization:"))auth=l.mid(14).trimmed();}
            if(all.size()<cut+4+size)return;
            const QUrl url(QString::fromLatin1("http://x"+all.split(' ').at(1)));const auto path=url.path();const auto body=QJsonDocument::fromJson(all.mid(cut+4)).object();
            ++seen[path];int code=200;QJsonObject out;const auto key=QUrlQuery(url).queryItemValue("access_token");
            const bool good=auth=="Bearer DA"||key=="PAY"||body["access_token"]=="PAY";
            if(!good&&path!="/oauth/token")code=401;
            else if(path=="/api/v1/user/oauth")out={{"data",QJsonObject{{"id",77},{"name","Стример"},{"socket_connection_token",QString(sign({{"sub","77"}}))}}}};
            else if(path=="/api/v1/centrifuge/subscribe"){if(!mayListen)code=403;else{const auto ch=body["channels"].toArray().at(0).toString();if(ch!="$alerts:donation_77")leak=true;out={{"channels",QJsonArray{QJsonObject{{"channel",ch},{"token",QString(sign({{"client",body["client"]},{"channel",ch}}))}}}}};}}
            else if(path=="/api/v2/socket/token"){if(body.contains("client")){const auto ch=body["channels"].toArray().at(0).toString();if(ch!="$public:55")leak=true;out={{"channels",QJsonArray{QJsonObject{{"channel",ch},{"token",QString(sign({{"client",body["client"]},{"channel",ch}}))}}}}};}else out={{"token",QString(sign({{"sub","55"}}))}};}
            else if(path=="/api/v1/alerts/donations")out={{"data",alerts},{"links",QJsonObject()}};
            else if(path=="/api/v1/transactions"){payTimes<<QDateTime::currentMSecsSinceEpoch();out={{"status","success"},{"data",paid}};}
            else if(path=="/oauth/token"){out={{"access_token","DA"},{"refresh_token","R"},{"expires_in",3600}};scopes<<QUrlQuery(QString::fromLatin1(all.mid(cut+4))).queryItemValue("scope",QUrl::FullyDecoded);}
            else code=404;
            const auto text=QJsonDocument(out).toJson();
            s->write("HTTP/1.1 "+QByteArray::number(code)+" X\r\nContent-Type: application/json\r\nConnection: close\r\nContent-Length: "+QByteArray::number(text.size())+"\r\n\r\n"+text);s->disconnectFromHost();
        });});}
    QNetworkReply*createRequest(Operation o,const QNetworkRequest&r,QIODevice*d)override{auto u=r.url();u.setScheme("http");u.setHost("127.0.0.1");u.setPort(srv.serverPort());QNetworkRequest q(r);q.setUrl(u);return QNetworkAccessManager::createRequest(o,q,d);}
};
int main(int c,char**v){QCoreApplication a(c,v);QNetworkProxyFactory::setUseSystemConfiguration(false);QTemporaryDir dir;const QString base=v[1];
    QNetworkAccessManager http;
    auto api=[&](QJsonObject msg){QNetworkRequest q(QUrl("http://"+base+"/api"));q.setRawHeader("Authorization","apikey api");q.setHeader(QNetworkRequest::ContentTypeHeader,"application/json");auto*r=http.post(q,QJsonDocument(msg).toJson());until([&]{return r->isFinished();});const auto out=r->readAll();if(r->error()||out.contains("error"))qWarning()<<out;r->deleteLater();};
    auto publish=[&](const QString&ch,QJsonObject data){api({{"method","publish"},{"params",QJsonObject{{"channel",ch},{"data",data}}}});};
    auto total=[]{return StudioNative::feed().rows.at(0).toObject()["total"].toDouble();};
    const QString alerts="$alerts:donation_77",paid="$public:55";
    const QUrl hub("ws://"+base+"/connection/websocket");
    Net n;
    {
        StudioFunds::Funds f(dir.filePath("d/state.json"),nullptr,&n);f.alertsHub=hub;f.payHub=hub.toString();f.payGap=1500;
        QList<QJsonObject> told;f.onDonation=[&](QJsonObject d){told<<d;};
        f.section("save","main",{{"startAt",QDateTime::currentDateTime().addDays(-1).toString("dd.MM.yyyy HH:mm")}});
        // DonationAlerts is connected through the real login
        f.section("service","donationalerts",{{"enabled",false},{"clientId","1"},{"clientSecret","s"}});
        QString scope,state;f.open=[&](QUrl u){const QUrlQuery q(u);scope=q.queryItemValue("scope",QUrl::FullyDecoded);state=q.queryItemValue("state");};
        f.section("connect","donationalerts",{{"enabled",true},{"clientId","1"},{"clientSecret",""}});
        OK(scope.contains("oauth-donation-subscribe"));
        {QTcpSocket s;s.connectToHost(QHostAddress::LocalHost,3777);if(until([&]{return s.state()==QAbstractSocket::ConnectedState;})){s.write("GET /auth/donationalerts/callback?code=abc&state="+state.toLatin1()+" HTTP/1.1\r\n\r\n");spin(200);}}
        OK(until([&]{return f.instant("donationalerts");}));spin(1300);
        const int polls=n.seen["/api/v1/alerts/donations"];
        QElapsedTimer t;t.start();
        publish(alerts,{{"id",1},{"username","Петя"},{"message","привет 🎉"},{"amount",150.5},{"currency","RUB"},{"created_at",when()}});
        OK(until([&]{return told.size()==1;},1500));qInfo("DonationAlerts: %lld ms",t.elapsed());
        OK(!told.isEmpty()&&told[0]["name"]=="Петя"&&told[0]["rub"]==150.5&&told[0]["message"]==QStringLiteral("привет 🎉"));OK(total()==150.5);
        publish(alerts,{{"id",1},{"username","Петя"},{"amount",150.5},{"currency","RUB"},{"created_at",when()}});
        publish(alerts,{{"id",2},{"username",QJsonValue()},{"amount","10"},{"currency","USD"}});                       // no name, no date
        publish(alerts,{{"id",3},{"amount",-5},{"currency","RUB"}});publish(alerts,{{"x",1}});
        OK(until([&]{return told.size()==2;},2000));spin(200);OK(told.size()==2&&told[1]["rub"]==950&&told[1]["name"]==QStringLiteral("Аноним"));
        // The history with the same donations does not repeat them
        n.alerts={QJsonObject{{"id",1},{"username","Петя"},{"amount",150.5},{"currency","RUB"},{"created_at",when(5)}},QJsonObject{{"id",2},{"amount",10},{"currency","USD"},{"created_at",when(5)}}};
        OK(n.seen["/api/v1/alerts/donations"]<=polls+1);
        OK(QString(QJsonDocument(f.section("","",{})).toJson()).contains(QStringLiteral("мгновенно")));
        // The connection breaks and comes back, a donation of the break is taken from the history
        n.alerts.prepend(QJsonObject{{"id",4},{"username","Вася"},{"amount",5},{"currency","RUB"},{"created_at",when(2)}});
        api({{"method","disconnect"},{"params",QJsonObject{{"user","77"}}}});
        OK(until([&]{return !f.instant("donationalerts");}));OK(until([&]{return told.size()==3;},4000));OK(until([&]{return f.instant("donationalerts");}));
        // DonatePay: the channel is a signal, the history holds the donation
        f.section("service","donatepay",{{"enabled",true},{"apiKey","PAY"},{"host","donatepay.ru"}});
        OK(until([&]{return f.instant("donatepay");}));spin(1800);told.clear();
        auto row=[](int id,double sum,int ago=0){return QJsonObject{{"id",id},{"sum",QString::number(sum)},{"created_at",QJsonObject{{"date",when(ago,10800)+".000000"},{"timezone","Europe/Moscow"}}},{"vars",QJsonObject{{"name","Оля"},{"comment","ура"}}}};};
        auto note=[](double sum){return QJsonObject{{"notification",QJsonObject{{"id",900100},{"type","donation"},{"vars",QJsonObject{{"name","Оля"},{"sum",sum}}}}}};};
        n.paid.prepend(row(501,200));t.start();publish(paid,note(200));
        OK(until([&]{return told.size()==1;},1500));qInfo("DonatePay: %lld ms",t.elapsed());OK(!told.isEmpty()&&told[0]["name"]=="Оля"&&told[0]["amount"]==200&&told[0]["message"]==QStringLiteral("ура"));
        // Two at once, and the history is late: the pause between requests is kept, nothing is lost or doubled
        publish(paid,note(1));publish(paid,note(2));QTimer::singleShot(2200,[&]{n.paid.prepend(row(502,1));n.paid.prepend(row(503,2));});
        OK(until([&]{return told.size()==3;},6000));spin(1800);OK(told.size()==3);
        int close=0;for(int i=1;i<n.payTimes.size();++i)close+=n.payTimes[i]-n.payTimes[i-1]<1400;OK(close==0);
        publish(paid,{{"notification",QJsonObject{{"type","follow"}}}});const int asks=n.payTimes.size();spin(1700);OK(n.payTimes.size()==asks);
        OK(f.instant("donationalerts")&&f.instant("donatepay"));
        spin(11000);OK(f.instant("donationalerts")&&f.instant("donatepay"));                                            // our ping is understood
        // Off: the connection is closed
        f.section("service","donationalerts",{{"enabled",false},{"clientId","1"},{"clientSecret",""}});OK(until([&]{return !f.instant("donationalerts");},2500));OK(f.instant("donatepay"));
        f.section("forget","donatepay",{});OK(until([&]{return !f.instant("donatepay");},2500));OK(!n.leak);
    }
    {   // An old sign-in without the right: polls as before and says what to do, without asking all the time
        Net m;m.mayListen=false;const auto file=dir.filePath("o/state.json");QDir().mkpath(dir.filePath("o"));
        {StudioFunds::Funds f(file,nullptr,&m);f.section("service","donationalerts",{{"enabled",true},{"clientId","1"},{"clientSecret","s"}});}
        {QFile x(file);(void)x.open(QIODevice::ReadWrite);auto o=QJsonDocument::fromJson(x.readAll()).object();auto s=o["services"].toObject();auto d=s["donationalerts"].toObject();d["accessToken"]="DA";d["refreshToken"]="R";d["expiresAt"]=1;s["donationalerts"]=d;o["services"]=s;x.resize(0);x.write(QJsonDocument(o).toJson());}
        StudioFunds::Funds f(file,nullptr,&m);f.alertsHub=hub;
        OK(until([&]{return m.seen["/api/v1/centrifuge/subscribe"]==1;}));spin(3500);OK(m.seen["/api/v1/centrifuge/subscribe"]==1&&!f.instant("donationalerts"));
        OK(m.scopes==QStringList{"oauth-user-show oauth-donation-index"});                                              // an old key is renewed with its own rights
        OK(QString(QJsonDocument(f.section("","",{})).toJson()).contains(QStringLiteral("Подключить заново»")));OK(m.seen["/api/v1/alerts/donations"]>=1);
    }
    qInfo("%d checks, %d failed",all,bad);return bad?1:0;}
