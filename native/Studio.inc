// Injected into OBSBasic::OnFirstLoad, after the scene collection has loaded.
auto *panel = new QDockWidget(QStringLiteral("KR4V3R Studio"), this);
panel->setObjectName("KR4V3RStudioMixer");
auto *scrollStudio = new QScrollArea(panel);
scrollStudio->setWidgetResizable(true);
scrollStudio->setMinimumWidth(290);
auto *body = new QWidget(scrollStudio);
scrollStudio->setWidget(body);
panel->setWidget(scrollStudio);
body->setStyleSheet("QWidget { color:#e7eef1; background:#10161b; } "
    "QPushButton, QComboBox { background:#1b252c; padding:8px; border:1px solid #334249;border-radius:7px; } "
    "QPushButton:hover { background:#22514c; } "
    "QSlider::groove:horizontal { height:5px; background:#374751; } "
    "QSlider::sub-page:horizontal { background:#58e5c4; } "
    "QSlider::handle:horizontal { background:#e9fff8; width:12px; margin:-5px 0; border-radius:6px; }");
auto *layoutStudio = new QVBoxLayout(body);
layoutStudio->setContentsMargins(14,12,14,14);
layoutStudio->setSpacing(9);
auto studioSection=[layoutStudio,body](QString name){
    auto *section=new QLabel(name,body);
    section->setStyleSheet("font-weight:600;font-size:17px;color:#effaf8;border-bottom:1px solid #2e4447;padding:10px 0 9px;");
    layoutStudio->addWidget(section);
};
studioSection(QStringLiteral("Быстрый микшер"));
auto *gridStudio = new QGridLayout;
layoutStudio->addLayout(gridStudio);
auto *inputsStudio = new QComboBox(body);
inputsStudio->setMinimumContentsLength(12);
inputsStudio->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
auto *refreshStudio = new QPushButton(QStringLiteral("Обновить"), body);
gridStudio->addWidget(inputsStudio, 0, 0, 1, 2);
gridStudio->addWidget(refreshStudio, 0, 2);
auto *monitorStudio = new QCheckBox(QStringLiteral("Слушать и выводить на дорожки"), body);
gridStudio->addWidget(monitorStudio, 1, 0, 1, 3);
const QStringList labelsStudio{QStringLiteral("Наушники"), QStringLiteral("Зрители"), QStringLiteral("Запись")};
for (int bus = 0; bus < 3; ++bus) {
    auto *slider = new QSlider(Qt::Horizontal, body);
    slider->setRange(0, 100);
    const QStringList tones{QStringLiteral("#54eaca"),QStringLiteral("#6fb6ff"),QStringLiteral("#c6a4ff")};
    slider->setStyleSheet(QStringLiteral("QSlider::sub-page:horizontal {background:%1;}").arg(tones.at(bus)));
    auto *valueLabel = new QLabel(body);
    valueLabel->setStyleSheet(QStringLiteral("color:%1;font-weight:bold;").arg(tones.at(bus)));
    gridStudio->addWidget(new QLabel(labelsStudio.at(bus), body), bus+2, 0);
    gridStudio->addWidget(slider, bus+2, 1);
    gridStudio->addWidget(valueLabel, bus+2, 2);
    connect(inputsStudio, &QComboBox::currentIndexChanged, slider, [=](int) {
        const QSignalBlocker block(slider);
        OBSSourceAutoRelease src = obs_get_source_by_uuid(inputsStudio->currentData().toString().toUtf8().constData());
        slider->setEnabled(src != nullptr);
        slider->setValue(studio_get_gain(src, bus));
        valueLabel->setText(QString::number(slider->value()) + "%");
    });
    connect(slider, &QSlider::valueChanged, body, [this, inputsStudio, valueLabel, bus](int percent) {
        OBSSourceAutoRelease src = obs_get_source_by_uuid(inputsStudio->currentData().toString().toUtf8().constData());
        if (!src) return;
        studio_set_gain(src, bus, percent);
        valueLabel->setText(QString::number(percent) + "%");
        SaveProject();
    });
}
connect(inputsStudio, &QComboBox::currentIndexChanged, body, [=](int) {
    OBSSourceAutoRelease src = obs_get_source_by_uuid(inputsStudio->currentData().toString().toUtf8().constData());
    monitorStudio->setEnabled(src != nullptr);
    monitorStudio->setChecked(src && obs_source_get_monitoring_type(src) == OBS_MONITORING_TYPE_MONITOR_AND_OUTPUT);
});
connect(monitorStudio, &QCheckBox::clicked, body, [this, inputsStudio](bool checked) {
    OBSSourceAutoRelease src = obs_get_source_by_uuid(inputsStudio->currentData().toString().toUtf8().constData());
    if (!src) return;
    obs_source_set_monitoring_type(src, checked ? OBS_MONITORING_TYPE_MONITOR_AND_OUTPUT : OBS_MONITORING_TYPE_NONE);
    SaveProject();
});
auto reloadStudio = [inputsStudio]() {
    const auto previous = inputsStudio->currentData();
    inputsStudio->clear();
    inputsStudio->addItem(QStringLiteral("Выберите источник"));
    obs_enum_sources([](void *data, obs_source_t *src) {
        if (obs_source_get_output_flags(src) & OBS_SOURCE_AUDIO)
            static_cast<QComboBox *>(data)->addItem(QString::fromUtf8(obs_source_get_name(src)),
                                                   QString::fromUtf8(obs_source_get_uuid(src)));
        return true;
    }, inputsStudio);
    const int idx = inputsStudio->findData(previous);
    if (idx > 0) inputsStudio->setCurrentIndex(idx);
};
connect(refreshStudio, &QPushButton::clicked, body, reloadStudio);
reloadStudio();
auto *hintStudio = new QLabel(QStringLiteral("Дорожка 1 — эфир, 2 — запись. Проверьте назначение в настройках вывода."), body);
hintStudio->setStyleSheet("color:#a7bac5;");
hintStudio->setWordWrap(true);
layoutStudio->addWidget(hintStudio);
auto *deviceInfo = new QLabel(body);
deviceInfo->setTextFormat(Qt::PlainText);
deviceInfo->setWordWrap(true);
auto refreshDevice = [deviceInfo]() {
    const char *deviceName = nullptr;
    obs_get_audio_monitoring_device(&deviceName,nullptr);
    deviceInfo->setText(QStringLiteral("Выход • ") + (deviceName && *deviceName ?
        QString::fromUtf8(deviceName) : QStringLiteral("По умолчанию")));
};
layoutStudio->addWidget(deviceInfo);
connect(refreshStudio,&QPushButton::clicked,body,refreshDevice);
refreshDevice();
auto *deviceHelp = new QPushButton(QStringLiteral("Как подключить звуковую карту"),body);
layoutStudio->addWidget(deviceHelp);
connect(deviceHelp,&QPushButton::clicked,body,[this]() {
    QMessageBox::information(this,QStringLiteral("Наушники и эфир"),
        QStringLiteral("В настройках аудио выберите выход карты для мониторинга. Обновите список.\n\n"
        "Наушники меняют только ваше прослушивание. Ручка PHONES обычно управляет выходом карты, а GAIN меняет входной сигнал.\n\n"
        "Не добавляйте повторно звук наушников через Loopback, стереомикшер или захват всего рабочего стола. "
        "Проверьте это короткой записью дорожки эфира."));
});
#ifdef BROWSER_AVAILABLE
auto addStudioButton = [body, layoutStudio](const QString &title, auto callback) {
    auto *btn = new QPushButton(title, body);
    layoutStudio->addWidget(btn);
    QObject::connect(btn, &QPushButton::clicked, body, callback);
};
auto studioWebPage=std::make_shared<std::function<void(QDockWidget *)>>();
auto openStudioDock = [this,studioWebPage](const QString &title, const QString &url) {
    if(qApp->property("studioNoBrowser").toBool()){statusBar()->showMessage(QStringLiteral("Chromium отключён в настройках"),5000);return;}
    if (!cef) {
        QMessageBox::warning(this, title, QStringLiteral("Модуль браузера недоступен."));
        return;
    }
    int index=extraBrowserDockNames.indexOf(title);
    if(index<0 && !url.isEmpty()){
        setProperty("studioCreateInline",!title.startsWith(QStringLiteral("Twitch • ")));
        AddExtraBrowserDock(title,url,QUuid::createUuid().toString(QUuid::Id128),false);
        setProperty("studioCreateInline",false);
        index=extraBrowserDockNames.indexOf(title);
    }
    if(!title.startsWith(QStringLiteral("Twitch • ")) && index>=0 && index<extraBrowserDocks.size() && *studioWebPage)
        (*studioWebPage)(extraBrowserDocks[index].get());
};
// MUSIC_PROVIDERS
// MUSIC_PAC_UI
studioSection(QStringLiteral("Оверлеи и события"));
addStudioButton(QStringLiteral("Сборы • Donate Goal"), [openStudioDock]() {
    openStudioDock(QStringLiteral("Donate Goal"), QStringLiteral("http://localhost:3777/"));
});
addStudioButton(QStringLiteral("Stream Panel • Twitch"), [openStudioDock]() {
    openStudioDock(QStringLiteral("Stream Panel"), QStringLiteral("http://127.0.0.1:3000/"));
});
addStudioButton(QStringLiteral("Озвучка и алерты"), [openStudioDock]() {
    openStudioDock(QStringLiteral("Stream Panel TTS"), QStringLiteral("http://127.0.0.1:3000/tts"));
});
// STUDIO_OVERLAY
auto addStudioSource = [this, pickStudioScenes, reloadStudio, inputsStudio, providerBox](bool music, bool speech, QString goalLink=QString()) {
    const QString title = speech ? QStringLiteral("Stream Panel TTS") : music ? QStringLiteral("KR4V3R Music Player") : QStringLiteral("Donate Goal");
    const bool external = music && providerBox->currentIndex()!=0;
    bool accepted = !goalLink.isEmpty();
    const auto raw = accepted ? goalLink : speech ? QStringLiteral("http://127.0.0.1:3000/player") : QInputDialog::getText(this, music ? providerBox->currentText() : title,
        external ? QStringLiteral("HTTPS-ссылка звукового виджета для OBS. Не вставляйте адрес панели. Ключ сохранится в коллекции сцен.") : music ? QStringLiteral("Ссылка «Плеер» (ключ сохранится в файле сцены)") : QStringLiteral("Ссылка для OBS"),
        music ? QLineEdit::Password : QLineEdit::Normal,
        music ? QString() : QStringLiteral("http://localhost:3777/overlay"), &accepted);
    if (!speech && !accepted) return;
    const QUrl url(raw.trimmed(), QUrl::StrictMode);
    const QUrlQuery query(url);
    const bool valid = speech || (music ?
        url.scheme() == "https" && (external ?
            (url.path().size()>1 || !url.query().isEmpty()) :
            url.path().endsWith("/overlay.html") &&
        !query.queryItemValue("key").isEmpty() && query.queryItemValue("sound") == "1" &&
        query.queryItemValue("view") == "0") :
        url.scheme() == "http" && (url.host() == "localhost" || url.host() == "127.0.0.1") &&
        url.port() == 3777 && url.path() == "/overlay");
    if (!valid || !url.isValid() || url.host().isEmpty() || !url.userInfo().isEmpty() || url.hasFragment()) {
        QMessageBox::warning(this, title, QStringLiteral("Проверьте ссылку для OBS."));
        return;
    }
    auto targets=pickStudioScenes(title);
    if(targets.empty())return;
    auto attach=[this,&targets,title](obs_source_t *src){
        int failed=0;
        for(auto &target:targets){
            if(auto *item=obs_scene_find_source_recursive(target,obs_source_get_name(src)))obs_sceneitem_set_visible(item,true);
            else if(!obs_scene_add(target,src))++failed;
        }
        if(failed)QMessageBox::warning(this,title,QStringLiteral("Не удалось добавить в сцен: %1").arg(failed));
        return failed<int(targets.size());
    };
    const QString nameStudio = (music || speech) ? title : title + " " + QUuid::createUuid().toString(QUuid::Id128).left(6);
    OBSSourceAutoRelease existing = obs_get_source_by_name(nameStudio.toUtf8().constData());
    if (music && existing) {
        if (QString::fromUtf8(obs_source_get_unversioned_id(existing)) != "browser_source") {
            QMessageBox::warning(this,title,QStringLiteral("Имя занято другим типом источника."));
            return;
        }
        OBSDataAutoRelease prior = obs_source_get_settings(existing);
        const bool changed = QUrl(QString::fromUtf8(obs_data_get_string(prior,"url"))) != url;
        if (changed && QMessageBox::question(this,providerBox->currentText(),
            QStringLiteral("Заменить текущий музыкальный плеер во всех сценах, где он используется? Звук может прерваться. Очереди и награды не переносятся."),
            QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes) return;
        if(!attach(existing))return;
        if (changed) {
            OBSDataAutoRelease patch = obs_data_create();
            obs_data_set_string(patch,"url",url.toEncoded().constData());
            obs_data_set_bool(patch,"reroute_audio",true);
            obs_source_update(existing,patch);
        }
        reloadStudio();
        inputsStudio->setCurrentIndex(inputsStudio->findData(QString::fromUtf8(obs_source_get_uuid(existing))));
        SaveProject();
        return;
    }
    if (existing) {
        QMessageBox::information(this, title, QStringLiteral("Источник уже существует. Добавьте его как существующий источник."));
        return;
    }
    OBSDataAutoRelease settingsStudio = obs_data_create();
    obs_data_set_string(settingsStudio, "url", url.toEncoded().constData());
    obs_data_set_int(settingsStudio, "width", speech ? 1920 : 640);
    obs_data_set_int(settingsStudio, "height", speech ? 1080 : (music ? 360 : 300));
    obs_data_set_bool(settingsStudio, "reroute_audio", true);
    obs_data_set_bool(settingsStudio, "shutdown", false);
    OBSSourceAutoRelease created = obs_source_create("browser_source", nameStudio.toUtf8().constData(), settingsStudio, nullptr);
    if (!created || !obs_source_get_output_flags(created)) {
        QMessageBox::warning(this, title, QStringLiteral("Нет браузерного источника."));
        return;
    }
    if (music || speech) {
        obs_source_set_audio_mixers(created, 3);
        studio_set_gain(created, 0, speech ? 25 : 15);
        studio_set_gain(created, 1, speech ? 80 : 60);
        studio_set_gain(created, 2, 0);
    }
    if(!attach(created))return;
    reloadStudio();
    inputsStudio->setCurrentIndex(inputsStudio->findData(QString::fromUtf8(obs_source_get_uuid(created))));
    SaveProject();
};
addStudioButton(QStringLiteral("+ Сбор на сцену"), [studioOverlay]() { studioOverlay(QUrl("http://localhost:3777/overlay")); });
auto *playerBtn = new QPushButton(QStringLiteral("Добавить или сменить плеер"),body);
layoutStudio->insertWidget(layoutStudio->indexOf(providerHint)+2,playerBtn);
connect(playerBtn,&QPushButton::clicked,body,[addStudioSource]() {addStudioSource(true,false);});
addStudioButton(QStringLiteral("+ Озвучка и алерты на сцену"), [studioOverlay]() { studioOverlay(QUrl("http://127.0.0.1:3000/player")); });
// MUSIC_ACTIONS
#endif
layoutStudio->addStretch();
AddDockWidget(panel, Qt::RightDockWidgetArea);
