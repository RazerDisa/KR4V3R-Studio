// "Black box" and autopilot. Finds out why frames are lost and tells how to fix it.
// Only counters go in, only a state goes out: no OBS and no windows here, see tests/guard.cpp.
namespace StudioGuard {
enum class Group{Render,Encode,Net};
enum class Cause{Unknown,Cpu,Gpu,Source,Hardware,Network};   // the later one is more exact within a group
struct Sample {                                              // counters only grow, a smaller value is a new start
    bool active=false,reconnecting=false,hardware=false;
    qint64 frames=0,lagged=0,encoded=0,skipped=0,sent=0,dropped=0;
    double cpu=-1,gpu=-1,memory=0,fps=0;                     // cpu and gpu: the whole computer, percent, -1 is unknown
};
struct Heavy {QString name,kind;double ms=0,budget=0;};      // the slowest source, milliseconds of one frame
struct Event {
    Group group=Group::Render;Cause cause=Cause::Unknown;
    QString source,kind;
    qint64 from=0,to=0,lost=0;bool open=true;
};
inline QString span(qint64 ms){
    const auto s=qMax<qint64>(0,ms)/1000;
    return QString("%1:%2:%3").arg(s/3600).arg((s/60)%60,2,10,QChar('0')).arg(s%60,2,10,QChar('0'));
}
inline QString share(qint64 part,qint64 all){return all>0?QString::number(100.0*double(part)/double(all),'f',part*100<all?2:1)+" %":QStringLiteral("0 %");}
inline QString title(const Event &e){
    switch(e.cause){
    case Cause::Cpu:return e.group==Group::Encode?QStringLiteral("Процессор не успевает кодировать видео"):QStringLiteral("Перегружен процессор");
    case Cause::Gpu:return QStringLiteral("Видеокарта занята почти полностью");
    case Cause::Source:return QStringLiteral("Тяжёлый источник «%1»").arg(e.source);
    case Cause::Hardware:return QStringLiteral("Кодировщик видеокарты не успевает");
    case Cause::Network:return QStringLiteral("Не хватает интернета");
    default:return e.group==Group::Encode?QStringLiteral("Кодировщик не успевает"):QStringLiteral("Studio не успевает рисовать кадры");
    }
}
inline QString advice(const Event &e){
    switch(e.cause){
    case Cause::Cpu:
        return e.group==Group::Encode?QStringLiteral("В «Настройки → Вывод» выберите кодировщик видеокарты (NVENC, AMD или Intel) или более быструю предустановку x264."):
            QStringLiteral("Закройте лишние программы и вкладки браузера. Помогает и ограничение FPS в игре.");
    case Cause::Gpu:return QStringLiteral("Ограничьте FPS в игре или снизьте её графику: видеокарте нужен запас около 10 % на трансляцию.");
    case Cause::Source:
        if(e.kind=="browser_source")return QStringLiteral("Уменьшите размер или FPS этого веб-источника. Чат, цели и таймеры легче во встроенном виде.");
        if(e.kind=="dshow_input")return QStringLiteral("Поставьте камере меньшее разрешение или 30 FPS и проверьте её фильтры.");
        if(e.kind=="ffmpeg_source"||e.kind=="vlc_source")return QStringLiteral("Включите у этого видео аппаратное декодирование или возьмите файл с меньшим разрешением.");
        if(e.kind=="monitor_capture"||e.kind=="window_capture")return QStringLiteral("Для игры используйте «Захват игры»: он легче захвата экрана и окна.");
        return QStringLiteral("Проверьте фильтры и размер этого источника. Если он не нужен, скройте его.");
    case Cause::Hardware:return QStringLiteral("Ограничьте FPS в игре или выберите более быструю предустановку в «Настройки → Вывод».");
    case Cause::Network:return QStringLiteral("Снизьте битрейт в «Настройки → Вывод», остановите загрузки. Кабель надёжнее Wi-Fi.");
    default:return e.group==Group::Encode?QStringLiteral("Выберите более быструю предустановку кодировщика в «Настройки → Вывод»."):
        QStringLiteral("Ограничьте FPS в игре и закройте лишние программы.");
    }
}
struct Session {
    qint64 from=0,to=0,frames=0,lagged=0,encoded=0,skipped=0,sent=0,dropped=0,saving=0;
    double peak=0,least=0;bool open=true;
    QList<Event> events;
    qint64 day=0;                                            // wall clock of the start
};
inline QJsonObject pack(const Session &s){
    QJsonArray list;
    for(const auto &e:s.events)list.append(QJsonObject{{"group",int(e.group)},{"cause",int(e.cause)},{"source",e.source},{"kind",e.kind},{"from",e.from-s.from},{"to",e.to-s.from},{"lost",e.lost}});
    return {{"day",s.day},{"length",s.to-s.from},{"frames",s.frames},{"lagged",s.lagged},{"encoded",s.encoded},{"skipped",s.skipped},
        {"sent",s.sent},{"dropped",s.dropped},{"saving",s.saving},{"peak",s.peak},{"least",s.least},{"open",s.open},{"events",list}};
}
inline Session unpack(const QJsonObject &o){
    Session s;
    auto n=[&](const char *key){return o.value(key).toInteger();};
    s.day=n("day");s.to=n("length");s.frames=n("frames");s.lagged=n("lagged");s.encoded=n("encoded");s.skipped=n("skipped");
    s.sent=n("sent");s.dropped=n("dropped");s.saving=n("saving");s.peak=o.value("peak").toDouble();s.least=o.value("least").toDouble();s.open=o.value("open").toBool();
    for(const auto &v:o.value("events").toArray()){
        const auto x=v.toObject();Event e;
        e.group=Group(qBound(0,x.value("group").toInt(),2));e.cause=Cause(qBound(0,x.value("cause").toInt(),5));
        e.source=x.value("source").toString();e.kind=x.value("kind").toString();
        e.from=x.value("from").toInteger();e.to=x.value("to").toInteger();e.lost=x.value("lost").toInteger();e.open=false;
        s.events<<e;
    }
    return s;
}
inline QString report(const Session &s,bool running=false){
    QStringList out;
    out<<QDateTime::fromMSecsSinceEpoch(s.day).toString("dd.MM.yyyy HH:mm")+QStringLiteral("   •   длительность ")+span(s.to-s.from)+
        (running?QStringLiteral("   •   идёт сейчас"):s.open?QStringLiteral("   •   Studio закрылась до конца записи или эфира"):QString());
    const bool clean=s.events.isEmpty();
    if(clean)out<<QStringLiteral("Заметных проблем не было.");
    out<<QStringLiteral("Потеряно кадров: отрисовка %1 (%2), кодировщик %3 (%4)").arg(s.lagged).arg(share(s.lagged,s.frames)).arg(s.skipped).arg(share(s.skipped,s.encoded))+
        (s.sent?QStringLiteral(", интернет %1 (%2)").arg(s.dropped).arg(share(s.dropped,s.sent)):QString());
    if(s.least>0||s.peak>0)out<<QStringLiteral("Самый низкий FPS: %1   •   память Studio: до %2 МБ").arg(s.least,0,'f',1).arg(qRound(s.peak));
    if(s.saving>0)out<<QStringLiteral("Автопилот снижал нагрузку: ")+span(s.saving);
    QStringList tips;
    for(const auto &e:s.events){
        out<<QStringLiteral("  %1   %2   •   потеряно кадров: %3, длилось %4 с").arg(span(e.from-s.from),title(e)).arg(e.lost).arg(qMax<qint64>(1,(e.to-e.from)/1000));
        const auto tip=advice(e);if(!tips.contains(tip))tips<<tip;
    }
    if(!tips.isEmpty())out<<QStringLiteral("Что сделать:");
    for(const auto &tip:tips)out<<QStringLiteral("  — ")+tip;
    return out.join('\n');
}
class Guard {
    struct Step {qint64 frames=0,lagged=0,encoded=0,skipped=0,sent=0,dropped=0;bool broken=false;};
    static constexpr int window=5;
    static constexpr qint64 grace=8000,quiet=10000,rise=10000,relapse=120000;
    QList<Step> steps;
    Sample last;
    bool running=false;
    qint64 at=0,changed=0,lowered=0,cleanFrom=0,hold=60000;
    int auto_=0;
    int openEvent(Group g) const {
        for(int i=int(session.events.size())-1;i>=0;--i)if(session.events.at(i).open&&session.events.at(i).group==g)return i;
        return -1;
    }
    static qint64 grown(qint64 now,qint64 before){return now>=before?now-before:now;}
    // Two different seconds must lose frames: a single hitch while a game loads is not an overload.
    static bool bad(const QList<Step> &steps,qint64 Step::*lost,qint64 Step::*all,int percent){
        qint64 l=0,a=0;int seconds=0;
        for(const auto &s:steps){l+=s.*lost;a+=s.*all;seconds+=s.*lost>0;}
        return seconds>1&&a>0&&l*100>=a*percent;
    }
    void judge(Group g,bool trouble,qint64 lost,qint64 now,const Sample &s){
        int i=openEvent(g);
        if(trouble&&i<0){
            // The same trouble again soon is one entry, otherwise a long broadcast gives hundreds of lines.
            for(int k=int(session.events.size())-1;k>=0&&i<0;--k)
                if(session.events.at(k).group==g&&now-session.events.at(k).to<30000){i=k;session.events[k].open=true;}
            if(i<0){
                if(session.events.size()>=200)return;
                Event e;e.group=g;e.from=now;session.events<<e;i=int(session.events.size())-1;
                for(const auto &x:steps)session.events[i].lost+=g==Group::Render?x.lagged:g==Group::Encode?x.skipped:x.dropped;
                lost=0;
            }
        }
        if(i<0)return;
        auto &e=session.events[i];
        e.lost+=lost;
        if(trouble){
            e.to=now;
            Cause found=Cause::Unknown;
            if(g==Group::Net)found=Cause::Network;
            else if(g==Group::Encode)found=s.hardware?Cause::Hardware:Cause::Cpu;
            else if(s.gpu>=90)found=Cause::Gpu;
            else if(s.cpu>=90)found=Cause::Cpu;
            if(int(found)>int(e.cause))e.cause=found;
        }else if(now-e.to>=quiet)e.open=false;
    }
public:
    Session session;                                         // the current one, or the last one after its end
    bool autopilot=true,combat=false;
    bool active() const {return running;}
    int level() const {return combat?2:auto_;}
    bool saving() const {return !combat&&auto_>0;}
    const Event *trouble() const {
        const Event *best=nullptr;
        if(running)for(const auto &e:session.events)if(e.open&&(!best||int(e.group)<int(best->group)))best=&e;
        return best;
    }
    // A slow source is found a few seconds after the trouble starts: the profiler works only then.
    void blame(const Heavy &h){
        const int i=openEvent(Group::Render);
        if(!running||i<0||h.name.isEmpty()||h.budget<=0||h.ms<0.35*h.budget)return;
        auto &e=session.events[i];e.cause=Cause::Source;e.source=h.name;e.kind=h.kind;
    }
    // Once a second. True when a session has just ended.
    bool feed(const Sample &s,qint64 now,qint64 day){
        const bool jump=at&&now-at>10000;                    // the computer slept
        const auto passed=at&&!jump?now-at:0;
        const auto before=last;last=s;at=now;
        if(s.active&&!running){
            running=true;session=Session();session.from=session.to=now;session.day=day;
            steps.clear();auto_=0;hold=60000;changed=lowered=0;cleanFrom=now;
            return false;
        }
        if(!s.active){
            if(!running)return false;
            running=false;auto_=0;session.open=false;
            for(auto &e:session.events)e.open=false;
            return true;
        }
        session.to=now;session.peak=qMax(session.peak,s.memory);
        if(auto_&&!combat)session.saving+=passed;
        if(jump){steps.clear();cleanFrom=now;return false;}
        if(now-session.from<grace)return false;              // encoders and sources are still starting
        Step d;
        d.frames=grown(s.frames,before.frames);d.lagged=grown(s.lagged,before.lagged);d.encoded=grown(s.encoded,before.encoded);
        d.skipped=grown(s.skipped,before.skipped);d.sent=grown(s.sent,before.sent);d.dropped=grown(s.dropped,before.dropped);d.broken=s.reconnecting;
        steps<<d;if(steps.size()>window)steps.removeFirst();
        session.frames+=d.frames;session.lagged+=d.lagged;session.encoded+=d.encoded;session.skipped+=d.skipped;session.sent+=d.sent;session.dropped+=d.dropped;
        if(s.fps>0)session.least=session.least>0?qMin(session.least,s.fps):s.fps;
        const bool render=bad(steps,&Step::lagged,&Step::frames,3),encode=bad(steps,&Step::skipped,&Step::encoded,3);
        judge(Group::Render,render,d.lagged,now,s);
        judge(Group::Encode,encode,d.skipped,now,s);
        judge(Group::Net,s.reconnecting||bad(steps,&Step::dropped,&Step::sent,2),d.dropped,now,s);
        if(render||encode||d.lagged||d.skipped)cleanFrom=now;
        if(!autopilot){auto_=0;return false;}
        if((render||encode)&&auto_<2&&(!changed||lowered||now-changed>=rise)){
            // Trouble came back right after easing off: next time wait longer before easing off.
            if(lowered&&now-lowered<relapse)hold=qMin<qint64>(hold*2,600000);
            ++auto_;changed=now;lowered=0;
        }else if(auto_&&now-cleanFrom>=hold&&now-changed>=hold){--auto_;changed=lowered=now;}
        return false;
    }
};
// Limits for the current level. Zero is "no limit". The encoder, the frame rate of the broadcast and the sound are never touched.
struct Limits {int preview=0,browser=0,beat=1000;};
inline Limits limits(int level,int browser,int beat){
    auto least=[](int a,int b){return !a?b:!b?a:qMin(a,b);};
    return level>=2?Limits{15,least(browser,15),qMax(beat,3000)}:level==1?Limits{30,least(browser,30),qMax(beat,2000)}:Limits{0,browser,beat};
}
}
