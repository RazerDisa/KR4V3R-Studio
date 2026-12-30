// Voices, effects, filters and chat commands of the speech queue without OBS, Windows or network.
#include <QtCore>
#include <cmath>
#include <functional>
#include <memory>
#include "../native/ChatBot.hpp"
#include "../native/Voices.hpp"
#include "../native/Mp3.hpp"
static int bad=0,line=0;
#define OK(x) do{++line;if(!(x)){++bad;qWarning("FAIL %d: %s",__LINE__,#x);}}while(0)
using namespace StudioVoices;
static double loud(const QByteArray &pcm,double from,double to){
    double sum=0;int n=0;const auto *p=reinterpret_cast<const qint16 *>(pcm.constData());
    for(auto i=qsizetype(from*24000);i<qsizetype(to*24000)&&i<pcm.size()/2;++i,++n)sum+=double(p[i])*p[i];
    return n?std::sqrt(sum/n):0;
}
static QByteArray tone(double hz,double seconds){
    QByteArray out;for(int i=0;i<int(seconds*24000);++i){const auto v=qint16(12000*std::sin(2*M_PI*hz*i/24000));out.append(reinterpret_cast<const char *>(&v),2);}
    return out;
}
int main(int argc,char **argv){
    QCoreApplication app(argc,argv);
    // Cases recorded from the Node implementation of Stream Panel.
    QFile input(argv[1]);OK(input.open(QIODevice::ReadOnly));
    const auto cases=QJsonDocument::fromJson(input.readAll()).object();
    for(const auto v:cases["clean"].toArray()){
        const auto c=v.toObject();
        const QJsonObject s{{"removeLinks",true},{"maxRepeatChars",3},{"maxRepeatWords",3},{"messageLimit",c["max"]},{"bannedWords","плохоеслово, ежик"},{"bannedWordsAction",c["action"]}};
        const auto got=cleaned(c["text"].toString(),s,c["bits"].toInt(),nullptr);
        ++line;if(got!=c["out"].toString()){++bad;qWarning()<<"clean"<<c<<got;}
    }
    for(const auto v:cases["lang"].toArray()){
        QJsonArray got;for(const auto &s:segments(v.toObject()["text"].toString()))got.append(QJsonObject{{"lang",s.lang},{"text",s.text}});
        ++line;if(got!=v.toObject()["out"].toArray()){++bad;qWarning()<<"lang"<<v<<got;}
    }
    for(const auto v:cases["plan"].toArray()){
        QJsonArray got,want;
        for(const auto p:plan("Привет чат, hello world 5",v.toObject()["voice"].toObject(),true,{}))got.append(QJsonArray{p.toObject()["voice"],p.toObject()["text"]});
        for(const auto p:v.toObject()["out"].toArray())want.append(QJsonArray{p.toObject()["voice"],p.toObject()["text"]});
        ++line;if(got!=want){++bad;qWarning()<<"plan"<<want<<got;}
    }
    const auto own=defaults(),theirs=cases["defaults"].toArray();
    OK(own.size()==theirs.size());
    for(int i=0;i<own.size();++i)for(const auto key:{"id","aliases","engine","voice","rate","pitch","effect"})if(own[i].toObject()[QLatin1String(key)]!=theirs[i].toObject()[QLatin1String(key)]){++bad;qWarning()<<"voice"<<theirs[i];}
    // Sound.
    QFile sound(argv[2]);OK(sound.open(QIODevice::ReadOnly));
    const auto file=sound.readAll(),decoded=mp3(file);
    OK(decoded.size()/2>23000&&decoded.size()/2<27000&&loud(decoded,0.3,0.7)>1000);
    OK(mp3(file+file).size()>decoded.size()*19/10);          // parts are glued as files
    OK(mp3("garbage garbage").isEmpty()&&mp3({}).isEmpty());
    const auto voice=tone(1000,0.5);
    for(const auto &e:effects().mid(1)){
        const auto out=applyEffect(voice,QLatin1String(e.key));
        const auto level=loud(out,0.1,0.45);
        OK(out!=voice&&level>300&&level<32000);
        if(level<=300)qWarning()<<e.key<<level;
    }
    OK(applyEffect(voice,"none")==voice&&applyEffect({},"echo").isEmpty());
    const auto echo=applyEffect(voice,"echo"),cave=applyEffect(voice,"cave");
    OK(echo.size()>voice.size()&&loud(echo,0.55,0.75)>1000&&loud(echo,1.9,2.1)<400);
    OK(loud(cave,0.6,0.9)>300&&loud(cave,2.8,3.0)<loud(cave,0.6,0.9)/5);
    OK(loud(applyEffect(tone(100,0.5),"phone"),0.1,0.4)<loud(applyEffect(voice,"phone"),0.1,0.4)/3);
    OK(loud(applyEffect(tone(6000,0.5),"underwater"),0.1,0.4)<300);
    {
        QByteArray w;QDataStream o(&w,QIODevice::WriteOnly);o.setByteOrder(QDataStream::LittleEndian);
        const auto pcm=tone(500,0.5);
        o.writeRawData("RIFF",4);o<<quint32(36+pcm.size());o.writeRawData("WAVEfmt ",8);o<<quint32(16)<<quint16(1)<<quint16(1)<<quint32(12000)<<quint32(24000)<<quint16(2)<<quint16(16);o.writeRawData("data",4);o<<quint32(pcm.size());
        OK(wave(w+pcm).size()==pcm.size()*2&&wave("RIFF").isEmpty()&&loud(wave(w+pcm),0.1,0.9)>7000);
    }
    OK(loud(scaled(voice,50),0.1,0.4)<loud(voice,0.1,0.4)*0.51);
    // Commands and the queue.
    struct Said {QString text,voice,user;int delay;};
    QList<Said> said;QStringList replies,asked,controls;bool full=false;
    QJsonObject cfg{{"enabled",true},{"prefix","!!!"},{"voiceCommand","!голос"},{"voicesCommand","!голоса"},{"modCommand","!tts"},{"defaultVoice","Irina"},{"viewerVoice",true},{"inlineVoice",true},{"effects",true},{"replyInChat",true},{"accessLevel","everyone"},
        {"userCooldown",30},{"globalCooldown",0},{"modsBypassCooldown",true},{"minBits",0},{"paidBypass",true},{"rewardName","Озвучка"},{"excludedUsers","spam, @other"},{"messageLimit",300},{"delaySeconds",4},{"detectLanguage",true}},shared{{"alerts",QJsonObject{}}};
    int stored=0;
    Desk d;d.settings=&cfg;d.file=&shared;d.store=[&]{++stored;return true;};d.full=[&]{return full;};d.local=[]{return QStringList{"Irina","Ксения"};};
    d.say=[&](QString text,QString voice,QString,QString user,int delay){said<<Said{text,voice,user,delay};};d.reply=[&](QString t){replies<<t;};d.askFollow=[&](QString l){asked<<l;};
    d.control=[&](QString op,QString v){controls<<op+":"+v;return QString("ok");};
    auto msg=[](QString text,QString user="ann",QJsonObject more={}){QJsonObject m{{"chat",text},{"user",user},{"name",user}};for(auto it=more.begin();it!=more.end();++it)m[it.key()]=it.value();return m;};
    qint64 now=1000000000;
    d.chat(msg("привет"),now);OK(said.isEmpty());
    d.chat(msg("!!! привет"),now);OK(said.size()==1&&said[0].text=="привет"&&said[0].voice=="Irina"&&said[0].delay==4);
    d.chat(msg("!!! ещё"),now+1000);OK(said.size()==1);                     // pause for the viewer
    d.chat(msg("!!! ещё","mod",{{"mod",true}}),now);d.chat(msg("!!! ещё","mod",{{"mod",true}}),now);OK(said.size()==3);
    d.chat(msg("!!! x","spam"),now);d.chat(msg("!!! x","other"),now);OK(said.size()==3);
    d.chat(msg("!голос Дима+эхо"),now);OK(d.voiceFor("ann")=="дмитрий+эхо"&&replies.last().contains("дмитрий+эхо")&&stored>0);
    OK(shared["userVoices"].toObject()["ann"]=="дмитрий+эхо"&&shared.contains("alerts"));
    d.chat(msg("!голос нетакого"),now);OK(d.voiceFor("ann")=="дмитрий+эхо");
    d.chat(msg("!голос ксения"),now);OK(d.voiceFor("ann")=="Ксения");
    d.chat(msg("!голос сброс"),now);OK(d.voiceFor("ann")=="Irina");
    d.chat(msg("!голос рандом"),now);OK(shared["userVoices"].toObject().contains("ann"));
    d.chat(msg("!!! [бурундук] быстро","kate"),now);OK(said.last().voice=="бурундук"&&said.last().text=="быстро");
    d.chat(msg("!!! [неголос] текст","leo"),now);OK(said.last().text=="[неголос] текст"&&said.last().voice=="Irina");
    d.chat(msg("!tts voice @Kate демон","mod",{{"mod",true}}),now);OK(d.locked("kate")&&d.voiceFor("kate")=="демон");
    d.chat(msg("!голос ксения","kate"),now);OK(d.voiceFor("kate")=="демон");
    d.chat(msg("!!! [бурундук] ещё","kate"),now+60000);OK(said.last().voice=="демон"&&said.last().text=="ещё");
    d.chat(msg("!tts unlock kate","mod",{{"mod",true}}),now);OK(!d.locked("kate")&&d.voiceFor("kate")=="демон");
    d.chat(msg("!tts громкость 50","mod",{{"mod",true}}),now);d.chat(msg("!tts skip","ann"),now);OK(controls==QStringList{"vol:50"});
    d.chat(msg("!голоса"),now);OK(replies.last().contains("эхо"));
    now+=120000;
    {   // access
        cfg["accessLevel"]="followers";cfg["followMinutes"]=10;const auto n=said.size();
        d.chat(msg("!!! я тут","fan"),now);OK(asked==QStringList{"fan"}&&said.size()==n);
        d.followed("fan",now-3600000,now);OK(said.size()==n+1&&said.last().text=="я тут");
        d.chat(msg("!!! снова","fan"),now+40000);OK(said.size()==n+2&&asked.size()==1);
        d.chat(msg("!!! я","new"),now);d.followed("new",now-60000,now);OK(said.size()==n+2);
        d.chat(msg("!!! я","none"),now);d.followed("none",0,now);d.chat(msg("!!! я","none"),now+1000);OK(said.size()==n+2&&asked.size()==3);
        now+=60000;d.chat(msg("!!! я","sub",{{"sub",true}}),now);OK(said.size()==n+3);
        cfg["accessLevel"]="mods";cfg["minBits"]=100;
        d.chat(msg("Cheer100 спасибо","rich",{{"bits",100}}),now);OK(said.last().text=="спасибо"&&said.last().delay==0);
        d.chat(msg("Cheer5 нет","poor",{{"bits",5}}),now);OK(said.last().text=="спасибо");
        d.reward({{"redemption","озвучка"},{"login","rw"},{"by","RW"},{"input","текст"}},now);OK(said.last().text=="текст"&&said.last().user=="rw");
        full=true;const auto k=said.size();d.chat(msg("!!! x","mod",{{"mod",true}}),now);OK(said.size()==k);
        d.reward({{"redemption","Другая"},{"login","rw"},{"input","текст"}},now);OK(said.size()==k);full=false;
    }
    // Requests to the speech process.
    shared["azureKey"]="secret";cfg["rate"]=10;
    auto job=d.request(d.find("бурундук"),"привет hello",{});
    OK(job["engine"]=="edge"&&job["rate"].toInt()==45&&job["pitch"].toInt()==50&&job["parts"].toArray().size()==2&&job["key"]=="secret"&&job["fallback"]=="auto");
    OK(d.request(d.find("Ксения"),"x",{}).isEmpty()&&d.request(d.find("робот"),"x",{}).isEmpty()&&!d.find("").ok()&&!d.find("дмитрий+чушь").ok());
    cfg["effects"]=false;OK(!d.find("дмитрий+эхо").ok()&&d.find("дмитрий+эхо",true).ok());
    // Editing.
    OK(!d.edit("voiceSave",{{"id","Дмитрий"},{"voice","x"},{"engine","edge"}}).isEmpty());
    OK(d.edit("voiceSave",{{"id","Мой Голос"},{"voice","ru_RU-irina-medium"},{"engine","piper"},{"aliases","a, Б"},{"enabled",true},{"effect","radio"}}).isEmpty()&&d.editing=="мойголос"&&d.find("б").name=="мойголос");
    OK(d.request(d.find("б"),"привет hello",{"en_US-amy-medium"})["parts"].toArray()[1].toObject()["voice"]=="en_US-amy-medium");
    const auto count=d.voices().size();d.edit("voiceDelete",{});OK(d.voices().size()==count-1&&!d.find("б").ok());
    d.edit("voicePick",{{"pick","демон"}});d.edit("voiceDelete",{});d.edit("voicesRestore",{});OK(d.find("демон").ok());
    d.edit("saveOnline",{{"azureKey",""},{"azureRegion","WestEurope"},{"edgeFallback","none"}});OK(shared["azureKey"]=="secret"&&shared["azureRegion"]=="westeurope");
    const auto text=QString::fromUtf8(QJsonDocument(d.cards({"Mic"},{},false)).toJson());OK(!text.contains("secret\"") || !text.contains("\"value\": \"secret\""));
    d.edit("forgetAzure",{});OK(shared["azureKey"]=="");
    qWarning("%d checks, %d failed",line,bad);
    return bad!=0;
}
