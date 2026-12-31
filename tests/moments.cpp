// Moments, clips cut before the request and broadcast statistics without OBS or Twitch.
#include <QtCore>
#include <cmath>
#include <functional>
#include "../native/ChatBot.hpp"
#include "../native/Moments.hpp"
#include "../native/Stats.hpp"
static int bad=0,line=0;
#define OK(x) do{++line;if(!(x)){++bad;qWarning("FAIL %d: %s",__LINE__,#x);}}while(0)
int main(int argc,char **argv){
    QCoreApplication app(argc,argv);
    using namespace StudioMoments;
    const QList<QPair<QString,int>> phrases{{"клип 15 секунд",15},{"Заклипай последние 45!",45},{"клип на минуту",60},{"клип полминуты",30},{"клип сорок пять секунд",45},{"клип последние двадцать пять",25},
        {"clip 20 seconds",20},{"это в клип",0},{"клип, минуту назад было круто",0},{"сделай клип 90 сек",60},{"клип 3 секунды",5},{"клип 15 с",15},{"клип две минуты",60}};
    for(const auto &pair:phrases)if(spokenSeconds(pair.first)!=pair.second){++bad;qWarning()<<pair<<spokenSeconds(pair.first);}
    OK(asksClip("Заклипай!")&&asksClip("это в клип")&&asksClip("clip it")&&!asksClip("эклипс")&&!asksClip("привет"));
    QTemporaryDir dir;
    struct Sent {QString op;QJsonObject args;};
    {
        QList<Sent> sent;Clocks time{true,600000,-1};bool online=true;QString opened;
        Moments m(dir.filePath("moments.json"));
        m.settings={{"clip",true},{"clipDuration",30},{"liveFallback",true}};
        m.call=[&](QString op,QJsonObject args){sent<<Sent{op,args};};m.online=[&]{return online;};m.clocks=[&]{return time;};
        m.replay=[]{return QString("выключен");};m.open=[&](QString link){opened=link;};
        const auto started=QDateTime::fromMSecsSinceEpoch(1000000).toUTC().toString(Qt::ISODate);
        auto vod=[&](QString id){return QJsonObject{{"done","vod"},{"tag",id},{"vod","5"},{"url","https://www.twitch.tv/videos/5"},{"createdAt",started}};};
        auto last=[&](const char *op){return !sent.isEmpty()&&sent.last().op==op;};
        Wish w;w.phrase="клип 15 секунд";w.source="voice";w.clip=true;w.seconds=30;
        qint64 now=1600000;
        const auto id=m.add(w,now);
        OK(!id.isEmpty()&&last("marker")&&m.add(w,now+5000).isEmpty());
        OK(m.receive({{"done","marker"},{"tag",id},{"position",590}},now)&&last("vod"));
        m.receive(vod(id),now);
        OK(last("vod"));m.tick(now+2000);OK(last("vod"));m.tick(now+3000);
        OK(last("vodClip")&&sent.last().args["offset"].toInt()==590&&sent.last().args["duration"].toInt()==15);
        // The end of the VOD appears late: the cut is repeated.
        m.receive({{"failed","vodClip"},{"tag",id},{"status",400},{"detail","offset"}},now+3000);
        const auto before=sent.size();m.tick(now+12000);OK(sent.size()==before);m.tick(now+13001);OK(sent.size()==before+1&&last("vodClip"));
        m.receive({{"done","vodClip"},{"tag",id},{"id","abc"},{"edit","https://clips.twitch.tv/abc/edit"}},now+14000);
        m.tick(now+18000);OK(last("getClip")&&sent.last().args["id"]=="abc");
        m.receive({{"done","getClip"},{"tag",id},{"url",""}},now+18000);m.tick(now+22000);OK(last("getClip"));
        m.receive({{"done","getClip"},{"tag",id},{"url","https://clips.twitch.tv/abc"}},now+22000);
        auto row=m.rows[0].toObject();
        OK(row["done"].toBool()&&row["clip"].toObject()["status"]=="ready"&&row["vodUrl"].toString().endsWith("?t=0h09m20s")&&!m.busy(id)&&row["warnings"].toArray().isEmpty());
        m.section("openClip",id,{},now);OK(opened=="https://clips.twitch.tv/abc");
        // No right to cut the VOD: one attempt, then a live clip with an explanation.
        now+=60000;w.phrase="клип";const auto second=m.add(w,now);
        m.receive({{"failed","marker"},{"tag",second},{"status",403}},now);m.receive(vod(second),now);m.tick(now+3000);
        OK(sent.last().args["offset"].toInt()==600&&sent.last().args["duration"].toInt()==30);
        m.receive({{"failed","vodClip"},{"tag",second},{"status",403}},now+3000);OK(last("clip"));
        m.receive({{"done","clip"},{"tag",second},{"id","live"}},now+3000);
        OK(m.rows[0].toObject()["clip"].toObject()["source"]=="live"&&m.rows[0].toObject()["warnings"].toArray().size()==2);
        // Fallback switched off.
        now+=60000;m.settings["liveFallback"]=false;const auto third=m.add(w,now);
        m.receive({{"done","marker"},{"tag",third},{"position",700}},now);m.receive({{"done","vod"},{"tag",third},{"vod",""}},now);
        OK(last("vod")&&!m.busy(third)&&m.rows[0].toObject()["warnings"].toArray().size()==1);
        // Twitch never answers.
        now+=60000;const auto fourth=m.add(w,now);m.tick(now+46000);OK(!m.busy(fourth));
        // An automatic moment happened earlier than it was noticed.
        now+=60000;Wish a;a.note="x";a.rewind=8;a.cause={{"kind","hype"}};const auto fifth=m.add(a,now);
        m.receive({{"done","marker"},{"tag",fifth},{"position",800}},now);
        OK(m.rows[0].toObject()["vodTime"].toInt()==792&&m.rows[0].toObject()["streamTime"].toInt()==592000);
        m.receive(vod(fifth),now);OK(!m.busy(fifth));
        // Off the air nothing is sent.
        time={false,-1,5000};const auto n=sent.size();Wish b;b.replay=true;b.clip=true;m.add(b,now);
        OK(sent.size()==n&&m.rows[0].toObject()["recordTime"].toInt()==5000&&m.rows[0].toObject()["warnings"].toArray().size()==2);
        OK(!m.receive({{"done","marker"},{"tag",""}},now)&&!m.receive({{"done","shout"},{"tag","ann"}},now));
        const auto open=m.section("show","",{{"filter","open"}},now)["cards"].toArray().size();
        OK(open==3+3);   // second waits for Twitch, third and fourth have no clip
        m.section("note",id,{{"note","Пентакилл"}},now);m.store();
        Moments again(dir.filePath("moments.json"));
        OK(again.rows.size()==6&&again.rows[5].toObject()["note"]=="Пентакилл");
        m.section("momentsDone","",{},now);OK(m.rows.size()==5);
        m.section("momentDelete",fifth,{},now);OK(m.rows.size()==4);
    }
    {
        QList<Sent> sent;
        const auto folder=dir.path()+"/stats/";
        StudioStats::Stats s(folder);s.channel="7";
        s.call=[&](QString op,QJsonObject args){sent<<Sent{op,args};};
        const QString at="2026-01-01T10:00:00Z";qint64 now=QDateTime::fromString(at,Qt::ISODate).toMSecsSinceEpoch()+60000;
        s.event({{"kind","follow"},{"by","Early"}},now);
        s.info({{"live",true},{"startedAt",at},{"viewers",10},{"game","A"},{"title","T"}},now);
        s.totals({{"followers",100}},now);
        s.info({{"live",true},{"startedAt",at},{"viewers",30},{"game","B"}},now+60000);
        s.event({{"kind","follow"},{"by","Ann"}},now);s.event({{"kind","gift"},{"by","Bob"},{"amount",5}},now);s.event({{"kind","cheer"},{"by","C"},{"amount",100}},now);
        s.event({{"raid","dan"},{"by","Dan"},{"viewers",12}},now);
        for(int i=0;i<3;++i)s.event({{"chat","hi"},{"user","ann"}},now);
        s.event({{"chat","hi"},{"user","bob"}},now);
        OK(s.sessions[0].toObject()["chatMessages"].toInt()==0);s.settle();s.settle();
        auto cur=s.sessions[0].toObject();OK(cur["chatMessages"].toInt()==4);
        OK(s.sessions.size()==1&&cur["peak"].toInt()==30&&cur["viewerSum"].toInt()==40&&cur["game"]=="A → B"&&cur["follows"].toArray().size()==1&&StudioStats::Stats::gifts(cur)==5&&cur["bits"].toInt()==100);
        OK(StudioStats::Stats::details(cur).contains("ann (3), bob (1)")&&StudioStats::Stats::details(cur).contains("Dan (12)"));
        s.event({{"chat","hi"},{"user","bob"}},now);s.store(true);
        StudioStats::Stats restarted(folder);OK(restarted.sessions[0].toObject()["chatters"].toObject()["bob"].toInt()==2);restarted.call=s.call;
        restarted.info({{"live",true},{"startedAt",at},{"viewers",5}},now+120000);OK(restarted.sessions.size()==1);
        // Followers: two pages, then somebody leaves.
        auto page=[](QStringList ids){QJsonObject o;for(const auto &id:ids)o[id]=QJsonArray{"l"+id,"N"+id,1000};return o;};
        s.check(now);OK(sent.last().op=="followers");
        s.receive({{"done","followers"},{"tag","stats:page"},{"rows",page({"1","2"})},{"after","x"}},now);OK(sent.last().args["after"]=="x");
        s.receive({{"done","followers"},{"tag","stats:page"},{"rows",page({"3"})},{"after",""}},now);
        OK(s.followers==3&&s.unfollows.isEmpty());
        s.check(now+1);s.receive({{"done","followers"},{"tag","stats:page"},{"rows",page({"1","3"})}},now+1);
        OK(s.unfollows.size()==1&&s.unfollows[0].toObject()["name"]=="N2"&&s.sessions[0].toObject()["unfollows"].toArray().size()==1);
        s.check(now+2);s.receive({{"failed","followers"},{"tag","stats:page"},{"status",500}},now+2);OK(s.followers==2&&s.unfollows.size()==1&&!s.problem.isEmpty());
        s.limit=1;s.check(now+3);s.receive({{"done","followers"},{"tag","stats:page"},{"rows",page({"3"})},{"after","y"}},now+3);
        OK(s.unfollows.size()==1);   // an incomplete list proves nothing
        s.event({{"chat","hi"},{"user","last"}},now);
        s.info({{"live",false}},now+3600000);OK(s.sessions[0].toObject()["chatters"].toObject().contains("last"));   // the last words belong to the finished broadcast
        s.totals({{"followers",107}},now+3600000);
        const auto id=s.sessions[0].toObject()["id"].toString();
        s.receive({{"done","clipsBetween"},{"tag","stats:"+id},{"rows",QJsonArray{QJsonObject{{"title","Клип"},{"views",3},{"url","u"}}}}},now);
        cur=s.sessions[0].toObject();
        OK(cur["endedAt"].toDouble()>0&&StudioStats::Stats::brief(cur,now).contains("итог +7")&&cur["clips"].toArray().size()==1);
        OK(s.section("details",id,now,true)["cards"].toArray()[2].toObject()["text"].toString().contains("Клип • 3"));
        s.info({{"live",true},{"startedAt","2026-01-02T10:00:00Z"}},now+86400000);OK(s.sessions.size()==2);
    }
    qWarning("%d checks, %d failed",line,bad);
    return bad!=0;
}
