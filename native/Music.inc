// Provider preferences are local. Only OBS scene settings hold a player's private URL.
auto *musicPrefs = new QSettings(QCoreApplication::applicationDirPath()+"/../../config/studio-music.ini",
                                 QSettings::IniFormat, body);
const QStringList musicTitles{QStringLiteral("KR4V3R Music"),QStringLiteral("Trula"),
    QStringLiteral("VseStream"),QStringLiteral("Другой сервис")};
auto *providerBox = new QComboBox(body);
providerBox->addItems(musicTitles);
providerBox->setCurrentIndex(qBound(0,musicPrefs->value("provider",0).toInt(),3));
providerBox->setAccessibleName(QStringLiteral("Музыкальный сервис"));
layoutStudio->addWidget(new QLabel(QStringLiteral("Музыкальный сервис"),body));
layoutStudio->addWidget(providerBox);
auto *providerHint = new QLabel(body);
providerHint->setWordWrap(true);
layoutStudio->addWidget(providerHint);
auto setProvider = [providerHint,musicPrefs](int idx) {
    musicPrefs->setValue("provider",idx);
    providerHint->setText(idx==0 ?
        QStringLiteral("Панель и очередь загружаются с вашего сервера. Откройте «Плеер» → «Сцены и звук».") :
        QStringLiteral("Заказы и баллы остаются в выбранном сервисе. Нужен совместимый браузерный плеер. Смена панели не переключает звук."));
};
connect(providerBox,&QComboBox::currentIndexChanged,body,setProvider);
setProvider(providerBox->currentIndex());
auto openMusicPanelStudio = [this,openStudioDock,providerBox,musicTitles]() {
    const int idx = providerBox->currentIndex();
    const QString title = musicTitles.at(idx);
    if (extraBrowserDockNames.contains(title)) {
        openStudioDock(title, QString());
        return;
    }
    const QStringList defaults{QString(), QStringLiteral("https://trula.io/"),
        QStringLiteral("https://vsestream.live/"),QString()};
    bool accepted = false;
    const auto textUrl = QInputDialog::getText(this,title,
        QStringLiteral("HTTPS-адрес панели управления без ключей и параметров.\nДля смены адреса используйте меню «Док-панели» → веб-панели."),
        QLineEdit::Normal,defaults.at(idx),&accepted);
    if (!accepted) return;
    const QUrl url(textUrl.trimmed(),QUrl::StrictMode);
    if (!url.isValid() || url.host().isEmpty() || url.scheme()!="https" || url.hasQuery() ||
        url.hasFragment() || !url.userInfo().isEmpty() || url.path().endsWith("/overlay.html")) {
        QMessageBox::warning(this,title,QStringLiteral("Укажите адрес панели. Секретная ссылка плеера добавляется отдельно."));
        return;
    }
    openStudioDock(title,url.toString());
};
addStudioButton(QStringLiteral("Открыть панель музыки"),openMusicPanelStudio);
