#include <QSpinBox>
#include <QFileDialog>
#include <QListWidget>
namespace StudioLibrary {
static void install(){
    obs_source_info info{};
    info.id="kr4v3r_library"; info.type=OBS_SOURCE_TYPE_INPUT; info.output_flags=OBS_SOURCE_AUDIO;
    info.get_name=[](void *)->const char *{return "KR4V3R Music (Local)";};
    info.create=[](obs_data_t *,obs_source_t *src)->void *{return src;};
    info.destroy=[](void *){};
    obs_register_source(&info);
}
static obs_source_t *lookup(QSettings *prefs){
    auto id=prefs->value("library/source").toString().toUtf8();
    if(id.isEmpty())return nullptr;
    auto *src=obs_get_source_by_uuid(id.constData());
    if(src && (obs_source_removed(src)||QByteArray(obs_source_get_unversioned_id(src))!="kr4v3r_library")){
        obs_source_release(src);return nullptr;
    }
    return src;
}
// Only decoded audio reaches the public mixer. No file path or cover is saved in scenes.
struct Player final: QObject {
    obs_source_t *target=nullptr,*decoder=nullptr;
    obs_audio_info info{};
    QString title;
    std::atomic<bool> audible{false};
    QJsonObject pending;
    explicit Player(QObject *parent):QObject(parent){
        connect(qApp,&QCoreApplication::aboutToQuit,this,[this](){stop();});
    }
    ~Player() override {stop();}
    static void capture(void *data,obs_source_t *,const audio_data *buf,bool muted){
        auto *p=static_cast<Player *>(data);
        if(muted||!buf||!buf->data[0]||!obs_source_active(p->target))return;
        obs_source_audio out{};
        out.format=AUDIO_FORMAT_FLOAT_PLANAR;
        out.samples_per_sec=p->info.samples_per_sec;out.speakers=p->info.speakers;
        out.timestamp=buf->timestamp;out.frames=buf->frames;
        for(size_t i=0;i<MAX_AV_PLANES;i++)out.data[i]=buf->data[i];
        obs_source_output_audio(p->target,&out);
        p->audible.store(true);
    }
    void stop(){
        if(decoder){
            obs_source_remove_audio_capture_callback(decoder,capture,this);
            obs_source_dec_active(decoder);
            obs_source_release(decoder);decoder=nullptr;
        }
        if(target){obs_source_release(target);target=nullptr;}
    }
    bool play(QSettings *prefs,const QString &path){
        stop();
        if(!QFileInfo(path).isFile()||!obs_get_audio_info(&info))return false;
        audible.store(false);
        target=lookup(prefs);
        if(!target)return false;
        OBSDataAutoRelease cfg=obs_data_create();
        obs_data_set_bool(cfg,"is_local_file",true);
        obs_data_set_bool(cfg,"restart_on_activate",true);
        obs_data_set_bool(cfg,"close_when_inactive",true);
        obs_data_set_string(cfg,"local_file",path.toUtf8().constData());
        decoder=obs_source_create_private("ffmpeg_source","Studio Library Decoder",cfg);
        if(!decoder){stop();return false;}
        obs_source_set_audio_mixers(decoder,0);
        obs_source_add_audio_capture_callback(decoder,capture,this);
        obs_source_inc_active(decoder);
        title=QFileInfo(path).completeBaseName();
        return true;
    }
};
}
