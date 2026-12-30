// Instant donations of DonateX: a SignalR hub over WebSocket, JSON protocol. The key goes only into the Authorization header.
// Funds keeps polling as a safety net, so a broken connection never loses a donation.
namespace StudioFunds {
class Realtime final:public QObject {
    static constexpr char mark='\x1e';     // end of a SignalR message
    QNetworkAccessManager http;
    QSslSocket net;
    QTimer beat,again;
    QUrl hub;
    QString token;
    QByteArray buffer,text,expected;
    QElapsedTimer heard;
    enum {Off,Asking,Opening,Greeting,Ready} stage=Off;
    int tries=0;
    quint64 turn=0;                        // answers of an earlier attempt are ignored
    static int wait(int n){static const int list[]={2000,5000,10000,30000,60000};return list[qMin(n,4)];}
    void retry(){
        if(stage==Off)return;
        const bool was=stage==Ready;
        ++turn;stage=Asking;beat.stop();buffer.clear();text.clear();
        net.abort();
        again.start(wait(tries++));
        if(was&&onState)onState(false);
    }
    QNetworkRequest request(QUrl url) const {
        QNetworkRequest req(url);
        req.setRawHeader("Authorization","Bearer "+token.toUtf8());
        req.setHeader(QNetworkRequest::ContentTypeHeader,"text/plain;charset=UTF-8");
        req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::ManualRedirectPolicy);
        req.setTransferTimeout(15000);
        return req;
    }
    void ask(){
        if(stage==Off)return;
        stage=Asking;const auto mine=++turn;
        auto url=hub;url.setPath(hub.path()+"/negotiate");
        QUrlQuery query(hub);query.addQueryItem("negotiateVersion","1");url.setQuery(query);
        auto *reply=http.post(request(url),QByteArray());
        connect(reply,&QNetworkReply::finished,this,[this,reply,mine](){
            reply->deleteLater();
            if(mine!=turn||stage!=Asking)return;
            const auto body=QJsonDocument::fromJson(reply->readAll()).object();
            const auto id=body.value("connectionToken").toString(body.value("connectionId").toString());
            if(reply->error()!=QNetworkReply::NoError||id.isEmpty()){retry();return;}
            open(id);
        });
    }
    void open(const QString &id){
        stage=Opening;
        auto url=hub;QUrlQuery query(hub);query.addQueryItem("id",QString::fromLatin1(QUrl::toPercentEncoding(id)));url.setQuery(query);
        const bool secure=hub.scheme()=="https";
        const auto port=quint16(hub.port(secure?443:80));
        QByteArray nonce(16,0);
        for(int i=0;i<4;++i)qToLittleEndian(QRandomGenerator::system()->generate(),nonce.data()+i*4);
        const auto key=nonce.toBase64();
        expected=QCryptographicHash::hash(key+"258EAFA5-E914-47DA-95CA-C5AB0DC85B11",QCryptographicHash::Sha1).toBase64();
        const auto host=hub.host().toLatin1()+(hub.port()<0?QByteArray():":"+QByteArray::number(hub.port()));
        const auto hello="GET "+url.path(QUrl::FullyEncoded).toLatin1()+"?"+url.query(QUrl::FullyEncoded).toLatin1()+" HTTP/1.1\r\nHost: "+host+
            "\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Version: 13\r\nSec-WebSocket-Key: "+key+"\r\nAuthorization: Bearer "+token.toUtf8()+"\r\n\r\n";
        heard.start();beat.start();
        disconnect(&net,&QTcpSocket::connected,nullptr,nullptr);disconnect(&net,&QSslSocket::encrypted,nullptr,nullptr);
        if(secure)connect(&net,&QSslSocket::encrypted,this,[this,hello](){net.write(hello);});
        else connect(&net,&QTcpSocket::connected,this,[this,hello](){net.write(hello);});
        if(secure)net.connectToHostEncrypted(hub.host(),port);else net.connectToHost(hub.host(),port);
    }
    void frame(int code,const QByteArray &data){
        QByteArray out;out.append(char(0x80|code));
        const auto size=data.size();
        if(size<126)out.append(char(0x80|int(size)));
        else{out.append(char(0x80|126));out.append(char((size>>8)&255));out.append(char(size&255));}
        char mask[4];qToLittleEndian(QRandomGenerator::system()->generate(),mask);
        out.append(mask,4);
        for(qsizetype i=0;i<size;++i)out.append(char(data.at(i)^mask[i%4]));
        net.write(out);
    }
    void say(const QJsonObject &msg){frame(1,QJsonDocument(msg).toJson(QJsonDocument::Compact)+mark);}
    void read(){
        buffer+=net.readAll();heard.start();
        if(buffer.size()>4*1024*1024){retry();return;}
        if(stage==Opening){
            const auto end=buffer.indexOf("\r\n\r\n");
            if(end<0)return;
            const auto lines=buffer.left(end).split('\n');buffer.remove(0,end+4);
            bool accepted=false;
            for(const auto &line:lines)if(line.toLower().startsWith("sec-websocket-accept:"))accepted=line.mid(21).trimmed()==expected;
            if(!lines.first().startsWith("HTTP/1.1 101")||!accepted){retry();return;}
            stage=Greeting;say({{"protocol","json"},{"version",1}});
        }
        while(stage==Greeting||stage==Ready){
            if(buffer.size()<2)return;
            const auto *p=reinterpret_cast<const uchar *>(buffer.constData());
            const int code=p[0]&15;const bool last=p[0]&128;
            quint64 size=p[1]&127;qsizetype head=2;
            if(p[1]&128||p[0]&0x70){retry();return;}                  // a server never masks, extensions were not offered
            if(size==126){if(buffer.size()<4)return;size=qFromBigEndian<quint16>(p+2);head=4;}
            else if(size==127){if(buffer.size()<10)return;size=qFromBigEndian<quint64>(p+2);head=10;}
            if(size>2*1024*1024){retry();return;}
            if(quint64(buffer.size()-head)<size)return;
            const auto data=buffer.mid(head,qsizetype(size));buffer.remove(0,head+qsizetype(size));
            if(code==8){retry();return;}
            if(code==9){frame(10,data);continue;}
            if(code>2)continue;
            text+=data;
            if(text.size()>4*1024*1024){retry();return;}
            if(!last)continue;
            const auto mine=turn;
            for(qsizetype cut;(cut=text.indexOf(mark))>=0;){
                const auto msg=QJsonDocument::fromJson(text.left(cut)).object();text.remove(0,cut+1);
                receive(msg);
                if(mine!=turn)return;                                  // the connection was closed by the handler
            }
        }
    }
    void receive(const QJsonObject &msg){
        if(stage==Greeting){
            if(msg.contains("error")){retry();return;}
            stage=Ready;tries=0;if(onState)onState(true);return;
        }
        const int type=msg.value("type").toInt();
        if(type==7){retry();return;}
        if(type!=1)return;
        const auto name=msg.value("target").toString().toLower();
        const auto body=msg.value("arguments").toArray().at(0).toObject();
        if(name=="donationcreated"&&onDonation)onDonation(body);
        if(name=="goalupdated"&&onGoal)onGoal(body);
    }
public:
    std::function<void(QJsonObject)> onDonation,onGoal;
    std::function<void(bool)> onState;
    explicit Realtime(QObject *parent=nullptr):QObject(parent){
        again.setSingleShot(true);beat.setInterval(10000);
        connect(&again,&QTimer::timeout,this,[this](){ask();});
        connect(&beat,&QTimer::timeout,this,[this](){
            // The server speaks at least every 15 seconds.
            if(heard.elapsed()>40000){retry();return;}
            if(stage==Ready)say({{"type",6}});
        });
        connect(&net,&QSslSocket::readyRead,this,[this](){read();});
        connect(&net,&QSslSocket::disconnected,this,[this](){if(stage>Asking)retry();});
        connect(&net,&QSslSocket::errorOccurred,this,[this](QAbstractSocket::SocketError){if(stage>Asking)QTimer::singleShot(0,this,[this,mine=turn](){if(mine==turn&&stage>Asking)retry();});});
    }
    ~Realtime() override {onState=nullptr;stop();}
    bool ready() const {return stage==Ready;}
    void use(const QUrl &address,const QString &key){
        if(stage!=Off&&address==hub&&key==token)return;
        stop();
        if(address.isEmpty()||key.isEmpty()||key.contains('\r')||key.contains('\n'))return;
        hub=address;token=key;tries=0;stage=Asking;ask();
    }
    void stop(){
        if(stage==Off)return;
        const bool was=stage==Ready;
        stage=Off;++turn;beat.stop();again.stop();net.abort();buffer.clear();text.clear();hub=QUrl();token.clear();
        if(was&&onState)onState(false);
    }
};
}
