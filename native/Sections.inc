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
    // The same look as the music page (MusicKit.hpp).
    StudioLook::style(surface,QStringLiteral(R"QSS(
QWidget#ControlSurface{background:#0d1116;color:#eef4f8;}
QWidget#ControlSurface QScrollArea,QWidget#ControlSurface QWidget#SectionStack{background:#0d1116;border:0;}
QWidget#ControlSurface QFrame#NativeCard{background:#151b22;border:1px solid #2b343d;border-radius:14px;}
QWidget#ControlSurface QLabel{background:transparent;color:#c3ced6;font-size:13px;}
QWidget#ControlSurface QLabel#NativeHeading{color:#eef4f8;font-size:18px;font-weight:700;}
QWidget#ControlSurface QLabel#MomentHeat{color:#4cecc8;font-size:14px;font-weight:700;}
QWidget#ControlSurface QLineEdit,QWidget#ControlSurface QDoubleSpinBox,QWidget#ControlSurface QComboBox{background:#0b0f14;color:#eef4f8;border:1px solid #36414b;border-radius:8px;padding:8px 10px;min-width:100px;selection-background-color:#1f6f61;}
QWidget#ControlSurface QLineEdit:focus,QWidget#ControlSurface QDoubleSpinBox:focus,QWidget#ControlSurface QComboBox:hover{border-color:#4cecc8;}
QWidget#ControlSurface QComboBox QAbstractItemView{background:#151b22;border:1px solid #36414b;selection-background-color:#1b423d;}
QWidget#ControlSurface QPushButton{background:#303a45;color:#f1f6f9;border:1px solid #303a45;border-radius:9px;padding:9px 13px;font-weight:600;}
QWidget#ControlSurface QPushButton:hover{background:#3b4855;border-color:#4b5a68;}
QWidget#ControlSurface QPushButton:focus{border-color:#4cecc8;}
QWidget#ControlSurface QPushButton:disabled{background:#1d252d;border-color:#1d252d;color:#66737e;}
QWidget#ControlSurface QPushButton#NativePrimary{background:#4cecc8;border-color:#4cecc8;color:#07211c;}
QWidget#ControlSurface QPushButton#NativePrimary:hover{background:#80f5da;}
QWidget#ControlSurface QPushButton#NativeRemove{color:#ff7f8a;}
QWidget#ControlSurface QPushButton#NativeRemove:hover{background:#3a2228;}
QWidget#ControlSurface QCheckBox{color:#c3ced6;spacing:9px;}
QWidget#ControlSurface QCheckBox::indicator{width:14px;height:14px;border:1px solid #5b6975;border-radius:4px;background:#26303a;image:none;}
QWidget#ControlSurface QCheckBox::indicator:hover{border-color:#4cecc8;}
QWidget#ControlSurface QCheckBox::indicator:checked{border-color:#4cecc8;background:qradialgradient(cx:0.5,cy:0.5,radius:0.5,fx:0.5,fy:0.5,stop:0 #07211c,stop:0.42 #07211c,stop:0.5 #4cecc8,stop:1 #4cecc8);}
)QSS"));
    auto *layout=new QVBoxLayout(surface);StudioLook::density(layout,10,9);
    auto *bar=new QHBoxLayout;
    auto *status=new QLabel(surface);
    status->setTextFormat(Qt::PlainText);
    status->setWordWrap(true);
    auto *reload=new QPushButton(QStringLiteral("Обновить"),surface);
    reload->setObjectName("SectionRefresh");
    auto *more=new QPushButton(QStringLiteral("Расширенные настройки"),surface);
    if(StudioEngine::standalone()&&key!="glass")more->hide();
    bar->addWidget(status,1);bar->addWidget(reload);bar->addWidget(more);
    layout->addLayout(bar);
    new StudioLook::LayoutWatch(surface,bar,[bar](int width){
        bar->setDirection(width<510?QBoxLayout::TopToBottom:QBoxLayout::LeftToRight);
    });
    if(key=="tts"&&StudioEngine::standalone()){
        auto *library=new QPushButton(QStringLiteral("Библиотека голосов • Windows и Silero"),surface);
        layout->addWidget(library);
        connect(library,&QPushButton::clicked,surface,[surface](){
            auto &speechPlayer=StudioSpeech::player();speechPlayer.refresh();
            const auto code=StudioEngine::automation().speech.value("voiceCommand").toString();
            QStringList entries;
            for(const auto &voice:speechPlayer.available)entries<<code+" "+voice;
            QDialog dialog(surface);dialog.setWindowTitle(QStringLiteral("Голоса TTS"));
            auto *stack=new QVBoxLayout(&dialog);
            auto *list=new QPlainTextEdit(&dialog);list->setReadOnly(true);list->setPlainText(entries.join("\n"));stack->addWidget(list);
            auto *copy=new QPushButton(QStringLiteral("Скопировать команды для зрителей"),&dialog);
            connect(copy,&QPushButton::clicked,list,[list](){list->selectAll();list->copy();});
            stack->addWidget(copy);
            const auto installer=QCoreApplication::applicationDirPath()+"/../../Install-Voices.exe";
            if(QFileInfo::exists(installer)){
                auto *installVoice=new QPushButton(StudioSpeech::nativeModel()?QStringLiteral("Переустановить Silero"):QStringLiteral("Установить 5 голосов Silero"),&dialog);
                stack->addWidget(installVoice);
                connect(installVoice,&QPushButton::clicked,&dialog,[installer](){QProcess::startDetached(installer,QStringList{});});
            }else if(!StudioSpeech::modelInstalled()&&QFileInfo::exists(QCoreApplication::applicationDirPath()+"/../../Install-Silero.cmd")){
                auto *help=new QLabel(QStringLiteral("Для пяти голосов Silero запустите Install-Silero.cmd в папке Studio. Отдельно устанавливать Python не нужно. После установки нажмите «Обновить»."),&dialog);
                help->setWordWrap(true);stack->addWidget(help);
                auto *folder=new QPushButton(QStringLiteral("Открыть папку Studio"),&dialog);stack->addWidget(folder);
                connect(folder,&QPushButton::clicked,&dialog,[](){QDesktopServices::openUrl(QUrl::fromLocalFile(QCoreApplication::applicationDirPath()+"/../.."));});
            }
            dialog.resize(510,410);dialog.exec();
        });
    }
    if(StudioEngine::standalone()&&key!="glass"&&key!="donate"&&key!="timers"){
        auto &runtime=StudioEngine::automation();
        if(key=="deck"){
            auto *extra=new QCheckBox(QStringLiteral("При следующем входе запросить права на объявления, режимы и очистку чата, рекламу и награды"),surface);
            extra->setChecked(runtime.prefs.value("deck/extended",false).toBool());
            connect(extra,&QCheckBox::toggled,surface,[](bool on){StudioEngine::automation().prefs.setValue("deck/extended",on);});
            layout->addWidget(extra);
            auto *votesBox=new QCheckBox(QStringLiteral("Читать опросы и прогнозы Twitch для источников KR4V3R Twitch Polls и Predictions"),surface);
            votesBox->setChecked(runtime.prefs.value("deck/votes",false).toBool());
            connect(votesBox,&QCheckBox::toggled,surface,[](bool on){StudioEngine::automation().prefs.setValue("deck/votes",on);});
            layout->addWidget(votesBox);
        }
        auto *accountRow=new QHBoxLayout;
        auto *linkButton=new QPushButton(surface);
        auto *connection=new QLabel(surface);
        connection->setTextFormat(Qt::PlainText);connection->setWordWrap(true);
        accountRow->addWidget(connection,1);accountRow->addWidget(linkButton);layout->addLayout(accountRow);
        new StudioLook::LayoutWatch(surface,accountRow,[accountRow](int width){
            accountRow->setDirection(width<550?QBoxLayout::TopToBottom:QBoxLayout::LeftToRight);
        });
        auto refreshAccount=[connection,linkButton](){
            auto &client=StudioEngine::automation();
            if(client.auth)linkButton->setText(client.auth->text());
            if(client.hint)connection->setText(client.hint->text());
        };
        connect(linkButton,&QPushButton::clicked,surface,[](){auto &client=StudioEngine::automation();if(client.auth)client.auth->click();});
        connect(&runtime.tick,&QTimer::timeout,surface,refreshAccount);
        refreshAccount();
    }
    if(key=="timers"){
        auto *signal=new QCheckBox(QStringLiteral("Звук, когда таймер завершён. Его слышите только вы"),surface);
        signal->setChecked(StudioEngine::automation().prefs.value("timers/sound",true).toBool());
        connect(signal,&QCheckBox::toggled,surface,[](bool on){StudioEngine::automation().prefs.setValue("timers/sound",on);});
        layout->addWidget(signal);
    }
    if(key=="clips"&&StudioEngine::standalone()){
        auto *heat=new QLabel(surface);heat->setObjectName("MomentHeat");
        auto showHeat=[heat](){
            const auto &now=StudioEngine::automation();
            heat->setText(!now.clips.value("enabled").toBool()?QStringLiteral("Автомоменты выключены"):!now.live?QStringLiteral("Анализатор начнёт работу вместе с эфиром"):
                QStringLiteral("Оценка момента сейчас: %1 из %2").arg(now.heat).arg(now.heatLimit));
        };
        connect(&StudioEngine::automation().tick,&QTimer::timeout,heat,[heat,showHeat](){if(heat->isVisible())showHeat();});
        showHeat();layout->addWidget(heat);
    }
    auto *scroll=new QScrollArea(surface);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    layout->addWidget(scroll);
    dock->setWidget(surface);
    AddDockWidget(dock,Qt::RightDockWidgetArea);
    dock->hide();
    auto *receive=new QAction(worker);
    receive->setObjectName("NativeReply_"+key);
    auto ensureOverlay=[worker](){
        if(worker->state()==QProcess::NotRunning)if(auto *btn=worker->parent()->findChild<QPushButton *>("StudioStartpanel"))btn->click();
    };
    auto request=[studioOverlay,ensureOverlay,receive,key,worker,status,scroll,reload](QString op,QString id,QJsonObject fields){
        if(key=="timers"||key=="goals"){
            auto response=StudioEngine::counterCards(key,op,id,fields);
            if(StudioEngine::standalone()&&response.contains("cards")){
                auto list=response.value("cards").toArray();
                list.append(QJsonObject{{"id","board"},{"title",QStringLiteral("Всё в одном виджете")},{"text",QStringLiteral("Один источник показывает все таймеры, цели и счётчики. Что именно показывать, выбирается в свойствах источника.")},{"link","http://127.0.0.1:3000/timer.html"}});
                response["cards"]=list;
            }
            if(!StudioEngine::standalone()&&key=="goals"&&op=="create"&&fields.value("source").toString("manual")!="manual"&&!response.contains("error"))ensureOverlay();
            receive->setData(QJsonDocument(response).toJson(QJsonDocument::Compact));
            QTimer::singleShot(0,receive,[receive](){receive->trigger();});
            return;
        }
        if(!StudioEngine::standalone()&&key!="glass"&&(!worker->property("ready").toBool()||worker->state()!=QProcess::Running)){
            status->setText(QStringLiteral("Сервис остановлен. Откройте раздел снова."));return;
        }
        if(key=="glass"&&op=="screenPlace"){
            auto &one=StudioChat::screen();
            if(!one||!one->on()){status->setText(QStringLiteral("Сначала включите чат поверх игры и нажмите «Сохранить»"));return;}
            one->said=[text=QPointer<QLabel>(status)](QString words){if(text)text->setText(words);};
            one->edit(true);return;
        }
        if(key=="glass"&&op=="screenSave"){
            auto now=StudioChat::Screen::load();                       // the place stays
            for(auto it=fields.begin();it!=fields.end();++it)now[it.key()]=it.value();
            if(!StudioChat::Screen::store(now)){status->setText(QStringLiteral("Ошибка записи настроек чата"));return;}
            const bool free=StudioChat::screenOn(now);
            status->setText(!now.value("on").toBool()?QStringLiteral("Чат поверх игры выключен"):!free?QStringLiteral("Чат включён, но эта клавиша занята другой программой или записана неверно. Пример: Ctrl+Alt+C"):
                now.value("private").toBool()&&!StudioChat::screen()->secret?QStringLiteral("Чат включён, но эта версия Windows не умеет прятать его от захвата экрана"):QStringLiteral("Чат поверх игры включён. Игра должна работать в окне без рамки"));
            return;
        }
        if(key=="alerts"&&op=="themes"&&StudioEngine::standalone()){
            for(auto *open:QApplication::topLevelWidgets())if(open->objectName()=="StudioThemes"&&open->property("desk")=="alerts"&&open->isVisible()){open->raise();open->activateWindow();return;}
            auto &alerts=StudioEngine::automation().alerts;
            const auto names=alerts.looks();const bool clover=std::any_of(names.begin(),names.end(),[](const auto &one){return one.first=="clover";});
            auto *editor=new StudioTheme::Editor(scroll->window(),StudioAlertTheme::desk(clover));editor->setAttribute(Qt::WA_DeleteOnClose);
            // Every list of looks on the page gets the new names, what is typed there but not saved yet stays.
            const auto relist=[area=QPointer<QScrollArea>(scroll)](const QString &chosen){
                if(!area)return;
                const auto own=StudioAlertTheme::library().names();
                for(auto *box:area->findChildren<QComboBox *>()){
                    const bool common=box->objectName()=="Field_studioAlertTheme";
                    if(!common&&box->objectName()!="Field_theme"&&box->objectName()!="Field_bigTheme")continue;
                    const auto had=box->currentData().toString();
                    {
                        const QSignalBlocker quiet(box);
                        for(int i=box->count()-1;i>=0;--i)if(StudioTheme::Library::own(box->itemData(i).toString()))box->removeItem(i);
                        for(auto it=own.begin();it!=own.end();++it)box->addItem(QStringLiteral("★ ")+it.value(),it.key());
                        box->setCurrentIndex(common&&!chosen.isEmpty()&&chosen!=had?-1:box->findData(had));
                    }
                    if(box->currentIndex()<0)box->setCurrentIndex(qMax(0,box->findData(common&&!chosen.isEmpty()?chosen:had)));   // the page hears about a change
                }
            };
            editor->listed=[relist]{relist({});};
            editor->inUse=[]{return StudioEngine::automation().alerts.look();};
            editor->use=[relist,text=QPointer<QLabel>(status)](QString id){
                if(!StudioEngine::automation().alerts.wear(id)){if(text)text->setText(QStringLiteral("Не удалось сохранить уведомления"));return;}
                relist(id);
            };
            const auto now=editor->inUse();if(StudioAlertTheme::library().find(now))editor->load(now);
            {std::lock_guard<std::mutex> lock(StudioAlerts::Source::listGuard());
                for(auto *one:StudioAlerts::Source::list())if(one->areaWidth>0&&one->areaHeight>0){static_cast<StudioAlertTheme::AlertPreview *>(editor->view)->area=QSize(int(one->areaWidth),int(one->areaHeight));break;}}
            editor->show();return;
        }
        if(key=="glass"&&op=="themes"){
            for(auto *open:QApplication::topLevelWidgets())if(open->objectName()=="StudioThemes"&&open->property("desk")=="chat"&&open->isVisible()){open->raise();open->activateWindow();return;}
            auto *editor=new StudioTheme::Editor(scroll->window());editor->setAttribute(Qt::WA_DeleteOnClose);
            const auto file=QCoreApplication::applicationDirPath()+"/../../config/studio-glass.ini";
            const auto chat=[file]{return QJsonDocument::fromJson(QSettings(file,QSettings::IniFormat).value("chat").toByteArray()).object();};
            // The page behind gets the new list, what is typed there but not saved yet stays.
            editor->listed=[chat,area=QPointer<QScrollArea>(scroll)]{
                auto *box=area?area->findChild<QComboBox *>("Field_theme"):nullptr;if(!box)return;
                const QSignalBlocker quiet(box);
                for(int i=box->count()-1;i>=0;--i)if(StudioTheme::Library::own(box->itemData(i).toString()))box->removeItem(i);
                const auto own=StudioTheme::library().names();
                for(auto it=own.begin();it!=own.end();++it)box->addItem(QStringLiteral("★ ")+it.value(),it.key());
                const int at=box->findData(chat().value("theme").toString());
                box->setCurrentIndex(-1);const_cast<QSignalBlocker &>(quiet).unblock();box->setCurrentIndex(at<0?box->findData("glass"):at);
            };
            editor->inUse=[chat]{return chat().value("theme").toString();};
            editor->use=[=](QString id){
                auto now=chat();now["theme"]=id;
                QSettings(file,QSettings::IniFormat).setValue("chat",QJsonDocument(now).toJson(QJsonDocument::Compact));
                StudioChat::settings(now);if(editor->listed)editor->listed();
            };
            const auto now=editor->inUse();if(StudioTheme::library().find(now))editor->load(now);
            editor->show();return;
        }
        if(key=="glass"){
            QSettings prefs(QCoreApplication::applicationDirPath()+"/../../config/studio-glass.ini",QSettings::IniFormat);
            QJsonObject themes{{"glass",QStringLiteral("Стекло")},{"aurora",QStringLiteral("Северное сияние")},{"manga",QStringLiteral("Манга")},{"console",QStringLiteral("Терминал")},{"sakura",QStringLiteral("Сакура")},{"lunar",QStringLiteral("Лунное золото")},{"arcade",QStringLiteral("Аркада")},{"paper",QStringLiteral("Блокнот")},{"ember",QStringLiteral("Пламя")},{"ocean",QStringLiteral("Океан")},{"minimal",QStringLiteral("Минимализм")},{"berry",QStringLiteral("Ягодный джем")},{"cyber",QStringLiteral("Киберпанк")},{"broadcast",QStringLiteral("Спорт")}};
            const QJsonObject modes{{"classic",QStringLiteral("Classic · без движения")},{"smart",QStringLiteral("Smart Flow · прокрутка длинных")},{"type",QStringLiteral("Typewriter · печать по буквам")},{"cinema",QStringLiteral("Cinematic · титры")},{"spot",QStringLiteral("Spotlight · крупный текст")}};
            const auto ownThemes=StudioTheme::library().names();
            for(auto it=ownThemes.begin();it!=ownThemes.end();++it)themes.insert(it.key(),QStringLiteral("★ ")+it.value());
            auto saved=QJsonDocument::fromJson(prefs.value("chat").toByteArray()).object();
            QJsonArray rows;
            QUrl url("http://127.0.0.1:3000/glass/index.html");
            QUrlQuery query;
            query.addQueryItem("studio","1");
            auto field=[&](QString k,QString label,QJsonValue def,int low=0,int high=0){
                auto val=op.isEmpty()?saved.value(k):fields.value(k);
                if(val.type()!=def.type())val=def;
                if(val.isDouble())val=qBound(low,val.toInt(),high);
if(k=="flowMode"&&!modes.contains(val.toString()))val=def;
                if(k=="theme")val=StudioTheme::library().current(val.toString());
                if(k=="theme"&&!themes.contains(val.toString()))val=def;
                if(k=="channel")val=val.toString().trimmed().toLower().remove(QRegularExpression("^#"));
                saved.insert(k,val);
                rows.append(QJsonObject{{"key",k},{"label",label},{"value",val},{"min",low},{"max",high},{"options",k=="theme"?themes:k=="flowMode"?modes:QJsonObject{}}});
                query.addQueryItem(k,k=="theme"&&(ownThemes.contains(val.toString())||val.toString()=="tavern")?QStringLiteral("glass"):val.toVariant().toString());
            };
            field("channel",QStringLiteral("Канал Twitch без ссылки"),QString());
            // The clover belongs to one channel, others do not see it in the list.
            const bool clover=StudioClover::allowed(saved.value("channel").toString());
            if(clover)themes.insert("clover",QStringLiteral("Клевер"));
            if(StudioTheme::allowsTavern(saved.value("channel").toString()))
                themes.insert("tavern",QStringLiteral("Tavern · За соседним столом"));
            field("theme",QStringLiteral("Тема"),clover?QStringLiteral("clover"):QStringLiteral("glass"));
            field("fontSize",QStringLiteral("Размер шрифта, %"),100,40,175);   // as much as Chat.hpp draws
            // The size belongs to the sources. They are changed only when these two fields were edited,
            // otherwise a chat resized with the mouse would jump back.
            QSize area(420,720);
            bool present=false;
            struct Areas {QSize *size;bool *found;bool set;} areas{&area,&present,false};
            const auto eachChat=[](void *ptr,obs_source_t *src){
                auto &all=*static_cast<Areas *>(ptr);
                if(QByteArray(obs_source_get_unversioned_id(src))!="kr4v3r_chat")return true;
                long long w=all.size->width(),h=all.size->height();
                if(StudioResize::size(src,w,h,all.set)){*all.size=QSize(int(w),int(h));*all.found=true;}
                return all.set;
            };
            obs_enum_sources(eachChat,&areas);
            const auto shownArea=worker->property("chatArea").toSize();
            if(!present&&shownArea.isValid())area=shownArea;
            const auto wanted=op.isEmpty()?area:QSize(qBound(200,fields.value("chatWidth").toInt(area.width()),1920),qBound(100,fields.value("chatHeight").toInt(area.height()),2160));
            const bool resizeChat=!op.isEmpty()&&(!present||wanted!=shownArea);
            if(op.isEmpty()||resizeChat)area=wanted;
            rows.append(QJsonObject{{"key","chatWidth"},{"label",QStringLiteral("Ширина чата, пикселей")},{"value",area.width()},{"min",200},{"max",1920}});
            rows.append(QJsonObject{{"key","chatHeight"},{"label",QStringLiteral("Высота чата, пикселей")},{"value",area.height()},{"min",100},{"max",2160}});
            field("maxMessages",QStringLiteral("Сообщений (0 — авто)"),0,0,100);
            field("lifetime",QStringLiteral("Время показа, с (0 — постоянно)"),30,0,3600);
            field("flowMode",QStringLiteral("ChatFlow: движение текста"),QStringLiteral("classic"));
            field("flowLines",QStringLiteral("ChatFlow: видимых строк"),3,2,5);
            field("flowSpeed",QStringLiteral("ChatFlow: скорость, знаков или пикселей в секунду"),30,10,80);
            field("flowFade",QStringLiteral("ChatFlow: затухание краёв"),true);
            field("flowAdaptive",QStringLiteral("ChatFlow: больше времени на длинные"),true);
            field("showAvatars",QStringLiteral("Аватарки Twitch через IVR"),true);
            field("showEmotes",QStringLiteral("Эмоуты Twitch, 7TV, BTTV и FFZ"),true);
            field("showTime",QStringLiteral("Время сообщения"),false);
            field("hideBots",QStringLiteral("Скрывать ботов"),true);
            field("bots",QStringLiteral("Мои боты (ники через запятую)"),QString());
            field("hideProjects",QStringLiteral("Скрывать ответы KR4V3R Music и фамильяров"),true);
            // The web version has the same list under another name.
            if(saved.value("hideBots").toBool())query.addQueryItem("ignoredUsers",QStringList(StudioChat::ownBots(saved.value("bots").toString()).values()).join(','));
            url.setQuery(query);
            if(!op.isEmpty()){
                if(!QRegularExpression("^[a-z0-9_]{1,25}$").match(saved.value("channel").toString()).hasMatch()){
                    status->setText(QStringLiteral("Укажи логин Twitch латиницей, без ссылки"));return;
                }
                prefs.setValue("chat",QJsonDocument(saved).toJson(QJsonDocument::Compact));
                prefs.sync();
                if(prefs.status()!=QSettings::NoError){status->setText(QStringLiteral("Ошибка записи настроек чата"));return;}
                StudioChat::settings(saved);
                obs_enum_sources([](void *ptr,obs_source_t *src){
                    if(QByteArray(obs_source_get_unversioned_id(src))!="browser_source")return true;
                    OBSDataAutoRelease cfg=obs_source_get_settings(src);
                    QUrl old(QString::fromUtf8(obs_data_get_string(cfg,"url")));
                    const auto &next=*static_cast<QUrl *>(ptr);
                    if(old.matches(next,QUrl::RemoveQuery)&&QUrlQuery(old).queryItemValue("studio")=="1"&&old!=next){
                        OBSDataAutoRelease patch=obs_data_create();
                        obs_data_set_string(patch,"url",next.toEncoded().constData());
                        obs_source_update(src,patch);
                    }
                    return true;
                },&url);
                if(op=="add")studioOverlay(url,false,true,"studio_chat");
                if(resizeChat){areas.set=true;obs_enum_sources(eachChat,&areas);}
                if(op=="web"&&!studioOverlay(url,false,true).isEmpty())ensureOverlay();
            }
            worker->setProperty("chatArea",area);
            QJsonArray actions{QJsonObject{{"key","save"},{"label",QStringLiteral("Сохранить")}},QJsonObject{{"key","add"},{"label",QStringLiteral("На сцены • нативный чат…")}},QJsonObject{{"key","web"},{"label",QStringLiteral("На сцены • веб-версия…")}}};
            QJsonObject card{{"title",QStringLiteral("KR4V3R Chat • Общие настройки канала. Настройки применяются ко всем сценам.")},{"fields",rows},{"actions",actions}};
            QJsonObject own{{"title",QStringLiteral("Своя тема чата")},{"text",QStringLiteral("Соберите оформление мышкой, добавьте свои картинки, обменяйтесь темой с другим стримером или попросите ChatGPT сделать её по описанию. Свои темы отмечены звёздочкой ★ в списке «Тема» и работают в нативном чате.")},{"actions",QJsonArray{QJsonObject{{"key","themes"},{"label",QStringLiteral("Открыть редактор тем…")}}}}};
            const auto view=StudioChat::Screen::load();
            const auto row=[&](QString k,QString label,QJsonValue def,int low=0,int high=0){
                auto val=view.value(k);if(val.type()!=def.type())val=def;if(val.isDouble())val=qBound(low,val.toInt(),high);
                return QJsonObject{{"key",k},{"label",label},{"value",val},{"min",low},{"max",high}};
            };
            QJsonObject game{{"id","screen"},{"title",QStringLiteral("Чат поверх игры")},{"text",QStringLiteral("Чат виден на вашем экране поверх игры и других программ, клики проходят сквозь него. Тема и фильтры те же, что у чата на стриме. Прозрачность, размер и время показа здесь только для вас, зрители их не видят. Чем меньше фон темы, тем заметнее подложка. Игра должна работать в режиме «Без рамки» или «В окне», поверх полного экрана Windows его не покажет.")},
                {"fields",QJsonArray{row("on",QStringLiteral("Включить"),false),row("private",QStringLiteral("Скрыть от записи и трансляции экрана"),true),row("fill",QStringLiteral("Фон сообщений, % (0 — только рамка и текст)"),100,0,100),row("shade",QStringLiteral("Тёмная подложка под текстом, %"),60,0,100),row("opacity",QStringLiteral("Видимость всего чата вместе с текстом, %"),90,20,100),row("fontSize",QStringLiteral("Размер шрифта, %"),100,40,175),
                    row("flow",QStringLiteral("Движение текста ChatFlow, как у зрителей"),true),row("lifetime",QStringLiteral("Время показа, с (0 — постоянно)"),30,0,3600),row("maxMessages",QStringLiteral("Сообщений (0 — авто)"),8,0,100),row("key",QStringLiteral("Клавиша показа, например Ctrl+Alt+C"),QString())}},
                {"actions",QJsonArray{QJsonObject{{"key","screenSave"},{"label",QStringLiteral("Сохранить")}},QJsonObject{{"key","screenPlace"},{"label",QStringLiteral("Настроить место мышкой…")}}}}};
            receive->setData(QJsonDocument(QJsonObject{{"cards",QJsonArray{card,game,own}}}).toJson(QJsonDocument::Compact));
            QTimer::singleShot(0,receive,[receive](){receive->trigger();});
            return;
        }
        if(key=="shout"&&op=="send"){
            auto login=fields.value("login").toString().trimmed().toLower().remove(QRegularExpression("^@"));
            if(!QRegularExpression("^[a-z0-9_]{1,25}$").match(login).hasMatch()){
                status->setText(QStringLiteral("Укажи логин Twitch без ссылки"));return;
            }
            fields["login"]=login;
        }
        if(key=="tts"&&op=="say"&&fields.value("text").toString().trimmed().isEmpty()){
            status->setText(QStringLiteral("Введи фразу для озвучки"));return;
        }
        if(key=="donate"&&op=="save"&&(fields.value("title").toString().trimmed().isEmpty()||fields.value("target").toDouble()<=0)){
            status->setText(QStringLiteral("Укажи название и сумму сбора больше нуля"));return;
        }
        if(StudioEngine::standalone()){
            receive->setData(QJsonDocument(key=="deck"?StudioEngine::savedDeck(op,id,status,fields):key=="donate"?StudioFunds::funds().section(op,id,fields):StudioEngine::automation().section(key,op,fields,id)).toJson(QJsonDocument::Compact));
            QTimer::singleShot(0,receive,[receive](){receive->trigger();});
            return;
        }
        QJsonObject req{{"page",key},{"op",op},{"id",id},{"fields",fields}};
        status->setText(QStringLiteral("Загрузка…"));
        scroll->setEnabled(false);reload->setEnabled(false);
        worker->write(QByteArray("SECTION ")+QJsonDocument(req).toJson(QJsonDocument::Compact)+'\n');
    };
    if(key!="glass"&&key!="timers"&&key!="goals")connect(worker,&QProcess::finished,dock,[scroll,reload,status](int,QProcess::ExitStatus){
        scroll->setEnabled(false);reload->setEnabled(true);status->setText(QStringLiteral("Сервис остановлен"));
    });
    connect(reload,&QPushButton::clicked,dock,[request](){request({},{},{});});
    connect(more,&QPushButton::clicked,dock,[advanced](){advanced();});
    connect(receive,&QAction::triggered,dock,[=](){
        const auto data=QJsonDocument::fromJson(receive->data().toByteArray()).object();
        reload->setEnabled(true);scroll->setEnabled(true);
        if(data.contains("error")){status->setText(data.value("error").toString());return;}
        const auto cards=data.contains("state")&&!data.contains("cards")?StudioEngine::serviceCards(key,data.value("state").toObject()):data.value("cards").toArray();
        status->setText((key=="timers"||key=="goals")&&!data.value("cards").toArray().isEmpty()?QStringLiteral("Локально • Studio"):key=="glass"?QStringLiteral("Glass Chat • Qt"):cards.isEmpty()?QStringLiteral("Настройте действия в расширенных настройках"):QStringLiteral("●  Подключено"));
        if(data.contains("notice"))status->setText(data.value("notice").toString());
        const int offset=scroll->verticalScrollBar()->value();
        auto *content=new QWidget;content->setObjectName("SectionStack");
        auto *stack=new QGridLayout(content);
        for(const auto value:cards){
            const auto card=value.toObject();
            const auto id=card.value("id").toString();
            auto *frame=new QFrame(content);
            frame->setObjectName("NativeCard");
            auto *inside=new QVBoxLayout(frame);
            StudioLook::density(inside,16,10);
            auto *heading=new QLabel(card.value("title").toString(),frame);
            heading->setObjectName("NativeHeading");heading->setTextFormat(Qt::PlainText);
            heading->setWordWrap(true);
            inside->addWidget(heading);
            if(!card.value("text").toString().isEmpty()){
                auto *text=new QLabel(card.value("text").toString(),frame);
                text->setTextFormat(Qt::PlainText);text->setWordWrap(true);text->setTextInteractionFlags(Qt::TextSelectableByMouse);
                inside->addWidget(text);
            }
            if(card.contains("tiles")){
                auto *pad=new QGridLayout;pad->setSpacing(10);inside->addLayout(pad);
                int place=0;
                for(const auto entry:card.value("tiles").toArray()){
                    const auto item=entry.toObject();
                    auto *tile=new StudioDeckTile(item.value("icon").toString()+(item.value("icon").toString().isEmpty()?"":"\n")+item.value("name").toString(),item.value("id").toString(),frame);
                    tile->dropped=[request,item](QString other){request("deckMove",other,{{"place",item.value("id")}});};
                    tile->setObjectName("DeckTile");tile->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
                    tile->setToolTip(item.value("name").toString()+(item.value("key").toString().isEmpty()?QString():"\n"+item.value("key").toString()));
                    auto paint=[tile,item](){
                        const int lit=StudioEngine::macroLit(item);
                        if(tile->property("lit").isValid()&&tile->property("lit").toInt()==lit)return;
                        tile->setProperty("lit",lit);
                        QColor base(item.value("color").toString("#2a2a30")),on(item.value("activeColor").toString());
                        if(!base.isValid())base=QColor("#2a2a30");
                        if(lit==1&&on.isValid())base=on;
                        const bool pale=base.red()*299+base.green()*587+base.blue()*114>150000;
                        tile->setStyleSheet(QString("QPushButton#DeckTile{background:%1;color:%2;border:3px solid %3;border-radius:9px;margin:0;padding:6px;min-height:66px;max-height:66px;font-weight:600;} QPushButton#DeckTile:hover{border-color:#9aa6b2;} QPushButton#DeckTile[drop=\"true\"]{border:3px dashed #4cecc8;}").arg(base.name(),pale?"#101010":"#ffffff",lit==1?"#4cecc8":base.lighter(125).name()));
                    };
                    paint();
                    auto *watch=new QTimer(tile);connect(watch,&QTimer::timeout,tile,[tile,paint](){if(tile->isVisible())paint();});watch->start(700);
                    connect(tile,&QPushButton::clicked,frame,[request,item](){request("run",item.value("id").toString(),{});});
                    pad->setRowMinimumHeight(place/4,86);pad->addWidget(tile,place/4,place%4,Qt::AlignTop);++place;
                }
                for(int column=0;column<4;++column)pad->setColumnStretch(column,1);
            }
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
            if(card.contains("site")){
                auto *site=new QPushButton(QStringLiteral("Открыть сайт за ключом"),frame);
                site->setFlat(true);inside->addWidget(site,0,Qt::AlignLeft);
                connect(site,&QPushButton::clicked,frame,[address=card.value("site").toString()](){QDesktopServices::openUrl(QUrl(address));});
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
                if(key=="clips"&&k=="micName"){
                    choices.insert("",QStringLiteral("Найти по названию"));
                    if(!v.toString().isEmpty())choices.insert(v.toString(),v);
                    obs_enum_sources([](void *ctx,obs_source_t *src){
                        if(obs_source_get_output_flags(src)&OBS_SOURCE_AUDIO){
                            const auto label=QString::fromUtf8(obs_source_get_name(src));
                            static_cast<QJsonObject *>(ctx)->insert(label,label);
                        }
                        return true;
                    },&choices);
                }
                if(key!="goals"||id.isEmpty())values->insert(k,v);
                QWidget *widget=nullptr;
                if(field.value("choices").isArray()){
                    // Ordered list: pairs of value and label.
                    auto *input=new QComboBox(frame);
                    input->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
                    input->setMinimumContentsLength(18);
                    for(const auto choice:field.value("choices").toArray())input->addItem(choice.toArray().at(1).toString(),choice.toArray().at(0).toString());
                    input->setCurrentIndex(qMax(0,input->findData(v.toString())));
                    values->insert(k,input->currentData().toString());
                    connect(input,&QComboBox::currentIndexChanged,frame,[values,content,k,input](int){content->setProperty("edited",true);values->insert(k,input->currentData().toString());});
                    widget=input;
                }else if(!choices.isEmpty()){
                    auto *input=new QComboBox(frame);
                    for(auto it=choices.begin();it!=choices.end();++it)input->addItem(it.value().toString(),it.key());
                    input->setCurrentIndex(input->findData(v.toString()));
                    connect(input,&QComboBox::currentIndexChanged,frame,[values,content,k,input](int){content->setProperty("edited",true);values->insert(k,input->currentData().toString());});
                    widget=input;
                }else if(v.isBool()){
                    auto *input=new QCheckBox(frame);input->setChecked(v.toBool());
                    connect(input,&QCheckBox::toggled,frame,[values,content,k](bool on){content->setProperty("edited",true);values->insert(k,on);});
                    widget=input;
                }else if(v.isDouble()){
                    auto *input=new QDoubleSpinBox(frame);input->setRange(k=="value"?-1.e9:0,1.e9);
                    if(field.contains("max"))input->setRange(field.value("min").toInt(),field.value("max").toInt());
                    input->setDecimals(field.contains("decimals")?field.value("decimals").toInt():k=="amount"||k=="minutes"||k=="target"||k=="value"?2:0);input->setValue(v.toDouble());
                    connect(input,&QDoubleSpinBox::valueChanged,frame,[values,content,k](double num){content->setProperty("edited",true);values->insert(k,num);});
                    widget=input;
                }else{
                    auto *input=new QLineEdit(v.toString(),frame);input->setMaxLength(500);
                    if(field.value("secret").toBool()){input->setEchoMode(QLineEdit::Password);input->setPlaceholderText(field.value("hint").toString());}
                    input->setReadOnly(field.value("readOnly").toBool());
                    if(field.contains("file")){
                        // "media" and "audio" pick alert files, true picks a picture for a donation design.
                        const auto kind=field.value("file").toString();
                        const auto filter=kind=="media"?QStringLiteral("Видео и картинки (*.mp4 *.webm *.mov *.mkv *.gif *.png *.jpg *.jpeg *.webp *.mp3 *.wav *.ogg)"):
                            kind=="audio"?QStringLiteral("Звук (*.mp3 *.wav *.ogg *.opus *.m4a *.flac)"):QStringLiteral("Картинки (*.png *.jpg *.jpeg *.gif *.webp)");
                        input->setReadOnly(true);
                        auto *choose=input->addAction(QIcon(":/res/images/sources/image.svg"),QLineEdit::TrailingPosition);
                        choose->setToolTip(QStringLiteral("Выбрать файл"));
                        input->setPlaceholderText(QStringLiteral("Нажмите на значок справа"));
                        connect(choose,&QAction::triggered,input,[input,filter](){
                            const auto path=QFileDialog::getOpenFileName(input,QStringLiteral("Выбор файла"),{},filter);
                            if(!path.isEmpty())input->setText(path);
                        });
                        QPixmap cross(32,32);cross.fill(Qt::transparent);
                        {QPainter ink(&cross);ink.setRenderHint(QPainter::Antialiasing);ink.setPen(QPen(QColor("#ff9797"),3,Qt::SolidLine,Qt::RoundCap));ink.drawLine(9,9,23,23);ink.drawLine(23,9,9,23);}
                        auto *none=input->addAction(QIcon(cross),QLineEdit::TrailingPosition);
                        none->setToolTip(QStringLiteral("Убрать файл"));
                        connect(none,&QAction::triggered,input,[input](){input->clear();});
                    }
                    connect(input,&QLineEdit::textChanged,frame,[values,content,k](QString str){content->setProperty("edited",true);values->insert(k,str);});
                    widget=input;
                }
                widget->setObjectName("Field_"+k);
                auto *label=new QLabel(field.value("label").toString(),frame);
                label->setTextFormat(Qt::PlainText);label->setWordWrap(true);label->setBuddy(widget);
                // The label stands on the line of its field, not above it.
                if(!qobject_cast<QCheckBox *>(widget)){label->setMinimumHeight(widget->sizeHint().height());label->setAlignment(Qt::AlignLeft|Qt::AlignVCenter);}
                form->addRow(label,widget);
            }
            auto *actions=new StudioMusic::Flow;
            inside->addLayout(actions);
            int i=0;
            for(const auto entry:card.value("actions").toArray()){
                auto act=entry.toObject();
                auto op=act.value("key").toString();
                auto *btn=new QPushButton(act.value("label").toString(),frame);
                const bool confirm=op=="manual"||op=="remove"||op=="delete"||op=="clear"||op=="reset"||op=="forget"||op=="removeManual"||op=="designRemove"||op=="commandDelete"||op=="timerDelete"||op=="rewardDelete"||op=="voiceDelete"||op=="forgetGame"||op=="forgetAzure"||op=="momentDelete"||op=="momentsClear"||op=="unfollowsClear"||op=="ban"||op=="pollCancel"||op=="predictionCancel"||op=="predictionResolve"||op=="clearChat"||op=="rewardRefund";
                if(confirm)btn->setObjectName("NativeRemove");
                else if(!i&&op!="eventsClear")btn->setObjectName("NativePrimary");
                actions->addWidget(btn);++i;
                connect(btn,&QPushButton::clicked,frame,[request,id,op,values,confirm,btn](){
                    if(confirm&&QMessageBox::question(btn,btn->text(),QStringLiteral("Подтвердить действие?"),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
                    request(op,id,*values);
                });
            }
            if(card.contains("link")){
                auto *add=new QPushButton(QStringLiteral("＋ На сцены…"),frame);
                actions->addWidget(add);
                connect(add,&QPushButton::clicked,frame,[studioOverlay,card,key,id](){
                    studioOverlay(QUrl(card.value("link").toString()),false,false,(key=="timers"||key=="goals"||(key=="donate"&&StudioEngine::standalone()))?id:(key=="alerts"?QStringLiteral("alerts"):key=="tts"&&StudioEngine::standalone()?QStringLiteral("speech"):QString()));
                });
            }
            inside->addStretch(1); // cards of one row have the same height, the content stays on top
            StudioLook::formCard(frame,form,actions);
            stack->addWidget(frame,stack->count(),0);
        }
        StudioLook::cards(scroll->viewport(),stack,key);
        scroll->setWidget(content);
        QTimer::singleShot(0,scroll,[scroll,offset](){scroll->verticalScrollBar()->setValue(offset);});
    });
    // News from the services: a hidden page waits until it is shown, and nothing is rebuilt under the hands of the user.
    auto *news=new QTimer(dock);news->setSingleShot(true);
    connect(news,&QTimer::timeout,dock,[=](){
        const auto *focus=QApplication::focusWidget();
        const bool typing=scroll->widget()&&scroll->widget()->property("edited").toBool();
        const bool inside=focus&&scroll->isAncestorOf(focus)&&(qobject_cast<const QLineEdit *>(focus)||qobject_cast<const QAbstractSpinBox *>(focus))&&!focus->property("readOnly").toBool();
        if(!dock->isVisible()||dock->window()->isMinimized()||typing||inside||QApplication::activePopupWidget()||QApplication::activeModalWidget()||QApplication::mouseButtons()!=Qt::NoButton){news->start(1000);return;}
        reload->click();
    });
    connect(reload,&QPushButton::clicked,news,&QTimer::stop);
    auto later=[guard=QPointer<QTimer>(news)](){if(guard&&!guard->isActive())guard->start(120);};
    if(key=="donate"&&StudioEngine::standalone())StudioFunds::funds().onChange=later;
    if(StudioEngine::standalone())StudioEngine::automation().refresh[key]=later;
    openPage(dock);
    reload->click();
};
