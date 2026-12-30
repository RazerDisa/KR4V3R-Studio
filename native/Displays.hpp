// Immutable snapshots published by the main thread. The renderer never reads files or calls a service.
#include <QThreadPool>
#include <atomic>
#include <mutex>
namespace StudioNative {
struct Feed {
    QMutex mutex;
    QHash<QString,QJsonObject> timers,goals,funds;
    QHash<QString,qint64> finished;
    QStringList timerOrder,goalOrder;       // as in the lists of Studio
    void publish(const QString &page,const QJsonObject &msg){
        if(!msg.contains("rows"))return;
        QMutexLocker lock(&mutex);
        auto &map=page=="timers"?timers:page=="funds"?funds:goals;
        map.clear();
        QStringList order;
        for(auto entry:msg.value("rows").toArray()){
            const auto row=entry.toObject();
            const auto id=row.value("id").toString();
            map.insert(id,row);order<<id;
            if(page=="goals"&&row.value("value").toDouble()<row.value("target").toDouble())finished.remove(id);
        }
        if(page=="timers")timerOrder=order;else if(page=="goals")goalOrder=order;
        if(page=="goals"){
            for(auto it=finished.begin();it!=finished.end();)
                if(!goals.contains(it.key()))it=finished.erase(it);else ++it;
            for(auto entry:msg.value("events").toArray())
                finished.insert(entry.toObject().value("id").toString(),QDateTime::currentMSecsSinceEpoch());
        }
    }
};
static Feed &feed(){static Feed bus;return bus;}
// Text is painted by one background thread. The graphics thread only uploads a finished picture,
// so a busy chat or a long list of timers cannot delay a frame of the stream.
static QThreadPool &painters(){
    static auto *pool=[]{auto *p=new QThreadPool;p->setMaxThreadCount(1);p->setExpiryTimeout(15000);return p;}();
    return *pool;
}
class Painted {
    std::atomic<bool> busy{false};
    bool uploaded=false;
protected:
    std::mutex guard;                      // settings and the finished picture
    QImage picture;
    bool fresh=false;
    virtual void draw(qint64 now)=0;       // called with the guard held; sets next, visible and maybe picture
    virtual void taken(const QSize &){}
    void upload(){
        if(!fresh||picture.isNull())return;
        const auto w=uint32_t(picture.width()),h=uint32_t(picture.height());
        if(texture&&size!=picture.size()){gs_texture_destroy(texture);texture=nullptr;}
        if(!texture)texture=gs_texture_create(w,h,GS_BGRA,1,nullptr,GS_DYNAMIC);
        if(!texture)return;
        gs_texture_set_image(texture,picture.constBits(),uint32_t(picture.bytesPerLine()),false);
        size=picture.size();fresh=false;taken(size);
    }
public:
    gs_texture_t *texture=nullptr;
    QSize size;
    std::atomic<qint64> next{0};
    bool visible=false;
    Painted()=default;
    Painted(const Painted &)=delete;
    virtual ~Painted()=default;
    // Call from the destroy handler, while the object is still whole.
    void finish(){
        painters().waitForDone();
        if(texture){obs_enter_graphics();gs_texture_destroy(texture);obs_leave_graphics();texture=nullptr;}
    }
    void paint(qint64 now){std::lock_guard<std::mutex> lock(guard);draw(now);upload();}
    void render(){
        const auto now=QDateTime::currentMSecsSinceEpoch();
        if((now>=next||next>now+100)&&!busy.exchange(true))
            painters().start([this,now](){
                {std::lock_guard<std::mutex> lock(guard);draw(now);}
                busy=false;
            });
        {
            // The picture is being painted right now: show the previous one.
            std::unique_lock<std::mutex> lock(guard,std::try_to_lock);
            if(lock){upload();uploaded=visible&&texture;}
        }
        if(!uploaded)return;
        gs_blend_state_push();
        gs_blend_function(GS_BLEND_ONE,GS_BLEND_INVSRCALPHA);
        obs_source_draw(texture,0,0,0,0,false);
        gs_blend_state_pop();
    }
};
// One line of an overlay: name, value and an optional bar.
static void drawRow(QPainter &painter,int top,int height,const QString &label,const QString &value,int length,const QColor &accent,int opacity,bool bar=true){
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(10,18,26,opacity*255/100));
    painter.drawRoundedRect(QRectF(0,top,800,height),23,23);
    QFont font(QStringLiteral("Segoe UI"));
    font.setPixelSize(40);font.setWeight(QFont::Bold);
    painter.setFont(font);painter.setPen(accent);
    while(font.pixelSize()>18&&painter.fontMetrics().horizontalAdvance(value)>380){
        font.setPixelSize(font.pixelSize()-2);painter.setFont(font);
    }
    const int span=qMin(380,painter.fontMetrics().horizontalAdvance(value)+4);
    painter.drawText(QRect(768-span,top+16,span,72),Qt::AlignVCenter|Qt::AlignRight,value);
    font.setPixelSize(30);font.setWeight(QFont::DemiBold);painter.setFont(font);
    painter.setPen(Qt::white);
    painter.drawText(QRect(32,top+16,716-span,72),Qt::AlignVCenter|Qt::AlignLeft,painter.fontMetrics().elidedText(label,Qt::ElideRight,716-span));
    if(!bar)return;
    painter.setPen(Qt::NoPen);painter.setBrush(QColor(255,255,255,42));
    painter.drawRoundedRect(QRectF(32,top+102,736,12),6,6);
    painter.setBrush(accent);
    if(length)painter.drawRoundedRect(QRectF(32,top+102,length,12),6,6);
}
static QColor obsColor(obs_data_t *cfg,const char *key){
    const auto color=uint32_t(obs_data_get_int(cfg,key));
    return QColor(int(color&255),int((color>>8)&255),int((color>>16)&255));
}
static QString clockText(qint64 ms){
    const auto seconds=(ms+999)/1000;
    return QString("%1:%2:%3").arg(seconds/3600,2,10,QChar('0')).arg(seconds/60%60,2,10,QChar('0')).arg(seconds%60,2,10,QChar('0'));
}
static QString plain(double n){return QString::number(n,'f',2).remove(QRegularExpression("\\.00$"));}
struct Display final:Painted {
    bool timer=false,fund=false;
    QString id;
    QColor accent;
    int opacity=85;
    bool hide=true,title=true,idle=false;
    QString over;
    QString previous;
    static constexpr uint32_t width=800,height=144;
    void configure(obs_data_t *cfg){
        std::lock_guard<std::mutex> lock(guard);
        id=QString::fromUtf8(obs_data_get_string(cfg,"record"));
        const auto color=uint32_t(obs_data_get_int(cfg,"accent"));
        accent=QColor(int(color&255),int((color>>8)&255),int((color>>16)&255));
        opacity=int(qBound(qint64(0),qint64(obs_data_get_int(cfg,"opacity")),qint64(100)));
        hide=obs_data_get_bool(cfg,"hide_finished");
        title=obs_data_get_bool(cfg,"show_title");idle=obs_data_get_bool(cfg,"hide_idle");
        over=QString::fromUtf8(obs_data_get_string(cfg,"done_text")).simplified().left(60);
        next=0;previous.clear();
    }
    void draw(qint64 now) override {
        next=now+100;
        auto &bus=feed();
        QJsonObject row;
        qint64 stamp=0;
        {
            QMutexLocker lock(&bus.mutex);
            row=(timer?bus.timers:fund?bus.funds:bus.goals).value(id);
            if(!timer&&!fund)stamp=bus.finished.value(id);
        }
        visible=false;
        if(row.isEmpty())return;
        auto label=row.value("name").toString();
        QString value;
        double fraction=0,fade=1;
        bool complete=false;
        if(timer){
            const auto left=row.value("status")=="running"?qMax<qint64>(0,row.value("endsAt").toInteger()-now):row.value("left").toInteger();
            const auto seconds=(left+999)/1000;
            value=QString("%1:%2:%3").arg(seconds/3600,2,10,QChar('0')).arg(seconds/60%60,2,10,QChar('0')).arg(seconds%60,2,10,QChar('0'));
            fraction=double(left)/qMax(1.,row.value("duration").toDouble());
            const auto status=row.value("status").toString();
            if(idle&&status!="running"&&status!="paused"&&!(status=="done"&&!over.isEmpty()))return;
            if(status=="done"&&!over.isEmpty())value=over;
        }else{
            const auto n=row.value("value").toDouble(),target=row.value("target").toDouble();
            value=QString::number(n,'f',2).remove(QRegularExpression("\\.00$"));
            if(row.value("kind")=="goal"&&target>0){
                fraction=n/target;
                value+=" / "+QString::number(target,'g',12);
                complete=n>=target;
                if(complete&&hide&&!fund){
                    const auto age=qMax<qint64>(0,now-stamp);
                    if(!stamp||age>=3000)return;
                    next=now+33;
                    fade=qBound(0.,(3000.-double(age))/750.,1.);
                    fraction=qBound(0.,double(age)/450.,1.);
                }
                if(complete)label=QStringLiteral("✓  Цель выполнена  •  ")+label;
            }
        }
        if(!title)label.clear();
        if(fund)value+=" "+row.value("currency").toString();
        const int length=qRound(qBound(0.,fraction,1.)*736.);
        const auto signature=label+'\n'+value+'\n'+QString::number(length)+'/'+QString::number(fade);
        if(!picture.isNull()&&previous==signature){visible=true;return;}
        QImage canvas(int(width),int(height),QImage::Format_ARGB32_Premultiplied);
        canvas.fill(Qt::transparent);
        QPainter painter(&canvas);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setOpacity(fade);
        drawRow(painter,0,int(height),label,value,length,accent,opacity);
        painter.end();
        picture=canvas;fresh=true;previous=signature;visible=true;
    }
};
// All timers, goals and counters in one source.
struct Board final:Painted {
    static constexpr int most=12,gap=12;
    bool timers=true,goals=true,counters=true,idle=false,title=true,hide=false;
    QColor accent;
    int opacity=85;
    QString previous;
    std::atomic<uint32_t> height{144};
    void configure(obs_data_t *cfg){
        std::lock_guard<std::mutex> lock(guard);
        timers=obs_data_get_bool(cfg,"timers");goals=obs_data_get_bool(cfg,"goals");counters=obs_data_get_bool(cfg,"counters");
        idle=obs_data_get_bool(cfg,"show_idle");title=obs_data_get_bool(cfg,"show_title");hide=obs_data_get_bool(cfg,"hide_finished");
        accent=obsColor(cfg,"accent");opacity=int(qBound(qint64(0),qint64(obs_data_get_int(cfg,"opacity")),qint64(100)));
        next=0;previous=QString();
    }
    struct Line {QString label,value;int length;bool bar;};
    QList<Line> lines(qint64 now) const {
        QList<QJsonObject> times,aims;QHash<QString,qint64> done;
        {
            auto &bus=feed();
            QMutexLocker lock(&bus.mutex);
            if(timers)for(const auto &id:bus.timerOrder)times<<bus.timers.value(id);
            if(goals||counters)for(const auto &id:bus.goalOrder)aims<<bus.goals.value(id);
            done=bus.finished;
        }
        QList<Line> out;
        for(const auto &row:times){
            const auto status=row.value("status").toString();
            if(!idle&&status!="running"&&status!="paused")continue;
            const auto left=status=="running"?qMax<qint64>(0,row.value("endsAt").toInteger()-now):row.value("left").toInteger();
            out.append({row.value("name").toString()+(status=="paused"?QStringLiteral("  •  пауза"):QString()),clockText(left),qRound(qBound(0.,double(left)/qMax(1.,row.value("duration").toDouble()),1.)*736.),true});
        }
        for(const auto &row:aims){
            const auto n=row.value("value").toDouble(),target=row.value("target").toDouble();
            const bool goal=row.value("kind")=="goal"&&target>0;
            if(goal?!goals:!counters)continue;
            const bool complete=goal&&n>=target;
            // The same three seconds of celebration as in the source of one goal.
            const auto at=done.value(row.value("id").toString());
            if(complete&&hide&&(!at||now-at>=3000))continue;
            auto label=row.value("name").toString();
            if(complete)label=QStringLiteral("✓  ")+label;
            out.append({label,plain(n)+(goal?" / "+QString::number(target,'g',12):QString()),goal?qRound(qBound(0.,n/target,1.)*736.):0,goal});
        }
        if(out.size()>most)out.resize(most);
        if(!title)for(auto &line:out)line.label.clear();
        return out;
    }
    void taken(const QSize &now) override {height=uint32_t(now.height());}
    void draw(qint64 now) override {
        next=now+100;
        const auto list=lines(now);
        visible=!list.isEmpty();
        if(list.isEmpty())return;
        QString signature;
        int tall=-gap;
        for(const auto &line:list){signature+=line.label+'\n'+line.value+'\n'+QString::number(line.length)+'\n';tall+=(line.bar?144:104)+gap;}
        if(!picture.isNull()&&signature==previous)return;
        QImage canvas(800,tall,QImage::Format_ARGB32_Premultiplied);
        canvas.fill(Qt::transparent);
        {
            QPainter painter(&canvas);painter.setRenderHint(QPainter::Antialiasing);
            int top=0;
            for(const auto &line:list){const int size=line.bar?144:104;drawRow(painter,top,size,line.label,line.value,line.length,accent,opacity,line.bar);top+=size+gap;}
        }
        picture=canvas;fresh=true;previous=signature;
    }
};
static void registerBoard(){
    obs_source_info info{};
    info.id="kr4v3r_board";
    info.type=OBS_SOURCE_TYPE_INPUT;
    info.output_flags=OBS_SOURCE_VIDEO;
    info.icon_type=OBS_ICON_TYPE_TEXT;
    info.get_name=[](void *)->const char *{return "KR4V3R Timers and Goals";};
    info.get_defaults=[](obs_data_t *cfg){
        obs_data_set_default_int(cfg,"accent",0xffc7ed51LL);
        obs_data_set_default_int(cfg,"opacity",85);
        for(const char *key:{"timers","goals","counters","show_title"})obs_data_set_default_bool(cfg,key,true);
    };
    info.create=[](obs_data_t *cfg,obs_source_t *)->void *{auto *d=new Board;d->configure(cfg);return d;};
    info.destroy=[](void *ptr){
        auto *d=static_cast<Board *>(ptr);
        d->finish();
        delete d;
    };
    info.get_width=[](void *)->uint32_t{return 800;};
    info.get_height=[](void *ptr)->uint32_t{return static_cast<Board *>(ptr)->height;};
    info.update=[](void *ptr,obs_data_t *cfg){static_cast<Board *>(ptr)->configure(cfg);};
    info.get_properties=[](void *){
        auto *props=obs_properties_create();
        auto flag=[props](const char *key,const QString &label){obs_properties_add_bool(props,key,label.toUtf8().constData());};
        flag("timers",QStringLiteral("Таймеры"));
        flag("goals",QStringLiteral("Цели"));
        flag("counters",QStringLiteral("Счётчики"));
        flag("show_idle",QStringLiteral("Показывать остановленные таймеры"));
        flag("hide_finished",QStringLiteral("Скрывать выполненные цели"));
        flag("show_title",QStringLiteral("Показывать названия"));
        obs_properties_add_color(props,"accent",QStringLiteral("Цвет шкалы и значения").toUtf8().constData());
        obs_properties_add_int_slider(props,"opacity",QStringLiteral("Непрозрачность фона, %").toUtf8().constData(),0,100,1);
        return props;
    };
    info.video_render=[](void *ptr,gs_effect_t *){static_cast<Board *>(ptr)->render();};
    obs_register_source(&info);
}
static void registerDisplays(){
    registerBoard();
    for(int mode=0;mode<3;++mode){
        const bool timer=mode==0;
        obs_source_info info{};
        info.id=mode==2?"kr4v3r_donations":timer?"kr4v3r_timer":"kr4v3r_goal";
        info.type=OBS_SOURCE_TYPE_INPUT;
        info.output_flags=OBS_SOURCE_VIDEO;
        info.icon_type=OBS_ICON_TYPE_TEXT;
        info.get_name=mode==2?+[](void *)->const char *{return "KR4V3R Donations";}:timer?+[](void *)->const char *{return "KR4V3R Timer";}:
                            +[](void *)->const char *{return "KR4V3R Goals";};
        info.get_defaults=[](obs_data_t *cfg){
            obs_data_set_default_int(cfg,"accent",0xffc7ed51LL);
            obs_data_set_default_int(cfg,"opacity",85);
            obs_data_set_default_bool(cfg,"hide_finished",true);
            obs_data_set_default_bool(cfg,"show_title",true);
        };
        info.create=[](obs_data_t *cfg,obs_source_t *src)->void *{
            auto *d=new Display;
            d->timer=QByteArray(obs_source_get_unversioned_id(src))=="kr4v3r_timer";
            d->fund=QByteArray(obs_source_get_unversioned_id(src))=="kr4v3r_donations";
            d->configure(cfg);return d;
        };
        info.destroy=[](void *ptr){
            auto *d=static_cast<Display *>(ptr);
            d->finish();
            delete d;
        };
        info.get_width=[](void *){return Display::width;};
        info.get_height=[](void *){return Display::height;};
        info.update=[](void *ptr,obs_data_t *cfg){static_cast<Display *>(ptr)->configure(cfg);};
        info.get_properties=[](void *ptr){
            auto *d=static_cast<Display *>(ptr);
            auto *props=obs_properties_create();
            auto *list=obs_properties_add_list(props,"record",QStringLiteral("Показать").toUtf8().constData(),OBS_COMBO_TYPE_LIST,OBS_COMBO_FORMAT_STRING);
            obs_property_list_add_string(list,QStringLiteral("Выберите запись").toUtf8().constData(),"");
            auto &bus=feed();
            QMutexLocker lock(&bus.mutex);
            const auto &rows=d&&d->timer?bus.timers:d&&d->fund?bus.funds:bus.goals;
            for(auto it=rows.cbegin();it!=rows.cend();++it)
                obs_property_list_add_string(list,it.value().value("name").toString().toUtf8().constData(),it.key().toUtf8().constData());
            obs_properties_add_color(props,"accent",QStringLiteral("Цвет шкалы и значения").toUtf8().constData());
            obs_properties_add_int_slider(props,"opacity",QStringLiteral("Непрозрачность фона, %").toUtf8().constData(),0,100,1);
            obs_properties_add_bool(props,"show_title",QStringLiteral("Показывать название").toUtf8().constData());
            if(d&&d->timer){
                obs_properties_add_text(props,"done_text",QStringLiteral("Текст, когда время вышло").toUtf8().constData(),OBS_TEXT_DEFAULT);
                obs_properties_add_bool(props,"hide_idle",QStringLiteral("Скрывать, пока таймер не запущен").toUtf8().constData());
            }
            if(d&&!d->timer&&!d->fund)obs_properties_add_bool(props,"hide_finished",QStringLiteral("Скрывать после анимации выполнения").toUtf8().constData());
            return props;
        };
        info.video_render=[](void *ptr,gs_effect_t *){static_cast<Display *>(ptr)->render();};
        obs_register_source(&info);
    }
}
}
