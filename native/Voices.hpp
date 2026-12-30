// Voices, effects, text filters and chat commands of the speech queue. Voices and the choice of
// every viewer live in the file of Stream Panel (data/tts/settings.json).
#include <QtEndian>
namespace StudioVoices {
struct Effect {const char *key;QString title;QStringList names;};
static const QList<Effect> &effects(){
    static const QList<Effect> list{{"none",QStringLiteral("Без эффекта"),{QStringLiteral("чисто"),"none"}},{"echo",QStringLiteral("Эхо"),{QStringLiteral("эхо"),"echo"}},
        {"cave",QStringLiteral("Пещера"),{QStringLiteral("пещера"),QStringLiteral("зал"),"cave","reverb"}},{"radio",QStringLiteral("Рация"),{QStringLiteral("рация"),QStringLiteral("радио"),"radio"}},
        {"phone",QStringLiteral("Телефон"),{QStringLiteral("телефон"),"phone"}},{"robot",QStringLiteral("Робот"),{QStringLiteral("робот"),"robot"}},
        {"underwater",QStringLiteral("Под водой"),{QStringLiteral("вода"),QStringLiteral("подводой"),"underwater"}},{"megaphone",QStringLiteral("Мегафон"),{QStringLiteral("мегафон"),QStringLiteral("рупор"),"megaphone"}}};
    return list;
}
static QString findEffect(QString name){
    name=name.trimmed().toLower();
    for(const auto &e:effects())if(name==QLatin1String(e.key)||e.names.contains(name))return QLatin1String(e.key);
    return {};
}
// Mono 16 bit 24 kHz.
struct Filter {
    double b0=1,b1=0,b2=0,a1=0,a2=0,x1=0,x2=0,y1=0,y2=0;
    void set(bool high,double hz,double q){
        const double w=2*M_PI*hz/24000,c=std::cos(w),alpha=std::sin(w)/(2*std::pow(10.,q/20)),a0=1+alpha;
        b0=(high?1+c:1-c)/2/a0;b1=(high?-(1+c):1-c)/a0;b2=b0;a1=-2*c/a0;a2=(1-alpha)/a0;
    }
    double run(double x){const double y=b0*x+b1*x1+b2*x2-a1*y1-a2*y2;x2=x1;x1=x;y2=y1;y1=y;return y;}
};
struct Line {
    std::vector<double> data;size_t at=0;
    explicit Line(double seconds):data(size_t(qMax(1.,seconds*24000)),0.){}
    double read() const {return data[at];}
    void write(double v){data[at]=v;at=(at+1)%data.size();}
};
static double bend(double x,double k){x=qBound(-1.,x,1.);return (3+k)*x*20*M_PI/180/(M_PI+k*std::abs(x));}
static QByteArray applyEffect(const QByteArray &pcm,const QString &name){
    if(pcm.isEmpty()||name.isEmpty()||name=="none")return pcm;
    const double tail=name=="echo"?1.6:name=="cave"?2.5:name=="megaphone"?0.3:0;
    const qsizetype count=pcm.size()/2,total=count+qsizetype(tail*24000);
    QByteArray result(total*2,0);
    Filter low,high;
    if(name=="radio"){high.set(true,600,0.7);low.set(false,2800,0.7);}
    if(name=="phone"){high.set(true,400,1.2);low.set(false,3200,1.2);}
    if(name=="megaphone"){high.set(true,900,0.7);low.set(false,4000,0.7);}
    Line echo(0.28),horn(0.12);
    std::vector<Line> combs{Line(0.0297),Line(0.0371),Line(0.0411),Line(0.0437)},passes{Line(0.005),Line(0.0017)};
    for(qsizetype i=0;i<total;++i){
        const double x=i<count?qFromLittleEndian<qint16>(pcm.constData()+i*2)/32768.:0,t=double(i)/24000;
        double y=x;
        if(name=="echo"){const double d=echo.read();echo.write(x+0.38*d);y=x+0.55*d;}
        else if(name=="cave"){
            double wet=0;
            for(auto &comb:combs){const double d=comb.read();comb.write(x+d*std::pow(10.,-3.*double(comb.data.size())/24000/2.2));wet+=d;}
            for(auto &pass:passes){const double d=pass.read(),in=wet+0.7*d;pass.write(in);wet=d-0.7*in;}
            y=0.6*x+0.28*wet;
        }else if(name=="radio")y=0.8*bend(low.run(high.run(x)),60);
        else if(name=="phone")y=bend(low.run(high.run(x)),15);
        else if(name=="robot")y=1.6*x*std::sin(2*M_PI*55*t);
        else if(name=="underwater"){if(i%32==0)low.set(false,550+200*std::sin(2*M_PI*3*t),4);y=1.4*low.run(x);}
        else if(name=="megaphone"){const double d=bend(low.run(high.run(x)),25);y=d+0.3*horn.read();horn.write(d);}
        y=std::abs(y)<0.8?y:std::copysign(0.8+0.2*std::tanh((std::abs(y)-0.8)/0.2),y);
        qToLittleEndian<qint16>(qint16(std::lround(qBound(-1.,y,1.)*32767)),result.data()+i*2);
    }
    return result;
}
static QByteArray scaled(QByteArray pcm,int volume){
    for(qsizetype i=0;i+1<pcm.size();i+=2)qToLittleEndian<qint16>(qint16(int(qFromLittleEndian<qint16>(pcm.constData()+i))*qBound(0,volume,100)/100),pcm.data()+i);
    return pcm;
}
static QByteArray resample(const QByteArray &pcm,int from,int channels){
    if(from==24000&&channels==1)return pcm;
    if(from<=0||channels<=0)return {};
    const qsizetype frames=pcm.size()/2/channels,count=qsizetype(double(frames)*24000/from);
    auto at=[&](qsizetype f){f=qMin(f,frames-1);int sum=0;for(int c=0;c<channels;++c)sum+=qFromLittleEndian<qint16>(pcm.constData()+(f*channels+c)*2);return double(sum)/channels;};
    QByteArray out(count*2,0);
    for(qsizetype i=0;i<count;++i){const double x=double(i)*from/24000;const auto f=qsizetype(x);qToLittleEndian<qint16>(qint16(at(f)+(at(f+1)-at(f))*(x-double(f))),out.data()+i*2);}
    return out;
}
static QByteArray wave(const QByteArray &file){
    if(!file.startsWith("RIFF")||file.mid(8,4)!="WAVE")return {};
    int rate=0,channels=0;
    for(qsizetype at=12;at+8<=file.size();){
        const auto id=file.mid(at,4);const auto size=qsizetype(qFromLittleEndian<quint32>(file.constData()+at+4));at+=8;
        if(id=="fmt "&&at+16<=file.size()){
            if(qFromLittleEndian<quint16>(file.constData()+at+14)!=16)return {};
            channels=qFromLittleEndian<quint16>(file.constData()+at+2);rate=int(qFromLittleEndian<quint32>(file.constData()+at+4));
        }
        if(id=="data")return resample(file.mid(at,size).left(file.mid(at,size).size()/2*2),rate,channels);
        at+=size+size%2;
    }
    return {};
}
// ---- text ----
static QRegularExpression rx(const QString &pattern){return QRegularExpression(pattern,QRegularExpression::UseUnicodePropertiesOption|QRegularExpression::CaseInsensitiveOption);}
static QString cleaned(QString text,const QJsonObject &s,int bits,QString *reason){
    auto refuse=[&](const QString &why){if(reason)*reason=why;return QString();};
    static const auto cheers=rx("(^|\\s)(?:cheer|biblethump|cheerwhal|corgo|uni|showlove|party|seemsgood|pride|kappa|frankerz|heyguys|dansgame|elegiggle|trihard|kreygasm|4head|swiftrage|notlikethis|failfish|vohiyo|pjsalt|mrdestructoid|bday|ripcheer|shamrock)\\d+(?=\\s|$)");
    static const auto links=rx("(?:https?://|www\\.)\\S+|\\b[\\p{L}\\p{N}-]+(?:\\.[\\p{L}\\p{N}-]+)*\\.(?:com|ru|net|org|tv|gg|io|me|ly|be|xyz|info|рф|su|ua|by|kz|co|app|dev|link|site|online|shop|pro|cc|to)\\b(?:/\\S*)?");
    static const auto hidden=rx("[\\x{0000}-\\x{0008}\\x{000e}-\\x{001f}\\x{007f}\\x{200b}-\\x{200f}\\x{2060}-\\x{206f}\\x{feff}\\x{e0000}-\\x{e007f}]"),marks=rx("(\\p{M}{2})\\p{M}+");
    if(bits)text.replace(cheers,"\\1");
    if(s.value("removeLinks").toBool())text.replace(links,QStringLiteral(" ссылка "));
    text=text.remove(hidden).replace(marks,"\\1").simplified();
    QStringList banned;
    for(const auto &word:s.value("bannedWords").toString().toLower().replace(QChar(0x451),QChar(0x435)).split(',',Qt::SkipEmptyParts))if(!word.trimmed().isEmpty())banned<<word.trimmed();
    if(!banned.isEmpty()){
        const bool replace=s.value("bannedWordsAction").toString()=="replace";
        const auto whole=text.toLower().replace(QChar(0x451),QChar(0x435));
        auto words=text.split(' ');bool found=false;
        for(const auto &bad:banned)if(whole.contains(bad))found=true;
        if(found&&!replace)return refuse(QStringLiteral("запрещённое слово"));
        for(auto &word:words){
            const auto plain=word.toLower().replace(QChar(0x451),QChar(0x435));
            for(const auto &bad:banned)if(plain.contains(bad)){word=QStringLiteral("пи-ип");break;}
        }
        text=words.join(' ');
        // A phrase of several words cannot be replaced word by word.
        for(const auto &bad:banned)if(bad.contains(' '))text.replace(rx(QRegularExpression::escape(bad)),QStringLiteral("пи-ип"));
    }
    if(const int n=s.value("maxRepeatChars").toInt();n>0)text.replace(QRegularExpression(QStringLiteral("(.)\\1{%1,}").arg(n),QRegularExpression::UseUnicodePropertiesOption),QStringLiteral("\\1").repeated(n));
    if(const int n=s.value("maxRepeatWords").toInt();n>0){
        QStringList out;int run=0;
        for(const auto &word:text.split(' ',Qt::SkipEmptyParts)){
            run=!out.isEmpty()&&!out.last().compare(word,Qt::CaseInsensitive)?run+1:1;
            if(run<=n)out<<word;
        }
        text=out.join(' ');
    }
    const auto points=text.toUcs4();const int most=qBound(1,s.value("messageLimit").toInt(300),500);
    if(points.size()>most){
        text=QString::fromUcs4(reinterpret_cast<const char32_t *>(points.constData()),most);
        if(const auto space=text.lastIndexOf(' ');space>most*0.6)text=text.left(space);
    }
    text=text.trimmed();
    static const auto sound=rx("[\\p{L}\\p{N}]");
    return sound.match(text).hasMatch()?text:refuse(QStringLiteral("пустое сообщение"));
}
struct Segment {QString lang,text;};
static QList<Segment> segments(const QString &text){
    static const QString latin="aeopcxykmthbAEOPCXYKMTHB",russian=QStringLiteral("аеорсхукмтнвАЕОРСХУКМТНВ");
    static const auto tokens=QRegularExpression("\\s+|\\S+");
    QList<Segment> list;QString pending;
    for(auto it=tokens.globalMatch(text);it.hasNext();){
        auto token=it.next().captured();
        int ru=0,en=0;
        for(const auto c:token){if(c.script()==QChar::Script_Cyrillic)++ru;else if(c.script()==QChar::Script_Latin)++en;}
        if(!ru&&!en){
            if(token.trimmed().isEmpty())token=" ";
            if(list.isEmpty())pending+=token;else list.last().text+=token;
            continue;
        }
        const QString lang=ru>=en?"ru":"en";
        if(ru&&en){const auto &from=lang=="ru"?latin:russian,&to=lang=="ru"?russian:latin;for(auto &c:token)if(const auto i=from.indexOf(c);i>=0)c=to.at(i);}
        if(!list.isEmpty()&&list.last().lang==lang)list.last().text+=token;else list.append({lang,pending+token});
        pending.clear();
    }
    if(list.isEmpty())return pending.trimmed().isEmpty()?list:QList<Segment>{{"ru",pending.trimmed()}};
    if(list.size()>12){
        qsizetype ru=0,en=0;QString all;
        for(const auto &s:list){(s.lang=="ru"?ru:en)+=s.text.size();all+=s.text;}
        return {{ru>=en?"ru":"en",all.trimmed()}};
    }
    for(auto &s:list)s.text=s.text.trimmed();
    return list;
}
// ---- voices ----
static QJsonArray defaults(){
    struct Row {const char *id,*aliases,*engine,*voice;int rate,pitch;const char *effect;};
    static const Row rows[]{
        {"дмитрий","dmitry,дима","edge","ru-RU-DmitryNeural",0,0,"none"},{"светлана","svetlana,света","edge","ru-RU-SvetlanaNeural",0,0,"none"},{"гугл","google,гугла","google","ru",0,0,"none"},{"робот","robot,браузер","browser","",0,0,"none"},
        {"эндрю","andrew","edge","en-US-AndrewMultilingualNeural",0,0,"none"},{"эмма","emma","edge","en-US-EmmaMultilingualNeural",0,0,"none"},{"брайан","brian","edge","en-US-BrianMultilingualNeural",0,0,"none"},{"ава","ava","edge","en-US-AvaMultilingualNeural",0,0,"none"},
        {"уильям","william","edge","en-AU-WilliamMultilingualNeural",0,0,"none"},{"флориан","florian,немец","edge","de-DE-FlorianMultilingualNeural",0,0,"none"},{"серафина","seraphina,немка","edge","de-DE-SeraphinaMultilingualNeural",0,0,"none"},{"реми","remy,француз","edge","fr-FR-RemyMultilingualNeural",0,0,"none"},
        {"вивьен","vivienne,француженка","edge","fr-FR-VivienneMultilingualNeural",0,0,"none"},{"джузеппе","giuseppe,итальянец","edge","it-IT-GiuseppeMultilingualNeural",0,0,"none"},{"хёнсу","хенсу,hyunsu,кореец","edge","ko-KR-HyunsuMultilingualNeural",0,0,"none"},{"талита","thalita,бразильянка","edge","pt-BR-ThalitaMultilingualNeural",0,0,"none"},
        {"остап","ostap","edge","uk-UA-OstapNeural",0,0,"none"},{"поліна","полина,polina","edge","uk-UA-PolinaNeural",0,0,"none"},{"даулет","daulet","edge","kk-KZ-DauletNeural",0,0,"none"},{"айгуль","aigul","edge","kk-KZ-AigulNeural",0,0,"none"},
        {"бурундук","chipmunk","edge","ru-RU-SvetlanaNeural",35,50,"none"},{"гелий","helium,шарик","edge","ru-RU-DmitryNeural",15,45,"none"},{"демон","demon","edge","ru-RU-DmitryNeural",-20,-50,"cave"},{"великан","giant","edge","ru-RU-DmitryNeural",-15,-35,"echo"},
        {"улитка","slow","edge","ru-RU-DmitryNeural",-45,0,"none"},{"торопыга","fast,быстрый","edge","ru-RU-SvetlanaNeural",90,0,"none"},{"киборг","cyborg","edge","ru-RU-DmitryNeural",0,-10,"robot"},{"рация","radio,диспетчер","edge","ru-RU-DmitryNeural",10,0,"radio"},
        {"оператор","phone,телефон","edge","ru-RU-SvetlanaNeural",0,0,"phone"},{"призрак","ghost","edge","ru-RU-SvetlanaNeural",-25,-10,"cave"},{"водолаз","diver","edge","ru-RU-DmitryNeural",-10,0,"underwater"},{"митинг","megaphone,рупор","edge","ru-RU-DmitryNeural",5,0,"megaphone"}};
    QJsonArray list;
    for(const auto &r:rows)list.append(QJsonObject{{"id",QString::fromUtf8(r.id)},{"aliases",QJsonArray::fromStringList(QString::fromUtf8(r.aliases).split(','))},{"engine",r.engine},{"voice",r.voice},{"voiceEn",""},{"rate",r.rate},{"pitch",r.pitch},{"effect",r.effect},{"speaker",0},{"enabled",true}});
    return list;
}
static QString partner(const QJsonObject &v,const QString &lang,const QStringList &piper){
    static const auto female=rx("Svetlana|Dariya|Polina|Aigul|Jenny|Aria|Emma|Ava|Seraphina|Vivienne|Thalita|Sonia|Libby|Natasha|Michelle|Elvira|Katja|Denise|Elsa|Isabella|Nanami|SunHi|Xiaoxiao|Xiaoyi|Clara|Zofia|Emel|Hiu|Francisca|Sabela|Paulina|Salma");
    static const auto cyrillic=rx("^(ru|uk|be|kk|bg|sr|mk|ky|tg|mn)([-_]|$)");
    const auto engine=v.value("engine").toString(),name=v.value("voice").toString(),other=v.value("voiceEn").toString();
    const bool ru=cyrillic.match(name).hasMatch();
    if(engine=="google"){const auto code=name.isEmpty()?QStringLiteral("ru"):name;return lang=="en"?(!other.isEmpty()?other:code.startsWith("en")?code:QStringLiteral("en")):ru?code:QStringLiteral("ru");}
    if(engine=="piper"){
        if(lang=="en"&&!other.isEmpty())return other;
        if(lang=="en"?name.startsWith("en"):ru)return name;
        for(const auto &p:piper)if(p.startsWith(lang))return p;
        return name;
    }
    if(name.contains("Multilingual"))return name;
    if(lang=="en")return !other.isEmpty()?other:name.startsWith("en-")?name:female.match(name).hasMatch()?QStringLiteral("en-US-JennyNeural"):QStringLiteral("en-US-GuyNeural");
    return ru?name:female.match(name).hasMatch()?QStringLiteral("ru-RU-SvetlanaNeural"):QStringLiteral("ru-RU-DmitryNeural");
}
static QJsonArray plan(const QString &text,const QJsonObject &voice,bool detect,const QStringList &piper){
    QJsonArray parts;
    for(const auto &s:detect?segments(text):QList<Segment>{{"ru",text}}){
        const auto name=partner(voice,s.lang,piper);
        if(!parts.isEmpty()&&parts.last().toObject().value("voice")==name){auto last=parts.last().toObject();last["text"]=last.value("text").toString()+" "+s.text;parts.replace(parts.size()-1,last);continue;}
        const auto code=name.left(2).toLower();
        parts.append(QJsonObject{{"text",s.text},{"voice",name},{"speaker",name==voice.value("voice").toString()?voice.value("speaker").toInt():0},
            {"google",voice.value("engine")=="google"?name:s.lang=="en"?QStringLiteral("en"):QStringList{"ru","uk","be","kk"}.contains(code)?code:QStringLiteral("ru")}});
    }
    return parts;
}
struct Pick {QString name,engine,effect;QJsonObject voice;bool ok() const {return !engine.isEmpty();}};   // engine: local or online
static QString newLogin(QString login){login=login.trimmed().toLower().remove('@');return QRegularExpression("^[a-z0-9_]{1,25}$").match(login).hasMatch()?login:QString();}
class Desk {
    QHash<QString,qint64> spoken;
    QHash<QString,QPair<qint64,qint64>> follows;                  // login: since when, when asked
    QHash<QString,QPair<QJsonObject,QString>> waiting;            // login: message and its text
    qint64 last=0;
    static int rank(const QJsonObject &m){return m.value("mod").toBool()?3:m.value("vip").toBool()?2:m.value("sub").toBool()?1:0;}
    static int needed(const QString &level){return level=="mods"?3:level=="vip"?2:level=="subs"?1:0;}
    QJsonObject shared(){return *file;}
    void put(const QString &key,const QJsonValue &value){(*file)[key]=value;store();}
    void admit(const QJsonObject &m,const QString &raw,bool paid,qint64 now){
        const auto &s=*settings;
        const auto user=m.value("user").toString();
        const bool free=paid||(m.value("mod").toBool()&&s.value("modsBypassCooldown").toBool());
        if(!free&&(now-spoken.value(user,-1000000000000)<qint64(s.value("userCooldown").toInt())*1000||now-last<qint64(s.value("globalCooldown").toInt())*1000))return;
        auto text=raw;auto voice=voiceFor(user);
        static const QRegularExpression mark("^\\s*\\[([^\\]]{1,40})\\]\\s*");
        if(const auto m2=mark.match(text);s.value("inlineVoice").toBool()&&m2.hasMatch())
            if(const auto pick=find(m2.captured(1));pick.ok()){text=text.mid(m2.capturedEnd());if(!locked(user))voice=pick.name;}
        text=cleaned(text,s,m.value("bits").toInt(),nullptr);
        if(text.isEmpty()||(!paid&&full()))return;
        if(s.value("readUsername").toBool())text=QString(m.value("name").toString(user)).replace('_',' ')+QStringLiteral(" говорит. ")+text;
        spoken[user]=last=now;
        say(text,voice,m.value("id").toString(),user,paid?0:s.value("delaySeconds").toInt());
    }
public:
    QJsonObject *settings=nullptr,*file=nullptr;
    std::function<bool()> store,full;
    std::function<QStringList()> local;                            // Windows and Silero voices
    std::function<void(QString,QString,QString,QString,int)> say;  // text, voice, message id, login, delay
    std::function<void(QString)> reply;
    std::function<QString(QString,QString)> control;               // moderator command; the answer
    std::function<void(QString)> askFollow;
    QString editing;
    QJsonArray voices(){const auto list=shared().value("voices");return list.isArray()?list.toArray():defaults();}
    QStringList names(){
        QStringList list=local();
        for(const auto v:voices())if(v.toObject().value("enabled").toBool(true))list<<v.toObject().value("id").toString();
        return list;
    }
    Pick find(const QString &input,bool anyEffect=false){
        const auto parts=input.trimmed().split('+');
        const auto name=parts.value(0).trimmed();
        if(name.isEmpty())return {};
        QString effect;
        if(parts.size()>1){effect=findEffect(parts.value(1));if(effect.isEmpty()||(!anyEffect&&!settings->value("effects").toBool()))return {};}
        auto suffix=[&](const QString &own){
            if(effect.isEmpty()||effect==own)return QString();
            for(const auto &e:effects())if(effect==QLatin1String(e.key))return "+"+e.names.first();
            return QString();
        };
        Pick pick;
        for(const auto &v:local())if(!v.compare(name,Qt::CaseInsensitive)&&v==name){pick={v+suffix("none"),"local",effect,{}};return pick;}
        const auto lower=name.toLower();
        for(const auto value:voices()){
            const auto v=value.toObject();
            bool hit=v.value("id").toString()==lower;
            for(const auto alias:v.value("aliases").toArray())hit=hit||alias.toString()==lower;
            if(!hit||!v.value("enabled").toBool(true))continue;
            const auto own=v.value("effect").toString("none");
            pick={v.value("id").toString()+suffix(own),v.value("engine")=="browser"?"local":"online",effect.isEmpty()?own:effect,v};
            return pick;
        }
        for(const auto &v:local())if(!v.compare(name,Qt::CaseInsensitive)){pick={v+suffix("none"),"local",effect,{}};return pick;}
        return {};
    }
    bool locked(const QString &login){return shared().value("lockedUsers").toArray().contains(login);}
    QString voiceFor(const QString &login){
        const auto own=find(shared().value("userVoices").toObject().value(login).toString(),true);
        return own.ok()?own.name:settings->value("defaultVoice").toString();
    }
    bool assign(const QString &who,const QString &voice,int lock){      // lock: 1 yes, 0 no, -1 as it was
        const auto login=newLogin(who);if(login.isEmpty())return false;
        auto map=shared().value("userVoices").toObject();
        if(voice.isEmpty())map.remove(login);else map[login]=voice;
        QJsonArray list;const bool was=locked(login);
        for(const auto v:shared().value("lockedUsers").toArray())if(v!=login)list.append(v);
        if(lock==1||(lock<0&&was&&!voice.isEmpty()))list.append(login);
        (*file)["userVoices"]=map;put("lockedUsers",list);return true;
    }
    void answer(const QJsonObject &m,const QString &text){if(settings->value("replyInChat").toBool())reply("@"+m.value("name").toString(m.value("user").toString())+" "+text);}
    // True when the message was a command of the speech queue.
    bool command(const QJsonObject &m){
        const auto &s=*settings;
        auto words=m.value("chat").toString().simplified().split(' ');
        const auto first=words.takeFirst().toLower(),user=m.value("user").toString();
        const auto args=words.join(' ').toLower();
        auto is=[&](const char *key){const auto c=s.value(QLatin1String(key)).toString().trimmed().toLower();return !c.isEmpty()&&first==c;};
        const bool mod=m.value("mod").toBool();
        if(is("voicesCommand")){
            answer(m,QStringLiteral("голоса: ")+names().join(", ").left(400));
            if(s.value("effects").toBool()){QStringList fx;for(const auto &e:effects().mid(1))fx<<e.names.first();answer(m,QStringLiteral("эффекты через плюс: %1. Пример: %2 дмитрий+эхо").arg(fx.join(", "),s.value("voiceCommand").toString()));}
            return true;
        }
        if(is("voiceCommand")){
            if(args.isEmpty()){answer(m,QStringLiteral("твой голос: %1. Список: %2").arg(voiceFor(user),s.value("voicesCommand").toString()));return true;}
            if(!mod&&!s.value("viewerVoice").toBool()){answer(m,QStringLiteral("выбор голоса сейчас отключён"));return true;}
            if(!mod&&locked(user)){answer(m,QStringLiteral("твой голос закреплён стримером"));return true;}
            if(QStringList{QStringLiteral("сброс"),"reset",QStringLiteral("стандарт"),"default"}.contains(args)){assign(user,{},-1);answer(m,QStringLiteral("голос сброшен на стандартный"));return true;}
            auto pick=find(words.join(' '));
            if(!pick.ok()&&QStringList{QStringLiteral("случайный"),"random",QStringLiteral("рандом")}.contains(args)){const auto all=names();if(!all.isEmpty())pick=find(all.at(QRandomGenerator::global()->bounded(int(all.size()))));}
            if(!pick.ok()){answer(m,QStringLiteral("нет такого голоса. Список: ")+s.value("voicesCommand").toString());return true;}
            assign(user,pick.name,-1);answer(m,QStringLiteral("теперь твой голос: ")+pick.name);return true;
        }
        if(mod&&is("modCommand")){
            const auto sub=words.value(0).toLower(),val=words.mid(1).join(' ').trimmed();
            const auto who=newLogin(words.value(1));
            static const QHash<QString,QString> same{{QStringLiteral("вкл"),"on"},{QStringLiteral("выкл"),"off"},{QStringLiteral("пауза"),"pause"},{"play","resume"},{QStringLiteral("продолжить"),"resume"},{QStringLiteral("скип"),"skip"},{QStringLiteral("очистить"),"clear"},
                {"volume","vol"},{QStringLiteral("громкость"),"vol"},{QStringLiteral("скорость"),"speed"},{QStringLiteral("бан"),"ban"},{QStringLiteral("разбан"),"unban"},{QStringLiteral("голос"),"voice"},{QStringLiteral("открепить"),"unlock"},{QStringLiteral("кд"),"cooldown"},{QStringLiteral("доступ"),"access"}};
            const auto op=same.value(sub,sub);
            QString text;
            if(op=="voice"){
                const auto pick=find(words.mid(2).join(' '),true);
                text=!who.isEmpty()&&pick.ok()&&assign(who,pick.name,1)?QStringLiteral("голос %1 → %2 (закреплён)").arg(who,pick.name):QStringLiteral("пример: !tts voice ник бурундук");
            }else if(op=="unlock"){text=who.isEmpty()?QStringLiteral("пример: !tts unlock ник"):QStringLiteral("%1 снова может выбирать голос").arg(who);if(!who.isEmpty())assign(who,shared().value("userVoices").toObject().value(who).toString(),0);}
            else text=control(op,op=="ban"||op=="unban"?who:val.toLower());
            answer(m,text);return true;
        }
        return false;
    }
    void chat(const QJsonObject &m,qint64 now){
        const auto &s=*settings;
        const auto user=m.value("user").toString().toLower();
        for(const auto &name:s.value("excludedUsers").toString().split(',',Qt::SkipEmptyParts))if(!name.trimmed().remove('@').compare(user,Qt::CaseInsensitive))return;
        if(command(m)||!s.value("enabled").toBool())return;
        const int bits=m.value("bits").toInt(),floor=s.value("minBits").toInt();
        const bool paid=floor>0&&bits>=floor;
        auto text=(s.value("removeEmotes").toBool()?m.value("clean").toString(m.value("chat").toString()):m.value("chat").toString()).trimmed();
        const auto prefix=s.value("prefix").toString();
        if(!prefix.isEmpty()&&text.startsWith(prefix))text=text.mid(prefix.size()).trimmed();else if(!paid)return;
        const auto level=s.value("accessLevel").toString();
        if(!(paid&&s.value("paidBypass").toBool())){
            if(rank(m)<needed(level))return;
            if(level=="followers"&&!rank(m)&&!m.value("owner").toBool()){
                const auto known=follows.value(user,{0,0});
                if(!known.first&&now-known.second>60000){waiting[user]={m,text};if(waiting.size()>200)waiting.erase(waiting.begin());follows[user].second=now;askFollow(user);return;}
                if(!known.first||now-known.first<qint64(s.value("followMinutes").toInt())*60000)return;
            }
        }
        admit(m,text,paid,now);
    }
    void followed(const QString &login,qint64 since,qint64 now){
        follows[login]={since,now};
        const auto item=waiting.take(login);
        if(!item.first.isEmpty()&&since>0&&now-since>=qint64(settings->value("followMinutes").toInt())*60000)admit(item.first,item.second,false,now);
    }
    void reward(const QJsonObject &m,qint64 now){
        const auto name=settings->value("rewardName").toString().trimmed();
        if(!settings->value("enabled").toBool()||name.isEmpty()||name.compare(m.value("redemption").toString().trimmed(),Qt::CaseInsensitive)||m.value("input").toString().isEmpty())return;
        const auto user=m.value("login").toString();
        for(const auto &bad:settings->value("excludedUsers").toString().split(',',Qt::SkipEmptyParts))if(!bad.trimmed().remove('@').compare(user,Qt::CaseInsensitive))return;
        admit({{"user",user},{"name",m.value("by")}},m.value("input").toString(),true,now);
    }
    // Request for the speech process, empty for a voice that is spoken here.
    QJsonObject request(const Pick &pick,const QString &text,const QStringList &piper){
        if(pick.engine!="online")return {};
        const auto &v=pick.voice;
        const auto all=shared();
        return {{"engine",v.value("engine")},{"parts",plan(text,v,settings->value("detectLanguage").toBool(),piper)},{"rate",qBound(-90,v.value("rate").toInt()+settings->value("rate").toInt(),200)},{"pitch",qBound(-90,v.value("pitch").toInt(),90)},
            {"key",all.value("azureKey").toString()},{"region",all.value("azureRegion").toString("westeurope")},{"fallback",all.value("edgeFallback").toString("auto")}};
    }
    QList<QPair<QString,QString>> choices(const QString &empty={}){
        QList<QPair<QString,QString>> list;
        if(!empty.isEmpty())list.append({"",empty});
        for(const auto &name:names())list.append({name,name});
        return list;
    }
    QJsonArray cards(const QStringList &sources,const QStringList &piper,bool piperReady){
        using namespace StudioCards;
        const auto &s=*settings;
        const auto all=shared();
        auto box=[&](const char *key,const QString &label){return field(QLatin1String(key),label,s.value(QLatin1String(key)).toBool());};
        auto count=[&](const char *key,const QString &label,int low,int high){return number(QLatin1String(key),label,s.value(QLatin1String(key)).toInt(),low,high);};
        auto line=[&](const char *key,const QString &label){return field(QLatin1String(key),label,s.value(QLatin1String(key)).toString());};
        const auto save=action("save",QStringLiteral("Сохранить"));
        QList<QPair<QString,QString>> mics{{"",QStringLiteral("Найти по названию")}};
        for(const auto &name:sources)mics.append({name,name});
        QJsonArray list{card(QStringLiteral("Голоса зрителей и команды"),{box("viewerVoice",QStringLiteral("Зрители выбирают голос")),box("inlineVoice",QStringLiteral("Голос на одно сообщение: [имя] текст")),box("effects",QStringLiteral("Эффекты через плюс: дмитрий+эхо")),
                line("voicesCommand",QStringLiteral("Команда списка голосов")),line("modCommand",QStringLiteral("Команда модераторов")),box("replyInChat",QStringLiteral("Отвечать в чат на команды"))},{save}),
            card(QStringLiteral("Баллы, битсы и повторы"),{line("rewardName",QStringLiteral("Награда за баллы, которую читать")),count("minBits",QStringLiteral("Читать битсы от (0 — нет)"),0,1000000),box("paidBypass",QStringLiteral("Платное читать без ограничений доступа")),
                count("followMinutes",QStringLiteral("Доступ «Фолловерам»: минут после фоллова"),0,525600),count("maxRepeatChars",QStringLiteral("Одинаковых букв подряд (0 — без лимита)"),0,20),count("maxRepeatWords",QStringLiteral("Одинаковых слов подряд (0 — без лимита)"),0,20),
                choice("bannedWordsAction",QStringLiteral("Запрещённые слова"),s.value("bannedWordsAction"),{{"block",QStringLiteral("Не читать сообщение")},{"replace",QStringLiteral("Заменять на «пи-ип»")}}),count("rate",QStringLiteral("Скорость речи, %"),-50,100)},{save}),
            card(QStringLiteral("Не перебивать стримера"),{box("waitSilence",QStringLiteral("Ждать паузу в речи")),choice("silenceMic",QStringLiteral("Микрофон"),s.value("silenceMic"),mics),count("silenceSeconds",QStringLiteral("Молчание, с"),1,30),count("silenceDb",QStringLiteral("Порог речи, дБ"),-80,-5)},{save})};
        auto key=field("azureKey",QStringLiteral("Ключ Azure"),"");
        key["secret"]=true;key["hint"]=all.value("azureKey").toString().isEmpty()?QStringLiteral("Не задан"):QStringLiteral("Сохранён. Пусто — не менять");
        list.append(card(QStringLiteral("Онлайн-голоса"),{choice("edgeFallback",QStringLiteral("Если Edge не ответил"),all.value("edgeFallback").toString("auto"),{{"auto",QStringLiteral("Azure с ключом, иначе Google")},{"google","Google"},{"azure","Azure"},{"none",QStringLiteral("Голос Windows")}}),
            key,field("azureRegion",QStringLiteral("Регион Azure"),all.value("azureRegion").toString("westeurope")),box("detectLanguage",QStringLiteral("Английские слова английским голосом"))},{action("saveOnline",QStringLiteral("Сохранить")),action("forgetAzure",QStringLiteral("Удалить ключ"))}));
        QStringList given;
        const auto map=all.value("userVoices").toObject();
        for(auto it=map.begin();it!=map.end();++it)if(given.size()<60)given<<it.key()+" — "+it.value().toString()+(locked(it.key())?QStringLiteral(" (закреплён)"):QString());
        auto person=card(QStringLiteral("Голос для зрителя"),{field("login",QStringLiteral("Логин"),""),choice("voice",QStringLiteral("Голос"),"",choices(QStringLiteral("Выберите"))),
            choice("effect",QStringLiteral("Эффект"),"none",effectChoices()),field("lock",QStringLiteral("Запретить менять"),true)},{action("assign",QStringLiteral("Назначить")),action("unassign",QStringLiteral("Сбросить"))});
        person["text"]=given.join('\n');list.append(person);
        QList<QPair<QString,QString>> own{{"",QStringLiteral("Новый голос")}};
        QJsonObject v;
        for(const auto value:voices()){const auto o=value.toObject(),id=o;own.append({o.value("id").toString(),o.value("id").toString()+(o.value("enabled").toBool(true)?QString():QStringLiteral(" (выключен)"))});if(o.value("id")==editing)v=o;}
        list.append(card(QStringLiteral("Список голосов"),{choice("pick",QStringLiteral("Голос"),editing,own)},{action("voicePick",QStringLiteral("Изменить")),action("voicesRestore",QStringLiteral("Вернуть стандартные"))}));
        QStringList aliases;for(const auto a:v.value("aliases").toArray())aliases<<a.toString();
        QJsonArray buttons{action("voiceSave",QStringLiteral("Сохранить голос"))};
        if(!v.isEmpty()){buttons.append(action("voiceTry",QStringLiteral("Послушать")));buttons.append(action("voiceDelete",QStringLiteral("Удалить")));}
        list.append(card(v.isEmpty()?QStringLiteral("Новый голос"):QStringLiteral("Голос   ·   ")+editing,{field("id",QStringLiteral("Имя одним словом"),v.value("id").toString()),field("aliases",QStringLiteral("Другие имена через запятую"),aliases.join(", ")),
            choice("engine",QStringLiteral("Синтез"),v.value("engine").toString("edge"),{{"edge","Microsoft Edge"},{"azure","Microsoft Azure"},{"google","Google"},{"piper",QStringLiteral("Piper (без интернета)")},{"browser","Windows"}}),
            field("voice",QStringLiteral("Голос сервиса"),v.value("voice").toString("ru-RU-DmitryNeural")),field("voiceEn",QStringLiteral("Для английского (пусто — подобрать)"),v.value("voiceEn").toString()),number("rate",QStringLiteral("Скорость, %"),v.value("rate").toInt(),-90,200),
            number("pitch",QStringLiteral("Высота, Гц"),v.value("pitch").toInt(),-90,90),choice("effect",QStringLiteral("Эффект"),v.value("effect").toString("none"),effectChoices()),number("speaker",QStringLiteral("Диктор Piper"),v.value("speaker").toInt(),0,10000),field("enabled",QStringLiteral("Включён"),v.value("enabled").toBool(true))},buttons));
        auto offline=card(QStringLiteral("Piper   ·   голоса без интернета"),{choice("model",QStringLiteral("Модель"),"ru_RU-dmitri-medium",{{"ru_RU-dmitri-medium",QStringLiteral("Дмитрий (русский)")},{"ru_RU-irina-medium",QStringLiteral("Ирина (русский)")},{"ru_RU-denis-medium",QStringLiteral("Денис (русский)")},{"ru_RU-ruslan-medium",QStringLiteral("Руслан (русский)")},
            {"en_US-ryan-medium",QStringLiteral("Ryan (английский)")},{"en_US-amy-medium",QStringLiteral("Amy (английский)")},{"en_US-lessac-medium",QStringLiteral("Lessac (английский)")},{"en_GB-alan-medium",QStringLiteral("Alan (британский)")}})},
            {action("piperVoice",QStringLiteral("Скачать модель")),action("piperInstall",piperReady?QStringLiteral("Переустановить Piper"):QStringLiteral("Установить Piper"))});
        offline["text"]=(piperReady?QStringLiteral("Piper установлен. "):QStringLiteral("Сначала установите Piper, около 25 МБ. "))+(piper.isEmpty()?QStringLiteral("Моделей нет."):QStringLiteral("Модели: ")+piper.join(", "));
        list.append(offline);
        return list;
    }
    static QList<QPair<QString,QString>> effectChoices(){QList<QPair<QString,QString>> list;for(const auto &e:effects())list.append({QLatin1String(e.key),e.title});return list;}
    // Changes that live in the shared file. Returns the reason of refusal.
    QString edit(const QString &op,const QJsonObject &f){
        if(op=="saveOnline"){
            if(!f.value("azureKey").toString().trimmed().isEmpty())(*file)["azureKey"]=f.value("azureKey").toString().trimmed();
            (*file)["edgeFallback"]=f.value("edgeFallback");(*settings)["detectLanguage"]=f.value("detectLanguage").toBool();
            put("azureRegion",f.value("azureRegion").toString().trimmed().toLower());
        }else if(op=="forgetAzure")put("azureKey","");
        else if(op=="assign"||op=="unassign"){
            if(newLogin(f.value("login").toString()).isEmpty())return QStringLiteral("Укажите логин Twitch латиницей");
            const auto pick=find(f.value("voice").toString()+(f.value("effect").toString("none")=="none"?QString():"+"+f.value("effect").toString()),true);
            if(op=="assign"&&!pick.ok())return QStringLiteral("Выберите голос");
            assign(f.value("login").toString(),op=="assign"?pick.name:QString(),op=="assign"&&f.value("lock").toBool()?1:0);
        }else if(op=="voicePick")editing=f.value("pick").toString();
        else if(op=="voicesRestore"){
            auto list=voices();QSet<QString> have;for(const auto v:list)have.insert(v.toObject().value("id").toString());
            for(const auto v:defaults())if(!have.contains(v.toObject().value("id").toString()))list.append(v);
            put("voices",list);
        }else if(op=="voiceSave"||op=="voiceDelete"){
            auto list=voices();int at=-1;
            for(int i=0;i<list.size();++i)if(!editing.isEmpty()&&list.at(i).toObject().value("id")==editing)at=i;
            if(op=="voiceDelete"){if(at>=0)list.removeAt(at);editing.clear();put("voices",list);return {};}
            const auto id=f.value("id").toString().toLower().remove(QRegularExpression("[+\\s\\[\\]]")).left(30);
            if(id.isEmpty())return QStringLiteral("Введите имя голоса");
            for(int i=0;i<list.size();++i)if(i!=at&&list.at(i).toObject().value("id")==id)return QStringLiteral("Голос с таким именем уже есть");
            const auto engine=f.value("engine").toString();
            if(engine!="browser"&&f.value("voice").toString().trimmed().isEmpty())return QStringLiteral("Укажите голос сервиса, например ru-RU-DmitryNeural");
            QJsonArray aliases;for(const auto &a:f.value("aliases").toString().toLower().split(',',Qt::SkipEmptyParts))if(!a.trimmed().isEmpty())aliases.append(a.trimmed());
            const QJsonObject v{{"id",id},{"aliases",aliases},{"engine",engine},{"voice",f.value("voice").toString().trimmed()},{"voiceEn",f.value("voiceEn").toString().trimmed()},{"rate",f.value("rate").toInt()},{"pitch",f.value("pitch").toInt()},
                {"effect",f.value("effect").toString("none")},{"speaker",f.value("speaker").toInt()},{"enabled",f.value("enabled").toBool(true)}};
            if(at>=0)list.replace(at,v);else list.append(v);
            editing=id;put("voices",list);
        }
        return {};
    }
};
}
