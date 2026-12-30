#include <QBuffer>
#include <QImageReader>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QTextDocument>
#include <QTextCursor>
#include <QTextImageFormat>
#include <QPainterPath>
#include <functional>
#include <QSet>
#include <QJsonDocument>
#include <QSslSocket>
#include <QRandomGenerator>
#include <atomic>
namespace StudioChat {
// All I/O stays on the Qt event loop. The video thread only takes snapshots.
static bool allowedImage(const QUrl &url){
    static const QSet<QString> hosts{"static-cdn.jtvnw.net","cdn.7tv.app","cdn.betterttv.net","cdn.frankerfacez.com"};
    return url.scheme()=="https"&&hosts.contains(url.host())&&url.userInfo().isEmpty()&&url.port(443)==443&&!url.hasFragment();
}
static QString roleOf(const QByteArray &badges){
    QSet<QByteArray> have;
    for(const auto &badge:badges.split(','))have.insert(badge.split('/').first());
    if(have.contains("broadcaster"))return QStringLiteral("Стример|#ff4d6d");
    if(have.contains("moderator")||have.contains("lead_moderator"))return QStringLiteral("Модератор|#2ee59d");
    if(have.contains("vip"))return QStringLiteral("VIP|#e05dff");
    if(have.contains("subscriber")||have.contains("founder"))return QStringLiteral("Подписчик|#8c7bff");
    return QStringLiteral("Зритель|#c8d6e6");
}
static QHash<QString,QString> twitchCodes(const QString &body,const QByteArray &tags){
    QHash<QString,QString> out;
    if(tags.isEmpty())return out;
    const auto chars=body.toStdU32String();
    for(const auto &group:tags.split('/')){
        const auto sep=group.indexOf(':');
        if(sep<1)continue;
        const auto id=QString::fromLatin1(group.left(sep));
        if(!QRegularExpression("^[A-Za-z0-9_-]{1,100}$").match(id).hasMatch())continue;
        const auto pos=group.mid(sep+1).split(',').first().split('-');
        if(pos.size()!=2)continue;
        bool ok=false,valid=false;
        int start=pos.at(0).toInt(&ok),end=pos.at(1).toInt(&valid);
        if(!ok||!valid||start<0||end<start||size_t(end)>=chars.size())continue;
        out.insert(QString::fromUcs4(chars.data()+start,end-start+1),"https://static-cdn.jtvnw.net/emoticons/v2/"+id+"/default/dark/2.0");
    }
    return out;
}
struct Message {
    QString id,user,login,name,text;
    qint64 at;
    QHash<QString,QString> icons;
    QString role; // "label|color"
};
struct Buffer {
    QMutex guard;
    QList<Message> messages;
    QJsonObject prefs;
    QString roomId;
    QHash<QString,QImage> images;
    std::atomic<int> showing{0};
    int revision=0;
    void parse(QByteArray line){
        QHash<QByteArray,QByteArray> tags;
        if(line.startsWith('@')){
            const auto space=line.indexOf(' ');
            if(space<0)return;
            for(const auto &pair:line.mid(1,space-1).split(';')){
                const auto eq=pair.indexOf('=');
                if(eq>0)tags.insert(pair.left(eq),pair.mid(eq+1));
            }
            line.remove(0,space+1);
        }
        const auto prefix=line.split(' ').first();
        const auto parts=line.split(' ');
        if(parts.size()<3||!prefix.startsWith(':'))return;
        const auto cmd=parts.at(1);
        const auto pos=line.indexOf(" :");
        const auto body=pos<0?QString():QString::fromUtf8(line.mid(pos+2)).trimmed().left(500);
        QMutexLocker lock(&guard);
        if(parts.at(2)!="#"+prefs.value("channel").toString().toUtf8())return;
        if(cmd=="CLEARMSG"||cmd=="CLEARCHAT"){
            const auto target=QString::fromUtf8(tags.value("target-msg-id")),uid=QString::fromUtf8(tags.value("target-user-id"));
            messages.removeIf([&](const Message &m){
                return cmd=="CLEARMSG"?(!target.isEmpty()&&m.id==target):((body.isEmpty()&&uid.isEmpty())||(!uid.isEmpty()&&m.user==uid)||m.login==body.toLower());
            });
            ++revision;return;
        }
        if(cmd!="PRIVMSG"||body.isEmpty()||body.startsWith('!')||!tags.value("custom-reward-id").isEmpty())return;
        if(!tags.value("source-room-id").isEmpty()&&tags.value("source-room-id")!=tags.value("room-id"))return;
        const auto login=QString::fromUtf8(prefix.mid(1).split('!').first()).toLower();
        static const QSet<QString> bots{"nightbot","streamelements","streamlabs","moobot","fossabot","wizebot","deepbot","phantombot","botisimo","coebot","ankhbot","vivbot","sery_bot","botrixoficial","kofistreambot","creatisbot","own3d","soundalerts","streamlootsbot","blerp","pokemoncommunitygame","frostytoolsdotcom","commanderroot","stay_hydrated_bot","songlistbot","buttsbot","dixperbot","pretzelrocks","tangiabot","supibot","streamstickers","playwithviewers","lolrankbot","tipeeestreambot","donationalerts","memealerts","electricallongboard","drapsnatt","lurxx","regressz","aliceydra","anotherttvviewer","streamholics","mixitupbot","firebot","botbear1110","potatbotat"};
        if(prefs.value("hideBots").toBool(true)&&(bots.contains(login)||login.endsWith("bot")))return;
        const auto id=QString::fromUtf8(tags.value("id"));
        if(!id.isEmpty())for(const auto &m:messages)if(m.id==id)return;
        auto name=QString::fromUtf8(tags.value("display-name")).replace("\\s"," ");
        roomId=QString::fromLatin1(tags.value("room-id"));
        messages.append(Message{id,QString::fromUtf8(tags.value("user-id")),login,name.isEmpty()?login:name.left(40),body,QDateTime::currentMSecsSinceEpoch(),twitchCodes(body,tags.value("emotes")),roleOf(tags.value("badges"))});
        while(messages.size()>100)messages.removeFirst();
        ++revision;
    }
};
static Buffer &buffer(){static Buffer data;return data;}
static void settings(QJsonObject obj){
    auto &data=buffer();
    QMutexLocker lock(&data.guard);
    if(data.prefs.value("channel")!=obj.value("channel")){data.messages.clear();data.images.clear();data.roomId.clear();}
    data.prefs=obj;++data.revision;
}
class Artwork final:public QObject {
    QNetworkAccessManager net;
    QHash<QString,QString> catalog;
    QSet<QString> localCodes,active;
    QHash<QString,qint64> retry;
    QString room;
    int generation=0;
    bool enabled=false;
    qint64 refreshAt=0;
    void fetch(QString key,QUrl url,int limit,std::function<void(QByteArray)> done){
        const auto now=QDateTime::currentSecsSinceEpoch();
        if(active.size()>=12||active.contains(key)||retry.value(key)>now)return;
        if(retry.size()>800)retry.clear();
        active.insert(key);retry[key]=now+300;
        QNetworkRequest req(url);req.setTransferTimeout(8000);
        req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::ManualRedirectPolicy);
        auto *reply=net.get(req);
        reply->setReadBufferSize(limit+1);
        connect(reply,&QIODevice::readyRead,reply,[reply,limit](){if(reply->bytesAvailable()>limit)reply->abort();});
        connect(reply,&QNetworkReply::finished,this,[this,key,reply,done,limit,epoch=generation](){
            active.remove(key);reply->deleteLater();
            if(epoch!=generation||reply->error()!=QNetworkReply::NoError||reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt()!=200||reply->bytesAvailable()>limit)return;
            done(reply->readAll());
        });
    }
    void image(QString key,QUrl url){
        if(!allowedImage(url))return;
        fetch(key,url,768*1024,[key](QByteArray bytes){
            QBuffer input(&bytes);input.open(QIODevice::ReadOnly);
            QImageReader reader(&input);
            auto size=reader.size();
            if(!size.isValid()||size.width()>1024||size.height()>1024)return;
            if(!QList<QByteArray>{"jpeg","png","webp","gif"}.contains(reader.format()))return;
            reader.setScaledSize(size.scaled(72,72,Qt::KeepAspectRatio));
            auto pic=reader.read();
            if(pic.isNull())return;
            auto &bus=buffer();QMutexLocker lock(&bus.guard);
            if(bus.images.size()>=320)bus.images.erase(bus.images.begin());
            bus.images.insert(key,pic);++bus.revision;
        });
    }
    void list(QString url,bool local,int type){
        fetch(url,QUrl(url),6*1024*1024,[this,local,type](QByteArray bytes){
            const auto json=QJsonDocument::fromJson(bytes);
            auto rows=json.array();const auto obj=json.object();
            if(type==7)rows=(local?obj.value("emote_set").toObject():obj).value("emotes").toArray();
            if(type==2&&local){rows=obj.value("channelEmotes").toArray();for(auto v:obj.value("sharedEmotes").toArray())rows.append(v);}
            for(auto entry:rows){
                const auto row=entry.toObject();
                auto id=row.value("id").toVariant().toString();
                const auto code=row.value(type==2?"code":"name").toString();
                if(code.isEmpty()||code.size()>80||catalog.size()>10000||(!local&&localCodes.contains(code)))continue;
                if(!QRegularExpression("^[A-Za-z0-9_-]{1,100}$").match(id).hasMatch())continue;
                QString link;
                if(type==7)link="https://cdn.7tv.app/emote/"+id+"/2x.webp";
                else if(type==2)link="https://cdn.betterttv.net/emote/"+id+"/2x";
                else link="https://cdn.frankerfacez.com/emoticon/"+id+"/2";
                if(local)localCodes.insert(code);
                catalog[code]=link;
            }
        });
    }
public:
    explicit Artwork(QObject *owner):QObject(owner){}
    void update(){
        auto &bus=buffer();
        QList<Message> messages;
        QHash<QString,QImage> cached;
        QJsonObject cfg;
        QString id;
        {QMutexLocker lock(&bus.guard);messages=bus.messages;cached=bus.images;cfg=bus.prefs;id=bus.roomId;}
        const auto now=QDateTime::currentSecsSinceEpoch();
        const bool emotes=cfg.value("showEmotes").toBool(true);
        if(room!=id||now>=refreshAt||enabled!=emotes){
            enabled=emotes;
            ++generation;room=id;catalog.clear();localCodes.clear();retry.clear();refreshAt=now+1800;
            if(emotes&&QRegularExpression("^[0-9]{1,20}$").match(id).hasMatch()){
                list("https://7tv.io/v3/users/twitch/"+id,true,7);
                list("https://api.betterttv.net/3/cached/users/twitch/"+id,true,2);
                list("https://api.betterttv.net/3/cached/frankerfacez/users/twitch/"+id,true,3);
                list("https://7tv.io/v3/emote-sets/global",false,7);
                list("https://api.betterttv.net/3/cached/emotes/global",false,2);
            }
        }
        int remaining=12;
        for(auto it=messages.crbegin();it!=messages.crend()&&remaining-->0;++it){
            if(active.size()>=12)break;
            if(cfg.value("showAvatars").toBool(true)&&!cached.contains("@"+it->login)&&QRegularExpression("^[a-z0-9_]{1,25}$").match(it->login).hasMatch()){
                const auto login=it->login;
                fetch("profile:"+login,QUrl("https://api.ivr.fi/v2/twitch/user?login="+login),65536,[this,login](QByteArray bytes){
                    const auto users=QJsonDocument::fromJson(bytes).array();
                    if(!users.isEmpty())image("@"+login,QUrl(users.first().toObject().value("logo").toString()));
                });
            }
            if(!emotes)continue;
            for(const auto &word:it->text.split(' ',Qt::SkipEmptyParts)){
                const auto link=it->icons.value(word,catalog.value(word));
                if(!link.isEmpty()&&!cached.contains(":"+word))image(":"+word,QUrl(link));
            }
        }
    }
};
class Client final : public QObject {
    Artwork art{this};
    QSslSocket socket;
    QTimer ticker;
    qint64 retry=0,last=0;
    int delay=2;
    QString current;
    void reset(){
        socket.abort();
        retry=QDateTime::currentSecsSinceEpoch()+delay;
        delay=qMin(60,delay*2);
    }
    void poll(){
        auto &data=buffer();
        QString channel;
        {QMutexLocker lock(&data.guard);channel=data.prefs.value("channel").toString();}
        if(current!=channel||data.showing.load()==0){
            current=channel;retry=0;delay=2;
            if(socket.state()!=QAbstractSocket::UnconnectedState)socket.abort();
            if(!data.showing.load())return;
        }
        art.update();
        const auto now=QDateTime::currentSecsSinceEpoch();
        if(socket.state()!=QAbstractSocket::UnconnectedState){
            if(now-last>(socket.isEncrypted()?360:20))reset();
            return;
        }
        if(now<retry||!QRegularExpression("^[a-z0-9_]{1,25}$").match(current).hasMatch())return;
        last=now;retry=now+delay;
        socket.connectToHostEncrypted("irc.chat.twitch.tv",6697);
    }
public:
    ~Client() override {socket.disconnect(this);socket.abort();}
    explicit Client(QObject *parent):QObject(parent){
        socket.setReadBufferSize(65536);
        connect(&socket,&QSslSocket::encrypted,this,[this](){
            const auto nick=QByteArray::number(QRandomGenerator::global()->bounded(10000,90000));
            socket.write("CAP REQ :twitch.tv/tags twitch.tv/commands\r\nPASS SCHMOOPIIE\r\nNICK justinfan"+nick+"\r\nJOIN #"+current.toUtf8()+"\r\n");
        });
        connect(&socket,&QSslSocket::errorOccurred,this,[this](QAbstractSocket::SocketError){
            retry=QDateTime::currentSecsSinceEpoch()+delay;delay=qMin(60,delay*2);
        });
        connect(&socket,&QSslSocket::readyRead,this,[this](){
            while(socket.canReadLine()){
                auto line=socket.readLine().trimmed();
                last=QDateTime::currentSecsSinceEpoch();
                if(line.startsWith("PING "))socket.write("PONG "+line.mid(5)+"\r\n");
                else if(line.contains(" RECONNECT")&&!line.contains(" PRIVMSG ")){reset();return;}
                else{
                    if(line.contains(" 001 "))delay=2;
                    buffer().parse(line);
                }
            }
            if(socket.bytesAvailable()>60000)reset();
        });
        connect(&ticker,&QTimer::timeout,this,[this](){poll();});
        ticker.start(1000);
    }
};
struct Layer final:StudioNative::Painted {
    int seen=-1;
    qint64 expiry=0;
    StudioClover::Art art;
    void draw(qint64 now) override {
        next=now+100;
        auto &data=buffer();
        QList<Message> messages;
        QJsonObject cfg;
        QHash<QString,QImage> pictures;
        {
            QMutexLocker lock(&data.guard);
            if(seen==data.revision&&(!expiry||now<expiry))return;
            seen=data.revision;messages=data.messages;cfg=data.prefs;pictures=data.images;
        }
        expiry=0;visible=false;
        if(messages.isEmpty())return;
        const int life=qBound(0,cfg.value("lifetime").toInt(30),3600);
        const int count=cfg.value("maxMessages").toInt();
        const int size=qBound(14,22*qBound(40,cfg.value("fontSize").toInt(100),300)/100,54);
        struct Theme{const char *bg,*accent;int radius;};
        static const QHash<QString,Theme> themes{
            {"glass",{"#263044","#bbdcff",26}},
            {"aurora",{"#191138","#56fce2",20}},{"manga",{"#181820","#ff565f",2}},
            {"console",{"#03150c","#42ff79",0}},{"sakura",{"#401d31","#ffa7d4",24}},
            {"lunar",{"#191939","#ffd579",22}},{"arcade",{"#280d47","#e572ff",4}},
            {"paper",{"#fcf3dd","#844321",4}},{"ember",{"#331609","#ff924d",9}},
            {"ocean",{"#04243a","#59cbff",24}},{"minimal",{"#151719","#dadada",8}},
            {"berry",{"#400e2f","#ff76a4",28}},{"cyber",{"#0b1128","#d2ff46",0}},
            {"broadcast",{"#112846","#5ea0ff",5}}};
        const auto key=StudioClover::theme(cfg.value("theme").toString(),cfg.value("channel").toString());
        const bool clover=key=="clover";
        const auto style=themes.value(key,themes.value("glass"));
        const double em=16*qBound(40,cfg.value("fontSize").toInt(100),175)/100.;
        if(clover)art.prepare(em);
        QColor bg(QString::fromLatin1(style.bg)),accent(QString::fromLatin1(style.accent));
        bg.setAlpha(key=="glass"?170:226);
        QImage canvas(420,720,QImage::Format_ARGB32_Premultiplied);
        canvas.fill(Qt::transparent);
        QPainter p(&canvas);p.setRenderHint(QPainter::Antialiasing);
        QFont font(key=="console"?QStringLiteral("Consolas"):QStringLiteral("Segoe UI"));
        if(clover)font.setFamilies({QStringLiteral("Manrope"),QStringLiteral("Segoe UI")});
        int bottom=clover?720-qRound(.35*em):717,shown=0;
        if(clover)art.used.clear();
        for(auto it=messages.crbegin();it!=messages.crend()&&bottom>50;++it){
            if(count>0&&shown>=count)break;
            if(life>0){
                const auto until=it->at+life*1000;
                if(until<=now)break;
                expiry=until;
            }
            QString tileKey;
            const auto face=clover&&cfg.value("showAvatars").toBool(true)?pictures.value("@"+it->login):QImage();
            if(clover){
                tileKey=it->id+it->login+it->text+(face.isNull()?"-":"+")+(cfg.value("showTime").toBool()?"t":"");
                if(cfg.value("showEmotes").toBool(true))for(const auto &word:it->text.split(' '))tileKey+=pictures.contains(":"+word)?'1':'0';
                if(const auto old=art.ready.constFind(tileKey);old!=art.ready.cend()){
                    const int top=art.place(p,*old,bottom);
                    if(top<0)break;
                    art.used.insert(tileKey,*old);bottom=top;++shown;continue;
                }
            }
            font.setPixelSize(clover?qRound(em):size);font.setBold(false);p.setFont(font);
            QTextDocument doc;
            doc.setDocumentMargin(0);doc.setDefaultFont(font);doc.setTextWidth(clover?StudioClover::Art::textWidth(em,420):378);
            QTextCursor cursor(&doc);
            QTextCharFormat format;
            format.setForeground(key=="paper"?QColor("#241b17"):clover?QColor("#effff0"):QColor(Qt::white));
            const auto words=it->text.split(' ');
            int number=0;
            for(const auto &word:words){
                if(number++)cursor.insertText(" ",format);
                auto icon=cfg.value("showEmotes").toBool(true)?pictures.value(":"+word):QImage{};
                if(icon.isNull()){cursor.insertText(word,format);continue;}
                const auto ref=QString("studio-image:%1").arg(number);
                doc.addResource(QTextDocument::ImageResource,QUrl(ref),icon);
                QTextImageFormat img;img.setName(ref);const double tall=clover?1.6*em:size+5.;
                img.setHeight(tall);img.setWidth(qMin(120.,tall*icon.width()/icon.height()));
                cursor.insertImage(img);
            }
            const auto bodyHeight=qMin(5*p.fontMetrics().height(),int(std::ceil(doc.size().height())));
            if(clover){
                StudioClover::Line line{it->name,it->role,cfg.value("showTime").toBool()?QDateTime::fromMSecsSinceEpoch(it->at).toString("HH:mm"):QString(),it->id+it->login,
                    face};
                const auto tile=art.draw(line,doc,bodyHeight);
                const int top=art.place(p,tile,bottom);
                if(top<0)break;
                art.used.insert(tileKey,tile);bottom=top;++shown;continue;
            }
            const int h=bodyHeight+size+38;
            if(bottom<h+2)break;
            const int y=bottom-h;
            p.setPen(QPen(accent,1.5));p.setBrush(bg);p.drawRoundedRect(QRectF(3,y,414,h),style.radius,style.radius);
            p.setPen(key=="paper"?QColor("#241b17"):QColor(Qt::white));
            p.save();p.translate(21,y+size+24);p.setClipRect(0,0,378,bodyHeight);
            doc.drawContents(&p,QRectF(0,0,378,bodyHeight));p.restore();
            font.setBold(true);font.setPixelSize(qMax(14,size-3));p.setFont(font);p.setPen(accent);
            auto title=it->name;
            if(cfg.value("showTime").toBool())title=QDateTime::fromMSecsSinceEpoch(it->at).toString("HH:mm  ")+title;
            int inset=0;
            if(cfg.value("showAvatars").toBool(true)){
                const auto avatar=pictures.value("@"+it->login);
                QRectF place(20,y+9,size+9,size+9);inset=size+18;
                p.save();QPainterPath mask;mask.addEllipse(place);p.setClipPath(mask);
                if(avatar.isNull()){
                    p.fillRect(place,accent);p.setPen(bg);p.drawText(place,Qt::AlignCenter,it->login.left(1).toUpper());
                }else p.drawImage(place,avatar);
                p.restore();
            }
            p.drawText(QRect(21+inset,y+9,378-inset,size+10),Qt::AlignVCenter|Qt::AlignLeft,p.fontMetrics().elidedText(title,Qt::ElideRight,378-inset));
            bottom=y-10;++shown;
        }
        p.end();
        if(clover)art.ready.swap(art.used);
        if(!shown)return;
        picture=canvas;fresh=true;visible=true;
    }
};
static void install(){
    QSettings prefs(QCoreApplication::applicationDirPath()+"/../../config/studio-glass.ini",QSettings::IniFormat);
    settings(QJsonDocument::fromJson(prefs.value("chat").toByteArray()).object());
    new Client(qApp);
    obs_source_info info{};
    info.id="kr4v3r_chat";info.type=OBS_SOURCE_TYPE_INPUT;info.output_flags=OBS_SOURCE_VIDEO;info.icon_type=OBS_ICON_TYPE_TEXT;
    info.get_name=[](void *)->const char *{return "KR4V3R Chat";};
    info.create=[](obs_data_t *,obs_source_t *)->void *{return new Layer;};
    info.destroy=[](void *ptr){
        auto *d=static_cast<Layer *>(ptr);
        d->finish();
        delete d;
    };
    info.show=[](void *){++buffer().showing;};
    info.hide=[](void *){--buffer().showing;};
    info.get_width=[](void *)->uint32_t{return 420;};
    info.get_height=[](void *)->uint32_t{return 720;};
    info.video_render=[](void *ptr,gs_effect_t *){static_cast<Layer *>(ptr)->render();};
    obs_register_source(&info);
}
}
