// Display work only. Never change OBS output FPS, encoder or audio.
auto *perfDock=new QDockWidget(QStringLiteral("Нагрузка"),this);
perfDock->setObjectName("StudioPerformance");
auto *perf = new QDialog(perfDock,Qt::Widget);
perf->setWindowFlags(Qt::Widget);
perfDock->setWidget(perf);
AddDockWidget(perfDock,Qt::RightDockWidgetArea);
perfDock->hide();
perf->setWindowTitle(QStringLiteral("KR4V3R Studio  •  Производительность"));
perf->resize(780,570);
auto *perfLayout = new QVBoxLayout(perf);
StudioLook::density(perfLayout,16,10);
auto *perfTitle=new QLabel(QStringLiteral("Производительность"),perf);
StudioLook::style(perfTitle,"font-size:25px;font-weight:700;color:white;");
perfLayout->addWidget(perfTitle);
auto *mode = new QComboBox(perf);
mode->addItems({QStringLiteral("Экономичный"),QStringLiteral("Сбалансированный"),QStringLiteral("Максимальное качество")});
mode->setCurrentIndex(qBound(0,prefs->value("performance/mode",1).toInt(),2));
mode->setAccessibleName(QStringLiteral("Режим производительности"));
auto *desc = new QLabel(perf);
desc->setWordWrap(true);
auto *tabs = new QTabWidget(perf);
auto *metricsPage=new QWidget;
auto *metricsColumn=new QVBoxLayout(metricsPage);
metricsColumn->setContentsMargins(0,0,0,0);
auto *metricsLayout=new QGridLayout;
metricsColumn->addLayout(metricsLayout);
StudioLook::density(metricsLayout,10,9);
std::array<QLabel *,6> metricValues{};
const QStringList metricLabels{QStringLiteral("Процессор"),QStringLiteral("Видеокарта"),QStringLiteral("Память"),QStringLiteral("Частота кадров"),QStringLiteral("Отрисовка"),QStringLiteral("Пропущено кадров")};
for(int i=0;i<6;++i){
    auto *tile=new QFrame(metricsPage);
    tile->setObjectName("StudioMetric");
    StudioLook::style(tile,"QFrame#StudioMetric{background:#151b22;border-radius:14px;border:1px solid #2b343d;}QLabel{background:transparent;color:#c3ced6;}");
    auto *box=new QVBoxLayout(tile);
    StudioLook::density(box,12,6);
    box->addWidget(new QLabel(metricLabels.at(i)));
    auto *number=metricValues[i]=new QLabel(QStringLiteral("—"));
    StudioLook::style(number,QStringLiteral("font-size:21px;font-weight:700;color:%1;").arg(QStringList{"#4cecc8","#5aa9ff","#bd97f7","#f2f7f9","#f2f7f9","#f2f7f9"}.at(i)));
    box->addWidget(number);
    metricsLayout->addWidget(tile,i/3,i%3);
    metricsLayout->setColumnStretch(i%3,1);
}
auto *summary = new QLabel(metricsPage);
metricsColumn->addWidget(summary);
new StudioLook::LayoutWatch(metricsPage,metricsLayout,[metricsLayout](int width){
    StudioLook::reflow(metricsLayout,width<StudioLook::metric(625,690,560)?2:3);
});
summary->setMargin(4);
summary->setWordWrap(true);
summary->setTextFormat(Qt::PlainText);
summary->setText(QStringLiteral("Собираем показатели…"));
auto *sources = new QPlainTextEdit(tabs);
sources->setReadOnly(true);
tabs->addTab(metricsPage,QStringLiteral("Нагрузка"));
tabs->addTab(sources,QStringLiteral("Источники"));
auto *boxPage=new QWidget;auto *boxLayout=new QVBoxLayout(boxPage);StudioLook::density(boxLayout,10,8);
auto *boxTitle=new QLabel(boxPage);boxTitle->setTextFormat(Qt::PlainText);boxTitle->setWordWrap(true);
StudioLook::style(boxTitle,"font-size:18px;font-weight:700;");
auto *boxTip=new QLabel(boxPage);boxTip->setTextFormat(Qt::PlainText);boxTip->setWordWrap(true);
auto *boxText=new QPlainTextEdit(boxPage);boxText->setObjectName("StudioBlackBox");boxText->setReadOnly(true);
auto *boxCopy=new QPushButton(QStringLiteral("Скопировать отчёт"),boxPage);
boxLayout->addWidget(boxTitle);boxLayout->addWidget(boxTip);boxLayout->addWidget(boxText,1);boxLayout->addWidget(boxCopy);
connect(boxCopy,&QPushButton::clicked,boxPage,[boxText](){QGuiApplication::clipboard()->setText(boxText->toPlainText());});
tabs->addTab(boxPage,QStringLiteral("Чёрный ящик"));
perfLayout->addWidget(new QLabel(QStringLiteral("Режим производительности"),perf));
perfLayout->addWidget(mode);
perfLayout->addWidget(desc);
auto *guardRow=new QHBoxLayout;
auto *autopilot=new QCheckBox(QStringLiteral("Автопилот"),perf);
autopilot->setObjectName("StudioAutopilot");
autopilot->setToolTip(QStringLiteral("Если во время записи или эфира теряются кадры, Studio сама снизит частоту предпросмотра, веб-источников и индикаторов, а потом вернёт обратно.\nКодировщик, качество эфира и звук не меняются."));
autopilot->setChecked(prefs->value("performance/autopilot",true).toBool());
auto *combat=new QPushButton(QStringLiteral("Боевой вылет"),perf);
combat->setObjectName("StudioCombat");combat->setCheckable(true);
combat->setToolTip(QStringLiteral("Для слабого ПК и тяжёлых игр: предпросмотр и веб-источники сразу 15 FPS, индикаторы реже. Держится, пока не выключите.\nКодировщик, качество эфира и звук не меняются."));
combat->setChecked(prefs->value("performance/combat",false).toBool());
StudioLook::style(combat,"QPushButton#StudioCombat:checked{background:#4a3414;color:#ffd38a;border:1px solid #b98432;}");
auto *guardState=new QLabel(perf);guardState->setWordWrap(true);
guardRow->addWidget(autopilot);guardRow->addWidget(combat);guardRow->addWidget(guardState,1);
perfLayout->addLayout(guardRow);
perfLayout->addWidget(tabs,1);
auto *notice = new QLabel(QStringLiteral("При сворачивании предпросмотр приостанавливается. Звук, запись и эфир продолжаются. Частота кадров трансляции не меняется."),perf);
notice->setWordWrap(true);
perfLayout->addWidget(notice);
auto *perfClose = new QPushButton(QStringLiteral("Готово"),perf);
perfLayout->addWidget(perfClose);
connect(perfClose,&QPushButton::clicked,perf,[perfDock,homeKey,pageHost](){if(pageHost->isAncestorOf(perfDock))homeKey->click();else perfDock->hide();});
auto guard=std::make_shared<StudioGuard::Guard>();
guard->autopilot=autopilot->isChecked();guard->combat=combat->isChecked();
// The mode is the choice of the user, the autopilot and the combat mode only lower it for a time.
auto applyLoad=[mode,desc,beat,guard](){
    const int index=mode->currentIndex();
    const auto now=StudioGuard::limits(guard->level(),index==0?15:index==1?30:0,index==0?2000:index==1?1000:500);
    studio_set_browser_limit(now.browser);
    studio_set_preview_limit(now.preview);
    if(beat->interval()!=now.beat)beat->setInterval(now.beat);
    desc->setText((now.browser ? QStringLiteral("Браузерные источники до %1 FPS").arg(now.browser) :
                    QStringLiteral("Браузерные источники без дополнительного лимита")) +
                 (now.preview?QStringLiteral("  •  Предпросмотр до %1 FPS").arg(now.preview):QString()) +
                 QStringLiteral("  •  Индикаторы каждые %1 с").arg(now.beat/1000.0,0,'f',1));
};
auto applyMode = [prefs,applyLoad](int index) {
    applyLoad();
    prefs->setValue("performance/mode",index);
    prefs->sync();
};
connect(mode,&QComboBox::currentIndexChanged,perf,applyMode);
applyMode(mode->currentIndex());
class StudioVisibility final : public QObject {
    QTimer *timer;
public:
    StudioVisibility(QObject *parent,QTimer *t) : QObject(parent),timer(t) {}
    bool eventFilter(QObject *,QEvent *event) override {
        if (event->type()==QEvent::Hide) timer->stop();
        if (event->type()==QEvent::Show) timer->start();
        return false;
    }
};
headRow->installEventFilter(new StudioVisibility(headRow,beat));
auto *poll = new QTimer(perf);
poll->setInterval(2000);
struct StudioMetrics {
    os_cpu_usage_info_t *cpu = os_cpu_usage_info_start();
    StudioEngineMeter gpu;
    ~StudioMetrics() { if (cpu) os_cpu_usage_info_destroy(cpu); }
};
auto meters = std::make_shared<std::unique_ptr<StudioMetrics>>();
// The source profiler works for the open tab and for a few seconds while the black box looks for the culprit.
auto profileTab = [tabs,perf](int index) {
    const bool active = (index==1 && perf->isVisible() && !perf->isMinimized()) || tabs->property("searching").toBool();
    if (tabs->property("profiling").toBool()==active) return;
    source_profiler_enable(active);
    source_profiler_gpu_enable(active);
    tabs->setProperty("profiling",active);
};
connect(tabs,&QTabWidget::currentChanged,perf,profileTab);
class StudioPerfVisibility final : public QObject {
public:
    std::function<void(bool)> change;
    explicit StudioPerfVisibility(QObject *owner) : QObject(owner) {}
    bool eventFilter(QObject *,QEvent *event) override {
        if (event->type()==QEvent::Hide) change(false);
        if (event->type()==QEvent::Show) change(true);
        return false;
    }
};
auto *perfVisibility = new StudioPerfVisibility(perf);
perfVisibility->change=[profileTab,tabs,poll](bool visible) {
    profileTab(visible ? tabs->currentIndex() : -1);
    if (visible) poll->start();
    else poll->stop();
};
perf->installEventFilter(perfVisibility);
connect(perf,&QDialog::finished,perf,[poll,profileTab,meters](int) {
    poll->stop();
    profileTab(-1);
    meters->reset();
});
connect(poll,&QTimer::timeout,perf,[perf,tabs,sources,summary,meters,metricValues]() {
    if (!perf->isVisible() || perf->isMinimized() || !*meters) return;
    if (tabs->currentIndex()==2) return;
    if (tabs->currentIndex()==1) {
        QStringList rows;
        obs_enum_sources([](void *data,obs_source_t *src) {
            if (!obs_source_active(src)) return true;
            profiler_result_t costs{};
            const QString name=QString::fromUtf8(obs_source_get_name(src));
            auto *list=static_cast<QStringList *>(data);
            if (!source_profiler_fill_result(src,&costs)) list->append(name+QStringLiteral("  •  —"));
            else list->append(QStringLiteral("%1   •   %2 / %3 / %4").arg(name)
                .arg(double(costs.tick_avg)/1e6,0,'f',3).arg(double(costs.render_sum)/1e6,0,'f',3)
                .arg(costs.render_gpu_sum ? QString::number(double(costs.render_gpu_sum)/1e6,'f',3) : QStringLiteral("—")));
            return true;
        },&rows);
        const auto text=QStringLiteral("Активные источники   •   мс на кадр\nОбновление / отрисовка CPU / отрисовка GPU\n\n")+
            (rows.isEmpty()?QStringLiteral("Нет активных источников"):rows.join("\n"));
        if (sources->toPlainText()!=text) {
            const int pos=sources->verticalScrollBar()->value();
            sources->setPlainText(text);
            sources->verticalScrollBar()->setValue(pos);
        }
        return;
    }
    auto &m=**meters;
    metricValues[0]->setText(m.cpu?QString::number(os_cpu_usage_info_query(m.cpu),'f',1)+" %":QStringLiteral("—"));
    metricValues[1]->setText(m.gpu.read());
    metricValues[2]->setText(QString::number(qulonglong(os_get_proc_resident_size()/1048576))+QStringLiteral(" МиБ"));
    metricValues[3]->setText(QString::number(obs_get_active_fps(),'f',1)+" FPS");
    metricValues[4]->setText(QString::number(double(obs_get_average_frame_time_ns())/1e6,'f',2)+QStringLiteral(" мс"));
    metricValues[5]->setText(QString::number(obs_get_lagged_frames()));
    summary->setText(QStringLiteral("Всего кадров %1. CPU и память основного процесса. GPU показывает самый загруженный движок процесса.").arg(obs_get_total_frames()));
});
auto *perfKey=nav(8,QStringLiteral("Нагрузка"),QStringLiteral("Производительность"),[perf,meters,poll,profileTab,tabs,openPage,perfDock]() {
    if (!*meters) *meters=std::make_unique<StudioMetrics>();
    perf->show();
    openPage(perfDock);
    profileTab(tabs->currentIndex());
    poll->start();
});
// STUDIO_GUARD
if (qEnvironmentVariable("KR4V3R_UI_CHECK")=="1") {
    QTimer::singleShot(12500,perf,[perfKey]() { perfKey->click(); });
    QTimer::singleShot(15500,perf,[perf,mode,tabs]() {
        perf->grab().save(QStringLiteral("studio-performance.png"));
        tabs->setCurrentIndex(2);perf->grab().save(QStringLiteral("studio-blackbox.png"));
        mode->setCurrentIndex(0);
        tabs->setCurrentIndex(1);
    });
    // The real preview window is drawn less often and returns to its full speed.
    QTimer::singleShot(20000,perf,[this,perf,applyLoad]() {
        auto drawn=std::make_shared<std::atomic<int>>(0);
        auto count=std::make_shared<QList<int>>();
        auto *display=ui->preview->GetDisplay();
        auto tick=+[](void *data,uint32_t,uint32_t){++*static_cast<std::atomic<int> *>(data);};
        obs_display_add_draw_callback(display,tick,drawn.get());
        auto *step=new QTimer(perf);
        connect(step,&QTimer::timeout,perf,[this,drawn,count,tick,step,applyLoad]() {
            count->append(drawn->exchange(0));
            if(count->size()==1){studio_set_preview_limit(15);return;}
            if(count->size()==2){studio_set_preview_limit(30);return;}
            step->stop();step->deleteLater();
            obs_display_remove_draw_callback(ui->preview->GetDisplay(),tick,drawn.get());
            applyLoad();
            const bool good=count->at(0)*10>count->at(1)*14&&count->at(1)>=15&&count->at(1)<=34&&count->at(2)>count->at(1)&&count->at(2)<=66&&studio_preview_limit()==0;
            blog(good?LOG_INFO:LOG_WARNING,good?"Studio preview limit verified: %d, %d, %d":"Studio preview limit failed: %d, %d, %d",count->at(0),count->at(1),count->at(2));
        });
        step->start(2000);
    });
    QTimer::singleShot(18500,perf,[perf,mode,homeKey]() {
        if (studio_browser_limit()==15) perf->grab().save(QStringLiteral("studio-sources.png"));
        mode->setCurrentIndex(1);
        homeKey->click();
    });
}
