namespace Transfer {
const QString dock = "BasicWindow/ExtraBrowserDocks";
inline void plain(QString path) {
    QFileInfo f(path);
    require(!f.isSymLink() && !f.isJunction());
}
inline QString read(QString path) {
    plain(path);
    require(QFileInfo(path).isFile());
    auto data = readFile(path);
    if (data.startsWith("\xef\xbb\xbf"))
        data.remove(0, 3);
    auto text = QString::fromUtf8(data);
    require(text.toUtf8() == data);
    return text;
}
inline QStringList entries(QString path) {
    plain(path);
    QDir dir(path);
    require(!dir.exists() || dir.isReadable());
    return dir.entryList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden, QDir::Name);
}
inline Object ini(QString raw) {
    Object map;
    QString section;
    for (auto line : raw.split('\n')) {
        line = line.trimmed();
        if (line.startsWith('[')) {
            section = line.mid(1).section(']', 0, 0);
            continue;
        }
        int pos = line.indexOf('=');
        if (pos < 1 || line.startsWith('#') || line.startsWith(';'))
            continue;
        QString value;
        for (int i = pos + 1; i < line.size(); ++i) {
            if (line[i] == '\\' && i + 1 < line.size() && QString("nr\\").contains(line[i + 1])) {
                ++i;
                value += line[i] == 'n' ? QChar('\n') : line[i] == 'r' ? QChar('\r') : QChar('\\');
            } else
                value += line[i];
        }
        map[section + "/" + line.left(pos).trimmed()] = value;
    }
    return map;
}
inline QString patch(QString raw, QString key, QJsonValue value) {
    auto lines = raw.replace("\r\n", "\n").split('\n');
    auto header = "[" + key.section('/', 0, 0) + "]", name = key.section('/', 1);
    int index = -1;
    bool active = false;
    for (int i = 0; i < lines.size();) {
        auto text = lines[i].trimmed();
        if (text.startsWith('[')) {
            active = text == header;
            if (active)
                index = i;
        } else if (active && text.section('=', 0, 0).trimmed() == name) {
            lines.removeAt(i);
            continue;
        }
        i++;
    }
    if (value.isString()) {
        if (index < 0) {
            index = lines.size();
            lines.append(header);
        }
        lines.insert(index + 1,
                     name + "=" +
                         value.toString().replace("\\", "\\\\").replace("\n", "\\n").replace("\r", "\\r"));
    }
    return lines.join('\n') + "\n";
}
inline QString filter(QString raw, Object opt) {
    QStringList kept;
    QString section;
    for (auto line : raw.split('\n')) {
        auto text = line.trimmed();
        if (text.startsWith('['))
            section = text.mid(1).section(']', 0, 0);
        if (!matches(section, "General|Video|Audio|Hotkeys|Output|SimpleOutput|AdvOut|Stream1|Panels"))
            continue;
        if (!opt["hotkeys"].toBool() && section == "Hotkeys")
            continue;
        if (!opt["audio"].toBool() &&
            (section == "Audio" ||
             text.contains(
                 QRegularExpression("(?i)^(Track[0-9]+|Audio|RecTracks|StreamMultiTrack|MonitoringDevice)"))))
            continue;
        if (!opt["stream"].toBool() &&
            (section == "Stream1" ||
             text.contains(QRegularExpression("(?i)^(Stream|VBitrate|ABitrate|Encoder|BindIP|Reconnect|"
                                              "RetryDelay|MaxRetries|VodTrack|Multitrack|UseStream)"))))
            continue;
        if (text.contains(
                QRegularExpression("(?i)^(CookieId|Token|Password|StreamKey|FFURL|Auth|UUID)\\s*=")))
            continue;
        kept << line;
    }
    return kept.join('\n');
}
inline Object parse(QString s) {
    auto doc = QJsonDocument::fromJson(s.toUtf8());
    require(doc.isObject());
    return doc.object();
}
inline Array panels(QJsonValue v) {
    if (v.toString().isEmpty())
        return {};
    auto doc = QJsonDocument::fromJson(v.toString().toUtf8());
    require(doc.isArray());
    return doc.array();
}
struct Scan {
    Object options;
    QSet<QString> missing, unknown;
    QCryptographicHash digest{QCryptographicHash::Sha256};
    QString get(QString path) {
        auto data = read(path);
        digest.addData(pack(Array{QDir::toNativeSeparators(path), data}));
        return data;
    }
    QJsonValue clean(QJsonValue value, int depth = 0) {
        require(depth < 160);
        if (value.isArray()) {
            Array arr;
            for (auto item : value.toArray())
                arr.append(clean(item, depth + 1));
            return arr;
        }
        if (!value.isObject())
            return value;
        auto obj = value.toObject();
        if (!options["hotkeys"].toBool())
            obj.remove("hotkeys");
        if (obj.value("id").isString() && obj.contains("settings")) {
            auto ids = options["types"].toArray();
            if (!ids.isEmpty() && !ids.contains(obj.value("id")) && !ids.contains(obj.value("versioned_id")))
                unknown.insert(obj["id"].toString());
            if (!options["audio"].toBool())
                for (auto key :
                     {"volume", "balance", "mixers", "monitoring_type", "sync", "muted", "push-to-talk",
                      "push-to-mute", "kr4v3r_monitor", "kr4v3r_track1", "kr4v3r_track2"})
                    obj.remove(key);
        }
        for (auto key : {"file", "local_file", "text_file", "local_file_path", "image_path", "value"}) {
            auto path = QDir::fromNativeSeparators(obj.value(key).toString());
            if (!path.startsWith("//") && QDir::isAbsolutePath(path) && !QFileInfo::exists(path))
                missing.insert(QFileInfo(path).fileName());
        }
        for (auto it = obj.begin(); it != obj.end(); ++it)
            it.value() = clean(it.value(), depth + 1);
        return obj;
    }
};
inline Object run(QString config, Object opt) {
    require(QDir().mkpath(config));
    config = QFileInfo(config).canonicalFilePath();
    auto base = config + "/obs-studio", basic = base + "/basic", backups = config + "/studio-migrations",
         latest = backups + "/latest.json", user = base + "/user.ini";
    for (auto path : {base, basic, basic + "/profiles", basic + "/scenes", backups}) {
        plain(path);
        require(!QFileInfo::exists(path) || QFileInfo(path).isDir());
    }
    plain(user);
    plain(latest);
    auto raw = QFileInfo::exists(user) ? read(user) : QString(), updated = raw;
    auto current = ini(raw);
    auto target = [&](Object item) {
        auto id = item["id"].toString();
        require(matches(id, "Imported_[0-9a-f]{16}"));
        return item["profile"].toBool() ? basic + "/profiles/" + id : basic + "/scenes/" + id + ".json";
    };
    if (opt["action"] == "undo") {
        auto uid = parse(read(latest))["id"].toString();
        require(matches(uid, "[a-f0-9-]{36}"));
        auto folder = backups + "/" + uid;
        plain(folder);
        auto plan = parse(read(folder + "/manifest.json")), prior = ini(read(folder + "/user.ini")),
             keys = plan["keys"].toObject();
        for (auto key : keys.keys()) {
            if (key == dock) {
                Array rest;
                for (auto d : panels(current.value(key)))
                    if (!plan["added"].toArray().contains(d.toObject().value("uuid")))
                        rest.append(d);
                updated =
                    patch(updated, key,
                          rest.isEmpty() ? prior.value(key) : QJsonValue(QString::fromUtf8(pack(rest))));
            } else if (current.value(key) == keys.value(key))
                updated = patch(updated, key, prior.value(key));
        }
        auto recovery = folder + "/recovery-" + uuid();
        save(recovery + "/user.ini", raw.toUtf8());
        QList<QPair<QString, QString>> moved;
        try {
            for (auto entry : plan["items"].toArray()) {
                auto item = entry.toObject();
                for (auto suffix : QStringList{"", ".bak"}) {
                    if (!suffix.isEmpty() && item["profile"].toBool())
                        continue;
                    auto from = target(item) + suffix, to = recovery + "/" + QFileInfo(from).fileName();
                    plain(from);
                    if (!QFileInfo::exists(from))
                        continue;
                    require(QDir().rename(from, to));
                    moved.append({from, to});
                }
            }
            save(user, updated.toUtf8());
            if (plan["previous"].isString())
                save(latest, pack(Object{{"id", plan.value("previous")}}));
            else
                require(QFile::remove(latest));
        } catch (...) {
            for (auto it = moved.crbegin(); it != moved.crend(); ++it)
                QDir().rename(it->second, it->first);
            save(user, raw.toUtf8());
            throw;
        }
        return {{"message", "Перенос отменён. Копии сохранены в config/studio-migrations."}};
    }
    auto src = opt["source"].toString();
    require(QDir::isAbsolutePath(src));
    src = QFileInfo(src).canonicalFilePath();
    require(!src.isEmpty() && !(config + "/").startsWith(src + "/", Qt::CaseInsensitive) &&
            !(src + "/").startsWith(config + "/", Qt::CaseInsensitive));
    plain(src + "/basic");
    require(QFileInfo(src + "/basic").isDir());
    Scan scan;
    scan.options = opt;
    Object original, summary, keys;
    Array warnings, docks, items, added;
    QMap<QString, Bytes> files;
    for (auto name : {"/user.ini", "/global.ini"})
        if (QFileInfo::exists(src + name)) {
            original = ini(scan.get(src + name));
            break;
        }
    bool apply = opt["action"] == "apply";
    for (auto category : QStringList{"profiles", "scenes"}) {
        bool profile = category == "profiles";
        auto dir = src + "/basic/" + category, dest = basic + "/" + category;
        QSet<QString> used;
        Array labels;
        if (apply)
            for (auto name : entries(dest)) {
                auto path = dest + "/" + name;
                plain(path);
                if (profile && QFileInfo::exists(path + "/basic.ini"))
                    used.insert(ini(read(path + "/basic.ini"))["General/Name"].toString().toCaseFolded());
                if (!profile && name.endsWith(".json"))
                    used.insert(parse(read(path))["name"].toString().toCaseFolded());
            }
        for (auto name : entries(dir)) {
            auto path = dir + "/" + name;
            if (profile ? !QFileInfo(path).isDir() : !name.endsWith(".json"))
                continue;
            QString label;
            Object scene;
            QMap<QString, QString> data;
            try {
                plain(path);
                if (profile) {
                    auto text = scan.get(path + "/basic.ini");
                    require(text.contains("[General]"));
                    label = ini(text)["General/Name"].toString(name);
                    data["basic.ini"] = filter(text, opt);
                    for (QString f : {"recordEncoder.json", "service.json", "streamEncoder.json"})
                        if (QFileInfo::exists(path + "/" + f)) {
                            auto json = scan.get(path + "/" + f);
                            require(!QJsonDocument::fromJson(json.toUtf8()).isNull());
                            if (opt["stream"].toBool() || f == "recordEncoder.json")
                                data[f] = json;
                        }
                } else {
                    scene = parse(scan.get(path));
                    require(scene["sources"].isArray() && scene["name"].isString());
                    label = scene["name"].toString();
                    scene.remove("modules");
                    if (!opt["audio"].toBool())
                        for (auto k : scene.keys())
                            if (matches(k, "(DesktopAudioDevice|AuxAudioDevice)[0-9]+"))
                                scene.remove(k);
                    scene = scan.clean(scene).toObject();
                }
            } catch (const Failure &) {
                warnings.append("Пропущено: " + name);
                continue;
            }
            labels.append(label);
            if (!apply || !opt[category].toArray().contains(int(labels.size() - 1)))
                continue;
            label = label.replace(QRegularExpression("[\\r\\n\\x00]"), " ").trimmed();
            if (label.isEmpty())
                label = "OBS";
            auto unique = label;
            for (int i = 1; used.contains(unique.toCaseFolded()); ++i)
                unique = label + " (OBS " + QString::number(i) + ")";
            used.insert(unique.toCaseFolded());
            auto id = "Imported_" + uuid().remove('-').left(16);
            Object item{{"id", id}, {"profile", profile}};
            items.append(item);
            if (profile) {
                data["basic.ini"] = patch(data["basic.ini"], "General/Name", unique);
                for (auto key : data.keys())
                    files[target(item) + "/" + key] = data[key].toUtf8();
            } else {
                scene["name"] = unique;
                files[target(item)] = pack(scene);
            }
            QString key = profile ? "Basic/Profile" : "Basic/SceneCollection",
                    ref = profile ? "Basic/ProfileDir" : "Basic/SceneCollectionFile";
            if (!keys.contains(key) ||
                original[ref] == (profile ? name : QFileInfo(name).completeBaseName())) {
                keys[key] = unique;
                keys[ref] = id;
            }
        }
        summary[category] = labels;
    }
    try {
        for (auto d : panels(original.value(dock))) {
            auto obj = d.toObject();
            if (!obj["title"].toString().isEmpty() &&
                obj["url"].toString().contains(QRegularExpression("(?i)^https?://")))
                docks.append(obj);
        }
    } catch (const Failure &) {
        warnings.append("Не удалось прочитать список веб-панелей.");
    }
    summary["warnings"] = warnings;
    summary["docks"] = docks.size();
    summary["digest"] = QString::fromLatin1(scan.digest.result().toHex());
    summary["missing"] = Array::fromStringList(scan.missing.values());
    summary["unknown"] = Array::fromStringList(scan.unknown.values());
    if (opt["action"] == "scan")
        return summary;
    require(apply && summary.value("digest") == opt.value("digest"));
    if (opt["docks"].toBool()) {
        auto existing = panels(current.value(dock));
        for (auto d : docks) {
            auto obj = d.toObject();
            bool duplicate = false;
            for (auto e : existing)
                if (e.toObject().value("title") == obj.value("title") ||
                    e.toObject().value("url") == obj.value("url"))
                    duplicate = true;
            if (duplicate)
                continue;
            auto id = uuid().remove('-');
            added.append(id);
            existing.append(Object{{"uuid", id}, {"title", obj.value("title")}, {"url", obj.value("url")}});
        }
        if (!added.isEmpty())
            keys[dock] = QString::fromUtf8(pack(existing));
    }
    require(!items.isEmpty() || !added.isEmpty());
    for (auto key : keys.keys())
        updated = patch(updated, key, keys.value(key));
    auto uid = uuid(), folder = backups + "/" + uid;
    auto previous = QFileInfo::exists(latest) ? parse(read(latest)).value("id") : QJsonValue::Null;
    save(folder + "/user.ini", raw.toUtf8());
    save(folder + "/manifest.json",
         pack(Object{{"previous", previous}, {"keys", keys}, {"items", items}, {"added", added}}));
    QStringList created;
    try {
        for (auto entry : items) {
            auto item = entry.toObject();
            auto path = target(item);
            plain(path);
            require(QDir().mkpath(QFileInfo(path).absolutePath()));
            if (item["profile"].toBool())
                require(QDir().mkdir(path));
            else
                require(QFile(path).open(QIODevice::NewOnly | QIODevice::WriteOnly));
            created.append(path);
        }
        for (auto path : files.keys())
            save(path, files[path]);
        save(user, updated.toUtf8());
        save(latest, pack(Object{{"id", uid}}));
    } catch (...) {
        for (auto path : created)
            if (QFileInfo(path).isDir())
                QDir(path).removeRecursively();
            else
                QFile::remove(path);
        save(user, raw.toUtf8());
        throw;
    }
    return {{"message", "Перенос завершён. Резервная копия в config/studio-migrations."}};
}
} // namespace Transfer
