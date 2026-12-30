{
    auto *box=new QWidget(musicBody);
    musicLayout->insertWidget(2,box);
    auto *layout=new QVBoxLayout(box);
    auto *player=new StudioLibrary::Player(box);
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
    auto *actions=new QHBoxLayout;layout->addLayout(actions);
    button(actions,QStringLiteral("+ Файлы"),[box,files,musicPrefs,add](){
        auto paths=musicPrefs->value("library/files").toStringList();
        for(auto path:QFileDialog::getOpenFileNames(box,QStringLiteral("Ваша музыка"),{}, "Audio (*.mp3 *.wav *.ogg *.flac *.m4a *.opus)")){
            if(paths.contains(path,Qt::CaseInsensitive)||!QFileInfo(path).isFile())continue;
            paths<<path;add(files,path,{});
        }
        musicPrefs->setValue("library/files",paths);
    });
    button(actions,QStringLiteral("Убрать"),[files,musicPrefs,queue](){
        int row=files->currentRow();if(row<0)return;
        auto paths=musicPrefs->value("library/files").toStringList();
        for(int i=queue->count()-1;i>=0;--i)
            if(queue->item(i)->data(Qt::UserRole).toString()==paths.value(row))delete queue->takeItem(i);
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
    button(requests,QStringLiteral("Убрать из очереди"),[queue](){delete queue->takeItem(queue->currentRow());});
    layout->addWidget(queue);
    layout->addWidget(status);
    auto next=[queue,musicPrefs,player,status](){
        player->stop();
        if(!queue->count()){status->setText(QStringLiteral("Очередь пуста"));return;}
        if(!player->play(musicPrefs,queue->item(0)->data(Qt::UserRole).toString())){
            status->setText(QStringLiteral("Проверьте файл и добавьте звук на сцену"));return;
        }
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
    button(controls,QStringLiteral("Стоп"),[player,status](){player->stop();status->clear();});
    auto *timer=new QTimer(box);
    connect(timer,&QTimer::timeout,box,[player,next,status,bar](){
        auto *d=player->decoder;if(!d)return;
        auto state=obs_source_media_get_state(d);
        if(obs_source_removed(player->target)||state==OBS_MEDIA_STATE_ERROR){
            player->stop();status->setText(QStringLiteral("Проверьте источник и аудиофайл"));return;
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
    auto *notice=new QLabel(QStringLiteral("Включи заказы и заново авторизуй автоматизацию Twitch. Подтверждение и возврат баллов вручную в Twitch."),box);
    notice->setTextFormat(Qt::PlainText);notice->setWordWrap(true);
    layout->addWidget(enabled);layout->addWidget(reward);layout->addWidget(notice);
    enabled->setChecked(StudioEngine::automation().prefs.value("music/readRewards",false).toBool());
    connect(enabled,&QCheckBox::toggled,box,[](bool on){StudioEngine::automation().prefs.setValue("music/readRewards",on);});
    connect(reward,&QLineEdit::textChanged,box,[musicPrefs](QString text){musicPrefs->setValue("library/reward",text.trimmed());});
    StudioEngine::automation().musicRequest=[providerBox,files,enabled,reward,enqueue,notice](QJsonObject m){
        if(providerBox->currentIndex()!=4||!enabled->isChecked()||reward->text().trimmed().isEmpty()
            ||reward->text().trimmed()!=m["rewardName"].toString())return;
        auto matches=files->findItems(m["localSong"].toString(),Qt::MatchFixedString);
        if(matches.size()==1){enqueue(matches.first(),m["viewer"].toString());notice->setText(QStringLiteral("Заказ: ")+matches.first()->text());}
        else notice->setText(QStringLiteral("Нет однозначного совпадения. Проверьте награду: ")+m["localSong"].toString());
    };
    connect(box,&QObject::destroyed,qApp,[](){StudioEngine::automation().musicRequest={};});
    auto showLocal=[box,player,playerBtn,webPanel](int idx){
        box->setVisible(idx==4);playerBtn->setVisible(idx!=4);webPanel->setVisible(idx!=4);
        if(idx!=4)player->stop();
    };
    connect(providerBox,&QComboBox::currentIndexChanged,box,showLocal);
    showLocal(providerBox->currentIndex());
}
