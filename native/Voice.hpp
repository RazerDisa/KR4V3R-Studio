#pragma once
#include <QComboBox>
#include <QLineEdit>
#include <QRegularExpression>
#include <QTimer>
#include <QLabel>
#include <QSettings>
#include <QGridLayout>
#include <QCheckBox>
#include <QPushButton>
#include <QMutex>
#include <QElapsedTimer>

namespace StudioEngine {
class VoiceCapture final : public QObject {
    QProcess decoder;
    QMutex guard;
    QByteArray pending, outgoing;
    obs_source_t *source=nullptr;
    QPointer<QProcess> service;
    QLabel *status;
    QString keyword, uuid;
    bool enabled=false, ready=false, failed=false, unknown=false;
    QElapsedTimer cooldown;

    static void audio(void *ctx, obs_source_t *, const audio_data *data, bool muted)
    {
        auto &self=*static_cast<VoiceCapture *>(ctx);
        if(muted || !data || !data->data[0] || !self.guard.tryLock())return;
        if(self.pending.size()<48000 && data->frames<=16384){
            const auto *left=reinterpret_cast<const float *>(data->data[0]);
            const auto *right=reinterpret_cast<const float *>(data->data[1]);
            for(uint32_t n=0;n<data->frames;++n){
                const float v=right?(left[n]+right[n])*0.5f:left[n];
                const auto pcm=static_cast<qint16>(qBound(-1.f,v,1.f)*32767.f);
                self.pending.append(reinterpret_cast<const char *>(&pcm),2);
            }
        }
        self.guard.unlock();
    }
    bool live() const
    {
        if(standalone())return enabled&&!automation().account.isEmpty()&&obs_frontend_streaming_active();
        return enabled && service && panel.data()==service.data() && service->state()==QProcess::Running &&
               !service->property("stopping").toBool() && obs_frontend_streaming_active();
    }
    bool usable() const
    {
        return source && !obs_source_removed(source) && obs_source_active(source) &&
               obs_source_enabled(source) && !obs_source_muted(source);
    }
    void stop()
    {
        ready=false;
        if(source){
            obs_source_remove_audio_capture_callback(source,audio,this);
            obs_source_release(source);
            source=nullptr;
        }
        pending.clear();
        if(decoder.state()!=QProcess::NotRunning)decoder.kill();
    }
    void tick()
    {
        if(!enabled && !source)return;
        if(!live() || failed || (source && !usable())){
            stop();
            status->setText(!enabled?QStringLiteral("Голосовые клипы выключены"):
                unknown?QStringLiteral("Слова нет в словаре. Снимите галочку и выберите другое слово"):
                failed?QStringLiteral("Ошибка распознавания. Выключите и включите функцию"):
                !panel&&!standalone()?QStringLiteral("Запустите Stream Panel"):standalone()&&automation().account.isEmpty()?QStringLiteral("Подключите Twitch"):
                !live()?QStringLiteral("Ожидание эфира"):QStringLiteral("Микрофон недоступен или выключен"));
            return;
        }
        if(!source){
            if(decoder.state()!=QProcess::NotRunning)return;
            obs_audio_info info{};
            if(!obs_get_audio_info(&info))return;
            source=obs_get_source_by_uuid(uuid.toUtf8().constData());
            if(!usable() || QByteArray(obs_source_get_unversioned_id(source))!="wasapi_input_capture"){
                if(source)obs_source_release(source);
                source=nullptr;
                status->setText(QStringLiteral("Выберите активный микрофон"));
                return;
            }
            obs_source_add_audio_capture_callback(source,audio,this);
            status->setText(QStringLiteral("Загрузка русской модели…"));
            decoder.start(QCoreApplication::applicationDirPath()+"/studio-runtime.exe",QStringList{"voice",QString::number(info.samples_per_sec),keyword});
            return;
        }
        if(!ready)return;
        outgoing.clear();
        {
            QMutexLocker<QMutex> lock(&guard);
            outgoing.swap(pending);
        }
        if(!outgoing.isEmpty() && decoder.bytesToWrite()<48000)decoder.write(outgoing);
        if(cooldown.isValid() && cooldown.elapsed()>15000){
            cooldown.invalidate();
            status->setText(QStringLiteral("Слушаю • «%1»").arg(keyword));
        }
    }
public:
    VoiceCapture(QProcess *worker,QLabel *label,const QString &dir):QObject(worker),service(worker),status(label)
    {
        pending.reserve(81920);
        outgoing.reserve(81920);
        decoder.setWorkingDirectory(dir+"voice/");
        decoder.setStandardErrorFile(QProcess::nullDevice());
        connect(&decoder,&QProcess::errorOccurred,this,[this](QProcess::ProcessError){if(source)failed=true;});
        connect(&decoder,&QProcess::finished,this,[this](int,QProcess::ExitStatus){if(source)failed=true;});
        connect(&decoder,&QProcess::readyReadStandardOutput,this,[this](){
            while(decoder.canReadLine()){
                const auto line=decoder.readLine().trimmed();
                if(!live() || !usable())continue;
                if(line=="UNKNOWN"){unknown=true;failed=true;}
                else if(line=="READY"){
                    ready=true;
                    status->setText(QStringLiteral("Слушаю • «%1»").arg(keyword));
                }else if(line.startsWith("CLIP") && ready && (!cooldown.isValid() || cooldown.elapsed()>=15000)){
                    cooldown.start();
                    if(standalone())automation().requestClip(QString::fromUtf8(line.mid(5)),"voice");else send(service,{{"event","StudioVoiceClip"},{"data",QJsonObject{{"word",keyword}}}});
                    status->setText(QStringLiteral("Команда отправлена • пауза 15 с"));
                }
            }
        });
        auto *timer=new QTimer(this);
        connect(timer,&QTimer::timeout,this,[this](){tick();});
        timer->start(100);
        connect(qApp,&QCoreApplication::aboutToQuit,this,[this,timer](){timer->stop();stop();});
    }
    ~VoiceCapture() override {stop();}
    void configure(bool on,const QString &id,const QString &word)
    {
        stop();
        enabled=on;
        if(!on)status->setText(QStringLiteral("Голосовые клипы выключены"));
        uuid=id;
        keyword=word;
        failed=false;
        unknown=false;
    }
};
}
