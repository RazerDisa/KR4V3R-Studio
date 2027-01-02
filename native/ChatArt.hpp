#pragma once
#include <QFont>
#include <QImage>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QTextDocument>
#include <cmath>
#include <functional>
#include <initializer_list>
#include <optional>
// Fourteen looks of the chat, drawn without a browser. The drawing is native/chat-themes/themes.js,
// in the same units: the page is 640 wide, the text is 24 high.
namespace StudioChatArt {
struct Look {const char *key,*accent;};
static const Look *look(const QString &key){
    static const Look all[]={{"glass","#b7f4ff"},{"aurora","#7cffdf"},{"manga","#fff44c"},{"console","#8cfb93"},{"sakura","#ffb9cf"},
        {"lunar","#ffdc90"},{"arcade","#ff98e6"},{"paper","#294576"},{"ember","#ffb66c"},{"ocean","#84faff"},{"minimal","#f3f5ff"},
        {"berry","#a52650"},{"cyber","#e7ff36"},{"broadcast","#cbff50"}};
    for(const auto &item:all)if(key==QLatin1String(item.key))return &item;
    return all;
}
static bool monospace(const QString &key){return key=="console"||key=="arcade";}
static QStringList family(const QString &key){
    return monospace(key)?QStringList{QStringLiteral("Cascadia Mono"),QStringLiteral("Consolas"),QStringLiteral("monospace")}:QStringList{QStringLiteral("Segoe UI"),QStringLiteral("Arial")};
}
static QColor textColor(const QString &key){return key=="manga"||key=="paper"||key=="berry"?QColor("#161328"):QColor("#fcfdff");}
struct Line {QString name,role,time;QImage avatar;bool face=true;};
class Pen {
    QPainter &p;
    const double k;
    const QString key;
    double halo=0;
    QColor haloColor;
    QPainterPath last;
    const double wide;                 // of the source, in pixels
    using Paint=std::optional<QBrush>;
    static QColor rgba(const char *text){   // #rrggbbaa as in CSS
        const QByteArray t(text);
        QColor c(QString::fromLatin1(t.left(7)));
        if(t.size()==9)c.setAlpha(t.mid(7).toInt(nullptr,16));
        return c;
    }
    static QBrush col(const char *text){return QBrush(rgba(text));}
    static QBrush col(const QColor &c){return QBrush(c);}
    static QBrush grad(double x,double y,double X,double Y,std::initializer_list<QColor> colors){
        QLinearGradient g(x,y,X,Y);int i=0;
        for(const auto &c:colors)g.setColorAt(double(i++)/double(colors.size()-1),c);
        return QBrush(g);
    }
    void path(const QPainterPath &shape,const Paint &fill,const Paint &line={},double width=1.6){
        last=shape;
        if(halo>0){
            p.setBrush(Qt::NoBrush);auto c=haloColor;c.setAlpha(qMax(8,haloColor.alpha()/7));
            for(int i=1;i<5;++i){p.setPen(QPen(c,halo*i/2.4,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));p.drawPath(shape);}
        }
        if(fill)p.fillPath(shape,*fill);
        if(line){p.setBrush(Qt::NoBrush);p.setPen(QPen(*line,width,Qt::SolidLine,Qt::FlatCap,Qt::MiterJoin));p.drawPath(shape);}
    }
    void rect(double x,double y,double w,double h,double r,const Paint &fill,const Paint &line={},double width=1.6){
        QPainterPath s;if(r>0){r=qMin(r,qMin(w,h)/2);s.addRoundedRect(QRectF(x,y,w,h),r,r);}else s.addRect(QRectF(x,y,w,h));
        path(s,fill,line,width);
    }
    void oval(double x,double y,double r,const Paint &fill,const Paint &line={},double width=1.5,double ry=0,double turn=0){
        QPainterPath s;s.addEllipse(QPointF(0,0),r,ry>0?ry:r);
        QTransform t;t.translate(x,y);t.rotateRadians(turn);path(t.map(s),fill,line,width);
    }
    void poly(std::initializer_list<double> v,const Paint &fill,const Paint &line={},double width=1.6){
        QPainterPath s;const double *d=v.begin();
        for(size_t i=0;i+1<v.size();i+=2)i?s.lineTo(d[i],d[i+1]):s.moveTo(d[i],d[i+1]);
        if(fill)s.closeSubpath();
        path(s,fill,line,width);
    }
    void star(double x,double y,double r,const QBrush &fill=QBrush(Qt::white)){
        poly({x,y-r,x+r*.23,y-r*.22,x+r*.78,y,x+r*.2,y+r*.2,x,y+r,x-r*.22,y+r*.2,x-r*.78,y,x-r*.22,y-r*.2},fill);
    }
    void arc(double x,double y,double r,double from,double to,const QBrush &line,double width=1.6){
        const double deg=180/3.14159265358979;const QRectF box(x-r,y-r,2*r,2*r);
        QPainterPath s;s.arcMoveTo(box,-from*deg);s.arcTo(box,-from*deg,-(to-from)*deg);path(s,{},line,width);
    }
    void glow(double size,const char *color="#ffffff"){halo=size;haloColor=rgba(color);}
    QFont font(double size,bool plain=false) const {
        QFont f;f.setFamilies(family(plain?QString():key));f.setPixelSize(qMax(6,qRound(size*k)));f.setBold(true);return f;
    }
    double width(const QString &t,double size,bool plain=false) const {return QFontMetricsF(font(size,plain)).horizontalAdvance(t)/k;}
    void text(const QString &t,double x,double y,const QColor &c,double size,bool plain=false){
        const auto at=p.transform().map(QPointF(x,y));
        p.save();p.resetTransform();p.setFont(font(size,plain));p.setPen(c);p.drawText(at,t);p.restore();
    }
    void pixels(double x,double y,double w,double h,const char *fill,const char *line){
        poly({x+13,y,x+w-13,y,x+w-13,y+6,x+w-6,y+6,x+w-6,y+13,x+w,y+13,x+w,y+h-13,x+w-6,y+h-13,x+w-6,y+h-6,x+w-13,y+h-6,x+w-13,y+h,
              x+13,y+h,x+13,y+h-6,x+6,y+h-6,x+6,y+h-13,x,y+h-13,x,y+13,x+6,y+13,x+6,y+6,x+13,y+6},col(fill),col(line),3);
    }
    void blossom(double x,double y,double r){
        for(int i=0;i<5;++i){
            const double t=i*1.257;
            oval(x+r*.51*std::cos(t),y+r*.51*std::sin(t),r*.57,grad(x,y-r,x,y+r,{Qt::white,rgba("#ff88b1")}),col("#fcafc4"),.7,r*.37,t);
        }
        oval(x,y,r*.23,col("#ffd890"));
    }
    void fruit(double x,double y){
        poly({x,y-8,x-22,y-24,x-5,y-23,x+1,y-12,x+11,y-26,x+20,y-25,x+9,y-9},col("#52a577"),col("#286744"),1);
        oval(x,y,16,col("#da2452"),col("#ffbec6"),2,18);
        for(int i=0;i<7;++i)oval(x-8+i%3*8,y-7+i/3*7,1.4,col("#ffda82"),{},1,2.4);
    }
public:
    // What to draw: 1 the card with its pictures, 2 the name, the role and the time, 4 the text, 8 a plain dark card
    // with a frame. Paper puts them together for the see-through chat above the game and for the moving text.
    int part=7;
    double shade=0;
    QColor title;                      // of the name instead of the usual one
    Pen(QPainter &painter,double scale,QString theme,double width):p(painter),k(scale),key(std::move(theme)),wide(width){}
    // The place without an avatar goes to the text.
    static double shift(bool face){return face?0:45;}
    static double textRoom(double k,bool face,double wide){return wide/k-186+shift(face);}
    double height(double body) const {return 39+63+body+37;}
    template<class Document>
    void draw(const Line &m,Document &doc,double body,int lines){
        const double X=119,T=39,W=wide/k+shift(m.face);
        const QColor accent(QString::fromLatin1(look(key)->accent));
        const auto a=col(accent),white=QBrush(Qt::white),gold=col("#ffd890"),ink=col("#161328");
        p.save();p.scale(k,k);p.translate(-shift(m.face),0);
        auto role=m.role.section('|',0,0).toUpper();
        double rw=role.isEmpty()?0:std::ceil(width(role,13,true))+22,tw=m.time.isEmpty()?0:width(m.time,13,true)+12;
        // Room for what hangs over the upper right corner
        double reserve=key=="broadcast"||key=="manga"||key=="paper"?75:key=="glass"||key=="berry"||key=="ocean"?48:0;
        auto name=m.name.isEmpty()?QStringLiteral("?"):m.name;
        const auto initial=name.left(name.at(0).isHighSurrogate()?2:1).toUpper();
        // Large letters: the name matters more than the time and the role.
        const double need=qMin(width(name,20),150.);
        if(W-210-rw-tw-reserve<need)tw=0;
        if(W-210-rw-reserve<need){rw=0;role.clear();}
        if(W-210-reserve<need&&key!="broadcast"&&key!="manga")reserve=0;
        const double most=W-210-rw-tw-reserve;
        if(width(name,20)>most)name=QFontMetricsF(font(20)).elidedText(name,Qt::ElideRight,qMax(60.,most)*k);
        const double nw=width(name,20),base=qMin(W-186,qMax(210.,qMax(nw+rw+tw+18+reserve,doc.idealWidth()/k)));
        const double R=std::ceil(X+base+34),B=T+63+body,Y=T+44,M=(R+88)/2,ny=T+30;
        const auto box=[&](const Paint &fill,const Paint &line,double r=15,double w=2){rect(87,T,R-87,B-T,r,fill,line,w);};
        if(part==8){box(col(QColor(8,11,16,qRound(255*shade))),col(title.isValid()?title:accent),15,2.4);p.restore();return;}
        if(part&1){
        QBrush av=col("#1c253c"),edge=a;QColor letter=accent;double rad=32;int shape=0;
        if(key=="glass"){
            glow(14,"#67c9f96b");
            box(grad(90,T,R,B,{rgba("#5785a7c9"),rgba("#182942d9"),rgba("#384964bd")}),grad(110,T,R,B,{Qt::white,rgba("#8bd5fe55"),rgba("#e7feff")}),35);glow(0);
            rect(93,T+5,R-99,B-T-10,30,{},col("#eaffff47"),1);
            arc(121,74,25,3.43,4.73,white,3);
            const double drops[5][3]={{R-36,T,15},{R-12,19,6},{R-7,B-5,10},{83,B-9,7},{64,45,9}};
            for(const auto &d:drops){
                if(!m.face&&d[0]<80)continue;
                const double x=d[0],y=d[1],r=d[2];
                oval(x,y,r,grad(x-r,y-r,x+r,y+r,{rgba("#d7faffc7"),rgba("#60c8f42a"),rgba("#e7ccff9f")}),col("#ebffffcc"),1);arc(x,y,r*.68,3.7,4.8,white,2);
            }
            star(R-60,T,10);star(109,B,6);
            av=grad(30,52,75,116,{rgba("#90dcff"),rgba("#23314d"),rgba("#657e99")});letter=Qt::white;
        }else if(key=="aurora"){
            box(col("#091d37f5"),col("#4ccfb0"),12);
            for(int i=0;i<155;++i){
                const double u=i/154.,x=92+(R-99)*u,y=22+9*std::sin(10*u)+5*std::cos(17*u);
                QColor clear=rgba(u<.45?"#4efad5":u<.7?"#79cfff":"#c185ff"),full=clear;clear.setAlpha(0);full.setAlpha(187);
                poly({x,y-9,x,49},{},grad(x,y-9,x,49,{clear,full,clear}),3);
            }
            for(int i=0;i<19;++i)star(101+(R-130)*((i*37)%101)/101,14+(i*11)%26,i%4?2:5);
            for(int i=0;i<11;++i){
                const double x=88+i*(R-87)/11,w=(R-87)/11;
                poly({x,B+1,x+w*.52,B-9-i%3*3,x+w,B+1},col("#488992"));poly({x,B+1,x+w*.52,B-8-i%3*3,x+w*.43,B-1},col("#c4faff"));
            }
            for(int i=0;i<6;++i){const double x=R-74+i*14,h=13+(i*7)%21;poly({x-9,B+8,x,B-h,x+9,B+8},col("#092436"),col("#549aaf"),1);}
            av=col("#0d2441");edge=col("#84f1dc");
        }else if(key=="manga"){
            poly({92,35,R+8,43,R-1,B+9,82,B+4,97,96,55,78,94,78},col("#ff4978"),ink,4);
            poly({89,30,R+3,38,R-8,B+1,85,B-3,95,89,61,72,93,76},col("#fffcf1"),col("#080718"),4);
            for(int i=0;i<6;++i)for(int j=0;j<4;++j)oval(R-26-i*5+j,47+j*6,2-j*.35,col("#201829"));
            poly({101,32,X+nw+24,31,X+nw+13,76,108,76},ink);
            for(int i=0;i<5;++i)poly({R-65+i*10,33,R-67+i*14,12+std::abs(i-2)*5.},{},white,3);
            av=a;letter=QColor("#161328");edge=ink;shape=8;
        }else if(key=="console"){
            box(col("#061512"),a,4,1);rect(87,21,R-87,24,4,col("#164831"));
            const QBrush lamps[3]={col("#ff4978"),gold,a};
            for(int i=0;i<3;++i)oval(103+i*15,33,4,lamps[i]);
            text(QStringLiteral("chat.sh   /   tty01"),159,38,accent,13);
            for(int i=0;i<5;++i)rect(R-49+i*7,37-2*i,4,3+2*i,0,a);
            text(QStringLiteral(">"),96,ny,accent,19);text(QStringLiteral("$"),96,T+61,accent,19);
            for(int i=0;i<int((B-48)/4);++i)rect(88,48+i*4,R-89,1,0,col("#83ffa312"));
            shape=4;av=col("#092319");if(m.face)rect(15,Y+39,75,4,1,a);text(QStringLiteral("RUN"),R-48,B+16,accent,12);
        }else if(key=="sakura"){
            box(col("#341c32f7"),col("#ee97bc"),21);rect(93,T+6,R-99,B-T-12,16,{},col("#ffc79464"),1);
            for(int j=0;j<2;++j){
                p.save();p.translate(j?R:89,j?B:T);if(j)p.rotate(180);
                poly({-11,20,7,0,37,-9,74,-9,104,-20},{},col("#da9a80"),3);poly({34,-9,43,-21,61,-27},{},gold,1.4);
                const double all[5][3]={{8,1,14},{34,-10,8},{55,-23,10},{75,-8,13},{104,-19,5}};
                for(const auto &b:all)blossom(b[0],b[1],b[2]);
                p.restore();
            }
            for(int i=0;i<6;++i)if(R-26-i*25>205)oval(R-26-i*25,19+i%3*7,6,col("#ffb0ca"),{},1,2.7,i*.7);
            if(m.face)blossom(30,Y+28,12);
            av=col("#54283c");edge=gold;
        }else if(key=="lunar"){
            box(grad(88,T,R,B,{rgba("#30244e"),rgba("#111631")}),gold,29,1.3);rect(93,T+5,R-99,B-T-10,25,{},col("#d3ad6d88"),1);
            for(int j:{-1,1}){poly({M+j*23,T,M+j*56,T-13,M+j*92,T,M+j*115,T-8},{},gold,1.5);star(M+j*56,T-13,6,gold);star(M+j*115,T-8,4,gold);}
            const double up=T-14;   // a little higher than in the sketch: a role must stay readable
            oval(M,up,22,col("#171632"),gold);glow(9,"#ffd89066");oval(M,up,16,gold);glow(0);oval(M+6,up-5,14,col("#171632"));star(M+9,up-1,6);
            for(int i=-1;i<=1;++i){const double x=M+i*28,y=B+(i?11:21);poly({x,B,x,y},{},gold,1);star(x,y,7,gold);}
            av=col("#262047");if(m.face){arc(51,Y,39,0,6.283,gold,1);star(51,Y-39,7);}
        }else if(key=="arcade"){
            pixels(93,46,R-87,B-T,"#5d27ae","#ee49b4");pixels(87,T,R-87,B-T,"#211443","#66f4ff");
            static const char *heart[6]={"0110110","1111111","1111111","0111110","0011100","0001000"};
            for(int i=0;i<3;++i)for(int j=0;j<6;++j)for(int n=0;n<7;++n)if(heart[j][n]=='1')rect(R-104+i*30+n*4,20+j*4,4,4,0,j==1&&n==1?white:col("#ff5193"));
            text(QStringLiteral("1UP"),111,31,rgba("#ffd890"),16);
            for(int i=0;i<10;++i)rect(112+i*15,B-5,12,9,0,col(i<7?"#ffd43f":"#694888"));
            shape=4;av=col("#5b2187");edge=col("#67fcff");
        }else if(key=="paper"){
            rect(92,T+3,R-83,B-T+4,3,col("#cf9b61"));rect(87,T,R-87,B-T,2,col("#fff6dc"));
            const double step=lines>0?body/lines:31;
            for(int i=0;i<lines;++i)rect(88,T+38+(i+1)*step,R-90,1,0,col("#95b8cb"));
            rect(110,T,1.5,B-T,0,col("#f28a88"));
            for(int i=0;i<int((B-T)/21);++i){oval(97,T+16+i*21,4,col("#74523c"));rect(77,T+14+i*21,22,4,2,col("#93a2b9"),col("#252334"),1);}
            p.save();p.translate(R-54,T);p.rotate(12);rect(-42,-12,84,24,1,col("#ffb559cc"));
            for(int i=0;i<7;++i)poly({-41.+i*12,10,-32.+i*12,-10},{},col("#fff9c3aa"),4);
            p.restore();
            poly({R-26,B,R-26,B-26,R,B-26},col("#e9c791"));
            av=col("#ffdb81");shape=4;
        }else if(key=="ember"){
            poly({84,T+14,105,T,R-25,T,R,T+19,R-6,B-10,R-34,B,105,B,85,B-14},grad(90,T,90,B,{rgba("#4d2016"),rgba("#1c1112"),rgba("#441710")}),col("#ff7935"),2);
            for(int i=0;i<42;++i){const double x=96+i*(R-115)/42;oval(x,T-4-(i*17)%26,1+i%2,i%2?gold:col("#ee5c26"),{},1,1+i%4,.54);}
            for(int j=0;j<2;++j){
                p.save();p.translate(j?R-10:96,B);if(j)p.scale(-1,1);
                for(int i=0;i<5;++i){
                    const double x=i*14,y=-48./(i+1);
                    glow(7,"#ff4a0066");poly({x-9,1,x-10,y*.56,x-18,y,x+2,y*.61,x+10,-4,x+14,2},col("#ff5c20"));glow(0);
                    poly({x-6,1,x-7,y*.45,x+7,1},gold);
                }
                p.restore();
            }
            shape=6;av=col("#461c13");
        }else if(key=="ocean"){
            box(grad(110,T,R,B,{rgba("#12324f"),rgba("#053549"),rgba("#071d36")}),a,25,1.3);
            const char *water[3]={"#0c9caf","#196094","#0a344e"},*foam[3]={"#a8ffff","#46cdeb","#2780b5"};
            for(int i=0;i<3;++i){
                QPainterPath s;s.moveTo(98,B-4);
                for(double x=98;x<R-11;x+=2)s.lineTo(x,B-4+std::sin(x*.044+i)*5+i*4);
                s.lineTo(R-13,B+12);s.lineTo(99,B+12);path(s,col(water[i]),col(foam[i]),1.2);
            }
            for(int j=0;j<7;++j){const double x=R-27-j*9;poly({R-53,T+2,x-9,19+std::abs(j-3)*4.,x,16+std::abs(j-3)*4.},col("#ffb399"),col("#ffded2"),1);}
            oval(R-53,T,7,white,col("#ffb399"));
            for(int i=0;i<6;++i)oval(108+i*17,T-5-(i*13)%24,3+i%3*2,col("#70ffff33"),a,1);
            if(m.face){arc(51,Y,38,0,6.283,col("#65cada"),5);for(int i=0;i<4;++i)arc(51,Y,38,i*1.5708-.22,i*1.5708+.22,white,5);}
            av=col("#0a3b54");
        }else if(key=="minimal"){
            const double from=m.face?50:87;
            rect(from,T,R-from,B-T,3,grad(50,T,R,B,{rgba("#14171dfc"),rgba("#16181ddd")}));
            rect(100,T+17,2,B-T-34,1,col("#c7cace"));rect(R-46,T,46,3,0,white);rect(R-3,T,3,18,0,white);
            av=white;letter=QColor("#161328");edge=white;rad=28;
        }else if(key=="berry"){
            box(col("#fff1dd"),col("#d33463"),30,3);rect(93,T+6,R-99,B-T-12,24,{},col("#ec91a3"),1);
            p.save();rect(87,T-9,R-87,18,8,col("#f68daa"));p.setClipPath(last,Qt::IntersectClip);
            for(double x=88;x<R;x+=16)rect(x,T-10,8,21,0,col("#fff6e2aa"));
            rect(87,T-4,R-87,6,0,col("#cf295566"));p.restore();
            fruit(R-34,T);fruit(95,B-3);av=col("#ffd3da");edge=col("#e05071");
        }else if(key=="cyber"){
            poly({85,T+12,100,T,R+7,T,R+7,B-18,R-20,B+7,85,B+7},col("#fa2479"));
            poly({82,T+17,101,T,R,T,R,B-22,R-24,B,82,B},col("#10111e"),a,2);
            poly({117,T,137,T-16,223,T-16,241,T},a);text(QStringLiteral("SYS // 07"),144,T-3,QColor("#161328"),13);
            for(int i=0;i<8;++i)poly({R-99+i*10,T+7,R-93+i*10,T-6},{},a,5);
            for(int i=0;i<22;++i)rect(108+i*4,B-4,1+i%3,14,0,col("#32f2ff"));
            shape=6;av=col("#1b1b2c");
        }else if(key=="broadcast"){
            poly({77,T-4,R-4,T-4,R-20,T+38,77,T+38},grad(80,0,R,0,{rgba("#135bed"),rgba("#082586")}));
            poly({90,T+38,R+7,T+38,R-11,B,76,B},col("#09152cf7"));poly({77,B,R-11,B,R-15,B+6,76,B+6},a);
            for(int i=0;i<3;++i)poly({R-82+i*19,T+30,R-63+i*19,T-13},{},i==2?a:white,11);
            if(m.face)poly({21,Y-37,81,Y-37,81,Y+18,51,Y+45,21,Y+18},a);
            shape=4;rad=26;av=col("#1137a8");edge=white;letter=Qt::white;
        }
        if(m.face){
            if(shape>4){
                QPainterPath s;
                for(int i=0;i<shape;++i){const double t=i*6.283185/shape;const QPointF at(51+rad*std::cos(t),Y+rad*std::sin(t));i?s.lineTo(at):s.moveTo(at);}
                s.closeSubpath();path(s,av,edge,3);
            }else if(shape==4)rect(51-rad,Y-rad,rad*2,rad*2,key=="paper"?5:1,av,edge,2);
            else oval(51,Y,rad,av,edge,2);
            if(!m.avatar.isNull()){
                const auto outline=last;
                p.save();p.setClipPath(outline,Qt::IntersectClip);p.setRenderHint(QPainter::SmoothPixmapTransform);p.drawImage(QRectF(51-rad,Y-rad,rad*2,rad*2),m.avatar);p.restore();
                path(outline,{},edge,2);
            }else text(initial,51-width(initial,27)/2,Y+10,letter,27);
        }
        }
        if(part&2){
        text(name,X,ny,title.isValid()?title:accent,20);
        double at=X+nw+14;
        if(rw>0){
            QColor c("#e3e7ed");
            if(role=="VIP")c=QColor("#ff97ec");
            else if(role==QStringLiteral("МОДЕРАТОР"))c=QColor("#70ffe0");
            else if(role==QStringLiteral("СТРИМЕР"))c=QColor("#ff91ac");
            else if(role==QStringLiteral("ПОДПИСЧИК"))c=QColor("#c6c0ff");
            rect(at,ny-18,rw,23,monospace(key)?1:6,col("#221e35"),col(c),1);
            text(role,at+11,ny-2,c,13,true);at+=rw+10;
        }
        if(tw>0){auto c=title.isValid()?title:key=="manga"?QColor("#161328"):accent;if(!title.isValid())c.setAlpha(190);text(m.time,key=="manga"&&rw<=0?at+14:at,ny-1,c,13,true);}
        }
        if(!(part&4)){p.restore();return;}
        const auto start=p.transform().map(QPointF(X,T+37));
        p.resetTransform();p.translate(start);
        const QRectF area(0,0,(W-186)*k+2,body*k);p.setClipRect(area);doc.drawContents(&p,area);
        p.restore();
    }
};
}
