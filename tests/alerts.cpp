// Chat bot, alerts and channel page without OBS or Twitch.
#include <QtCore>
#include <QtGui>
#include <cmath>
#include <functional>
#include <memory>
#include "../native/ChatBot.hpp"
#include "../native/ChatTheme.hpp"
#include "../native/AlertTheme.hpp"
namespace StudioAlertTheme {static const unsigned char starterData[]={0,0,0,0};}
#include "../native/Alerts.hpp"
#include "../native/AlertSource.hpp"
#include "../native/Channel.hpp"
static int bad=0,line=0;
#define OK(x) do{++line;if(!(x)){++bad;qWarning("FAIL %d: %s",__LINE__,#x);}}while(0)
int main(int argc,char **argv){
    QGuiApplication app(argc,argv);
    QTemporaryDir dir;
    // Cases recorded from the Node implementation of Stream Panel.
    QFile input(argv[1]);OK(input.open(QIODevice::ReadOnly));
    const auto cases=QJsonDocument::fromJson(input.readAll()).object();
    {
        QFile f(dir.filePath("bot.json"));(void)f.open(QIODevice::WriteOnly);f.write(QJsonDocument(cases["bot"].toObject()["config"].toObject()).toJson());f.close();
        StudioBot::Bot bot(f.fileName(),1000);
        bot.context=cases["bot"].toObject()["context"].toObject();
        bot.goal=[](const QString &name){return name==QStringLiteral("Сабы")?QString("12/50"):QString();};
        for(const auto v:cases["bot"].toObject()["steps"].toArray()){
            const auto s=v.toObject();const auto now=qint64(s["at"].toDouble());
            const auto got=s.contains("tick")?bot.tick(now):bot.chat(s["message"].toObject(),now);
            if(got!=s["reply"].toString().simplified()){++bad;qWarning()<<"bot"<<s<<got;}
        }
        auto no=[](QString){return true;};
        OK(bot.section("commandSave","",{{"trigger","ДС"},{"response","x"}},no,0).contains("error"));      // !дс exists
        OK(bot.section("commandSave","",{{"trigger",""},{"response","x"}},no,0).contains("error"));
        OK(bot.section("commandSave","",{{"trigger","новая"},{"response","Привет {user}"},{"aliases","a, !b"}},no,0)["cards"].toArray().size()>3);
        StudioBot::Bot again(f.fileName());
        OK(again.commands.last().toObject()["trigger"]=="!новая"&&again.commands.last().toObject()["aliases"].toArray().size()==2);
        const auto id=again.commands.last().toObject()["id"].toString();
        // Viewer text with a placeholder stays text.
        again.section("commandSave",id,{{"trigger","новая"},{"response","{args}"}},no,0);
        OK(again.chat({{"chat","!новая {title}"},{"user","u"}},1)=="{title}");
        again.section("commandDelete",id,{},no,0);
        OK(StudioBot::Bot(f.fileName()).commands.size()==bot.commands.size()-1);
    }
    {
        const auto file=dir.filePath("tts/settings.json");
        QDir().mkpath(dir.filePath("tts/media"));
        QFile f(file);(void)f.open(QIODevice::WriteOnly);f.write(QJsonDocument(cases["alerts"].toObject()["config"].toObject()).toJson());f.close();
        StudioAlerts::Alerts a(file);
        QList<StudioAlerts::Cue> shown;a.show=[&](StudioAlerts::Cue c){shown<<c;};
        for(const auto v:cases["alerts"].toObject()["steps"].toArray()){
            const auto s=v.toObject();shown.clear();
            a.event(s["event"].toObject(),1000);a.pulse(9000);
            QJsonArray got;
            for(const auto &c:shown)got.append(QJsonObject{{"text",c.text},{"media",QFileInfo(c.media).fileName()},{"sound",QFileInfo(c.sound).fileName()},{"volume",c.volume},{"speak",c.speak}});
            if(got!=s["shown"].toArray()){++bad;qWarning()<<"alert"<<s<<got;}
        }
        // The recipient may come before or after the gift.
        for(bool before:{true,false}){
            shown.clear();const QJsonObject gift{{"kind","gift"},{"amount",1},{"by","A"},{"tier","1"}},to{{"giftTo","B"}};
            a.event(before?to:gift,20000);a.event(before?gift:to,20100);
            OK(shown.size()==1&&shown[0].text.contains(QStringLiteral("зрителю B")));
        }
        OK(!a.section("save","raid",{{"text","R {viewers}"},{"minViewers",10}},{},"").contains("error"));
        shown.clear();a.event({{"raid","x"},{"by","X"},{"viewers",9}},1);OK(shown.isEmpty());
        a.event({{"raid","x"},{"by","X"},{"viewers",10}},1);OK(shown.size()==1&&shown[0].text=="R 10");
        OK(QJsonDocument::fromJson([&]{QFile r(file);(void)r.open(QIODevice::ReadOnly);return r.readAll();}()).object()["keepMe"]=="yes");
        OK(a.section("rewardAdd","",{{"title",""}},{},"").contains("error"));
        a.section("rewardAdd","",{{"title","Танец"}},{},"");
        const auto rid="r:"+a.rewards().last().toObject()["id"].toString();
        shown.clear();a.section("test",rid,{},{},"");OK(shown.size()==1&&shown[0].kind=="reward");
        const int count=int(a.rewards().size());a.section("delete",rid,{},{},"");OK(a.rewards().size()==count-1);
        a.blocked={"спойлер"};shown.clear();
        a.event({{"kind","cheer"},{"amount",100},{"by","A"},{"message","Cheer100 тут СПОЙЛЕР"}},1);OK(shown.size()==1&&!shown[0].text.contains(QStringLiteral("СПОЙЛЕР")));
        // Donations: off until the streamer turns them on, then sums, words and a big one
        {
            auto give=[&](double sum,QString cur,double rub,QString text=QString()){shown.clear();a.raise("donation",{{"by","Петя"},{"login","Петя"},{"sum",sum},{"currency",cur},{"rub",rub},{"service","DonatePay"},{"message",text}});return shown.isEmpty()?StudioAlerts::Cue{}:shown[0];};
            give(500,"RUB",500);OK(shown.isEmpty());
            auto c=a.conf("donation");c["enabled"]=true;c["minSum"]=50;c["speakSum"]=100;c["bigSum"]=1000;c["bigMedia"]="big.webm";c["media"]="a.png";a.section("save","donation",c,{},"");
            give(49,"RUB",49);OK(shown.isEmpty());
            auto x=give(50,"RUB",50,"привет");OK(x.text==QStringLiteral("Петя донатит 50 рублей! привет")&&!x.speak&&x.kind=="donation"&&x.media.endsWith("a.png"));
            x=give(101,"RUB",101);OK(x.speak&&x.text==QStringLiteral("Петя донатит 101 рубль!"));
            OK(give(2,"USD",190).text.contains(QStringLiteral("2 доллара")));OK(give(99.5,"RUB",99.5).text.contains(QStringLiteral("99,50 рубля")));OK(give(7,"XXX",70).text.contains("7 XXX"));
            x=give(1000,"RUB",1000);OK(x.media.endsWith("big.webm"));
            OK(give(200,"RUB",200,"смотри https://evil.example/x СПОЙЛЕР").text==QStringLiteral("Петя донатит 200 рублей!"));
            OK(give(200,"RUB",200,"https://static.donationalerts.ru/audiodonations/1.wav").text==QStringLiteral("Петя донатит 200 рублей!"));
            OK(StudioAlerts::money(100,"RUB",false)==QStringLiteral("100 ₽"));
            shown.clear();a.section("test","donation",{},{},"");OK(shown.size()==1&&shown[0].speak);shown.clear();a.section("testBig","donation",{},{},"");OK(shown.size()==1&&shown[0].media.endsWith("big.webm"));
        }
    }
    {
        {
            // The look: of the event, of everything, of a big donation. A removed one gives way. Names and sums are marked.
            const QString f2=dir.filePath("looks.json");QFile out(f2);(void)out.open(QIODevice::WriteOnly);
            out.write(R"({"studioAlertTheme":"glass","alerts":{"donation":{"enabled":true,"bigSum":1000,"bigTheme":"ember"},"raid":{"theme":"manga"},"sub":{"theme":"my-12345678"}}})");out.close();
            StudioAlerts::Alerts l(f2);QList<StudioAlerts::Cue> got;l.show=[&](StudioAlerts::Cue c){got<<c;};
            QList<QPair<QString,QString>> known{{"classic","a"},{"glass","b"},{"ember","c"},{"manga","d"}};l.looks=[&]{return known;};
            const auto theme=[&](const char *kind,QJsonObject m){got.clear();m["by"]="Петя";l.raise(kind,m);return got.isEmpty()?QString("-"):got.last().theme;};
            OK(theme("donation",{{"sum",100},{"rub",100}})=="glass");
            const auto c=got.last();OK(c.text==QStringLiteral("Петя донатит 100 рублей!")&&c.strong.size()==2&&c.text.mid(c.strong[0].first,c.strong[0].second)=="Петя"&&c.text.mid(c.strong[1].first,c.strong[1].second)==QStringLiteral("100 рублей"));
            OK(theme("donation",{{"sum",5000},{"rub",5000}})=="ember");OK(theme("raid",{{"viewers",5}})=="manga");OK(theme("sub",{})=="glass");
            known.removeAt(1);OK(theme("sub",{})=="classic");
            OK(l.wear("manga")&&l.look()=="manga"&&StudioAlerts::Alerts(f2).look()=="manga");
            got.clear();l.section("test","look",{{"studioAlertTheme","ember"}},{},{});OK(got.size()==1&&got[0].theme=="ember"&&!got[0].speak&&l.look()=="manga");
            l.section("save","look",{{"studioAlertTheme","ember"}},{},{});OK(l.look()=="ember");
            StudioAlerts::Alerts plain(dir.filePath("none.json"));got.clear();plain.show=l.show;plain.raise("sub",{{"by",QString("x")+QChar(0xE000)}},true);OK(got.size()==1&&got[0].theme=="classic"&&!got[0].text.contains(QChar(0xE000)));
        }
        StudioAlerts::Director d;QStringList log;bool media=false,talk=true;
        d.stage.play=[&](const StudioAlerts::Cue &c){log<<"play "+c.text;media=false;return true;};
        d.stage.close=[&]{log<<"close";};d.stage.mediaOver=[&]{return media;};
        d.stage.say=[&](const QString &t,const QString &){log<<"say "+t;talk=true;return true;};d.stage.talking=[&](const QString &){return talk;};
        d.fanfare=false;
        for(const auto t:{"a","b"}){StudioAlerts::Cue c;c.text=t;c.duration=2;d.add(c);}
        d.tick(1000);d.tick(4000);OK(log==QStringList{"play a"});
        media=true;d.tick(4100);d.tick(6000);OK(log==(QStringList{"play a","say a"}));
        talk=false;d.tick(6100);d.tick(6200);OK(log.last()=="close"&&d.waiting()==1);
        d.tick(6800);OK(log.last()=="play b");
        StudioAlerts::Cue lost;lost.media="/nope.mp4";d.add(lost);OK(d.waiting()==1&&d.problem.contains("nope.mp4"));
        QFile wav(dir.filePath("chime.wav"));(void)wav.open(QIODevice::WriteOnly);wav.write(StudioAlerts::chime());wav.close();
        OK(wav.size()==44+24000*9/10*2);
        d.clear();d.fanfare=true;d.chimeFile=wav.fileName();lost.media.clear();lost.text="t";d.add(lost);d.tick(99999);OK(log.last()=="play t");
        StudioAlerts::Mixer m;const float l[]{.5f,.5f,.9f},r[]{.1f,.1f,.1f};
        m.add(0,l,r,3,1);m.add(1,l,nullptr,2,.5f);
        const auto out=m.take(4);OK(out.size()==8&&qAbs(out[0]-.75f)<1e-5&&qAbs(out[1]-.35f)<1e-5&&qAbs(out[4]-.9f)<1e-5&&out[6]==0&&m.ready()==0);
    }
    {
        StudioChannel::Channel c;QStringList sent;QJsonObject last;c.call=[&](QString op,QJsonObject a){sent<<op;last=a;return QString();};
        OK(c.section("pollCreate","",{{"title","?"},{"rows","да"}}).contains("error")&&sent.isEmpty());
        OK(c.section("pollCreate","",{{"title","?"},{"rows","1;2;3;4;5;6"}}).contains("error"));
        c.section("pollCreate","",{{"title","?"},{"rows","да; нет"},{"seconds",60}});OK(sent==QStringList{"pollCreate"}&&last["rows"].toArray().size()==2);
        c.receive({{"votesState",QJsonObject{{"prediction",QJsonObject{{"id","p"},{"status","ACTIVE"},{"options",QJsonArray{QJsonObject{{"id","o1"},{"title","A"},{"amount",5}}}}}}}}});
        OK(c.section("predictionResolve","",{{"winner",""}}).contains("error"));
        c.section("predictionResolve","",{{"winner","o1"}});OK(last["winner"]=="o1"&&last["id"]=="p"&&last["status"]=="RESOLVED");
        c.section("ban","",{{"login","@Bad_Guy"}});OK(last["login"]=="bad_guy"&&last["seconds"].toInt()==0);
        c.section("timeout","",{{"login","bad"},{"minutes",3}});OK(last["seconds"].toInt()==180);
        c.receive({{"rewards",QJsonArray{QJsonObject{{"id","1"},{"title","Mine"},{"own",true}},QJsonObject{{"id","2"},{"title","Other"}}}}});
        int mine=0;for(const auto v:c.section("","",{})["cards"].toArray())mine+=v.toObject()["id"].toString().size()>0;
        OK(mine==1);
    }
    if(argc>2){
        QImage sheet(1640,1240,QImage::Format_ARGB32_Premultiplied);sheet.fill(QColor("#456"));QPainter p(&sheet);
        QImage pic(500,300,QImage::Format_ARGB32_Premultiplied);pic.fill(QColor("#c84"));
        const QStringList texts{"Рейд с канала Даша! К нам пришли 42 зрителя! Добро пожаловать!","Коротко",QString("Очень длинный текст уведомления ").repeated(9),""};
        for(int i=0;i<4;++i){
            StudioAlerts::Cue c;c.title="Рейд";c.text=texts[i];if(i!=1)c.media="x.png";
            QImage one(800,600,QImage::Format_ARGB32_Premultiplied);one.fill(Qt::transparent);{QPainter q(&one);StudioAlerts::paintCue(q,one.size(),c,i==1?QImage():pic,1);}
            p.drawImage(10+(i%2)*815,10+(i/2)*615,one);
        }
        p.end();sheet.save(argv[2]);
    }
    qInfo("%d checks, %d failed",line,bad);return bad!=0;
}
