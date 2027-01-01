// Looks of alerts: every ready theme, the example of the task for ChatGPT, layouts, movement.
// usage: alert-theme starters.json guide.md [sheet.png]
#include <QtCore>
#include <QtGui>
#include <cmath>
#include <functional>
#include <memory>
#include "../native/ChatTheme.hpp"
#include "../native/AlertTheme.hpp"
using namespace StudioAlertTheme;
static int bad=0;
#define OK(x) do{if(!(x)){++bad;qWarning("FAIL %d: %s",__LINE__,#x);}}while(0)
static QByteArray load(const char *name){QFile f(name);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();}
static QRect ink(const QImage &pic){
    int l=pic.width(),t=pic.height(),r=-1,b=-1;
    for(int y=0;y<pic.height();++y){auto *line=reinterpret_cast<const QRgb *>(pic.constScanLine(y));for(int x=0;x<pic.width();++x)if(qAlpha(line[x])>40){l=qMin(l,x);r=qMax(r,x);t=qMin(t,y);b=qMax(b,y);}}
    return r<0?QRect():QRect(QPoint(l,t),QPoint(r,b));
}
int main(int argc,char **argv){
    QGuiApplication app(argc,argv);if(argc<3)return 2;
    const auto list=QJsonDocument::fromJson(load(argv[1])).array();OK(list.size()==16);
    const Words samples[]{{QStringLiteral("Донат"),QStringLiteral("Саша донатит 500 рублей! Классный стрим, удачи!"),{{0,4},{13,10}}},{QStringLiteral("Фоллов"),QStringLiteral("Боб!"),{{0,3}}},
        {QStringLiteral("Рейд"),QStringLiteral("Очень длинный текст 🙂 ").repeated(18),{{0,5},{390,90}}},{QStringLiteral("Награда"),QStringLiteral("Й").repeated(400),{}},{{},{},{}}};
    QElapsedTimer clock;qint64 worst=0;int drawn=0;Painter pen;QSet<QString> keys;
    QImage sheet(4*420,4*320,QImage::Format_ARGB32_Premultiplied);sheet.fill(QColor("#46566a"));QPainter s(&sheet);
    QImage pic(480,270,QImage::Format_ARGB32_Premultiplied);pic.fill(QColor("#7a5cff"));
    int cell=0;
    for(const auto v:list){
        auto raw=v.toObject();QStringList notes;auto t=build(raw,&notes);t->edition=-2-cell;keys<<raw["key"].toString();
        if(!notes.isEmpty()){++bad;qWarning()<<raw["title"]<<notes;}
        OK(build(t->json)->json==t->json);
        for(const auto &place:{"top","bottom","left","right","behind"})for(const auto size:{QSize(800,600),QSize(200,120),QSize(1920,300),QSize(300,1080)})for(const bool media:{false,true})for(const auto &m:samples){
            auto o=t->json;auto l=o["layout"].toObject();l["picture"]=place;o["layout"]=l;auto now=build(o);now->edition=t->edition;
            QRectF box;clock.restart();const auto card=pen.card(as(now),m,size,media,&box);worst=qMax(worst,clock.nsecsElapsed()/1000);++drawn;
            if(m.text.isEmpty()){OK(ink(card).isNull());continue;}
            const auto area=mediaArea(as(now),size,true);
            if(!QRectF(-1,-1,size.width()+2,size.height()+2).contains(box)||(media&&qstrcmp(place,"behind")&&area.intersected(box).height()>1&&area.intersected(box).width()>1)||ink(card).isNull()){++bad;qWarning()<<raw["title"]<<place<<size<<media<<m.text.left(8)<<box;}
        }
        QImage one(800,600,QImage::Format_ARGB32_Premultiplied);one.fill(Qt::transparent);
        {QPainter p(&one);const bool with=cell%2==0;Painter::stage(p,one.size(),pen.card(as(t),samples[0],one.size(),with),with?pic:QImage(),mediaArea(as(t),one.size(),true),{});}
        s.drawImage(QRect(10+cell%4*420,10+cell/4*320,400,300),one.scaled(400,300,Qt::KeepAspectRatio,Qt::SmoothTransformation));++cell;
    }
    s.end();if(argc>3)sheet.save(argv[3]);
    OK(keys.contains("clover")&&keys.contains("studio"));
    // The accent colours only names and sums
    {
        auto o=list.at(0).toObject();auto text=o["text"].toObject();text["accent"]="#ff0000";text["color"]="#00ff00";o["text"]=text;auto t=build(o);
        const auto count=[&](const Words &w){const auto c=pen.card(as(t),w,{800,600},false);int red=0,green=0;for(int y=0;y<c.height();++y)for(int x=0;x<c.width();++x){const auto p=c.pixelColor(x,y);red+=p.red()>200&&p.green()<60;green+=p.green()>200&&p.red()<60&&p.blue()<60;}return QPair<int,int>(red,green);};
        const auto a=count({{},"Саша и ещё",{{0,4}}}),b=count({{},"Саша и ещё",{}});OK(a.first>200&&a.second>200&&b.first==0&&b.second>200);
        OK(count({{},"Саша",{{2,900},{-5,3}}}).first>50);            // wrong places do no harm
    }
    // Movement starts out of sight, ends in place and never jumps.
    for(const auto &how:moves()){
        const auto from=pose(how,0),to=pose(how,1);OK(to.x==0&&to.y==0&&std::abs(to.scale-1)<1e-9&&to.alpha==1&&from.alpha==0);
        if(how!="none"){auto was=from;for(int i=1;i<=60;++i){const auto now=pose(how,i/60.);OK(std::abs(now.x-was.x)<.06&&std::abs(now.y-was.y)<.06&&std::abs(now.scale-was.scale)<.12&&now.alpha>=was.alpha);was=now;}}
    }
    // Files: the example of the task, the wrong kind, broken values
    const auto guide=load(argv[2]);const auto from=guide.indexOf("```json"),till=guide.indexOf("```",from+7);QString error;QStringList notes;
    auto t=StudioTheme::read(guide.mid(from,till-from),error,&notes,nullptr,kind());OK(t&&error.isEmpty()&&notes.isEmpty()&&t->decor.size()==3);if(!notes.isEmpty())qWarning()<<notes;
    OK(!StudioTheme::read(guide.mid(from,till-from),error)&&error.contains(QStringLiteral("тема алертов")));
    OK(!StudioTheme::read("{\"format\":\"kr4v3r-chat-theme\"}",error,nullptr,nullptr,kind())&&error.contains(QStringLiteral("тема чата")));
    notes.clear();auto odd=build({{"card",5},{"motion",QJsonObject{{"in","spin"},{"inTime",99}}},{"decor",QJsonArray{QJsonObject{{"type","star"},{"anchor","avatar"}}}},{"text",QJsonObject{{"color","#0a121a"}}}},&notes);
    OK(as(odd).in=="fade"&&as(odd).inTime==1500&&odd->decor.size()==1&&odd->decor[0].anchor=="top-right"&&as(odd).textBold&&as(odd).head&&notes.size()>=5);
    // Colours of the chat
    const QJsonObject chat{{"bubble",QJsonObject{{"fill",QJsonArray{"#112233"}},{"shape","speech"},{"border",QJsonValue()}}},{"name",QJsonObject{{"color","#abcdef"},{"font","Impact"}}},{"text",QJsonObject{{"color","#fefefe"},{"font","Arial"}}}};
    const auto mixed=build(recolour(list.at(3).toObject(),chat));OK(mixed->fill==QList<QColor>{QColor("#112233")}&&!mixed->border.isValid()&&as(mixed).accent==QColor("#abcdef")&&mixed->nameFont=="Impact"&&mixed->textFont=="Arial"&&mixed->shape==build(list.at(3).toObject())->shape);
    // The library keeps files of its own kind
    QTemporaryDir dir;library().open(dir.path());const auto id=library().save(t->json,{},error);OK(!id.isEmpty()&&library().find(id)->json==t->json);library().open(dir.path());OK(library().find(id)&&as(library().find(id)).in=="bounce");
    qInfo("alert themes: %d drawn, slowest %.1f ms, failures %d",drawn,worst/1000.,bad);return bad?1:0;
}
