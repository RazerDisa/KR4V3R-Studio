auto *proxyInfo = new QLabel(body);
proxyInfo->setWordWrap(true);
auto showPacSetting = [proxyInfo]() {
    const auto *saved = config_get_string(App()->GetUserConfig(),"Studio","MusicPAC");
    const auto next = QString::fromUtf8(saved ? saved : "");
    const auto current = QString::fromUtf8(qgetenv("KR4V3R_STUDIO_PAC"));
    proxyInfo->setTextFormat(Qt::PlainText);
    proxyInfo->setText((next.isEmpty() ? QStringLiteral("Прокси браузера • настройки системы") :
        QStringLiteral("PAC браузера • ") + QUrl(next).host()) +
        (next == current ? QString() : QStringLiteral(" • нужен перезапуск")));
};
showPacSetting();
musicLinks->addWidget(proxyInfo);musicLayout->addWidget(webCard);musicLayout->addStretch();
addMusicButton(QStringLiteral("Настроить прокси YouTube"), [this,showPacSetting]() {
    auto *cfg = App()->GetUserConfig();
    const auto *rawPac = config_get_string(cfg,"Studio","MusicPAC");
    QString current = QString::fromUtf8(rawPac ? rawPac : "");
    if (current.isEmpty()) {
        const auto i = extraBrowserDockNames.indexOf(QStringLiteral("KR4V3R Music"));
        if (i >= 0 && i < extraBrowserDockTargets.size()) {
            const QUrl origin(extraBrowserDockTargets.at(i));
            current = origin.resolved(QUrl("/proxy.pac")).toString();
        }
    }
    bool ok = false;
    const auto input = QInputDialog::getText(this,QStringLiteral("YouTube • PAC"),
        QStringLiteral("HTTPS-адрес /proxy.pac с вашего музыкального сервера.\n"
                       "Все веб-панели и браузерные источники Studio будут использовать его правила.\n"
                       "Для возврата к системным настройкам очистите поле. Нужен перезапуск."),
        QLineEdit::Normal,current,&ok).trimmed();
    if (!ok) return;
    const QUrl u(input,QUrl::StrictMode);
    if (!input.isEmpty() && (!u.isValid() || u.scheme() != "https" || u.host().isEmpty() ||
        !u.userInfo().isEmpty() || u.hasQuery() || u.hasFragment() || u.path() != "/proxy.pac" ||
        u.toEncoded().size() >= 1024)) {
        QMessageBox::warning(this,QStringLiteral("PAC"),QStringLiteral("Ожидается https://ваш-сервер/proxy.pac без ключей и параметров."));
        return;
    }
    if (!input.isEmpty() && QMessageBox::question(this,QStringLiteral("Доверенный сервер"),
        QStringLiteral("Разрешить серверу %1 задавать правила прокси для встроенного браузера Studio?").arg(u.authority()),
        QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes) return;
    config_set_string(cfg,"Studio","MusicPAC",u.toEncoded().constData());
    if (config_save_safe(cfg,"tmp",nullptr) != 0)
        QMessageBox::warning(this,QStringLiteral("PAC"),QStringLiteral("Не удалось сохранить настройки."));
    showPacSetting();
});
