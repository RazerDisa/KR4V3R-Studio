#pragma once
#include <QFont>
#include <QImage>
#include <QPainter>
#include <QPainterPath>
#include <QTextDocument>
#include <cmath>
// The clover look of Glass Chat drawn by Studio itself, without a browser. Sizes are in em, as in overlay.css.
namespace StudioClover {
// This look belongs to one channel. Everyone else gets "glass" instead.
static bool allowed(const QString &channel){return channel==QLatin1String("live_el");}
static QString theme(const QString &wanted,const QString &channel){
    if(allowed(channel))return wanted.isEmpty()?QStringLiteral("clover"):wanted;
    return wanted.isEmpty()||wanted=="clover"?QStringLiteral("glass"):wanted;
}
struct Line {QString name,role,time,seed;QImage avatar;};
class Art {
    double em=0;
    QString look;
    bool face=true;
    int wide=420;
    QImage flower,vine[4];
    static QPolygonF hexagon(double x,double y,double w,double h,double c){
        const double m=y+h/2;
        return QPolygonF({{x+c,y},{x+w-c,y},{x+w,m},{x+w-c,y+h},{x+c,y+h},{x,m}});
    }
    static QFont mono(double px){
        QFont f;f.setFamilies({QStringLiteral("JetBrains Mono"),QStringLiteral("Cascadia Mono"),QStringLiteral("Consolas"),QStringLiteral("monospace")});
        f.setPixelSize(qMax(7,qRound(px)));f.setBold(true);return f;
    }
    static void glow(QPainter &p,const QPolygonF &shape,QColor color,double size){
        p.setBrush(Qt::NoBrush);
        for(int i=3;i>0;--i){color.setAlpha(26);p.setPen(QPen(color,size*i,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));p.drawPolygon(shape);}
    }
    static void star(QPainter &p,QPointF at,double size){
        QPainterPath s;const double r=size/2,q=r*.12;
        s.moveTo(0,-r);s.quadTo(q,-q,r,0);s.quadTo(q,q,0,r);s.quadTo(-q,q,-r,0);s.quadTo(-q,-q,0,-r);
        p.save();p.translate(at);p.setPen(Qt::NoPen);
        QRadialGradient halo(0,0,size*.8);halo.setColorAt(0,QColor(255,214,120,120));halo.setColorAt(1,QColor(255,214,120,0));
        p.setBrush(halo);p.drawEllipse(QPointF(0,0),size*.8,size*.8);
        p.setBrush(QColor(255,244,200,215));p.drawPath(s);p.restore();
    }
public:
    // What to draw: 1 the card with its pictures, 2 the name, the role and the time, 4 the text, 8 a plain dark card
    // with a frame. Paper puts them together for the see-through chat above the game and for the moving text.
    int part=7;
    double shade=0;
    bool bright=false;
    // Finished messages. Only a new one is drawn, the rest are put in their new places.
    struct Tile {QImage picture;int above=0,step=0;};
    QHash<QString,Tile> ready,used;
    // The newest message is shown even if a low chat has no room for all of it.
    int place(QPainter &p,const Tile &tile,int bottom,bool force){
        if(!tile.step||(bottom-tile.step<0&&!force))return -1;
        const int top=qMax(0,bottom-tile.step);
        p.drawImage(QPoint(0,top-tile.above),tile.picture);return top;
    }
    template<class Document>
    Tile draw(const Line &m,Document &doc,double bodyHeight){
        QImage page(wide,720,QImage::Format_ARGB32_Premultiplied);page.fill(Qt::transparent);
        const int foot=qRound(.7*em);
        QPainter ink(&page);ink.setRenderHint(QPainter::Antialiasing);
        const double top=paint(ink,m,doc,bodyHeight,720-foot,wide);ink.end();
        if(top<0)return {};
        const int cut=qMax(0,int(top-.6*em));
        return {page.copy(0,cut,wide,720-cut),int(top)-cut,720-foot-int(top)};
    }
    static constexpr double right=1.15,side=1.55;
    double left=4.45;
    double textWidth(double width) const {return width-(left+right+2*side)*em;}
    void prepare(double size,const QString &key,bool avatars,int width){
        if(width!=wide||size!=em||key!=look||avatars!=face)ready.clear();
        look=key;face=avatars;wide=width;left=face?4.45:1.6;
        const bool same=size==em&&!flower.isNull();em=size;
        if(key!="clover"||same)return;
        auto load=[&](const unsigned char *data,int length,double w,double h){
            return QImage::fromData(data,length,"PNG").scaled(qRound(w*em),qRound(h*em),Qt::IgnoreAspectRatio,Qt::SmoothTransformation).convertToFormat(QImage::Format_ARGB32_Premultiplied);
        };
        flower=load(cloverPng,sizeof(cloverPng),3.3,3.3);
        vine[0]=load(vinePng,sizeof(vinePng),5.6,3.95);
        vine[1]=vine[0].mirrored(true,false);vine[2]=vine[0].mirrored(false,true);vine[3]=vine[0].mirrored(true,true);
    }
    // Draws a message above `bottom` and returns its upper edge, or a negative number if there is no room.
    template<class Document>
    double paint(QPainter &p,const Line &m,Document &doc,double bodyHeight,double bottom,double width){
        const QColor accent(124,255,138);
        auto nameFont=mono(.82*em),roleFont=mono(.56*em);
        nameFont.setLetterSpacing(QFont::AbsoluteSpacing,.16*.82*em);roleFont.setLetterSpacing(QFont::AbsoluteSpacing,.14*.56*em);
        const QFontMetricsF nm(nameFont),rm(roleFont);
        const double head=1.25*.95*em,room=width-(left+right+2*side)*em;
        const auto role=m.role.section('|',0,0).toUpper();QColor roleColor(m.role.section('|',1));if(bright)roleColor=QColor((roleColor.red()*3+510)/5,(roleColor.green()*3+510)/5,(roleColor.blue()*3+510)/5);
        const double chip=role.isEmpty()?0:rm.horizontalAdvance(role)+1.3*.56*em;
        const auto time=m.time.isEmpty()?0:rm.horizontalAdvance(m.time)+.45*em;
        const auto name=nm.elidedText(m.name.toUpper(),Qt::ElideRight,qMax(2*em,room-time-(chip?chip+.45*em:0)));
        const double line=nm.horizontalAdvance(name)+(chip?chip+.45*em:0)+time;
        const double most=room+2*side*em,w=qMin(most,qMax(11.5*em,qMax(line,doc.idealWidth())+2*side*em+1));
        const double h=(.7+.72+.2)*em+head+bodyHeight;
        const double x=left*em,y=bottom-1.55*em-h,top=y-1.8*em;
        if(top<0)return -1;
        const double s1=qMax(1.,em*.09),s2=qMax(.8,em*.05),o=s1/2,d=em*.28,c=qMin(h/2,em*.95);
        const auto outer=hexagon(x+o,y+o,w-2*o,h-2*o,c),inner=hexagon(x+d*1.7,y+d,w-d*3.4,h-d*2,c*.82);
        if(part==8){p.setPen(QPen(accent,s1,Qt::SolidLine,Qt::SquareCap,Qt::MiterJoin));p.setBrush(QColor(8,11,16,qRound(255*shade)));p.drawPolygon(outer);return top;}
        if(part&1){
        glow(p,outer,accent,.17*em);
        p.setPen(QPen(QColor(124,255,138,242),s1,Qt::SolidLine,Qt::SquareCap,Qt::MiterJoin));p.setBrush(QColor(4,8,5,217));p.drawPolygon(outer);
        p.setPen(QPen(QColor(124,255,138,140),s2,Qt::SolidLine,Qt::SquareCap,Qt::MiterJoin));p.setBrush(Qt::NoBrush);p.drawPolygon(inner);
        }
        // Vines in the corners. The pictures have a margin of half an em.
        const double vx=x-1.45*em,vr=x+w+.95*em-5.1*em,vt=y-2.1*em,vb=y+h+1.6*em-3.45*em;
        // Whole pixels: a picture between pixels is resampled and costs many times more.
        const auto put=[&p](double px,double py,const QImage &pic){p.drawImage(QPoint(qRound(px),qRound(py)),pic);};
        if(part&1){put(vx,vt,vine[0]);put(vr,vt,vine[1]);put(vx,vb,vine[2]);put(vr,vb,vine[3]);}
        // Avatar in a double ring
        if(face&&part&1){
            const double r=1.375*em;const QPointF mid(.95*em+r,y+.15*em+r);
            for(int i=3;i>0;--i){p.setPen(QPen(QColor(124,255,138,22),.18*em*i));p.setBrush(Qt::NoBrush);p.drawEllipse(mid,r+.15*em,r+.15*em);}
            p.setPen(QPen(QColor(124,255,138,140),.07*em));p.setBrush(QColor(4,8,5,230));p.drawEllipse(mid,r+.17*em,r+.17*em);
            QRadialGradient light(mid-QPointF(0,.3*r),1.3*r);light.setColorAt(0,QColor(38,82,44));light.setColorAt(1,QColor(5,10,6));
            p.setPen(Qt::NoPen);p.setBrush(light);p.drawEllipse(mid,r,r);
            if(m.avatar.isNull()){
                p.setFont(mono(1.15*em));p.setPen(accent);p.drawText(QRectF(mid.x()-r,mid.y()-r,2*r,2*r),Qt::AlignCenter,m.name.left(1).toUpper());
            }else{
                p.save();QPainterPath mask;mask.addEllipse(mid,r,r);p.setClipPath(mask);p.drawImage(QRectF(mid.x()-r,mid.y()-r,2*r,2*r),m.avatar);p.restore();
            }
            p.setPen(QPen(accent,.1*em));p.setBrush(Qt::NoBrush);p.drawEllipse(mid,r,r);
        }
        // Name, role and time
        const double tx=x+side*em,ty=y+.7*em;
        if(part&2){
        p.setFont(nameFont);p.setPen(QColor(0,0,0,170));p.drawText(QPointF(tx,ty+(head+nm.ascent()-nm.descent())/2+.06*em),name);
        p.setPen(accent);p.drawText(QPointF(tx,ty+(head+nm.ascent()-nm.descent())/2),name);
        double at=tx+nm.horizontalAdvance(name)+.45*em;
        p.setFont(roleFont);
        if(chip){
            const double ch=rm.height()+.28*.56*em;const QRectF box(at,ty+(head-ch)/2,chip,ch);
            auto edge=roleColor,back=roleColor;edge.setAlpha(204);back.setAlpha(30);if(bright)back=QColor(12,15,22,190);
            p.setPen(QPen(edge,1));p.setBrush(back);p.drawRoundedRect(box,.14*em,.14*em);
            p.setPen(roleColor);p.drawText(box.translated(.07*.56*em,0),Qt::AlignCenter,role);at+=chip+.45*em;
        }
        if(time>0){p.setPen(QColor(124,255,138,bright?255:160));p.drawText(QPointF(at,ty+(head+rm.ascent()-rm.descent())/2),m.time);}
        }
        if(part&4){
        p.save();p.translate(tx,ty+head+.2*em);p.setClipRect(QRectF(0,0,room+1,bodyHeight));doc.drawContents(&p,QRectF(0,0,room+1,bodyHeight));p.restore();
        }
        if(!(part&1))return top;
        put(x+w/2-1.65*em,y-2.25*em,flower);
        // Little stars. The place depends on the message, so they do not jump when the picture is drawn again.
        auto dice=qHash(m.seed,size_t(77));
        auto roll=[&dice](double a,double b){dice=dice*6364136223846793005ull+1442695040888963407ull;return a+(b-a)*double((dice>>33)&0xffff)/65535.;};
        const double spots[4][4]={{-.10,-.02,.96,1.12},{.58,.88,-.38,-.12},{.22,.70,1.04,1.18},{1.0,1.04,.1,.4}};
        for(const auto &s:spots){const double sx=roll(s[0],s[1]),sy=roll(s[2],s[3]);star(p,{qMin(x+w*sx,width-.4*em),qMax(y-1.8*em,y+h*sy)},roll(.35,.75)*em);}
        return top;
    }
};
}
