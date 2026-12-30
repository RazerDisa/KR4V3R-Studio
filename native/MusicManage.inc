// Everything the KR4V3R Music web panel manages, through the paired Studio key.
// Lists and rules are requested only while this window is open.
auto *manageMusic=new QPushButton(QStringLiteral("Управление музыкой…"),remoteMusic);
manageMusic->setObjectName("StudioMusicManage");
auto *clearQueue=new QPushButton(QStringLiteral("Очистить очередь"),remoteMusic);
auto *manageRow=new QHBoxLayout;
manageRow->addWidget(manageMusic);manageRow->addWidget(clearQueue);
remoteLayout->insertLayout(remoteLayout->indexOf(playlists),manageRow);
auto *manageBox=new QDialog(remoteMusic);
manageBox->setObjectName("StudioMusicManager");
manageBox->setWindowTitle(QStringLiteral("KR4V3R Music • Управление"));
manageBox->resize(620,560);
auto *manageStack=new QVBoxLayout(manageBox);
auto *manageNote=new QLabel(manageBox);manageNote->setTextFormat(Qt::PlainText);manageNote->setWordWrap(true);
auto *manageTabs=new QTabWidget(manageBox);
manageStack->addWidget(manageNote);manageStack->addWidget(manageTabs);
auto send=[submitMusic](QString op,QJsonObject extra=QJsonObject()){extra["details"]=true;submitMusic(op,extra);};
connect(clearQueue,&QPushButton::clicked,remoteMusic,[remoteMusic,submitMusic](){
    if(QMessageBox::question(remoteMusic,QStringLiteral("Очередь"),QStringLiteral("Убрать все заказы из очереди? Баллы зрителям вернутся. Отменить можно в течение 5 минут."),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)==QMessageBox::Yes)submitMusic("clear",{});
});
auto managePage=[manageTabs](QString title){
    auto *page=new QWidget(manageTabs);auto *stack=new QVBoxLayout(page);manageTabs->addTab(page,title);return stack;
};
auto manageList=[manageBox](QVBoxLayout *stack){auto *list=new QListWidget(manageBox);stack->addWidget(list);return list;};
auto manageKeys=[manageBox](QVBoxLayout *stack,QList<QPair<QString,std::function<void()>>> keys){
    auto *grid=new QGridLayout;stack->addLayout(grid);int i=0;
    for(const auto &key:keys){
        auto *btn=new QPushButton(key.first,manageBox);grid->addWidget(btn,i/3,i%3);++i;
        QObject::connect(btn,&QPushButton::clicked,manageBox,key.second);
    }
};
auto pick=[](QListWidget *list,int role=Qt::UserRole){return list->currentItem()?list->currentItem()->data(role).toString():QString();};

auto *historyPage=managePage(QStringLiteral("История"));
auto *historyList=manageList(historyPage);
manageKeys(historyPage,{
    {QStringLiteral("В очередь"),[=](){if(!pick(historyList).isEmpty())send("enqueueHistory",{{"item",pick(historyList)}});}},
    {QStringLiteral("Играть следующим"),[=](){if(!pick(historyList).isEmpty())send("enqueueHistory",{{"item",pick(historyList)},{"next",true}});}},
    {QStringLiteral("Сделать стартовым"),[=](){if(!pick(historyList).isEmpty())send("startSet",{{"item",pick(historyList)}});}},
    {QStringLiteral("Забанить трек"),[=](){if(!pick(historyList).isEmpty())send("ban",{{"type","tracks"},{"item",pick(historyList)}});}},
    {QStringLiteral("Забанить исполнителя"),[=](){if(!pick(historyList).isEmpty())send("ban",{{"type","artists"},{"item",pick(historyList)}});}},
    {QStringLiteral("Забанить зрителя"),[=](){if(!pick(historyList).isEmpty())send("ban",{{"type","users"},{"item",pick(historyList)}});}}});

auto *likedPage=managePage(QStringLiteral("Понравившиеся"));
auto *likedList=manageList(likedPage);
manageKeys(likedPage,{
    {QStringLiteral("В очередь"),[=](){if(!pick(likedList).isEmpty())send("enqueueLiked",{{"key",pick(likedList)}});}},
    {QStringLiteral("Играть следующим"),[=](){if(!pick(likedList).isEmpty())send("enqueueLiked",{{"key",pick(likedList)},{"next",true}});}},
    {QStringLiteral("Убрать из списка"),[=](){if(!pick(likedList).isEmpty())send("unlike",{{"key",pick(likedList)}});}}});

auto *banPage=managePage(QStringLiteral("Баны"));
auto *banList=manageList(banPage);
auto *banRow=new QHBoxLayout;banPage->addLayout(banRow);
auto *banType=new QComboBox(manageBox);
banType->addItem(QStringLiteral("Зритель"),"users");banType->addItem(QStringLiteral("Исполнитель"),"artists");
auto *banName=new QLineEdit(manageBox);banName->setMaxLength(100);banName->setPlaceholderText(QStringLiteral("Логин Twitch или имя исполнителя"));
banRow->addWidget(banType);banRow->addWidget(banName,1);
manageKeys(banPage,{
    {QStringLiteral("Забанить"),[=](){if(!banName->text().trimmed().isEmpty()){send("ban",{{"type",banType->currentData().toString()},{"query",banName->text().trimmed()}});banName->clear();}}},
    {QStringLiteral("Снять бан"),[=](){if(!pick(banList).isEmpty())send("unban",{{"type",pick(banList,Qt::UserRole+1)},{"value",pick(banList)}});}}});

auto *startPage=managePage(QStringLiteral("Стартовый трек"));
auto *startTitle=new QLabel(manageBox);startTitle->setTextFormat(Qt::PlainText);startTitle->setWordWrap(true);
auto *startAuto=new QCheckBox(QStringLiteral("Включать в начале стрима"),manageBox);
auto *startLink=new QLineEdit(manageBox);startLink->setMaxLength(500);startLink->setPlaceholderText(QStringLiteral("Ссылка на трек или название"));
startPage->addWidget(startTitle);startPage->addWidget(startAuto);startPage->addWidget(startLink);
connect(startAuto,&QCheckBox::clicked,manageBox,[send](bool on){send("startAuto",{{"value",on}});});
manageKeys(startPage,{
    {QStringLiteral("Сохранить трек"),[=](){if(!startLink->text().trimmed().isEmpty()){send("startSet",{{"query",startLink->text().trimmed()}});startLink->clear();}}},
    {QStringLiteral("Сыграть сейчас"),[=](){send("startPlay");}},
    {QStringLiteral("Убрать"),[=](){send("startClear");}}});
startPage->addStretch();

auto *rulesPage=managePage(QStringLiteral("Правила заказов"));
auto *rulesScroll=new QScrollArea(manageBox);rulesScroll->setWidgetResizable(true);rulesScroll->setFrameShape(QFrame::NoFrame);
auto *rulesBody=new QWidget(rulesScroll);auto *rulesForm=new QFormLayout(rulesBody);
rulesForm->setRowWrapPolicy(QFormLayout::WrapLongRows);rulesScroll->setWidget(rulesBody);rulesPage->addWidget(rulesScroll);
struct MusicRule {QString key,label;int max;};
const QList<MusicRule> musicRules{
    {"playerVolume",QStringLiteral("Громкость плеера, %"),100},
    {"rewardTitle",QStringLiteral("Награда заказа"),-1},{"rewardCost",QStringLiteral("Цена заказа, баллов"),1000000},{"rewardCooldownSec",QStringLiteral("Пауза между заказами, с"),604800},
    {"maxPerUser",QStringLiteral("Треков на зрителя (0 — без лимита)"),50},{"maxQueue",QStringLiteral("Размер очереди"),500},{"maxDurationSec",QStringLiteral("Длина трека до, с (0 — любая)"),3600},
    {"minYoutubeViews",QStringLiteral("Просмотров на YouTube от"),2000000000},{"allowSearch",QStringLiteral("Искать по названию"),0},{"searchSources",QStringLiteral("Порядок поиска: yandex, vk, youtube"),-1},
    {"blacklist",QStringLiteral("Запрещённые слова"),-1},{"prefix",QStringLiteral("Префикс команд чата"),-1},
    {"chatRequests",QStringLiteral("Заказ через !sr разрешён"),-2},{"chatCooldownSec",QStringLiteral("Пауза !sr на зрителя, с"),86400},{"chatMaxPerUser",QStringLiteral("Треков !sr на зрителя"),50},
    {"skipRewardEnabled",QStringLiteral("Награда за пропуск трека"),0},{"skipRewardTitle",QStringLiteral("Название награды пропуска"),-1},{"skipRewardCost",QStringLiteral("Цена пропуска"),1000000},
    {"skipRewardCooldownSec",QStringLiteral("Пауза между пропусками, с"),604800},{"skipRewardBackground",QStringLiteral("Пропускать и фоновую музыку"),0},
    {"backgroundShuffle",QStringLiteral("Перемешивать фон"),0},{"backgroundAuto",QStringLiteral("Включать фон со стримом"),0},{"backgroundLikedFirst",QStringLiteral("Фон: сначала понравившиеся"),0},
    {"youtubeVideo",QStringLiteral("Показывать клипы YouTube"),0},{"youtubeVideoBackground",QStringLiteral("Клипы и для фона"),0}};
QHash<QString,QWidget *> ruleInputs;
for(const auto &rule:musicRules){
    QWidget *input=nullptr;
    if(rule.max==0)input=new QCheckBox(rulesBody);
    else if(rule.max>0){auto *box=new QSpinBox(rulesBody);box->setRange(0,rule.max);input=box;}
    else if(rule.max==-2){auto *box=new QComboBox(rulesBody);box->addItem(QStringLiteral("Модераторам"),"mods");box->addItem(QStringLiteral("Фолловерам"),"followers");input=box;}
    else{auto *box=new QLineEdit(rulesBody);box->setMaxLength(rule.key=="blacklist"?2000:rule.key=="prefix"?3:60);input=box;}
    input->setObjectName("MusicRule_"+rule.key);
    rulesForm->addRow(rule.label,input);ruleInputs.insert(rule.key,input);
}
auto *rulesLoaded=new QAction(manageBox); // data: the last values received from the server
manageKeys(rulesPage,{{QStringLiteral("Сохранить правила"),[=](){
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
    if(patch.isEmpty()){manageNote->setText(QStringLiteral("Изменений нет"));return;}
    send("configure",{{"settings",patch}});
}}});
auto *musicDetails=new QAction(remoteMusic);
musicDetails->setObjectName("StudioMusicDetails");
connect(musicDetails,&QAction::triggered,manageBox,[=](){
    const auto state=QJsonDocument::fromJson(musicDetails->data().toByteArray()).object();
    if(!manageBox->isVisible())return;
    if(state.contains("error")){manageNote->setText(state.value("error").toString().left(200));return;}
    if(state.value("api").toInt()<2){manageNote->setText(QStringLiteral("Музыкальный сервер не поддерживает управление из Studio. Обновите его."));manageTabs->setEnabled(false);return;}
    const auto details=state.value("details").toObject();
    if(details.isEmpty())return;
    manageTabs->setEnabled(true);
    const auto feedback=state.value("feedback").toString();
    manageNote->setText(QStringLiteral("Канал: %1").arg(state.value("channel").toString())+(feedback.isEmpty()?QString():"  •  "+feedback));
    auto fill=[](QListWidget *list,const QJsonArray &rows,auto line,const char *key){
        const auto old=list->currentItem()?list->currentItem()->data(Qt::UserRole).toString():QString();
        list->clear();
        for(const auto entry:rows){
            const auto row=entry.toObject();
            auto *item=new QListWidgetItem(line(row),list);
            item->setData(Qt::UserRole,row.value(QLatin1String(key)).toString());item->setData(Qt::UserRole+1,row.value("type").toString());
            if(!old.isEmpty()&&item->data(Qt::UserRole).toString()==old)list->setCurrentItem(item);
        }
    };
    fill(historyList,details.value("history").toArray(),[](const QJsonObject &r){return r.value("title").toString()+"  ·  "+r.value("user").toString();},"uid");
    fill(likedList,details.value("liked").toArray(),[](const QJsonObject &r){return r.value("title").toString();},"key");
    fill(banList,details.value("bans").toArray(),[](const QJsonObject &r){
        const auto type=r.value("type").toString();
        return (type=="users"?QStringLiteral("Зритель"):type=="artists"?QStringLiteral("Исполнитель"):QStringLiteral("Трек"))+": "+r.value("title").toString();},"value");
    const auto start=details.value("startTrack").toObject();
    startTitle->setText(start.isEmpty()?QStringLiteral("Стартовый трек не выбран"):start.value("title").toString());
    startAuto->setEnabled(!start.isEmpty());startAuto->setChecked(start.value("auto").toBool());
    const auto settings=details.value("settings").toObject();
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
connect(manageMusic,&QPushButton::clicked,manageBox,[=](){
    if(!remoteMusic->property("direct").toBool()){musicStatus->setText(QStringLiteral("Сначала подключите музыкальный сервер напрямую"));return;}
    rulesLoaded->setData(QVariant());manageNote->setText(QStringLiteral("Загрузка…"));
    manageBox->show();manageBox->raise();
    send("state");
});
// Right click on a queued song: the same moderation as in the web panel.
songList->setContextMenuPolicy(Qt::CustomContextMenu);
connect(songList,&QWidget::customContextMenuRequested,remoteMusic,[=](QPoint at){
    auto *item=songList->itemAt(at);
    if(!item||!remoteMusic->property("direct").toBool())return;
    const auto uid=item->data(Qt::UserRole).toString();
    QMenu menu(songList);
    menu.addAction(QStringLiteral("Забанить трек"),remoteMusic,[=](){submitMusic("ban",{{"type","tracks"},{"item",uid}});});
    menu.addAction(QStringLiteral("Забанить исполнителя"),remoteMusic,[=](){submitMusic("ban",{{"type","artists"},{"item",uid}});});
    menu.addAction(QStringLiteral("Забанить зрителя"),remoteMusic,[=](){submitMusic("ban",{{"type","users"},{"item",uid}});});
    menu.addAction(QStringLiteral("Сделать стартовым"),remoteMusic,[=](){submitMusic("startSet",{{"item",uid}});});
    menu.exec(songList->viewport()->mapToGlobal(at));
});
