// Instant donations of DonationAlerts and DonatePay: a private channel of a Centrifugo server.
namespace StudioFunds {
class Centrifugo final:public Line {
    QNetworkAccessManager &http;
    const bool pay;
    QUrl site,socket;
    QString token,channel;
    bool closed=false;
    int number=2;
    QNetworkRequest request(const QString &path) const {
        auto url=site;url.setPath(path);
        QNetworkRequest req(url);
        req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::ManualRedirectPolicy);
        req.setTransferTimeout(15000);
        req.setRawHeader("Accept","application/json");
        req.setHeader(QNetworkRequest::ContentTypeHeader,"application/json");
        if(!pay)req.setRawHeader("Authorization","Bearer "+token.toUtf8());
        return req;
    }
    static QByteArray pack(const QJsonObject &o){return QJsonDocument(o).toJson(QJsonDocument::Compact);}
    void expect(QNetworkReply *reply,std::function<void(QJsonObject)> done){
        connect(reply,&QNetworkReply::finished,this,[this,reply,done,mine=turn](){
            reply->deleteLater();
            if(mine!=turn||stage==Off)return;
            const int code=reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            const auto body=QJsonDocument::fromJson(reply->readAll()).object();
            // The sign-in has no right for the channel. Asking again every minute would not help.
            if(code==401||code==403){closed=true;retry(1800000);return;}
            if(reply->error()!=QNetworkReply::NoError){retry();return;}
            done(body);
        });
    }
    void ask() override {
        if(stage==Off)return;
        stage=Asking;++turn;
        if(pay){
            expect(http.post(request("/api/v2/socket/token"),pack({{"access_token",token}})),[this](QJsonObject body){
                const auto pass=body.value("token").toString();
                // The number of the user is in the pass itself
                const auto inside=QJsonDocument::fromJson(QByteArray::fromBase64(pass.section('.',1,1).toLatin1(),QByteArray::Base64UrlEncoding|QByteArray::OmitTrailingEquals)).object();
                enter(pass,"$public:",inside.value("sub").toVariant().toString());
            });
        }else expect(http.get(request("/api/v1/user/oauth")),[this](QJsonObject body){
            const auto user=body.value("data").toObject();
            enter(user.value("socket_connection_token").toString(),"$alerts:donation_",user.value("id").toVariant().toString());
        });
    }
    QString pass;
    void enter(const QString &key,const QString &kind,const QString &user){
        if(key.isEmpty()||user.isEmpty()){retry();return;}
        pass=key;channel=kind+user;open(socket);
    }
    void opened() override {write(pack({{"id",1},{"params",QJsonObject{{"token",pass}}}}));}
    void pulse() override {write(pack({{"id",++number},{"method",7}}));}
    void join(const QString &client){
        auto req=request(pay?"/api/v2/socket/token":"/api/v1/centrifuge/subscribe");
        if(pay){auto url=req.url();url.setQuery("access_token="+QString::fromLatin1(QUrl::toPercentEncoding(token)),QUrl::StrictMode);req.setUrl(url);}
        expect(http.post(req,pack({{"client",client},{"channels",QJsonArray{channel}}})),[this](QJsonObject body){
            auto key=body.value("token").toString();
            for(const auto v:body.value("channels").toArray())if(v.toObject().value("channel").toString()==channel)key=v.toObject().value("token").toString();
            if(key.isEmpty()){retry();return;}
            write(pack({{"id",2},{"method",1},{"params",QJsonObject{{"channel",channel},{"token",key}}}}));
        });
    }
    void messages() override {
        const auto mine=turn;
        const auto lines=text.split('\n');text.clear();       // a frame holds whole messages, one in a line
        for(const auto &line:lines){
            if(line.trimmed().isEmpty())continue;
            receive(QJsonDocument::fromJson(line).object());
            if(mine!=turn)return;
        }
    }
    void receive(const QJsonObject &msg){
        if(msg.isEmpty()){write("{}");return;}                // the ping of newer servers
        const int id=msg.value("id").toInt();
        if(id&&msg.contains("error")){if(id<=2)retry();return;}
        const auto result=msg.value("result").toObject();
        if(id==1){const auto client=result.value("client").toString();if(client.isEmpty())retry();else join(client);return;}
        if(id==2){if(stage!=Ready){closed=false;ready_();}return;}
        if(id||stage!=Ready)return;
        const auto push=msg.value("push").toObject();
        const auto &from=push.isEmpty()?result:push;
        if(from.value("channel").toString()!=channel||from.value("type").toInt())return;
        // {"data":{"data":{...}}} of the old protocol, {"pub":{"data":{...}}} of the new one
        auto body=(push.isEmpty()?from.value("data").toObject():push.value("pub").toObject()).value("data");
        if(body.isString())body=QJsonDocument::fromJson(body.toString().toUtf8()).object();
        if(onPush)onPush(body.toObject());
    }
public:
    std::function<void(QJsonObject)> onPush;
    Centrifugo(QNetworkAccessManager &net,bool donatePay,QObject *parent=nullptr):Line(parent),http(net),pay(donatePay){}
    ~Centrifugo() override {onState=nullptr;stop();}
    bool refused() const {return closed;}
    void use(const QUrl &page,const QUrl &address,const QString &key){
        if(stage!=Off&&page==site&&address==socket&&key==token)return;
        stop();
        if(address.isEmpty()||key.isEmpty()||key.contains('\r')||key.contains('\n'))return;
        site=page;socket=address;token=key;begin();
    }
    void stop(){if(close()){socket=QUrl();token.clear();pass.clear();channel.clear();}closed=false;}
};
}
