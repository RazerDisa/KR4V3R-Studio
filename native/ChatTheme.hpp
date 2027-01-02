#pragma once
#include <QBuffer>
#include <QDir>
#include <QFont>
#include <QFontMetricsF>
#include <QImage>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLinearGradient>
#include <QMutex>
#include <QMutexLocker>
#include <QPainter>
#include <QPainterPath>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QStringList>
#include <QTextDocument>
#include <QUuid>
#include <cmath>
#include <memory>
// Chat looks made by streamers. A look is one JSON file: colours, sizes, simple shapes and pictures, never code.
// Everything read from a file is limited here; what is wrong gets a default value and a note for the author.
// Sizes are in em: 1em is the height of the message text. docs/chat-theme-gpt.ru.md describes the format.
namespace StudioTheme {
static constexpr int fileLimit=3*1024*1024,pictureLimit=1024*1024,decorLimit=16,imageLimit=6;
struct Decor {
    QString type,anchor,text;
    QPainterPath path;
    QList<QColor> fill;
    QColor line;
    double lineWidth=0,x=0,y=0,w=1,h=1,turn=0,alpha=1,stepX=0,stepY=0;
    QString layer;
    bool mirror=false,stretch=false;        // stretch: as wide as the bubble
    int count=1;
    QImage image;
};
struct Spec {
    QString id,name,author;
    int edition=0;                         // grows with every change, so that finished messages are drawn again
    QJsonObject json;                      // cleaned, this is what is stored
    QString shape,nameFont,textFont,prefix,roleStyle,faceShape;
    double radius[4]={1,1,1,1},pad[4]={.6,1,.7,1};   // from the upper left corner; from the top, clockwise
    QList<QColor> fill,faceFill;
    QColor border,inner,glow,nameColor,textColor,shadow,ring;
    double angle=0,borderWidth=0,glowSize=0,nameSize=.9,spacing=0,roleRadius=.25,faceSize=2.6,ringWidth=.1,top=.3,bottom=.3;
    bool upper=false,full=false;
    QList<Decor> decor;
};
inline QStringList anchors(){return {"top-left","top","top-right","left","center","right","bottom-left","bottom","bottom-right","avatar"};}
inline QStringList decorTypes(){return {"star","sparkle","heart","flower","circle","square","triangle","path","text","image"};}
// The path of an SVG: M L H V C S Q T Z in both cases. An arc becomes a straight line.
inline bool vectorPath(const QString &text,QPainterPath &out){
    if(text.isEmpty()||text.size()>6000)return false;
    static const QRegularExpression token("([MmLlHhVvCcSsQqTtAaZz])|([-+]?(?:\\d+\\.?\\d*|\\.\\d+)(?:[eE][-+]?\\d+)?)|([\\s,]+)|(.)");
    QList<QPair<QChar,QList<double>>> steps;
    auto it=token.globalMatch(text);
    while(it.hasNext()){
        const auto m=it.next();
        if(m.capturedLength(4))return false;
        if(m.capturedLength(1))steps.append({m.captured(1).at(0),{}});
        else if(m.capturedLength(2)){
            const double v=m.captured(2).toDouble();
            if(steps.isEmpty()||!std::isfinite(v)||std::abs(v)>100000)return false;
            steps.last().second.append(v);
        }
    }
    if(steps.isEmpty()||steps.first().first.toUpper()!='M')return false;
    QPainterPath p;QPointF at,start,ctrl;QChar before;int parts=0;
    for(const auto &step:steps){
        const auto op=step.first.toUpper();const auto &v=step.second;const bool rel=step.first.isLower();
        const int need=op=='M'||op=='L'||op=='T'?2:op=='H'||op=='V'?1:op=='C'?6:op=='S'||op=='Q'?4:op=='A'?7:0;
        if(!need){if(!v.isEmpty())return false;p.closeSubpath();at=start;before=op;continue;}
        if(v.isEmpty()||v.size()%need)return false;
        for(int i=0;i<v.size();i+=need){
            if(++parts>800)return false;
            const auto pt=[&](int n){return QPointF(v[i+n],v[i+n+1])+(rel?at:QPointF());};
            if(op=='M'){const auto to=pt(0);if(i)p.lineTo(to);else{p.moveTo(to);start=to;}at=to;}
            else if(op=='L'){at=pt(0);p.lineTo(at);}
            else if(op=='H'){at.setX(v[i]+(rel?at.x():0));p.lineTo(at);}
            else if(op=='V'){at.setY(v[i]+(rel?at.y():0));p.lineTo(at);}
            else if(op=='C'){const auto a=pt(0),b=pt(2),to=pt(4);p.cubicTo(a,b,to);ctrl=b;at=to;}
            else if(op=='S'){const auto a=before=='C'||before=='S'?at*2-ctrl:at,b=pt(0),to=pt(2);p.cubicTo(a,b,to);ctrl=b;at=to;}
            else if(op=='Q'){const auto a=pt(0),to=pt(2);p.quadTo(a,to);ctrl=a;at=to;}
            else if(op=='T'){const auto a=before=='Q'||before=='T'?at*2-ctrl:at,to=pt(0);p.quadTo(a,to);ctrl=a;at=to;}
            else{at=pt(5);p.lineTo(at);}
            before=op;
        }
    }
    const auto box=p.boundingRect();
    if(box.width()<=0&&box.height()<=0)return false;
    out=p;return true;
}
// Pictures of a file: only their size is trusted, everything is decoded and packed again.
inline QImage picture(QByteArray raw,QString *why=nullptr){
    const auto no=[&](const QString &t){if(why)*why=t;return QImage();};
    if(raw.size()>12*1024*1024)return no(QStringLiteral("картинка больше 12 МБ"));
    QBuffer input(&raw);input.open(QIODevice::ReadOnly);
    QImageReader reader(&input);
    if(!QList<QByteArray>{"png","jpeg","webp"}.contains(reader.format()))return no(QStringLiteral("нужен PNG, JPG или WebP"));
    const auto size=reader.size();
    if(!size.isValid()||size.width()>6000||size.height()>6000)return no(QStringLiteral("картинка больше 6000 точек"));
    if(qMax(size.width(),size.height())>512)reader.setScaledSize(size.scaled(512,512,Qt::KeepAspectRatio).expandedTo({1,1}));
    const auto pic=reader.read();
    return pic.isNull()?no(QStringLiteral("картинка повреждена")):pic.convertToFormat(QImage::Format_ARGB32_Premultiplied);
}
inline QString packed(const QImage &pic){
    QByteArray out;QBuffer to(&out);to.open(QIODevice::WriteOnly);pic.save(&to,"PNG");
    return QString::fromLatin1(out.toBase64());
}
inline QString hex(const QColor &c){
    return c.alpha()==255?c.name():c.name()+QString("%1").arg(c.alpha(),2,16,QChar('0'));
}
inline QColor paint(const QString &text){           // #rgb, #rrggbb and #rrggbbaa as in CSS
    static const QRegularExpression good("^#([0-9a-fA-F]{3}|[0-9a-fA-F]{6}|[0-9a-fA-F]{8})$");
    if(!good.match(text).hasMatch())return {};
    QColor c(text.left(text.size()==9?7:9));
    if(text.size()==9)c.setAlpha(text.mid(7).toInt(nullptr,16));
    return c;
}
// Reads one object of the file, notes what had to be changed and fills the clean copy.
struct Reader {
    QJsonObject from,to;
    QString where;
    QStringList *notes;
    QStringList known;
    void note(const QString &key,const QString &text){if(notes&&notes->size()<40)notes->append(where+(where.isEmpty()||key.isEmpty()?"":".")+key+": "+text);}
    double num(const char *name,double def,double low,double high){
        const QString key=QLatin1String(name);known<<key;
        const auto v=from.value(key);double out=def;
        if(v.isDouble()){
            out=qBound(low,v.toDouble(),high);
            if(out!=v.toDouble())note(key,QStringLiteral("%1 вне пределов, взято %2").arg(v.toDouble()).arg(out));
        }else if(!v.isUndefined()&&!v.isNull())note(key,QStringLiteral("нужно число"));
        out=std::round(out*1000)/1000;to[key]=out;return out;
    }
    QString word(const char *name,const QString &def,const QStringList &all){
        const QString key=QLatin1String(name);known<<key;
        const auto v=from.value(key);auto out=v.toString().trimmed().toLower();
        if(!all.contains(out)){if(!v.isUndefined()&&!v.isNull())note(key,QStringLiteral("можно только %1").arg(all.join(", ")));out=def;}
        to[key]=out;return out;
    }
    QString text(const char *name,const QString &def,int most){
        const QString key=QLatin1String(name);known<<key;
        auto out=from.value(key).isString()?from.value(key).toString():def;
        for(auto &c:out)if(c.category()==QChar::Other_Control)c=' ';
        if(out.size()>most){out=out.left(most);if(out.back().isHighSurrogate())out.chop(1);note(key,QStringLiteral("не больше %1 знаков").arg(most));}
        to[key]=out;return out;
    }
    bool flag(const char *name){const QString key=QLatin1String(name);known<<key;const bool on=from.value(key).toBool();to[key]=on;return on;}
    QColor color(const char *name,const QString &def){
        const QString key=QLatin1String(name);known<<key;
        const auto v=from.value(key);
        if(v.isNull()&&!v.isUndefined()){to[key]=QJsonValue();return {};}
        auto c=paint(v.isUndefined()?def:v.toString());
        if(!c.isValid()&&!v.isUndefined()){note(key,QStringLiteral("цвет нужен вида #rrggbb или #rrggbbaa"));c=paint(def);}
        to[key]=c.isValid()?QJsonValue(hex(c)):QJsonValue();return c;
    }
    QList<QColor> colors(const char *name,const QString &def){
        const QString key=QLatin1String(name);known<<key;
        auto v=from.value(key);if(v.isString())v=QJsonArray{v};
        QList<QColor> out;QJsonArray clean;
        for(const auto entry:v.toArray()){
            const auto c=paint(entry.toString());
            if(!c.isValid())note(key,QStringLiteral("цвет нужен вида #rrggbb или #rrggbbaa"));
            else if(out.size()<5){out<<c;clean.append(hex(c));}
        }
        if(out.isEmpty()&&!def.isEmpty()&&!v.isNull()&&!(v.isArray()&&v.toArray().isEmpty())){out<<paint(def);clean.append(hex(out.first()));}
        to[key]=clean;return out;
    }
    void four(const char *name,double *out,double low,double high){
        const QString key=QLatin1String(name);known<<key;
        const auto v=from.value(key);QJsonArray clean;const auto list=v.toArray();
        if(!v.isUndefined()&&!v.isDouble()&&list.size()!=4)note(key,QStringLiteral("нужно число или четыре числа"));
        for(int i=0;i<4;++i){
            if(v.isDouble()||list.size()==4)out[i]=qBound(low,(v.isDouble()?v:list.at(i)).toDouble(out[i]),high);
            out[i]=std::round(out[i]*1000)/1000;clean.append(out[i]);
        }
        to[key]=clean;
    }
    void rest(){for(auto it=from.begin();it!=from.end();++it)if(!known.contains(it.key()))note(it.key().left(40),QStringLiteral("такого поля нет, пропущено"));}
};
static double light(const QColor &c){
    const auto f=[](double v){return v<=.03928?v/12.92:std::pow((v+.055)/1.055,2.4);};
    return .2126*f(c.redF())+.7152*f(c.greenF())+.0722*f(c.blueF());
}
static double contrast(const QColor &a,const QColor &b){const double x=light(a),y=light(b);return (qMax(x,y)+.05)/(qMin(x,y)+.05);}
using Theme=std::shared_ptr<Spec>;
// The decorations of a theme: the same for messages and alerts.
inline QJsonArray ornaments(const QJsonObject &raw,QList<Decor> &out,const QStringList &places,QStringList *notes){
    QJsonArray decor;int images=0;qsizetype weight=0;
    const auto list=raw.value("decor").toArray();
    if(list.size()>decorLimit&&notes)notes->append(QStringLiteral("decor: не больше %1 украшений, остальные пропущены").arg(decorLimit));
    for(int i=0;i<qMin<int>(decorLimit,int(list.size()));++i){
        Reader d{list.at(i).toObject(),{},QStringLiteral("decor[%1]").arg(i),notes,{"path","image","text"}};
        Decor one;
        one.type=d.word("type","sparkle",decorTypes());
        one.anchor=d.word("anchor","top-right",places);one.layer=d.word("layer","front",{"back","inside","front"});
        one.x=d.num("x",0,-12,12);one.y=d.num("y",0,-4,4);
        one.w=d.num("width",1,.05,24);one.h=d.num("height",1,.05,10);
        one.turn=d.num("rotate",0,-360,360);one.alpha=d.num("opacity",1,0,1);one.mirror=d.flag("mirror");one.stretch=d.flag("stretch");
        one.count=int(d.num("count",1,1,24));one.stepX=d.num("stepX",0,-6,6);one.stepY=d.num("stepY",0,-6,6);
        one.fill=d.colors("fill","#ffffff");one.line=d.color("border",{});one.lineWidth=d.num("borderWidth",.06,0,.6);
        if(one.type=="path"){
            const auto text=d.from.value("path").toString().trimmed();
            if(!vectorPath(text,one.path)){d.note("path",QStringLiteral("это не похоже на контур SVG (M, L, C, Q, Z), украшение пропущено"));continue;}
            d.to["path"]=text;
        }else if(one.type=="text"){
            one.text=d.text("text",QStringLiteral("★"),12);if(one.text.trimmed().isEmpty())continue;
        }else if(one.type=="image"){
            auto data=d.from.value("image").toString().trimmed();
            if(data.startsWith("data:"))data=data.section(',',1);
            if(++images>imageLimit){d.note("image",QStringLiteral("не больше %1 картинок, остальные пропущены").arg(imageLimit));continue;}
            if(data.size()>pictureLimit*2){d.note("image",QStringLiteral("картинка слишком большая, пропущена"));continue;}
            QString why;const auto raw64=QByteArray::fromBase64(data.toLatin1());
            one.image=picture(raw64,&why);
            if(one.image.isNull()){d.note("image",(data.isEmpty()?QStringLiteral("нет данных картинки"):why)+QStringLiteral(", украшение пропущено"));continue;}
            // Packed again: nothing but the pixels of the picture gets into the stored file.
            const auto clean=packed(one.image);weight+=clean.size();
            if(weight>fileLimit*2/3){d.note("image",QStringLiteral("картинки вместе слишком большие, эта пропущена"));continue;}
            d.to["image"]=clean;
        }
        d.rest();decor.append(d.to);out.append(one);
    }
    return decor;
}
inline Theme build(const QJsonObject &raw,QStringList *notes=nullptr){
    auto s=std::make_shared<Spec>();
    const auto part=[&](const QString &key){
        if(raw.contains(key)&&!raw.value(key).isObject()&&notes)notes->append(key+QStringLiteral(": нужен объект { }"));
        return Reader{raw.value(key).toObject(),{},key,notes,{}};
    };
    Reader top{raw,{},{},notes,{"format","version","bubble","name","title","role","text","avatar","margin","decor"}};
    s->name=top.text("title",QStringLiteral("Моя тема"),40).trimmed();if(s->name.isEmpty())s->name=QStringLiteral("Моя тема");
    s->author=top.text("author",{},40).trimmed();top.rest();
    auto b=part("bubble");
    s->shape=b.word("shape","rounded",{"rounded","rect","cut","hexagon","speech","none"});
    b.four("radius",s->radius,0,3);b.four("padding",s->pad,.2,2.5);
    s->fill=b.colors("fill","#1b2230ee");s->angle=b.num("angle",0,0,360);
    s->border=b.color("border",{});s->borderWidth=b.num("borderWidth",.1,0,.6);
    s->inner=b.color("innerBorder",{});
    s->glow=b.color("glow",{});s->glowSize=b.num("glowSize",.4,0,1.2);
    s->full=b.word("width","fit",{"fit","full"})=="full";b.rest();
    auto n=part("name");
    s->nameFont=n.text("font","Segoe UI",40);s->nameSize=n.num("size",.9,.6,1.4);s->nameColor=n.color("color","#8be9ff");
    if(!s->nameColor.isValid())s->nameColor=QColor("#ffffff");
    s->upper=n.flag("uppercase");s->spacing=n.num("spacing",0,0,.4);s->prefix=n.text("prefix",{},6);n.rest();
    auto r=part("role");
    s->roleStyle=r.word("style","outline",{"outline","solid","text","none"});s->roleRadius=r.num("radius",.25,0,1);r.rest();
    auto t=part("text");
    s->textFont=t.text("font","Segoe UI",40);s->textColor=t.color("color","#ffffff");if(!s->textColor.isValid())s->textColor=Qt::white;
    s->shadow=t.color("shadow",{});t.rest();
    auto a=part("avatar");
    s->faceShape=a.word("shape","circle",{"circle","rounded","square","hexagon","none"});s->faceSize=a.num("size",2.6,1.4,4);
    s->ring=a.color("ring",hex(s->nameColor));s->ringWidth=a.num("ringWidth",.1,0,.4);s->faceFill=a.colors("fill","#26304a");a.rest();
    auto m=part("margin");
    s->top=m.num("top",.3,0,2);s->bottom=m.num("bottom",.3,0,2);m.rest();
    const auto decor=ornaments(raw,s->decor,anchors(),notes);
    // Can the text be read? The darkest and the lightest place of the bubble are checked.
    if(notes&&s->shape!="none"){
        for(const auto &c:s->fill)if(c.alpha()>120){
            if(contrast(c,s->textColor)<3){notes->append(QStringLiteral("text.color: текст сливается с фоном, сделайте его светлее или темнее"));break;}
            if(contrast(c,s->nameColor)<2.2){notes->append(QStringLiteral("name.color: ник сливается с фоном"));break;}
        }
    }
    s->json=top.to;
    s->json["format"]="kr4v3r-chat-theme";s->json["version"]=1;
    s->json["bubble"]=b.to;s->json["name"]=n.to;s->json["role"]=r.to;s->json["text"]=t.to;s->json["avatar"]=a.to;s->json["margin"]=m.to;s->json["decor"]=decor;
    return s;
}
// Channel-scoped built-in. Keep it out of the editable and exportable library.
inline bool allowsTavern(const QString &channel){
    return channel.compare(QLatin1String("88_khronos_88"),Qt::CaseInsensitive)==0;
}
inline Theme tavernFor(const QString &channel){
    if(!allowsTavern(channel))return {};
    static const Theme instance=[](){
        static const char data[]=
#include "TavernData.inc"
        ;
        const auto doc=QJsonDocument::fromJson(qUncompress(QByteArray::fromBase64(data)));
        if(!doc.isObject())return Theme{};
        auto t=build(doc.object());
        t->id=QStringLiteral("tavern");t->edition=-1;
        return t;
    }();
    return instance;
}
// The old standalone JSON may be renamed or re-encoded by the editor.
// Compare the two original illustrations, never just a user-supplied title.
inline bool reservedTavern(const Spec &candidate,QString &error){
    bool mug=false,hops=false;
    for(const auto &item:candidate.decor){
        if(item.image.size()!=QSize(240,240)&&item.image.size()!=QSize(240,180))continue;
        const auto ref=tavernFor(QStringLiteral("88_khronos_88"));
        if(!ref||ref->decor.size()<3)return false;
        mug=mug||item.image==ref->decor.at(1).image;
        hops=hops||item.image==ref->decor.at(2).image;
    }
    if(!mug||!hops)return false;
    error=QStringLiteral("Tavern — встроенная тема чата 88_khronos_88. Выберите канал и сохраните настройки, затем выберите Tavern в списке тем.");
    return true;
}
// The answer of a chat bot often comes with words and ``` around the JSON.
struct Kind {          // what differs between a theme of the chat and a theme of the alerts
    const char *format="kr4v3r-chat-theme";
    std::function<Theme(const QJsonObject &,QStringList *)> make=[](const QJsonObject &o,QStringList *notes){return build(o,notes);};
};
inline Theme read(QByteArray data,QString &error,QStringList *notes=nullptr,const Spec *old=nullptr,const Kind &kind={}){
    error.clear();
    if(data.size()>fileLimit){error=QStringLiteral("Файл больше 3 МБ. Уменьшите картинки.");return {};}
    const auto from=data.indexOf('{');const auto till=data.lastIndexOf('}');
    if(from<0||till<from){error=QStringLiteral("Здесь нет темы. Скопируйте ответ GPT целиком, вместе со скобками { }.");return {};}
    QJsonParseError wrong;
    auto obj=QJsonDocument::fromJson(data.mid(from,till-from+1),&wrong).object();
    if(wrong.error!=QJsonParseError::NoError){
        const auto line=data.mid(from,wrong.offset).count('\n')+1;
        error=QStringLiteral("В теме ошибка записи, строка %1. Попросите GPT прислать правильный JSON целиком.").arg(line);return {};
    }
    const auto format=obj.value("format").toString();
    if(format!=QLatin1String(kind.format)){
        error=format=="kr4v3r-alert-theme"?QStringLiteral("Это тема алертов. Загрузите её в разделе «Уведомления» → «Своя тема…»."):
            format=="kr4v3r-chat-theme"?QStringLiteral("Это тема чата. Загрузите её в разделе «Чат OBS» → «Своя тема»."):
            QStringLiteral("Это не тема KR4V3R Studio: нет строки \"format\": \"%1\".").arg(QLatin1String(kind.format));
        return {};
    }
    if(obj.value("version").toDouble(1)>1){error=QStringLiteral("Тема сделана для более новой Studio. Обновите программу.");return {};}
    // "keep-2" stands for a picture of the theme that was given to the bot for changes.
    auto decor=obj.value("decor").toArray();
    for(int i=0;i<decor.size();++i){
        auto one=decor.at(i).toObject();const auto mark=one.value("image").toString();
        if(!mark.startsWith("keep-"))continue;
        const int n=mark.mid(5).toInt();
        const auto have=old?old->json.value("decor").toArray():QJsonArray();
        one["image"]=n>=0&&n<have.size()?have.at(n).toObject().value("image"):QJsonValue(QString());decor[i]=one;
    }
    if(!decor.isEmpty())obj["decor"]=decor;
    auto parsed=kind.make(obj,notes);
    if(parsed&&QLatin1String(kind.format)=="kr4v3r-chat-theme"&&reservedTavern(*parsed,error))return {};
    return parsed;
}
inline QByteArray forBot(const Spec &s){
    auto obj=s.json;auto decor=obj.value("decor").toArray();
    for(int i=0;i<decor.size();++i){auto one=decor.at(i).toObject();if(one.contains("image")){one["image"]=QStringLiteral("keep-%1").arg(i);decor[i]=one;}}
    obj["decor"]=decor;return QJsonDocument(obj).toJson();
}
// ---- drawing -------------------------------------------------------------------------------------------------
struct Line {QString name,role,time;QImage avatar;bool face=true;};
struct Frame {double left=0,right=0,top=0,bottom=0,room=0,pad[4]={},column=0,head=0,corner=0;};   // pixels
inline QFont font(const QString &family,double px,bool bold){
    QFont f;f.setFamilies({family,QStringLiteral("Segoe UI"),QStringLiteral("Arial")});f.setPixelSize(qMax(6,qRound(px)));f.setBold(bold);return f;
}
inline QFont textFont(const Spec &s,double em){return font(s.textFont,em,false);}
// Where a decoration hangs over the bubble, the message gets more room. So nothing is cut off and messages never overlap.
inline Frame frame(const Spec &s,double em,bool faces,double wide){
    Frame f;const bool face=faces&&s.faceShape!="none";
    f.head=qMax(QFontMetricsF(font(s.nameFont,s.nameSize*em,true)).height(),1.1*em);
    const double least=(s.pad[0]+s.pad[2]+.15+1.2)*em+f.head;
    double over[4]={0,0,0,0};    // top, right, bottom, left
    const auto grow=[&](int side,double v){over[side]=qMax(over[side],v);};
    for(const auto &d:s.decor){
        if(d.layer=="inside")continue;
        const double rad=d.turn*M_PI/180,line=d.line.isValid()?d.lineWidth/2:0;
        const double hw=(std::abs(d.w*std::cos(rad))+std::abs(d.h*std::sin(rad)))/2+line,hh=(std::abs(d.w*std::sin(rad))+std::abs(d.h*std::cos(rad)))/2+line;
        // The first line keeps out of the way of what covers the upper right corner.
        if(d.layer=="front"&&d.anchor=="top-right"&&!d.stretch&&d.y+hh>s.pad[0]+.1)
            f.corner=qMax(f.corner,(hw-qMin(d.x,d.x+(d.count-1)*d.stepX)-s.pad[1]+.2)*em);
        for(int i:{0,d.count-1}){
            const double x=d.x+i*d.stepX,y=d.y+i*d.stepY;
            if(d.anchor=="avatar"){
                if(!face)continue;
                const double r=s.faceSize/2;grow(0,hh-y-r);grow(3,hw-x-r);grow(2,y+hh+r-(least/em));continue;
            }
            const bool up=d.anchor.startsWith("top"),down=d.anchor.startsWith("bottom");
            if(up){grow(0,hh-y);grow(2,y+hh-least/em);}
            else if(down){grow(2,hh+y);grow(0,hh-y-least/em);}
            else{grow(0,hh-y-least/em/2);grow(2,hh+y-least/em/2);}
            if(d.stretch)continue;
            if(d.anchor.endsWith("left"))grow(3,hw-x);
            if(d.anchor.endsWith("right"))grow(1,hw+x);
        }
    }
    const double halo=s.glow.isValid()?s.glowSize:0,edge=s.border.isValid()?s.borderWidth/2:0;
    const double ring=s.ring.isValid()?s.ringWidth/2:0;
    f.column=face?(s.faceSize+ring+.55)*em:0;
    double shrink=1;const double W=wide/em;
    double L,R;
    for(;;){
        L=qMax(f.column/em+ring,qMin(5.,over[3])*shrink)+qMax(.12,qMax(halo,edge)*(face?.4:1))+1/em;
        R=qMax(qMin(4.,over[1])*shrink,qMax(.15,qMax(halo,edge)))+1/em;
        f.room=(W-L-R-(s.pad[1]+s.pad[3])*shrink)*em;
        if(f.room>=6.5*em||shrink<.15)break;
        shrink-=.1;
    }
    f.room=qMax(f.room,2*em);
    f.left=L*em;f.right=R*em;
    f.top=(qMax(qMin(5.,over[0]),qMax(halo,edge))+s.top)*em;f.bottom=(qMax(qMin(5.,over[2]),qMax(halo,edge))+s.bottom)*em;
    f.pad[0]=s.pad[0]*em;f.pad[2]=s.pad[2]*em;f.pad[1]=s.pad[1]*em*shrink;f.pad[3]=s.pad[3]*em*shrink;
    return f;
}
inline double textRoom(const Spec &s,double em,bool faces,double wide){return frame(s,em,faces,wide).room;}
inline QBrush brush(const QList<QColor> &colors,const QRectF &box,double angle){
    if(colors.isEmpty())return Qt::NoBrush;
    if(colors.size()==1)return colors.first();
    const double rad=angle*M_PI/180,dx=std::cos(rad),dy=std::sin(rad);
    const double half=(std::abs(dx)*box.width()+std::abs(dy)*box.height())/2;
    QLinearGradient g(box.center()-QPointF(dx,dy)*half,box.center()+QPointF(dx,dy)*half);
    for(int i=0;i<colors.size();++i)g.setColorAt(double(i)/(colors.size()-1),colors[i]);
    return g;
}
inline QPainterPath corners(const QRectF &b,const double *r,double em,bool cut){
    QPainterPath p;const double most=qMin(b.width(),b.height())/2;
    const double a=qMin(r[0]*em,most),c=qMin(r[1]*em,most),d=qMin(r[2]*em,most),e=qMin(r[3]*em,most);
    p.moveTo(b.left()+a,b.top());p.lineTo(b.right()-c,b.top());
    const auto turn=[&](double size,const QRectF &box,double from,const QPointF &to){if(size<=0)return;if(cut)p.lineTo(to);else p.arcTo(box,from,-90);};
    turn(c,{b.right()-2*c,b.top(),2*c,2*c},90,{b.right(),b.top()+c});p.lineTo(b.right(),b.bottom()-d);
    turn(d,{b.right()-2*d,b.bottom()-2*d,2*d,2*d},0,{b.right()-d,b.bottom()});p.lineTo(b.left()+e,b.bottom());
    turn(e,{b.left(),b.bottom()-2*e,2*e,2*e},270,{b.left(),b.bottom()-e});p.lineTo(b.left(),b.top()+a);
    turn(a,{b.left(),b.top(),2*a,2*a},180,{b.left()+a,b.top()});p.closeSubpath();
    return p;
}
inline QPainterPath hexagon(const QRectF &b,double side){
    QPainterPath p;const double c=qMin(side,b.width()/3),m=b.center().y();
    p.moveTo(b.left()+c,b.top());p.lineTo(b.right()-c,b.top());p.lineTo(b.right(),m);p.lineTo(b.right()-c,b.bottom());p.lineTo(b.left()+c,b.bottom());p.lineTo(b.left(),m);p.closeSubpath();
    return p;
}
inline QPainterPath outline(const Spec &s,const QRectF &b,double em,bool face,double faceY){
    if(s.shape=="none")return {};
    if(s.shape=="rect"){QPainterPath p;p.addRect(b);return p;}
    if(s.shape=="hexagon")return hexagon(b,qMin(b.height()/2,qMin(s.pad[1],s.pad[3])*em));
    auto p=corners(b,s.radius,em,s.shape=="cut");
    if(s.shape=="speech"){
        QPainterPath tail;const double y=qBound(b.top()+.5*em,face?faceY:b.bottom()-.9*em,b.bottom()-.5*em);
        tail.moveTo(b.left()+.6*em,y-.42*em);tail.lineTo(b.left()-.42*em,y);tail.lineTo(b.left()+.6*em,y+.42*em);tail.closeSubpath();
        p=p.united(tail);
    }
    return p;
}
inline QPainterPath figure(const Decor &d){      // in a box from -0.5 to 0.5
    QPainterPath p;
    if(d.type=="circle")p.addEllipse(QPointF(0,0),.5,.5);
    else if(d.type=="square")p.addRect(-.5,-.5,1,1);
    else if(d.type=="triangle"){p.moveTo(0,-.5);p.lineTo(.5,.5);p.lineTo(-.5,.5);p.closeSubpath();}
    else if(d.type=="star"){for(int i=0;i<10;++i){const double r=i%2?.2:.5,t=i*M_PI/5;const QPointF at(r*std::sin(t),-r*std::cos(t));i?p.lineTo(at):p.moveTo(at);}p.closeSubpath();}
    else if(d.type=="sparkle"){p.moveTo(0,-.5);p.quadTo(.07,-.07,.5,0);p.quadTo(.07,.07,0,.5);p.quadTo(-.07,.07,-.5,0);p.quadTo(-.07,-.07,0,-.5);p.closeSubpath();}
    else if(d.type=="heart"){p.moveTo(0,.5);p.cubicTo(-.75,-.02,-.45,-.68,0,-.26);p.cubicTo(.45,-.68,.75,-.02,0,.5);p.closeSubpath();}
    else if(d.type=="flower"){
        p.setFillRule(Qt::WindingFill);
        for(int i=0;i<5;++i){QPainterPath petal;petal.addEllipse(QPointF(0,-.28),.17,.22);p.addPath(QTransform().rotate(i*72).map(petal));}
    }else if(d.type=="path"){
        const auto box=d.path.boundingRect();
        QTransform t;t.scale(1/qMax(box.width(),1e-6),1/qMax(box.height(),1e-6));t.translate(-box.center().x(),-box.center().y());p=t.map(d.path);p.setFillRule(Qt::WindingFill);
    }
    return p;
}
class Art {
    // Pictures in the size of the chat: scaling is slow, a finished picture is only copied.
    QHash<qint64,QImage> ready;
    double size=0;int edition=-1;
    void decor(QPainter &p,const Spec &s,double em,const QRectF &box,const QPointF &face,bool faces,const char *layer,const QPainterPath &clip){
        for(int n=0;n<s.decor.size();++n){
            const auto &d=s.decor[n];
            if(d.layer!=QLatin1String(layer)||(d.anchor=="avatar"&&!faces))continue;
            QPointF at=box.center();
            if(d.anchor=="avatar")at=face;
            else{
                if(d.anchor.endsWith("left"))at.setX(box.left());else if(d.anchor.endsWith("right"))at.setX(box.right());
                if(d.anchor.startsWith("top"))at.setY(box.top());else if(d.anchor.startsWith("bottom"))at.setY(box.bottom());
            }
            const double w=d.stretch?box.width():d.w*em,h=d.h*em;
            const auto shape=d.type=="image"||d.type=="text"?QPainterPath():QTransform::fromScale(w*(d.mirror?-1:1),h).map(figure(d));
            const QRectF area(-w/2,-h/2,w,h);
            p.save();if(d.layer=="inside"&&!clip.isEmpty())p.setClipPath(clip,Qt::IntersectClip);
            p.setOpacity(d.alpha);
            for(int i=0;i<d.count;++i){
                p.save();p.translate(at+QPointF((d.x+i*d.stepX)*em,(d.y+i*d.stepY)*em));p.rotate(d.turn);
                if(d.type=="image"){
                    const QSize px(qBound(1,qRound(w),1200),qBound(1,qRound(h),1200));auto &pic=ready[n];if(d.stretch&&!pic.isNull()&&pic.width()!=px.width())pic={};
                    if(pic.isNull())pic=d.image.scaled(px,d.stretch?Qt::IgnoreAspectRatio:Qt::KeepAspectRatio,Qt::SmoothTransformation).mirrored(d.mirror,false);
                    p.drawImage(QPointF(-pic.width()/2.,-pic.height()/2.),pic);
                }else if(d.type=="text"){
                    if(d.mirror)p.scale(-1,1);
                    p.setFont(font(s.nameFont,h*.8,true));p.setPen(d.fill.isEmpty()?QColor(Qt::white):d.fill.first());
                    p.drawText(QRectF(-w/2-4*em,-h/2-em,w+8*em,h+2*em),Qt::AlignCenter|Qt::TextDontClip,d.text);
                }else{
                    p.setPen(d.line.isValid()&&d.lineWidth>0?QPen(d.line,d.lineWidth*em,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin):QPen(Qt::NoPen));
                    p.setBrush(brush(d.fill,area,90));p.drawPath(shape);
                    if(d.type=="flower"){p.setPen(Qt::NoPen);p.setBrush(d.fill.size()>1?d.fill.last():QColor("#ffd890"));p.drawEllipse(QPointF(0,0),w*.12,h*.12);}
                }
                p.restore();
            }
            p.restore();
        }
    }
    static void halo(QPainter &p,const QPainterPath &shape,QColor c,double size){
        if(!c.isValid()||size<=0||shape.isEmpty())return;
        const int alpha=c.alpha();p.setBrush(Qt::NoBrush);
        for(int i=1;i<=6;++i){c.setAlpha(qMax(2,alpha/9));p.setPen(QPen(c,2*size*i/6,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));p.drawPath(shape);}
    }
public:
    // What to draw: 1 the card with its pictures, 2 the name, the role and the time, 4 the text, 8 a plain dark card
    // with a frame. Paper puts them together for the see-through chat above the game and for the moving text.
    int part=7;
    double shade=0;
    QColor title;                      // of the name instead of the usual one
    void fit(const Spec &s,double em){if(size!=em||edition!=s.edition){ready.clear();size=em;edition=s.edition;}}
    void over(QPainter &p,const Spec &s,double em,const QRectF &box){decor(p,s,em,box,{},false,"front",{});}
    void card(QPainter &p,const Spec &s,double em,const QRectF &box,const QPainterPath &shape,const QPointF &mid={},bool face=false){
        decor(p,s,em,box,mid,face,"back",{});
        halo(p,shape,s.glow,s.glowSize*em);
        if(!shape.isEmpty()&&!s.fill.isEmpty())p.fillPath(shape,brush(s.fill,box,s.angle));
        decor(p,s,em,box,mid,face,"inside",shape);
        p.setBrush(Qt::NoBrush);
        if(s.border.isValid()&&s.borderWidth>0&&!shape.isEmpty()){p.setPen(QPen(s.border,s.borderWidth*em,Qt::SolidLine,Qt::FlatCap,Qt::MiterJoin));p.drawPath(shape);}
        if(s.inner.isValid()&&!shape.isEmpty()){
            const double d=(s.borderWidth/2+.2)*em;double less[4];for(int i=0;i<4;++i)less[i]=s.shape=="rect"?0:qMax(0.,s.radius[i]-d/em);
            const auto b=box.adjusted(d,d,-d,-d);
            p.setPen(QPen(s.inner,qMax(1.,.05*em)));
            p.drawPath(s.shape=="hexagon"?hexagon(b,qMin(b.height()/2,qMin(s.pad[1],s.pad[3])*em)):corners(b,less,em,s.shape=="cut"));
        }
    }
    static QColor roleColor(const QString &role){const QColor c(role.section('|',1));return c.isValid()?c:QColor("#c8d6e6");}
    template<class Document>
    QImage draw(const Spec &s,const Line &m,Document &doc,double body,double em,int wide){
        fit(s,em);
        const auto f=frame(s,em,m.face,wide);
        const bool face=m.face&&s.faceShape!="none";
        // Name, role and time: when there is little room, the time goes first, then the role.
        auto nameFont=font(s.nameFont,s.nameSize*em,true),chipFont=font(QStringLiteral("Segoe UI"),.6*em,true);
        if(s.spacing>0)nameFont.setLetterSpacing(QFont::AbsoluteSpacing,s.spacing*em);
        const QFontMetricsF nm(nameFont),cm(chipFont);
        auto name=s.prefix+(m.name.isEmpty()?QStringLiteral("?"):s.upper?m.name.toUpper():m.name);
        auto role=s.roleStyle=="none"?QString():m.role.section('|',0,0).toUpper();
        const double air=.45*em,pad=s.roleStyle=="text"?0:.36*em;
        double chip=role.isEmpty()?0:cm.horizontalAdvance(role)+2*pad+air,clock=m.time.isEmpty()?0:cm.horizontalAdvance(m.time)+air;
        const double need=qMin(nm.horizontalAdvance(name),6*em);
        double corner=qBound(0.,f.corner,6*em);
        if(f.room-chip-clock-corner<need)clock=0;
        if(f.room-chip-clock-corner<need)chip=0;
        if(f.room-chip-clock-corner<need)corner=0;
        name=nm.elidedText(name,Qt::ElideRight,qMax(2*em,f.room-chip-clock-corner));
        const double line=nm.horizontalAdvance(name)+chip+clock+corner;
        const double inner=s.full?f.room:qMin(f.room,qMax(qMin(5*em,f.room),qMax(line,doc.idealWidth()+1)));
        const double h=f.pad[0]+f.head+.15*em+body+f.pad[2];
        const QRectF box(f.left,f.top,inner+f.pad[1]+f.pad[3],h);
        const double ring=s.ring.isValid()?s.ringWidth*em:0,r=s.faceSize*em/2;
        const QPointF mid(f.left-.55*em-r-ring/2+(face&&s.shape=="speech"?-.1*em:0),f.top+r+ring/2);
        const int high=int(std::ceil(qMax(box.bottom(),face?mid.y()+r+ring/2:0)+f.bottom));
        QImage page(wide,qMax(1,high),QImage::Format_ARGB32_Premultiplied);page.fill(Qt::transparent);
        QPainter p(&page);p.setRenderHints(QPainter::Antialiasing|QPainter::SmoothPixmapTransform);
        const auto nameColor=title.isValid()?title:s.nameColor;
        if(part==8){
            auto shape=outline(s,box,em,face,mid.y());const double soft[4]={.5,.5,.5,.5};
            if(shape.isEmpty())shape=corners(box,soft,em,false);
            p.fillPath(shape,QColor(8,11,16,qRound(255*shade)));p.setBrush(Qt::NoBrush);
            const bool own=s.border.isValid()&&s.borderWidth>0;
            p.setPen(QPen(own?s.border:nameColor,qMax(1.,(own?s.borderWidth:.08)*em),Qt::SolidLine,Qt::FlatCap,Qt::MiterJoin));p.drawPath(shape);return page;
        }
        if(part&1)card(p,s,em,box,outline(s,box,em,face,mid.y()),mid,face);
        if(face&&part&1){
            const QRectF at(mid.x()-r,mid.y()-r,2*r,2*r);QPainterPath mask;
            const double soft[4]={.6,.6,.6,.6};
            if(s.faceShape=="circle")mask.addEllipse(at);
            else if(s.faceShape=="rounded")mask=corners(at,soft,em,false);
            else if(s.faceShape=="hexagon")mask=hexagon(at,r/2);
            else mask.addRect(at);
            p.fillPath(mask,brush(s.faceFill,at,90));
            if(m.avatar.isNull()){
                const auto letter=(m.name.isEmpty()?QStringLiteral("?"):m.name.left(m.name.at(0).isHighSurrogate()?2:1)).toUpper();
                p.setFont(font(s.nameFont,r*.95,true));p.setPen(s.nameColor);p.drawText(at,Qt::AlignCenter,letter);
            }else{p.save();p.setClipPath(mask);p.drawImage(at,m.avatar);p.restore();}
            if(ring>0){p.setBrush(Qt::NoBrush);p.setPen(QPen(s.ring,ring));p.drawPath(mask);}
        }
        // Decorations stay under the words, so no theme can hide what is written.
        if(part&1)decor(p,s,em,box,mid,face,"front",{});
        const double x=box.left()+f.pad[3],y=box.top()+f.pad[0],base=y+(f.head+nm.ascent()-nm.descent())/2;
        if(part&2){
        p.setFont(nameFont);
        if(s.shadow.isValid()){p.setPen(s.shadow);p.drawText(QPointF(x+.06*em,base+.06*em),name);}
        p.setPen(nameColor);p.drawText(QPointF(x,base),name);
        double to=x+nm.horizontalAdvance(name)+air;p.setFont(chipFont);
        const double chipBase=y+(f.head+cm.ascent()-cm.descent())/2;
        if(chip>0){
            auto c=roleColor(m.role);if(title.isValid()&&s.roleStyle!="solid")c=QColor((c.red()*3+510)/5,(c.green()*3+510)/5,(c.blue()*3+510)/5);const QRectF tag(to,y+(f.head-1.02*em)/2,chip-air,1.02*em);
            if(s.roleStyle!="text"){
                const double q=qMin(s.roleRadius*em,tag.height()/2);auto back=c;if(s.roleStyle=="outline"){if(title.isValid())back=QColor(12,15,22,190);else back.setAlpha(40);}
                p.setPen(s.roleStyle=="outline"?QPen(c,qMax(1.,.06*em)):QPen(Qt::NoPen));p.setBrush(back);p.drawRoundedRect(tag,q,q);
            }
            p.setPen(s.roleStyle=="solid"?QColor("#14161c"):c);p.drawText(QPointF(to+pad,chipBase),role);to+=chip;
        }
        if(clock>0){auto c=nameColor;if(!title.isValid())c.setAlpha(170);p.setPen(c);p.drawText(QPointF(to,chipBase),m.time);}
        }
        if(!(part&4))return page;
        const QPointF start(x,y+f.head+.15*em);const QRectF area(0,0,f.room+2,body);
        if(s.shadow.isValid()){
            QImage words(qMax(1,int(std::ceil(area.width()))),qMax(1,int(std::ceil(body))),QImage::Format_ARGB32_Premultiplied);words.fill(Qt::transparent);
            QPainter w(&words);w.setRenderHint(QPainter::Antialiasing);doc.drawContents(&w,area);
            w.setCompositionMode(QPainter::CompositionMode_SourceIn);w.fillRect(words.rect(),s.shadow);w.end();
            p.drawImage(start+QPointF(.06*em,.06*em),words);
        }
        p.save();p.translate(start);p.setClipRect(area);doc.drawContents(&p,area);p.restore();
        return page;
    }
};
// ---- the user's themes ---------------------------------------------------------------------------------------
struct Library {
    Kind kind;
    mutable QMutex guard;
    QMap<QString,Theme> items;
    QString folder;
    int edition=0;
    QSet<QString> retired;                 // files of a theme which is built in now
    static bool own(const QString &id){static const QRegularExpression good("^my-[0-9a-f]{8}$");return good.match(id).hasMatch();}
    QString path(const QString &id) const {return folder+"/"+id+".json";}
    void open(const QString &where){
        QMutexLocker lock(&guard);folder=where;items.clear();retired.clear();
        for(const auto &info:QDir(where).entryInfoList({"my-*.json"},QDir::Files,QDir::Name)){
            const auto id=info.completeBaseName();
            if(!own(id)||info.size()>fileLimit||items.size()>=100)continue;
            QFile f(info.filePath());if(!f.open(QIODevice::ReadOnly))continue;
            QString error;const auto data=f.readAll();
            if(auto t=read(data,error,nullptr,nullptr,kind)){t->id=id;t->edition=++edition;items.insert(id,t);continue;}
            // Tavern added as a file before it became built-in: the chat of its channel keeps the look.
            const auto t=kind.make(QJsonDocument::fromJson(data).object(),nullptr);
            if(QLatin1String(kind.format)=="kr4v3r-chat-theme"&&t&&reservedTavern(*t,error))retired.insert(id);
        }
    }
    QString current(const QString &id) const {QMutexLocker lock(&guard);return retired.contains(id)?QStringLiteral("tavern"):id;}
    Theme find(const QString &id) const {QMutexLocker lock(&guard);return items.value(id);}
    QMap<QString,QString> names() const {QMutexLocker lock(&guard);QMap<QString,QString> out;for(auto it=items.begin();it!=items.end();++it)out.insert(it.key(),it.value()->name);return out;}
    // A stored theme is never changed: the video thread may be drawing with it.
    QString save(const QJsonObject &json,QString id,QString &error){
        auto t=kind.make(json,nullptr);
        if(QLatin1String(kind.format)=="kr4v3r-chat-theme"&&reservedTavern(*t,error))return {};
        QMutexLocker lock(&guard);
        if(id.isEmpty()&&items.size()>=100){error=QStringLiteral("Тем уже 100. Удалите ненужные.");return {};}
        if(!own(id))id="my-"+QUuid::createUuid().toString(QUuid::WithoutBraces).left(8);
        QDir().mkpath(folder);
        QSaveFile f(path(id));
        if(!f.open(QIODevice::WriteOnly)||f.write(QJsonDocument(t->json).toJson())<0||!f.commit()){error=QStringLiteral("Не удалось сохранить тему на диск.");return {};}
        t->id=id;t->edition=++edition;items.insert(id,t);return id;
    }
    void remove(const QString &id){QMutexLocker lock(&guard);if(!own(id))return;items.remove(id);QFile::remove(path(id));}
};
inline Library &library(){static Library all;return all;}
}
