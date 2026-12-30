{
    // Own files. The page has the same layout as KR4V3R Music: tabs, player with the queue, volumes and tracks.
    auto *box=new QWidget(musicBody);box->setObjectName("StudioLibrary");
    musicLayout->insertWidget(2,box);
    auto *layout=new QVBoxLayout(box);layout->setContentsMargins(0,0,0,0);layout->setSpacing(12);
    auto *tabs=new QGridLayout;tabs->setSpacing(4);layout->addLayout(tabs);
    auto *group=new QButtonGroup(box);
    auto *status=StudioMusic::label(QString(),"MusicMuted",box,true);status->hide();layout->addWidget(status);
    auto say=[status](QString text){status->setText(text);status->setVisible(!text.isEmpty());};
    QList<QWidget *> views;
    for(const auto &title:{QStringLiteral("Плеер"),QStringLiteral("История"),QStringLiteral("Заказы")}){
        auto *tab=StudioMusic::button(title,"tab",box);tab->setCheckable(true);tab->setChecked(views.isEmpty());
        tab->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);group->addButton(tab,int(views.size()));tabs->addWidget(tab,0,tabs->count());
        auto *view=new QWidget(box);auto *stack=new QVBoxLayout(view);stack->setContentsMargins(0,0,0,0);stack->setSpacing(12);
        view->setVisible(views.isEmpty());layout->addWidget(view);views.append(view);
    }
    StudioLook::tabs(musicScroll->viewport(),tabs);
    connect(group,&QButtonGroup::idClicked,box,[views](int id){for(int i=0;i<views.size();++i)views.at(i)->setVisible(i==id);});
    auto *page=views.at(0);
    auto *folds=new QBoxLayout(QBoxLayout::LeftToRight);folds->setSpacing(12);
    qobject_cast<QVBoxLayout *>(page->layout())->addLayout(folds);
    auto *left=new QVBoxLayout,*right=new QVBoxLayout;left->setSpacing(12);right->setSpacing(12);
    folds->addLayout(left,2);folds->addLayout(right,1);
    auto *nowPlaying=new QHBoxLayout;nowPlaying->setSpacing(20);left->addLayout(nowPlaying);
    auto *art=new QLabel(page);nowPlaying->addWidget(art,0,Qt::AlignTop);
    auto *info=new QVBoxLayout;info->setSpacing(7);nowPlaying->addLayout(info,1);
    auto *badge=StudioMusic::label(QStringLiteral("Тишина"),"MusicBadge",page);badge->setProperty("quiet",true);info->addWidget(badge,0,Qt::AlignLeft);
    auto *heading=StudioMusic::label(QStringLiteral("Нет трека"),"MusicTitle",page,true);heading->setMinimumWidth(60);info->addWidget(heading);
    auto *artist=StudioMusic::label(QString(),"MusicArtist",page,true);artist->setMinimumWidth(60);artist->hide();info->addWidget(artist);
    auto *owner=StudioMusic::label(QString(),"MusicMuted",page,true);owner->hide();info->addWidget(owner);
    auto *controls=new StudioMusic::Flow;info->addLayout(controls);
    auto *line=new QHBoxLayout;info->addLayout(line);info->addStretch();
    auto *bar=new QSlider(Qt::Horizontal,page);bar->setRange(0,1000);bar->setEnabled(false);bar->setAccessibleName(QStringLiteral("Позиция трека"));
    auto *clock=StudioMusic::label(QStringLiteral("— / —"),"MusicMuted",page);line->addWidget(bar,1);line->addWidget(clock);
    auto *queueStack=StudioMusic::card(left,page);
    auto *queueRow=new QHBoxLayout;queueStack->addLayout(queueRow);
    auto *queueLabel=StudioMusic::label(QStringLiteral("Очередь"),"MusicHead",page);queueRow->addWidget(queueLabel);queueRow->addStretch();
    auto *queueView=StudioMusic::list(page);queueView->setObjectName("StudioLibraryQueue");queueStack->addWidget(queueView);
    auto *soundCard=StudioMusic::card(left,page,"MusicCardStudio");
    soundCard->addWidget(StudioMusic::label(QStringLiteral("KR4V3R Studio   ·   Сцены и звук"),"MusicAccent",page));
    auto *soundKeys=new StudioMusic::Flow;soundCard->addLayout(soundKeys);
    soundCard->addWidget(StudioMusic::label(QStringLiteral("Музыка звучит на стриме, пока её источник есть в активной сцене."),"MusicMuted",page,true));
    left->addStretch(1);
    addVolumes(right,page,[providerBox,musicPrefs]()->obs_source_t *{return providerBox->currentIndex()==4?StudioLibrary::lookup(musicPrefs):nullptr;},
        QStringLiteral("Добавьте звук на сцены, и громкость появится здесь"));
    auto *trackStack=StudioMusic::card(right,page);right->addStretch(1);
    auto *trackRow=new QHBoxLayout;trackStack->addLayout(trackRow);
    auto *trackLabel=StudioMusic::label(QStringLiteral("Мои треки"),"MusicHead",page);trackRow->addWidget(trackLabel);trackRow->addStretch();
    trackStack->addWidget(StudioMusic::label(QStringLiteral("Свои файлы, без сервера. Зритель заказывает трек точным названием файла без расширения."),"MusicMuted",page,true));
    auto *search=new QLineEdit(page);search->setPlaceholderText(QStringLiteral("Найти трек"));search->setClearButtonEnabled(true);trackStack->addWidget(search);
    auto *trackView=StudioMusic::list(page);trackView->setObjectName("StudioLibraryTracks");trackStack->addWidget(trackView);
    auto *trackMore=StudioMusic::label(QString(),"MusicMuted",page,true);trackMore->hide();trackStack->addWidget(trackMore);
    auto fitLibrary=[folds,art](int width){
        folds->setSpacing(StudioLook::metric(12,16,8));
        folds->setDirection(width>=StudioLook::metric(820,890,790)?QBoxLayout::LeftToRight:QBoxLayout::TopToBottom);
        const int side=width>=640?StudioLook::metric(168,200,116):width>=460?StudioLook::metric(116,130,92):78;
        if(art->width()==side&&!art->pixmap().isNull())return;
        art->setFixedSize(side,side);art->setPixmap(StudioMusic::cover({},side));
    };
    fitLibrary(musicScroll->viewport()->width());
    musicScroll->sized=[fitMusic,fitLibrary](int width){fitMusic(width);fitLibrary(width);};
    new StudioLook::LayoutWatch(musicScroll->viewport(),musicScroll,musicScroll->sized);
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
    // These two lists hold the data. The page shows them as rows with buttons.
    auto *files=new QListWidget(box), *queue=new QListWidget(box);
    files->hide();queue->hide();
    auto button=[box](QLayout *row,QString text,const char *kind,auto fn){
        auto *b=StudioMusic::button(text,kind,box);row->addWidget(b);
        QObject::connect(b,&QPushButton::clicked,box,fn);return b;
    };
    button(soundKeys,QStringLiteral("Добавить звук на сцены"),"main",[this,pickStudioScenes,reloadStudio,musicPrefs,say](){
        auto scenes=pickStudioScenes(QStringLiteral("Моя музыка"));
        if(scenes.empty())return;
        OBSSourceAutoRelease src=StudioLibrary::lookup(musicPrefs);
        if(!src){
            src=obs_source_create("kr4v3r_library","KR4V3R Music (Local)",nullptr,nullptr);
            if(!src){say(QStringLiteral("Источник недоступен"));return;}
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
        say(QStringLiteral("Сцен со звуком: %1").arg(count));
        reloadStudio();SaveProject();
    });
    button(soundKeys,QStringLiteral("Настроить разделение громкости"),"plain",[this](){if(auto *key=findChild<QToolButton *>("StudioMixerKey"))key->click();});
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
    button(trackRow,QStringLiteral("+ Файлы"),"main",[box,files,musicPrefs,add](){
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
    auto dropTrack=[files,musicPrefs,queue,removeOrder](QString path){
        auto paths=musicPrefs->value("library/files").toStringList();
        const int row=int(paths.indexOf(path));if(row<0)return;
        for(int i=queue->count()-1;i>=0;--i)
            if(queue->item(i)->data(Qt::UserRole).toString()==path)removeOrder(i);
        paths.removeAt(row);delete files->takeItem(row);musicPrefs->setValue("library/files",paths);
    };
    auto enqueue=[queue,add,say](QString path,QString viewer){
        if(path.isEmpty())return;
        if(queue->count()>=100){say(QStringLiteral("Очередь заполнена"));return;}
        add(queue,path,viewer);
    };
    auto next=[queue,musicPrefs,player,say,finish](){
        finish();
        player->stop();
        if(!queue->count()){say(QStringLiteral("Очередь пуста"));return;}
        if(!player->play(musicPrefs,queue->item(0)->data(Qt::UserRole).toString())){
            say(QStringLiteral("Проверьте файл и добавьте звук на сцену"));return;
        }
        player->pending=queue->item(0)->data(Qt::UserRole+1).toJsonObject();
        player->setProperty("viewer",player->pending["viewer"].toString());say({});
        delete queue->takeItem(0);
    };
    auto playNow=[queue,next,player](QString path){
        auto *item=new QListWidgetItem(QFileInfo(path).completeBaseName());
        item->setData(Qt::UserRole,path);queue->insertItem(0,item);next();
        // The track did not start: do not leave it in the queue, or every click would add one more.
        if(!player->decoder)delete queue->takeItem(0);
    };
    connect(bar,&QSlider::sliderReleased,box,[bar,player](){
        if(player->decoder)obs_source_media_set_time(player->decoder,obs_source_media_get_duration(player->decoder)*bar->value()/1000);
    });
    auto *playKey=button(controls,QStringLiteral("▶  Играть"),"pill",[player,next,queue,say](){
        if(!player->decoder){
            if(queue->count())next();
            else say(QStringLiteral("Очередь пуста. Нажмите ▶ или ＋ у трека в списке «Мои треки»."));
            return;
        }
        obs_source_media_play_pause(player->decoder,obs_source_media_get_state(player->decoder)!=OBS_MEDIA_STATE_PAUSED);
    });
    auto *skipKey=button(controls,QStringLiteral("⏭  Далее"),"plain",next);
    auto *stopKey=button(controls,QStringLiteral("⏹  Стоп"),"plain",[player,say,finish](){finish();player->stop();say({});});
    auto *clearKey=button(queueRow,QStringLiteral("Очистить"),"danger",[box,queue,removeOrder](){
        if(QMessageBox::question(box,QStringLiteral("Очередь"),QStringLiteral("Убрать все треки из очереди? Баллы вернутся за заказы, для которых включён автовозврат."),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
        while(queue->count())removeOrder(0);
    });
    auto drawQueue=[=](){
        QList<StudioMusic::Row> rows;
        for(int i=0;i<queue->count();++i){
            auto *item=queue->item(i);
            // Every order keeps its own mark, the same track may stand in the queue twice.
            if(!item->data(Qt::UserRole+3).isValid()){
                const QSignalBlocker quiet(queue);
                item->setData(Qt::UserRole+3,QUuid::createUuid().toString(QUuid::WithoutBraces));
            }
            const auto viewer=item->data(Qt::UserRole+1).toJsonObject()["viewer"].toString();
            rows.append({item->data(Qt::UserRole+3).toString(),{},QFileInfo(item->data(Qt::UserRole).toString()).completeBaseName(),viewer.isEmpty()?QString():QStringLiteral("Заказ от ")+viewer});
        }
        queueLabel->setText(rows.isEmpty()?QStringLiteral("Очередь"):QStringLiteral("Очередь   ·   %1").arg(rows.size()));
        clearKey->setEnabled(!rows.isEmpty());
        StudioMusic::fill(queueView,rows,400,QStringLiteral("Очередь пуста"),[queue,removeOrder](const StudioMusic::Row &row)->QList<StudioMusic::Key>{
            auto place=[queue,id=row.id](){for(int i=0;i<queue->count();++i)if(queue->item(i)->data(Qt::UserRole+3).toString()==id)return i;return -1;};
            auto shift=[queue,place](int by){const int at=place();if(at<0||at+by<0||at+by>=queue->count())return;auto *item=queue->takeItem(at);queue->insertItem(at+by,item);};
            return {{QStringLiteral("↑"),QStringLiteral("Выше"),[shift](){shift(-1);}},{QStringLiteral("↓"),QStringLiteral("Ниже"),[shift](){shift(1);}},
                {QStringLiteral("✕"),QStringLiteral("Убрать из очереди"),[place,removeOrder](){const int at=place();if(at>=0)removeOrder(at);}}};
        });
    };
    auto drawTracks=[=](){
        QList<StudioMusic::Row> rows;
        const auto words=search->text().trimmed();int found=0;
        for(int i=0;i<files->count();++i){
            auto *item=files->item(i);
            if(!words.isEmpty()&&!item->text().contains(words,Qt::CaseInsensitive))continue;
            if(++found<=200)rows.append({item->data(Qt::UserRole).toString(),{},item->text(),{}});
        }
        trackLabel->setText(files->count()?QStringLiteral("Мои треки   ·   %1").arg(files->count()):QStringLiteral("Мои треки"));
        search->setVisible(files->count()>5||!words.isEmpty());
        trackMore->setText(QStringLiteral("Показаны первые 200 из %1. Остальные найдутся поиском.").arg(found));trackMore->setVisible(found>200);
        StudioMusic::fill(trackView,rows,420,words.isEmpty()?QStringLiteral("Нажмите «+ Файлы» и выберите музыку"):QStringLiteral("Ничего не найдено"),[=](const StudioMusic::Row &row)->QList<StudioMusic::Key>{
            const auto path=row.id;
            return {{QStringLiteral("▶"),QStringLiteral("Играть сейчас"),[playNow,path](){playNow(path);}},{QStringLiteral("＋"),QStringLiteral("В очередь"),[enqueue,path](){enqueue(path,{});}},
                {QStringLiteral("✕"),QStringLiteral("Убрать из списка. Файл останется на диске"),[dropTrack,path](){dropTrack(path);}}};
        });
    };
    // One redraw for a whole batch of changes, after the lists have settled.
    auto redraw=[box](QListWidget *list,auto draw){
        auto *later=new QTimer(box);later->setSingleShot(true);later->setInterval(0);
        QObject::connect(later,&QTimer::timeout,box,draw);
        auto soon=[later](){later->start();};
        QObject::connect(list->model(),&QAbstractItemModel::rowsInserted,later,soon);
        QObject::connect(list->model(),&QAbstractItemModel::rowsRemoved,later,soon);
        QObject::connect(list->model(),&QAbstractItemModel::dataChanged,later,soon);
        draw();
    };
    redraw(queue,drawQueue);redraw(files,drawTracks);
    connect(search,&QLineEdit::textChanged,box,drawTracks);
    auto showTrack=[=](){
        auto *d=player->decoder;
        const bool live=d&&obs_source_active(player->target),paused=d&&obs_source_media_get_state(d)==OBS_MEDIA_STATE_PAUSED;
        auto name=StudioMusic::split(d?player->title:QString());
        if(const auto dash=name.second.indexOf(QStringLiteral(" - "));name.first.isEmpty()&&dash>0)name={name.second.left(dash),name.second.mid(dash+3)};
        heading->setText(name.second.isEmpty()?QStringLiteral("Нет трека"):name.second);
        artist->setText(name.first);artist->setVisible(!name.first.isEmpty());
        const auto viewer=d?player->property("viewer").toString():QString();
        owner->setText(QStringLiteral("Заказ от ")+viewer);owner->setVisible(!viewer.isEmpty());
        badge->setText(!d?QStringLiteral("Тишина"):paused?QStringLiteral("Пауза"):live?QStringLiteral("Сейчас играет"):QStringLiteral("Вне сцены"));
        StudioMusic::look(badge,"quiet",!live||paused);
        playKey->setText(!d?QStringLiteral("▶  Играть"):paused?QStringLiteral("▶  Продолжить"):QStringLiteral("⏸  Пауза"));
        skipKey->setEnabled(d||queue->count());stopKey->setEnabled(d);
        const auto duration=d?obs_source_media_get_duration(d):0;
        bar->setEnabled(duration>0);
        if(bar->isSliderDown())return;
        const auto at=duration>0?obs_source_media_get_time(d):0;
        bar->setValue(duration>0?int(1000*at/duration):0);
        auto stamp=[](int64_t ms){const auto n=ms/1000;return QString("%1:%2").arg(n/60).arg(n%60,2,10,QChar('0'));};
        clock->setText(duration>0?stamp(at)+" / "+stamp(duration):QStringLiteral("— / —"));
    };
    auto *timer=new QTimer(box);
    connect(timer,&QTimer::timeout,box,[box,player,next,say,finish,showTrack](){
        if(player->audible.load())finish();
        if(auto *d=player->decoder){
            const auto state=obs_source_media_get_state(d);
            if(obs_source_removed(player->target)||state==OBS_MEDIA_STATE_ERROR){
                finish();player->stop();say(QStringLiteral("Проверьте источник и аудиофайл"));
            }else if(state==OBS_MEDIA_STATE_ENDED)next();
        }
        if(box->isVisible())showTrack();
    });
    timer->start(350);
    auto *orders=views.at(2);auto *ordersLayout=qobject_cast<QVBoxLayout *>(orders->layout());
    auto *rewardCard=StudioMusic::card(ordersLayout,orders);
    rewardCard->addWidget(StudioMusic::label(QStringLiteral("Заказы за баллы Twitch"),"MusicHead",orders));
    auto *notice=StudioMusic::label(QStringLiteral("Включите заказы и заново авторизуйте автоматизацию Twitch. Для старых наград возврат и подтверждение вручную."),"MusicMuted",orders,true);
    rewardCard->addWidget(notice);
    auto *enabled=new QCheckBox(QStringLiteral("Принимать заказы"),orders);rewardCard->addWidget(enabled);
    auto *manage=new QCheckBox(QStringLiteral("Автовозврат для награды Studio"),orders);rewardCard->addWidget(manage);
    auto *rewardRow=new QHBoxLayout;rewardCard->addLayout(rewardRow);
    auto *reward=new QLineEdit(musicPrefs->value("library/reward").toString(),orders);
    reward->setPlaceholderText(QStringLiteral("Точное название награды"));rewardRow->addWidget(reward,1);
    enabled->setChecked(StudioEngine::automation().prefs.value("music/readRewards",false).toBool());
    connect(enabled,&QCheckBox::toggled,box,[](bool on){StudioEngine::automation().prefs.setValue("music/readRewards",on);});
    connect(reward,&QLineEdit::textChanged,box,[musicPrefs](QString text){musicPrefs->setValue("library/reward",text.trimmed());});
    manage->setChecked(StudioEngine::automation().prefs.value("music/manage",false).toBool());
    connect(manage,&QCheckBox::toggled,box,[](bool on){StudioEngine::automation().prefs.setValue("music/manage",on);});
    button(rewardRow,QStringLiteral("Создать награду…"),"main",[box,reward,enabled,manage,notice](){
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
    auto *limitCard=StudioMusic::card(ordersLayout,orders);
    limitCard->addWidget(StudioMusic::label(QStringLiteral("Ограничения"),"MusicHead",orders));
    auto *limits=new QFormLayout;limitCard->addLayout(limits);
    limits->setVerticalSpacing(8);limits->setHorizontalSpacing(20);limits->setRowWrapPolicy(QFormLayout::WrapLongRows);limits->setFieldGrowthPolicy(QFormLayout::ExpandingFieldsGrow);
    StudioLook::formCard(limitCard->parentWidget(),limits);
    auto *blocked=new QLineEdit(musicPrefs->value("library/blocked").toString(),orders);
    blocked->setPlaceholderText(QStringLiteral("Логины через запятую"));
    connect(blocked,&QLineEdit::textChanged,box,[musicPrefs](QString v){musicPrefs->setValue("library/blocked",v);});
    auto limit=[limits,box,musicPrefs](QString key,QString label,int initial,int maximum){
        auto *spin=new QSpinBox(box);spin->setRange(1,maximum);spin->setFixedWidth(150);
        spin->setValue(musicPrefs->value(key,initial).toInt());limits->addRow(label,spin);
        QObject::connect(spin,&QSpinBox::valueChanged,box,[musicPrefs,key](int n){musicPrefs->setValue(key,n);});
        return spin;
    };
    auto *capacity=limit("library/capacity",QStringLiteral("Заказов в очереди"),100,100);
    auto *perViewer=limit("library/perViewer",QStringLiteral("От одного зрителя"),3,100);
    limits->addRow(QStringLiteral("Не принимать от"),blocked);
    ordersLayout->addStretch(1);
    auto *logStack=StudioMusic::card(qobject_cast<QVBoxLayout *>(views.at(1)->layout()),views.at(1));
    logStack->addWidget(StudioMusic::label(QStringLiteral("История заказов"),"MusicHead",views.at(1)));
    logStack->addWidget(StudioMusic::label(QStringLiteral("С момента запуска Studio."),"MusicMuted",views.at(1)));
    auto *logView=StudioMusic::list(views.at(1));logView->setObjectName("StudioLibraryLog");logStack->addWidget(logView);
    qobject_cast<QVBoxLayout *>(views.at(1)->layout())->addStretch(1);
    auto logRows=std::make_shared<QList<StudioMusic::Row>>();
    auto drawLog=[logView,logRows](){
        StudioMusic::fill(logView,*logRows,620,QStringLiteral("Заказов ещё не было"),[](const StudioMusic::Row &)->QList<StudioMusic::Key>{return {};});
    };
    drawLog();
    auto logOrder=[logRows,drawLog](QString line){
        logRows->prepend({QUuid::createUuid().toString(QUuid::WithoutBraces),{},line,QTime::currentTime().toString("HH:mm")});
        if(logRows->size()>100)logRows->removeLast();
        drawLog();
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
        enqueue(matches.first()->data(Qt::UserRole).toString(),viewer);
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
