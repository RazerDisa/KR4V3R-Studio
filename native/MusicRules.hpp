// KR4V3R Music next to the sound of OBS: the emergency stop, lowering under speech, levels of scenes and the VOD track.
// No OBS calls here: tests/music-link.cpp checks this file as it is.
namespace StudioMusicLink {
// The sound of Studio is off from the first moment. The server is told until it confirms, and only its answer brings the sound back.
struct Stop {
    enum Ask {Nothing,Halt,Resume};
    bool on=false,confirmed=false,wanted=false;
    bool halting=false,resuming=false;
    qint64 next=0;
    int tries=0;
    void press(){on=true;confirmed=false;wanted=false;next=0;tries=0;}
    void release(){*this=Stop{};}
    void want(){wanted=true;}
    Ask tick(qint64 now){
        // A command to stop that is still on its way must not arrive after the permission to play.
        if(wanted){if(halting||resuming)return Nothing;resuming=true;return Resume;}
        if(on&&!confirmed&&!halting&&now>=next){halting=true;next=now+5000;++tries;return Halt;}
        return Nothing;
    }
    void halted(bool emergency,bool refused,qint64 now){
        halting=false;
        if(!on||wanted)return;
        // While an older "resume" is on its way the server may still let the music go: ask again.
        if(emergency&&!resuming)confirmed=true;
        else if(refused)next=qMax(next,now+30000);
    }
    // True: the sound may come back.
    bool resumed(bool good){
        resuming=false;
        if(!wanted)return false; // stopped again meanwhile
        wanted=false;
        if(good)release();
        return good;
    }
};
// 1 is the usual volume. Down in 0.3 s, back in 1 s, and 0.8 s of silence between words changes nothing.
struct Duck {
    double now=1;
    qint64 last=-1,until=0;
    bool hear(bool loud,qint64 t){if(loud)until=t+800;return t<until;}
    double step(bool down,double level,qint64 t){
        const double dt=last<0?0:double(std::clamp<qint64>(t-last,0,200)),depth=qMax(.05,1-level);
        last=t;
        const double to=down?level:1;
        if(now>to)now=qMax(to,now-depth*dt/300);
        else now=qMin(to,now+depth*dt/1000);
        return now;
    }
};
// The player runs on another computer: the server lowers it for a few seconds at a time.
struct FarDuck {
    bool low=false;
    qint64 next=0;
    // Seconds to ask for, 0 to bring the volume back, -1 when there is nothing to say.
    int ask(bool down,qint64 t){
        if(t<next&&(down||!low))return -1;
        if(!down){if(!low)return -1;low=false;next=0;return 0;}
        low=true;next=t+2000;return 5;
    }
    void refused(qint64 t){low=false;next=t+60000;}
};
using Levels=std::array<int,3>;
// A scene sets the volume once, when it comes on air. A level moved by hand stays until the next scene.
struct Scene {
    QString id;
    Levels from{},to{},last{},base{},shown{};
    bool own=false,fading=false;
    qint64 start=0;
    // Returns true when `out` has to be applied.
    bool tick(qint64 t,const QString &scene,const Levels *wish,const Levels &now,Levels &out){
        const bool other=scene!=id;
        if(other||bool(wish)!=own||(wish&&*wish!=shown)){
            id=scene;
            if(wish){
                if(!own)base=fading?to:now;
                own=true;shown=*wish;begin(t,now,*wish);
            }else if(own){own=false;begin(t,now,base);}
        }else if(fading&&now!=last)fading=false; // somebody moved the slider
        if(!fading)return false;
        const double part=qBound(0.,double(t-start)/700,1.);
        for(size_t i=0;i<3;++i)out[i]=from[i]+int(std::lround((to[i]-from[i])*part));
        last=out;
        if(part>=1)fading=false;
        return true;
    }
private:
    void begin(qint64 t,const Levels &now,const Levels &goal){from=last=now;to=goal;start=t;fading=now!=goal;}
};
// Only one bit of the tracks belongs to the checkbox. It remembers what was there.
struct VodMark {int track=0;bool had=false;};
static uint32_t vodMask(uint32_t mask,int track,VodMark &mark,bool &byHand){
    byHand=false;
    if(mark.track&&mark.track!=track){
        if(mark.had)mask|=1u<<(mark.track-1);
        mark={};
    }
    if(track<1||track>6)return mask;
    const uint32_t bit=1u<<(track-1);
    if(!mark.track){mark={track,(mask&bit)!=0};return mask&~bit;}
    if(mask&bit){byHand=true;mark={};}
    return mask;
}
static bool playerLink(const QString &text,const QString &host){
    const QUrl url(text);
    return url.scheme()=="https"&&url.path()=="/overlay.html"&&QUrlQuery(url).queryItemValue("sound")=="1"&&
        !url.host().isEmpty()&&(host.isEmpty()||url.host()==host);
}
// Seconds or 1:23. Empty is fine, the server does not need it.
static bool timecode(const QString &text){
    static const QRegularExpression shape("^(\\d{1,5}|\\d{1,3}:[0-5]\\d|\\d{1,2}:[0-5]\\d:[0-5]\\d)?$");
    return shape.match(text).hasMatch();
}
// One number for one press. The same report sent again after a lost connection keeps it.
struct Report {
    QString id;QJsonObject body;
    QString number(const QJsonObject &next){
        if(id.isEmpty()||next!=body){id=QUuid::createUuid().toString(QUuid::WithoutBraces);body=next;}
        return id;
    }
    void done(){id.clear();}
};
}
