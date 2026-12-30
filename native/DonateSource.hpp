// OBS side of the donation overlay. Painting happens on the source's own thread;
// the graphics thread only uploads a finished frame, so a detailed design cannot stall the scene.
namespace StudioDonate {
static QByteArray unpack(const unsigned char *data,int size){return qUncompress(data,size);}
// Names of all designs, in the order of designParts.
static const QList<QPair<QString,QString>> &catalog(){
    static const auto list=[]{
        QList<QPair<QString,QString>> out;
        for(const auto row:QJsonDocument::fromJson(unpack(designNames,int(sizeof(designNames)))).array())out.append({row.toArray().at(0).toString(),row.toArray().at(1).toString()});
        return out;
    }();
    return list;
}
// Thousands of small strings each: a design lives only while an overlay shows it.
static StudioDesigns::Design design(const QString &id){
    const auto &names=catalog();
    for(qsizetype i=0;i<names.size();++i)if(names.at(i).first==id){
        const auto list=StudioDesigns::parse(unpack(designParts[i].data,designParts[i].size));
        if(!list.isEmpty())return list.first();
    }
    return {};
}
class Source final:public StudioNative::Sizable {
    obs_source_t *source;
    std::mutex guard;
    std::condition_variable wake;
    std::thread worker;
    bool stop=false,fresh=false;
    QString record,mode;
    QImage front;
    gs_texture_t *texture=nullptr;
    void run(){
        View view(design);
        QElapsedTimer time;time.start();
        QImage canvas;
        int still=0;
        size_t shown=0;                    // of the last picture handed over
        QJsonObject last;
        const double base=double(QDateTime::currentMSecsSinceEpoch()%100000)/1000;
        for(;;){
            QString id,kind;QSize size;
            {
                std::unique_lock<std::mutex> lock(guard);
                wake.wait_for(lock,std::chrono::milliseconds(obs_source_showing(source)&&still<60?33:200),[this]{return stop;});
                if(stop)return;
                id=record;kind=mode;size=QSize(int(areaWidth),int(areaHeight));
            }
            QJsonObject row;
            {
                auto &bus=StudioNative::feed();
                QMutexLocker lock(&bus.mutex);
                row=bus.funds.value(id);
            }
            // Hidden sources keep listening once in a while and do not paint.
            if(!obs_source_showing(source)){
                still=0;canvas=QImage();
                std::lock_guard<std::mutex> lock(guard);if(!fresh)front=QImage();
                continue;
            }
            if(row!=last){last=row;still=0;}
            if(canvas.size()!=size)canvas=QImage(size,QImage::Format_ARGB32_Premultiplied);
            if(canvas.isNull())continue;
            canvas.fill(Qt::transparent);
            {QPainter painter(&canvas);view.frame(painter,size,row,kind,base+double(time.elapsed())/1000);}
            // A design at rest is checked five times a second instead of thirty. Only this thread writes the front image.
            // The picture itself stays in the texture; its size is a part of the key.
            const auto key=qHashBits(canvas.constBits(),size_t(canvas.sizeInBytes()),size_t(size.width())*4099+size_t(size.height())+1);
            if(key==shown){
                if(still<60)++still;
                else{std::lock_guard<std::mutex> lock(guard);if(!fresh)front=QImage();}
                continue;
            }
            still=0;shown=key;
            std::lock_guard<std::mutex> lock(guard);
            front.swap(canvas);fresh=true;
        }
    }
public:
    void resized() override {std::lock_guard<std::mutex> lock(guard);wake.notify_all();}
    Source(obs_data_t *cfg,obs_source_t *src):source(src){bind(src,{160,90},{1920,1080},"width","height");update(cfg);worker=std::thread([this]{run();});}
    ~Source(){
        {std::lock_guard<std::mutex> lock(guard);stop=true;}
        wake.notify_all();worker.join();
        if(texture){obs_enter_graphics();gs_texture_destroy(texture);obs_leave_graphics();}
    }
    void update(obs_data_t *cfg){
        std::lock_guard<std::mutex> lock(guard);
        record=QString::fromUtf8(obs_data_get_string(cfg,"record"));
        mode=QString::fromUtf8(obs_data_get_string(cfg,"view"));
        load(cfg);
    }
    void render(){
        {
            std::lock_guard<std::mutex> lock(guard);
            if(fresh&&!front.isNull()){
                const auto w=uint32_t(front.width()),h=uint32_t(front.height());
                if(texture&&(gs_texture_get_width(texture)!=w||gs_texture_get_height(texture)!=h)){gs_texture_destroy(texture);texture=nullptr;}
                if(!texture)texture=gs_texture_create(w,h,GS_BGRA,1,nullptr,GS_DYNAMIC);
                if(texture)gs_texture_set_image(texture,front.constBits(),uint32_t(front.bytesPerLine()),false);
                fresh=false;
            }
        }
        if(!texture)return;
        gs_blend_state_push();
        gs_blend_function(GS_BLEND_ONE,GS_BLEND_INVSRCALPHA);
        obs_source_draw(texture,0,0,0,0,false);
        gs_blend_state_pop();
    }
};
static void install(){
    obs_source_info info{};
    info.id="kr4v3r_fund";
    info.type=OBS_SOURCE_TYPE_INPUT;
    info.output_flags=OBS_SOURCE_VIDEO;
    info.icon_type=OBS_ICON_TYPE_TEXT;
    info.get_name=[](void *)->const char *{return "KR4V3R Donate Goal";};
    info.get_defaults=[](obs_data_t *cfg){
        obs_data_set_default_string(cfg,"record","main");
        obs_data_set_default_string(cfg,"view","auto");
        obs_data_set_default_int(cfg,"width",640);
        obs_data_set_default_int(cfg,"height",300);
    };
    info.create=[](obs_data_t *cfg,obs_source_t *src)->void *{return new Source(cfg,src);};
    info.destroy=[](void *ptr){delete static_cast<Source *>(ptr);};
    info.update=[](void *ptr,obs_data_t *cfg){static_cast<Source *>(ptr)->update(cfg);};
    info.get_width=[](void *ptr)->uint32_t{return static_cast<Source *>(ptr)->areaWidth;};
    info.get_height=[](void *ptr)->uint32_t{return static_cast<Source *>(ptr)->areaHeight;};
    info.video_render=[](void *ptr,gs_effect_t *){static_cast<Source *>(ptr)->render();};
    info.get_properties=[](void *){
        auto *props=obs_properties_create();
        auto text=[](const QString &s){return s.toUtf8();};
        auto *list=obs_properties_add_list(props,"record",text(QStringLiteral("Сбор")).constData(),OBS_COMBO_TYPE_LIST,OBS_COMBO_FORMAT_STRING);
        {
            auto &bus=StudioNative::feed();
            QMutexLocker lock(&bus.mutex);
            for(auto it=bus.funds.cbegin();it!=bus.funds.cend();++it)
                obs_property_list_add_string(list,text(it.value().value("name").toString()).constData(),text(it.key()).constData());
        }
        auto *view=obs_properties_add_list(props,"view",text(QStringLiteral("Показывать")).constData(),OBS_COMBO_TYPE_LIST,OBS_COMBO_FORMAT_STRING);
        obs_property_list_add_string(view,text(QStringLiteral("Полоску и топ по очереди")).constData(),"auto");
        obs_property_list_add_string(view,text(QStringLiteral("Только полоску")).constData(),"bar");
        obs_property_list_add_string(view,text(QStringLiteral("Только топ донатеров")).constData(),"top");
        obs_properties_add_int(props,"width",text(QStringLiteral("Ширина")).constData(),160,1920,10);
        obs_properties_add_int(props,"height",text(QStringLiteral("Высота")).constData(),90,1080,10);
        return props;
    };
    obs_register_source(&info);
}
}
