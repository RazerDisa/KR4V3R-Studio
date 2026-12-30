#pragma once
#include <QSpinBox>
#include <QScreen>
#include <QUdpSocket>
#include <QNetworkInterface>
#include <QSslCertificate>
#include <QSslSocket>
#include <QCryptographicHash>
#include <QRandomGenerator>
#include <QElapsedTimer>
#include <QDesktopServices>
#include <QApplication>
#include <windows.h>
#include <QSet>
#include <QHostAddress>
#include <wincred.h>
namespace StudioLink {
static bool local(const QHostAddress &ip){
    if(ip.protocol()!=QAbstractSocket::IPv4Protocol)return false;
    const auto n=ip.toIPv4Address();
    return (n>>24)==10||(n>>20)==0xac1||(n>>16)==0xc0a8;
}
static QByteArray credential(QString pin,bool forget=false){
    if(!QRegularExpression("^[A-F0-9]{64}$").match(pin).hasMatch())return {};
    auto name=("KR4V3R-Link/"+pin).toStdWString();
    if(forget){CredDeleteW(name.c_str(),CRED_TYPE_GENERIC,0);return {};}
    PCREDENTIALW saved=nullptr;
    if(CredReadW(name.c_str(),CRED_TYPE_GENERIC,0,&saved)){
        QByteArray key(reinterpret_cast<const char *>(saved->CredentialBlob),int(saved->CredentialBlobSize));
        CredFree(saved);
        return key.size()==64?key:QByteArray{};
    }
    QByteArray bytes;
    for(int i=0;i<8;i++){
        auto value=QRandomGenerator::system()->generate();
        bytes.append(reinterpret_cast<const char *>(&value),sizeof(value));
    }
    auto key=bytes.toHex();
    CREDENTIALW item{};
    item.Type=CRED_TYPE_GENERIC;item.Persist=CRED_PERSIST_LOCAL_MACHINE;item.TargetName=name.data();
    item.CredentialBlobSize=DWORD(key.size());item.CredentialBlob=reinterpret_cast<LPBYTE>(key.data());
    return CredWriteW(&item,0)?key:QByteArray{};
}
static bool isNdi(obs_source_t *src){
    return src&&QByteArray(obs_source_get_unversioned_id(src))=="ndi_source";
}
// Follow visible groups and nested scenes without querying game-capture hooks.
static bool visible(obs_scene_t *scene,obs_source_t *target){
    struct Search {
        obs_source_t *wanted;
        QSet<obs_scene_t *> visited;
        bool found=false;
        void walk(obs_scene_t *node){
            if(!node||visited.contains(node))return;
            visited.insert(node);
            obs_scene_enum_items(node,[](obs_scene_t *,obs_sceneitem_t *item,void *data){
                auto &search=*static_cast<Search *>(data);
                auto *child=obs_sceneitem_get_source(item);
                if(!child||!obs_sceneitem_visible(item)||!obs_source_enabled(child))return true;
                if(child==search.wanted)search.found=true;
                else search.walk(obs_sceneitem_is_group(item)?obs_sceneitem_group_get_scene(item):obs_scene_from_source(child));
                return !search.found;
            },this);
        }
    };
    Search search{target,{},false};search.walk(scene);return search.found;
}
static bool available(){
    const char *id=nullptr;
    for(size_t i=0;obs_enum_input_types(i,&id);++i)if(QByteArray(id)=="ndi_source")return true;
    return false;
}
static bool validGame(const QJsonObject &m){
    const auto exe=m.value("exe").toString(),title=m.value("title").toString();
    return m.value("kind")=="game"&&exe.size()<=120&&exe.endsWith(".exe",Qt::CaseInsensitive)&&
        !exe.contains('/')&&!exe.contains('\\')&&!title.trimmed().isEmpty()&&title.size()<=100&&
        QRegularExpression("^[0-9]{0,15}$").match(m.value("gameId").toString()).hasMatch();
}
class Link final : public QObject {
public:
    const QString root=QCoreApplication::applicationDirPath()+"/../../";
    QSettings prefs{root+"config/studio-link.ini",QSettings::IniFormat};
    QSslSocket net;
    QTimer tick;
    QElapsedTimer age,attempt,actionTime;
    QByteArray buffer;
    QString host,pin,code,source,notice;
    QJsonObject sample;
    bool enabled=false,ready=false,verified=false,fixture=false,locked=false;
    quint16 port=46973;
    std::function<void(int)> command;
    QElapsedTimer probe;
    int rtt = -1;
    QString quality() const {
        if(!fresh())return notice;
        if(rtt<0)return notice+QStringLiteral(" • RTT —");
        const auto level=rtt<80?QStringLiteral("хорошая связь"):rtt<200?QStringLiteral("повышенная задержка"):QStringLiteral("большая задержка");
        return notice+QStringLiteral(" • Link %1 мс • %2").arg(rtt).arg(level);
    }
    void clear(){
        probe.invalidate();rtt=-1;
        ready=false;verified=false;sample=QJsonObject{};buffer.clear();age.invalidate();
    }
    void disconnectNow(){
        enabled=false;net.abort();clear();attempt.invalidate();code.clear();locked=false;
    }
    bool fresh()const{return enabled&&ready&&age.isValid()&&age.elapsed()<=4200;}
    void reject(QString reason){
        locked=true;notice=reason;net.abort();clear();
    }
    void receive(const QJsonObject &msg){
        const auto kind=msg.value("kind").toString();
        if(kind=="pong"){
            if(probe.isValid()){
                rtt=int(probe.elapsed());
                probe.invalidate();
            }
            return;
        }
        if(kind=="key"){
            const int slot=msg.value("slot").toInt(-1);
            if(fresh()&&command&&slot>=0&&slot<4&&(!actionTime.isValid()||actionTime.elapsed()>500)){
                actionTime.start();command(slot);
            }
            return;
        }
        if(!validGame(msg)&&kind!="desktop"&&kind!="unknown")return;
        if(!ready&&!fixture){
            prefs.setValue("enabled",true);prefs.setValue("host",host);prefs.setValue("pin",pin);prefs.sync();
        }
        ready=true;sample=msg;age.start();
        if(verified&&msg.value("probe").toBool()&&!probe.isValid()){
            probe.start();net.write("?",1);
        }
        notice=kind=="game"?QStringLiteral("Игра • ")+msg.value("title").toString():
            kind=="desktop"?QStringLiteral("Рабочий стол"):QStringLiteral("Активное окно неизвестно • категория сохранена");
    }
    void pulse(){
        if(!enabled||locked)return;
        if(net.state()!=QAbstractSocket::UnconnectedState){
            if((ready&&!fresh())||(!ready&&attempt.isValid()&&attempt.elapsed()>60000)){
                net.abort();clear();
            }
            return;
        }
        if(attempt.isValid()&&attempt.elapsed()<5000)return;
        if(!QSslSocket::supportsSsl()){reject(QStringLiteral("Нет поддержки TLS в этой сборке"));return;}
        if(!local(QHostAddress(host))&&!(fixture&&host=="127.0.0.1")){reject(QStringLiteral("Нужен локальный IPv4"));return;}
        clear();attempt.start();notice=QStringLiteral("Соединение с ")+host;
        net.connectToHostEncrypted(host,port);
    }
    explicit Link(QObject *parent):QObject(parent){
        host=prefs.value("host").toString();pin=prefs.value("pin").toString();source=prefs.value("source").toString();
        enabled=prefs.value("enabled",false).toBool()&&pin.size()==64;
        notice=QStringLiteral("Link выключен");
        // A self-signed local identity is pinned before any application data is exchanged.
        net.setPeerVerifyMode(QSslSocket::VerifyNone);
        net.setProtocol(QSsl::TlsV1_2OrLater);net.setReadBufferSize(8192);
        connect(&net,&QSslSocket::encrypted,this,[this](){
            const auto cert=net.peerCertificate();
            const auto digest=QString::fromLatin1(cert.digest(QCryptographicHash::Sha256).toHex().toUpper());
            if(cert.isNull()||digest.size()!=64||cert.expiryDate()<QDateTime::currentDateTimeUtc()||
                (!pin.isEmpty()?digest!=pin:(code.size()!=12||!digest.startsWith(code)))){
                reject(QStringLiteral("Код или сертификат Link не совпал. Проверьте игровой ПК."));return;
            }
            pin=digest;code.clear();
            const auto token=fixture?QByteArray(64,'f'):credential(pin);
            if(token.size()!=64){reject(QStringLiteral("Не удалось сохранить сопряжение в Windows"));return;}
            verified=true;notice=QStringLiteral("Подтвердите адрес Studio в окне Link на игровом ПК");
            net.write(token);
        });
        connect(&net,&QSslSocket::readyRead,this,[this](){
            if(!verified||!net.isEncrypted())return;
            buffer+=net.readAll();
            if(buffer.size()>8192){net.abort();return;}
            while(buffer.contains('\n')){
                const int i=int(buffer.indexOf('\n'));
                auto line=buffer.left(i);buffer.remove(0,i+1);
                if(line.size()<=2048)receive(QJsonDocument::fromJson(line).object());
            }
        });
        connect(&net,&QSslSocket::disconnected,this,[this](){
            if(enabled&&!locked)notice=QStringLiteral("Связь потеряна • повторное подключение");
            clear();
        });
        connect(&net,&QSslSocket::errorOccurred,this,[this](QAbstractSocket::SocketError){
            if(enabled&&!locked)notice=QStringLiteral("Link недоступен • ")+net.errorString();
        });
        connect(&tick,&QTimer::timeout,this,[this](){pulse();});tick.start(500);
        connect(qApp,&QCoreApplication::aboutToQuit,this,[this](){tick.stop();disconnectNow();});
    }
    // Return false for a missing transmitter. Never turn a network outage into Just Chatting.
    bool route(const QSet<QString> &visible,QJsonObject &match)const{
        if(!enabled||source.isEmpty()||!match.value("sceneCategory").toObject().isEmpty())return true;
        if(!visible.contains(source)){
            if(!fixture){
                OBSSourceAutoRelease src=obs_get_source_by_uuid(source.toUtf8().constData());
                if(!isNdi(src))return false;
            }
            return true;
        }
        if(!fixture){
            OBSSourceAutoRelease src=obs_get_source_by_uuid(source.toUtf8().constData());
            if(!isNdi(src))return false;
            const auto frame=studio_video_arrival(src);
            if(!frame||os_gettime_ns()/1000000>frame+2500||!obs_source_active(src)||!obs_source_get_width(src)||!obs_source_get_height(src))return false;
        }
        if(!fresh()||sample.value("kind")=="unknown")return false;
        if(sample.value("kind")=="desktop")match={{"exe","#link-desktop"},{"desktop",true}};
        else if(validGame(sample)){
            const auto id=sample.value("gameId").toString();
            match={{"exe","#link:"+sample.value("exe").toString().toLower()+":"+id+":"+sample.value("title").toString()},
                {"title",sample.value("title")},{"remote",true},{"source",QStringLiteral("KR4V3R Link")}};
            match["linkTag"]=match.value("exe");
            if(id.isEmpty())match["exe"]=sample.value("exe").toString().toLower();
            if(!id.isEmpty())match["sceneCategory"]=QJsonObject{{"id",id},{"name",sample.value("title")}};
        }else return false;
        return true;
    }
};
static Link &link(){static auto *instance=new Link(qApp);return *instance;}
}
