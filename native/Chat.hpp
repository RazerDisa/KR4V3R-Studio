#include <QSet>
#include <QJsonDocument>
#include <QSslSocket>
#include <QRandomGenerator>
#include <atomic>
namespace StudioChat {
struct Message {
    QString id,user,login,name,text;
    qint64 at;
};
struct Buffer {
    QMutex guard;
    QList<Message> messages;
    QJsonObject prefs;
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
        messages.append(Message{id,QString::fromUtf8(tags.value("user-id")),login,name.isEmpty()?login:name.left(40),body,QDateTime::currentMSecsSinceEpoch()});
        while(messages.size()>100)messages.removeFirst();
        ++revision;
    }
};
static Buffer &buffer(){static Buffer data;return data;}
static void settings(QJsonObject obj){
    auto &data=buffer();
    QMutexLocker lock(&data.guard);
    if(data.prefs.value("channel")!=obj.value("channel"))data.messages.clear();
    data.prefs=obj;++data.revision;
}
class Client final : public QObject {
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
struct Layer {
    gs_texture_t *texture=nullptr;
    int seen=-1;
    qint64 expiry=0,next=0;
    bool visible=false;
    void refresh(qint64 now){
        next=now+100;
        auto &data=buffer();
        QList<Message> messages;
        QJsonObject cfg;
        {
            QMutexLocker lock(&data.guard);
            if(seen==data.revision&&(!expiry||now<expiry))return;
            seen=data.revision;messages=data.messages;cfg=data.prefs;
        }
        expiry=0;visible=false;
        if(messages.isEmpty())return;
        const int life=qBound(0,cfg.value("lifetime").toInt(30),3600);
        const int count=cfg.value("maxMessages").toInt();
        const int size=qBound(14,22*qBound(40,cfg.value("fontSize").toInt(100),300)/100,54);
        struct Theme{const char *bg,*accent;int radius;};
        static const QHash<QString,Theme> themes{
            {"clover",{"#10271f","#7cff8a",18}},{"glass",{"#263044","#bbdcff",26}},
            {"aurora",{"#191138","#56fce2",20}},{"manga",{"#181820","#ff565f",2}},
            {"console",{"#03150c","#42ff79",0}},{"sakura",{"#401d31","#ffa7d4",24}},
            {"lunar",{"#191939","#ffd579",22}},{"arcade",{"#280d47","#e572ff",4}},
            {"paper",{"#fcf3dd","#844321",4}},{"ember",{"#331609","#ff924d",9}},
            {"ocean",{"#04243a","#59cbff",24}},{"minimal",{"#151719","#dadada",8}},
            {"berry",{"#400e2f","#ff76a4",28}},{"cyber",{"#0b1128","#d2ff46",0}},
            {"broadcast",{"#112846","#5ea0ff",5}}};
        const auto key=cfg.value("theme").toString("clover");
        const auto style=themes.value(key,themes.value("clover"));
        QColor bg(QString::fromLatin1(style.bg)),accent(QString::fromLatin1(style.accent));
        bg.setAlpha(key=="glass"?170:226);
        QImage canvas(420,720,QImage::Format_ARGB32_Premultiplied);
        canvas.fill(Qt::transparent);
        QPainter p(&canvas);p.setRenderHint(QPainter::Antialiasing);
        QFont font(key=="console"?QStringLiteral("Consolas"):QStringLiteral("Segoe UI"));
        int bottom=717,shown=0;
        for(auto it=messages.crbegin();it!=messages.crend()&&bottom>50;++it){
            if(count>0&&shown>=count)break;
            if(life>0){
                const auto until=it->at+life*1000;
                if(until<=now)break;
                expiry=until;
            }
            font.setPixelSize(size);font.setBold(false);p.setFont(font);
            const int flags=int(Qt::AlignLeft)|int(Qt::TextWrapAnywhere);
            const auto bodyHeight=qMin(5*p.fontMetrics().height(),p.boundingRect(QRect(0,0,378,10000),flags,it->text).height());
            const int h=bodyHeight+size+38;
            if(bottom<h+2)break;
            const int y=bottom-h;
            p.setPen(QPen(accent,1.5));p.setBrush(bg);p.drawRoundedRect(QRectF(3,y,414,h),style.radius,style.radius);
            p.setPen(key=="paper"?QColor("#241b17"):QColor(Qt::white));
            p.drawText(QRect(21,y+size+24,378,bodyHeight),flags,it->text);
            font.setBold(true);font.setPixelSize(qMax(14,size-3));p.setFont(font);p.setPen(accent);
            auto title=it->name;
            if(cfg.value("showTime").toBool())title=QDateTime::fromMSecsSinceEpoch(it->at).toString("HH:mm  ")+title;
            p.drawText(QRect(21,y+9,378,size+10),Qt::AlignVCenter|Qt::AlignLeft,p.fontMetrics().elidedText(title,Qt::ElideRight,378));
            bottom=y-10;++shown;
        }
        p.end();
        if(!shown)return;
        if(!texture)texture=gs_texture_create(420,720,GS_BGRA,1,nullptr,GS_DYNAMIC);
        if(texture){gs_texture_set_image(texture,canvas.constBits(),uint32_t(canvas.bytesPerLine()),false);visible=true;}
        else seen=-1;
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
        if(d->texture){obs_enter_graphics();gs_texture_destroy(d->texture);obs_leave_graphics();}
        delete d;
    };
    info.show=[](void *){++buffer().showing;};
    info.hide=[](void *){--buffer().showing;};
    info.get_width=[](void *)->uint32_t{return 420;};
    info.get_height=[](void *)->uint32_t{return 720;};
    info.video_render=[](void *ptr,gs_effect_t *){
        auto *d=static_cast<Layer *>(ptr);
        auto now=QDateTime::currentMSecsSinceEpoch();
        if(now>=d->next||d->next>now+100)d->refresh(now);
        if(d->visible)obs_source_draw(d->texture,0,0,0,0,false);
    };
    obs_register_source(&info);
}
}
