auto *pcLink=new QPushButton(QStringLiteral("Два ПК • NDI и KR4V3R Link"),body);
pcLink->setObjectName("StudioTwoPC");layoutStudio->addWidget(pcLink);
StudioLink::link().command=[pcLink](int slot){
    auto &receiver=StudioLink::link();
    if(slot<0||slot>=4||!receiver.fresh())return;
    const auto id=receiver.prefs.value("key"+QString::number(slot)).toString();
    if(id.isEmpty()||QApplication::activeModalWidget())return;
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
    auto *box=new QVBoxLayout(&dlg);box->setSpacing(9);
    auto note=[&](QString text){
        auto *label=new QLabel(text,&dlg);label->setTextFormat(Qt::PlainText);label->setWordWrap(true);
        box->addWidget(label);return label;
    };
    auto heading=[&](QString text){note(text)->setStyleSheet("font-size:16px;color:#67ebd0;font-weight:600");};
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
    heading(QStringLiteral("2   Игры и команды"));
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
                StudioEngine::Snapshot snap;
                if(current)snap.walk(obs_scene_from_source(current));
                detail=QStringLiteral("NDI • ")+QString::fromUtf8(obs_source_get_name(src));
                if(!snap.visibleNdi.contains(receiver.source))detail+=QStringLiteral(" • не виден на программной сцене");
                else if(!obs_source_active(src)||!obs_source_get_width(src)||!obs_source_get_height(src))
                    detail+=QStringLiteral(" • ожидание видео");
                else detail+=QStringLiteral(" • %1 × %2").arg(obs_source_get_width(src)).arg(obs_source_get_height(src));
                if(obs_source_muted(src))detail+=QStringLiteral(" • звук выключен");
            }
        }
        ndiStatus->setText(detail);
        status->setText(receiver.notice+(receiver.enabled&&receiver.source.isEmpty()?QStringLiteral(" • привяжите NDI для категории"):QString()));
    };
    auto *timer=new QTimer(&dlg);QObject::connect(timer,&QTimer::timeout,&dlg,refresh);timer->start(500);refresh();
    heading(QStringLiteral("3   Клавиши на игровом ПК"));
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
