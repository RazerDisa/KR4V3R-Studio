auto *pcLink=new QPushButton(QStringLiteral("Два ПК • NDI и KR4V3R Link"),body);
pcLink->setObjectName("StudioTwoPC");layoutStudio->addWidget(pcLink);
auto *signalTimer=new QTimer(pcLink);
connect(signalTimer,&QTimer::timeout,pcLink,[this,pcLink,guard=StudioSignalGuard{},lastKey=QString()]() mutable {
    auto &receiver=StudioLink::link();
    auto fallback=receiver.prefs.value("fallback").toString();
    pcLink->setToolTip(receiver.quality());
    if(fallback.isEmpty()||receiver.source.isEmpty()||isClosing()||
        (!obs_frontend_streaming_active()&&!obs_frontend_recording_active())){
        guard={};return;
    }
    OBSSourceAutoRelease current=obs_frontend_get_current_scene();
    if(!current){guard={};return;}
    const auto sceneId=QString::fromUtf8(obs_source_get_uuid(current));
    auto key=sceneId+"/"+receiver.source+"/"+fallback;
    if(lastKey!=key){guard={};lastKey=key;}
    if(sceneId==fallback){guard={};return;}
    OBSSourceAutoRelease src=obs_get_source_by_uuid(receiver.source.toUtf8().constData());
    if(!StudioLink::isNdi(src)||!StudioLink::visible(obs_scene_from_source(current),src)){
        guard={};return;
    }
    const auto timeout=qBound(3,receiver.prefs.value("fallbackSeconds",6).toInt(),60);
    if(!guard.update(true,os_gettime_ns()/1000000,studio_video_arrival(src),uint64_t(timeout)*1000))return;
    OBSSourceAutoRelease backup=obs_get_source_by_uuid(fallback.toUtf8().constData());
    auto *scene=backup?obs_scene_from_source(backup):nullptr;
    if(!scene||obs_source_removed(backup)||obs_source_is_group(backup)||StudioLink::visible(scene,src)){
        statusBar()->showMessage(QStringLiteral("NDI • проверьте резервную сцену"),8000);return;
    }
    obs_frontend_set_current_scene(backup);
    statusBar()->showMessage(QStringLiteral("NDI • нет новых кадров, включена резервная сцена"),10000);
    blog(LOG_INFO,"Studio NDI watchdog requested backup scene after %d seconds",timeout);
});
signalTimer->start(500);
StudioLink::link().command=[pcLink](int slot){
    auto &receiver=StudioLink::link();
    if(slot<0||slot>=4||!receiver.fresh())return;
    const auto id=receiver.prefs.value("key"+QString::number(slot)).toString();
    if(id.isEmpty())return;
    if(QApplication::activeModalWidget()){if(StudioEngine::standalone())StudioEngine::musicStop(id);return;}
    if(StudioEngine::standalone()){
        auto *hint=StudioEngine::automation().hint.data();
        if(!hint)return;
        auto reply=StudioEngine::savedDeck("run",id,hint);
        if(reply.contains("error"))hint->setText(reply.value("error").toString());
    }else if(StudioEngine::panel&&StudioEngine::panel->state()==QProcess::Running){
        StudioEngine::send(StudioEngine::panel,{{"event","StudioMacroKey"},{"data",QJsonObject{{"id",id}}}});
    }else pcLink->setToolTip(QStringLiteral("Запустите Stream Panel для старых кнопок"));
};
connect(pcLink,&QObject::destroyed,&StudioLink::link(),[](){StudioLink::link().command={};});
connect(pcLink,&QPushButton::clicked,this,[this](){
    auto &receiver=StudioLink::link();
    QDialog dlg(QApplication::activeModalWidget()?QApplication::activeModalWidget():this);
    dlg.setWindowTitle(QStringLiteral("Два ПК • игровой компьютер"));dlg.setMinimumWidth(550);
    auto *outer=new QVBoxLayout(&dlg);
    auto *scroll=new QScrollArea(&dlg);scroll->setWidgetResizable(true);
    auto *page=new QWidget;scroll->setWidget(page);outer->addWidget(scroll);
    dlg.resize(680,qMin(830,dlg.screen()->availableGeometry().height()-80));
    auto *box=new QVBoxLayout(page);StudioLook::density(box,10,9);
    auto note=[&](QString text){
        auto *label=new QLabel(text,&dlg);label->setTextFormat(Qt::PlainText);label->setWordWrap(true);
        box->addWidget(label);return label;
    };
    auto heading=[&](QString text){StudioLook::style(note(text),"font-size:16px;color:#4cecc8;font-weight:600;background:#151b22;border-radius:8px;padding:8px 10px;");};
    auto row=[&](){auto *line=new QHBoxLayout;box->addLayout(line);return line;};
    auto button=[&](QHBoxLayout *line,QString title,auto fn){
        auto *b=new QPushButton(title,&dlg);b->setAutoDefault(false);line->addWidget(b);
        QObject::connect(b,&QPushButton::clicked,&dlg,fn);return b;
    };
    heading(QStringLiteral("1   Картинка и звук по NDI"));
    const bool plugin=StudioLink::available();
    note(plugin?QStringLiteral("Выберите уже настроенный NDI-источник или введите точное имя потока, например GAME-PC (Display 1). Видео и звук идут через один источник."):
        QStringLiteral("Нет NDI Source. Установите NDI Runtime 6.3+, закройте Studio и запустите Install-NDI.cmd из папки Studio. Если NDI уже настроен на игровом ПК, второй отправитель не нужен."));
    auto *folders=row();
    auto root=receiver.root;
    button(folders,QStringLiteral("Папка Studio"),[root](){QDesktopServices::openUrl(QUrl::fromLocalFile(root));});
    button(folders,QStringLiteral("NDI Tools"),[](){QDesktopServices::openUrl(QUrl("https://ndi.video/tools/"));});
    button(folders,QStringLiteral("NDI Runtime"),[](){QDesktopServices::openUrl(QUrl("https://github.com/DistroAV/DistroAV/wiki/1.-Installation#required---ndi-runtime"));});
    auto *sources=new QComboBox(&dlg);box->addWidget(sources);
    sources->addItem(QStringLiteral("Выберите источник NDI"),QString());
    obs_enum_sources([](void *ctx,obs_source_t *src){
        if(StudioLink::isNdi(src))static_cast<QComboBox *>(ctx)->addItem(QString::fromUtf8(obs_source_get_name(src)),QString::fromUtf8(obs_source_get_uuid(src)));
        return true;
    },sources);
    sources->setCurrentIndex(qMax(0,sources->findData(receiver.source)));
    auto *ndiLine=row();auto *ndiName=new QLineEdit(&dlg);ndiLine->addWidget(ndiName);
    ndiName->setPlaceholderText(QStringLiteral("Имя нового потока NDI"));ndiName->setEnabled(plugin);
    auto *ndiNote=note(QString());
    auto *ndiStatus=note(QString());
    auto bindSource=[&receiver,sources,ndiNote](){
        const auto uuid=sources->currentData().toString();
        if(uuid.isEmpty())return;
        receiver.source=uuid;receiver.prefs.setValue("source",uuid);
        ndiNote->setText(QStringLiteral("Привязан источник • ")+sources->currentText());
    };
    auto addSource=[this,sources,ndiName,ndiNote,bindSource](){
        OBSSourceAutoRelease current=obs_frontend_get_current_scene();
        if(!current)return;
        auto *scene=obs_scene_from_source(current);
        if(!scene)return;
        const auto name=ndiName->text().trimmed();
        const auto uuid=sources->currentData().toString().toUtf8();
        OBSSourceAutoRelease selected=uuid.isEmpty()?nullptr:obs_get_source_by_uuid(uuid.constData());
        if(name.isEmpty()&&!StudioLink::isNdi(selected)){ndiNote->setText(QStringLiteral("Нужно имя потока или существующий источник"));return;}
        OBSDataAutoRelease cfg=obs_data_create();
        obs_data_set_string(cfg,"ndi_source_name",name.toUtf8().constData());
        obs_data_set_bool(cfg,"ndi_audio",true);obs_data_set_int(cfg,"ndi_behavior_timeout",0);
        const auto title=(QStringLiteral("Игровой ПК • ")+name).toUtf8();
        OBSSourceAutoRelease prior=name.isEmpty()?nullptr:obs_get_source_by_name(title.constData());
        if(prior){ndiNote->setText(QStringLiteral("Такой источник уже есть. Очистите поле и выберите источник из списка."));return;}
        OBSSourceAutoRelease made=name.isEmpty()?nullptr:obs_source_create("ndi_source",title.constData(),cfg,nullptr);
        obs_source_t *src=name.isEmpty()?selected.Get():made.Get();
        if(!StudioLink::isNdi(src)){ndiNote->setText(QStringLiteral("Не удалось создать источник. Проверьте NDI Runtime."));return;}
        if(auto *existing=obs_scene_find_source_recursive(scene,obs_source_get_name(src)))obs_sceneitem_set_visible(existing,true);
        else {
            auto *item=obs_scene_add(scene,src);
            if(!item){ndiNote->setText(QStringLiteral("Не удалось добавить источник"));return;}
            // Only reposition newly inserted scene items.
            obs_sceneitem_set_order(item,OBS_ORDER_MOVE_BOTTOM);
            {
                obs_video_info video{};
                if(obs_get_video_info(&video)){
                    vec2 bounds;vec2_set(&bounds,float(video.base_width),float(video.base_height));
                    obs_sceneitem_set_bounds_type(item,OBS_BOUNDS_SCALE_INNER);
                    obs_sceneitem_set_bounds(item,&bounds);
                    obs_sceneitem_set_bounds_alignment(item,OBS_ALIGN_CENTER);
                }
            }
        }
        if(made){
            sources->addItem(QString::fromUtf8(obs_source_get_name(src)),QString::fromUtf8(obs_source_get_uuid(src)));
            sources->setCurrentIndex(sources->count()-1);ndiName->clear();
        }
        bindSource();SaveProject();
    };
    button(ndiLine,QStringLiteral("На текущую сцену"),addSource)->setEnabled(plugin);
    button(ndiLine,QStringLiteral("Привязать"),bindSource)->setEnabled(plugin);
    button(ndiLine,QStringLiteral("Отвязать"),[&receiver,sources,ndiNote](){
        receiver.source.clear();receiver.prefs.remove("source");sources->setCurrentIndex(0);
        ndiNote->setText(QStringLiteral("Привязка снята. Источник остался на сцене."));
    });
    heading(QStringLiteral("2   Синхронизация и резервная сцена"));
    auto *audioRow=row();
    auto *offset=new QSpinBox(&dlg);offset->setRange(-950,5000);offset->setSuffix(QStringLiteral(" мс"));
    audioRow->addWidget(new QLabel(QStringLiteral("Сдвиг звука NDI"),&dlg));audioRow->addWidget(offset);
    auto *applyOffset=button(audioRow,QStringLiteral("Применить"),[this,offset,sources,ndiNote](){
        const auto id=sources->currentData().toString();
        if(id.isEmpty())return;
        OBSSourceAutoRelease src=obs_get_source_by_uuid(id.toUtf8().constData());
        if(!StudioLink::isNdi(src))return;
        obs_source_set_sync_offset(src,int64_t(offset->value())*1000000);
        SaveProject();
        ndiNote->setText(QStringLiteral("Сдвиг применён ко всем сценам с этим источником"));
    });
    auto loadOffset=[offset,sources,applyOffset](){
        const auto id=sources->currentData().toString();
        OBSSourceAutoRelease src=id.isEmpty()?nullptr:obs_get_source_by_uuid(id.toUtf8().constData());
        const bool ok=StudioLink::isNdi(src);
        offset->setEnabled(ok);applyOffset->setEnabled(ok);
        offset->setValue(ok?int(obs_source_get_sync_offset(src)/1000000):0);
    };
    QObject::connect(sources,&QComboBox::currentIndexChanged,&dlg,loadOffset);loadOffset();
    note(QStringLiteral("Если звук опережает картинку, увеличьте сдвиг. Если запаздывает, уменьшите."));
    auto *backupRow=row();
    auto *backupList=new QComboBox(&dlg);backupRow->addWidget(backupList,1);
    backupList->addItem(QStringLiteral("Автопереход выключен"),QString());
    obs_enum_scenes([](void *data,obs_source_t *src){
        if(!obs_source_is_group(src))
            static_cast<QComboBox *>(data)->addItem(QString::fromUtf8(obs_source_get_name(src)),QString::fromUtf8(obs_source_get_uuid(src)));
        return true;
    },backupList);
    const auto savedBackup=receiver.prefs.value("fallback").toString();
    if(!savedBackup.isEmpty()&&backupList->findData(savedBackup)<0)
        backupList->addItem(QStringLiteral("Сцена недоступна в этой коллекции"),savedBackup);
    backupList->setCurrentIndex(qMax(0,backupList->findData(savedBackup)));
    auto *delay=new QSpinBox(&dlg);delay->setRange(3,60);delay->setSuffix(QStringLiteral(" с"));
    delay->setValue(receiver.prefs.value("fallbackSeconds",6).toInt());backupRow->addWidget(delay);
    button(backupRow,QStringLiteral("Сохранить"),[this,backupList,delay,&receiver,ndiNote](){
        const auto id=backupList->currentData().toString();
        if(!id.isEmpty()){
            OBSSourceAutoRelease backup=obs_get_source_by_uuid(id.toUtf8().constData());
            OBSSourceAutoRelease src=receiver.source.isEmpty()?nullptr:obs_get_source_by_uuid(receiver.source.toUtf8().constData());
            if(!backup||!StudioLink::isNdi(src)||StudioLink::visible(obs_scene_from_source(backup),src)){
                ndiNote->setText(QStringLiteral("Привяжите NDI и выберите резервную сцену без этого источника"));return;
            }
        }
        receiver.prefs.setValue("fallbackSeconds",delay->value());receiver.prefs.setValue("fallback",id);
        ndiNote->setText(id.isEmpty()?QStringLiteral("Автопереход отключён"):QStringLiteral("Резервная сцена сохранена"));
        // A scene without the player would silence the music together with the lost game.
        auto *music=StudioMusicLink::engine().data();
        OBSSourceAutoRelease spare=id.isEmpty()?nullptr:obs_get_source_by_uuid(id.toUtf8().constData());
        if(music&&spare&&!music->found.isEmpty()){
            obs_source_t *player=music->found.first();auto *target=obs_scene_from_source(spare);
            if(target&&!StudioLink::visible(target,player)&&QMessageBox::question(backupList,QStringLiteral("Резервная сцена"),QStringLiteral("На этой сцене нет плеера музыки. Если игровой ПК отключится, музыка замолчит. Добавить плеер на резервную сцену?"))==QMessageBox::Yes){
                if(auto *item=obs_scene_find_source_recursive(target,obs_source_get_name(player)))obs_sceneitem_set_visible(item,true);else obs_scene_add(target,player);
                SaveProject();
            }
        }
    });
    note(QStringLiteral("При остановке кадров во время эфира или записи Studio переключится на выбранную сцену. Вернитесь в игру вручную после проверки сигнала."));
    heading(QStringLiteral("3   Игры и команды"));
    note(QStringLiteral("Скопируйте KR4V3R-Link.exe на игровой ПК. Выберите адрес сети, запустите Link, добавьте игры и подтвердите подключение. Для смены категории включите автокатегорию и вход Twitch в Studio."));
    auto *devices=row();
    button(devices,QStringLiteral("Папка Link"),[root](){QDesktopServices::openUrl(QUrl::fromLocalFile(root+"Link"));});
    auto *hosts=new QComboBox(&dlg);hosts->setEditable(true);hosts->setMinimumWidth(170);
    hosts->setEditText(receiver.host);hosts->lineEdit()->setPlaceholderText(QStringLiteral("IPv4 игрового ПК"));devices->addWidget(hosts,1);
    auto *udp=new QUdpSocket(&dlg);
    auto *status=note(QString());
    auto *discoveryHint=note(QString());
    QObject::connect(udp,&QUdpSocket::readyRead,&dlg,[udp,hosts,discoveryHint](){
        while(udp->hasPendingDatagrams()){
            QByteArray packet(192,0);QHostAddress from;
            auto n=udp->readDatagram(packet.data(),packet.size(),&from);
            if(n<1||!StudioLink::local(from))continue;
            const auto response=QString::fromUtf8(packet.constData(),int(n)).split(' ');
            if(response.size()<3||response.first()!="KR4V3R-LINK-1"||response.at(1)!=from.toString())continue;
            if(hosts->findText(from.toString())<0)hosts->addItem(from.toString());
            discoveryHint->setText(QStringLiteral("Обнаружен • ")+response.at(2).left(48)+"  "+from.toString());
        }
    });
    button(devices,QStringLiteral("Найти в сети"),[udp,discoveryHint](){
        discoveryHint->setText(QStringLiteral("Поиск… Если ответа нет, введите адрес вручную."));
        for(const auto &nic:QNetworkInterface::allInterfaces()){
            if(!nic.flags().testFlag(QNetworkInterface::IsUp))continue;
            for(const auto &ip:nic.addressEntries())if(StudioLink::local(ip.ip())&&!ip.broadcast().isNull())
                udp->writeDatagram(QByteArray("KR4V3R-LINK-1"),ip.broadcast(),46973);
        }
    });
    auto *pairLine=row();auto *code=new QLineEdit(&dlg);code->setMaxLength(12);code->setPlaceholderText(QStringLiteral("Код из Link • 12 знаков"));pairLine->addWidget(code);
    button(pairLine,QStringLiteral("Подключить"),[&receiver,hosts,code,discoveryHint,sources](){
        auto host=hosts->currentText().trimmed(),pin=code->text().trimmed().toUpper();
        bool reuse=pin.isEmpty()&&host==receiver.prefs.value("host").toString()&&receiver.prefs.value("pin").toString().size()==64;
        if(!StudioLink::local(QHostAddress(host))||(!reuse&&!QRegularExpression("^[A-F0-9]{12}$").match(pin).hasMatch())){
            discoveryHint->setText(QStringLiteral("Проверьте локальный IPv4 и код с игрового ПК"));return;
        }
        if(!sources->currentData().toString().isEmpty()){
            receiver.source=sources->currentData().toString();receiver.prefs.setValue("source",receiver.source);
        }
        receiver.disconnectNow();receiver.host=host;receiver.code=pin;
        receiver.pin=reuse?receiver.prefs.value("pin").toString():QString();
        receiver.enabled=true;receiver.pulse();discoveryHint->clear();
    });
    button(pairLine,QStringLiteral("Отключить"),[&receiver](){
        receiver.disconnectNow();receiver.prefs.setValue("enabled",false);receiver.notice=QStringLiteral("Link выключен");
    });
    button(pairLine,QStringLiteral("Забыть"),[&receiver,&dlg,code,hosts](){
        if(QMessageBox::question(&dlg,"Link",QStringLiteral("Забыть этот ПК? Для нового подключения сбросьте сопряжение и в Link."))!=QMessageBox::Yes)return;
        receiver.disconnectNow();StudioLink::credential(receiver.prefs.value("pin").toString(),true);
        receiver.prefs.remove("pin");receiver.prefs.remove("host");receiver.prefs.setValue("enabled",false);
        receiver.host.clear();receiver.pin.clear();hosts->clear();code->clear();receiver.notice=QStringLiteral("Сопряжение удалено");
    });
    auto refresh=[&receiver,status,ndiStatus](){
        QString detail=QStringLiteral("NDI • источник не привязан");
        if(!receiver.source.isEmpty()){
            OBSSourceAutoRelease src=obs_get_source_by_uuid(receiver.source.toUtf8().constData());
            if(!StudioLink::isNdi(src))detail=QStringLiteral("NDI • источник не найден в этой коллекции");
            else {
                OBSSourceAutoRelease current=obs_frontend_get_current_scene();
                const auto frame=studio_video_arrival(src);
                const auto now=os_gettime_ns()/1000000;
                detail=QStringLiteral("NDI • ")+QString::fromUtf8(obs_source_get_name(src));
                if(!current||!StudioLink::visible(obs_scene_from_source(current),src))detail+=QStringLiteral(" • не виден на программной сцене");
                else if(!frame||now>frame+2500)detail+=QStringLiteral(" • нет новых кадров");
                else if(!obs_source_active(src)||!obs_source_get_width(src)||!obs_source_get_height(src))
                    detail+=QStringLiteral(" • ожидание видео");
                else detail+=QStringLiteral(" • %1 × %2").arg(obs_source_get_width(src)).arg(obs_source_get_height(src));
                if(obs_source_muted(src))detail+=QStringLiteral(" • звук выключен");
            }
        }
        ndiStatus->setText(detail);
        status->setText(receiver.quality()+(receiver.enabled&&receiver.source.isEmpty()?QStringLiteral(" • привяжите NDI для категории"):QString()));
    };
    auto *timer=new QTimer(&dlg);QObject::connect(timer,&QTimer::timeout,&dlg,refresh);timer->start(500);refresh();
    heading(QStringLiteral("4   Клавиши на игровом ПК"));
    note(QStringLiteral("Разрешите передачу в Link. Выберите только те кнопки, которыми можно управлять с игрового ПК. Изменения применяются сразу."));
    const auto rows=StudioEngine::savedRows();
    auto *grid=new QGridLayout;box->addLayout(grid);
    for(int i=0;i<4;i++){
        auto *picker=new QComboBox(&dlg);picker->addItem(QStringLiteral("Не назначено"),QString());
        for(auto entry:rows){
            const auto item=entry.toObject();
            if(item.value("custom").toBool()&&!StudioEngine::standalone())continue;
            picker->addItem(item.value("name").toString(),item.value("id").toString());
        }
        const auto key="key"+QString::number(i);
        picker->setCurrentIndex(qMax(0,picker->findData(receiver.prefs.value(key).toString())));
        QObject::connect(picker,&QComboBox::currentIndexChanged,&dlg,[&receiver,key,picker](int){receiver.prefs.setValue(key,picker->currentData());});
        grid->addWidget(new QLabel("Ctrl + Alt + F"+QString::number(i+6),&dlg),i/2,(i%2)*2);
        grid->addWidget(picker,i/2,(i%2)*2+1);
    }
    button(row(),QStringLiteral("Готово"),[&dlg](){dlg.accept();});
    dlg.exec();
});
