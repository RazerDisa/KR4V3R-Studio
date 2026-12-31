// The black box: counters once a second, reports of the last broadcasts and records, autopilot. See Guard.hpp.
struct StudioProbe {                                         // the card is asked in the background: the first answer takes a second
    std::atomic<int> gpu{-1};std::atomic<bool> busy{false};
    static void ask(const std::shared_ptr<StudioProbe> &self){
        if(self->busy.exchange(true))return;
        std::thread([self](){
            StudioEngineMeter meter;
            std::this_thread::sleep_for(std::chrono::milliseconds(900));
            self->gpu=qRound(meter.use().all);self->busy=false;
        }).detach();
    }
};
struct StudioWatch {
    QList<StudioGuard::Session> old;                         // newest first
    std::shared_ptr<StudioProbe> probe=std::make_shared<StudioProbe>();
    qint64 asked=0,search=0,saved=0,idleBefore=0,totalBefore=0;
    int level=0;bool unread=false;
    QElapsedTimer clock;
    QString file=QCoreApplication::applicationDirPath()+"/../../config/studio-blackbox.json";
    double cpu(){
#ifdef _WIN32
        FILETIME idle,kernel,user;
        if(!GetSystemTimes(&idle,&kernel,&user))return -1;
        auto n=[](const FILETIME &t){return qint64((quint64(t.dwHighDateTime)<<32)|t.dwLowDateTime);};
        const auto i=n(idle),t=n(kernel)+n(user);
        const auto di=i-idleBefore,dt=t-totalBefore;const bool first=!totalBefore;
        idleBefore=i;totalBefore=t;
        return first||dt<=0?-1:100.0*double(dt-di)/double(dt);
#else
        return -1;
#endif
    }
    void load(){
        QFile f(file);
        if(f.open(QIODevice::ReadOnly))for(const auto &v:QJsonDocument::fromJson(f.readAll()).array())if(old.size()<5)old<<StudioGuard::unpack(v.toObject());
    }
    void save(const StudioGuard::Session *now){
        QJsonArray list;
        if(now)list.append(StudioGuard::pack(*now));
        for(const auto &s:old)if(list.size()<5)list.append(StudioGuard::pack(s));
        QSaveFile f(file);
        if(QDir().mkpath(QFileInfo(file).absolutePath())&&f.open(QIODevice::WriteOnly)&&f.write(QJsonDocument(list).toJson(QJsonDocument::Compact))>0)f.commit();
    }
};
auto watch=std::make_shared<StudioWatch>();
watch->clock.start();watch->load();
auto *loadBadge=new QPushButton(headRow);
loadBadge->setObjectName("StudioLoadBadge");loadBadge->hide();
StudioLook::style(loadBadge,"QPushButton{background:#4a3414;color:#ffd38a;border:1px solid #b98432;border-radius:8px;padding:6px 10px;font-weight:600;}QPushButton:hover{background:#5d431c;}");
headLayout->insertWidget(headLayout->indexOf(liveBadge),loadBadge);
auto showBox=[watch,guard,boxTitle,boxTip,boxText,guardState,autopilot,loadBadge,tabs](){
    const auto *now=guard->trouble();
    const auto lowered=guard->combat?QStringLiteral("Боевой вылет включён"):guard->saving()?QStringLiteral("Автопилот снизил нагрузку"):
        autopilot->isChecked()?(guard->active()?QStringLiteral("Следит за кадрами"):QStringLiteral("Включится вместе с записью или эфиром")):QString();
    if(guardState->text()!=lowered)guardState->setText(lowered);
    const bool shown=now||watch->unread;
    const auto caption=now?QStringLiteral("⚠  ")+StudioGuard::title(*now):QStringLiteral("Отчёт о нагрузке");
    if(shown){
        const auto cut=loadBadge->fontMetrics().elidedText(caption,Qt::ElideRight,330);
        if(loadBadge->text()!=cut)loadBadge->setText(cut);
        loadBadge->setToolTip(now?StudioGuard::title(*now)+"\n"+StudioGuard::advice(*now):QStringLiteral("Во время записи или эфира терялись кадры. Нажмите, чтобы увидеть причину."));
    }
    if(loadBadge->isHidden()==shown)loadBadge->setVisible(shown);
    if(!boxText->isVisible())return;
    if(tabs->currentIndex()==2&&!guard->active())watch->unread=false;
    boxTitle->setText(now?StudioGuard::title(*now):guard->active()?QStringLiteral("Всё в порядке, кадры не теряются"):QStringLiteral("Запись и эфир не идут"));
    boxTip->setText(now?StudioGuard::advice(*now):QStringLiteral("Здесь видно, почему терялись кадры и что с этим сделать. Хранятся последние 5 записей и эфиров."));
    QStringList parts;
    if(guard->active())parts<<StudioGuard::report(guard->session,true);
    for(const auto &s:watch->old)if(parts.size()<5)parts<<StudioGuard::report(s);
    const auto text=parts.isEmpty()?QStringLiteral("Отчётов пока нет. Первый появится после записи или эфира."):parts.join("\n\n");
    if(boxText->toPlainText()!=text){
        const int place=boxText->verticalScrollBar()->value();
        boxText->setPlainText(text);boxText->verticalScrollBar()->setValue(place);
    }
};
auto *guardTimer=new QTimer(perf);guardTimer->setObjectName("StudioGuardTimer");
auto guardStep=[watch,guard,applyLoad,showBox,tabs,profileTab](StudioGuard::Sample s){
    const auto now=watch->clock.elapsed();
    const int events=int(guard->session.events.size());
    const bool ended=guard->feed(s,now,QDateTime::currentMSecsSinceEpoch());
    const auto *trouble=guard->trouble();
    if(trouble&&trouble->group==StudioGuard::Group::Render){
        if(!watch->asked||now-watch->asked>4000){watch->asked=now;StudioProbe::ask(watch->probe);}
        // Ten seconds of the profiler at the start and then once in two minutes: it costs a little itself.
        if(!watch->search||now-watch->search>120000){watch->search=now;tabs->setProperty("searching",true);profileTab(tabs->currentIndex());}
    }else if(!trouble&&watch->asked&&now-watch->asked>15000){watch->asked=0;watch->probe->gpu=-1;}
    if(tabs->property("searching").toBool()){
        if(now-watch->search>3000){
            StudioGuard::Heavy worst;worst.budget=double(obs_get_frame_interval_ns())/1e6;
            obs_enum_sources([](void *data,obs_source_t *source){
                profiler_result_t cost{};
                if(!obs_source_active(source)||obs_source_is_group(source)||!source_profiler_fill_result(source,&cost))return true;
                auto &top=*static_cast<StudioGuard::Heavy *>(data);
                const double ms=qMax(double(cost.tick_avg+cost.render_sum),double(cost.render_gpu_sum))/1e6;
                if(ms>top.ms){top.ms=ms;top.name=QString::fromUtf8(obs_source_get_name(source));top.kind=QString::fromUtf8(obs_source_get_unversioned_id(source));}
                return true;
            },&worst);
            guard->blame(worst);
        }
        if(now-watch->search>10000||!guard->active()){tabs->setProperty("searching",false);profileTab(tabs->currentIndex());}
    }
    if(watch->level!=guard->level()){
        watch->level=guard->level();applyLoad();
        blog(LOG_INFO,"Studio load level %d%s",watch->level,guard->combat?" by hand":"");
    }
    if(ended){
        watch->old.prepend(guard->session);while(watch->old.size()>5)watch->old.removeLast();
        watch->unread=!guard->session.events.isEmpty();watch->search=0;watch->save(nullptr);watch->saved=0;
        for(const auto &line:StudioGuard::report(guard->session).split('\n'))blog(LOG_INFO,"Studio black box: %s",line.toUtf8().constData());
    }else if(guard->active()&&(!watch->saved||now-watch->saved>60000||events!=guard->session.events.size())){
        watch->saved=now;watch->save(&guard->session);
    }
    showBox();
};
auto readCounters=[watch](){
    StudioGuard::Sample s;
    OBSOutputAutoRelease live=obs_frontend_get_streaming_output(),record=obs_frontend_get_recording_output();
    const bool streaming=live&&obs_output_active(live),recording=record&&obs_output_active(record);
    s.active=streaming||recording;
    if(!s.active)return s;
    s.frames=obs_get_total_frames();s.lagged=obs_get_lagged_frames();
    if(auto *video=obs_get_video()){s.encoded=video_output_get_total_frames(video);s.skipped=video_output_get_skipped_frames(video);}
    if(streaming){s.sent=obs_output_get_total_frames(live);s.dropped=obs_output_get_frames_dropped(live);s.reconnecting=obs_output_reconnecting(live);}
    if(auto *encoder=obs_output_get_video_encoder(streaming?live:record)){
        const auto id=QString::fromUtf8(obs_encoder_get_id(encoder));
        s.hardware=!id.contains("x264")&&!id.contains("svt")&&!id.contains("aom");
    }
    s.fps=obs_get_active_fps();s.cpu=watch->cpu();s.gpu=watch->probe->gpu;
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS_EX info{};info.cb=sizeof(info);
    if(K32GetProcessMemoryInfo(GetCurrentProcess(),reinterpret_cast<PROCESS_MEMORY_COUNTERS *>(&info),sizeof(info)))s.memory=double(info.PrivateUsage)/1048576;
#endif
    return s;
};
connect(guardTimer,&QTimer::timeout,perf,[guardStep,readCounters](){guardStep(readCounters());});
guardTimer->start(1000);
connect(autopilot,&QCheckBox::toggled,perf,[prefs,guard,showBox](bool on){guard->autopilot=on;prefs->setValue("performance/autopilot",on);prefs->sync();showBox();});
connect(combat,&QPushButton::toggled,perf,[prefs,guard,watch,applyLoad,showBox](bool on){
    guard->combat=on;watch->level=guard->level();prefs->setValue("performance/combat",on);prefs->sync();applyLoad();showBox();
});
connect(loadBadge,&QPushButton::clicked,perf,[perfKey,tabs,showBox](){perfKey->click();tabs->setCurrentIndex(2);showBox();});
connect(tabs,&QTabWidget::currentChanged,perf,[showBox](int index){if(index==2)showBox();});
watch->level=guard->level();showBox();
