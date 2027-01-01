// Instant donations against a real SignalR server (tests/hub). Argument: address of the server.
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
static int bad=0;
#define OK(x) do{if(!(x)){++bad;qWarning("FAIL %d: %s",__LINE__,#x);}}while(0)
static void spin(int ms){QEventLoop l;QTimer::singleShot(ms,&l,&QEventLoop::quit);l.exec();}
template<class F> static bool until(F f,int ms=8000){QElapsedTimer t;t.start();while(!f()&&t.elapsed()<ms)spin(20);return f();}
// The history of DonateX is empty here: donations may come only from the hub.
struct Net:QNetworkAccessManager{int polls=0;QTcpServer srv;Net(){srv.listen(QHostAddress::LocalHost);connect(&srv,&QTcpServer::newConnection,this,[this]{auto*s=srv.nextPendingConnection();connect(s,&QTcpSocket::readyRead,s,[s]{s->readAll();s->write("HTTP/1.1 200 X\r\nConnection: close\r\nContent-Length: 2\r\n\r\n[]");s->disconnectFromHost();});});}
 QNetworkReply*createRequest(Operation o,const QNetworkRequest&r,QIODevice*d)override{if(r.url().path().endsWith("/donations"))++polls;QNetworkRequest q(r);q.setUrl(QUrl(QString("http://127.0.0.1:%1/").arg(srv.serverPort())));return QNetworkAccessManager::createRequest(o,q,d);}};
int main(int c,char**v){QCoreApplication a(c,v);QNetworkProxyFactory::setUseSystemConfiguration(false);QTemporaryDir dir;const QString base=v[1];
 QNetworkAccessManager http;
 auto wire=[&](QString what,QByteArray body=QByteArray()){QNetworkRequest q(QUrl(base+(what=="seen"?"/seen":"/act?do="+what)));q.setHeader(QNetworkRequest::ContentTypeHeader,"application/json");auto*r=what=="seen"?http.get(q):http.post(q,body);until([&]{return r->isFinished();});auto out=r->readAll();r->deleteLater();return QString::fromUtf8(out);};
 auto total=[]{return StudioNative::feed().rows.at(0).toObject()["total"].toDouble();};
 Net n;const QUrl hub(base+"/api/public-donations-hub?affectsOnline=false");
 {StudioFunds::Funds f(dir.filePath("d/state.json"),nullptr,&n);f.hub=hub;
  f.section("save","main",{{"startAt",QDateTime::currentDateTime().addDays(-1).toString("dd.MM.yyyy HH:mm")}});
  OK(!f.section("service","donatex",{{"enabled",true},{"token","KEY"}}).contains("error"));
  OK(until([&]{return f.instant();}));spin(1300);
   const auto now=QDateTime::currentDateTimeUtc().toString("yyyy-MM-ddTHH:mm:ss.zzz")+"Z";
  QElapsedTimer t;t.start();
  wire("DonationCreated",("{\"id\":\"7\",\"username\":\"Петя\",\"amountInRub\":150,\"amount\":2,\"currency\":\"USD\",\"message\":\"привет 🎉\",\"timestamp\":\""+now+"\"}").toUtf8());
  OK(until([&]{return total()==150;},1000));OK(t.elapsed()<1000);
  const auto event=StudioNative::feed().rows.at(0).toObject()["event"].toObject();OK(event["name"]=="Петя");
  // The same donation twice, a test one, one without a date, a long one
  wire("DonationCreated",("{\"id\":\"7\",\"username\":\"Петя\",\"amountInRub\":150,\"timestamp\":\""+now+"\"}").toUtf8());
  wire("DonationCreated","{\"id\":\"8\",\"amountInRub\":999,\"isTest\":true,\"timestamp\":\""+now.toUtf8()+"\"}");
  wire("DonationCreated","{\"id\":\"9\",\"amountInRub\":50}");
  wire("DonationCreated","{\"id\":\"10\",\"amountInRub\":1,\"message\":\""+QByteArray(70000,'x')+"\"}");
  OK(until([&]{return total()==201;},2000));spin(200);OK(total()==201);
  wire("GoalUpdated","{\"name\":\"DX\",\"goalAmount\":900,\"currentAmount\":300}");spin(200);
  f.section("service","donatex",{{"enabled",true},{"token",""},{"countMode","goal"}});OK(total()==300);
  f.section("service","donatex",{{"enabled",true},{"token",""},{"countMode","donations"}});
  OK(QString(QJsonDocument(f.section("","",{})).toJson()).contains(QStringLiteral("мгновенно")));
  spin(1200);const int polls=n.polls;
  spin(11000);OK(f.instant());OK(n.polls==polls);                       // alive after our own ping, no needless polls
  // The connection breaks: history is read, then the hub comes back
  wire("drop");OK(until([&]{return !f.instant();}));OK(until([&]{return n.polls>polls;},3000));
  OK(until([&]{return f.instant();}));
  wire("DonationCreated","{\"id\":\"11\",\"amountInRub\":9}");OK(until([&]{return total()==210;},1000));
  // Turned off: the key is no longer used
  f.section("service","donatex",{{"enabled",false},{"token",""}});OK(until([&]{return !f.instant();},2500));
 }
 {StudioFunds::Realtime r;bool on=false;r.onState=[&](bool x){on=x;};r.use(hub,"WRONG");spin(600);OK(!on);
  r.use(hub,"KEY");OK(until([&]{return on;}));r.use(QUrl("http://127.0.0.1:1/x"),"KEY");spin(300);OK(!on);r.use(QUrl(),"");}
 const auto seen=wire("seen").split(' ');OK(seen.at(0).toInt()==3);OK(seen.at(1).toInt()>=1);OK(seen.at(2).toInt()==0);
 qInfo("realtime failures %d",bad);return bad;}
