#include <QBuffer>
#include <QImageReader>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QTextDocument>
#include <QTextBlock>
#include <QTextBoundaryFinder>
#include <QLinearGradient>
#include <QTextLayout>
#include <QAbstractTextDocumentLayout>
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
// The whole text is laid out as usual, so the frame does not change; only a part of it is seen.
struct FlowDocument : QTextDocument {
    int offset=0;               // whole pixels: otherwise every line jumps in its own moment
    int reveal=-1;              // letters which are already typed, -1 is all of them
    bool fade=false;
    void drawContents(QPainter *target,const QRectF &area){
        if(!fade&&!offset&&reveal<0){QTextDocument::drawContents(target,area);return;}
        if(!reveal)return;
        // The strip lies on the pixels of the page, the letters in it have the same fraction of a pixel as the still text.
        const auto corner=target->transform().map(area.topLeft());
        const QPoint at(int(std::floor(corner.x())),int(std::floor(corner.y())));
        QImage strip(int(std::ceil(area.width()))+2,int(std::ceil(area.height()))+2,QImage::Format_ARGB32_Premultiplied);
        strip.fill(Qt::transparent);
        QPainter ink(&strip);ink.setRenderHints(target->renderHints());
        ink.translate(corner-at-area.topLeft()-QPointF(0,offset));
        if(reveal>0){
            QPainterPath clip;
            for(auto block=begin();block.isValid();block=block.next()){
                const auto *layout=block.layout();
                const int end=reveal-block.position();
                for(int i=0;i<layout->lineCount();++i){
                    const auto line=layout->lineAt(i);
                    if(end<=line.textStart())break;
                    auto rect=line.rect().translated(layout->position()).adjusted(-2,0,2,0);
                    if(end<line.textStart()+line.textLength()){
                        const double x=layout->position().x()+line.cursorToX(end);
                        if(block.textDirection()==Qt::RightToLeft)rect.setLeft(x);else rect.setRight(x);
                    }
                    clip.addRect(rect);
                }
            }
            ink.setClipPath(clip);
        }
        QAbstractTextDocumentLayout::PaintContext what;      // QTextDocument::drawContents would replace the clip of the typing
        what.clip=area.translated(0,offset);
        documentLayout()->draw(&ink,what);
        if(fade){
            ink.resetTransform();ink.setClipping(false);
            QLinearGradient mask(0,0,0,strip.height());
            mask.setColorAt(0,QColor(0,0,0,155));mask.setColorAt(.09,Qt::black);
            mask.setColorAt(.91,Qt::black);mask.setColorAt(1,QColor(0,0,0,155));
            ink.setCompositionMode(QPainter::CompositionMode_DestinationIn);
            ink.fillRect(strip.rect(),QBrush(mask));
        }
        ink.end();
        target->save();target->resetTransform();target->drawImage(at,strip);target->restore();
    }
};
struct Message {
    QString id,user,login,name,text;
    qint64 at;
    QHash<QString,QString> icons;
    QString role; // "label|color"
    bool highlighted=false;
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
        auto name=QString::fromUtf8(tags.value("display-name")).replace("\\s"," ");
        if(skipped(login,name,body,prefs))return;
        const auto id=QString::fromUtf8(tags.value("id"));
        if(!id.isEmpty())for(const auto &m:messages)if(m.id==id)return;
        roomId=QString::fromLatin1(tags.value("room-id"));
        messages.append(Message{id,QString::fromUtf8(tags.value("user-id")),login,name.isEmpty()?login:name.left(40),body,QDateTime::currentMSecsSinceEpoch(),twitchCodes(body,tags.value("emotes")),roleOf(tags.value("badges")),tags.value("msg-id")=="highlighted-message"});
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
    // A bot added to the list disappears at once, not only from the next message on.
    data.messages.removeIf([&](const Message &m){return skipped(m.login,m.name,m.text,obj);});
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
    // Only for the chat above the game: how much of the card is left and how dark the card under it is.
    double fill=1,shade=0;
    static QColor readable(QColor c){
        if(qGray(c.rgb())<120){float h,s,l;c.getHslF(&h,&s,&l);c=QColor::fromHslF(qMax(0.f,h),s,.86f);}
        for(int i=0;i<12&&qGray(c.rgb())<205;++i)c=QColor((c.red()*7+255)/8,(c.green()*7+255)/8,(c.blue()*7+255)/8);
        return c;
    }
    // The card fades into a dark one with a frame, the words on it stay as they are.
    QImage backing(const std::function<QImage(int)> &draw,bool pale,bool bare) const {
        auto page=draw(8);
        if(page.isNull())return page;
        if(!bare)dissolve(page,1-fill);                 // a theme without a card has nothing else under the words
        if(fill>0){
            auto card=draw(1);
            if(pale){QPainter q(&card);q.setCompositionMode(QPainter::CompositionMode_SourceAtop);q.fillRect(card.rect(),QColor(8,11,16,160));}   // light letters on a light card
            QPainter p(&page);p.setOpacity(fill);p.drawImage(0,0,card);
        }
        return page;
    }
    static void dissolve(QImage &page,double rest){
        QPainter p(&page);p.setCompositionMode(QPainter::CompositionMode_DestinationIn);p.fillRect(page.rect(),QColor(0,0,0,qRound(255*rest)));
    }
    // A dark edge around every letter: it is read on snow as well as in a cave.
    void edged(QImage &page,const QImage &words,double em,int edge) const {
        if(page.isNull()||words.isNull())return;
        // Only the rows with letters: a moving text is drawn many times a second.
        const auto empty=[&](int y){const auto *row=reinterpret_cast<const QRgb *>(words.constScanLine(y));for(int x=0;x<words.width();++x)if(row[x])return false;return true;};
        int top=0,end=words.height();
        while(top<end&&empty(top))++top;
        while(end>top&&empty(end-1))--end;
        if(top==end)return;
        auto dark=words.copy(0,top,words.width(),end-top);
        {QPainter p(&dark);p.setCompositionMode(QPainter::CompositionMode_SourceIn);p.fillRect(dark.rect(),QColor(4,6,10,edge));}
        QPainter p(&page);const int by=qMax(1,qRound(.07*em));
        for(int y=-1;y<=1;++y)for(int x=-1;x<=1;++x)if(x||y)p.drawImage(x*by,top+y*by,dark);
        p.drawImage(0,0,words);
    }
    QHash<QString,int> spans;           // how long the text of a message moves, ms
    int step=0;                         // ms to the next picture of a moving text, 0: nothing moves
    // A null picture means an empty chat. `theme` is a look made by the streamer, or null.
    QImage compose(const QList<Message> &messages,const QJsonObject &cfg,const QHash<QString,QImage> &pictures,StudioTheme::Theme theme,int wide,int tall,qint64 now){
        expiry=0;step=0;
        if(messages.isEmpty()){spans.clear();return {};}
        const auto mode=cfg.value("flowMode").toString("classic");
        const bool flow=mode!="classic";
        const int speed=qBound(10,cfg.value("flowSpeed").toInt(30),80);
        const int cap=flow?qBound(2,cfg.value("flowLines").toInt(3),5):5;
        const bool adaptive=flow&&cfg.value("flowAdaptive").toBool(true);
        const bool fade=flow&&cfg.value("flowFade").toBool(true);
        auto wake=[&](qint64 when){if(!expiry||when<expiry)expiry=when;};
        const int life=qBound(0,cfg.value("lifetime").toInt(30),3600);
        const int count=cfg.value("maxMessages").toInt();
        auto key=StudioClover::theme(StudioTheme::library().current(cfg.value("theme").toString()),cfg.value("channel").toString());
        // Shared by the stream source and the screen overlay, even for hand-edited settings.
        if(key=="tavern"){
            theme=StudioTheme::tavernFor(cfg.value("channel").toString());
            if(!theme)key=QStringLiteral("glass");
        }
        const bool clover=!theme&&key=="clover";
        // A narrow chat makes large letters smaller, otherwise no word would fit.
        const double em=qMin(16*qBound(40,cfg.value("fontSize").toInt(100),700)/100.,wide/15.);
        if(theme)key=theme->id+"@"+QString::number(theme->edition);
        else if(!clover)key=QString::fromLatin1(StudioChatArt::look(key)->key);
        const double unit=em/24;                    // of the drawing of the other looks
        const bool faces=cfg.value("showAvatars").toBool(true)&&fill>0,veil=fill<1;
        const bool bare=veil&&theme&&theme->shape=="none",dim=fill<.8||bare;                     // dark letters would be lost on the dark card
        const auto letters=theme?theme->textColor:clover?QColor("#effff0"):StudioChatArt::textColor(key);
        const bool pale=dim&&qGray(letters.rgb())<120;
        const QColor title=dim?readable(theme?theme->nameColor:clover?QColor(124,255,138):QColor(QString::fromLatin1(StudioChatArt::look(key)->accent))):QColor();
        art.prepare(em,key,faces,wide);
        QImage canvas(wide,tall,QImage::Format_ARGB32_Premultiplied);
        canvas.fill(Qt::transparent);
        QPainter p(&canvas);p.setRenderHint(QPainter::Antialiasing);
        QFont font;
        font.setFamilies(clover?QStringList{QStringLiteral("Manrope"),QStringLiteral("Segoe UI")}:StudioChatArt::family(key));
        if(theme)font=StudioTheme::textFont(*theme,em);
        font.setPixelSize(qRound(em));p.setFont(font);
        if(mode=="spot"){font.setPixelSize(qRound(em*1.15));p.setFont(font);}
        int bottom=clover?tall-qRound(.35*em):tall,shown=0;
        art.used.clear();
        for(auto it=messages.crbegin();it!=messages.crend()&&(bottom>50||!shown);++it){
            if(count>0&&shown>=count)break;
            const qint64 age=qMax<qint64>(0,now-it->at);
            const bool priority=it->highlighted||it->role.startsWith(QStringLiteral("Модератор|"))||it->role.startsWith(QStringLiteral("Стример|"));
            // Enough time to read a text to its end, the same as in the browser chat.
            const auto name=it->id+"/"+it->login+"/"+QString::number(it->at);
            const int bonus=adaptive?qMin(30000,qMax(priority?4000:0,spans.contains(name)?spans.value(name)+2500-life*1000:0)):0;
            if(life>0){
                const auto until=it->at+life*1000+bonus;
                if(until<=now)continue;
                wake(until);
            }
            const auto face=faces?pictures.value("@"+it->login):QImage();
            auto tileKey=it->id+it->login+it->text+(face.isNull()?"-":"+")+(cfg.value("showTime").toBool()?"t":"");
            if(cfg.value("showEmotes").toBool(true))for(const auto &word:it->text.split(' '))tileKey+=pictures.contains(":"+word)?'1':'0';
            if(flow)tileKey+=mode+QString("/%1/%2/%3/%4").arg(cap).arg(speed).arg(int(fade)).arg(it->at);
            if(const auto old=art.ready.constFind(tileKey);old!=art.ready.cend()){
                const int top=art.place(p,*old,bottom,!shown);
                if(top<0)break;
                art.used.insert(tileKey,*old);bottom=top;++shown;continue;
            }
            FlowDocument doc;
            doc.setDocumentMargin(0);doc.setDefaultFont(font);doc.setTextWidth(theme?StudioTheme::textRoom(*theme,em,faces,wide):clover?art.textWidth(wide):StudioChatArt::Pen::textRoom(unit,faces,wide)*unit);
            QTextCursor cursor(&doc);
            QTextCharFormat format;
            format.setForeground(pale?QColor("#f8f9fd"):letters);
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
            const int height=int(std::ceil(doc.size().height()));
            int bodyHeight=qMin(cap*p.fontMetrics().height(),height);
            bool moving=false;
            if(flow){
                const auto *lines=doc.begin().layout();
                bodyHeight=lines->lineCount()>=cap?qMin(height,int(std::ceil(lines->lineAt(cap-1).rect().bottom()))):height;
                const int travel=height-bodyHeight,start=mode=="cinema"&&!priority?bodyHeight:0;
                int typing=0,wait=100;
                if(mode=="type"&&!priority&&it->text.size()<=280){
                    const auto text=doc.toPlainText();
                    QTextBoundaryFinder finder(QTextBoundaryFinder::Grapheme,text);
                    int n=0,pos=0,end=0;
                    while((pos=finder.toNextBoundary())>=0)if(++n<=age*speed/1000+1)end=pos;
                    typing=n*1000/speed;
                    if(age<typing){moving=true;doc.reveal=end;wait=1000/speed;}
                }
                int span=typing;
                if(travel||start){
                    const int delay=start?0:qMax(1500,int(double(typing)*bodyHeight/qMax(1,height)));
                    const int duration=qBound(1,qMax(typing-delay,int(1000.*(travel+start)/speed)),30000);
                    const double progress=qBound(0.,double(age-delay)/duration,1.);
                    doc.offset=qRound(-start+(travel+start)*progress);
                    doc.fade=fade&&travel>0;
                    span=qMax(span,delay+duration);
                    if(progress<1){moving=true;wait=age<delay?qMin(wait,int(delay-age)+1):qMin(wait,duration/(travel+start));}
                }
                spans.insert(name,span);
                if(moving){wait=qBound(15,wait,100);step=step?qMin(step,wait):wait;wake(now+wait);}
            }
            const auto time=cfg.value("showTime").toBool()?QDateTime::fromMSecsSinceEpoch(it->at).toString("HH:mm"):QString();
            StudioClover::Art::Tile tile;
            std::function<QImage(int)> draw;
            if(theme)draw=[&](int part){
                own.part=part;own.shade=shade;own.title=title;
                const auto page=own.draw(*theme,{it->name,it->role,time,face,faces},doc,bodyHeight,em,wide);
                tile.above=0;tile.step=page.height();return page;
            };
            else if(clover)draw=[&](int part){
                art.part=part;art.shade=shade;art.bright=veil;
                const auto page=art.draw({it->name,it->role,time,it->id+it->login,face},doc,bodyHeight);
                tile.above=page.above;tile.step=page.step;return page.picture;
            };
            else draw=[&](int part){
                int lines=0;
                for(auto block=doc.begin();block.isValid();block=block.next())lines+=block.layout()->lineCount();
                StudioChatArt::Pen measure(p,unit,key,wide);
                const int high=int(std::ceil(measure.height(bodyHeight/unit)*unit));
                QImage page(wide,high,QImage::Format_ARGB32_Premultiplied);page.fill(Qt::transparent);
                QPainter ink(&page);ink.setRenderHint(QPainter::Antialiasing);
                StudioChatArt::Pen pen(ink,unit,key,wide);pen.part=part;pen.shade=shade;pen.title=title;
                pen.draw({it->name,it->role,time,face,faces},doc,bodyHeight/unit,qMin(cap,lines));ink.end();
                tile.above=0;tile.step=high;return page;
            };
            const int edge=dim||qGray(letters.rgb())>=120?qRound(130*(pale||bare?1.:qMin(1.,2*(1-fill)))):0;
            if(!flow){
                tile.picture=veil?backing(draw,pale,bare):draw(7);
                if(veil)edged(tile.picture,draw(6),em,edge);
            }else{
                // The card is drawn once, then only the letters on it.
                const auto cardKey="card/"+tileKey;
                if(const auto old=art.ready.constFind(cardKey);old!=art.ready.cend())tile=*old;
                else{tile.picture=veil?backing(draw,pale,bare):draw(3);if(veil)edged(tile.picture,draw(2),em,edge);}
                if(moving)art.used.insert(cardKey,tile);
                const auto text=draw(4);
                if(veil)edged(tile.picture,text,em,edge);
                else if(!tile.picture.isNull()&&!text.isNull()){QPainter w(&tile.picture);w.drawImage(0,0,text);}
            }
            const int top=art.place(p,tile,bottom,!shown);
            if(top<0)break;
            if(!moving)art.used.insert(tileKey,tile);
            bottom=top;++shown;
        }
        if(spans.size()>300)spans.clear();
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
        next=now+(paper.step?paper.step:100);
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
        if(paper.step)next=now+paper.step;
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
