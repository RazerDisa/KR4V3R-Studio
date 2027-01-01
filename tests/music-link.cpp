// Pure half of native/MusicLink.hpp. Built by: g++ -std=c++17 -fPIC $(pkg-config --cflags --libs Qt6Gui)
#include <QtCore>
#include <QUrlQuery>
#include <array>
#include <cmath>
#include <functional>
#include <optional>
#include "../native/MusicRules.hpp"
using namespace StudioMusicLink;
static int bad=0,all=0;
static void ok(bool x,const char *what){++all;if(!x){++bad;printf("FAIL %s\n",what);}}
int main(){
    {   // no network: again every five seconds, for ever
        Stop s;s.press();ok(s.on&&!s.confirmed,"stopped at once");
        QList<qint64> sent;
        for(qint64 t=0;t<=21000;t+=100){if(s.tick(t)==Stop::Halt){sent<<t;s.halted(false,false,t);}}
        ok(sent==QList<qint64>{0,5000,10000,15000,20000},"every 5 seconds");
        s.tick(25000);s.halted(true,false,25100);ok(s.confirmed,"confirmed");
        bool quiet=true;for(qint64 t=25100;t<90000;t+=100)quiet&=s.tick(t)==Stop::Nothing;ok(quiet,"then silence");
        s.want();ok(s.tick(90000)==Stop::Resume&&s.tick(90100)==Stop::Nothing,"one resume");
        ok(!s.resumed(false)&&s.on&&s.confirmed,"no connection: stays stopped");
        ok(s.tick(90200)==Stop::Nothing,"resume is not repeated by itself");
        s.want();s.tick(90300);ok(s.resumed(true)&&!s.on,"sound after the answer");
    }
    {   // a stop on its way, then resume: the order is kept
        Stop s;s.press();ok(s.tick(0)==Stop::Halt,"halt");s.want();ok(s.tick(100)==Stop::Nothing,"waits for the halt");
        s.halted(true,false,300);ok(!s.confirmed&&s.tick(400)==Stop::Resume,"then resumes");
        s.press();ok(s.tick(450)==Stop::Halt,"a new stop does not wait for the resume");
        s.halted(true,false,500);ok(!s.confirmed,"not sure while the resume is flying");
        ok(!s.resumed(true)&&s.on,"late permission is ignored");
        ok(s.tick(5450)==Stop::Halt,"asked again");s.halted(true,false,5500);ok(s.confirmed,"now sure");
    }
    {   // a server that answers "no" is not hammered
        Stop s;s.press();s.tick(0);s.halted(false,true,100);int n=0;for(qint64 t=100;t<60000;t+=100)if(s.tick(t)==Stop::Halt){++n;s.halted(false,true,t);}ok(n==1,"refused: every 30 seconds");
        Stop idle;idle.want();ok(idle.tick(0)==Stop::Resume&&idle.resumed(true),"stopped on the site, resumed here");
    }
    {
        Duck d;qint64 t=0;d.step(false,.3,t);double low=1;
        while(d.now>.3&&t<2000){t+=30;const double was=d.now;low=d.step(true,.3,t);ok(was-low<.08,"no jump down");}
        ok(t>=270&&t<=330,"down in 0.3 s");const qint64 from=t;
        while(d.now<1&&t<9000){t+=30;const double was=d.now;d.step(false,.3,t);ok(d.now-was<.03,"no jump up");}
        ok(t-from>=960&&t-from<=1050,"back in 1 s");
        ok(d.hear(true,10000)&&d.hear(false,10790)&&!d.hear(false,10810),"held for 0.8 s");
        Duck e;e.step(true,.3,0);e.step(true,.3,60000);ok(e.now>.5,"a long pause of the window is not a jump");
    }
    {
        FarDuck f;ok(f.ask(false,0)==-1,"nothing to say");ok(f.ask(true,10)==5&&f.ask(true,500)==-1&&f.ask(true,2010)==5,"every 2 s");
        ok(f.ask(false,2100)==0&&f.ask(false,2200)==-1,"back at once");ok(f.ask(true,2300)==5,"again");f.refused(2300);ok(f.ask(true,9000)==-1&&f.ask(true,62300)==5,"refused: a minute of silence");
    }
    {
        const Levels loud{15,60,0},talk{10,20,0};Levels now=loud,out{};Scene s;
        auto run=[&](qint64 from,qint64 to,const char *id,const Levels *wish){int n=0;for(qint64 t=from;t<=to;t+=30)if(s.tick(t,id,wish,now,out)){now=out;++n;}return n;};
        ok(run(0,900,"game",nullptr)==0&&now==loud,"a plain scene touches nothing");
        ok(run(1000,1690,"talk",&talk)>10&&now!=talk&&now[1]<60,"smooth");run(1720,2000,"talk",&talk);ok(now==talk,"arrived");
        ok(run(2000,4000,"talk",&talk)==0,"then hands off");
        now={10,45,0};ok(run(4000,9000,"talk",&talk)==0&&now[1]==45,"the hand wins");
        run(9000,10000,"game",nullptr);ok(now==loud,"the usual volume is back");
        run(11000,11300,"talk",&talk);now[1]=77;ok(run(11330,13000,"talk",&talk)==0&&now[1]==77,"moved during the change");
        const Levels next{5,5,5};run(13000,14000,"talk",&next);ok(now==next,"edited levels are heard at once");
        run(14000,14300,"game",nullptr);run(14300,15300,"talk",&talk);run(15300,16300,"game",nullptr);ok(now==loud,"quick changes keep the usual volume");
    }
    {
        VodMark m;bool hand=false;
        ok(vodMask(0b111,2,m,hand)==0b101&&m.track==2&&m.had&&!hand,"only the VOD bit");
        ok(vodMask(0b1101,2,m,hand)==0b1101&&!hand,"other bits are free");
        ok(vodMask(0b1101,0,m,hand)==0b1111&&!m.track,"switched off: as it was");
        ok(vodMask(0b1101,2,m,hand)==0b1101&&!m.had&&vodMask(0b1101,0,m,hand)==0b1101,"was not there: stays away");
        vodMask(0b11,2,m,hand);ok(vodMask(0b101,3,m,hand)==0b011&&m.track==3,"another VOD track");
        ok(vodMask(0b111,3,m,hand)==0b111&&hand&&!m.track,"ticked by hand: the choice wins");
        m={};ok(vodMask(7,9,m,hand)==7,"wrong number");
    }
    ok(playerLink("https://a.b/overlay.html?key=1&sound=1&view=0","a.b")&&!playerLink("https://a.b/overlay.html?key=1","a.b")&&!playerLink("https://x.y/overlay.html?sound=1","a.b")&&playerLink("https://x.y/overlay.html?sound=1",""),"which page sounds");
    for(const char *good:{"","83","1:23","61:05","1:02:03"})ok(timecode(good),good);
    for(const char *wrong:{"1:99","abc","1:2","-5","1:02:3"})ok(!timecode(wrong),wrong);
    {
        Report r;const QJsonObject a{{"uid","1"}},b{{"uid","2"}};const auto one=r.number(a);
        ok(QRegularExpression("^[\\w-]{8,64}$").match(one).hasMatch()&&r.number(a)==one,"a repeat has the same number");
        ok(r.number(b)!=one,"another report has its own");const auto two=r.number(b);r.done();ok(r.number(b)!=two,"another press too");
    }
    printf("music link: %d checks, %d failed\n",all,bad);return bad;
}
