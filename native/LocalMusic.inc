{
    auto *box=new QWidget(musicBody);
    musicLayout->insertWidget(2,box);
    auto *layout=new QVBoxLayout(box);
    auto *player=new StudioLibrary::Player(box);
    auto settle=[](QJsonObject m,bool refund){
        if(!m["automatic"].toBool())return;
        m["refund"]=refund;
        StudioEngine::automation().call("musicSettle",m);
    };
    auto finish=[player,settle](){
        if(player->pending.isEmpty())return;
        settle(player->pending,!player->audible.load());player->pending={};
    };
    auto *status=new QLabel(box);
    status->setTextFormat(Qt::PlainText);status->setWordWrap(true);
    auto *files=new QListWidget(box), *queue=new QListWidget(box);
    files->setMinimumHeight(100);queue->setMinimumHeight(80);
    queue->setDragDropMode(QAbstractItemView::InternalMove);
    auto button=[box](QLayout *row,QString text,auto fn){
        auto *b=new QPushButton(text,box);row->addWidget(b);
        QObject::connect(b,&QPushButton::clicked,box,fn);
    };
    button(layout,QStringLiteral("Добавить звук на сцены"),[this,pickStudioScenes,reloadStudio,musicPrefs,status](){
        auto scenes=pickStudioScenes(QStringLiteral("Моя музыка"));
        if(scenes.empty())return;
        OBSSourceAutoRelease src=StudioLibrary::lookup(musicPrefs);
        if(!src){
            src=obs_source_create("kr4v3r_library","KR4V3R Music (Local)",nullptr,nullptr);
            if(!src){status->setText(QStringLiteral("Источник недоступен"));return;}
            obs_source_set_audio_mixers(src,3);
            studio_set_gain(src,0,15);studio_set_gain(src,1,60);studio_set_gain(src,2,0);
        }
        int count=0;
        for(auto &scene:scenes){
            if(auto *item=obs_scene_find_source_recursive(scene,obs_source_get_name(src)))obs_sceneitem_set_visible(item,true);
            else if(!obs_scene_add(scene,src))continue;
            ++count;
        }
        if(count)musicPrefs->setValue("library/source",QString::fromUtf8(obs_source_get_uuid(src)));
        status->setText(QStringLiteral("Сцен со звуком: %1").arg(count));
        reloadStudio();SaveProject();
    });
    auto add=[](QListWidget *list,QString path,QString viewer){
        auto *item=new QListWidgetItem(QFileInfo(path).completeBaseName()+(viewer.isEmpty()?QString():" • "+viewer),list);
        item->setData(Qt::UserRole,path);item->setToolTip(path);
    };
    for(auto path:musicPrefs->value("library/files").toStringList())add(files,path,{});
    auto libraryPaths=musicPrefs->value("library/files").toStringList();
    for(auto raw:QJsonDocument::fromJson(musicPrefs->value("library/queue").toByteArray()).array()){
        auto record=raw.toObject();
        auto path=record["path"].toString();
        if(!libraryPaths.contains(path)||queue->count()>=100)continue;
        auto order=record["order"].toObject();
        add(queue,path,order["viewer"].toString());
        queue->item(queue->count()-1)->setData(Qt::UserRole+1,QVariant::fromValue(order));
    }
    auto saveQueue=[queue,musicPrefs](){
        QJsonArray rows;
        for(int i=0;i<queue->count();i++){
            auto *item=queue->item(i);
            rows.append(QJsonObject{{"path",item->data(Qt::UserRole).toString()},
                {"order",item->data(Qt::UserRole+1).toJsonObject()}});
        }
        musicPrefs->setValue("library/queue",QJsonDocument(rows).toJson(QJsonDocument::Compact));
    };
    connect(queue->model(),&QAbstractItemModel::rowsInserted,box,saveQueue);
    connect(queue->model(),&QAbstractItemModel::rowsRemoved,box,saveQueue);
    connect(queue->model(),&QAbstractItemModel::rowsMoved,box,saveQueue);
    connect(queue,&QListWidget::itemChanged,box,saveQueue);
    auto *actions=new QHBoxLayout;layout->addLayout(actions);
    button(actions,QStringLiteral("+ Файлы"),[box,files,musicPrefs,add](){
        auto paths=musicPrefs->value("library/files").toStringList();
        for(auto path:QFileDialog::getOpenFileNames(box,QStringLiteral("Ваша музыка"),{}, "Audio (*.mp3 *.wav *.ogg *.flac *.m4a *.opus)")){
            if(paths.contains(path,Qt::CaseInsensitive)||!QFileInfo(path).isFile())continue;
            paths<<path;add(files,path,{});
        }
        musicPrefs->setValue("library/files",paths);
    });
    auto removeOrder=[queue,settle](int row){
        auto *item=queue->takeItem(row);if(!item)return;
        settle(item->data(Qt::UserRole+1).toJsonObject(),true);delete item;
    };
    button(actions,QStringLiteral("Убрать"),[files,musicPrefs,queue,removeOrder](){
        int row=files->currentRow();if(row<0)return;
        auto paths=musicPrefs->value("library/files").toStringList();
        for(int i=queue->count()-1;i>=0;--i)
            if(queue->item(i)->data(Qt::UserRole).toString()==paths.value(row))removeOrder(i);
        paths.removeAt(row);delete files->takeItem(row);musicPrefs->setValue("library/files",paths);
    });
    layout->addWidget(files);
    auto enqueue=[queue,add,status](QListWidgetItem *item,QString viewer){
        if(!item)return;
        if(queue->count()>=100){status->setText(QStringLiteral("Очередь заполнена"));return;}
        add(queue,item->data(Qt::UserRole).toString(),viewer);
    };
    auto *requests=new QHBoxLayout;layout->addLayout(requests);
    button(requests,QStringLiteral("В очередь"),[files,enqueue](){enqueue(files->currentItem(),{});});
    button(requests,QStringLiteral("Убрать из очереди"),[queue,removeOrder](){removeOrder(queue->currentRow());});
    layout->addWidget(queue);
    layout->addWidget(status);
    auto next=[queue,musicPrefs,player,status,finish](){
        finish();
        player->stop();
        if(!queue->count()){status->setText(QStringLiteral("Очередь пуста"));return;}
        if(!player->play(musicPrefs,queue->item(0)->data(Qt::UserRole).toString())){
            status->setText(QStringLiteral("Проверьте файл и добавьте звук на сцену"));return;
        }
        player->pending=queue->item(0)->data(Qt::UserRole+1).toJsonObject();
        delete queue->takeItem(0);
    };
    auto *bar=new QSlider(Qt::Horizontal,box);layout->addWidget(bar);
    bar->setRange(0,1000);
    connect(bar,&QSlider::sliderReleased,box,[bar,player](){
        if(player->decoder)obs_source_media_set_time(player->decoder,obs_source_media_get_duration(player->decoder)*bar->value()/1000);
    });
    auto *controls=new QHBoxLayout;layout->addLayout(controls);
    button(controls,QStringLiteral("Старт / пауза"),[player,next,enqueue,files,queue](){
        if(!player->decoder){if(!queue->count())enqueue(files->currentItem(),{});next();return;}
        obs_source_media_play_pause(player->decoder,obs_source_media_get_state(player->decoder)!=OBS_MEDIA_STATE_PAUSED);
    });
    button(controls,QStringLiteral("Далее"),next);
    button(controls,QStringLiteral("Стоп"),[player,status,finish](){finish();player->stop();status->clear();});
    auto *timer=new QTimer(box);
    connect(timer,&QTimer::timeout,box,[player,next,status,bar,finish](){
        if(player->audible.load())finish();
        auto *d=player->decoder;if(!d)return;
        auto state=obs_source_media_get_state(d);
        if(obs_source_removed(player->target)||state==OBS_MEDIA_STATE_ERROR){
            finish();player->stop();status->setText(QStringLiteral("Проверьте источник и аудиофайл"));return;
        }
        if(state==OBS_MEDIA_STATE_ENDED){next();return;}
        auto duration=obs_source_media_get_duration(d);
        if(!bar->isSliderDown()&&duration>0)bar->setValue(int(1000*obs_source_media_get_time(d)/duration));
        status->setText(player->title+(!obs_source_active(player->target)?QStringLiteral(" • вне сцены"):
            state==OBS_MEDIA_STATE_PAUSED?QStringLiteral(" • пауза"):QString()));
    });
    timer->start(350);
    auto *enabled=new QCheckBox(QStringLiteral("Заказы за баллы Twitch"),box);
    auto *reward=new QLineEdit(musicPrefs->value("library/reward").toString(),box);
    reward->setPlaceholderText(QStringLiteral("Точное название награды"));
    auto *notice=new QLabel(QStringLiteral("Включи заказы и заново авторизуй автоматизацию Twitch. Для старых наград возврат и подтверждение вручную."),box);
    notice->setTextFormat(Qt::PlainText);notice->setWordWrap(true);
    layout->addWidget(enabled);layout->addWidget(reward);layout->addWidget(notice);
    enabled->setChecked(StudioEngine::automation().prefs.value("music/readRewards",false).toBool());
    connect(enabled,&QCheckBox::toggled,box,[](bool on){StudioEngine::automation().prefs.setValue("music/readRewards",on);});
    connect(reward,&QLineEdit::textChanged,box,[musicPrefs](QString text){musicPrefs->setValue("library/reward",text.trimmed());});
    auto *manage=new QCheckBox(QStringLiteral("Автовозврат для награды Studio"),box);
    manage->setChecked(StudioEngine::automation().prefs.value("music/manage",false).toBool());
    layout->addWidget(manage);
    connect(manage,&QCheckBox::toggled,box,[](bool on){StudioEngine::automation().prefs.setValue("music/manage",on);});
    button(layout,QStringLiteral("Создать награду Twitch…"),[box,reward,enabled,manage,notice](){
        auto &runtime=StudioEngine::automation();
        if(!enabled->isChecked()||!manage->isChecked()||!runtime.grants.contains("channel:manage:redemptions")){
            notice->setText(QStringLiteral("Включите заказы и автовозврат, затем заново авторизуйте автоматизацию Twitch."));return;
        }
        auto title=reward->text().trimmed();
        if(title.isEmpty()||title.size()>45){notice->setText(QStringLiteral("Введите название награды до 45 символов"));return;}
        bool ok=false;
        int cost=QInputDialog::getInt(box,"Twitch",QStringLiteral("Создать награду «%1». Цена в баллах").arg(title),100,1,1000000,1,&ok);
        if(ok)runtime.call("musicCreate",{{"text",title},{"cost",cost}});
    });
    auto *blocked=new QLineEdit(musicPrefs->value("library/blocked").toString(),box);
    blocked->setPlaceholderText(QStringLiteral("Заблокированные логины через запятую"));
    layout->addWidget(blocked);
    connect(blocked,&QLineEdit::textChanged,box,[musicPrefs](QString v){musicPrefs->setValue("library/blocked",v);});
    auto *limits=new QFormLayout;layout->addLayout(limits);
    auto limit=[limits,box,musicPrefs](QString key,QString label,int initial,int maximum){
        auto *spin=new QSpinBox(box);spin->setRange(1,maximum);
        spin->setValue(musicPrefs->value(key,initial).toInt());limits->addRow(label,spin);
        QObject::connect(spin,&QSpinBox::valueChanged,box,[musicPrefs,key](int n){musicPrefs->setValue(key,n);});
        return spin;
    };
    auto *capacity=limit("library/capacity",QStringLiteral("Заказов в очереди"),100,100);
    auto *perViewer=limit("library/perViewer",QStringLiteral("От одного зрителя"),3,100);
    auto *history=new QListWidget(box);history->setMinimumHeight(88);layout->addWidget(history);
    auto logOrder=[history](QString line){
        history->insertItem(0,QTime::currentTime().toString("HH:mm")+" • "+line);
        if(history->count()>100)delete history->takeItem(100);
    };
    StudioEngine::automation().musicRequest=[providerBox,files,enabled,reward,enqueue,notice,manage,musicPrefs,
        blocked,capacity,perViewer,queue,logOrder,settle](QJsonObject m){
        if(m.contains("failed")){
            logOrder(QStringLiteral("Ошибка Twitch %1 • %2. Проверьте награды вручную.").arg(m["status"].toInt()).arg(m["tag"].toString()));return;
        }
        if(m["done"]=="musicCreate"){
            musicPrefs->setValue("library/managedId",m["rewardId"].toString());
            reward->setText(m["title"].toString());notice->setText(QStringLiteral("Награда создана. Автовозврат доступен."));return;
        }
        if(m["done"]=="musicSettle"){
            logOrder(m["tag"].toString()+(m["refund"].toBool()?QStringLiteral(" • баллы возвращены"):QStringLiteral(" • подтверждено")));return;
        }
        if(providerBox->currentIndex()!=4||!enabled->isChecked()||reward->text().trimmed().isEmpty()
            ||reward->text().trimmed()!=m["rewardName"].toString())return;
        auto id=m["requestId"].toString(),viewer=m["viewer"].toString().toLower();
        auto seen=musicPrefs->value("library/seen").toStringList();
        if(id.isEmpty()||seen.contains(id))return;
        seen.prepend(id);musicPrefs->setValue("library/seen",seen.mid(0,512));
        const bool automatic=manage->isChecked()&&!m["rewardId"].toString().isEmpty()&&
            musicPrefs->value("library/managedId").toString()==m["rewardId"].toString();
        m["automatic"]=automatic;m["tag"]=viewer+" • "+m["localSong"].toString().left(60);
        auto matches=files->findItems(m["localSong"].toString(),Qt::MatchFixedString);
        int owned=0;bool duplicate=false;
        for(int i=0;i<queue->count();i++){
            auto *entry=queue->item(i);
            if(entry->data(Qt::UserRole+1).toJsonObject()["viewer"].toString().toLower()==viewer)++owned;
            if(matches.size()==1&&entry->data(Qt::UserRole)==matches.first()->data(Qt::UserRole))duplicate=true;
        }
        QString reason;
        if(blocked->text().toLower().split(QRegularExpression("[,;\\s]+")).contains(viewer))reason=QStringLiteral("блокировка");
        else if(queue->count()>=capacity->value()||owned>=perViewer->value())reason=QStringLiteral("лимит очереди");
        else if(duplicate)reason=QStringLiteral("уже в очереди");
        else if(matches.size()!=1||!QFileInfo(matches.first()->data(Qt::UserRole).toString()).isFile())reason=QStringLiteral("проверьте название");
        if(!reason.isEmpty()){
            logOrder(m["tag"].toString()+" • "+reason+(automatic?QString():QStringLiteral(" • возврат вручную")));
            settle(m,true);return;
        }
        enqueue(matches.first(),viewer);
        queue->item(queue->count()-1)->setData(Qt::UserRole+1,QVariant::fromValue(m));
        logOrder(m["tag"].toString()+(automatic?QStringLiteral(" • в очереди"):QStringLiteral(" • подтверждение вручную")));
    };
    connect(box,&QObject::destroyed,qApp,[](){StudioEngine::automation().musicRequest={};});
    auto showLocal=[box,player,playerBtn,webPanel,finish](int idx){
        box->setVisible(idx==4);playerBtn->setVisible(idx!=4);webPanel->setVisible(idx!=4);
        if(idx!=4){finish();player->stop();}
    };
    connect(providerBox,&QComboBox::currentIndexChanged,box,showLocal);
    showLocal(providerBox->currentIndex());
}
