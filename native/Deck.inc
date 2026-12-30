// Portable native shortcuts. No network listener.
auto *deck = new QDockWidget(QStringLiteral("KR4V3R • Пульт"), this);
deck->setObjectName("KR4V3RDeck");
auto *deckBody = new QWidget(deck);
auto *deckScroll = new QScrollArea(deck);
deckScroll->setWidgetResizable(true);
deckScroll->setWidget(deckBody);
deck->setWidget(deckScroll);
StudioLook::style(deckBody,"QPushButton { background:#303a45; color:#eef4f8; border-radius:9px; padding:10px; } "
                         "QPushButton:hover { background:#3b4855; }");
auto *deckRow=new QHBoxLayout(deckBody);
StudioLook::density(deckRow,13,14);
auto *keys=new QGridLayout;
keys->setSpacing(14);
deckRow->addLayout(keys,3);
auto *editKeys=new QCheckBox(QStringLiteral("Редактировать кнопки"));
auto *deckTitle=new QLabel(QStringLiteral("Пульт"));
StudioLook::style(deckTitle,"font-weight:700;font-size:25px;");
keys->addWidget(deckTitle,0,0,1,2);
keys->setContentsMargins(4,4,4,4);
keys->addWidget(editKeys,0,2,1,2);
auto *feedback = new QLabel(QStringLiteral("Названия — шаблоны. Выберите плитку и назначьте действия справа."), deckBody);
feedback->setWordWrap(true);
keys->addWidget(feedback,4,0,1,4);
auto *side=new QWidget;
auto *form=new QVBoxLayout(side);
side->setMinimumWidth(255);
side->setMaximumWidth(360);
side->setObjectName("MacroSide");
StudioLook::style(side,"QWidget#MacroSide{background:#0d1116;border-radius:12px;border:1px solid #2b343d;} QLineEdit,QComboBox,QKeySequenceEdit{padding:9px;color:white;background:#0b0f14;border:1px solid #36414b;border-radius:8px;}");
deckRow->addWidget(side,2);
StudioLook::density(form,11,8);
new StudioLook::LayoutWatch(deckScroll->viewport(),deckRow,[deckRow,side,keys](int width){
    const bool narrow=width<StudioLook::metric(820,880,760);
    deckRow->setDirection(narrow?QBoxLayout::TopToBottom:QBoxLayout::LeftToRight);
    side->setMaximumWidth(narrow?QWIDGETSIZE_MAX:StudioLook::metric(350,380,315));
    keys->setSpacing(StudioLook::metric(10,14,6));
});
auto *heading=new QLabel(QStringLiteral("Редактор макроса"));
StudioLook::style(heading,"font-weight:bold;font-size:18px;");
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
    auto *stepLine=new QHBoxLayout;
    auto *number=new QLabel(QString::number(n+1));
    number->setAlignment(Qt::AlignCenter);
    number->setFixedSize(32,32);
    StudioLook::style(number,"background:#1b242d;color:#eef4f8;font-weight:bold;border-radius:6px;");
    stepLine->addWidget(number);stepLine->addWidget(box,1);
    form->addLayout(stepLine);
    if(n<3){
        auto *arrow=new QLabel(QStringLiteral("↓"));
        arrow->setAlignment(Qt::AlignCenter);StudioLook::style(arrow,"color:#97a6b2;font-size:15px;");
        arrow->setFixedHeight(16);form->addWidget(arrow);
    }
}
auto *binding=new QKeySequenceEdit;
form->addWidget(new QLabel(QStringLiteral("Горячая клавиша")));
form->addWidget(binding);
auto *globalDeck=new QCheckBox(QStringLiteral("Во всех приложениях"));
form->addWidget(globalDeck);
auto registerDeck=[editKeys](int slot,QToolButton *button,QShortcut *shortcut,bool global){
    const int id=0x4300+slot;
    const auto seq=shortcut->key();
    StudioEngine::keys().clear(id,id+1);
    shortcut->setEnabled(true);
    if(!global||seq.isEmpty())return true;
    if(seq.count()!=1)return false;
    const bool bound=StudioEngine::keys().bind(id,seq.toString(QKeySequence::PortableText),[button=QPointer<QToolButton>(button),editKeys](){
        if(button&&!editKeys->isChecked())button->click();
    });
    shortcut->setEnabled(!bound);
    return bound;
};
form->addStretch();
auto *saveMacro=new QPushButton(QStringLiteral("Сохранить макрос"));
StudioLook::style(saveMacro,"background:#4cecc8;color:#07211c;font-weight:bold;padding:11px;border-radius:8px;");
auto *clearMacro=new QPushButton(QStringLiteral("Сбросить поля"));
form->addWidget(saveMacro);form->addWidget(clearMacro);
connect(clearMacro,&QPushButton::clicked,side,[steps,label,binding,globalDeck](){
    for(auto *box:steps)box->setCurrentIndex(0);
    binding->clear();label->clear();globalDeck->setChecked(false);
});
auto *prefs = new QSettings(QCoreApplication::applicationDirPath() + "/../../config/studio-deck.ini",
                            QSettings::IniFormat, deckBody);
const QStringList deckNames{QStringLiteral("Микрофон"),QStringLiteral("Клип 30 с"),QStringLiteral("Отметка"),QStringLiteral("Запись"),QStringLiteral("Игра"),QStringLiteral("Общение"),QStringLiteral("Перерыв"),QStringLiteral("Финал"),QStringLiteral("Повтор"),QStringLiteral("Таймер"),QStringLiteral("Музыка"),QStringLiteral("Алерты")};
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
    globalDeck->setChecked(prefs->value(keyId+"global",false).toBool());
    for(int j=0;j<buttons->size();++j)buttons->at(j)->setChecked(j==slot);
    for(int n=0;n<4;++n) {
        auto *box=steps.at(n);box->clear();
                box->addItem(QStringLiteral("—"), QString());
                obs_enum_scenes([](void *data, obs_source_t *src) {
                    static_cast<QComboBox *>(data)->addItem(QStringLiteral("Сцена • ")+QString::fromUtf8(obs_source_get_name(src)),
                        QStringLiteral("scene:")+QString::fromUtf8(obs_source_get_uuid(src)));
                    obs_scene_enum_items(obs_scene_from_source(src),[](obs_scene_t *scene,obs_sceneitem_t *item,void *ptr){
                        auto *origin=obs_scene_get_source(scene);
                        auto *child=obs_sceneitem_get_source(item);
                        auto *list=static_cast<QComboBox *>(ptr);
                        const auto desc=QString::fromUtf8(obs_source_get_name(origin))+" / "+QString::fromUtf8(obs_source_get_name(child));
                        const auto token=QString::fromUtf8(obs_source_get_uuid(origin))+":"+QString::number(obs_sceneitem_get_id(item))+":"+QString::fromUtf8(obs_source_get_uuid(child));
                        list->addItem(QStringLiteral("Показать / скрыть • ")+desc,"visible:"+token);
                        list->addItem(QStringLiteral("Показать • ")+desc,"show:"+token);
                        list->addItem(QStringLiteral("Скрыть • ")+desc,"hide:"+token);
                        return true;
                    },data);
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
                box->addItem(QStringLiteral("Начать эфир"),"streamStart");
                box->addItem(QStringLiteral("Завершить эфир"),"streamStop");
                box->addItem(QStringLiteral("Начать запись"), "record");
                box->addItem(QStringLiteral("Завершить запись"),"recordStop");
                box->addItem(QStringLiteral("Пауза / продолжить запись"),"recordPause");
                box->addItem(QStringLiteral("Включить буфер повтора"),"bufferStart");
                box->addItem(QStringLiteral("Выключить буфер повтора"),"bufferStop");
                box->addItem(QStringLiteral("Переключить виртуальную камеру"),"camera");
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
    const bool bound=registerDeck(slot,buttons->at(slot),shortcuts->at(slot),globalDeck->isChecked());
    prefs->setValue(keyId+"global",bound&&globalDeck->isChecked());prefs->sync();
    if(!bound){globalDeck->setChecked(false);feedback->setText(QStringLiteral("Комбинация занята или не поддерживается. Работает только в Studio."));return;}
    feedback->setText(prefs->status()==QSettings::NoError?QStringLiteral("Макрос сохранён"):QStringLiteral("Ошибка сохранения"));
});
for(int slot=0;slot<12;++slot){
    const QString keyId=QStringLiteral("button%1/").arg(slot);
    auto *keyBtn=new QToolButton;
    buttons->append(keyBtn);
    keyBtn->setText(prefs->value(keyId+"label",deckNames.at(slot)).toString());
    keyBtn->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
    keyBtn->setCheckable(true);keyBtn->setMinimumSize(104,94);
    keyBtn->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Expanding);
    StudioLook::style(keyBtn,"QToolButton{background:#151b22;border:1px solid #2b343d;border-radius:14px;font-size:18px;font-weight:bold;color:white;padding:6px;}QToolButton:hover{background:#1b242d;}QToolButton:checked{background:#1b423d;border:3px solid #4cecc8;}");
    QPixmap pix(96,96);pix.fill(Qt::transparent);
    QPainter painter(&pix);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.scale(4,4);
    painter.setPen(QPen(QColor(deckColors.at(slot)),1.6,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
    auto line=[&painter](int x,int y,int u,int v){painter.drawLine(x,y,u,v);};
    auto circle=[&painter](int x,int y,int r){painter.drawEllipse(QPoint(x,y),r,r);};
    switch(slot){
    case 0:
        painter.drawRoundedRect(QRectF(8,2,8,13),4,4);
        painter.drawArc(QRectF(5,5,14,13),180*16,180*16);line(12,18,12,22);line(9,22,15,22);break;
    case 1:
        painter.drawRoundedRect(QRectF(2,8,20,13),2,2);
        line(2,8,2,5);line(2,5,20,2);line(20,2,21,5);line(21,5,2,8);
        line(8,4,11,7);line(14,3,17,6);line(10,12,15,15);line(15,15,10,18);line(10,18,10,12);break;
    case 2:
        line(4,2,20,2);line(4,2,4,22);line(20,2,20,22);line(4,22,12,17);line(12,17,20,22);
        line(9,9,15,9);line(12,6,12,12);break;
    case 3:
        circle(12,12,10);painter.setBrush(QColor(deckColors.at(slot)));circle(12,12,4);break;
    case 4:
        line(6,5,18,5);line(6,5,3,8);line(3,8,1,18);line(1,18,4,20);line(4,20,8,16);line(8,16,16,16);line(16,16,20,20);line(20,20,23,18);line(23,18,21,8);line(21,8,18,5);
        line(6,11,10,11);line(8,9,8,13);painter.drawPoint(15,12);painter.drawPoint(18,9);break;
    case 5:
        painter.drawRoundedRect(QRectF(2,4,20,14),4,4);line(7,18,7,22);line(7,22,12,18);
        for(int x:{7,12,17})painter.drawPoint(x,11);break;
    case 6:
        painter.drawRoundedRect(QRectF(3,9,15,11),4,4);
        painter.drawArc(QRectF(14,10,8,7),-90*16,180*16);
        for(int x:{6,10,14}){line(x,6,x+1,4);line(x+1,4,x,2);}line(2,22,19,22);break;
    case 7:
        line(2,22,7,3);line(7,3,22,5);line(22,5,19,15);line(19,15,5,13);line(6,8,20,10);line(12,4,9,13);line(17,5,14,14);break;
    case 8:
        painter.drawArc(QRectF(2,2,20,20),205*16,300*16);
        line(2,9,1,4);line(2,9,7,8);line(10,9,15,12);line(15,12,10,15);line(10,15,10,9);break;
    case 9:
        circle(12,13,9);line(12,13,12,8);line(10,1,14,1);line(12,1,12,4);line(19,6,21,4);break;
    case 10:
        painter.drawEllipse(QRectF(2,16,7,5));painter.drawEllipse(QRectF(14,13,7,5));line(9,18,9,6);line(9,6,21,3);line(21,3,21,15);break;
    case 11:
        painter.drawArc(QRectF(5,4,14,14),0,180*16);line(12,4,12,2);line(5,11,3,18);line(19,11,21,18);line(3,18,21,18);
        painter.drawArc(QRectF(9,16,6,6),180*16,180*16);break;
    }
    painter.end();
    keyBtn->setIcon(QIcon(pix));keyBtn->setIconSize(QSize(62,62));
    keys->addWidget(keyBtn,1+slot/4,slot%4);
    keys->setRowStretch(1+slot/4,1);keys->setColumnStretch(slot%4,1);
    auto *shortcut=new QShortcut(QKeySequence::fromString(prefs->value(keyId+"shortcut").toString(),QKeySequence::PortableText),this);
    if(!registerDeck(slot,keyBtn,shortcut,prefs->value(keyId+"global",false).toBool()))
        feedback->setText(QStringLiteral("Не удалось зарегистрировать глобальное сочетание • ")+keyBtn->text());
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
            if(QStringList{"record","streamStart","streamStop","recordStop","recordPause","bufferStart","bufferStop","camera"}.contains(part))continue;
            if (part == "replay") {
                if (!ReplayBufferActive()) {
                    feedback->setText(QStringLiteral("Включите буфер повтора"));
                    return;
                }
                continue;
            }
            OBSSourceAutoRelease src = obs_get_source_by_uuid(part.section(':',1).toUtf8().constData());
            if(part.count(':')==3){
                auto *scene=obs_scene_from_source(src);
                auto *item=scene?obs_scene_find_sceneitem_by_id(scene,part.section(':',2,2).toLongLong()):nullptr;
                if(!item||QString::fromUtf8(obs_source_get_uuid(obs_sceneitem_get_source(item)))!=part.section(':',3,3)){
                    feedback->setText(QStringLiteral("Выберите источник заново"));return;
                }
            }
            if (!src || (part.startsWith("scene:") && !obs_scene_from_source(src))) {
                feedback->setText(QStringLiteral("Источник недоступен. Проверьте коллекцию сцен."));
                return;
            }
        }
        for (const auto &part : parts) {
            if(part=="streamStart"||part=="streamStop"){
                if(StreamingActive()!=(part=="streamStart"))StreamActionTriggered();
            }else if(part=="recordStop"){
                if(RecordingActive())obs_frontend_recording_stop();
            }else if(part=="recordPause"){
                if(RecordingActive())obs_frontend_recording_pause(!obs_frontend_recording_paused());
            }else if(part=="bufferStart"){
                if(!ReplayBufferActive())obs_frontend_replay_buffer_start();
            }else if(part=="bufferStop"){
                if(ReplayBufferActive())obs_frontend_replay_buffer_stop();
            }else if(part=="camera"){
                if(obs_frontend_virtualcam_active())obs_frontend_stop_virtualcam();
                else obs_frontend_start_virtualcam();
            }else if (part == "record") {
                if (!RecordingActive()) StartRecording();
            } else if (part == "replay") {
                ReplayBufferSave();
            } else {
                OBSSourceAutoRelease src = obs_get_source_by_uuid(part.section(':',1).toUtf8().constData());
                if (!src) return;
                if(part.count(':')==3){
                    auto *item=obs_scene_find_sceneitem_by_id(obs_scene_from_source(src),part.section(':',2,2).toLongLong());
                    if(item)obs_sceneitem_set_visible(item,part.startsWith("visible:")?!obs_sceneitem_visible(item):part.startsWith("show:"));
                }else if (part.startsWith("scene:")) {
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
