// Display work only. Never change OBS output FPS, encoder or audio.
auto *perf = new QDialog(this);
perf->setWindowTitle(QStringLiteral("KR4V3R Studio  •  Производительность"));
perf->resize(610,470);
auto *perfLayout = new QVBoxLayout(perf);
auto *mode = new QComboBox(perf);
mode->addItems({QStringLiteral("Экономичный"),QStringLiteral("Сбалансированный"),QStringLiteral("Максимальное качество")});
mode->setCurrentIndex(qBound(0,prefs->value("performance/mode",1).toInt(),2));
mode->setAccessibleName(QStringLiteral("Режим производительности"));
auto *desc = new QLabel(perf);
desc->setWordWrap(true);
auto *tabs = new QTabWidget(perf);
auto *summary = new QLabel(tabs);
summary->setMargin(16);
summary->setWordWrap(true);
summary->setTextFormat(Qt::PlainText);
summary->setText(QStringLiteral("Собираем показатели…"));
auto *sources = new QPlainTextEdit(tabs);
sources->setReadOnly(true);
tabs->addTab(summary,QStringLiteral("Нагрузка"));
tabs->addTab(sources,QStringLiteral("Источники"));
perfLayout->addWidget(new QLabel(QStringLiteral("Режим производительности"),perf));
perfLayout->addWidget(mode);
perfLayout->addWidget(desc);
perfLayout->addWidget(tabs,1);
auto *notice = new QLabel(QStringLiteral("При сворачивании предпросмотр приостанавливается. Звук, запись и эфир продолжаются. Частота кадров трансляции не меняется."),perf);
notice->setWordWrap(true);
perfLayout->addWidget(notice);
auto *perfClose = new QPushButton(QStringLiteral("Готово"),perf);
perfLayout->addWidget(perfClose);
connect(perfClose,&QPushButton::clicked,perf,&QDialog::accept);
auto applyMode = [prefs,desc,beat](int index) {
    const int limit = index==0 ? 15 : index==1 ? 30 : 0;
    studio_set_browser_limit(limit);
    beat->setInterval(index==0 ? 2000 : index==1 ? 1000 : 500);
    desc->setText((limit ? QStringLiteral("Браузерные источники до %1 FPS").arg(limit) :
                    QStringLiteral("Браузерные источники без дополнительного лимита")) +
                 QStringLiteral("  •  Индикаторы каждые %1 с").arg(beat->interval()/1000.0,0,'f',1));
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
auto profileTab = [tabs,perf](int index) {
    const bool active = index==1 && perf->isVisible() && !perf->isMinimized();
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
connect(poll,&QTimer::timeout,perf,[perf,tabs,sources,summary,meters]() {
    if (!perf->isVisible() || perf->isMinimized() || !*meters) return;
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
    summary->setText(QStringLiteral("CPU    %1     •     GPU    %2     •     ОЗУ    %3 МиБ\n\n"
        "Частота    %4 FPS     •     Отрисовка    %5 мс\n\n"
        "Пропуски отрисовки    %6 из %7 кадров\n\n"
        "CPU и память основного процесса. GPU — самый загруженный движок этого процесса. Прочерк означает, что данных нет.")
        .arg(m.cpu ? QString::number(os_cpu_usage_info_query(m.cpu),'f',1)+" %" : QStringLiteral("—"))
        .arg(m.gpu.read()).arg(qulonglong(os_get_proc_resident_size()/1048576))
        .arg(obs_get_active_fps(),0,'f',1).arg(double(obs_get_average_frame_time_ns())/1e6,0,'f',2)
        .arg(obs_get_lagged_frames()).arg(obs_get_total_frames()));
});
auto *perfKey=nav(8,QStringLiteral("Нагрузка"),QStringLiteral("Производительность"),[perf,meters,poll,profileTab,tabs]() {
    if (!*meters) *meters=std::make_unique<StudioMetrics>();
    perf->show();
    perf->raise();
    profileTab(tabs->currentIndex());
    poll->start();
});
if (qEnvironmentVariable("KR4V3R_UI_CHECK")=="1") {
    QTimer::singleShot(12500,perf,[perfKey]() { perfKey->click(); });
    QTimer::singleShot(15500,perf,[perf,mode,tabs]() {
        perf->grab().save(QStringLiteral("studio-performance.png"));
        mode->setCurrentIndex(0);
        tabs->setCurrentIndex(1);
    });
    QTimer::singleShot(18500,perf,[perf,mode]() {
        if (studio_browser_limit()==15) perf->grab().save(QStringLiteral("studio-sources.png"));
        mode->setCurrentIndex(1);
        perf->accept();
    });
}
