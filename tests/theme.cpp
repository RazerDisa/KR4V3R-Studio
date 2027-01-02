// Chat looks made by streamers: reading of files, limits, drawing. Without OBS.
#include <QtCore>
#include <QtGui>
#include "../native/ChatTheme.hpp"
static int bad=0,all=0;
#define OK(x) do{++all;if(!(x)){++bad;qWarning("FAIL %d: %s",__LINE__,#x);}}while(0)
using namespace StudioTheme;
static QByteArray load(const char *name){QFile f(name);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();}
static QImage shot(const Theme &t,const QString &text,double em=16,int wide=420,bool face=true){
    static Art art;QTextDocument doc;doc.setDocumentMargin(0);doc.setDefaultFont(textFont(*t,em));doc.setTextWidth(textRoom(*t,em,face,wide));
    QTextCursor c(&doc);QTextCharFormat f;f.setForeground(t->textColor);c.insertText(text,f);
    return art.draw(*t,{QStringLiteral("Зритель_123"),QStringLiteral("Модератор|#2ee59d"),"12:30",{},face},doc,qMin(5*em*1.4,doc.size().height()),em,wide);
}
static int edge(const QImage &p,int x){int n=0;for(int y=0;y<p.height();++y)n+=qAlpha(p.pixel(x,y))>90;return n;}
int main(int argc,char **argv){
    QGuiApplication app(argc,argv);
    if(argc<3){qWarning("theme-test <starters.json> <instruction.md>");return 2;}
    const auto starters=QJsonDocument::fromJson(load(argv[1])).array();OK(starters.size()==14);
    {
        const auto pub=tavernFor("88_khronos_88");
        OK(pub&&pub->id=="tavern"&&pub->decor.size()==10);
        OK(tavernFor("88_KHRONOS_88")==pub);
        OK(!tavernFor("")&&!tavernFor("live_el")&&!tavernFor("88_khronos_88x"));
        if(pub){
            OK(!shot(pub,"GG").isNull());
            QString why;
            auto copy=pub->json;copy["title"]="Other";
            OK(!StudioTheme::read(QJsonDocument(copy).toJson(),why)&&!why.isEmpty());
            OK(!tavernFor("another_channel"));
            // The file added before the theme became built-in.
            QTemporaryDir old;QFile f(old.path()+"/my-0123abcd.json");OK(f.open(QIODevice::WriteOnly));f.write(QJsonDocument(copy).toJson());f.close();
            Library lib;lib.open(old.path());
            OK(lib.names().isEmpty()&&lib.current("my-0123abcd")=="tavern"&&lib.current("my-00000000")=="my-00000000"&&lib.current("glass")=="glass");
            OK(lib.save(copy,{},why).isEmpty()&&QFile::exists(f.fileName()));
        }
    }
    int edition=0;
    for(const auto entry:starters){
        auto o=entry.toObject();o.remove("key");QStringList notes;
        auto t=build(o,&notes);t->edition=++edition;
        if(!notes.isEmpty()){++bad;qWarning()<<"starter"<<t->name<<notes;}
        OK(t->decor.size()==o["decor"].toArray().size());
        OK(build(t->json,&notes)->json==t->json&&notes.isEmpty());       // stored themes read back the same
        for(double em:{6.4,16.,28.})for(int wide:{200,420,900})for(bool face:{true,false}){
            const double real=qMin(em,wide/15.);const auto p=shot(t,QStringLiteral("Привет, это проверка длинного сообщения в чате с переносом на несколько строк"),real,wide,face);
            OK(!p.isNull()&&p.width()==wide&&p.height()>3*real&&p.height()<26*real);
            if(edge(p,0)>p.height()/3||edge(p,wide-1)>p.height()/3){++bad;qWarning()<<"cut off"<<t->name<<em<<wide<<face<<edge(p,0)<<edge(p,wide-1)<<p.height();}    // nothing is cut off at the sides
        }
    }
    // The example of the instruction is what bots will copy: it has to be perfect.
    const auto guide=load(argv[2]);const int from=guide.indexOf("```json")+7,till=guide.indexOf("```",from);
    OK(from>7&&till>from);
    QString error;QStringList notes;
    auto sample=read(guide.mid(from,till-from),error,&notes);
    OK(sample&&error.isEmpty());if(!notes.isEmpty()){++bad;qWarning()<<"example"<<notes;}
    OK(sample&&sample->decor.size()==3&&sample->name==QStringLiteral("Ночной неон"));
    for(const auto &word:decorTypes()+anchors()+QStringList{"rounded","rect","cut","hexagon","speech","none","outline","solid","inside","back","front","fit","full"})
        if(!guide.contains(("`"+word+"`").toUtf8())){++bad;qWarning()<<"not in the instruction:"<<word;}
    // An answer with words around, as bots send it
    const QByteArray plain=QJsonDocument(sample->json).toJson();
    OK(read("Вот тема:\n```json\n"+plain+"\n```\nМожно поменять цвет.",error)&&error.isEmpty());
    OK(read(QByteArray("\xEF\xBB\xBF")+plain,error));
    OK(!read("привет",error)&&error.contains(QStringLiteral("нет темы")));
    OK(!read("{\"format\":\"kr4v3r-chat-theme\",\n\"title\":}",error)&&error.contains(QStringLiteral("строка 2")));
    OK(!read("{\"a\":1}",error)&&error.contains("format"));
    OK(!read("{\"format\":\"kr4v3r-chat-theme\",\"version\":2}",error)&&error.contains(QStringLiteral("новой")));
    OK(!read(QByteArray(fileLimit+1,'{'),error));
    // Rubbish of every kind becomes defaults and notes, never a crash
    const QJsonArray junk{QJsonValue(),true,-1e300,1e300,0.5,"","#zzz","#ffffff",QString(5000,'x'),QJsonArray{},QJsonArray{1,2,3,4},QJsonArray{"#fff",7,QJsonObject{}},QJsonObject{{"x",1}}};
    QRandomGenerator dice(7);
    for(int i=0;i<4000;++i){
        auto o=sample->json;
        for(int n=0;n<4;++n){
            const auto keys=o.keys();const auto key=keys.at(int(dice.bounded(keys.size())));auto v=o[key];const auto put=junk.at(int(dice.bounded(junk.size())));
            if(v.isObject()&&dice.bounded(5)){auto in=v.toObject();const auto k=in.keys();if(k.isEmpty())continue;in[k.at(int(dice.bounded(k.size())))]=put;o[key]=in;}
            else if(v.isArray()&&dice.bounded(5)){auto list=v.toArray();if(list.isEmpty())continue;auto in=list.at(0).toObject();const auto k=in.keys();if(!k.isEmpty()){in[k.at(int(dice.bounded(k.size())))]=put;list[0]=in;}o[key]=list;}
            else o[key]=put;
        }
        QStringList said;auto t=build(o,&said);t->edition=++edition;
        if(i%8==0){const auto p=shot(t,"abc",16);OK(p.width()==420&&p.height()<16*30);}
        if(build(t->json)->json!=t->json&&++bad<20){const auto x=build(t->json)->json;for(const auto &k:x.keys())if(x[k]!=t->json[k])qWarning()<<"unstable"<<k<<t->json[k]<<x[k];}
    }
    // Paths
    QPainterPath p;
    OK(vectorPath("M0 0 L10 0 l0,10 h-10z",p)&&p.boundingRect()==QRectF(0,0,10,10));
    OK(vectorPath("m5-5c1 1 2 2 3 3s1 1 2 2q1 1 2 0t2 0V9H1Z",p));OK(vectorPath("M0,0A5 5 0 0 1 10 10",p));
    OK(!vectorPath("",p)&&!vectorPath("L1 1",p)&&!vectorPath("M1",p)&&!vectorPath("M0 0 L1",p)&&!vectorPath("M0 0 <script>",p)&&!vectorPath("M0 0 L1e999 0",p)&&!vectorPath("M"+QString("1 1 ").repeated(1400),p));
    // Pictures: shrunk, packed again, damaged and foreign ones are refused
    const auto png=[](int w,int h,const char *type="PNG"){QImage i(w,h,QImage::Format_ARGB32);i.fill(QColor(255,0,0,128));QByteArray b;QBuffer f(&b);f.open(QIODevice::WriteOnly);i.save(&f,type);return b;};
    const auto pic=picture(png(2000,1000));OK(pic.width()==512&&pic.height()==256);
    QString why;OK(picture(png(10,10,"BMP"),&why).isNull()&&!why.isEmpty());OK(picture(png(50,50).left(60)).isNull());OK(picture("<svg/>").isNull());OK(picture(png(7000,3)).isNull());
    auto o=sample->json;auto decor=o["decor"].toArray();
    decor.append(QJsonObject{{"type","image"},{"image","data:image/png;base64,"+QString::fromLatin1(png(40,40).toBase64())},{"width",2},{"height",2},{"anchor","top-left"}});o["decor"]=decor;
    notes.clear();auto pictured=build(o,&notes);OK(notes.isEmpty()&&pictured->decor.size()==4&&!pictured->decor.last().image.isNull());
    const auto lent=forBot(*pictured);OK(lent.contains("keep-3")&&lent.size()<6000);
    auto back=read(lent,error,&notes,pictured.get());OK(back&&back->json==pictured->json);
    OK(read(lent,error,&notes)->decor.size()==3&&!notes.isEmpty());                 // without the original the picture is skipped
    for(int i=0;i<30;++i)decor.append(decor.last());
    o["decor"]=decor;OK(build(o)->decor.size()<=decorLimit);
    notes.clear();o=sample->json;o["text"]=QJsonObject{{"color","#1a1038"}};build(o,&notes);OK(notes.join(' ').contains(QStringLiteral("сливается")));
    // Files of the user
    QTemporaryDir dir;Library lib;lib.open(dir.path()+"/themes");
    const auto id=lib.save(sample->json,{},error);OK(Library::own(id)&&lib.find(id)&&error.isEmpty());
    const auto first=lib.find(id);OK(lib.save(pictured->json,id,error)==id&&lib.find(id)!=first&&lib.find(id)->edition>first->edition&&first->decor.size()==3);
    {QFile f(dir.path()+"/themes/my-00000000.json");OK(f.open(QIODevice::WriteOnly));f.write("{broken");}
    Library again;again.open(dir.path()+"/themes");OK(again.names().size()==1&&again.find(id)->json==pictured->json);
    OK(!Library::own("../../x")&&!Library::own("glass")&&!lib.find("glass"));lib.remove("../themes/my-00000000");OK(QFile::exists(dir.path()+"/themes/my-00000000.json"));
    lib.remove(id);OK(!lib.find(id)&&!QFile::exists(dir.path()+"/themes/"+id+".json"));
    // Speed: a new message is drawn once
    QElapsedTimer clock;clock.start();for(int i=0;i<100;++i)shot(pictured,"Скорость");
    qInfo("one message: %.2f ms",clock.nsecsElapsed()/1e8);
    if(argc>3){
        QImage sheet(14*0+4*440,4*380,QImage::Format_ARGB32);sheet.fill(QColor("#3a4668"));QPainter p2(&sheet);int n=0;
        QJsonArray list=starters;list.append(sample->json);
        for(const auto entry:list){auto t=build(entry.toObject());t->edition=++edition;double y=(n/4)*380+10;
            for(const auto &text:{QStringLiteral("Привет!"),QStringLiteral("Можно длинное сообщение? Хочу проверить, как рамка переносит строки, когда текста много")}){const auto i=shot(t,text);p2.drawImage(QPointF((n%4)*440+10,y),i);y+=i.height();}++n;}
        p2.end();sheet.save(argv[3]);
    }
    qInfo("%d checks, %d failed",all,bad);return bad?1:0;
}
