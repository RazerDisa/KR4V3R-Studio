// The list "game - Twitch category". Shares data/auto-category.json with Stream Panel.
namespace StudioCategory {
static const QStringList &programs(){                                    // captured programs that are not games
    static const QStringList list=QString("kr4v3r-studio.exe|obs64.exe|obs32.exe|obs.exe|explorer.exe|chrome.exe|msedge.exe|firefox.exe|opera.exe|browser.exe|yandex.exe|discord.exe|telegram.exe|skype.exe|zoom.exe|teams.exe|ms-teams.exe|slack.exe|steam.exe|steamwebhelper.exe|"
        "epicgameslauncher.exe|battle.net.exe|galaxyclient.exe|eadesktop.exe|ubisoftconnect.exe|upc.exe|spotify.exe|vlc.exe|mpc-hc64.exe|potplayermini64.exe|notepad.exe|notepad++.exe|code.exe|winword.exe|excel.exe|powerpnt.exe|acrobat.exe|stream panel.exe|electron.exe|applicationframehost.exe|"
        "vtube studio.exe|vtubestudio.exe|vseeface.exe|warudo.exe|vnyan.exe|veadotube mini.exe|veadotube-mini.exe|veadotube.exe|animaze.exe|prprlive.exe|vtuber maker.exe|vtubermaker.exe|luppet.exe|facerig.exe|3tene.exe|vmagicmirror.exe|webcam motion capture.exe|kalidoface.exe|mocopi.exe|"
        "tracking world.exe|pngtuber plus.exe|pngtuberplus.exe|reface.exe|live2dviewerex.exe|nizima live.exe|nizimalive.exe|vroid studio.exe|virtualmotioncapture.exe|shoost.exe").split('|');
    return list;
}
static QRegularExpression rx(const QString &pattern){return QRegularExpression(pattern,QRegularExpression::CaseInsensitiveOption|QRegularExpression::UseUnicodePropertiesOption);}
static QString norm(const QString &text){static const auto other=rx("[^\\p{L}\\p{N}]+");return text.toLower().remove(other);}
static QString query(const QString &exe,const QString &title){
    static const QList<QRegularExpression> tails{rx("\\s*\\((?=[^)]*(64-?bit|32-?bit|d3d|dx\\s?\\d|sm\\d|vulkan|opengl|shipping|development|debug))[^)]*\\)"),rx("\\s+(launcher|лаунчер|client|клиент)\\s*$"),
        rx("\\s*[-–—|]\\s*(steam|epic games|directx ?\\d+|dx\\d+|vulkan|opengl|64-?bit|x64|shipping|launcher).*$"),rx("\\s+v?\\d+(\\.\\d+)+.*$"),rx("\\s+(by|от)\\s+\\S.*$"),rx("\\s*\\((c|©)\\).*$"),rx("[™®©]")};
    static const auto useless=rx("^(untitled|window|game)$"),build=rx("[-_]?(win64|win32|shipping|x64|x86|dx1[12]|vulkan)$"),joins=rx("[_-]+"),file=rx("\\.exe$");
    auto text=title;for(const auto &tail:tails)text.remove(tail);
    text=text.trimmed();
    if(text.size()<2||useless.match(text).hasMatch()){
        text=exe;text.remove(file);
        for(QString before;before!=text;){before=text;text.remove(build);}
        text.replace(joins," ");
    }
    const auto known=norm(text);
    return known=="calabiyau"||known==QStringLiteral("卡拉彼丘")?QStringLiteral("Strinova"):text;
}
static QJsonObject pick(const QString &asked,const QJsonArray &rows,const QStringList &also){
    QStringList names;for(const auto &name:QStringList{asked}+also)if(!norm(name).isEmpty())names<<norm(name);
    for(const auto row:rows)if(names.contains(norm(row.toObject().value("name").toString())))return row.toObject();
    if(rows.size()==1)return rows.first().toObject();
    QJsonObject best;qsizetype length=3;
    for(const auto row:rows){
        const auto name=norm(row.toObject().value("name").toString());
        if(name.size()>length)for(const auto &n:names)if(n.startsWith(name)){best=row.toObject();length=name.size();break;}
    }
    return best;
}
class Games {
    QString path,askedExe,askedTitle,second;
    QJsonArray first;
    qint64 retry=0;
    bool save(){QDir().mkpath(QFileInfo(path).path());QSaveFile out(path);return out.open(QIODevice::WriteOnly)&&out.write(QJsonDocument(data).toJson())>=0&&out.commit();}
    void ask(const QString &text){call("findCategory",{{"query",text},{"tag","game:"+text}});}
public:
    QJsonObject data,pending;                                              // pending: exe, title
    QJsonArray found;
    QString searched;
    std::function<void(QString,QJsonObject)> call;
    std::function<void(QString)> notice;
    explicit Games(const QString &file):path(file){QFile in(file);if(in.open(QIODevice::ReadOnly))data=QJsonDocument::fromJson(in.readAll()).object();}
    QJsonObject games() const {return data.value("mappings").toObject();}
    // Category without a game in the picture. An empty id keeps the current one.
    QJsonObject desktop() const {const auto v=data.value("settings").toObject().value("desktop");return v.isUndefined()?QJsonObject{{"id","509658"},{"name","Just Chatting"}}:v.toObject();}
    bool set(const QString &exe,const QString &title,const QJsonObject &category,bool automatic=false){
        const QJsonValue value=category.value("id").toString().isEmpty()?QJsonValue():QJsonValue(QJsonObject{{"id",category.value("id")},{"name",category.value("name")}});
        if(exe=="#desktop"){auto s=data.value("settings").toObject();s["desktop"]=value;data["settings"]=s;data["v"]=2;return save();}
        auto all=games();
        if(!exe.endsWith(".exe")||(all.size()>=300&&!all.contains(exe)))return false;
        QJsonObject row{{"exe",exe},{"title",title.isEmpty()?all.value(exe).toObject().value("title").toString():title.left(200)},{"category",value}};
        if(automatic)row["auto"]=true;
        all[exe]=row;data["mappings"]=all;data["v"]=2;
        if(pending.value("exe")==exe)pending={};
        return save();
    }
    void remove(const QString &exe){auto all=games();all.remove(exe);data["mappings"]=all;save();}
    // 1: category is known, 0: still unknown, -1: leave the current category for this game.
    int decide(const QString &exe,const QString &title,QJsonObject &category,qint64 now){
        const auto all=games();
        if(all.contains(exe)){category=all.value(exe).toObject().value("category").toObject();return category.value("id").toString().isEmpty()?-1:1;}
        if(pending.value("exe")==exe||(askedExe==exe&&now<retry))return 0;
        askedExe=exe;askedTitle=title;retry=now+60000;first={};
        second=query(exe,{});ask(query(exe,title));
        return 0;
    }
    bool receive(const QJsonObject &m){
        const auto tag=m.value("tag").toString();
        if(m.value("done")!="findCategory")return m.value("failed")=="findCategory"&&tag.startsWith("game:");
        const auto rows=m.value("rows").toArray();
        if(tag=="search"){found=rows;return true;}
        if(askedExe.isEmpty()||!tag.startsWith("game:"))return true;
        const auto text=tag.mid(5);
        auto best=pick(text,rows,{askedTitle,query(askedExe,{})});
        if(best.isEmpty()&&!second.isEmpty()&&norm(second)!=norm(text)){first=rows;const auto next=second;second.clear();ask(next);return true;}
        const auto exe=askedExe;askedExe.clear();
        if(!best.isEmpty()){set(exe,askedTitle,best,true);return true;}
        pending={{"exe",exe},{"title",askedTitle}};found=first.isEmpty()?rows:first;searched=text;
        if(notice)notice(QStringLiteral("Новая игра «%1» • выберите категорию в разделе «Автокатегория»").arg(askedTitle.isEmpty()?exe:askedTitle));
        return true;
    }
    QJsonArray cards(const QStringList &scenes){
        using namespace StudioCards;
        QList<QPair<QString,QString>> targets,options{{"",QStringLiteral("Не менять категорию")}};
        if(!pending.isEmpty())targets.append({pending.value("exe").toString(),QStringLiteral("Новая: ")+pending.value("title").toString(pending.value("exe").toString())});
        targets.append({"#desktop",QStringLiteral("Нет игры в кадре   ·   ")+(desktop().value("id").toString().isEmpty()?QStringLiteral("не менять"):desktop().value("name").toString())});
        const auto all=games();
        for(auto it=all.begin();it!=all.end();++it){
            const auto game=it.value().toObject(),chosen=game.value("category").toObject();
            targets.append({it.key(),(game.value("title").toString().isEmpty()?it.key():game.value("title").toString())+"   ·   "+(chosen.isEmpty()?QStringLiteral("не менять"):chosen.value("name").toString())});
        }
        for(const auto &scene:scenes)if(!scene.contains(';'))targets.append({"scene:"+scene,QStringLiteral("Сцена   ·   ")+scene});
        for(const auto row:found)options.append({row.toObject().value("id").toString(),row.toObject().value("name").toString()});
        auto look=card(pending.isEmpty()?QStringLiteral("Найти категорию"):QStringLiteral("Новая игра   ·   ")+pending.value("title").toString(),{field("query",QStringLiteral("Название на Twitch"),searched)},{action("search",QStringLiteral("Найти"))});
        look["text"]=QStringLiteral("Обычно Studio находит категорию сама. Если похожих несколько, найдите нужную и назначьте её ниже.");
        return {look,card(QStringLiteral("Игра → категория"),{choice("target",QStringLiteral("Для чего"),targets.first().first,targets),field("exe",QStringLiteral("Или программа, например game.exe"),""),choice("categoryId",QStringLiteral("Категория"),found.isEmpty()?QString():found.first().toObject().value("id"),options)},
            {action("assignCategory",QStringLiteral("Назначить")),action("forgetGame",QStringLiteral("Убрать из списка"))})};
    }
};
}
