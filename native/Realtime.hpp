// A WebSocket to a donation service. Funds keeps polling as a safety net, so a broken connection never loses a donation.
namespace StudioFunds {
class Line:public QObject {
    QSslSocket net;
    QByteArray buffer,expected;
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
            stage=Greeting;opened();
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
            messages();
            if(mine!=turn)return;                                      // the connection was closed by the handler
        }
    }
protected:
    QTimer beat,again;
    QByteArray text;
    QElapsedTimer heard;
    enum {Off,Asking,Opening,Greeting,Ready} stage=Off;
    int tries=0;
    quint64 turn=0;                        // answers of an earlier attempt are ignored
    static int wait(int n){static const int list[]={2000,5000,10000,30000,60000};return list[qMin(n,4)];}
    virtual void ask()=0;                  // everything before the socket is opened
    virtual void opened()=0;
    virtual void messages()=0;             // `text` holds what has come, whole frames only
    virtual void pulse()=0;
    void retry(int later=0){
        if(stage==Off)return;
        const bool was=stage==Ready;
        ++turn;stage=Asking;beat.stop();buffer.clear();text.clear();
        net.abort();
        again.start(later?later:wait(tries++));
        if(was&&onState)onState(false);
    }
    void begin(){tries=0;stage=Asking;ask();}
    void ready_(){stage=Ready;tries=0;if(onState)onState(true);}
    void write(const QByteArray &data){frame(1,data);}
    // http and https addresses are good too
    void open(const QUrl &url,const QByteArray &headers={}){
        stage=Opening;
        const bool secure=url.scheme()=="https"||url.scheme()=="wss";
        const auto port=quint16(url.port(secure?443:80));
        QByteArray nonce(16,0);
        for(int i=0;i<4;++i)qToLittleEndian(QRandomGenerator::system()->generate(),nonce.data()+i*4);
        const auto key=nonce.toBase64();
        expected=QCryptographicHash::hash(key+"258EAFA5-E914-47DA-95CA-C5AB0DC85B11",QCryptographicHash::Sha1).toBase64();
        const auto host=url.host().toLatin1()+(url.port()<0?QByteArray():":"+QByteArray::number(url.port()));
        const auto hello="GET "+url.path(QUrl::FullyEncoded).toLatin1()+(url.hasQuery()?"?"+url.query(QUrl::FullyEncoded).toLatin1():QByteArray())+" HTTP/1.1\r\nHost: "+host+
            "\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Version: 13\r\nSec-WebSocket-Key: "+key+"\r\n"+headers+"\r\n";
        heard.start();beat.start();
        disconnect(&net,&QTcpSocket::connected,nullptr,nullptr);disconnect(&net,&QSslSocket::encrypted,nullptr,nullptr);
        if(secure)connect(&net,&QSslSocket::encrypted,this,[this,hello](){net.write(hello);});
        else connect(&net,&QTcpSocket::connected,this,[this,hello](){net.write(hello);});
        if(secure)net.connectToHostEncrypted(url.host(),port);else net.connectToHost(url.host(),port);
    }
    bool close(){
        if(stage==Off)return false;
        const bool was=stage==Ready;
        stage=Off;++turn;beat.stop();again.stop();net.abort();buffer.clear();text.clear();
        if(was&&onState)onState(false);
        return true;
    }
public:
    std::function<void(bool)> onState;
    explicit Line(QObject *parent=nullptr):QObject(parent){
        again.setSingleShot(true);beat.setInterval(10000);
        connect(&again,&QTimer::timeout,this,[this](){ask();});
        connect(&beat,&QTimer::timeout,this,[this](){
            // Both kinds of servers speak at least every 25 seconds.
            if(heard.elapsed()>40000){retry();return;}
            if(stage==Ready)pulse();
        });
        connect(&net,&QSslSocket::readyRead,this,[this](){read();});
        connect(&net,&QSslSocket::disconnected,this,[this](){if(stage>Asking)retry();});
        connect(&net,&QSslSocket::errorOccurred,this,[this](QAbstractSocket::SocketError){if(stage>Asking)QTimer::singleShot(0,this,[this,mine=turn](){if(mine==turn&&stage>Asking)retry();});});
    }
    bool ready() const {return stage==Ready;}
};
// Instant donations of DonateX: a SignalR hub, JSON protocol. The key goes only into the Authorization header.
class Realtime final:public Line {
    static constexpr char mark='\x1e';     // end of a SignalR message
    QNetworkAccessManager http;
    QUrl hub;
    QString token;
    QNetworkRequest request(QUrl url) const {
        QNetworkRequest req(url);
        req.setRawHeader("Authorization","Bearer "+token.toUtf8());
        req.setHeader(QNetworkRequest::ContentTypeHeader,"text/plain;charset=UTF-8");
        req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::ManualRedirectPolicy);
        req.setTransferTimeout(15000);
        return req;
    }
    void ask() override {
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
            auto line=hub;QUrlQuery words(hub);words.addQueryItem("id",QString::fromLatin1(QUrl::toPercentEncoding(id)));line.setQuery(words);
            open(line,"Authorization: Bearer "+token.toUtf8()+"\r\n");
        });
    }
    void say(const QJsonObject &msg){write(QJsonDocument(msg).toJson(QJsonDocument::Compact)+mark);}
    void opened() override {say({{"protocol","json"},{"version",1}});}
    void pulse() override {say({{"type",6}});}
    void messages() override {
        const auto mine=turn;
        for(qsizetype cut;(cut=text.indexOf(mark))>=0;){
            const auto msg=QJsonDocument::fromJson(text.left(cut)).object();text.remove(0,cut+1);
            receive(msg);
            if(mine!=turn)return;
        }
    }
    void receive(const QJsonObject &msg){
        if(stage==Greeting){
            if(msg.contains("error")){retry();return;}
            ready_();return;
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
    using Line::Line;
    ~Realtime() override {onState=nullptr;stop();}
    void use(const QUrl &address,const QString &key){
        if(stage!=Off&&address==hub&&key==token)return;
        stop();
        if(address.isEmpty()||key.isEmpty()||key.contains('\r')||key.contains('\n'))return;
        hub=address;token=key;begin();
    }
    void stop(){if(close()){hub=QUrl();token.clear();}}
};
}
