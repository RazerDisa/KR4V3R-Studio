// Emergency stop, HUNTER, lowering under speech and levels of scenes. The logic is in MusicLink.hpp.
auto *soundLink=new StudioMusicLink::Engine(musicPrefs,remoteMusic);
StudioMusicLink::engine()=soundLink;
soundLink->host=[this,musicPrefs]()->QString{
    const QUrl direct(musicPrefs->value("queueHost").toString());
    if(!direct.host().isEmpty())return direct.host();
    const auto index=extraBrowserDockNames.indexOf(QStringLiteral("KR4V3R Music"));
    return index>=0&&index<extraBrowserDockTargets.size()?QUrl(extraBrowserDockTargets.at(index)).host():QString();
};
soundLink->linked=[remoteMusic](){return remoteMusic->property("direct").toBool();};
soundLink->save=[this](){SaveProject();};
soundLink->tell=[this](QString text){statusBar()->showMessage(text,8000);};
// The number of the VOD track, or 0 when OBS does not send a separate one.
soundLink->vodTrack=[this]()->int{
    if(QByteArray(config_get_string(activeConfiguration,"Output","Mode"))!="Advanced")
        return config_get_bool(activeConfiguration,"SimpleOutput","VodTrackEnabled")?2:0;
    const int track=int(config_get_int(activeConfiguration,"AdvOut","VodTrackIndex"));
    if(!config_get_bool(activeConfiguration,"AdvOut","VodTrackEnabled")||track==int(config_get_int(activeConfiguration,"AdvOut","TrackIndex")))return 0;
    return track>=1&&track<=6?track:0;
};
// These commands have their own requests: a hanging refresh of the queue must not hold them back.
auto postMusic=[=](QJsonObject data,int timeout,StudioMusicLink::Engine::Answer done){
    const auto host=remoteMusic->property("host").toString();
    QNetworkRequest req{QUrl(host+"/studio/queue")};
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::ManualRedirectPolicy);
    req.setHeader(QNetworkRequest::ContentTypeHeader,"application/json");
    req.setRawHeader("Authorization","Bearer "+tokenMusic->text().toLatin1());
    req.setTransferTimeout(timeout);
    auto *reply=networkMusic->post(req,QJsonDocument(data).toJson(QJsonDocument::Compact));
    QObject::connect(reply,&QNetworkReply::readyRead,reply,[reply](){if(reply->bytesAvailable()>512000)reply->abort();});
    QObject::connect(reply,&QNetworkReply::finished,remoteMusic,[reply,done,host,remoteMusic](){
        reply->deleteLater();
        const int http=reply->error()==QNetworkReply::OperationCanceledError?0:reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const bool same=remoteMusic->property("host").toString()==host&&remoteMusic->property("direct").toBool();
        done(same?http:0,same?QJsonDocument::fromJson(reply->readAll()).object():QJsonObject());
    });
};
auto urgentMusic=[=](QString op,QJsonObject extra,int timeout,StudioMusicLink::Engine::Answer done){
    const auto host=remoteMusic->property("host").toString();
    auto channel=remoteMusic->property("channel").toString();
    const auto known=musicPrefs->value("queueChannel").toString();
    if(channel.isEmpty()&&known.section('|',0,0)==host)channel=known.section('|',1);
    auto run=[=](QString login){
        QJsonObject data{{"op",op},{"channel",login},{"uid",remoteMusic->property("track").toString()}};
        for(auto it=extra.begin();it!=extra.end();++it)data[it.key()]=QJsonValue(it.value());
        postMusic(data,timeout,[=](int http,const QJsonObject &answer){
            // The login of the channel may have changed: the next attempt asks for it again.
            if(http==400&&musicPrefs->contains("queueChannel")){musicPrefs->remove("queueChannel");remoteMusic->setProperty("channel",QString());}
            if(http==200&&op!="duck"&&answer.value("items").isArray())renderQueue(answer);
            done(http,answer);
        });
    };
    if(!channel.isEmpty()){run(channel);return;}
    // Studio has just started and has not seen the queue yet.
    postMusic({{"op","state"}},timeout,[=](int http,const QJsonObject &answer){
        const auto login=answer.value("channel").toString();
        if(http!=200||login.isEmpty()){done(http==200?0:http,answer);return;}
        musicPrefs->setValue("queueChannel",host+"|"+login);run(login);
    });
};
soundLink->send=[urgentMusic](QString op,QJsonObject extra,StudioMusicLink::Engine::Answer done){urgentMusic(op,extra,4500,done);};
soundLink->refused=[soundLink,remoteMusic](QString text){
    // The server is there and does not release the stop. Only the streamer may decide to play anyway.
    if(remoteMusic->findChild<QMessageBox *>("StudioMusicRefused"))return;
    auto *box=new QMessageBox(QMessageBox::Warning,QStringLiteral("Музыка"),QStringLiteral("Сервер не снял аварийную остановку: %1\n\nВключить звук в Studio всё равно?").arg(text),QMessageBox::Yes|QMessageBox::No,remoteMusic);
    box->setObjectName("StudioMusicRefused");box->setAttribute(Qt::WA_DeleteOnClose);box->setTextFormat(Qt::PlainText);box->setDefaultButton(QMessageBox::No);
    QObject::connect(box,&QMessageBox::finished,soundLink,[soundLink](int answer){if(answer==QMessageBox::Yes)soundLink->sound();});
    box->open();
};
StudioMusicLink::command()=[soundLink](QString op)->QString{
    if(op=="stop")soundLink->halt();else if(op=="resume")soundLink->resume();
    return {};
};
// The hotkey of OBS presses this.
auto *haltAction=new QAction(qApp);haltAction->setObjectName("StudioMusicStop");
connect(remoteMusic,&QObject::destroyed,haltAction,&QObject::deleteLater);
connect(haltAction,&QAction::triggered,soundLink,[soundLink](){soundLink->halt();});

// HUNTER: what is wrong with a song and when it sounds.
auto *hunterAction=new QAction(remoteMusic);hunterAction->setObjectName("StudioMusicHunter"); // data: uid, empty is the current song
connect(hunterAction,&QAction::triggered,remoteMusic,[=](){
    const auto wanted=hunterAction->data().toString();hunterAction->setData(QVariant());
    if(auto *open=remoteMusic->findChild<QDialog *>("MusicHunter"))open->close();
    auto *box=new QDialog(remoteMusic);box->setObjectName("MusicHunter");box->setAttribute(Qt::WA_DeleteOnClose);box->setAttribute(Qt::WA_StyledBackground);
    box->setWindowTitle(QStringLiteral("Отправить трек в HUNTER"));box->setMinimumWidth(400);
    auto *stack=new QVBoxLayout(box);stack->setContentsMargins(18,16,18,18);stack->setSpacing(10);
    stack->addWidget(StudioMusic::label(QStringLiteral("Отправить трек в HUNTER"),"MusicHead",box));
    auto caption=[&](QString text){stack->addWidget(StudioMusic::label(text,"MusicMuted",box,true));};
    auto *song=new QComboBox(box);song->setObjectName("HunterSong");song->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);song->setMinimumContentsLength(24);
    const auto current=remoteMusic->property("track").toString();
    if(!current.isEmpty())song->addItem(QStringLiteral("Сейчас: ")+remoteMusic->property("title").toString(),current);
    for(const char *list:{"played","queued"})for(const auto entry:remoteMusic->property(list).toJsonArray()){
        const auto row=entry.toObject();const auto id=row.value("uid").toString();
        if(!id.isEmpty()&&song->findData(id)<0)song->addItem((QByteArray(list)=="played"?QStringLiteral("Играл: "):QStringLiteral("В очереди: "))+row.value("title").toString(),id);
    }
    if(const int at=song->findData(wanted);!wanted.isEmpty()&&at>=0)song->setCurrentIndex(at);
    caption(QStringLiteral("Трек"));stack->addWidget(song);
    caption(QStringLiteral("Причина"));
    auto *reasons=new StudioMusic::Flow;stack->addLayout(reasons);
    auto *reason=new QLineEdit(box);reason->setObjectName("HunterReason");reason->setMaxLength(300);reason->setPlaceholderText(QStringLiteral("Выберите выше или напишите свою"));stack->addWidget(reason);
    for(const auto &text:{QStringLiteral("мат"),QStringLiteral("оскорбление"),QStringLiteral("запрещённая тема")}){
        auto *key=StudioMusic::button(text,"plain",box);key->setAutoDefault(false);reasons->addWidget(key);
        connect(key,&QPushButton::clicked,reason,[reason,text](){reason->setText(text);});
    }
    caption(QStringLiteral("Время в треке, например 1:23. Можно оставить пустым."));
    auto *moment=new QLineEdit(box);moment->setObjectName("HunterTime");moment->setMaxLength(8);moment->setFixedWidth(130);stack->addWidget(moment);
    auto place=[=](){
        if(song->currentData().toString()!=current||current.isEmpty()){moment->clear();return;}
        int at=remoteMusic->property("position").toInt();
        if(remoteMusic->property("playing").toBool())at+=int(std::clamp<qint64>(QDateTime::currentSecsSinceEpoch()-remoteMusic->property("updated").toLongLong(),0,20));
        moment->setText(QStringLiteral("%1:%2").arg(at/60).arg(at%60,2,10,QChar('0')));
    };
    place();connect(song,&QComboBox::currentIndexChanged,box,place);
    auto *said=StudioMusic::label(QString(),"MusicMuted",box,true);said->setObjectName("MusicMuted");said->hide();stack->addWidget(said);
    auto *keys=new QHBoxLayout;stack->addLayout(keys);
    auto *post=StudioMusic::button(QStringLiteral("Отправить"),"main",box),*shut=StudioMusic::button(QStringLiteral("Закрыть"),"plain",box);
    post->setObjectName("HunterSend");shut->setAutoDefault(false);keys->addWidget(post,1);keys->addWidget(shut);
    connect(shut,&QPushButton::clicked,box,&QDialog::close);
    auto say=[said,box](QString text){said->setText(text);said->setVisible(!text.isEmpty());box->adjustSize();};
    auto report=std::make_shared<StudioMusicLink::Report>();
    if(!remoteMusic->property("direct").toBool()){post->setEnabled(false);say(QStringLiteral("Сначала подключите сервер музыки на вкладке «Настройки»."));}
    else if(!song->count()){post->setEnabled(false);say(QStringLiteral("Нет трека, который можно отправить."));}
    connect(post,&QPushButton::clicked,box,[=](){
        const auto why=reason->text().trimmed(),when=moment->text().trimmed();
        if(why.isEmpty()){say(QStringLiteral("Выберите или напишите причину."));reason->setFocus();return;}
        if(!StudioMusicLink::timecode(when)){say(QStringLiteral("Время нужно в виде 1:23 или в секундах."));moment->setFocus();return;}
        QJsonObject body{{"uid",song->currentData().toString()},{"reason",why}};
        if(!when.isEmpty())body["timecode"]=when;
        // A repeat after a lost connection keeps the number, so HUNTER does not count it twice.
        body["opId"]=report->number(body);
        post->setEnabled(false);say(QStringLiteral("Отправляю…"));
        const QPointer<QDialog> alive=box;
        urgentMusic("hunterReport",body,15000,[=](int http,const QJsonObject &answer){
            if(!alive)return;
            post->setEnabled(true);
            const auto error=answer.value("error").toString();
            if(http==200&&error.isEmpty()){
                report->done();post->setText(QStringLiteral("Отправить"));
                say(answer.value("feedback").toString(QStringLiteral("Отправлено")));return;
            }
            if(http>0&&!error.isEmpty()){report->done();say(error.left(160));return;}
            post->setText(QStringLiteral("Повторить"));say(QStringLiteral("Нет связи с сервером. Нажмите «Повторить», дважды трек не отправится."));
        });
    });
    box->open();
});

// The stop on the player page: a red key among the others, a red card while the music is stopped.
auto *haltCard=new QFrame(playerPage);haltCard->setObjectName("MusicHalt");haltCard->hide();
qobject_cast<QVBoxLayout *>(playerPage->layout())->insertWidget(0,haltCard);
auto *haltStack=new QVBoxLayout(haltCard);StudioLook::density(haltStack,14,10);
auto *haltTitle=StudioMusic::label(QString(),"MusicHead",haltCard,true);haltStack->addWidget(haltTitle);
auto *haltText=StudioMusic::label(QString(),"MusicMuted",haltCard,true);haltStack->addWidget(haltText);
auto *haltKeys=new StudioMusic::Flow;haltStack->addLayout(haltKeys);
auto *resumeKey=StudioMusic::button(QStringLiteral("▶  Продолжить"),"pill",haltCard);resumeKey->setObjectName("StudioMusicResume");haltKeys->addWidget(resumeKey);
auto *haltHunter=StudioMusic::button(QStringLiteral("⚑  Отправить трек в HUNTER"),"plain",haltCard);haltKeys->addWidget(haltHunter);
auto *haltKey=StudioMusic::button(QStringLiteral("⛔  Аварийная остановка"),"ban",playerPage);haltKey->setObjectName("StudioMusicHaltKey");
haltKey->setToolTip(QStringLiteral("Сразу выключить звук музыки и остановить её на сервере. Заказы сохранятся."));mainKeys->addWidget(haltKey);
auto *hunterKey=StudioMusic::button(QStringLiteral("⚑  В HUNTER"),"plain",playerPage);hunterKey->setToolTip(QStringLiteral("Отправить трек на проверку"));moreKeys->addWidget(hunterKey);
for(auto *key:{haltHunter,hunterKey})connect(key,&QPushButton::clicked,hunterAction,[hunterAction](){hunterAction->setData(QString());hunterAction->trigger();});
connect(haltKey,&QPushButton::clicked,soundLink,[soundLink](){soundLink->halt();});
connect(resumeKey,&QPushButton::clicked,soundLink,[soundLink](){soundLink->resume();});

auto linkCardAt=[settingsLayout,settingsPage](int at,QString title,QString text){
    auto *stack=StudioMusic::card(settingsLayout,settingsPage);auto *frame=stack->parentWidget();
    settingsLayout->removeWidget(frame);settingsLayout->insertWidget(at,frame);
    stack->addWidget(StudioMusic::label(title,"MusicHead",settingsPage));
    stack->addWidget(StudioMusic::label(text,"MusicMuted",settingsPage,true));return stack;
};
auto *keyStack=linkCardAt(1,QStringLiteral("Аварийная остановка"),QStringLiteral("Клавиша работает из любой игры и при свёрнутой Studio. Назначьте её в настройках OBS, раздел «Горячие клавиши», строка «Музыка: аварийная остановка»."));
auto *keyOpen=StudioMusic::button(QStringLiteral("Открыть настройки OBS"),"plain",settingsPage);keyStack->addWidget(keyOpen,0,Qt::AlignLeft);
connect(keyOpen,&QPushButton::clicked,this,[this](){on_action_Settings_triggered();});

auto *duckStack=linkCardAt(2,QStringLiteral("Приглушение музыки"),QStringLiteral("Музыка плавно становится тише, пока звучит отмеченный источник, и возвращается через секунду. Ползунки громкости при этом не двигаются."));
auto *duckOn=new QCheckBox(QStringLiteral("Приглушать музыку"),settingsPage);duckOn->setObjectName("MusicDuckOn");duckOn->setChecked(soundLink->ducking);duckStack->addWidget(duckOn);
auto *duckBody=new QWidget(settingsPage);auto *duckLines=new QVBoxLayout(duckBody);duckLines->setContentsMargins(0,0,0,0);duckLines->setSpacing(8);duckStack->addWidget(duckBody);
auto *duckSources=new QVBoxLayout;duckSources->setSpacing(6);duckLines->addLayout(duckSources);
auto *duckRow=new QHBoxLayout;duckLines->addLayout(duckRow);
duckRow->addWidget(StudioMusic::label(QStringLiteral("Порог микрофона"),"MusicMuted",duckBody));
auto *duckGate=new QSlider(Qt::Horizontal,duckBody);duckGate->setObjectName("MusicDuckGate");duckGate->setRange(-60,-5);duckGate->setValue(soundLink->threshold);duckGate->setAccessibleName(QStringLiteral("Порог микрофона"));duckRow->addWidget(duckGate,1);
auto *duckValue=StudioMusic::label(QStringLiteral("%1 дБ").arg(soundLink->threshold),"MusicMuted",duckBody);duckValue->setMinimumWidth(52);duckRow->addWidget(duckValue);
auto *duckRecord=new QCheckBox(QStringLiteral("Приглушать и в записи"),duckBody);duckRecord->setObjectName("MusicDuckRecord");duckRecord->setChecked(soundLink->recordToo);duckLines->addWidget(duckRecord);
auto *duckNow=StudioMusic::label(QString(),"MusicMuted",duckBody,true);duckLines->addWidget(duckNow);
duckBody->setVisible(soundLink->ducking);
connect(duckOn,&QCheckBox::toggled,soundLink,[=](bool on){soundLink->ducking=on;soundLink->listen=0;musicPrefs->setValue("duck/on",on);duckBody->setVisible(on);});
connect(duckGate,&QSlider::valueChanged,soundLink,[=](int db){soundLink->threshold=db;musicPrefs->setValue("duck/threshold",db);duckValue->setText(QStringLiteral("%1 дБ").arg(db));});
connect(duckRecord,&QCheckBox::toggled,soundLink,[=](bool on){soundLink->recordToo=on;musicPrefs->setValue("duck/record",on);});

auto *sceneStack=linkCardAt(3,QStringLiteral("Громкость по сценам"),QStringLiteral("У отмеченной сцены своя громкость музыки: в наушниках, у зрителей и в записи. Если сдвинуть ползунок вручную, он останется до следующей смены сцены."));
auto *sceneOn=new QCheckBox(QStringLiteral("Менять громкость вместе со сценой"),settingsPage);sceneOn->setObjectName("MusicScenesOn");sceneOn->setChecked(soundLink->profiles);sceneStack->addWidget(sceneOn);
auto *sceneBody=new QWidget(settingsPage);auto *sceneGrid=new QGridLayout(sceneBody);sceneGrid->setContentsMargins(0,0,0,0);sceneGrid->setSpacing(6);sceneGrid->setColumnStretch(0,1);sceneStack->addWidget(sceneBody);
sceneBody->setVisible(soundLink->profiles);
connect(sceneOn,&QCheckBox::toggled,soundLink,[=](bool on){soundLink->profiles=on;musicPrefs->setValue("scenes/on",on);sceneBody->setVisible(on);});
// The lists are built again only when the scenes or the sources have changed.
auto syncSoundLists=[=](){
    QStringList mark;
    const auto voices=soundLink->voices();
    for(const auto &src:voices)mark<<QString::fromUtf8(obs_source_get_uuid(src))<<QString::fromUtf8(obs_source_get_name(src));
    if(duckBody->property("mark").toStringList()!=mark||!duckSources->count()){
        duckBody->setProperty("mark",mark);
        while(auto *item=duckSources->takeAt(0)){if(auto *old=item->widget()){old->hide();old->deleteLater();}delete item;}
        for(const auto &src:voices){
            const auto id=QString::fromUtf8(obs_source_get_uuid(src));
            auto *box=new QCheckBox(QString::fromUtf8(obs_source_get_name(src)).left(60).replace("&","&&"),duckBody);box->setObjectName("MusicDuckSource");box->setProperty("source",id);
            box->setChecked(soundLink->listens(src));duckSources->addWidget(box);
            connect(box,&QCheckBox::toggled,soundLink,[=](bool on){musicPrefs->setValue("duckSources/"+id,on);soundLink->listen=0;});
        }
        if(voices.isEmpty())duckSources->addWidget(StudioMusic::label(QStringLiteral("Добавьте на сцену микрофон, озвучку или алерты, и они появятся здесь."),"MusicMuted",duckBody,true));
    }
    mark.clear();
    obs_frontend_source_list scenes{};obs_frontend_get_scenes(&scenes);
    for(size_t i=0;i<scenes.sources.num;++i)mark<<QString::fromUtf8(obs_source_get_uuid(scenes.sources.array[i]))<<QString::fromUtf8(obs_source_get_name(scenes.sources.array[i]));
    obs_frontend_source_list_free(&scenes);
    if(sceneBody->property("mark").toStringList()==mark)return;
    sceneBody->setProperty("mark",mark);
    while(auto *item=sceneGrid->takeAt(0)){if(auto *old=item->widget()){old->hide();old->deleteLater();}delete item;}
    for(int i=0;i<3;++i)sceneGrid->addWidget(StudioMusic::label(musicRoutes.at(i),"MusicMuted",sceneBody),0,i+1);
    for(int i=0;i+1<mark.size();i+=2){
        const auto id=mark.at(i);const int line=i/2+1;
        const auto known=soundLink->sceneLevels.constFind(id);const bool has=known!=soundLink->sceneLevels.cend();
        auto *box=new QCheckBox(mark.at(i+1).left(60).replace("&","&&"),sceneBody);box->setObjectName("MusicScene");box->setProperty("scene",id);box->setChecked(has);box->setMinimumWidth(60);box->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);box->setToolTip(mark.at(i+1));sceneGrid->addWidget(box,line,0);
        QList<QSpinBox *> spins;
        for(int bus=0;bus<3;++bus){
            auto *spin=new QSpinBox(sceneBody);spin->setRange(0,100);spin->setSuffix("%");spin->setButtonSymbols(QAbstractSpinBox::NoButtons);spin->setAlignment(Qt::AlignCenter);spin->setFixedWidth(66);
            spin->setKeyboardTracking(false);spin->setAccessibleName(mark.at(i+1)+" "+musicRoutes.at(bus));spin->setEnabled(has);if(has)spin->setValue(known.value()[size_t(bus)]);
            sceneGrid->addWidget(spin,line,bus+1);spins.append(spin);
        }
        auto store=[soundLink,spins,box,id](){
            if(box->isChecked())soundLink->setScene(id,StudioMusicLink::Levels{spins.at(0)->value(),spins.at(1)->value(),spins.at(2)->value()});else soundLink->setScene(id,std::nullopt);
        };
        connect(box,&QCheckBox::toggled,soundLink,[=](bool on){
            // The scene starts with the volume that is heard now.
            StudioMusicLink::Levels now{15,60,0};
            if(on&&!soundLink->found.isEmpty())now=StudioMusicLink::Engine::gains(soundLink->found.first());
            for(int bus=0;bus<3;++bus){const QSignalBlocker block(spins.at(bus));spins.at(bus)->setEnabled(on);if(on)spins.at(bus)->setValue(now[size_t(bus)]);}
            store();
        });
        for(auto *spin:spins)connect(spin,&QSpinBox::valueChanged,soundLink,store);
    }
};
connect(musicTabs,&QButtonGroup::idClicked,soundLink,[syncSoundLists](int id){if(id==4)syncSoundLists();});
auto *soundView=new QTimer(remoteMusic);
connect(soundView,&QTimer::timeout,remoteMusic,[=](){
    const auto &stop=soundLink->stop;
    remoteMusic->setProperty("halted",stop.on);
    const auto channel=remoteMusic->property("channel").toString();
    if(!channel.isEmpty()&&remoteMusic->property("synced").toBool())if(const auto pair=remoteMusic->property("host").toString()+"|"+channel;musicPrefs->value("queueChannel").toString()!=pair)musicPrefs->setValue("queueChannel",pair);
    if(!remoteMusic->isVisible())return;
    const int server=remoteMusic->property("emergency").isValid()?remoteMusic->property("emergency").toInt():-1;
    const bool linked=soundLink->linked(),shown=stop.on||(linked&&server==1),back=stop.on&&stop.confirmed&&!stop.wanted&&server==0;
    haltCard->setVisible(shown);haltKey->setVisible(!stop.on);
    if(shown){
        const auto &wrong=soundLink->problem;
        haltTitle->setText(back?QStringLiteral("Музыка продолжилась на сайте"):QStringLiteral("⛔  Музыка аварийно остановлена"));
        haltText->setText(stop.wanted?QStringLiteral("Связь с сервером…"):
            back?QStringLiteral("В Studio звук по-прежнему выключен. Включить его здесь?"):
            !stop.on?QStringLiteral("Её остановили на сайте или в другой Studio. Заказы сохранены."):
            !linked?QStringLiteral("Звук в Studio выключен. Сервер музыки не подключён, остановить трек на нём нельзя."):
            stop.confirmed?(wrong.isEmpty()?QStringLiteral("Звук выключен, трек на паузе, заказы сохранены."):wrong=="-"?QStringLiteral("Нет связи с сервером. Звук пока остаётся выключенным."):wrong):
            wrong.isEmpty()?QStringLiteral("Звук в Studio выключен. Останавливаю трек на сервере…"):
            wrong=="-"?QStringLiteral("Звук в Studio выключен. Нет связи с сервером, повторяю каждые 5 секунд."):QStringLiteral("Звук в Studio выключен. Ответ сервера: ")+wrong);
        resumeKey->setText(back?QStringLiteral("🔊  Включить звук"):QStringLiteral("▶  Продолжить"));resumeKey->setEnabled(!stop.wanted);
    }
    if(!settingsPage->isVisible())return;
    syncSoundLists();
    if(duckBody->isVisible()){
        const bool away=soundLink->found.isEmpty();
        duckNow->setText((soundLink->low?QStringLiteral("Сейчас тише: ")+soundLink->heard.join(", ")+". ":QStringLiteral("Сейчас обычная громкость. "))+
            QStringLiteral("При звуке остаётся %1%, меняется в правилах заказов.").arg(soundLink->level)+
            (!away?QString():!soundLink->farNote.isEmpty()?QStringLiteral("\nПлеер на другом ПК: ")+soundLink->farNote:QStringLiteral("\nПлеера в этой Studio нет, музыку приглушает сервер.")));
    }
});
soundView->start(250);
QTimer::singleShot(0,soundLink,[soundLink](){soundLink->begin();});
