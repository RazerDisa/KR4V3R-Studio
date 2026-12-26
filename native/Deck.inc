// Portable native shortcuts. No network listener.
auto *deck = new QDockWidget(QStringLiteral("KR4V3R • Пульт"), this);
deck->setObjectName("KR4V3RDeck");
auto *deckBody = new QWidget(deck);
auto *deckScroll = new QScrollArea(deck);
deckScroll->setWidgetResizable(true);
deckScroll->setWidget(deckBody);
deck->setWidget(deckScroll);
deckBody->setStyleSheet("QPushButton { background:#1b2932; color:#e7eef1; border-radius:6px; padding:10px; } "
                         "QPushButton:hover { background:#187862; }");
auto *keys = new QGridLayout(deckBody);
auto *editKeys = new QCheckBox(QStringLiteral("Настроить кнопки"), deckBody);
keys->addWidget(editKeys, 0, 0, 1, 2);
auto *feedback = new QLabel(QStringLiteral("Выберите пустую кнопку для настройки"), deckBody);
feedback->setWordWrap(true);
keys->addWidget(feedback, 5, 0, 1, 2);
auto *prefs = new QSettings(QCoreApplication::applicationDirPath() + "/../../config/studio-deck.ini",
                            QSettings::IniFormat, deckBody);
for (int slot = 0; slot < 8; ++slot) {
    auto *keyBtn = new QPushButton(deckBody);
    const QString keyId = QStringLiteral("button%1/").arg(slot);
    keyBtn->setText(prefs->value(keyId+"label", QStringLiteral("+ Действие")).toString());
    keys->addWidget(keyBtn, 1+slot/2, slot%2);
    connect(keyBtn, &QPushButton::clicked, deckBody, [this, keyBtn, editKeys, prefs, keyId, feedback]() {
        auto parts = prefs->value(keyId+"steps").toStringList();
        if (editKeys->isChecked() || parts.isEmpty()) {
            QDialog editor(this);
            editor.setWindowTitle(QStringLiteral("Настройка макроса"));
            auto *form = new QVBoxLayout(&editor);
            auto *label = new QLineEdit(prefs->value(keyId+"label").toString(), &editor);
            label->setPlaceholderText(QStringLiteral("Название"));
            label->setMaxLength(32);
            form->addWidget(label);
            form->addWidget(new QLabel(QStringLiteral("Действия по порядку"), &editor));
            QList<QComboBox *> steps;
            for (int n=0; n<4; ++n) {
                auto *box = new QComboBox(&editor);
                box->addItem(QStringLiteral("—"), QString());
                obs_enum_scenes([](void *data, obs_source_t *src) {
                    static_cast<QComboBox *>(data)->addItem(QStringLiteral("Сцена • ")+QString::fromUtf8(obs_source_get_name(src)),
                        QStringLiteral("scene:")+QString::fromUtf8(obs_source_get_uuid(src)));
                    return true;
                }, box);
                obs_enum_sources([](void *data, obs_source_t *src) {
                    if (obs_source_get_output_flags(src) & OBS_SOURCE_AUDIO) {
                        auto *list = static_cast<QComboBox *>(data);
                        const auto who = QString::fromUtf8(obs_source_get_name(src));
                        const auto uid = QString::fromUtf8(obs_source_get_uuid(src));
                        list->addItem(QStringLiteral("Выключить звук • ")+who, "mute:"+uid);
                        list->addItem(QStringLiteral("Включить звук • ")+who, "unmute:"+uid);
                        list->addItem(QStringLiteral("Переключить звук • ")+who, "toggle:"+uid);
                    }
                    return true;
                }, box);
                box->addItem(QStringLiteral("Начать запись"), "record");
                box->addItem(QStringLiteral("Сохранить повтор"), "replay");
                const int oldIndex = box->findData(parts.value(n));
                if (oldIndex < 0 && !parts.value(n).isEmpty()) {
                    box->addItem(QStringLiteral("Источник недоступен"), parts.value(n));
                    box->setCurrentIndex(box->count()-1);
                } else if (oldIndex >= 0) box->setCurrentIndex(oldIndex);
                steps.append(box);
                form->addWidget(box);
            }
            auto *actions = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, &editor);
            form->addWidget(actions);
            connect(actions, &QDialogButtonBox::accepted, &editor, &QDialog::accept);
            connect(actions, &QDialogButtonBox::rejected, &editor, &QDialog::reject);
            if (editor.exec() != QDialog::Accepted) return;
            parts.clear();
            for (auto *step : steps) {
                const auto cmd = step->currentData().toString();
                if (!cmd.isEmpty()) parts.append(cmd);
            }
            const auto caption = parts.isEmpty() ? QStringLiteral("+ Действие") :
                (label->text().trimmed().isEmpty() ? QStringLiteral("Макрос") : label->text().trimmed());
            prefs->setValue(keyId+"steps", parts);
            prefs->setValue(keyId+"label", caption);
            prefs->sync();
            keyBtn->setText(caption);
            feedback->setText(prefs->status()==QSettings::NoError ? QStringLiteral("Сохранено") : QStringLiteral("Ошибка сохранения"));
            return;
        }
        // Validate targets before executing a sequence.
        for (const auto &part : parts) {
            if (part == "record") continue;
            if (part == "replay") {
                if (!ReplayBufferActive()) {
                    feedback->setText(QStringLiteral("Включите буфер повтора"));
                    return;
                }
                continue;
            }
            OBSSourceAutoRelease src = obs_get_source_by_uuid(part.section(':',1).toUtf8().constData());
            if (!src || (part.startsWith("scene:") && !obs_scene_from_source(src))) {
                feedback->setText(QStringLiteral("Источник недоступен. Проверьте коллекцию сцен."));
                return;
            }
        }
        for (const auto &part : parts) {
            if (part == "record") {
                if (!RecordingActive()) StartRecording();
            } else if (part == "replay") {
                ReplayBufferSave();
            } else {
                OBSSourceAutoRelease src = obs_get_source_by_uuid(part.section(':',1).toUtf8().constData());
                if (!src) return;
                if (part.startsWith("scene:")) {
                    OBSScene sceneStudio = obs_scene_from_source(src);
                    TransitionToScene(sceneStudio);
                } else if (part.startsWith("toggle:")) {
                    obs_source_set_muted(src, !obs_source_muted(src));
                } else if (part.startsWith("mute:") || part.startsWith("unmute:")) {
                    obs_source_set_muted(src, part.startsWith("mute:"));
                }
            }
        }
        feedback->setText(QStringLiteral("Команды отправлены • ")+keyBtn->text());
    });
}
AddDockWidget(deck, Qt::BottomDockWidgetArea);
