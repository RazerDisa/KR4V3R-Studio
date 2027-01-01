// Alerts for follows, subscriptions, gifts, raids, cheers and channel point rewards.
// Settings live in the file of Stream Panel, so both programs show the same alerts.
namespace StudioAlerts {
struct Cue {QString kind,title,text,media,sound;int volume=80,duration=8;bool speak=true;int serial=0;
    QString theme;QList<QPair<int,int>> strong;};      // the look and the places of names and sums in the text
// Names and sums are put between two marks, so that a theme can give them a colour of their own.
static const QChar strongFrom(0xE000),strongTill(0xE001);
static QString plural(int n,const QString &one,const QString &few,const QString &many){
    const int a=std::abs(n)%100,b=a%10;
    return QString::number(n)+" "+(a>10&&a<20?many:b==1?one:b>=2&&b<=4?few:many);
}
static QString tierName(const QString &tier){
    return tier=="2"?QStringLiteral("второго уровня"):tier=="3"?QStringLiteral("третьего уровня"):tier=="Prime"?tier:QStringLiteral("первого уровня");
}
static QString fill(const QString &text,const QHash<QString,QString> &vars){
    static const QRegularExpression mark("\\{(\\w+)\\}");
    QString result;qsizetype at=0;
    for(auto it=mark.globalMatch(text);it.hasNext();){
        const auto m=it.next();
        static const QSet<QString> strong{"user","recipient","reward","sum","sumText","countText","monthsText","viewersText","bitsText"};
        auto value=vars.value(m.captured(1),m.captured());value.remove(strongFrom).remove(strongTill);
        if(strong.contains(m.captured(1))&&!value.trimmed().isEmpty())value=strongFrom+value.trimmed()+strongTill;
        result+=text.mid(at,m.capturedStart()-at)+value;at=m.capturedEnd();
    }
    return (result+text.mid(at)).simplified();
}
// 100 RUB: "100 рублей" for the voice, "100 ₽" for the screen
static QString money(double sum,const QString &currency,bool words){
    const double cents=std::round(sum*100)/100;
    const bool whole=cents==std::floor(cents);
    const auto number=whole?QString::number(cents,'f',0):QString::number(cents,'f',2).replace('.',',');
    static const QHash<QString,QStringList> names{{"RUB",{QStringLiteral("₽"),QStringLiteral("рубль"),QStringLiteral("рубля"),QStringLiteral("рублей")}},
        {"USD",{"$",QStringLiteral("доллар"),QStringLiteral("доллара"),QStringLiteral("долларов")}},{"EUR",{"€",QStringLiteral("евро"),QStringLiteral("евро"),QStringLiteral("евро")}},
        {"UAH",{"₴",QStringLiteral("гривна"),QStringLiteral("гривны"),QStringLiteral("гривен")}},{"KZT",{"₸",QStringLiteral("тенге"),QStringLiteral("тенге"),QStringLiteral("тенге")}},
        {"BYN",{"Br",QStringLiteral("белорусский рубль"),QStringLiteral("белорусских рубля"),QStringLiteral("белорусских рублей")}}};
    const auto name=names.value(currency.toUpper());
    if(name.isEmpty())return number+" "+currency;
    if(!words)return number+" "+name.at(0);
    return whole&&cents<1e9?plural(int(cents),name.at(1),name.at(2),name.at(3)):number+" "+name.at(2);
}
struct Kind {const char *key;QString title,vars,text;bool on;};
static const QList<Kind> &kinds(){
    static const QList<Kind> list{
        {"follow",QStringLiteral("Фоллов"),"{user}",QStringLiteral("{user} теперь фолловер! Спасибо!"),false},
        {"sub",QStringLiteral("Подписка"),"{user} {tierName} {tier}",QStringLiteral("{user} оформил подписку {tierName}! Спасибо!"),true},
        {"resub",QStringLiteral("Продление подписки"),"{user} {monthsText} {months} {streak} {tierName} {message}",QStringLiteral("{user} подписан уже {monthsText}! Подписка {tierName}. {message}"),true},
        {"subgift",QStringLiteral("Подарочная подписка"),"{user} {recipient} {tierName}",QStringLiteral("{user} дарит подписку {tierName} зрителю {recipient}!"),true},
        {"submysterygift",QStringLiteral("Пачка подарков"),"{user} {countText} {count} {tierName}",QStringLiteral("{user} дарит {countText} {tierName} чату! Вот это щедрость!"),true},
        {"raid",QStringLiteral("Рейд"),"{user} {viewersText} {viewers}",QStringLiteral("Рейд с канала {user}! К нам пришли {viewersText}! Добро пожаловать!"),true},
        {"cheer",QStringLiteral("Битсы"),"{user} {bitsText} {amount} {message}",QStringLiteral("{user} отправляет {bitsText}! {message}"),true},
        {"donation",QStringLiteral("Донат"),"{user} {sumText} {sum} {service} {message}",QStringLiteral("{user} донатит {sumText}! {message}"),false}};
    return list;
}
static QString titleOf(const QString &kind){
    for(const auto &k:kinds())if(kind==QLatin1String(k.key))return k.title;
    return QStringLiteral("Награда");
}
class Alerts {
    QString path;
    QJsonObject file;
    QSet<QString> followed;
    QString giftedTo;qint64 giftedAt=0;
    QJsonObject waitingGift;qint64 giftDue=0;
    static QJsonObject fallback(const Kind &k){
        QJsonObject c{{"enabled",k.on},{"text",k.text},{"speak",true},{"media",""},{"sound",""},{"volume",80},{"duration",8},{"theme",""}};
        const QString key=k.key;
        if(key=="resub"||key=="cheer"||key=="donation")c["readMessage"]=true;
        if(key=="donation"){c["minSum"]=0;c["speakSum"]=0;c["bigSum"]=0;c["bigMedia"]="";c["bigSound"]="";c["bigTheme"]="";}
        if(key=="cheer")c["minBits"]=1;
        if(key=="raid"){c["minViewers"]=1;c["bigViewers"]=0;c["bigMedia"]="";c["bigSound"]="";c["bigTheme"]="";}
        return c;
    }
    static QJsonObject rewardDefault(){return {{"enabled",true},{"text",QStringLiteral("{user} активирует «{reward}»! {input}")},{"speak",true},{"media",""},{"sound",""},{"volume",80},{"duration",6},{"theme",""},{"readInput",true}};}
    static QJsonObject over(QJsonObject base,const QJsonObject &saved){
        for(auto it=saved.begin();it!=saved.end();++it)
            if(!base.contains(it.key())||base.value(it.key()).type()==it.value().type())base[it.key()]=QJsonValue(it.value());
        return base;
    }
    bool store(){
        QSaveFile out(path);
        return QDir().mkpath(QFileInfo(path).absolutePath())&&out.open(QIODevice::WriteOnly)&&out.write(QJsonDocument(file).toJson())>0&&out.commit();
    }
    // Names from Stream Panel are files of its media folder, Studio also keeps full paths.
    QString locate(const QString &name) const {
        if(name.isEmpty())return {};
        return QFileInfo(name).isAbsolute()?name:QFileInfo(path).absolutePath()+"/media/"+QFileInfo(name).fileName();
    }
    QString words(QString text) const {
        text.replace(QRegularExpression(QStringLiteral("(?i)(?:https?://|www[.])\\S+")),QStringLiteral("ссылка"));
        for(const auto &word:blocked)
            if(!word.trimmed().isEmpty()&&text.contains(word.trimmed(),Qt::CaseInsensitive))return {};
        return text.simplified().left(200);
    }
    QString common() const {const auto all=file.value("studioAlertTheme").toString();return all.isEmpty()?QStringLiteral("classic"):all;}
    Cue cue(const QString &kind,const QJsonObject &conf,const QString &title,const QString &text) const {
        Cue c;
        c.kind=kind;c.title=title;
        for(const auto ch:text){
            if(ch==strongFrom)c.strong.append({int(c.text.size()),0});
            else if(ch==strongTill){if(!c.strong.isEmpty())c.strong.last().second=int(c.text.size())-c.strong.last().first;}
            else if(c.text.size()<400)c.text+=ch;
        }
        c.theme=conf.value("theme").toString();
        // A look that was removed, or is not for this channel, gives way to the common one.
        const auto all=looks?looks():QList<QPair<QString,QString>>();
        const auto known=[&](const QString &key){return !looks||std::any_of(all.begin(),all.end(),[&](const auto &one){return one.first==key;});};
        if(c.theme.isEmpty()||!known(c.theme))c.theme=common();
        if(!known(c.theme))c.theme="classic";
        c.media=locate(conf.value("media").toString());c.sound=locate(conf.value("sound").toString());
        c.volume=qBound(0,conf.value("volume").toInt(80),100);c.duration=qBound(1,conf.value("duration").toInt(8),60);c.speak=conf.value("speak").toBool(true);
        return c;
    }
public:
    QJsonObject &shared(){return file;}   // the same file holds the voices
    bool keep(){return store();}
    QStringList blocked,ignored;           // phrases and logins from the speech settings
    QJsonArray twitchRewards;
    std::function<void(Cue)> show;
    std::function<QList<QPair<QString,QString>>()> looks;   // key and name of every theme, the first is the plain one
    QString look() const {return common();}
    bool wear(const QString &id){const auto before=file;file["studioAlertTheme"]=id;if(store())return true;file=before;return false;}
    std::function<void()> askRewards;      // refresh the list of rewards from Twitch
    explicit Alerts(QString target):path(std::move(target)){
        QFile input(path);
        if(input.open(QIODevice::ReadOnly))file=QJsonDocument::fromJson(input.readAll()).object();
    }
    QJsonObject conf(const QString &kind) const {
        for(const auto &k:kinds())if(kind==QLatin1String(k.key))return over(fallback(k),file.value("alerts").toObject().value(kind).toObject());
        return {};
    }
    QJsonArray rewards() const {return file.value("rewards").toArray();}
    bool option(const QString &key,bool def=true) const {return file.value(key).toBool(def);}
    QString voice() const {return file.value("studioAlertVoice").toString();}
    bool together() const {return file.value("alertSpeakMode").toString()=="together";}
    void raise(const QString &kind,const QJsonObject &m,bool test=false){
        auto c=conf(kind);
        const int viewers=m.value("viewers").toInt(),amount=qMax(1,m.value("amount").toInt(1)),months=qMax(1,m.value("months").toInt());
        const auto login=m.value("login").toString();
        const double rub=m.value("rub").toDouble();
        if(!test){
            if(!c.value("enabled").toBool())return;
            if(kind=="raid"&&viewers<c.value("minViewers").toInt())return;
            if(kind=="cheer"&&amount<c.value("minBits").toInt(1))return;
            if(kind=="donation"&&rub<c.value("minSum").toInt())return;
            if(kind=="follow"){
                if(ignored.contains(login,Qt::CaseInsensitive)||followed.contains(login))return;
                followed.insert(login);
            }
        }
        if(kind=="donation"&&rub<c.value("speakSum").toInt())c["speak"]=false;
        if((kind=="raid"&&c.value("bigViewers").toInt()>0&&viewers>=c.value("bigViewers").toInt())||(kind=="donation"&&c.value("bigSum").toInt()>0&&rub>=c.value("bigSum").toInt())){
            if(!c.value("bigMedia").toString().isEmpty())c["media"]=c.value("bigMedia");
            if(!c.value("bigSound").toString().isEmpty())c["sound"]=c.value("bigSound");
            if(!c.value("bigTheme").toString().isEmpty())c["theme"]=c.value("bigTheme");
        }
        QString message;
        if(c.value("readMessage").toBool()&&!ignored.contains(login,Qt::CaseInsensitive)){
            message=m.value("message").toString();
            if(kind=="cheer")message.replace(QRegularExpression("(^|\\s)[A-Za-z]+[0-9]+(?=\\s|$)")," ");
            if(kind=="donation")message.replace(QRegularExpression("https?://static\\.donationalerts\\.\\S+")," ");   // a recorded voice
            message=words(message);
        }
        const auto by=m.value("by").toString(),tier=m.value("tier").toString("1"),to=m.value("recipient").toString();
        show(cue(kind,c,titleOf(kind),fill(c.value("text").toString(),{{"user",by.isEmpty()?QStringLiteral("Аноним"):by},{"tier",tier},{"tierName",tierName(tier)},
            {"months",QString::number(months)},{"monthsText",plural(months,QStringLiteral("месяц"),QStringLiteral("месяца"),QStringLiteral("месяцев"))},
            {"streak",QString::number(m.value("streak").toInt()?m.value("streak").toInt():months)},{"recipient",to.isEmpty()?QStringLiteral("чата"):to},
            {"count",QString::number(amount)},{"countText",plural(amount,QStringLiteral("подписку"),QStringLiteral("подписки"),QStringLiteral("подписок"))},
            {"amount",QString::number(amount)},{"bitsText",plural(amount,QStringLiteral("битс"),QStringLiteral("битса"),QStringLiteral("битс"))},
            {"viewers",QString::number(viewers)},{"viewersText",plural(viewers,QStringLiteral("зритель"),QStringLiteral("зрителя"),QStringLiteral("зрителей"))},{"message",message},
            {"sum",money(m.value("sum").toDouble(),m.value("currency").toString("RUB"),false)},{"sumText",money(m.value("sum").toDouble(),m.value("currency").toString("RUB"),true)},{"service",m.value("service").toString()}})));
    }
    void redeem(const QJsonObject &m,const QJsonObject &only={}){
        QJsonObject c=only;
        const auto title=m.value("redemption").toString(),id=m.value("rewardId").toString();
        for(int pass=0;pass<2&&c.isEmpty();++pass)for(const auto value:rewards()){
            const auto row=over(rewardDefault(),value.toObject());
            const auto own=row.value("rewardId").toString();
            if(row.value("enabled").toBool()&&(pass==0?!own.isEmpty()&&own==id:own.isEmpty()&&!row.value("title").toString().compare(title,Qt::CaseInsensitive))){c=row;break;}
        }
        if(c.isEmpty())return;
        c=over(rewardDefault(),c);
        const auto input=c.value("readInput").toBool()&&!ignored.contains(m.value("login").toString(),Qt::CaseInsensitive)?words(m.value("input").toString()):QString();
        show(cue("reward",c,title,fill(c.value("text").toString(),{{"user",m.value("by").toString()},{"reward",title},{"input",input},{"cost",QString::number(m.value("cost").toInt())}})));
    }
    // Twitch sends the gift and its recipient as two separate events in any order.
    void event(const QJsonObject &m,qint64 now){
        if(m.contains("reaction")||m.contains("redemption")){redeem(m.contains("reaction")?m.value("reaction").toObject():m);return;}
        if(m.contains("giftTo")){giftedTo=m.value("giftTo").toString();giftedAt=now;pulse(now);return;}
        if(m.contains("raid")){raise("raid",m);return;}
        const auto kind=m.value("kind").toString();
        if(kind!="gift"){if(!conf(kind).isEmpty())raise(kind,m);return;}
        if(m.value("amount").toInt()>1){raise("submysterygift",m);return;}
        if(!waitingGift.isEmpty())raise("subgift",waitingGift);
        waitingGift=m;giftDue=now+2000;pulse(now);
    }
    void pulse(qint64 now){
        if(waitingGift.isEmpty())return;
        const bool known=!giftedTo.isEmpty()&&now-giftedAt<=2000;
        if(!known&&now<giftDue)return;
        auto gift=waitingGift;waitingGift={};
        if(known)gift["recipient"]=giftedTo;
        giftedTo.clear();
        raise("subgift",gift);
    }
    QJsonObject section(const QString &op,const QString &id,const QJsonObject &f,const QStringList &voices,const QString &status){
        using namespace StudioCards;
        QString notice=status;
        const auto before=file;
        auto list=rewards();
        int index=-1;
        for(int i=0;i<list.size();++i)if(id.startsWith("r:")&&list.at(i).toObject().value("id").toString()==id.mid(2))index=i;
        auto copy=[&f](QJsonObject row){
            for(auto it=f.begin();it!=f.end();++it)if(it.key()!="viewersTest")row[it.key()]=QJsonValue(it.value());
            return row;
        };
        if(op=="save"&&(id=="common"||id=="look")){
            for(const auto key:{"alertChime","alertsFirst","alertSpeakMode","studioAlertVoice","studioAlertTheme"})if(f.contains(QLatin1String(key)))file[QLatin1String(key)]=f.value(QLatin1String(key));
        }else if(op=="rewardAdd"){
            const auto title=f.value("title").toString().trimmed().left(100),own=f.value("rewardId").toString();
            QJsonObject row=rewardDefault();
            row["id"]=QUuid::createUuid().toString(QUuid::WithoutBraces);
            row["title"]=title;row["rewardId"]=own;
            for(const auto value:twitchRewards)if(!own.isEmpty()&&value.toObject().value("id")==own)row["title"]=value.toObject().value("title");
            if(row.value("title").toString().isEmpty())return failure(QStringLiteral("Введите название награды или выберите её из списка"));
            list.append(row);file["rewards"]=list;
        }else if(op=="save"&&index>=0){
            if(f.value("title").toString().trimmed().isEmpty())return failure(QStringLiteral("Введите название награды"));
            list.replace(index,copy(list.at(index).toObject()));file["rewards"]=list;
        }else if(op=="delete"&&index>=0){list.removeAt(index);file["rewards"]=list;}
        else if(op=="save"){
            auto all=file.value("alerts").toObject();
            if(conf(id).isEmpty())return failure(QStringLiteral("Уведомление не найдено"));
            all[id]=copy(conf(id));file["alerts"]=all;
        }else if(op=="load"&&askRewards){askRewards();notice=QStringLiteral("Загружаю награды с Twitch…");}
        if(file!=before&&!store()){file=before;return failure(QStringLiteral("Не удалось сохранить уведомления"));}
        if(op=="test"||op=="testBig"){
            if(id=="look"){
                // The chosen look is shown before it is saved.
                auto one=cue("donation",{{"theme",f.value("studioAlertTheme").toString(common())},{"speak",false},{"volume",60}},titleOf("donation"),
                    fill(QStringLiteral("{user} донатит {sumText}! {message}"),{{"user",QStringLiteral("Зритель")},{"sumText",money(500,"RUB",true)},{"message",QStringLiteral("Классный стрим, удачи!")}}));
                show(one);
            }else if(index>=0){
                const auto row=list.at(index).toObject();
                redeem({{"redemption",row.value("title")},{"by",QStringLiteral("Зритель")},{"input",QStringLiteral("Текст зрителя")},{"cost",100}},row);
            }else if(!conf(id).isEmpty()){
                const auto c=conf(id);
                const int viewers=op=="testBig"?c.value("bigViewers").toInt():qMax(42,c.value("minViewers").toInt());
                const int rub=op=="testBig"?c.value("bigSum").toInt():qMax(100,qMax(c.value("minSum").toInt(),c.value("speakSum").toInt()));
                raise(id,{{"by",QStringLiteral("Зритель")},{"sum",rub},{"rub",rub},{"service","DonationAlerts"},{"amount",id=="cheer"?qMax(500,c.value("minBits").toInt()):5},{"months",7},{"streak",3},{"viewers",viewers},{"recipient",QStringLiteral("Друг")},{"message",QStringLiteral("Привет, стример!")}},true);
            }
            notice=QStringLiteral("Проверка отправлена на стрим");
        }
        auto media=[](QString key,QString label,QJsonValue value){auto row=field(key,label,value);row["file"]="media";return row;};
        auto sound=[](QString key,QString label,QJsonValue value){auto row=field(key,label,value);row["file"]="audio";return row;};
        auto themes=looks?looks():QList<QPair<QString,QString>>{{"classic",QStringLiteral("Обычный")}};
        const auto known_=[&](const QString &key,const QString &def){for(const auto &one:themes)if(one.first==key)return key;return def;};
        auto wears=[&](const char *key,const QString &label,const QString &same,const QJsonValue &now){
            auto all=themes;all.prepend({QString(),same});return choice(key,label,known_(now.toString(),{}),all);
        };
        auto usual=[&](const QJsonObject &c,const QString &vars){
            return QJsonArray{field("enabled",QStringLiteral("Включено"),c.value("enabled")),field("text",QStringLiteral("Текст • ")+vars,c.value("text")),
                media("media",QStringLiteral("Видео или картинка"),c.value("media")),sound("sound",QStringLiteral("Звук"),c.value("sound")),
                number("volume",QStringLiteral("Громкость, %"),c.value("volume"),0,100),number("duration",QStringLiteral("Показ, с"),c.value("duration"),1,60),
                field("speak",QStringLiteral("Озвучивать текст"),c.value("speak")),
                wears("theme",QStringLiteral("Оформление"),QStringLiteral("Как у всех"),c.value("theme"))};
        };
        QList<QPair<QString,QString>> speakers{{"",QStringLiteral("Как в озвучке чата")}};
        for(const auto &name:voices)speakers.append({name,name});
        auto general=card(QStringLiteral("Показ уведомлений"),{choice("studioAlertVoice",QStringLiteral("Голос"),voice(),speakers),
            choice("alertSpeakMode",QStringLiteral("Озвучка текста"),together()?"together":"after",{{"after",QStringLiteral("После видео и звука")},{"together",QStringLiteral("Одновременно")}}),
            field("alertsFirst",QStringLiteral("Раньше сообщений чата"),option("alertsFirst")),field("alertChime",QStringLiteral("Фанфара, если нет звука и видео"),option("alertChime"))},
            {action("save",QStringLiteral("Сохранить"))},"common");
        general["link"]="http://127.0.0.1:3000/player";
        auto look_=card(QStringLiteral("Оформление алертов"),{choice("studioAlertTheme",QStringLiteral("Тема"),known_(common(),QStringLiteral("classic")),themes)},
            {action("save",QStringLiteral("Сохранить")),action("test",QStringLiteral("Проверить")),action("themes",QStringLiteral("Своя тема…"))},"look");
        QJsonArray cards{general,look_};
        const auto save=action("save",QStringLiteral("Сохранить")),test=action("test",QStringLiteral("Проверить"));
        for(const auto &k:kinds()){
            const QString key=k.key;
            const auto c=conf(key);
            auto rows=usual(c,k.vars);
            QJsonArray buttons{save,test};
            if(c.contains("readMessage"))rows.append(field("readMessage",QStringLiteral("Читать сообщение зрителя"),c.value("readMessage")));
            if(key=="cheer")rows.append(number("minBits",QStringLiteral("Объявлять от, битс"),c.value("minBits"),1,1000000));
            if(key=="donation"){
                rows.append(number("minSum",QStringLiteral("Показывать от, ₽"),c.value("minSum"),0,10000000));
                rows.append(number("speakSum",QStringLiteral("Озвучивать от, ₽"),c.value("speakSum"),0,10000000));
                rows.append(number("bigSum",QStringLiteral("Большой донат от, ₽ (0 — нет)"),c.value("bigSum"),0,10000000));
                rows.append(media("bigMedia",QStringLiteral("Видео большого доната"),c.value("bigMedia")));
                rows.append(sound("bigSound",QStringLiteral("Звук большого доната"),c.value("bigSound")));
                rows.append(wears("bigTheme",QStringLiteral("Оформление большого доната"),QStringLiteral("Как у обычного"),c.value("bigTheme")));
                if(c.value("bigSum").toInt()>0)buttons.append(action("testBig",QStringLiteral("Проверить большой")));
            }
            if(key=="raid"){
                rows.append(number("minViewers",QStringLiteral("Объявлять от, зрителей"),c.value("minViewers"),0,1000000));
                rows.append(number("bigViewers",QStringLiteral("Большой рейд от (0 — нет)"),c.value("bigViewers"),0,1000000));
                rows.append(media("bigMedia",QStringLiteral("Видео большого рейда"),c.value("bigMedia")));
                rows.append(sound("bigSound",QStringLiteral("Звук большого рейда"),c.value("bigSound")));
                rows.append(wears("bigTheme",QStringLiteral("Оформление большого рейда"),QStringLiteral("Как у обычного"),c.value("bigTheme")));
                if(c.value("bigViewers").toInt()>0)buttons.append(action("testBig",QStringLiteral("Проверить большой")));
            }
            cards.append(card(k.title+(c.value("enabled").toBool()?QString():QStringLiteral("   ·   выключено")),rows,buttons,key));
        }
        for(const auto value:list){
            const auto row=over(rewardDefault(),value.toObject());
            auto rows=usual(row,"{user} {reward} {input} {cost}");
            rows.prepend(field("title",QStringLiteral("Название награды на Twitch"),row.value("title")));
            rows.append(field("readInput",QStringLiteral("Читать текст зрителя"),row.value("readInput")));
            cards.append(card(QStringLiteral("Награда   ·   ")+row.value("title").toString(),rows,{save,test,action("delete",QStringLiteral("Удалить"))},"r:"+row.value("id").toString()));
        }
        QList<QPair<QString,QString>> known{{"",QStringLiteral("По названию ниже")}};
        for(const auto value:twitchRewards)known.append({value.toObject().value("id").toString(),value.toObject().value("title").toString()});
        cards.append(card(QStringLiteral("Реакция на награду за баллы"),{choice("rewardId",QStringLiteral("Награда с Twitch"),"",known),field("title",QStringLiteral("Или название"),"")},
            {action("rewardAdd",QStringLiteral("Добавить")),action("load",QStringLiteral("Загрузить награды"))}));
        return {{"cards",cards},{"notice",notice}};
    }
};
}
