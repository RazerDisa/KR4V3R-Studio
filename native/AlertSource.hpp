// OBS side of alerts. The clip and the sound play in private media sources; their audio is mixed into
// this source, so its volume, monitoring and tracks are controlled in the Studio mixer.
namespace StudioAlerts {
static void paintCue(QPainter &p,const QSize &size,const Cue &cue,const QImage &picture,double opacity){
    const bool visual=!cue.media.isEmpty();
    const double w=size.width(),h=size.height();
    p.setRenderHints(QPainter::Antialiasing|QPainter::SmoothPixmapTransform|QPainter::TextAntialiasing);
    p.setOpacity(qBound(0.,opacity,1.));
    const double panel=cue.text.isEmpty()?0:visual?h*.3:h*.5;
    if(!picture.isNull()){
        const QRectF area(0,0,w,h-panel-(panel?h*.02:0));
        const auto fit=QSizeF(picture.size()).scaled(area.size(),Qt::KeepAspectRatio);
        p.drawImage(QRectF(area.center()-QPointF(fit.width()/2,fit.height()/2),fit),picture);
    }
    if(!panel)return;
    const QRectF box(w*.02,visual?h-panel:(h-panel)/2,w*.96,panel-h*.01);
    p.setPen(QPen(QColor("#52eac4"),qMax(1.5,h*.004)));p.setBrush(QColor(10,18,26,225));
    p.drawRoundedRect(box,h*.035,h*.035);
    QFont font(QStringLiteral("Segoe UI"));font.setWeight(QFont::Bold);
    const auto inner=box.adjusted(w*.03,h*.02,-w*.03,-h*.02);
    font.setPixelSize(qMax(10,int(h*.042)));p.setFont(font);p.setPen(QColor("#52eac4"));
    p.drawText(QRectF(inner.left(),inner.top(),inner.width(),h*.055),Qt::AlignCenter,p.fontMetrics().elidedText(cue.title,Qt::ElideRight,int(inner.width())));
    const QRectF body(inner.left(),inner.top()+h*.06,inner.width(),inner.height()-h*.06);
    int px=qMax(12,int(h*.09));
    for(;px>12;--px){
        font.setPixelSize(px);
        if(QFontMetricsF(font).boundingRect(body,Qt::AlignCenter|Qt::TextWordWrap,cue.text).height()<=body.height()&&
           QFontMetricsF(font).boundingRect(body,Qt::AlignCenter|Qt::TextWordWrap,cue.text).width()<=body.width())break;
    }
    font.setPixelSize(px);p.setFont(font);p.setPen(Qt::white);
    p.drawText(body,Qt::AlignCenter|Qt::TextWordWrap,cue.text);
}
// Ready looks and those of the streamer. Nothing found: the plain look above.
inline QJsonArray lookFiles(){
    static const auto list=QJsonDocument::fromJson(qUncompress(StudioAlertTheme::starterData,int(sizeof(StudioAlertTheme::starterData)))).array();return list;
}
inline StudioTheme::Theme lookOf(const QString &id){
    if(StudioTheme::Library::own(id))return StudioAlertTheme::library().find(id);
    static const auto ready=[]{
        QHash<QString,StudioTheme::Theme> all;int n=-2;      // own themes count up, these down
        for(const auto v:lookFiles()){const auto o=v.toObject();auto t=StudioAlertTheme::build(o);t->id=o.value("key").toString();t->edition=n--;all.insert(t->id,t);}
        return all;
    }();
    return ready.value(id);
}
inline QList<QPair<QString,QString>> lookNames(bool clover){
    QList<QPair<QString,QString>> out{{"classic",QStringLiteral("Обычный")}};
    for(const auto v:lookFiles()){const auto o=v.toObject();if(clover||!o.contains("only"))out.append({o.value("key").toString(),o.value("title").toString()});}
    const auto own=StudioAlertTheme::library().names();for(auto it=own.begin();it!=own.end();++it)out.append({it.key(),QStringLiteral("★ ")+it.value()});
    return out;
}
// Two sound streams played at once. Pure arithmetic, checked in tests/alerts.cpp.
struct Mixer {
    static constexpr int channels=2;
    QList<float> queue[2][channels];
    void add(int slot,const float *left,const float *right,int frames,float volume){
        if(queue[slot][0].size()+frames>480000)return;
        for(int i=0;i<frames;++i){queue[slot][0].append(left[i]*volume);queue[slot][1].append((right?right:left)[i]*volume);}
    }
    qsizetype ready() const {return qMax(queue[0][0].size(),queue[1][0].size());}
    // Interleaved stereo; a stream that has run out is silent.
    QList<float> take(int frames){
        QList<float> out(frames*channels,0.f);
        for(auto &slot:queue)for(int c=0;c<channels;++c){
            const auto n=qMin<qsizetype>(frames,slot[c].size());
            for(qsizetype i=0;i<n;++i)out[i*channels+c]+=slot[c].at(i);
            slot[c].remove(0,n);
        }
        for(auto &v:out)v=qBound(-1.f,v,1.f);
        return out;
    }
    void clear(){for(auto &slot:queue)for(auto &c:slot)c.clear();}
};
#ifdef LIBOBS_API_MAJOR_VER
static bool isPicture(const QString &path){
    return QStringList{"png","jpg","jpeg","gif","webp","bmp","apng"}.contains(QFileInfo(path).suffix().toLower());
}
class Source final:public StudioNative::Sizable {
    obs_source_t *source;
    struct Tap {Source *owner;int slot;float volume;} taps[2]{{this,0,1},{this,1,1}};
    OBSSource child[2];
    std::mutex guard,sound;
    std::condition_variable wake;
    std::thread worker;
    bool stop=false,fresh=false,shown=false,dirty=false;
    Cue cue;
    StudioTheme::Theme look;
    qint64 opened=0,closing=0;
    QImage front;
    StudioAlertTheme::Pose pose;           // of the picture in front, the video follows it
    int painted=0;
    gs_texture_t *texture=nullptr;
    Mixer mixer;
    uint64_t firstData=0,begin=0,sent=0;
    static qint64 now(){return qint64(os_gettime_ns()/1000000);}
    static void heard(void *param,obs_source_t *,const audio_data *in,bool muted){
        auto *tap=static_cast<Tap *>(param);
        if(muted||!in->data[0]||!in->frames)return;
        auto *self=tap->owner;
        std::lock_guard<std::mutex> lock(self->sound);
        const bool stereo=audio_output_get_channels(obs_get_audio())>1&&in->data[1];
        self->mixer.add(tap->slot,reinterpret_cast<const float *>(in->data[0]),stereo?reinterpret_cast<const float *>(in->data[1]):nullptr,int(in->frames),tap->volume);
        if(!self->firstData)self->firstData=os_gettime_ns();
    }
    void pump(){
        QList<float> pcm;uint64_t stamp=0;uint32_t rate=audio_output_get_sample_rate(obs_get_audio());
        {
            std::lock_guard<std::mutex> lock(sound);
            const auto t=os_gettime_ns();
            if(!firstData||!rate)return;
            if(!begin){if(t-firstData<120000000ULL)return;begin=t;sent=0;}
            const auto due=(t-begin+60000000ULL)*rate/1000000000ULL;
            if(due<=sent)return;
            if(!mixer.ready()){if(t-begin>1000000000ULL&&t-firstData>1000000000ULL)firstData=begin=0;return;}
            const int frames=int(qMin<uint64_t>(due-sent,rate/10));
            pcm=mixer.take(frames);
            stamp=begin+sent*1000000000ULL/rate;sent+=uint64_t(frames);
        }
        obs_source_audio out{};
        out.data[0]=reinterpret_cast<const uint8_t *>(pcm.constData());
        out.frames=uint32_t(pcm.size()/Mixer::channels);out.speakers=SPEAKERS_STEREO;out.format=AUDIO_FORMAT_FLOAT;
        out.samples_per_sec=rate;out.timestamp=stamp;
        obs_source_output_audio(source,&out);
        played+=out.frames;
    }
    void run(){
        std::unique_ptr<QImageReader> reader;
        StudioAlertTheme::Painter painter_;QImage layer;QRectF layerArea;StudioTheme::Theme dressed;
        QImage picture;int serial=0,layerSerial=0;qint64 nextFrame=0;bool idle=true;
        for(;;){
            Cue c;StudioTheme::Theme theme;QSize size;qint64 start=0,end=0;bool on=false,force=false;
            {
                std::unique_lock<std::mutex> lock(guard);
                wake.wait_for(lock,std::chrono::milliseconds(shown?16:60),[this]{return stop;});
                if(stop)return;
                if(shown&&closing&&now()-closing>leaving())shown=false;
                c=cue;theme=look;size=QSize(int(areaWidth),int(areaHeight));start=opened;end=closing;on=shown;force=dirty;dirty=false;
            }
            pump();
            if(!on){
                if(!idle){std::lock_guard<std::mutex> lock(guard);front=QImage();fresh=true;idle=true;reader.reset();picture=layer=QImage();dressed.reset();serial=0;}
                continue;
            }
            idle=false;
            const auto t=now();
            bool repaint=force||t-start<(theme?StudioAlertTheme::as(theme).inTime+120:450)||end;
            if(serial!=c.serial){
                serial=c.serial;picture=QImage();reader.reset();nextFrame=0;repaint=true;
                if(isPicture(c.media)){
                    reader=std::make_unique<QImageReader>(c.media);reader->setAutoTransform(true);
                    const auto full=reader->size();
                    if(full.isValid()&&(full.width()>1920||full.height()>1080)&&!reader->supportsAnimation())reader->setScaledSize(full.scaled(1920,1080,Qt::KeepAspectRatio));
                }
            }
            if(reader&&t>=nextFrame){
                auto img=reader->read();
                if(img.isNull()&&reader->supportsAnimation()&&!picture.isNull()){reader=std::make_unique<QImageReader>(c.media);img=reader->read();}
                if(img.isNull())reader.reset();
                else{
                    picture=img.convertToFormat(QImage::Format_ARGB32_Premultiplied);repaint=true;
                    if(!reader->supportsAnimation()||reader->imageCount()==1)reader.reset();
                    else nextFrame=t+qBound(20,reader->nextImageDelay(),1000);
                }
            }
            if(!repaint)continue;
            QImage canvas(size,QImage::Format_ARGB32_Premultiplied);
            if(canvas.isNull())continue;
            canvas.fill(Qt::transparent);
            StudioAlertTheme::Pose at;
            {
                QPainter painter(&canvas);
                if(theme){
                    const auto &s=StudioAlertTheme::as(theme);const bool media=!c.media.isEmpty();
                    // The words are laid out once, then the finished card only moves.
                    if(layer.size()!=size||dressed!=theme||layerSerial!=c.serial){
                        layer=painter_.card(s,{c.title,c.text,c.strong},size,media);layerArea=StudioAlertTheme::mediaArea(s,size,!c.text.isEmpty());dressed=theme;layerSerial=c.serial;
                    }
                    at=end?StudioAlertTheme::pose(s.out,1-double(t-end)/s.outTime):StudioAlertTheme::pose(s.in,double(t-start)/s.inTime);
                    StudioAlertTheme::Painter::stage(painter,size,layer,picture,layerArea,at);
                }else paintCue(painter,size,c,picture,end?1-double(t-end)/300:double(t-start)/350);
            }
            std::lock_guard<std::mutex> lock(guard);
            if(cue.serial!=c.serial)continue;           // the next alert is already here
            front.swap(canvas);pose=at;painted=c.serial;fresh=true;
        }
    }
    int leaving() const {return look?StudioAlertTheme::as(look).outTime:300;}
    void replace(OBSSource first,OBSSource second){
        OBSSource old[2];
        {
            std::lock_guard<std::mutex> lock(guard);
            for(int i=0;i<2;++i)old[i]=child[i];
            child[0]=first;child[1]=second;
        }
        // Detached outside the lock: the media thread may be inside heard().
        for(int i=0;i<2;++i)if(old[i])obs_source_remove_audio_capture_callback(old[i],heard,&taps[i]);
    }
    OBSSource open(int slot,const QString &file,int volume){
        if(file.isEmpty()||isPicture(file))return nullptr;
        OBSDataAutoRelease cfg=obs_data_create();
        obs_data_set_string(cfg,"local_file",QDir::toNativeSeparators(file).toUtf8().constData());
        obs_data_set_bool(cfg,"is_local_file",true);obs_data_set_bool(cfg,"looping",false);
        obs_data_set_bool(cfg,"restart_on_activate",false);obs_data_set_bool(cfg,"close_when_inactive",false);
        OBSSourceAutoRelease made=obs_source_create_private("ffmpeg_source","KR4V3R alert media",cfg);
        if(!made)return nullptr;
        taps[slot].volume=float(volume)/100.f;
        obs_source_add_audio_capture_callback(made,heard,&taps[slot]);
        return OBSSource(made);
    }
public:
    std::atomic<uint64_t> played{0};
    static std::mutex &listGuard(){static std::mutex m;return m;}
    static QList<Source *> &list(){static QList<Source *> all;return all;}
    void resized() override {{std::lock_guard<std::mutex> lock(guard);dirty=true;}wake.notify_all();}
    Source(obs_data_t *cfg,obs_source_t *src):source(src){
        bind(src,{200,120},{1920,1080},"width","height");
        update(cfg);
        {std::lock_guard<std::mutex> lock(listGuard());list().append(this);}
        worker=std::thread([this]{run();});
    }
    ~Source(){
        {std::lock_guard<std::mutex> lock(listGuard());list().removeAll(this);}
        replace(nullptr,nullptr);
        {std::lock_guard<std::mutex> lock(guard);stop=true;}
        wake.notify_all();worker.join();
        if(texture){obs_enter_graphics();gs_texture_destroy(texture);obs_leave_graphics();}
    }
    bool active() const {return obs_source_active(source);}
    QImage picture(){std::lock_guard<std::mutex> lock(guard);return front;}         // for the check of the build
    QString wears(){std::lock_guard<std::mutex> lock(guard);return look?look->id:QString();}
    void update(obs_data_t *cfg){
        load(cfg);
        std::lock_guard<std::mutex> lock(guard);dirty=true;
    }
    void play(const Cue &next){
        replace(nullptr,nullptr);
        {std::lock_guard<std::mutex> lock(sound);mixer.clear();firstData=begin=0;}
        auto dress=lookOf(next.theme);
        {std::lock_guard<std::mutex> lock(guard);cue=next;look=std::move(dress);opened=now();closing=0;shown=true;}
        replace(open(0,next.media,next.volume),open(1,next.sound,next.volume));
        wake.notify_all();
    }
    void close(){
        replace(nullptr,nullptr);
        std::lock_guard<std::mutex> lock(guard);
        if(shown&&!closing)closing=now();
    }
    bool finished(){
        OBSSource both[2];qint64 age=0;
        {std::lock_guard<std::mutex> lock(guard);both[0]=child[0];both[1]=child[1];age=now()-opened;}
        for(auto &one:both){
            if(!one)continue;
            const auto state=obs_source_media_get_state(one);
            const bool over=state==OBS_MEDIA_STATE_ENDED||state==OBS_MEDIA_STATE_ERROR||state==OBS_MEDIA_STATE_STOPPED;
            if(over?age<300:age<3000||state==OBS_MEDIA_STATE_PLAYING||state==OBS_MEDIA_STATE_PAUSED)return false;
        }
        return true;
    }
    void render(){
        OBSSource video;bool text=false;StudioTheme::Theme theme;StudioAlertTheme::Pose at;
        {
            std::lock_guard<std::mutex> lock(guard);
            if(fresh){
                fresh=false;
                const auto w=uint32_t(front.width()),h=uint32_t(front.height());
                if(texture&&(front.isNull()||gs_texture_get_width(texture)!=w||gs_texture_get_height(texture)!=h)){gs_texture_destroy(texture);texture=nullptr;}
                if(!front.isNull()){
                    if(!texture)texture=gs_texture_create(w,h,GS_BGRA,1,nullptr,GS_DYNAMIC);
                    if(texture)gs_texture_set_image(texture,front.constBits(),uint32_t(front.bytesPerLine()),false);
                }
            }
            if(shown&&!closing&&(!look||painted==cue.serial)){video=child[0];text=!cue.text.isEmpty();theme=look;at=pose;}
        }
        if(video){
            const float vw=float(obs_source_get_width(video)),vh=float(obs_source_get_height(video));
            const float fullW=float(areaWidth),fullH=float(areaHeight);
            const auto place=theme?StudioAlertTheme::mediaArea(StudioAlertTheme::as(theme),{fullW,fullH},text):QRectF(0,0,fullW,fullH*(text?.68f:1.f));
            const float areaW=float(place.width()),areaH=float(place.height());
            if(vw>0&&vh>0){
                const float scale=qMin(areaW/vw,areaH/vh);
                gs_matrix_push();
                if(theme){
                    gs_matrix_translate3f(fullW*float(.5+at.x),fullH*float(.5+at.y),0);
                    gs_matrix_scale3f(float(at.scale),float(at.scale),1);
                    gs_matrix_translate3f(-fullW/2,-fullH/2,0);
                }
                gs_matrix_translate3f(float(place.left())+(areaW-vw*scale)/2,float(place.top())+(areaH-vh*scale)/2,0);
                gs_matrix_scale3f(scale,scale,1);
                obs_source_video_render(video);
                gs_matrix_pop();
            }
        }
        if(!texture)return;
        gs_blend_state_push();
        gs_blend_function(GS_BLEND_ONE,GS_BLEND_INVSRCALPHA);
        auto *effect=obs_get_base_effect(OBS_EFFECT_DEFAULT);
        while(gs_effect_loop(effect,"Draw"))obs_source_draw(texture,0,0,0,0,false);
        gs_blend_state_pop();
    }
};
static void install(){
    StudioAlertTheme::library().open(QCoreApplication::applicationDirPath()+"/../../config/studio-alert-themes");
    obs_source_info info{};
    info.id="kr4v3r_alerts";
    info.type=OBS_SOURCE_TYPE_INPUT;
    info.output_flags=OBS_SOURCE_VIDEO|OBS_SOURCE_AUDIO|OBS_SOURCE_CUSTOM_DRAW|OBS_SOURCE_DO_NOT_DUPLICATE;
    info.icon_type=OBS_ICON_TYPE_TEXT;
    info.get_name=[](void *)->const char *{return "KR4V3R Alerts";};
    info.get_defaults=[](obs_data_t *cfg){obs_data_set_default_int(cfg,"width",800);obs_data_set_default_int(cfg,"height",600);};
    info.create=[](obs_data_t *cfg,obs_source_t *src)->void *{return new Source(cfg,src);};
    info.destroy=[](void *ptr){delete static_cast<Source *>(ptr);};
    info.update=[](void *ptr,obs_data_t *cfg){static_cast<Source *>(ptr)->update(cfg);};
    info.get_width=[](void *ptr)->uint32_t{return static_cast<Source *>(ptr)->areaWidth;};
    info.get_height=[](void *ptr)->uint32_t{return static_cast<Source *>(ptr)->areaHeight;};
    info.video_render=[](void *ptr,gs_effect_t *){static_cast<Source *>(ptr)->render();};
    info.get_properties=[](void *){
        auto *props=obs_properties_create();
        obs_properties_add_int(props,"width",QStringLiteral("Ширина").toUtf8().constData(),200,1920,10);
        obs_properties_add_int(props,"height",QStringLiteral("Высота").toUtf8().constData(),120,1080,10);
        return props;
    };
    obs_register_source(&info);
}
#endif
// Three rising notes, written once as a WAV file for the media source.
static QByteArray chime(){
    const int rate=24000,frames=rate*9/10;
    QByteArray wave;QDataStream out(&wave,QIODevice::WriteOnly);out.setByteOrder(QDataStream::LittleEndian);
    out.writeRawData("RIFF",4);out<<quint32(36+frames*2);out.writeRawData("WAVEfmt ",8);
    out<<quint32(16)<<quint16(1)<<quint16(1)<<quint32(rate)<<quint32(rate*2)<<quint16(2)<<quint16(16);
    out.writeRawData("data",4);out<<quint32(frames*2);
    const double notes[]{523.25,659.25,783.99};
    for(int i=0;i<frames;++i){
        double v=0;
        for(int n=0;n<3;++n){
            const double t=double(i)/rate-n*.14;
            if(t>=0)v+=std::sin(6.283185307*notes[n]*t)*std::exp(-t*5)*qMin(1.,t*200);
        }
        out<<qint16(v*9000*qMin(1.,double(frames-i)/1200));
    }
    return wave;
}
// One alert at a time: media, then its speech, then the next one.
class Director {
    QList<Cue> queue;
    Cue current;
    bool running=false,spoken=false;
    qint64 started=0,speechAt=0,resting=0;
    int serial=0;
public:
    struct Stage {
        std::function<bool(const Cue &)> play;        // false: no alert source on air
        std::function<void()> close;
        std::function<bool()> mediaOver;
        std::function<bool(const QString &,const QString &)> say;   // text, id
        std::function<bool(const QString &)> talking;
    } stage;
    bool together=false,fanfare=true;
    QString chimeFile,problem;
    int waiting() const {return int(queue.size())+(running?1:0);}
    void add(Cue cue){
        if(queue.size()>=100)return;
        if(fanfare&&cue.media.isEmpty()&&cue.sound.isEmpty())cue.sound=chimeFile;
        for(auto *file:{&cue.media,&cue.sound})
            if(!file->isEmpty()&&!QFileInfo::exists(*file)){problem=QStringLiteral("Файл уведомления не найден • ")+QFileInfo(*file).fileName();file->clear();}
        if(cue.text.isEmpty()&&cue.media.isEmpty()&&cue.sound.isEmpty())return;
        cue.serial=++serial;queue.append(cue);
    }
    void skip(){if(running){stage.close();running=false;}}
    void clear(){queue.clear();skip();}
    void tick(qint64 now){
        const auto id=[this]{return "alert:"+QString::number(current.serial);};
        if(!running){
            if(queue.isEmpty()||now<resting)return;
            current=queue.takeFirst();running=true;spoken=!current.speak||current.text.isEmpty();started=now;speechAt=0;
            if(!stage.play(current))problem=QStringLiteral("Добавьте KR4V3R Alerts на активную сцену");
            else if(problem.startsWith(QStringLiteral("Добавьте")))problem.clear();
        }
        const bool media=stage.mediaOver()||now-started>180000;
        if(!spoken&&(together||media)){spoken=true;if(stage.say(current.text,id()))speechAt=now;}
        if(now-started<qint64(current.duration)*1000||!media||!spoken)return;
        if(speechAt&&stage.talking(id())&&now-speechAt<90000)return;
        stage.close();running=false;resting=now+600;
    }
};
}
