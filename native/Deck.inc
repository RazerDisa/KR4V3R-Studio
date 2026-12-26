// Portable native shortcuts. No network listener.
auto *deck = new QDockWidget(QStringLiteral("KR4V3R • Пульт"), this);
deck->setObjectName("KR4V3RDeck");
auto *deckBody = new QWidget(deck);
auto *deckScroll = new QScrollArea(deck);
deckScroll->setWidgetResizable(true);
deckScroll->setWidget(deckBody);
deck->setWidget(deckScroll);
deckBody->setStyleSheet("QPushButton { background:#1b2932; color:#e7eef1; border-radius:6px; padding:10px; } "
                         "QPushButton:hover { background:#187862; }");
auto *deckRow=new QHBoxLayout(deckBody);
deckRow->setContentsMargins(14,14,14,14);
deckRow->setSpacing(18);
auto *keys=new QGridLayout;
keys->setSpacing(10);
deckRow->addLayout(keys,3);
auto *editKeys=new QCheckBox(QStringLiteral("Редактировать кнопки"));
auto *deckTitle=new QLabel(QStringLiteral("Пульт"));
deckTitle->setStyleSheet("font-weight:700;font-size:25px;");
keys->addWidget(deckTitle,0,0,1,2);
keys->addWidget(editKeys,0,2,1,2);
auto *feedback = new QLabel(QStringLiteral("Названия — шаблоны. Выберите плитку и назначьте действия справа."), deckBody);
feedback->setWordWrap(true);
keys->addWidget(feedback,4,0,1,4);
auto *side=new QWidget;
auto *form=new QVBoxLayout(side);
side->setMinimumWidth(255);
side->setMaximumWidth(360);
side->setObjectName("MacroSide");
side->setStyleSheet("QWidget#MacroSide{background:#12191f;border-radius:12px;border:1px solid #2c343c;} QLineEdit,QComboBox,QKeySequenceEdit{padding:9px;color:white;background:#0b1116;border:1px solid #35414b;border-radius:7px;}");
deckRow->addWidget(side,2);
auto *heading=new QLabel(QStringLiteral("Редактор макроса"));
heading->setStyleSheet("font-weight:bold;font-size:18px;");
form->addWidget(heading);
auto *label=new QLineEdit;
label->setMaxLength(32);
label->setPlaceholderText(QStringLiteral("Название"));
form->addWidget(label);
form->addWidget(new QLabel(QStringLiteral("Последовательность действий")));
QList<QComboBox *> steps;
for(int n=0;n<4;++n) {
    auto *box=new QComboBox;
    box->setMinimumContentsLength(12);
    box->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    steps.append(box);
    form->addWidget(box);
}
auto *binding=new QKeySequenceEdit;
form->addWidget(new QLabel(QStringLiteral("Горячая клавиша в Studio")));
form->addWidget(binding);
form->addStretch();
auto *saveMacro=new QPushButton(QStringLiteral("Сохранить макрос"));
saveMacro->setStyleSheet("background:#52eac4;color:#071f1c;font-weight:bold;padding:11px;border-radius:8px;");
auto *clearMacro=new QPushButton(QStringLiteral("Сбросить поля"));
form->addWidget(saveMacro);form->addWidget(clearMacro);
connect(clearMacro,&QPushButton::clicked,side,[steps,label,binding](){
    for(auto *box:steps)box->setCurrentIndex(0);
    binding->clear();label->clear();
});
auto *prefs = new QSettings(QCoreApplication::applicationDirPath() + "/../../config/studio-deck.ini",
                            QSettings::IniFormat, deckBody);
const QStringList deckNames{QStringLiteral("Микрофон"),QStringLiteral("Клип 30 с"),QStringLiteral("Отметка"),QStringLiteral("Запись"),QStringLiteral("Игра"),QStringLiteral("Общение"),QStringLiteral("Перерыв"),QStringLiteral("Финал"),QStringLiteral("Повтор"),QStringLiteral("Таймер"),QStringLiteral("Музыка"),QStringLiteral("Алерты")};
const QStringList deckSymbols{"🎙","🎬","☆","●","🎮","💬","☕","⚑","↶","⏱","♫","🔔"};
const QStringList deckColors{"#50eec6","#c698ff","#ffdb69","#ff6873","#61b4ff","#ae90ff","#6cfbd4","#ff82c5","#6fcbff","#ffb65c","#be8af9","#ff97c5"};
auto buttons=std::make_shared<QList<QToolButton *>>();
auto shortcuts=std::make_shared<QList<QShortcut *>>();
auto slotId=std::make_shared<int>(0);
auto selectMacro=[=](int slot) {
    *slotId=slot;
    const auto keyId=QStringLiteral("button%1/").arg(slot);
    auto parts=prefs->value(keyId+"steps").toStringList();
    label->setText(prefs->value(keyId+"label",deckNames.at(slot)).toString());
    binding->setKeySequence(shortcuts->at(slot)->key());
    for(int j=0;j<buttons->size();++j)buttons->at(j)->setChecked(j==slot);
    for(int n=0;n<4;++n) {
        auto *box=steps.at(n);box->clear();
                box->addItem(QStringLiteral("—"), QString());
                obs_enum_scenes([](void *data, obs_source_t *src) {
                    static_cast<QComboBox *>(data)->addItem(QStringLiteral("Сцена • ")+QString::fromUtf8(obs_source_get_name(src)),
                        QStringLiteral("scene:")+QString::fromUtf8(obs_source_get_uuid(src)));
                    return true;
                }, box);
                obs_enum_sources([](void *data, obs_source_t *src) {
                    if (obs_source_get_output_flags(src) & OBS_SOURCE_AUDIO) {
                        auto *list = static_cast<QComboBox *>(data);
                        const auto who = QString::fromUtf8(obs_source_get_name(src));
                        const auto uid = QString::fromUtf8(obs_source_get_uuid(src));
                        list->addItem(QStringLiteral("Выключить звук • ")+who, "mute:"+uid);
                        list->addItem(QStringLiteral("Включить звук • ")+who, "unmute:"+uid);
                        list->addItem(QStringLiteral("Переключить звук • ")+who, "toggle:"+uid);
                    }
                    return true;
                }, box);
                box->addItem(QStringLiteral("Начать запись"), "record");
                box->addItem(QStringLiteral("Сохранить повтор"), "replay");
                const int oldIndex = box->findData(parts.value(n));
                if (oldIndex < 0 && !parts.value(n).isEmpty()) {
                    box->addItem(QStringLiteral("Источник недоступен"), parts.value(n));
                    box->setCurrentIndex(box->count()-1);
                } else if (oldIndex >= 0) box->setCurrentIndex(oldIndex);
    }
};
connect(saveMacro,&QPushButton::clicked,side,[=](){
    const int slot=*slotId;
    const auto keyId=QStringLiteral("button%1/").arg(slot);
    const auto seq=binding->keySequence();
    for(int i=0;i<shortcuts->size();++i)if(i!=slot&&!seq.isEmpty()&&shortcuts->at(i)->key()==seq){
        feedback->setText(QStringLiteral("Эта комбинация уже назначена другой плитке."));return;
    }
    QStringList parts;
    for(auto *box:steps)if(!box->currentData().toString().isEmpty())parts.append(box->currentData().toString());
    auto text=label->text().trimmed();
    if(text.isEmpty())text=parts.isEmpty()?QStringLiteral("+ Действие"):QStringLiteral("Макрос");
    prefs->setValue(keyId+"label",text);prefs->setValue(keyId+"steps",parts);
    prefs->setValue(keyId+"shortcut",seq.toString(QKeySequence::PortableText));prefs->sync();
    buttons->at(slot)->setText(text);shortcuts->at(slot)->setKey(seq);
    feedback->setText(prefs->status()==QSettings::NoError?QStringLiteral("Макрос сохранён"):QStringLiteral("Ошибка сохранения"));
});
for(int slot=0;slot<12;++slot){
    const QString keyId=QStringLiteral("button%1/").arg(slot);
    auto *keyBtn=new QToolButton;
    buttons->append(keyBtn);
    keyBtn->setText(prefs->value(keyId+"label",deckNames.at(slot)).toString());
    keyBtn->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
    keyBtn->setCheckable(true);keyBtn->setMinimumSize(104,88);
    keyBtn->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Expanding);
    keyBtn->setStyleSheet("QToolButton{background:#151c22;border:1px solid #343d46;border-radius:12px;font-size:16px;font-weight:bold;color:white;padding:6px;}QToolButton:hover{background:#22363a;}QToolButton:checked{background:#13332f;border:2px solid #51edc9;}");
    QPixmap pix(96,96);pix.fill(Qt::transparent);
    QPainter painter(&pix);painter.setPen(QColor(deckColors.at(slot)));
    QFont iconFont("Segoe UI Symbol");iconFont.setPixelSize(76);painter.setFont(iconFont);
    painter.drawText(pix.rect(),Qt::AlignCenter,deckSymbols.at(slot));painter.end();
    keyBtn->setIcon(QIcon(pix));keyBtn->setIconSize(QSize(58,58));
    keys->addWidget(keyBtn,1+slot/4,slot%4);
    keys->setRowStretch(1+slot/4,1);keys->setColumnStretch(slot%4,1);
    auto *shortcut=new QShortcut(QKeySequence::fromString(prefs->value(keyId+"shortcut").toString(),QKeySequence::PortableText),this);
    shortcuts->append(shortcut);shortcut->setAutoRepeat(false);
    connect(shortcut,&QShortcut::activated,keyBtn,[keyBtn,editKeys](){if(!editKeys->isChecked())keyBtn->click();});
    connect(keyBtn,&QToolButton::clicked,deckBody,[this,prefs,editKeys,slot,selectMacro,keyId,feedback,keyBtn](){
        selectMacro(slot);
        const auto parts=prefs->value(keyId+"steps").toStringList();
        if(editKeys->isChecked()||parts.isEmpty()){
            feedback->setText(QStringLiteral("Настройте действия справа и сохраните макрос."));
            return;
        }
        feedback->clear();
        // Validate targets before executing a sequence.
        for (const auto &part : parts) {
            if (part == "record") continue;
            if (part == "replay") {
                if (!ReplayBufferActive()) {
                    feedback->setText(QStringLiteral("Включите буфер повтора"));
                    return;
                }
                continue;
            }
            OBSSourceAutoRelease src = obs_get_source_by_uuid(part.section(':',1).toUtf8().constData());
            if (!src || (part.startsWith("scene:") && !obs_scene_from_source(src))) {
                feedback->setText(QStringLiteral("Источник недоступен. Проверьте коллекцию сцен."));
                return;
            }
        }
        for (const auto &part : parts) {
            if (part == "record") {
                if (!RecordingActive()) StartRecording();
            } else if (part == "replay") {
                ReplayBufferSave();
            } else {
                OBSSourceAutoRelease src = obs_get_source_by_uuid(part.section(':',1).toUtf8().constData());
                if (!src) return;
                if (part.startsWith("scene:")) {
                    OBSScene sceneStudio = obs_scene_from_source(src);
                    TransitionToScene(sceneStudio);
                } else if (part.startsWith("toggle:")) {
                    obs_source_set_muted(src, !obs_source_muted(src));
                } else if (part.startsWith("mute:") || part.startsWith("unmute:")) {
                    obs_source_set_muted(src, part.startsWith("mute:"));
                }
            }
        }
        feedback->setText(QStringLiteral("Команды отправлены • ")+keyBtn->text());
    });
}
selectMacro(0);
AddDockWidget(deck,Qt::BottomDockWidgetArea);
