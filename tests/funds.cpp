// Native donation goals: services are replaced by a local mock, totals are compared with Donate Goal itself.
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
struct Mock:QTcpServer{QStringList log;QHash<QString,QPair<int,QByteArray>> replies;
 Mock(){listen(QHostAddress::LocalHost);connect(this,&QTcpServer::newConnection,this,[this]{auto*s=nextPendingConnection();connect(s,&QTcpSocket::readyRead,s,[this,s]{auto all=s->readAll();if(!all.contains("\r\n\r\n"))return;auto path=QString(all.split(' ')[1]);log<<path+" "+QString(all.contains("Bearer")?"B":"-")+" "+QString(all.split('\n').last());
  QPair<int,QByteArray> r{404,"{}"};for(auto it=replies.begin();it!=replies.end();++it)if(path.startsWith(it.key())&&(r.first==404||true))r=*it;
  s->write("HTTP/1.1 "+QByteArray::number(r.first)+" X\r\nConnection: close\r\nContent-Length: "+QByteArray::number(r.second.size())+"\r\n\r\n"+r.second);s->disconnectFromHost();});});}};
struct Net:QNetworkAccessManager{int port;QNetworkReply*createRequest(Operation o,const QNetworkRequest&r,QIODevice*d)override{QNetworkRequest q(r);QUrl u=r.url();OK(u.scheme()=="https");u.setPath("/"+u.host()+u.path());u.setScheme("http");u.setHost("127.0.0.1");u.setPort(port);q.setUrl(u);return QNetworkAccessManager::createRequest(o,q,d);}};
static void spin(int ms){QEventLoop l;QTimer::singleShot(ms,&l,&QEventLoop::quit);l.exec();}
static bool same(QJsonArray a,QJsonArray b){if(a.size()!=b.size())return false;for(int i=0;i<a.size();++i){auto x=a[i].toObject(),y=b[i].toObject();auto s=[](QJsonObject o){QStringList l;for(auto v:o["services"].toArray())l<<v.toString();l.sort();return l;};if(x["name"]!=y["name"]||x["count"]!=y["count"]||qAbs(x["amount"].toDouble()-y["amount"].toDouble())>.0101||s(x)!=s(y))return false;}return true;}
int main(int c,char**v){QCoreApplication a(c,v);qputenv("no_proxy","*");QNetworkProxyFactory::setUseSystemConfiguration(false);QTemporaryDir dir;auto path=dir.filePath("d/state.json");
 Mock m;Net n;n.port=m.serverPort();
 auto iso=[](int minutes){return QDateTime::currentDateTimeUtc().addSecs(minutes*60).toString("yyyy-MM-ddTHH:mm:ss")+"Z";};
 using namespace StudioFunds;
 auto goal=[](QString id){for(auto r:StudioNative::feed().rows)if(r.toObject()["id"]==id)return r.toObject();return QJsonObject();};
 {Funds f(path,nullptr,&n);
  auto s=f.section("","",{});OK(s["cards"].toArray().size()>6);
  OK(f.section("create","",{{"title","Камера"},{"target",1000}}).contains("error"));
  OK(!f.section("create","",{{"title","Камера"},{"target",1000},{"tags","#Камера, cam"},{"design","ring"}}).contains("error"));
  auto id=StudioNative::feed().rows[1].toObject()["id"].toString();
  OK(f.section("create","",{{"title","X"},{"target",1000},{"tags","#камера"}}).contains("error"));
  OK(f.section("save","main",{{"startAt","чушь"}}).contains("error"));
  OK(!f.section("save","main",{{"title","Микрофон"},{"target",5000},{"startAt",QDateTime::currentDateTime().addDays(-1).toString("dd.MM.yyyy HH:mm")},{"base_donatepay",10}}).contains("error"));
  OK(goal("main")["total"].toDouble()==10);
  OK(!f.section("save",id,{{"startAt",QDateTime::currentDateTime().addSecs(-600).toString("dd.MM.yyyy HH:mm")}}).contains("error"));
  // DonateX
  m.replies["/donatex.gg/api/v1/user/me"]={200,"{\"username\":\"streamer\"}"};
  m.replies["/donatex.gg/api/v1/goals/current"]={200,"{\"name\":\"DX цель\",\"goalAmount\":9500,\"currentAmount\":700}"};
  m.replies["/donatex.gg/api/v1/donations"]={200,("[{\"id\":2,\"username\":\"Петя\",\"amount\":1,\"amountInRub\":95,\"message\":\"на #камера\",\"timestamp\":\""+iso(-1)+"\"},{\"id\":1,\"username\":\"петя\",\"amountInRub\":100,\"message\":\"#камера2\",\"timestamp\":\""+iso(-60)+"\"},{\"id\":3,\"isTest\":true,\"amountInRub\":5,\"timestamp\":\""+iso(0)+"\"}]").toUtf8()};
  OK(f.section("service","donatex",{{"enabled",true},{"token",""}}).contains("error"));
  OK(!f.section("service","donatex",{{"enabled",false},{"token","SECRETDX"}}).contains("error"));
  spin(400);
  OK(goal("main")["total"].toDouble()==110);OK(goal(id)["total"].toDouble()==95);
  OK(goal(id)["event"].toObject()["name"]=="Петя");OK(!goal("main").contains("event"));
  auto shown=QString(QJsonDocument(f.section("","",{})).toJson());OK(shown.contains("streamer"));OK(!shown.contains("SECRETDX"));
  f.section("service","donatex",{{"enabled",true},{"token",""},{"countMode","goal"}});OK(goal("main")["total"].toDouble()==710);
  OK(!f.section("importGoal","main",{}).contains("error"));OK(goal("main")["target"].toDouble()==9500);
  f.section("service","donatex",{{"enabled",true},{"countMode","donations"}});
  // reassignment, top
  f.section("assign","",{{"entry","donatex:2"},{"goal","main"}});OK(goal("main")["total"].toDouble()==205);
  auto top=goal("main")["top"].toArray();OK(top.size()==1&&top[0].toObject()["name"]=="Петя"&&top[0].toObject()["count"].toInt()==2);
  f.section("assign","",{{"entry","donatex:2"},{"goal","auto"}});OK(goal(id)["total"].toDouble()==95);
  // manual + test
  f.section("manual",id,{{"amount",50},{"note","Друг"}});OK(goal(id)["total"].toDouble()==145);
  f.section("test",id,{{"amount",77}});OK(goal(id)["total"].toDouble()==145&&goal(id)["event"].toObject()["test"].toBool());
  // rates, currency
  OK(!f.section("view","",{{"textColor","#ffffff"},{"currency","USD"},{"topInterval",5}}).contains("error"));OK(qAbs(goal("main")["total"].toDouble()-(10+100/95.))<.02);
  f.section("view","",{{"textColor","#ffffff"},{"currency","RUB"}});
  // DonatePay error must not leak the key
  m.replies["/donatepay.ru/api/v1/transactions"]={200,"{\"status\":\"error\",\"message\":\"Incorrect token\"}"};
  f.section("service","donatepay",{{"enabled",true},{"apiKey","SECRETDP"}});spin(300);
  auto dp=f.section("","",{});OK(dp["notice"].toString().contains("Incorrect token"));OK(!QString(QJsonDocument(dp).toJson()).contains("SECRETDP"));
  // DonationAlerts login
  QUrl opened;f.open=[&](QUrl u){opened=u;};
  OK(f.section("connect","donationalerts",{}).contains("error"));
  auto r=f.section("connect","donationalerts",{{"clientId","42"},{"clientSecret","SECRETDA"}});OK(!r.contains("error"));
  QUrlQuery q(opened);OK(opened.host()=="www.donationalerts.com");OK(q.queryItemValue("redirect_uri",QUrl::FullyDecoded)=="http://localhost:3777/auth/donationalerts/callback");OK(q.queryItemValue("scope",QUrl::FullyDecoded)=="oauth-user-show oauth-donation-index oauth-donation-subscribe");
  m.replies["/www.donationalerts.com/oauth/token"]={200,"{\"access_token\":\"AT\",\"refresh_token\":\"RT\",\"expires_in\":7200}"};
  m.replies["/www.donationalerts.com/api/v1/user/oauth"]={200,"{\"data\":{\"name\":\"DAname\"}}"};
  m.replies["/www.donationalerts.com/api/v1/alerts/donations"]={200,("{\"data\":[{\"id\":9,\"username\":\"Оля\",\"amount\":2,\"currency\":\"USD\",\"created_at\":\""+QDateTime::currentDateTimeUtc().toString("yyyy-MM-dd HH:mm:ss")+"\"}],\"links\":{\"next\":null}}").toUtf8()};
  QNetworkAccessManager browser;int changed=0;f.onChange=[&]{++changed;};
  auto hit=[&](QString st,QString code){auto*x=browser.get(QNetworkRequest(QUrl("http://127.0.0.1:3777/auth/donationalerts/callback?state="+st+"&code="+code)));QEventLoop l;QObject::connect(x,&QNetworkReply::finished,&l,&QEventLoop::quit);l.exec();int h=x->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();x->deleteLater();return h;};
  OK(hit("wrong","EVIL")==404);OK(m.log.filter("oauth/token").isEmpty());
  OK(hit(q.queryItemValue("state"),"CODE%2B1")==200);spin(400);
  OK(m.log.filter("oauth/token").join("").contains("code=CODE%2B1"));OK(changed>0);
  OK(hit(q.queryItemValue("state"),"again")!=200);
  OK(goal("main")["total"].toDouble()==300);OK(goal("main")["event"].toObject()["amount"].toDouble()==190);
  OK(QString(QJsonDocument(f.section("","",{})).toJson()).contains("DAname"));
  f.section("forget","donationalerts",{});
  f.section("reset","main",{});OK(goal("main")["total"].toDouble()==0);
  OK(!f.section("delete",id,{}).contains("error"));OK(StudioNative::feed().rows.size()==1);
  // Другая программа изменила файл — не перезаписываем
  QFile o(path);o.open(QIODevice::Append);o.write(" ");o.close();OK(f.section("manual","main",{{"amount",5}}).contains("error"));
 }
 {Funds f(path,nullptr,&n);OK(StudioNative::feed().rows.size()==1);}
 {QFile o(dir.filePath("bad.json"));o.open(QIODevice::WriteOnly);o.write("{oops");o.close();Funds f(dir.filePath("bad.json"),nullptr,&n);OK(f.section("","",{}).contains("error"));}
 // Совпадение с Donate Goal на его же данных
 if(c>1){QFile j(v[1]);j.open(QIODevice::ReadOnly);auto cases=QJsonDocument::fromJson(j.readAll()).array();int k=0;for(auto x:cases){auto got=totals(x.toObject()["state"].toObject());auto want=x.toObject()["want"].toArray();for(int i=0;i<want.size();++i){auto g=got[i].toObject(),w=want[i].toObject();if(qAbs(g["total"].toDouble()-w["total"].toDouble())>.011||!same(g["top"].toArray(),w["top"].toArray())){++bad;qWarning()<<"case"<<k<<g["total"]<<w["total"]<<g["top"]<<w["top"];}}++k;}qInfo("%d cases",k);}
 qInfo(bad?"FAILED %d":"ok %d",bad);return bad!=0;}
