auto openNativeSection=[this,openPage,studioOverlay](QProcess *worker,QString key,QString title,std::function<void()> advanced){
    const QString name="NativeSection_"+key;
    if(auto *existing=findChild<QDockWidget *>(name)){
        if(existing->isFloating())existing->hide();
        openPage(existing);
        if(auto *refresh=existing->findChild<QPushButton *>("SectionRefresh"))refresh->click();
        return;
    }
    auto *dock=new QDockWidget(title,this);
    dock->setObjectName(name);
    auto *surface=new QWidget(dock);
    surface->setObjectName("ControlSurface");
    surface->setStyleSheet("QWidget#ControlSurface {background:#0d1116;color:#edf6fa} QFrame#NativeCard{background:#151e26;border:1px solid #293943;border-radius:12px} QLabel{color:#d7e4ea;font-size:14px} QLabel#NativeHeading{color:#76efd2;font-size:17px;font-weight:600} QLineEdit,QDoubleSpinBox,QComboBox{background:#0c141b;color:#f3fbff;border:1px solid #364955;border-radius:6px;padding:7px;min-width:100px} QPushButton{padding:8px 14px;border:1px solid #344752;border-radius:7px;background:#1c2a34;color:#edf5f9} QPushButton:hover{border-color:#52eac4} QPushButton#NativePrimary{background:#57e7c5;color:#09221e;font-weight:bold} QPushButton#NativeRemove{color:#ff9797}");
    auto *layout=new QVBoxLayout(surface);
    auto *bar=new QHBoxLayout;
    auto *status=new QLabel(surface);
    status->setTextFormat(Qt::PlainText);
    status->setWordWrap(true);
    auto *reload=new QPushButton(QStringLiteral("Обновить"),surface);
    reload->setObjectName("SectionRefresh");
    auto *more=new QPushButton(QStringLiteral("Расширенные настройки"),surface);
    bar->addWidget(status,1);bar->addWidget(reload);bar->addWidget(more);
    layout->addLayout(bar);
    auto *scroll=new QScrollArea(surface);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    layout->addWidget(scroll);
    dock->setWidget(surface);
    AddDockWidget(dock,Qt::RightDockWidgetArea);
    dock->hide();
    auto request=[key,worker,status,scroll,reload](QString op,QString id,QJsonObject fields){
        if(!worker->property("ready").toBool()||worker->state()!=QProcess::Running){
            status->setText(QStringLiteral("Сервис остановлен. Откройте раздел снова."));return;
        }
        QJsonObject req{{"page",key},{"op",op},{"id",id},{"fields",fields}};
        status->setText(QStringLiteral("Загрузка…"));
        scroll->setEnabled(false);reload->setEnabled(false);
        worker->write(QByteArray("SECTION ")+QJsonDocument(req).toJson(QJsonDocument::Compact)+'\n');
    };
    connect(worker,&QProcess::finished,dock,[scroll,reload,status](int,QProcess::ExitStatus){
        scroll->setEnabled(false);reload->setEnabled(true);status->setText(QStringLiteral("Сервис остановлен"));
    });
    connect(reload,&QPushButton::clicked,dock,[request](){request({},{},{});});
    connect(more,&QPushButton::clicked,dock,[advanced](){advanced();});
    auto *receive=new QAction(worker);
    receive->setObjectName("NativeReply_"+key);
    connect(receive,&QAction::triggered,dock,[=](){
        const auto data=QJsonDocument::fromJson(receive->data().toByteArray()).object();
        reload->setEnabled(true);scroll->setEnabled(true);
        if(data.contains("error")){status->setText(data.value("error").toString());return;}
        const auto cards=data.value("cards").toArray();
        status->setText(cards.isEmpty()?QStringLiteral("Настройте действия в расширенных настройках"):QStringLiteral("●  Подключено"));
        const int offset=scroll->verticalScrollBar()->value();
        auto *content=new QWidget;
        auto *stack=new QVBoxLayout(content);
        stack->setSpacing(14);
        for(const auto value:cards){
            const auto card=value.toObject();
            const auto id=card.value("id").toString();
            auto *frame=new QFrame(content);
            frame->setObjectName("NativeCard");
            auto *inside=new QVBoxLayout(frame);
            inside->setContentsMargins(18,15,18,16);
            inside->setSpacing(12);
            auto *heading=new QLabel(card.value("title").toString(),frame);
            heading->setObjectName("NativeHeading");heading->setTextFormat(Qt::PlainText);
            heading->setWordWrap(true);
            inside->addWidget(heading);
            if(card.contains("left")){
                auto *clock=new QLabel(frame);
                inside->addWidget(clock);
                auto *tick=new QTimer(clock);
                QElapsedTimer elapsed;elapsed.start();
                auto refreshClock=[clock,tick,elapsed,card](){
                    auto seconds=qMax<qint64>(0,(card.value("left").toInteger()-(card.value("running").toBool()?elapsed.elapsed():0)+999)/1000);
                    clock->setText(QString("%1:%2:%3").arg(seconds/3600,2,10,QChar('0')).arg(seconds/60%60,2,10,QChar('0')).arg(seconds%60,2,10,QChar('0')));
                    if(!seconds)tick->stop();
                };
                connect(tick,&QTimer::timeout,clock,refreshClock);
                if(card.value("running").toBool())tick->start(1000);
                refreshClock();
            }
            auto values=std::make_shared<QJsonObject>();
            auto *form=new QFormLayout;
            form->setHorizontalSpacing(26);form->setVerticalSpacing(9);
            form->setRowWrapPolicy(QFormLayout::WrapLongRows);
            inside->addLayout(form);
            for(const auto row:card.value("fields").toArray()){
                auto field=row.toObject();
                auto k=field.value("key").toString();
                auto v=field.value("value");
                auto choices=field.value("options").toObject();
                if(key!="goals"||id.isEmpty())values->insert(k,v);
                QWidget *widget=nullptr;
                if(!choices.isEmpty()){
                    auto *input=new QComboBox(frame);
                    for(auto it=choices.begin();it!=choices.end();++it)input->addItem(it.value().toString(),it.key());
                    input->setCurrentIndex(input->findData(v.toString()));
                    connect(input,&QComboBox::currentIndexChanged,frame,[values,k,input](int){values->insert(k,input->currentData().toString());});
                    widget=input;
                }else if(v.isBool()){
                    auto *input=new QCheckBox(frame);input->setChecked(v.toBool());
                    connect(input,&QCheckBox::toggled,frame,[values,k](bool on){values->insert(k,on);});
                    widget=input;
                }else if(v.isDouble()){
                    auto *input=new QDoubleSpinBox(frame);input->setRange(k=="value"?-1.e9:0,1.e9);
                    input->setDecimals(k=="minutes"||k=="target"||k=="value"?2:0);input->setValue(v.toDouble());
                    connect(input,&QDoubleSpinBox::valueChanged,frame,[values,k](double num){values->insert(k,num);});
                    widget=input;
                }else{
                    auto *input=new QLineEdit(v.toString(),frame);input->setMaxLength(500);
                    connect(input,&QLineEdit::textChanged,frame,[values,k](QString str){values->insert(k,str);});
                    widget=input;
                }
                widget->setObjectName("Field_"+k);
                form->addRow(field.value("label").toString(),widget);
            }
            auto *actions=new QGridLayout;
            inside->addLayout(actions);
            int i=0;
            for(const auto entry:card.value("actions").toArray()){
                auto act=entry.toObject();
                auto op=act.value("key").toString();
                auto *btn=new QPushButton(act.value("label").toString(),frame);
                const bool confirm=op=="remove"||op=="delete"||op=="clear"||op=="reset";
                if(confirm)btn->setObjectName("NativeRemove");
                else if(!i)btn->setObjectName("NativePrimary");
                actions->addWidget(btn,i/3,i%3);++i;
                connect(btn,&QPushButton::clicked,frame,[request,id,op,values,confirm,btn](){
                    if(confirm&&QMessageBox::question(btn,btn->text(),QStringLiteral("Подтвердить действие?"),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
                    request(op,id,*values);
                });
            }
            if(card.contains("link")){
                auto *add=new QPushButton(QStringLiteral("＋ На сцены…"),frame);
                actions->addWidget(add,i/3,i%3);
                connect(add,&QPushButton::clicked,frame,[studioOverlay,card](){studioOverlay(QUrl(card.value("link").toString()));});
            }
            stack->addWidget(frame);
        }
        stack->addStretch();
        scroll->setWidget(content);
        QTimer::singleShot(0,scroll,[scroll,offset](){scroll->verticalScrollBar()->setValue(offset);});
    });
    openPage(dock);
    reload->click();
};
