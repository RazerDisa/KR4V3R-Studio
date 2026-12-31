#include <QBuffer>
#include <QImageReader>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QTextDocument>
#include <QTextBlock>
#include <QTextLayout>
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
        fetch(key,url,768*1024,[this,key](QByteArray bytes){
            // A picture pushed out later may be loaded again at once when somebody needs it.
            if(keep(key,bytes)){retry.remove(key);if(key.startsWith('@'))retry.remove("profile:"+key.mid(1));}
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
    // Animated pictures keep their first frame. At most 320 small pictures are stored:
    // the ones of messages that are still in the chat are never thrown away for a new one.
    static bool keep(const QString &key,QByteArray bytes){
        QBuffer input(&bytes);input.open(QIODevice::ReadOnly);
        QImageReader reader(&input);
        const auto size=reader.size();
        if(!size.isValid()||size.width()>1024||size.height()>1024)return false;
        if(!QList<QByteArray>{"jpeg","png","webp","gif"}.contains(reader.format()))return false;
        reader.setScaledSize(size.scaled(72,72,Qt::KeepAspectRatio));
        const auto pic=reader.read();
        if(pic.isNull())return false;
        auto &bus=buffer();QMutexLocker lock(&bus.guard);
        if(bus.images.size()>=320){
            QSet<QString> used;
            for(const auto &m:bus.messages){used.insert("@"+m.login);for(const auto &word:m.text.split(' ',Qt::SkipEmptyParts))used.insert(":"+word);}
            for(auto it=bus.images.begin();it!=bus.images.end()&&bus.images.size()>=280;)it=used.contains(it.key())?std::next(it):bus.images.erase(it);
            if(bus.images.size()>=320)return false;
        }
        bus.images.insert(key,pic);++bus.revision;
        return true;
    }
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
// Draws the whole chat. The source and the preview of the theme editor use the same code.
struct Paper {
    StudioClover::Art art;
    StudioTheme::Art own;
    qint64 expiry=0;
    // A null picture means an empty chat. `theme` is a look made by the streamer, or null.
    QImage compose(const QList<Message> &messages,const QJsonObject &cfg,const QHash<QString,QImage> &pictures,const StudioTheme::Theme &theme,int wide,int tall,qint64 now){
        expiry=0;
        if(messages.isEmpty())return {};
        const int life=qBound(0,cfg.value("lifetime").toInt(30),3600);
        const int count=cfg.value("maxMessages").toInt();
        auto key=StudioClover::theme(cfg.value("theme").toString(),cfg.value("channel").toString());
        const bool clover=!theme&&key=="clover";
        // A narrow chat makes large letters smaller, otherwise no word would fit.
        const double em=qMin(16*qBound(40,cfg.value("fontSize").toInt(100),175)/100.,wide/15.);
        if(theme)key=theme->id+"@"+QString::number(theme->edition);
        else if(!clover)key=QString::fromLatin1(StudioChatArt::look(key)->key);
        const double unit=em/24;                    // of the drawing of the other looks
        const bool faces=cfg.value("showAvatars").toBool(true);
        art.prepare(em,key,faces,wide);
        QImage canvas(wide,tall,QImage::Format_ARGB32_Premultiplied);
        canvas.fill(Qt::transparent);
        QPainter p(&canvas);p.setRenderHint(QPainter::Antialiasing);
        QFont font;
        font.setFamilies(clover?QStringList{QStringLiteral("Manrope"),QStringLiteral("Segoe UI")}:StudioChatArt::family(key));
        if(theme)font=StudioTheme::textFont(*theme,em);
        font.setPixelSize(qRound(em));p.setFont(font);
        int bottom=clover?tall-qRound(.35*em):tall,shown=0;
        art.used.clear();
        for(auto it=messages.crbegin();it!=messages.crend()&&(bottom>50||!shown);++it){
            if(count>0&&shown>=count)break;
            if(life>0){
                const auto until=it->at+life*1000;
                if(until<=now)break;
                expiry=until;
            }
            const auto face=faces?pictures.value("@"+it->login):QImage();
            auto tileKey=it->id+it->login+it->text+(face.isNull()?"-":"+")+(cfg.value("showTime").toBool()?"t":"");
            if(cfg.value("showEmotes").toBool(true))for(const auto &word:it->text.split(' '))tileKey+=pictures.contains(":"+word)?'1':'0';
            if(const auto old=art.ready.constFind(tileKey);old!=art.ready.cend()){
                const int top=art.place(p,*old,bottom,!shown);
                if(top<0)break;
                art.used.insert(tileKey,*old);bottom=top;++shown;continue;
            }
            QTextDocument doc;
            doc.setDocumentMargin(0);doc.setDefaultFont(font);doc.setTextWidth(theme?StudioTheme::textRoom(*theme,em,faces,wide):clover?art.textWidth(wide):StudioChatArt::Pen::textRoom(unit,faces,wide)*unit);
            QTextCursor cursor(&doc);
            QTextCharFormat format;
            format.setForeground(theme?theme->textColor:clover?QColor("#effff0"):StudioChatArt::textColor(key));
            const auto words=it->text.split(' ');
            int number=0;
            for(const auto &word:words){
                if(number++)cursor.insertText(" ",format);
                auto icon=cfg.value("showEmotes").toBool(true)?pictures.value(":"+word):QImage{};
                if(icon.isNull()){cursor.insertText(word,format);continue;}
                const auto ref=QString("studio-image:%1").arg(number);
                doc.addResource(QTextDocument::ImageResource,QUrl(ref),icon);
                QTextImageFormat img;img.setName(ref);const double tall=1.6*em;
                img.setHeight(tall);img.setWidth(qMin(120.,tall*icon.width()/icon.height()));
                cursor.insertImage(img);
            }
            const auto bodyHeight=qMin(5*p.fontMetrics().height(),int(std::ceil(doc.size().height())));
            const auto time=cfg.value("showTime").toBool()?QDateTime::fromMSecsSinceEpoch(it->at).toString("HH:mm"):QString();
            StudioClover::Art::Tile tile;
            if(theme){
                const auto page=own.draw(*theme,{it->name,it->role,time,face,faces},doc,bodyHeight,em,wide);tile={page,0,page.height()};
            }else if(clover)tile=art.draw({it->name,it->role,time,it->id+it->login,face},doc,bodyHeight);
            else{
                int lines=0;
                for(auto block=doc.begin();block.isValid();block=block.next())lines+=block.layout()->lineCount();
                StudioChatArt::Pen measure(p,unit,key,wide);
                const int high=int(std::ceil(measure.height(bodyHeight/unit)*unit));
                QImage page(wide,high,QImage::Format_ARGB32_Premultiplied);page.fill(Qt::transparent);
                QPainter ink(&page);ink.setRenderHint(QPainter::Antialiasing);
                StudioChatArt::Pen(ink,unit,key,wide).draw({it->name,it->role,time,face,faces},doc,bodyHeight/unit,qMin(5,lines));ink.end();
                tile={page,0,high};
            }
            const int top=art.place(p,tile,bottom,!shown);
            if(top<0)break;
            art.used.insert(tileKey,tile);bottom=top;++shown;
        }
        p.end();
        art.ready.swap(art.used);
        return shown?canvas:QImage();
    }
};
struct Layer final:StudioNative::Painted,StudioNative::Sizable {
    static constexpr QSize least{200,100},most{1920,2160};
    QSize drawn;
    Layer(){areaWidth=420;areaHeight=720;}
    void resized() override {next=0;}
    int seen=-1;
    Paper paper;
    void draw(qint64 now) override {
        next=now+100;
        auto &data=buffer();
        QList<Message> messages;
        QJsonObject cfg;
        QHash<QString,QImage> pictures;
        {
            QMutexLocker lock(&data.guard);
            if(seen==data.revision&&drawn==QSize(int(areaWidth),int(areaHeight))&&(!paper.expiry||now<paper.expiry))return;
            seen=data.revision;messages=data.messages;cfg=data.prefs;pictures=data.images;
        }
        const int wide=int(areaWidth),tall=int(areaHeight);
        drawn=QSize(wide,tall);
        visible=false;
        const auto canvas=paper.compose(messages,cfg,pictures,StudioTheme::library().find(cfg.value("theme").toString()),wide,tall,now);
        if(canvas.isNull())return;
        picture=canvas;fresh=true;visible=true;
    }
};
static void install(){
    QSettings prefs(QCoreApplication::applicationDirPath()+"/../../config/studio-glass.ini",QSettings::IniFormat);
    StudioTheme::library().open(QCoreApplication::applicationDirPath()+"/../../config/studio-chat-themes");
    settings(QJsonDocument::fromJson(prefs.value("chat").toByteArray()).object());
    new Client(qApp);
    obs_source_info info{};
    info.id="kr4v3r_chat";info.type=OBS_SOURCE_TYPE_INPUT;info.output_flags=OBS_SOURCE_VIDEO;info.icon_type=OBS_ICON_TYPE_TEXT;
    info.get_name=[](void *)->const char *{return "KR4V3R Chat";};
    info.create=[](obs_data_t *cfg,obs_source_t *src)->void *{auto *d=new Layer;d->bind(src,Layer::least,Layer::most);d->load(cfg);return d;};
    info.get_defaults=[](obs_data_t *cfg){StudioNative::Sizable::defaults(cfg,420,720);};
    info.update=[](void *ptr,obs_data_t *cfg){auto *d=static_cast<Layer *>(ptr);d->load(cfg);d->next=0;};
    info.get_properties=[](void *){auto *props=obs_properties_create();StudioNative::Sizable::fields(props,Layer::least,Layer::most);return props;};
    info.destroy=[](void *ptr){
        auto *d=static_cast<Layer *>(ptr);
        d->finish();
        delete d;
    };
    info.show=[](void *){++buffer().showing;};
    info.hide=[](void *){--buffer().showing;};
    info.get_width=[](void *ptr)->uint32_t{return static_cast<Layer *>(ptr)->areaWidth;};
    info.get_height=[](void *ptr)->uint32_t{return static_cast<Layer *>(ptr)->areaHeight;};
    info.video_render=[](void *ptr,gs_effect_t *){static_cast<Layer *>(ptr)->render();};
    obs_register_source(&info);
}
}
