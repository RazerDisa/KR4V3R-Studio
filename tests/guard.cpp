// Why frames are lost and when the load is lowered: a minute of counters in a millisecond.
#include <QtCore>
#include <cstdio>
#include "../native/Guard.hpp"
using namespace StudioGuard;
static int failed=0;
#define CHECK(x) do{if(!(x)){++failed;std::printf("line %d: %s\n",__LINE__,#x);}}while(0)
struct Run {
    Guard g;Sample s;qint64 now=1000;
    Run(){s.active=true;s.fps=60;s.cpu=30;s.memory=300;g.feed(s,now,1);}
    void go(int seconds,int lag=0,int skip=0,int drop=0){
        for(int i=0;i<seconds;++i){
            now+=1000;s.frames+=60;s.encoded+=60;s.sent+=60;s.lagged+=lag;s.skipped+=skip;s.dropped+=drop;
            g.feed(s,now,1);
        }
    }
};
int main(){
    {   // A clean hour, one hitch while a game loads
        Run r;r.go(3600);r.go(1,20);r.go(60);
        CHECK(r.g.session.events.isEmpty());CHECK(r.g.level()==0);CHECK(r.g.session.lagged==20);
        CHECK(report(r.g.session).contains(QStringLiteral("Заметных проблем не было")));
    }
    {   // The start of an encoder is not an overload
        Run r;r.go(7,30,30);r.go(30);CHECK(r.g.session.events.isEmpty());CHECK(r.g.session.lagged==0);
    }
    {   // A game takes the whole card: the autopilot goes down in steps and returns in steps
        Run r;r.go(20);r.s.gpu=99;r.go(3,10);
        CHECK(r.g.trouble()&&r.g.trouble()->cause==Cause::Gpu);CHECK(r.g.level()==1);
        r.go(5,10);CHECK(r.g.level()==1);r.go(8,10);CHECK(r.g.level()==2);
        r.go(20);CHECK(!r.g.trouble());CHECK(r.g.level()==2);
        r.go(45);CHECK(r.g.level()==1);r.go(61);CHECK(r.g.level()==0);
        CHECK(r.g.session.events.size()==1);CHECK(r.g.session.events[0].lost==160);
        // Again soon: easing off takes twice as long
        r.go(4,10);CHECK(r.g.level()==1);r.go(70);CHECK(r.g.level()==1);r.go(55);CHECK(r.g.level()==0);
        CHECK(r.g.session.saving>200000);
        const auto text=report(r.g.session);
        CHECK(text.contains(QStringLiteral("Видеокарта занята"))&&text.contains(QStringLiteral("Автопилот снижал")));
        const auto copy=unpack(pack(r.g.session));
        CHECK(report(copy)==report(r.g.session));
    }
    {   // The slow source is named, a light one is not
        Run r;r.go(20);r.go(4,10);r.g.blame({"Small","image_source",1,16.6});
        CHECK(r.g.trouble()->cause==Cause::Unknown);
        r.g.blame({"Web","browser_source",9,16.6});r.s.gpu=99;r.go(3,10);
        CHECK(r.g.trouble()->cause==Cause::Source);CHECK(title(*r.g.trouble()).contains("Web"));
        CHECK(advice(*r.g.trouble()).contains(QStringLiteral("веб-источника")));
    }
    {   // Encoder: processor and card
        Run r;r.go(20);r.go(4,0,10);CHECK(r.g.trouble()->cause==Cause::Cpu&&r.g.level()==1);
        Run h;h.s.hardware=true;h.go(20);h.go(4,0,10);CHECK(h.g.trouble()->cause==Cause::Hardware);
    }
    {   // The internet does not lower anything
        Run r;r.go(20);r.go(10,0,0,20);CHECK(r.g.trouble()->cause==Cause::Network);CHECK(r.g.level()==0);
        r.go(16);CHECK(!r.g.trouble());r.s.reconnecting=true;r.go(2);CHECK(r.g.trouble());
    }
    {   // Autopilot off, combat mode by hand, both together
        Run r;r.g.autopilot=false;r.go(20);r.go(30,10);CHECK(r.g.level()==0&&r.g.trouble());
        r.g.combat=true;CHECK(r.g.level()==2);r.go(100);CHECK(r.g.level()==2);r.g.combat=false;CHECK(r.g.level()==0);
        CHECK(r.g.session.saving==0);
    }
    {   // Sleep of the computer, new counters of the next stream, end of the session
        Run r;r.go(20);r.now+=3600000;r.s.lagged+=200000;r.s.frames+=200000;r.g.feed(r.s,r.now,1);r.go(20);
        CHECK(r.g.session.events.isEmpty()&&r.g.session.lagged==0);
        r.s.sent=r.s.dropped=0;r.go(20);CHECK(r.g.session.dropped==0&&r.g.session.events.isEmpty());
        r.go(5,10);CHECK(r.g.level()==1);
        r.s.active=false;r.now+=1000;CHECK(r.g.feed(r.s,r.now,1));CHECK(r.g.level()==0&&!r.g.trouble()&&!r.g.session.open&&r.g.session.events.size()==1);
        CHECK(!r.g.feed(r.s,r.now+1000,1));
        r.s.active=true;r.g.feed(r.s,r.now+2000,5);CHECK(r.g.session.day==5&&r.g.session.events.isEmpty());
    }
    {   // The same trouble all evening stays readable
        Run r;r.go(20);for(int i=0;i<200;++i){r.go(3,10);r.go(20);}
        CHECK(r.g.session.events.size()==1);
        for(int i=0;i<400;++i){r.go(3,10);r.go(45);}
        CHECK(r.g.session.events.size()<=200);
    }
    CHECK(limits(0,30,1000).browser==30&&limits(0,30,1000).preview==0);
    CHECK(limits(1,0,500).browser==30&&limits(1,15,2000).browser==15&&limits(1,0,500).preview==30);
    CHECK(limits(2,30,1000).browser==15&&limits(2,0,500).preview==15&&limits(2,0,500).beat==3000);
    std::printf("guard: %s\n",failed?"FAILED":"ok");
    return failed?1:0;
}
