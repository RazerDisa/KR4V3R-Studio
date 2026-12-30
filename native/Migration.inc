if (App()->IsPortableMode() && qApp->property("studioTransferOwner").toBool()) {
    const QString transferTitle=QStringLiteral("Перенос из OBS");
    auto *migrationAction=ui->menu_File->addAction(QStringLiteral("Перенести настройки из OBS…"));
    connect(migrationAction,&QAction::triggered,this,[this,transferTitle]() {
        if (Active()) {
            QMessageBox::information(this,transferTitle,QStringLiteral("Завершите запись и эфир перед переносом."));
            return;
        }
        QDialog wizard(this);
        wizard.setWindowTitle(transferTitle);
        wizard.resize(qMin(width()-44,880),qMin(height()-42,695));
        auto *layout=new QVBoxLayout(&wizard);
        layout->setContentsMargins(22,18,22,18);
        layout->setSpacing(10);
        auto *banner=new QLabel(QStringLiteral("Перенос настроек из OBS"),&wizard);
        StudioLook::style(banner,"color:#eef4f8;font-size:23px;font-weight:700;padding-bottom:8px;border-bottom:1px solid #36414b;");
        layout->addWidget(banner);
        auto *headline=new QLabel(QStringLiteral("Выберите папку obs-studio. Оригинал останется без изменений. При совпадении имён создаются копии."),&wizard);
        headline->setWordWrap(true);
        layout->addWidget(headline);
        auto *pathRow=new QHBoxLayout();
        auto *folder=new QLineEdit(StudioTransfer::standardPath(),&wizard);
        auto *browse=new QPushButton(QStringLiteral("Обзор…"),&wizard);
        auto *scan=new QPushButton(QStringLiteral("Проверить"),&wizard);
        pathRow->addWidget(folder,1); pathRow->addWidget(browse); pathRow->addWidget(scan);
        layout->addLayout(pathRow);
        auto *columns=new QHBoxLayout();
        auto list=[&](const QString &title) {
            auto *col=new QVBoxLayout();
            auto *section=new QLabel(title,&wizard);
            StudioLook::style(section,"font-size:16px;font-weight:600;color:#4cecc8;");
            col->addWidget(section);
            auto *box=new QListWidget(&wizard);
            box->setAccessibleName(title);
            col->addWidget(box);
            columns->addLayout(col);
            return box;
        };
        auto *profiles=list(QStringLiteral("Профили"));
        auto *collections=list(QStringLiteral("Коллекции сцен"));
        layout->addLayout(columns,2);
        auto option=[&](const QString &text,bool on) {
            auto *check=new QCheckBox(text,&wizard);
            check->setChecked(on); layout->addWidget(check);
            return check;
        };
        auto *audio=option(QStringLiteral("Аудио профиля, глобальные устройства и уровни микшера сцен"),true);
        auto *hotkeys=option(QStringLiteral("Горячие клавиши профилей и сцен"),true);
        auto *docks=option(QStringLiteral("Пользовательские веб-панели"),false);
        auto *stream=option(QStringLiteral("Подключение и параметры эфира, включая сохранённый ключ"),false);
        auto *report=new QPlainTextEdit(&wizard);
        report->setReadOnly(true);
        layout->addWidget(report,1);
        auto *note=new QLabel(QStringLiteral("Импортируйте только доверенные сцены и ссылки. Медиафайлы остаются на месте. Плагины, скрипты и сеансы входа не копируются. Перенос и откат применяются при перезапуске Studio."),&wizard);
        StudioLook::style(note,"color:#97a6b2;padding:6px;");
        note->setWordWrap(true);
        layout->addWidget(note);
        auto *row=new QHBoxLayout();
        auto *undo=new QPushButton(QStringLiteral("Отменить последний перенос"),&wizard);
        undo->setEnabled(QFileInfo::exists(StudioTransfer::root()+"/studio-migrations/latest.json"));
        auto *cancel=new QPushButton(QStringLiteral("Закрыть"),&wizard);
        auto *apply=new QPushButton(QStringLiteral("Начать перенос"),&wizard);
        row->addWidget(undo);row->addStretch();row->addWidget(cancel);row->addWidget(apply);
        layout->addLayout(row);
        QJsonArray types;
        const char *typeId=nullptr;
        for (size_t idx=0;obs_enum_source_types(idx,&typeId);++idx) types.append(QString::fromUtf8(typeId));
        QJsonObject plan;
        auto reset=[&]() {
            profiles->clear(); collections->clear();report->clear();apply->setEnabled(false);
            docks->setEnabled(false);plan=QJsonObject();
        };
        auto inspect=[&]() {
            reset();
            plan={{"source",QDir::fromNativeSeparators(folder->text().trimmed())},{"types",types},{"action","scan"}};
            QApplication::setOverrideCursor(Qt::WaitCursor);
            const auto result=StudioTransfer::run(plan);
            QApplication::restoreOverrideCursor();
            if (result.contains("error")) {report->setPlainText(result.value("error").toString());return;}
            plan["digest"]=result.value("digest");
            auto fill=[](QListWidget *box,const QJsonArray &names) {
                for (const auto name : names) {
                    auto *item=new QListWidgetItem(name.toString(),box);
                    item->setCheckState(Qt::Checked);
                }
            };
            fill(profiles,result.value("profiles").toArray());
            fill(collections,result.value("scenes").toArray());
            const int count=result.value("docks").toInt();
            docks->setEnabled(count>0);
            docks->setText(QStringLiteral("Пользовательские веб-панели (%1) • совпадающие адреса и названия пропускаются").arg(count));
            QStringList lines;
            for (const auto &key : QStringList{"unknown","missing","warnings"}) {
                const auto entries=result.value(key).toArray();
                if (entries.isEmpty()) continue;
                lines << (key=="unknown"?QStringLiteral("Не найдены типы источников и фильтров"):key=="missing"?QStringLiteral("Не найдены локальные файлы"):QStringLiteral("Примечания"));
                for (const auto x : entries) lines << "• "+x.toString();
            }
            report->setPlainText(lines.isEmpty()?QStringLiteral("В проверенных путях и типах источников проблем не обнаружено. Версии сторонних плагинов не проверяются."):lines.join("\n"));
            apply->setEnabled(profiles->count()||collections->count()||count);
        };
        connect(folder,&QLineEdit::textChanged,&wizard,reset);
        connect(browse,&QPushButton::clicked,&wizard,[&]() {
            const auto p=QFileDialog::getExistingDirectory(&wizard,transferTitle,folder->text());
            if (!p.isEmpty()) {folder->setText(p);inspect();}
        });
        connect(scan,&QPushButton::clicked,&wizard,inspect);
        connect(cancel,&QPushButton::clicked,&wizard,&QDialog::reject);
        connect(undo,&QPushButton::clicked,&wizard,[&]() {wizard.done(2);});
        connect(apply,&QPushButton::clicked,&wizard,[&]() {
            auto selected=[](QListWidget *box) {
                QJsonArray arr;
                for (int i=0;i<box->count();++i) if (box->item(i)->checkState()==Qt::Checked) arr.append(i);
                return arr;
            };
            plan["profiles"]=selected(profiles);
            plan["scenes"]=selected(collections);
            plan["audio"]=audio->isChecked();plan["hotkeys"]=hotkeys->isChecked();
            plan["stream"]=stream->isChecked();plan["docks"]=docks->isEnabled()&&docks->isChecked();
            plan["action"]="apply";
            if (plan.value("profiles").toArray().isEmpty()&&plan.value("scenes").toArray().isEmpty()&&!plan.value("docks").toBool()) {
                report->setPlainText(QStringLiteral("Выберите хотя бы один профиль, коллекцию или веб-панели."));return;
            }
            wizard.accept();
        });
        reset();
        if (QFileInfo::exists(folder->text()+"/basic")) inspect();
        if (qEnvironmentVariable("KR4V3R_UI_CHECK")=="1") {
            QTimer::singleShot(500,&wizard,[&wizard]() {wizard.grab().save(QStringLiteral("studio-import.png"));wizard.reject();});
        }
        const int result=wizard.exec();
        if (!result || Active()) return;
        if (result==2) plan=QJsonObject{{"action","undo"}};
        if (QMessageBox::question(this,transferTitle,result==2?
            QStringLiteral("Убрать последние импортированные профили, сцены и веб-панели? Изменённые копии останутся в папке восстановления. Перезапустить Studio?"):
            QStringLiteral("Закройте исходный OBS. После резервного копирования импортированные профили и коллекции станут активными. Перезапустить Studio?"),
            QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes) return;
        QSaveFile job(StudioTransfer::pending());
        const auto bytes=QJsonDocument(plan).toJson(QJsonDocument::Compact);
        if (!job.open(QIODevice::WriteOnly)||job.write(bytes)!=bytes.size()||!job.commit()) {
            QMessageBox::warning(this,transferTitle,QStringLiteral("Не удалось сохранить задание."));return;
        }
        restart=true;
        close();
        if (!restart) QFile::remove(StudioTransfer::pending());
    });
    if (qEnvironmentVariable("KR4V3R_UI_CHECK")=="1")
        QTimer::singleShot(20000,migrationAction,[migrationAction]() {migrationAction->trigger();});
    else if (!prefs->value("migration/offered",false).toBool() && QFileInfo::exists(StudioTransfer::standardPath()+"/basic")) {
        prefs->setValue("migration/offered",true);
        QTimer::singleShot(1200,this,[this,migrationAction,transferTitle]() {
            if (!Active() && QMessageBox::question(this,transferTitle,QStringLiteral("Обнаружены настройки OBS. Открыть мастер переноса? Позже он доступен в меню «Файл»."))==QMessageBox::Yes)
                migrationAction->trigger();
        });
    }
}
