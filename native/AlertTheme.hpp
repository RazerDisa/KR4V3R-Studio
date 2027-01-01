// Looks of alerts. The card, its decorations, the limits and the files are those of the chat themes (ChatTheme.hpp),
// here are the words, the place of the picture and the movement. docs/alert-theme-gpt.ru.md describes the format.
namespace StudioAlertTheme {
using StudioTheme::Theme;
struct Spec:StudioTheme::Spec {
    bool head=true,headBold=true,textBold=true;
    double textSize=1.4,share=.62;
    QColor accent;
    QString align,picture,place,in,out;
    int inTime=450,outTime=300;            // ms
};
inline QStringList places(){auto all=StudioTheme::anchors();all.removeAll("avatar");return all;}
inline QStringList moves(){return {"fade","left","right","top","bottom","zoom","bounce","none"};}
inline Theme build(const QJsonObject &raw,QStringList *notes=nullptr){
    auto s=std::make_shared<Spec>();
    const auto part=[&](const QString &key){
        if(raw.contains(key)&&!raw.value(key).isObject()&&notes)notes->append(key+QStringLiteral(": нужен объект { }"));
        return StudioTheme::Reader{raw.value(key).toObject(),{},key,notes,{}};
    };
    StudioTheme::Reader top{raw,{},{},notes,{"format","version","key","only","card","head","text","layout","motion","decor"}};
    s->name=top.text("title",QStringLiteral("Моя тема"),40).trimmed();if(s->name.isEmpty())s->name=QStringLiteral("Моя тема");
    s->author=top.text("author",{},40).trimmed();top.rest();
    auto b=part("card");
    s->shape=b.word("shape","rounded",{"rounded","rect","cut","hexagon","none"});
    b.four("radius",s->radius,0,3);b.four("padding",s->pad,.2,3);
    s->fill=b.colors("fill","#0a121ae1");s->angle=b.num("angle",0,0,360);
    s->border=b.color("border",{});s->borderWidth=b.num("borderWidth",.1,0,.6);
    s->inner=b.color("innerBorder",{});
    s->glow=b.color("glow",{});s->glowSize=b.num("glowSize",.4,0,1.2);
    s->full=b.word("width","fit",{"fit","full"})=="full";b.rest();
    const auto yes=[](StudioTheme::Reader &r,const char *name){if(!r.from.value(QLatin1String(name)).isBool())r.from[QLatin1String(name)]=true;return r.flag(name);};
    auto n=part("head");
    s->head=yes(n,"show");s->nameFont=n.text("font","Segoe UI",40);s->nameSize=n.num("size",.8,.5,1.6);s->nameColor=n.color("color","#52eac4");
    if(!s->nameColor.isValid())s->nameColor=QColor("#ffffff");
    s->headBold=yes(n,"bold");s->upper=n.flag("uppercase");s->spacing=n.num("spacing",0,0,.4);s->prefix=n.text("prefix",{},6);n.rest();
    auto t=part("text");
    s->textFont=t.text("font","Segoe UI",40);s->textSize=t.num("size",1.4,.8,3);s->textColor=t.color("color","#ffffff");if(!s->textColor.isValid())s->textColor=Qt::white;
    s->accent=t.color("accent",{});s->shadow=t.color("shadow",{});s->textBold=yes(t,"bold");s->align=t.word("align","center",{"left","center","right"});t.rest();
    auto l=part("layout");
    s->picture=l.word("picture","top",{"top","bottom","left","right","behind"});
    s->share=l.num("share",.62,.25,.8);s->place=l.word("card","center",{"top","center","bottom"});l.rest();
    auto m=part("motion");
    s->in=m.word("in","fade",moves());s->out=m.word("out","fade",moves());
    s->inTime=int(m.num("inTime",.45,.1,1.5)*1000);s->outTime=int(m.num("outTime",.3,.1,.6)*1000);m.rest();
    const auto decor=StudioTheme::ornaments(raw,s->decor,places(),notes);
    if(notes&&s->shape!="none"){
        for(const auto &c:s->fill)if(c.alpha()>120){
            if(StudioTheme::contrast(c,s->textColor)<3){notes->append(QStringLiteral("text.color: текст сливается с фоном, сделайте его светлее или темнее"));break;}
            if(s->accent.isValid()&&StudioTheme::contrast(c,s->accent)<2.2){notes->append(QStringLiteral("text.accent: ник и сумма сливаются с фоном"));break;}
        }
    }
    s->json=top.to;
    s->json["format"]="kr4v3r-alert-theme";s->json["version"]=1;
    s->json["card"]=b.to;s->json["head"]=n.to;s->json["text"]=t.to;s->json["layout"]=l.to;s->json["motion"]=m.to;s->json["decor"]=decor;
    return s;
}
inline StudioTheme::Kind kind(){StudioTheme::Kind k;k.format="kr4v3r-alert-theme";k.make=[](const QJsonObject &o,QStringList *notes){return build(o,notes);};return k;}
inline StudioTheme::Library &library(){static StudioTheme::Library all;static const bool set=(all.kind=kind(),true);(void)set;return all;}
inline const Spec &as(const Theme &t){return static_cast<const Spec &>(*t);}
// A ready alert takes the colours and fonts of a chat theme, its shape and decorations stay.
inline QJsonObject recolour(QJsonObject alert,const QJsonObject &chat){
    const auto bubble=chat.value("bubble").toObject(),name=chat.value("name").toObject(),words=chat.value("text").toObject();
    auto card=alert.value("card").toObject(),head=alert.value("head").toObject(),text=alert.value("text").toObject();
    for(const auto key:{"fill","angle","border","innerBorder","glow"})if(bubble.contains(QLatin1String(key)))card[QLatin1String(key)]=bubble.value(QLatin1String(key));
    for(const auto key:{"color","font"}){if(name.contains(QLatin1String(key)))head[QLatin1String(key)]=name.value(QLatin1String(key));if(words.contains(QLatin1String(key)))text[QLatin1String(key)]=words.value(QLatin1String(key));}
    if(name.contains("color"))text["accent"]=name.value("color");
    if(words.contains("shadow"))text["shadow"]=words.value("shadow");
    alert["card"]=card;alert["head"]=head;alert["text"]=text;return alert;
}
// ---- movement ------------------------------------------------------------------------------------------------
struct Pose {double x=0,y=0,scale=1,alpha=1;};      // shift in parts of the area
inline Pose pose(const QString &how,double part){       // 0: not there yet, 1: in place
    const double t=qBound(0.,part,1.),ease=1-std::pow(1-t,3);
    Pose p;
    if(how=="none"){p.alpha=t>0?1:0;return p;}
    if(how=="fade"){p.alpha=t;return p;}
    p.alpha=qMin(1.,t*2.5);
    if(how=="left")p.x=ease-1;else if(how=="right")p.x=1-ease;
    else if(how=="top")p.y=ease-1;else if(how=="bottom")p.y=1-ease;
    else if(how=="zoom")p.scale=.5+.5*ease;
    else if(how=="bounce"){const double c=2.2,u=t-1;p.scale=qMax(.05,1+(c+1)*u*u*u+c*u*u);}
    return p;
}
// ---- drawing -------------------------------------------------------------------------------------------------
struct Words {QString title,text;QList<QPair<int,int>> strong;};    // strong: start and length of a name or a sum
// Where the picture or the video stands. OBS draws the video itself, so this does not depend on the words.
inline QRectF mediaArea(const Spec &s,const QSizeF &size,bool words){
    const double w=size.width(),h=size.height();
    if(!words||s.picture=="behind")return {0,0,w,h};
    if(s.picture=="left")return {0,0,w*s.share,h};
    if(s.picture=="right")return {w*(1-s.share),0,w*s.share,h};
    return {0,s.picture=="bottom"?h*(1-s.share):0,w,h*s.share};
}
class Painter {
    StudioTheme::Art art;
    static void arrange(QTextDocument &doc,const Spec &s,const Words &m,double px,double wide){
        auto f=StudioTheme::font(s.textFont,px,s.textBold);
        doc.setUndoRedoEnabled(false);doc.setDocumentMargin(0);doc.setDefaultFont(f);doc.clear();
        QTextCursor at(&doc);QTextBlockFormat line;line.setAlignment(s.align=="left"?Qt::AlignLeft:s.align=="right"?Qt::AlignRight:Qt::AlignHCenter);at.setBlockFormat(line);
        QTextCharFormat plain,strong;plain.setForeground(s.textColor);plain.setFont(f);strong=plain;strong.setForeground(s.accent.isValid()?s.accent:s.textColor);
        int done=0;
        for(const auto &part:m.strong){
            const int from=qBound(done,part.first,int(m.text.size())),till=qBound(from,part.first+part.second,int(m.text.size()));
            at.insertText(m.text.mid(done,from-done),plain);
            auto name=m.text.mid(from,till-from);if(name.size()<=18)name.replace(' ',QChar(0xA0));     // "500 roubles" stays on one line
            at.insertText(name,strong);done=till;
        }
        at.insertText(m.text.mid(done),plain);doc.setTextWidth(wide);
    }
public:
    static double unit(const Spec &s,const QSizeF &size,bool media){
        const bool side=media&&(s.picture=="left"||s.picture=="right"),stack=media&&(s.picture=="top"||s.picture=="bottom");
        return qMax(6.,qMin(size.width()/(side?28:22),size.height()/(stack?15:6)));
    }
    // The card with the words. The picture is drawn under this layer.
    QImage card(const Spec &s,const Words &m,const QSize &size,bool media,QRectF *where=nullptr){
        QImage page(size,QImage::Format_ARGB32_Premultiplied);page.fill(Qt::transparent);
        const bool title=s.head&&!m.title.isEmpty();
        if(m.text.isEmpty())return page;
        const double em=unit(s,size,media);art.fit(s,em);
        QRectF room(0,0,size.width(),size.height());
        if(media&&s.picture!="behind"){
            const auto pic=mediaArea(s,size,true);
            if(s.picture=="top")room.setTop(pic.bottom());else if(s.picture=="bottom")room.setBottom(pic.top());
            else if(s.picture=="left")room.setLeft(pic.right());else room.setRight(pic.left());
        }
        // Decorations and the glow need space around the card.
        double over[4]={.15,.15,.15,.15};const auto grow=[&](int side,double v){over[side]=qMax(over[side],v);};
        const double edge=qMax(s.glow.isValid()?s.glowSize:0,s.border.isValid()?s.borderWidth/2:0);for(int i=0;i<4;++i)grow(i,edge);
        for(const auto &d:s.decor){
            if(d.layer=="inside")continue;
            const double rad=d.turn*M_PI/180,line=d.line.isValid()?d.lineWidth/2:0;
            const double hw=(std::abs(d.w*std::cos(rad))+std::abs(d.h*std::sin(rad)))/2+line,hh=(std::abs(d.w*std::sin(rad))+std::abs(d.h*std::cos(rad)))/2+line;
            for(int i:{0,d.count-1}){
                const double x=d.x+i*d.stepX,y=d.y+i*d.stepY;
                if(d.anchor.startsWith("top"))grow(0,hh-y);
                if(d.anchor.startsWith("bottom"))grow(2,hh+y);
                if(d.stretch)continue;
                if(d.anchor.endsWith("left"))grow(3,hw-x);
                if(d.anchor.endsWith("right"))grow(1,hw+x);
            }
        }
        // At most a part of a narrow place goes to decorations.
        const double shrinkX=qMin(1.,room.width()*.3/em/(over[1]+over[3])),shrinkY=qMin(1.,room.height()*.4/em/(over[0]+over[2]));
        room.adjust(over[3]*em*shrinkX,over[0]*em*shrinkY,-over[1]*em*shrinkX,-over[2]*em*shrinkY);
        const double side=qMin(1.,room.width()*.4/em/(s.pad[1]+s.pad[3])),tall=qMin(1.,room.height()*.4/em/(s.pad[0]+s.pad[2]));
        const double left=s.pad[3]*em*side,right=s.pad[1]*em*side,up=s.pad[0]*em*tall,down=s.pad[2]*em*tall;
        const double wide=qMax(em,room.width()-left-right),high=qMax(em,room.height()-up-down);
        // The words get smaller until they fit, the title with them. What does not fit even then is cut with dots.
        QTextDocument doc;auto words=m;const double most=qMin(s.textSize*em,high),least=qMin(most,qMax(8.,.5*em));double px=most,headHigh=0;
        QFont headFont;const auto fits=[&]{return doc.size().height()<=high-headHigh+1&&doc.idealWidth()<=wide+1;};
        for(;;){
            const double part=px/most;
            headFont=StudioTheme::font(s.nameFont,qMin(s.nameSize*em*part,high*.3),s.headBold);
            if(s.spacing>0)headFont.setLetterSpacing(QFont::AbsoluteSpacing,s.spacing*em*part);
            headHigh=title?QFontMetricsF(headFont).height()+.12*em*part:0;
            arrange(doc,s,words,px,wide);if(fits()||px<=least)break;
            px=qMax(least,px*.94);
        }
        const QFontMetricsF hm(headFont);
        const auto head=title?hm.elidedText(s.prefix+(s.upper?m.title.toUpper():m.title),Qt::ElideRight,wide):QString();
        while(!fits()&&words.text.size()>2){
            auto cut=words.text.left(qMax(1,int(words.text.size()*9/10)-1));if(cut.back().isHighSurrogate())cut.chop(1);
            words.text=cut.trimmed()+QStringLiteral("…");arrange(doc,s,words,px,wide);
        }
        // Lines of about the same length: no single word is left at the end.
        if(s.align=="center"&&!s.full&&fits()){
            const double was=doc.size().height();double good=doc.textWidth();
            for(double w=good*.95;w>good*.55&&w>6*em;w*=.95){doc.setTextWidth(w);if(doc.size().height()>was+1||doc.idealWidth()>w+1)break;good=w;}
            doc.setTextWidth(good);
        }
        const double body=qMin(doc.size().height(),high-headHigh);
        const double inner=s.full?wide:qMin(wide,qMax(qMin(6*em,wide),qMax(doc.idealWidth()+2,title?hm.horizontalAdvance(head)+2:0)));
        if(s.full||s.align!="center"||doc.textWidth()>inner)doc.setTextWidth(inner);
        const double shift=s.align=="center"?(inner-doc.textWidth())/2:0;       // the words stand in the middle of the card
        QRectF box(0,0,inner+left+right,up+headHigh+body+down);
        // Next to the picture the card stands close to it, otherwise where the theme wants.
        const bool stack=media&&(s.picture=="top"||s.picture=="bottom");
        const double y=stack?(s.picture=="top"?room.top():room.bottom()-box.height()):s.place=="top"?room.top():s.place=="bottom"?room.bottom()-box.height():room.center().y()-box.height()/2;
        const double x=media&&s.picture=="left"?room.left():media&&s.picture=="right"?room.right()-box.width():room.center().x()-box.width()/2;
        box.moveTo(x,y);if(where)*where=box;
        QPainter p(&page);p.setRenderHints(QPainter::Antialiasing|QPainter::SmoothPixmapTransform|QPainter::TextAntialiasing);
        art.card(p,s,em,box,StudioTheme::outline(s,box,em,false,0));art.over(p,s,em,box);
        const QPointF start(box.left()+left,box.top()+up);
        if(title){
            const double base=start.y()+hm.ascent(),free=inner-hm.horizontalAdvance(head);
            const QPointF at(start.x()+(s.align=="left"?0:s.align=="right"?free:free/2),base);
            p.setFont(headFont);
            if(s.shadow.isValid()){p.setPen(s.shadow);p.drawText(at+QPointF(.06*em,.06*em),head);}
            p.setPen(s.nameColor);p.drawText(at,head);
        }
        const QPointF to=start+QPointF(shift,headHigh);const QRectF area(0,0,inner+2,body+2);
        if(s.shadow.isValid()){
            QImage mask(qMax(1,int(std::ceil(area.width()))),qMax(1,int(std::ceil(area.height()))),QImage::Format_ARGB32_Premultiplied);mask.fill(Qt::transparent);
            QPainter w(&mask);w.setRenderHint(QPainter::Antialiasing);doc.drawContents(&w,area);
            w.setCompositionMode(QPainter::CompositionMode_SourceIn);w.fillRect(mask.rect(),s.shadow);w.end();
            p.drawImage(to+QPointF(.07*em,.07*em),mask);
        }
        p.translate(to);p.setClipRect(area);doc.drawContents(&p,area);
        return page;
    }
    // Picture and card in the place where the movement has brought them.
    static void stage(QPainter &p,const QSize &size,const QImage &card,const QImage &picture,const QRectF &area,const Pose &at){
        p.save();p.setRenderHints(QPainter::Antialiasing|QPainter::SmoothPixmapTransform);p.setOpacity(p.opacity()*at.alpha);
        p.translate(size.width()*(.5+at.x),size.height()*(.5+at.y));p.scale(at.scale,at.scale);p.translate(-size.width()/2.,-size.height()/2.);
        if(!picture.isNull()){
            const auto fit=QSizeF(picture.size()).scaled(area.size(),Qt::KeepAspectRatio);
            p.drawImage(QRectF(area.center()-QPointF(fit.width()/2,fit.height()/2),fit),picture);
        }
        if(!card.isNull())p.drawImage(0,0,card);
        p.restore();
    }
};
}
