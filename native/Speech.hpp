#include <sapi.h>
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
static QByteArray pcm(const QString &text,const QString &voice,int seconds,int volume){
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
    speaker->SetVolume(static_cast<USHORT>(qBound(0,volume,100)));
    if(FAILED(speaker->Speak(text.left(400).toStdWString().c_str(),SPF_IS_NOT_XML,nullptr)))return {};
    LARGE_INTEGER zero{};
    if(FAILED(memory->Seek(zero,STREAM_SEEK_SET,nullptr)))return {};
    QByteArray result(48000*qBound(1,seconds,120),0);
    ULONG n=0;
    if(FAILED(memory->Read(result.data(),ULONG(result.size()),&n)))return {};
    result.resize(n-n%2);return result;
}
struct Player {
    QQueue<QPair<QString,QString>> queue;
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
        ++epoch;samples.clear();offset=0;timestamp=0;
        if(clear)queue.clear();
    }
    void enqueue(QString text,QString voice){
        if(!text.trimmed().isEmpty()&&queue.size()<30)queue.enqueue(qMakePair(text.trimmed().left(400),voice));
        if(!clock.isActive())clock.start(20);
    }
    void tick(){
        if(busy||paused)return;
        if(samples.isEmpty()&&queue.isEmpty()){clock.stop();return;}
        const auto name=output();
        if(name.isEmpty()){stop(true);error=QStringLiteral("Добавьте KR4V3R TTS на активную сцену");return;}
        if(samples.isEmpty()){
            busy=true;
            const auto job=queue.dequeue();
            QThreadPool::globalInstance()->start([this,job,duration=limit,vol=volume,ticket=epoch](){
                const auto data=pcm(job.first,job.second,duration,vol);
                QMetaObject::invokeMethod(&clock,[this,ticket,data](){
                    busy=false;
                    if(ticket!=epoch)return;
                    samples=data;offset=0;timestamp=0;
                    error=data.isEmpty()?QStringLiteral("Проверьте голоса Windows"):QString();
                },Qt::QueuedConnection);
            });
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
        if(offset>=samples.size()){samples.clear();offset=0;}
    }
    Player(){clock.setTimerType(Qt::PreciseTimer);QObject::connect(&clock,&QTimer::timeout,&clock,[this](){tick();});}
};
static Player &player(){static Player instance;return instance;}
static void install(){
    obs_source_info info{};
    info.id="kr4v3r_tts";info.type=OBS_SOURCE_TYPE_INPUT;info.output_flags=OBS_SOURCE_AUDIO;
    info.get_name=[](void *)->const char *{return "KR4V3R TTS";};
    info.create=[](obs_data_t *,obs_source_t *src)->void *{return src;};
    info.destroy=[](void *){};
    obs_register_source(&info);
}
}
