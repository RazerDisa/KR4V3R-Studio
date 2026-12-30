// History, liked songs, bans and rules of KR4V3R Music, through the paired Studio key.
auto manageCard=[](QWidget *page,QString title){
    auto *stack=StudioMusic::card(qobject_cast<QVBoxLayout *>(page->layout()),page);
    stack->addWidget(StudioMusic::label(title,"MusicHead",page));return stack;
};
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
auto *startMore=new QHBoxLayout;startCard->addLayout(startMore);startMore->addWidget(startAuto);startMore->addStretch();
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
struct MusicRule {QString key,label;int max;};
const QList<MusicRule> musicRules{
    {"playerVolume",QStringLiteral("Громкость плеера, %"),100},
    {"rewardTitle",QStringLiteral("Награда заказа"),-1},{"rewardCost",QStringLiteral("Цена заказа, баллов"),1000000},{"rewardCooldownSec",QStringLiteral("Пауза между заказами, с"),604800},
    {"maxPerUser",QStringLiteral("Треков на зрителя (0 — без лимита)"),50},{"maxQueue",QStringLiteral("Размер очереди"),500},{"maxDurationSec",QStringLiteral("Длина трека до, с (0 — любая)"),3600},
    {"minYoutubeViews",QStringLiteral("Просмотров на YouTube от"),2000000000},{"allowSearch",QStringLiteral("Искать по названию"),0},{"searchSources",QStringLiteral("Порядок поиска: yandex, vk, youtube"),-1},
    {"prefix",QStringLiteral("Префикс команд чата"),-1},
    {"chatRequests",QStringLiteral("Заказ через !sr разрешён"),-2},{"chatCooldownSec",QStringLiteral("Пауза !sr на зрителя, с"),86400},{"chatMaxPerUser",QStringLiteral("Треков !sr на зрителя"),50},
    {"skipRewardEnabled",QStringLiteral("Награда за пропуск трека"),0},{"skipRewardTitle",QStringLiteral("Название награды пропуска"),-1},{"skipRewardCost",QStringLiteral("Цена пропуска"),1000000},
    {"skipRewardCooldownSec",QStringLiteral("Пауза между пропусками, с"),604800},{"skipRewardBackground",QStringLiteral("Пропускать и фоновую музыку"),0},
    {"youtubeVideo",QStringLiteral("Показывать клипы YouTube"),0},{"youtubeVideoBackground",QStringLiteral("Клипы и для фона"),0}};
QHash<QString,QWidget *> ruleInputs{{"blacklist",wordInput}};
for(const auto &rule:musicRules){
    QWidget *input=nullptr;
    if(rule.max==0)input=new QCheckBox(rulesBody);
    else if(rule.max>0){auto *box=new QSpinBox(rulesBody);box->setRange(0,rule.max);box->setFixedWidth(150);input=box;}
    else if(rule.max==-2){auto *box=new QComboBox(rulesBody);box->addItem(QStringLiteral("Модераторам"),"mods");box->addItem(QStringLiteral("Фолловерам"),"followers");input=box;}
    else{auto *box=new QLineEdit(rulesBody);box->setMaxLength(rule.key=="prefix"?3:60);input=box;}
    input->setObjectName("MusicRule_"+rule.key);
    rulesForm->addRow(rule.label,input);
    if(auto *caption=qobject_cast<QLabel *>(rulesForm->labelForField(input)))caption->setWordWrap(true);
    ruleInputs.insert(rule.key,input);
}
auto *rulesLoaded=new QAction(settingsPage); // data: the last values received from the server
auto *saveRules=StudioMusic::button(QStringLiteral("Сохранить правила"),"main",settingsPage);rulesCard->addWidget(saveRules);
connect(saveRules,&QPushButton::clicked,remoteMusic,[=](){
    const auto known=QJsonDocument::fromJson(rulesLoaded->data().toByteArray()).object();
    QJsonObject patch;
    for(auto it=ruleInputs.cbegin();it!=ruleInputs.cend();++it){
        if(!known.contains(it.key()))continue;
        QJsonValue value;
        if(auto *check=qobject_cast<QCheckBox *>(it.value()))value=check->isChecked();
        else if(auto *spin=qobject_cast<QSpinBox *>(it.value()))value=spin->value();
        else if(auto *combo=qobject_cast<QComboBox *>(it.value()))value=combo->currentData().toString();
        else{
            const auto text=qobject_cast<QLineEdit *>(it.value())->text().trimmed();
            if(it.key()=="searchSources"){QStringList parts;for(const auto &part:text.toLower().split(','))if(!part.trimmed().isEmpty())parts<<part.trimmed();value=QJsonArray::fromStringList(parts);}
            else value=text;
        }
        // Only edited rules are sent: a second panel may have changed the rest.
        if(value!=known.value(it.key()))patch[it.key()]=value;
    }
    if(patch.isEmpty()){musicStatus->setText(QStringLiteral("Изменений нет"));musicStatus->show();return;}
    submitMusic("configure",{{"settings",patch}});
});
auto manageEnabled=[=](bool on){for(auto *widget:QList<QWidget *>{musicPages.at(2),musicPages.at(3),likedCard,rulesCard->parentWidget(),startCard->parentWidget()})widget->setEnabled(on);};
manageEnabled(false);
auto *musicDetails=new QAction(remoteMusic);
musicDetails->setObjectName("StudioMusicDetails");
connect(musicDetails,&QAction::triggered,remoteMusic,[=](){
    const auto state=QJsonDocument::fromJson(musicDetails->data().toByteArray()).object();
    if(state.contains("error"))return;
    if(state.value("api").toInt()<2){
        manageEnabled(false);
        for(auto *box:backgroundRules)box->setEnabled(false);
        startTitle->setText(QStringLiteral("Музыкальный сервер не поддерживает управление из Studio. Обновите его."));return;
    }
    const auto details=state.value("details").toObject();
    if(details.isEmpty())return;
    manageEnabled(true);
    auto rows=[musicViewer](const QJsonArray &source,const char *key){
        QList<StudioMusic::Row> out;
        for(const auto entry:source){const auto r=entry.toObject();out.append({r.value(QLatin1String(key)).toString(),r.contains("type")?r.value("type").toString():musicViewer(r),r.value("title").toString(),r.value("user").toString(),false,r.value("liked").toBool()});}
        return out;
    };
    const auto played=details.value("history").toArray();
    // An older server cannot like a song that has already been played.
    const bool hearts=!played.isEmpty()&&played.first().toObject().contains("liked");
    StudioMusic::fill(historyList,rows(played,"uid"),620,QStringLiteral("Пока ничего не играло"),[=](const StudioMusic::Row &row)->QList<StudioMusic::Key>{
        const auto uid=row.id;
        QList<StudioMusic::Key> keys{{QStringLiteral("⏭"),QStringLiteral("Играть следующим"),[=](){submitMusic("enqueueHistory",{{"item",uid},{"next",true}});}},
            {QStringLiteral("＋"),QStringLiteral("В конец очереди"),[=](){submitMusic("enqueueHistory",{{"item",uid}});}},
            {QStringLiteral("⭐"),QStringLiteral("Сделать стартовым"),[=](){submitMusic("startSet",{{"item",uid}});}}};
        if(hearts)keys.append({QStringLiteral("♥"),row.liked?QStringLiteral("Уже в понравившихся"):QStringLiteral("В понравившиеся"),[=](){submitMusic("likeHistory",{{"item",uid}});},"heart",row.liked});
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
    const auto packed=QJsonDocument(settings).toJson(QJsonDocument::Compact);
    // Do not wipe a half-edited form when another action refreshes the lists.
    if(rulesLoaded->data().toByteArray()==packed)return;
    rulesLoaded->setData(packed);
    for(auto it=ruleInputs.cbegin();it!=ruleInputs.cend();++it){
        const auto value=settings.value(it.key());
        it.value()->setEnabled(!value.isUndefined());
        if(auto *check=qobject_cast<QCheckBox *>(it.value()))check->setChecked(value.toBool());
        else if(auto *spin=qobject_cast<QSpinBox *>(it.value()))spin->setValue(value.toInt());
        else if(auto *combo=qobject_cast<QComboBox *>(it.value()))combo->setCurrentIndex(qMax(0,combo->findData(value.toString())));
        else{
            QStringList parts;for(const auto part:value.toArray())parts<<part.toString();
            qobject_cast<QLineEdit *>(it.value())->setText(value.isArray()?parts.join(", "):value.toString());
        }
    }
});
for(int i=1;i<5;++i)qobject_cast<QVBoxLayout *>(musicPages.at(i)->layout())->addStretch(1);
