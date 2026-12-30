#include <sapi.h>
#include <QtEndian>
#include <wrl/client.h>
#include <QThreadPool>
#include <QQueue>
#include <QRandomGenerator>
#pragma comment(lib,"sapi.lib")
#pragma comment(lib,"ole32.lib")
namespace StudioSpeech {
using Microsoft::WRL::ComPtr;
struct Apartment {
    HRESULT result=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    ~Apartment(){if(SUCCEEDED(result))CoUninitialize();}
};
static QStringList voices(const QString &wanted={},ISpVoice *speaker=nullptr){
    Apartment com;
    QStringList names;
    ComPtr<ISpObjectTokenCategory> category;
    ComPtr<IEnumSpObjectTokens> entries;
    if(FAILED(CoCreateInstance(CLSID_SpObjectTokenCategory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(category.GetAddressOf())))||
       FAILED(category->SetId(SPCAT_VOICES,FALSE))||FAILED(category->EnumTokens(nullptr,nullptr,&entries)))return names;
    ComPtr<ISpObjectToken> token;
    while(entries->Next(1,token.ReleaseAndGetAddressOf(),nullptr)==S_OK){
        wchar_t *title=nullptr;
        if(SUCCEEDED(token->GetStringValue(nullptr,&title))&&title){
            const auto name=QString::fromWCharArray(title);CoTaskMemFree(title);
            names.append(name);
            if(speaker&&name==wanted){speaker->SetVoice(token.Get());break;}
        }
    }
    return names;
}
static QByteArray pcm(const QString &text,const QString &voice,int seconds,int volume,int rate=0){
    Apartment com;
    ComPtr<ISpVoice> speaker;
    ComPtr<ISpStream> stream;
    ComPtr<IStream> memory;
    WAVEFORMATEX fmt{WAVE_FORMAT_PCM,1,24000,48000,2,16,0};
    if(FAILED(CoCreateInstance(CLSID_SpVoice,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(speaker.GetAddressOf())))||
       FAILED(CoCreateInstance(CLSID_SpStream,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(stream.GetAddressOf())))||
       FAILED(CreateStreamOnHGlobal(nullptr,TRUE,&memory))||
       FAILED(stream->SetBaseStream(memory.Get(),SPDFID_WaveFormatEx,&fmt))||
       FAILED(speaker->SetOutput(stream.Get(),FALSE)))return {};
    voices(voice,speaker.Get());
    if(rate)speaker->SetRate(qBound(-10,rate/10,10));
    speaker->SetVolume(static_cast<USHORT>(qBound(0,volume,100)));
    if(FAILED(speaker->Speak(text.left(500).toStdWString().c_str(),SPF_IS_NOT_XML,nullptr)))return {};
    LARGE_INTEGER zero{};
    if(FAILED(memory->Seek(zero,STREAM_SEEK_SET,nullptr)))return {};
    QByteArray result(48000*qBound(1,seconds,120),0);
    ULONG n=0;
    if(FAILED(memory->Read(result.data(),ULONG(result.size()),&n)))return {};
    result.resize(n-n%2);return result;
}
static const QMap<QString,QString> &silero(){
    static const QMap<QString,QString> ids{
        {QStringLiteral("Айдар"),"aidar"},{QStringLiteral("Бая"),"baya"},{QStringLiteral("Ксения"),"kseniya"},
        {QStringLiteral("Ксения 2"),"xenia"},{QStringLiteral("Евгений"),"eugene"}};
    return ids;
}
static QString modelDir(){return qEnvironmentVariable("LOCALAPPDATA")+"/KR4V3R-Silero/";}
static QString workerPath(){return QCoreApplication::applicationDirPath()+"/../../services/panel/lib/tts/silero-worker.py";}
static bool nativeModel(){
    return QFileInfo::exists(QCoreApplication::applicationDirPath()+"/../../services/silero/kr-voice.dll")&&
           QFileInfo::exists(qEnvironmentVariable("LOCALAPPDATA")+"/KR4V3R-Voices/v4.jit");
}
static bool modelInstalled(){
    if(nativeModel())return true;
    return QFileInfo::exists(modelDir()+"Scripts/python.exe")&&QFileInfo::exists(modelDir()+"v4_ru.pt")&&QFileInfo::exists(workerPath());
}
static QByteArray decodeSpeech(const QByteArray &wave,int seconds,int volume){
    if(wave.size()<46||!wave.startsWith("RIFF")||wave.mid(8,8)!="WAVEfmt "||wave.mid(36,4)!="data"||
       qFromLittleEndian<quint32>(wave.constData()+24)!=24000||qFromLittleEndian<quint16>(wave.constData()+22)!=1||
       qFromLittleEndian<quint16>(wave.constData()+34)!=16||qFromLittleEndian<quint16>(wave.constData()+20)!=1)return {};
    const auto length=qFromLittleEndian<quint32>(wave.constData()+40);
    if(length>quint32(wave.size()-44)||length%2)return {};
    auto bytes=wave.mid(44,qMin(length,quint32(qBound(1,seconds,120)*48000)));
    auto *data=bytes.data();
    for(qsizetype i=0;i<bytes.size();i+=2)
        qToLittleEndian<qint16>(qint16(int(qFromLittleEndian<qint16>(data+i))*qBound(0,volume,100)/100),data+i);
    return bytes;
}
// The phrase being read, for the text source on the stream. Written by the main thread, drawn by the renderer.
struct Caption {
    QMutex guard;
    QString text;
    quint64 revision=0;
    void show(const QString &value){QMutexLocker lock(&guard);if(text==value)return;text=value;++revision;}
};
static Caption &caption(){static Caption instance;return instance;}
// Two short soft notes before a message, 24 kHz mono.
static QByteArray chime(int volume){
    QByteArray out(24000/100*32*2,0);
    auto *data=reinterpret_cast<qint16 *>(out.data());
    const int total=int(out.size()/2),half=total/2;
    for(int i=0;i<total;++i){
        const int at=i%half;
        const double fade=qMin(1.,at/240.)*std::exp(-at/1400.);
        data[i]=qint16(std::sin(6.283185307*(i<half?880.:1174.66)*at/24000.)*fade*7000.*qBound(0,volume,100)/100.);
    }
    return out;
}
struct Player {
    QProcess neural,online;
    std::function<StudioVoices::Pick(QString)> resolve;                          // name and effect of a voice
    std::function<QJsonObject(StudioVoices::Pick,QString)> request;              // job for the online voices
    std::function<bool()> hold;                                                  // the streamer is talking
    std::function<QStringList()> more;
    QStringList local;
    QString currentEffect,currentText;
    int rate=0,onlineJob=0,onlineEpoch=-1;
    bool signal=false;
    QTimer watchdog,idle;
    int submitted=-1;
    QStringList windowsVoices;
    void refresh(){
        local=windowsVoices;
        if(modelInstalled())local.append(silero().keys());
        available=more?more():local;
    }
    void ready(const QByteArray &data){samples=StudioVoices::applyEffect(data,currentEffect).left(qsizetype(qBound(1,limit,120)+3)*48000);offset=0;timestamp=0;
        if(samples.isEmpty())return;
        if(signal&&!currentId.startsWith("alert:"))samples.prepend(chime(volume));
        caption().show(currentText);}
    void windows(const QString &text,const QString &voice,const QString &problem={}){
        QThreadPool::globalInstance()->start([this,text,voice,problem,duration=limit,vol=volume,speed=rate,ticket=epoch](){
            const auto data=pcm(text,voice,duration,vol,speed);
            QMetaObject::invokeMethod(&clock,[this,ticket,data,problem](){
                busy=false;
                if(ticket!=epoch)return;
                ready(data);
                error=data.isEmpty()?QStringLiteral("Проверьте голоса Windows"):problem;
            },Qt::QueuedConnection);
        });
    }
    void onlineFailed(const QString &problem){
        if(onlineEpoch<0)return;
        const bool same=onlineEpoch==epoch;
        onlineEpoch=-1;onlineWatch.stop();
        if(same)windows(currentText,{},problem);else busy=false;
    }
    void receiveOnline(const QJsonObject &reply){
        if(onlineEpoch<0||reply.value("id").toInt()!=onlineJob)return;
        QByteArray data;
        for(const auto part:reply.value("data").toArray()){
            const auto file=QByteArray::fromBase64(part.toString().toLatin1());
            data+=file.startsWith("RIFF")?StudioVoices::wave(file):StudioVoices::mp3(file);
        }
        if(data.isEmpty()){onlineFailed(reply.value("error").toString(QStringLiteral("Звук не распознан"))+QStringLiteral(" • прочитано голосом Windows"));return;}
        const bool same=onlineEpoch==epoch;
        onlineEpoch=-1;onlineWatch.stop();busy=false;
        if(!same)return;
        ready(StudioVoices::scaled(data,volume));
        const auto note=reply.value("note").toString();
        error=note.isEmpty()?QString():note+QStringLiteral(" • прочитано через ")+(reply.value("engine")=="azure"?"Azure":"Google");
    }
    void speakOnline(QJsonObject job){
        onlineEpoch=epoch;job["id"]=++onlineJob;
        if(online.state()==QProcess::NotRunning)online.start(QCoreApplication::applicationDirPath()+"/studio-runtime.exe",QStringList{"speech"});
        onlineWatch.start(60000);
        online.write(QJsonDocument(job).toJson(QJsonDocument::Compact)+'\n');
    }
    QTimer onlineWatch;
    void failed(){
        watchdog.stop();
        if(submitted<0)return;
        if(submitted==epoch)error=QStringLiteral("Silero не ответил. Проверьте установку модели.");
        submitted=-1;busy=false;
    }
    void synthesize(const QPair<QString,QString> &job){
        idle.stop();
        if(!modelInstalled()){busy=false;error=QStringLiteral("Установите голоса Silero");return;}
        submitted=epoch;
        watchdog.start(90000);
        if(neural.state()==QProcess::NotRunning){
            if(nativeModel())neural.start(QCoreApplication::applicationDirPath()+"/studio-runtime.exe",QStringList{"silero"});
            else neural.start(modelDir()+"Scripts/python.exe",QStringList{"-I","-u",workerPath()});
        }
        const QJsonObject req{{"text",job.first},{"voice",silero().value(job.second)},{"seconds",limit}};
        if(neural.write(QJsonDocument(req).toJson(QJsonDocument::Compact)+'\n')<0)failed();
    }
    struct Utterance {QString text,voice,id,user;qint64 after;};
    QQueue<Utterance> queue;
    QString currentId,currentUser;
    int capacity=30;
    void moderate(QString id,QString login,bool all){
        auto matches=[&](QString msg,QString user){
            return !user.isEmpty()&&(all||(!id.isEmpty()&&id==msg)||(!login.isEmpty()&&login==user));
        };
        for(int i=int(queue.size())-1;i>=0;--i)
            if(matches(queue.at(i).id,queue.at(i).user))queue.removeAt(i);
        if(matches(currentId,currentUser))stop(false);
    }
    QByteArray samples;
    QStringList available;
    QString error;
    bool paused=false,busy=false;
    int offset=0,limit=20,volume=80,epoch=0;
    uint64_t timestamp=0;
    QTimer clock;
    static QString output(){
        QString name;
        obs_enum_sources([](void *ctx,obs_source_t *src){
            if(QByteArray(obs_source_get_unversioned_id(src))=="kr4v3r_tts"&&obs_source_active(src)){
                *static_cast<QString *>(ctx)=QString::fromUtf8(obs_source_get_name(src));return false;
            }
            return true;
        },&name);
        return name;
    }
    void stop(bool clear){
        caption().show({});
        ++epoch;currentId.clear();currentUser.clear();samples.clear();offset=0;timestamp=0;
        if(clear)queue.clear();
    }
    void enqueue(QString text,QString voice,QString id={},QString user={},int delay=0,bool first=false){
        const Utterance next{text.trimmed().left(500),voice,id,user,QDateTime::currentMSecsSinceEpoch()+qint64(delay)*1000};
        // Alerts are never dropped because the chat has filled the queue.
        if(!next.text.isEmpty()&&(queue.size()<capacity||id.startsWith("alert:"))){if(first)queue.prepend(next);else queue.enqueue(next);}
        if(!clock.isActive())clock.start(20);
    }
    bool pending(const QString &id) const {
        for(const auto &item:queue)if(item.id==id)return true;
        return currentId==id&&(busy||!samples.isEmpty());
    }
    void tick(){
        if(busy||paused)return;
        if(samples.isEmpty()&&queue.isEmpty()){clock.stop();return;}
        const auto name=output();
        if(name.isEmpty()){stop(true);error=QStringLiteral("Добавьте KR4V3R TTS на активную сцену");return;}
        if(samples.isEmpty()){
            if(queue.head().after>QDateTime::currentMSecsSinceEpoch())return;
            if(hold&&!queue.head().id.startsWith("alert:")&&hold())return;
            busy=true;
            const auto msg=queue.dequeue();
            currentId=msg.id;currentUser=msg.user;
            StudioVoices::Pick pick;
            if(resolve)pick=resolve(msg.voice);
            currentEffect=pick.effect;currentText=msg.text;
            if(const auto task=request?request(pick,msg.text):QJsonObject{};!task.isEmpty()){speakOnline(task);return;}
            const auto job=qMakePair(msg.text,pick.ok()?pick.name.section('+',0,0):msg.voice);
            if(silero().contains(job.second)){synthesize(job);return;}
            windows(job.first,job.second);
            return;
        }
        OBSSourceAutoRelease src=obs_get_source_by_name(name.toUtf8().constData());
        if(!src||QByteArray(obs_source_get_unversioned_id(src))!="kr4v3r_tts")return;
        const auto now=os_gettime_ns();
        if(!timestamp||now>timestamp+100000000ULL)timestamp=now;
        if(timestamp>now+30000000ULL)return;
        obs_source_audio out{};
        out.samples_per_sec=24000;out.format=AUDIO_FORMAT_16BIT;out.speakers=SPEAKERS_MONO;
        out.frames=uint32_t(qMin(480,(int(samples.size())-offset)/2));
        out.data[0]=reinterpret_cast<const uint8_t *>(samples.constData()+offset);out.timestamp=timestamp;
        obs_source_output_audio(src,&out);
        timestamp+=uint64_t(out.frames)*1000000000ULL/24000;
        offset+=int(out.frames)*2;
        if(offset>=samples.size()){samples.clear();offset=0;caption().show({});}
    }
    Player(){
        watchdog.setSingleShot(true);idle.setSingleShot(true);
        neural.setStandardErrorFile(QProcess::nullDevice());
        QObject::connect(&idle,&QTimer::timeout,&clock,[this](){if(submitted<0)neural.kill();});
        QObject::connect(&watchdog,&QTimer::timeout,&clock,[this](){neural.kill();failed();});
        QObject::connect(&neural,&QProcess::errorOccurred,&clock,[this](QProcess::ProcessError){failed();});
        QObject::connect(&neural,&QProcess::finished,&clock,[this](int,QProcess::ExitStatus){failed();});
        QObject::connect(&neural,&QProcess::readyReadStandardOutput,&clock,[this](){
            while(neural.canReadLine()){
                auto line=neural.readLine().trimmed();
                if(submitted<0)continue;
                watchdog.stop();idle.start(180000);
                if(submitted==epoch){
                    ready(decodeSpeech(QByteArray::fromBase64(line),limit,volume));
                    error=samples.isEmpty()?QStringLiteral("Silero не смог озвучить фразу"):QString();
                }
                submitted=-1;busy=false;
            }
        });
        QObject::connect(qApp,&QCoreApplication::aboutToQuit,&clock,[this](){neural.kill();online.kill();});
        onlineWatch.setSingleShot(true);
        QObject::connect(&onlineWatch,&QTimer::timeout,&clock,[this](){online.kill();onlineFailed(QStringLiteral("Онлайн-голос не ответил • прочитано голосом Windows"));});
        QObject::connect(&online,&QProcess::errorOccurred,&clock,[this](QProcess::ProcessError){onlineFailed(QStringLiteral("Синтез остановлен • прочитано голосом Windows"));});
        online.setStandardErrorFile(QProcess::nullDevice());
        QObject::connect(&online,&QProcess::readyReadStandardOutput,&clock,[this](){while(online.canReadLine())receiveOnline(QJsonDocument::fromJson(online.readLine()).object());});
        clock.setTimerType(Qt::PreciseTimer);QObject::connect(&clock,&QTimer::timeout,&clock,[this](){tick();});}
};
static Player &player(){static Player instance;return instance;}
static void install(){
    obs_source_info info{};
    info.id="kr4v3r_tts";info.type=OBS_SOURCE_TYPE_INPUT;info.output_flags=OBS_SOURCE_AUDIO;
    info.get_name=[](void *)->const char *{return "KR4V3R TTS";};
    info.create=[](obs_data_t *,obs_source_t *src)->void *{return src;};
    info.destroy=[](void *){};
    obs_register_source(&info);
    struct Lines final:StudioNative::Sizable {
        gs_texture_t *texture=nullptr;quint64 seen=~quint64(0);bool visible=false;std::atomic<bool> again{false};
        void resized() override {again=true;}
    };
    static constexpr QSize least{240,80},most{3840,2160};
    obs_source_info text{};
    text.id="kr4v3r_tts_text";text.type=OBS_SOURCE_TYPE_INPUT;text.output_flags=OBS_SOURCE_VIDEO;text.icon_type=OBS_ICON_TYPE_TEXT;
    text.get_name=[](void *)->const char *{return "KR4V3R TTS Text";};
    text.create=[](obs_data_t *cfg,obs_source_t *src)->void *{auto *d=new Lines;d->bind(src,least,most);d->load(cfg);return d;};
    text.get_defaults=[](obs_data_t *cfg){StudioNative::Sizable::defaults(cfg,900,200);};
    text.update=[](void *ptr,obs_data_t *cfg){auto *d=static_cast<Lines *>(ptr);d->load(cfg);d->again=true;};
    text.get_properties=[](void *){auto *props=obs_properties_create();StudioNative::Sizable::fields(props,least,most);return props;};
    text.destroy=[](void *ptr){auto *d=static_cast<Lines *>(ptr);if(d->texture){obs_enter_graphics();gs_texture_destroy(d->texture);obs_leave_graphics();}delete d;};
    text.get_width=[](void *ptr)->uint32_t{return static_cast<Lines *>(ptr)->areaWidth;};
    text.get_height=[](void *ptr)->uint32_t{return static_cast<Lines *>(ptr)->areaHeight;};
    text.video_render=[](void *ptr,gs_effect_t *){
        auto *d=static_cast<Lines *>(ptr);
        QString phrase;bool changed=false;
        {
            auto &now=caption();QMutexLocker lock(&now.guard);
            if(d->again.exchange(false)||d->seen!=now.revision){d->seen=now.revision;phrase=now.text;changed=true;}
        }
        if(changed){
            d->visible=false;
            if(!phrase.isEmpty()){
                const int w=int(d->areaWidth),h=int(d->areaHeight);const QRect area(28,16,w-56,h-32);
                QImage canvas(w,h,QImage::Format_ARGB32_Premultiplied);canvas.fill(Qt::transparent);
                QPainter p(&canvas);p.setRenderHint(QPainter::Antialiasing);
                QFont font(QStringLiteral("Segoe UI"));font.setWeight(QFont::DemiBold);
                const int flags=Qt::AlignCenter|Qt::TextWordWrap;
                QRect box;
                for(int size=38;size>=20;size-=3){font.setPixelSize(size);p.setFont(font);box=p.fontMetrics().boundingRect(area,flags,phrase);if(box.height()<=h-40&&box.width()<=area.width())break;}
                p.setPen(Qt::NoPen);p.setBrush(QColor(13,17,22,215));
                p.drawRoundedRect(box.adjusted(-24,-12,24,12).intersected(QRect(0,0,w,h)),18,18);
                p.setPen(Qt::white);p.drawText(area,flags,phrase);p.end();
                if(d->texture&&(int(gs_texture_get_width(d->texture))!=w||int(gs_texture_get_height(d->texture))!=h)){gs_texture_destroy(d->texture);d->texture=nullptr;}
                if(!d->texture)d->texture=gs_texture_create(uint32_t(w),uint32_t(h),GS_BGRA,1,nullptr,GS_DYNAMIC);
                if(d->texture){gs_texture_set_image(d->texture,canvas.constBits(),uint32_t(canvas.bytesPerLine()),false);d->visible=true;}
            }
        }
        if(d->visible)obs_source_draw(d->texture,0,0,0,0,false);
    };
    obs_register_source(&text);
}
}
