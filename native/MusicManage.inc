// History, liked songs, bans and rules of KR4V3R Music, through the paired Studio key.
auto manageCard=[](QWidget *page,QString title){
    auto *stack=StudioMusic::card(qobject_cast<QVBoxLayout *>(page->layout()),page);
    stack->addWidget(StudioMusic::label(title,"MusicHead",page));return stack;
};
// Nexus: a separate channel switch and counters. The protection itself lives on the server;
// older Studio versions show the same switch among the rules.
auto *nexusPage=musicPages.at(5);
auto *nexusHead=manageCard(nexusPage,QStringLiteral("SoundGuard Nexus"));
auto *nexusBadge=StudioMusic::label(QStringLiteral("Нет данных"),"MusicBadge",nexusPage);
nexusHead->addWidget(nexusBadge,0,Qt::AlignLeft);
auto *nexusToggle=StudioMusic::button(QStringLiteral("Включить защиту"),"main",nexusPage);
nexusToggle->setObjectName("StudioNexusToggle");
nexusHead->addWidget(nexusToggle,0,Qt::AlignLeft);
nexusHead->addWidget(StudioMusic::label(QStringLiteral("Действует только на этот канал. Личные запреты сохраняются при отключении."),"MusicMuted",nexusPage,true));
auto *nexusAdvice=StudioMusic::label(QString(),"MusicValue",nexusPage,true);
nexusHead->addWidget(nexusAdvice);
auto *nexusStats=manageCard(nexusPage,QStringLiteral("Заказы на канале"));
auto *nexusTotal=StudioMusic::label(QStringLiteral("—"),"MusicTitle",nexusPage,true);
nexusStats->addWidget(nexusTotal);
auto *nexusBreakdown=StudioMusic::label(QString(),"MusicMuted",nexusPage,true);
nexusStats->addWidget(nexusBreakdown);
auto *nexusData=manageCard(nexusPage,QStringLiteral("Каталог"));
auto *nexusCatalog=StudioMusic::label(QString(),"MusicValue",nexusPage,true);
auto *nexusTime=StudioMusic::label(QString(),"MusicMuted",nexusPage,true);
nexusData->addWidget(nexusCatalog);
nexusData->addWidget(nexusTime);
nexusData->addWidget(StudioMusic::label(QStringLiteral("Проверка обновлений каждые 30 минут. У YouTube и VK проверяются ID и метаданные, у Яндекс Музыки также доступный текст."),"MusicMuted",nexusPage,true));
// Without data the page says what to do instead of showing empty counters.
auto showNexus=[=](const QJsonObject &info,const QString &advice=QString()){
    const bool ready=info.value("enabled").isBool(),on=info.value("enabled").toBool();
    for(auto *widget:QList<QWidget *>{nexusToggle,nexusStats->parentWidget(),nexusData->parentWidget()})widget->setVisible(ready);
    nexusAdvice->setVisible(!ready);nexusAdvice->setText(advice);
    StudioMusic::look(nexusToggle,"look",on?"plain":"main");
    nexusToggle->setProperty("activeNexus",on);
    nexusToggle->setText(on?QStringLiteral("Отключить защиту"):QStringLiteral("Включить защиту"));
    StudioMusic::look(nexusBadge,"quiet",!on);
    nexusBadge->setText(!ready?QStringLiteral("Нет данных"):on?QStringLiteral("Защита включена"):QStringLiteral("Защита отключена"));
    if(!ready)return;
    const auto blocked=info.value("blocked").toInteger(),review=info.value("review").toInteger();
    nexusTotal->setText(QStringLiteral("Отклонено: %1").arg(blocked+review));
    nexusBreakdown->setText(QStringLiteral("Запрещённые треки — %1   ·   Требуют проверки — %2").arg(blocked).arg(review));
    nexusCatalog->setText(QStringLiteral("Записей — %1   ·   Слов — %2   ·   Решений сети — %3").arg(info.value("keys").toInt()).arg(info.value("terms").toInt()).arg(info.value("approved").toInt()));
    const auto stamp=info.value("checked").toInteger();
    const auto date=stamp>0?QDateTime::fromMSecsSinceEpoch(stamp).toString("dd.MM.yyyy HH:mm"):QStringLiteral("пока не было");
    const auto source=info.value("source").toString();
    const auto origin=source=="github"?QStringLiteral("GitHub"):source=="cache"?QStringLiteral("Сохранённая копия"):QStringLiteral("Встроенная база");
    nexusTime->setText(origin+QStringLiteral(" · Последняя успешная проверка — ")+date+
        (info.value("error").toBool()?QStringLiteral("\nОбновление не удалось. Действует последняя рабочая база."):QString()));
};
const auto nexusConnect=QStringLiteral("Подключите сервер KR4V3R Music на вкладке «Настройки».");
showNexus({},nexusConnect);
connect(nexusToggle,&QPushButton::clicked,remoteMusic,[=](){
    const bool active=nexusToggle->property("activeNexus").toBool();
    if(active && QMessageBox::question(nexusPage,QStringLiteral("Антибан"),QStringLiteral("Отключить общую защиту этого канала?"),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
    submitMusic("configure",{{"settings",QJsonObject{{"nexusEnabled",!active}}}});
});
// End Nexus
auto *historyList=StudioMusic::list(musicPages.at(2));historyList->setObjectName("StudioMusicHistory");
manageCard(musicPages.at(2),QStringLiteral("Последние треки"))->addWidget(historyList);
auto *likedList=StudioMusic::list(likedCard);likedList->setObjectName("StudioMusicLiked");
{
    auto *stack=StudioMusic::card(likedBox,likedCard);stack->addWidget(StudioMusic::label(QStringLiteral("Понравившиеся"),"MusicValue",likedCard));stack->addWidget(likedList);
}
auto *banStack=manageCard(musicPages.at(3),QStringLiteral("Забанить"));
banStack->addWidget(StudioMusic::label(QStringLiteral("Забаненный зритель не может заказывать — баллы ему вернутся. Треки забаненных исполнителей и забаненные треки не играют ни в заказах, ни в фоне. Трек можно забанить кнопкой 🚫 в очереди, в плеере и в истории."),"MusicMuted",musicPages.at(3),true));
auto *banRow=new QHBoxLayout;banStack->addLayout(banRow);
auto *banType=new QComboBox(musicPages.at(3));
banType->addItem(QStringLiteral("Зритель (логин)"),"users");banType->addItem(QStringLiteral("Исполнитель"),"artists");
auto *banName=new QLineEdit(musicPages.at(3));banName->setMaxLength(100);banName->setPlaceholderText(QStringLiteral("Логин Twitch или имя исполнителя"));
auto *banAdd=StudioMusic::button(QStringLiteral("Забанить"),"main",musicPages.at(3));
banRow->addWidget(banType);banRow->addWidget(banName,1);banRow->addWidget(banAdd);
QHash<QString,QListWidget *> banLists;QHash<QString,QLabel *> banTitles;
const QList<QPair<QString,QString>> banKinds{{"users",QStringLiteral("Зрители")},{"artists",QStringLiteral("Исполнители")},{"tracks",QStringLiteral("Треки")}};
for(const auto &kind:banKinds){
    auto *stack=StudioMusic::card(qobject_cast<QVBoxLayout *>(musicPages.at(3)->layout()),musicPages.at(3));
    auto *title=StudioMusic::label(kind.second,"MusicHead",musicPages.at(3));stack->addWidget(title);
    auto *list=StudioMusic::list(musicPages.at(3));list->setObjectName("StudioMusicBans_"+kind.first);stack->addWidget(list);
    banLists.insert(kind.first,list);banTitles.insert(kind.first,title);
}
auto *wordStack=manageCard(musicPages.at(3),QStringLiteral("Запрещённые слова"));
auto *wordRow=new QHBoxLayout;wordStack->addLayout(wordRow);
auto *wordInput=new QLineEdit(musicPages.at(3));wordInput->setObjectName("MusicRule_blacklist");wordInput->setMaxLength(2000);wordInput->setPlaceholderText(QStringLiteral("слова через запятую"));
auto *wordSave=StudioMusic::button(QStringLiteral("Сохранить"),"main",musicPages.at(3));
wordRow->addWidget(wordInput,1);wordRow->addWidget(wordSave);
wordStack->addWidget(StudioMusic::label(QStringLiteral("Трек, в названии или исполнителе которого есть такое слово, зрители заказать не смогут."),"MusicMuted",musicPages.at(3),true));
auto saveWords=[=](){submitMusic("configure",{{"settings",QJsonObject{{"blacklist",wordInput->text().trimmed()}}}});};
connect(wordSave,&QPushButton::clicked,remoteMusic,saveWords);connect(wordInput,&QLineEdit::returnPressed,remoteMusic,saveWords);
auto banTyped=[=](){if(!banName->text().trimmed().isEmpty()){submitMusic("ban",{{"type",banType->currentData().toString()},{"query",banName->text().trimmed()}});banName->clear();}};
connect(banAdd,&QPushButton::clicked,remoteMusic,banTyped);connect(banName,&QLineEdit::returnPressed,remoteMusic,banTyped);
// Rules that belong to the background music sit next to the playlists.
QHash<QString,QCheckBox *> backgroundRules;
for(const auto &rule:{qMakePair(QStringLiteral("backgroundShuffle"),QStringLiteral("Перемешивать")),qMakePair(QStringLiteral("backgroundLikedFirst"),QStringLiteral("Сначала понравившиеся")),qMakePair(QStringLiteral("backgroundAuto"),QStringLiteral("Включать фон вместе со стримом"))}){
    auto *box=new QCheckBox(rule.second,playlistCard);box->setObjectName("MusicRule_"+rule.first);box->setEnabled(false);playlistStack->addWidget(box);backgroundRules.insert(rule.first,box);
    connect(box,&QCheckBox::clicked,remoteMusic,[submitMusic,key=rule.first](bool on){submitMusic("configure",{{"settings",QJsonObject{{key,on}}}});});
}
auto *startCard=manageCard(settingsPage,QStringLiteral("Стартовый трек"));
auto *startTitle=StudioMusic::label(QString(),"MusicMuted",settingsPage,true);startCard->addWidget(startTitle);
auto *startRow=new QHBoxLayout;startCard->addLayout(startRow);
auto *startLink=new QLineEdit(settingsPage);startLink->setMaxLength(500);startLink->setPlaceholderText(QStringLiteral("Ссылка на трек или название"));startRow->addWidget(startLink,1);
auto *startSave=StudioMusic::button(QStringLiteral("Сохранить трек"),"main",settingsPage);startRow->addWidget(startSave);
connect(startSave,&QPushButton::clicked,remoteMusic,[=](){if(!startLink->text().trimmed().isEmpty()){submitMusic("startSet",{{"query",startLink->text().trimmed()}});startLink->clear();}});
auto *startAuto=new QCheckBox(QStringLiteral("Включать в начале стрима"),settingsPage);
auto *startMore=new StudioMusic::Flow;startCard->addLayout(startMore);startMore->addWidget(startAuto);
auto *startPlay=StudioMusic::button(QStringLiteral("Сыграть сейчас"),"plain",settingsPage),*startClear=StudioMusic::button(QStringLiteral("Убрать"),"danger",settingsPage);
startMore->addWidget(startPlay);startMore->addWidget(startClear);
connect(startAuto,&QCheckBox::clicked,remoteMusic,[submitMusic](bool on){submitMusic("startAuto",{{"value",on}});});
connect(startPlay,&QPushButton::clicked,remoteMusic,[submitMusic](){submitMusic("startPlay");});
connect(startClear,&QPushButton::clicked,remoteMusic,[submitMusic](){submitMusic("startClear");});
auto *rulesCard=manageCard(settingsPage,QStringLiteral("Правила заказов"));
auto *rulesBody=new QWidget(settingsPage);auto *rulesForm=new QFormLayout(rulesBody);rulesCard->addWidget(rulesBody);
rulesForm->setContentsMargins(0,0,0,0);rulesForm->setVerticalSpacing(8);rulesForm->setHorizontalSpacing(20);
rulesForm->setRowWrapPolicy(QFormLayout::WrapLongRows);rulesForm->setFieldGrowthPolicy(QFormLayout::ExpandingFieldsGrow);
StudioLook::formCard(rulesBody,rulesForm);
// The server describes its own rules (details.fields), so a new one appears here without a new Studio.
// Servers that do not describe them get this list.
const auto builtInRules=[](){
    QJsonArray out;
    auto flag=[&](const char *key,QString label){out.append(QJsonObject{{"key",key},{"label",label},{"type","flag"}});};
    auto number=[&](const char *key,QString label,double most){out.append(QJsonObject{{"key",key},{"label",label},{"type","number"},{"min",0},{"max",most}});};
    auto text=[&](const char *key,QString label,int most){out.append(QJsonObject{{"key",key},{"label",label},{"type","text"},{"max",most}});};
    number("playerVolume",QStringLiteral("Громкость плеера, %"),100);
    text("rewardTitle",QStringLiteral("Награда заказа"),45);number("rewardCost",QStringLiteral("Цена заказа, баллов"),1000000);number("rewardCooldownSec",QStringLiteral("Пауза между заказами, с"),604800);
    number("maxPerUser",QStringLiteral("Треков на зрителя (0 — без лимита)"),50);number("maxQueue",QStringLiteral("Размер очереди"),500);number("maxDurationSec",QStringLiteral("Длина трека до, с (0 — любая)"),3600);
    number("minYoutubeViews",QStringLiteral("Просмотров на YouTube от"),2000000000);flag("allowSearch",QStringLiteral("Искать по названию"));text("searchSources",QStringLiteral("Порядок поиска: yandex, vk, youtube"),60);
    text("prefix",QStringLiteral("Префикс команд чата"),3);
    out.append(QJsonObject{{"key","chatRequests"},{"label",QStringLiteral("Заказ через !sr разрешён")},{"type","choice"},
        {"options",QJsonArray{QJsonArray{"mods",QStringLiteral("Модераторам")},QJsonArray{"followers",QStringLiteral("Фолловерам")}}}});
    number("chatCooldownSec",QStringLiteral("Пауза !sr на зрителя, с"),86400);number("chatMaxPerUser",QStringLiteral("Треков !sr на зрителя"),50);
    flag("skipRewardEnabled",QStringLiteral("Награда за пропуск трека"));text("skipRewardTitle",QStringLiteral("Название награды пропуска"),45);number("skipRewardCost",QStringLiteral("Цена пропуска"),1000000);
    number("skipRewardCooldownSec",QStringLiteral("Пауза между пропусками, с"),604800);flag("skipRewardBackground",QStringLiteral("Пропускать и фоновую музыку"));
    flag("youtubeVideo",QStringLiteral("Показывать клипы YouTube"));flag("youtubeVideoBackground",QStringLiteral("Клипы и для фона"));
    return out;
}();
auto ruleInputs=std::make_shared<QHash<QString,QWidget *>>();ruleInputs->insert("blacklist",wordInput);
auto buildRules=[=](const QJsonArray &fields){
    for(auto it=ruleInputs->begin();it!=ruleInputs->end();)it=it.key()=="blacklist"?std::next(it):ruleInputs->erase(it);
    while(rulesForm->rowCount()){
        const auto row=rulesForm->takeRow(0);
        for(auto *item:{row.labelItem,row.fieldItem})if(item){if(auto *old=item->widget()){old->hide();old->deleteLater();}delete item;}
    }
    static const QRegularExpression plainKey("^[A-Za-z][A-Za-z0-9]{1,39}$");
    QString group;
    for(int i=0;i<qMin(200,int(fields.size()));++i){
        const auto field=fields.at(i).toObject();
        const auto key=field.value("key").toString(),type=field.value("type").toString();
        // "place": the rule already has its own spot (background, bans). Unknown types wait for a newer Studio.
        if(!plainKey.match(key).hasMatch()||key=="nexusEnabled"||field.contains("place")||ruleInputs->contains(key)||backgroundRules.contains(key))continue;
        QWidget *input=nullptr;
        if(type=="flag")input=new QCheckBox(rulesBody);
        else if(type=="number"){
            auto limit=[&](const char *name,double other){return int(qBound(-2000000000.0,field.value(QLatin1String(name)).toDouble(other),2000000000.0));};
            auto *box=new QSpinBox(rulesBody);box->setRange(limit("min",0),limit("max",2000000000));box->setFixedWidth(150);input=box;
        }else if(type=="choice"){
            auto *box=new QComboBox(rulesBody);
            for(const auto entry:field.value("options").toArray()){const auto pair=entry.toArray();if(box->count()<50)box->addItem(pair.at(1).toString().left(80),pair.at(0).toString());}
            input=box;
        }else if(type=="text"&&field.value("long").toBool()){
            auto *box=new QPlainTextEdit(rulesBody);box->setFixedHeight(84);box->setTabChangesFocus(true);input=box;
        }else if(type=="text"){
            auto *box=new QLineEdit(rulesBody);box->setMaxLength(qBound(1,field.value("max").toInt(60),10000));input=box;
        }else continue;
        const auto title=field.value("group").toString().left(60);
        if(!title.isEmpty()&&title!=group){auto *head=StudioMusic::label(title,"MusicValue",rulesBody,true);head->setContentsMargins(0,group.isEmpty()?0:12,0,0);rulesForm->addRow(head);group=title;}
        input->setObjectName("MusicRule_"+key);input->setEnabled(false);
        auto *caption=new QLabel(field.value("label").toString(key).left(120),rulesBody);
        caption->setTextFormat(Qt::PlainText);caption->setWordWrap(true);caption->setBuddy(input);input->setAccessibleName(caption->text());
        rulesForm->addRow(caption,input);
        if(const auto hint=field.value("hint").toString().left(300);!hint.isEmpty())rulesForm->addRow(StudioMusic::label(hint,"MusicMuted",rulesBody,true));
        ruleInputs->insert(key,input);
    }
};
buildRules(builtInRules);
auto readRule=[](const QString &key,QWidget *input)->QJsonValue{
    if(auto *check=qobject_cast<QCheckBox *>(input))return check->isChecked();
    if(auto *spin=qobject_cast<QSpinBox *>(input))return spin->value();
    if(auto *combo=qobject_cast<QComboBox *>(input))return combo->currentData().toString();
    if(auto *area=qobject_cast<QPlainTextEdit *>(input))return area->toPlainText().trimmed();
    const auto text=qobject_cast<QLineEdit *>(input)->text().trimmed();
    if(key!="searchSources")return text;
    QStringList parts;for(const auto &part:text.toLower().split(','))if(!part.trimmed().isEmpty())parts<<part.trimmed();
    return parts.join(',');
};
auto showRule=[readRule](const QString &key,QWidget *input,const QJsonValue &value){
    if(auto *check=qobject_cast<QCheckBox *>(input))check->setChecked(value.toBool());
    else if(auto *spin=qobject_cast<QSpinBox *>(input))spin->setValue(int(qBound(-2000000000.0,value.toDouble(),2000000000.0)));
    else if(auto *combo=qobject_cast<QComboBox *>(input))combo->setCurrentIndex(combo->findData(value.toString()));
    else if(auto *area=qobject_cast<QPlainTextEdit *>(input))area->setPlainText(value.toString());
    else{
        QStringList parts;for(const auto part:value.toArray())parts<<part.toString();
        qobject_cast<QLineEdit *>(input)->setText(value.isArray()?parts.join(", "):value.toString());
    }
    input->setProperty("shown",readRule(key,input).toVariant());
};
auto *rulesFields=new QAction(settingsPage); // data: the last description received from the server
auto *rulesLoaded=new QAction(settingsPage); // data: the last values received from the server
auto *saveRules=StudioMusic::button(QStringLiteral("Сохранить правила"),"main",settingsPage);rulesCard->addWidget(saveRules);
connect(saveRules,&QPushButton::clicked,remoteMusic,[=](){
    const auto known=QJsonDocument::fromJson(rulesLoaded->data().toByteArray()).object();
    QJsonObject patch;
    // Only edited rules are sent: a second panel may have changed the rest.
    for(auto it=ruleInputs->cbegin();it!=ruleInputs->cend();++it){
        if(!known.contains(it.key()))continue;
        const auto value=readRule(it.key(),it.value());
        if(value.toVariant()!=it.value()->property("shown"))patch[it.key()]=value;
    }
    if(patch.isEmpty()){musicStatus->setText(QStringLiteral("Изменений нет"));musicStatus->show();return;}
    submitMusic("configure",{{"settings",patch}});
});
auto manageEnabled=[=](bool on){for(auto *widget:QList<QWidget *>{musicPages.at(2),musicPages.at(3),likedCard,rulesCard->parentWidget(),startCard->parentWidget()})widget->setEnabled(on);};
manageEnabled(false);
// Simple buttons the server offers; they are pressed by id and need nothing from Studio.
auto actionKeys=std::make_shared<QHash<QString,QPushButton *>>();
auto *actionShape=new QAction(settingsPage);
auto showActions=[=](const QJsonArray &offered){
    QJsonArray shape;
    for(const auto entry:offered){auto one=entry.toObject();one.remove("enabled");shape.append(one);}
    if(const auto packed=QJsonDocument(shape).toJson(QJsonDocument::Compact);actionShape->data().toByteArray()!=packed){
        actionShape->setData(packed);
        for(auto *old:*actionKeys){old->hide();moreKeys->removeWidget(old);old->deleteLater();}
        actionKeys->clear();
        for(const auto entry:offered){
            const auto one=entry.toObject();
            const auto id=one.value("id").toString().left(40),ask=one.value("confirm").toString().left(200);
            auto title=one.value("label").toString().left(60);
            if(id.isEmpty()||title.isEmpty()||id=="emergencyStop"||actionKeys->contains(id)||actionKeys->size()>=12)continue;
            auto *key=StudioMusic::button(QString(title).replace("&","&&"),"plain",playerPage);key->setObjectName("StudioMusicAction_"+id);
            moreKeys->addWidget(key);key->show();actionKeys->insert(id,key);
            connect(key,&QPushButton::clicked,remoteMusic,[=](){
                if(!ask.isEmpty()){
                    QMessageBox box(QMessageBox::Question,QStringLiteral("Музыка"),ask,QMessageBox::Yes|QMessageBox::No,remoteMusic);
                    box.setTextFormat(Qt::PlainText);box.setDefaultButton(QMessageBox::No);
                    if(box.exec()!=QMessageBox::Yes)return;
                }
                submitMusic("action",{{"id",id}});
            });
        }
    }
    for(const auto entry:offered)if(auto *key=actionKeys->value(entry.toObject().value("id").toString().left(40)))key->setEnabled(entry.toObject().value("enabled").toBool(true));
};
auto *musicDetails=new QAction(remoteMusic);
musicDetails->setObjectName("StudioMusicDetails");
connect(musicDetails,&QAction::triggered,remoteMusic,[=](){
    const auto state=QJsonDocument::fromJson(musicDetails->data().toByteArray()).object();
    if(state.contains("forget")){showNexus({},nexusConnect);return;}
    // A rejected action or a lost connection keeps the last known numbers, like the other tabs do.
    if(state.contains("error"))return;
    const auto nexusOld=QStringLiteral("На вашем музыкальном сервере ещё нет Антибана. Обновите сервер KR4V3R Music, и вкладка заработает сама.");
    if(state.value("api").toInt()<2){
        showNexus({},nexusOld);manageEnabled(false);showActions({});
        for(auto *box:backgroundRules)box->setEnabled(false);
        startTitle->setText(QStringLiteral("Музыкальный сервер не поддерживает управление из Studio. Обновите его."));return;
    }
    showActions(state.value("actions").toArray());
    const auto details=state.value("details").toObject();
    if(details.isEmpty())return;
    showNexus(details.value("nexus").toObject(),nexusOld);
    manageEnabled(true);
    auto rows=[musicViewer](const QJsonArray &source,const char *key){
        QList<StudioMusic::Row> out;
        for(const auto entry:source){const auto r=entry.toObject();out.append({r.value(QLatin1String(key)).toString(),r.contains("type")?r.value("type").toString():musicViewer(r),r.value("title").toString(),r.value("user").toString(),false,r.value("liked").toBool()});}
        return out;
    };
    const auto played=details.value("history").toArray();
    remoteMusic->setProperty("played",played);
    if(auto *link=StudioMusicLink::engine().data()){
        const auto sound=details.value("settings").toObject();
        if(sound.contains("soundDuckLevel")){const int level=qBound(0,sound.value("soundDuckLevel").toInt(30),100);if(level!=link->level){link->level=level;link->prefs->setValue("duck/level",level);}}
    }
    // An older server cannot like a song that has already been played.
    const bool hearts=!played.isEmpty()&&played.first().toObject().contains("liked");
    StudioMusic::fill(historyList,rows(played,"uid"),620,QStringLiteral("Пока ничего не играло"),[=](const StudioMusic::Row &row)->QList<StudioMusic::Key>{
        const auto uid=row.id;
        QList<StudioMusic::Key> keys{{QStringLiteral("⏭"),QStringLiteral("Играть следующим"),[=](){submitMusic("enqueueHistory",{{"item",uid},{"next",true}});}},
            {QStringLiteral("＋"),QStringLiteral("В конец очереди"),[=](){submitMusic("enqueueHistory",{{"item",uid}});}},
            {QStringLiteral("⭐"),QStringLiteral("Сделать стартовым"),[=](){submitMusic("startSet",{{"item",uid}});}}};
        if(hearts)keys.append({QStringLiteral("♥"),row.liked?QStringLiteral("Уже в понравившихся"):QStringLiteral("В понравившиеся"),[=](){submitMusic("likeHistory",{{"item",uid}});},"heart",row.liked});
        keys.append({QStringLiteral("⚑"),QStringLiteral("Отправить в HUNTER"),[=](){if(auto *open=remoteMusic->findChild<QAction *>("StudioMusicHunter")){open->setData(uid);open->trigger();}}});
        keys.append({QStringLiteral("🚫"),QStringLiteral("Забанить"),[openBan,row](){openBan(row.id,row.title,row.type);}});return keys;
    });
    StudioMusic::fill(likedList,rows(details.value("liked").toArray(),"key"),420,QStringLiteral("Нажмите «Нравится», и трек появится здесь"),[=](const StudioMusic::Row &row)->QList<StudioMusic::Key>{
        const auto key=row.id;
        return {{QStringLiteral("＋"),QStringLiteral("В очередь"),[=](){submitMusic("enqueueLiked",{{"key",key}});}},{QStringLiteral("⏭"),QStringLiteral("Играть следующим"),[=](){submitMusic("enqueueLiked",{{"key",key},{"next",true}});}},
            {QStringLiteral("✕"),QStringLiteral("Убрать из списка"),[=](){submitMusic("unlike",{{"key",key}});}}};
    });
    const auto banned=rows(details.value("bans").toArray(),"value");
    for(const auto &kind:banKinds){
        QList<StudioMusic::Row> part;
        for(const auto &row:banned)if(row.type==kind.first)part.append(row);
        banTitles.value(kind.first)->setText(part.isEmpty()?kind.second:QStringLiteral("%1   (%2)").arg(kind.second).arg(part.size()));
        StudioMusic::fill(banLists.value(kind.first),part,360,QStringLiteral("Пусто"),[=](const StudioMusic::Row &row)->QList<StudioMusic::Key>{
            const QJsonObject item{{"type",row.type},{"value",row.id}};
            return {{QStringLiteral("Разбанить"),QStringLiteral("Снять бан"),[=](){submitMusic("unban",item);}}};
        });
    }
    const auto start=details.value("startTrack").toObject();
    startTitle->setText(start.isEmpty()?QStringLiteral("Не выбран"):start.value("title").toString());
    startAuto->setEnabled(!start.isEmpty());startPlay->setEnabled(!start.isEmpty());startClear->setEnabled(!start.isEmpty());startAuto->setChecked(start.value("auto").toBool());
    const auto settings=details.value("settings").toObject();
    for(auto it=backgroundRules.cbegin();it!=backgroundRules.cend();++it){it.value()->setEnabled(settings.contains(it.key()));it.value()->setChecked(settings.value(it.key()).toBool());}
    const auto described=details.value("fields").toArray();
    const auto shape=QJsonDocument(described).toJson(QJsonDocument::Compact);
    const bool rebuilt=!described.isEmpty()?rulesFields->data().toByteArray()!=shape:!rulesFields->data().toByteArray().isEmpty();
    if(rebuilt){rulesFields->setData(described.isEmpty()?QByteArray():shape);buildRules(described.isEmpty()?builtInRules:described);}
    // A half-edited rule stays as typed unless the server has a new value for it.
    const auto before=QJsonDocument::fromJson(rulesLoaded->data().toByteArray()).object();
    if(!rebuilt&&before==settings)return;
    rulesLoaded->setData(QJsonDocument(settings).toJson(QJsonDocument::Compact));
    for(auto it=ruleInputs->cbegin();it!=ruleInputs->cend();++it){
        const auto value=settings.value(it.key());
        it.value()->setEnabled(!value.isUndefined());
        if((rebuilt&&it.key()!="blacklist")||!before.contains(it.key())||before.value(it.key())!=value)showRule(it.key(),it.value(),value);
    }
});
for(int i=1;i<musicPages.size();++i)qobject_cast<QVBoxLayout *>(musicPages.at(i)->layout())->addStretch(1);
