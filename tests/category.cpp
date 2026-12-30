// The list "game - category" against cases recorded from Stream Panel.
#include <QtCore>
#include <functional>
#include "../native/ChatBot.hpp"
#include "../native/Category.hpp"
static int bad=0,line=0;
#define OK(x) do{++line;if(!(x)){++bad;qWarning("FAIL %d: %s",__LINE__,#x);}}while(0)
int main(int argc,char **argv){
    QCoreApplication app(argc,argv);
    QFile in(argv[1]);OK(in.open(QIODevice::ReadOnly));
    const auto cases=QJsonDocument::fromJson(in.readAll()).object();
    for(const auto v:cases["query"].toArray()){const auto c=v.toObject();const auto got=StudioCategory::query(c["exe"].toString(),c["title"].toString());++line;if(got!=c["out"].toString()){++bad;qWarning()<<c<<got;}}
    for(const auto v:cases["pick"].toArray()){const auto c=v.toObject();QStringList also;for(const auto a:c["also"].toArray())also<<a.toString();const auto got=StudioCategory::pick(c["query"].toString(),c["rows"].toArray(),also);++line;if(got!=c["out"].toObject()){++bad;qWarning()<<c<<got;}}
    QTemporaryDir dir;const auto path=dir.path()+"/data/auto-category.json";
    QStringList asked,said;QJsonObject cat;
    StudioCategory::Games g(path);
    g.call=[&](QString,QJsonObject o){asked<<o["query"].toString();};g.notice=[&](QString t){said<<t;};
    auto rows=[](QStringList names){QJsonArray a;int i=0;for(const auto &n:names)a.append(QJsonObject{{"id",QString::number(++i)},{"name",n}});return a;};
    auto reply=[&](QStringList names){g.receive({{"done","findCategory"},{"tag","game:"+asked.last()},{"rows",rows(names)}});};
    OK(g.desktop()["id"]=="509658");
    OK(g.decide("rimworldwin64.exe","Окно",cat,1000)==0&&asked==QStringList{"Окно"});
    OK(g.decide("rimworldwin64.exe","Окно",cat,2000)==0&&asked.size()==1);
    reply({"X","Y"});OK(asked.last()=="rimworld"&&asked.size()==2);
    reply({"RimWorld","Y"});OK(g.decide("rimworldwin64.exe","",cat,3000)==1&&cat["name"]=="RimWorld");
    g.decide("new.exe","Новая",cat,4000);reply({"A","B"});reply({});
    OK(g.pending["exe"]=="new.exe"&&g.found.size()==2&&said.size()==1&&g.decide("new.exe","Новая",cat,900000)==0&&asked.size()==4);
    OK(g.cards({"Игра"}).size()==2&&g.set("new.exe","",{{"id","2"},{"name","B"}})&&g.pending.isEmpty()&&g.decide("new.exe","",cat,1)==1&&cat["id"]=="2");
    OK(g.set("new.exe","",{})&&g.decide("new.exe","",cat,1)==-1);
    OK(!g.set("чушь","",{}));
    g.decide("net.exe","Сеть",cat,1000000);g.receive({{"failed","findCategory"},{"tag","game:Сеть"}});const auto n=asked.size();
    g.decide("net.exe","Сеть",cat,1010000);OK(asked.size()==n);g.decide("net.exe","Сеть",cat,1070000);OK(asked.size()==n+1);
    g.set("#desktop","",{});OK(g.desktop()["id"].toString().isEmpty());
    StudioCategory::Games again(path);OK(again.games().size()==2&&again.desktop()["id"].toString().isEmpty());
    again.remove("new.exe");OK(StudioCategory::Games(path).games().size()==1);
    qWarning("%d checks, %d failed",line,bad);
    return bad!=0;
}
