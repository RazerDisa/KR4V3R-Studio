namespace Update {
const QString api = "https://api.github.com/repos/RazerDisa/KR4V3R-Studio/releases";
const QString name = "KR4V3R-Studio-Setup-x64.exe";
const QString current = "0.8.12";
inline Object select(Array rows) {
    Object chosen;
    QVersionNumber best;
    for (auto entry : rows) {
        auto row = entry.toObject();
        auto tag = row["tag_name"].toString();
        if (row["draft"].toBool() || row["prerelease"].toBool() ||
            !matches(tag, R"(v(0|[1-9][0-9]{0,6})(\.(0|[1-9][0-9]{0,6})){2})"))
            continue;
        auto v = QVersionNumber::fromString(tag.mid(1));
        if (v > best) {
            best = v;
            chosen = row;
        }
    }
    require(!chosen.isEmpty(), "empty");
    Object info{{"current", current}};
    if (best <= QVersionNumber::fromString(current))
        return info;
    for (auto x : chosen["assets"].toArray()) {
        auto a = x.toObject();
        if (a["name"] != name || a["state"] != "uploaded")
            continue;
        require(a["id"].toInteger() > 0 && a["size"].toInteger() > 0 &&
                a["size"].toInteger() <= (1LL << 30) &&
                matches(a["digest"].toString(), "sha256:[a-f0-9]{64}"));
        for (auto key : {"id", "size", "digest"})
            info[key] = a.value(key);
        info["tag"] = chosen.value("tag_name");
        info["notes"] = chosen["body"].toString().left(10000);
        return info;
    }
    throw Failure{"format"};
}
inline Bytes fetch(QUrl url, Object info = {}, QString path = {}, bool redirect = true) {
    const bool binary = !path.isEmpty();
    QNetworkAccessManager net;
    QNetworkRequest request(url);
    request.setRawHeader("User-Agent", "KR4V3R-Studio");
    request.setRawHeader("Accept", binary ? "application/octet-stream" : "application/vnd.github+json");
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    request.setTransferTimeout(binary ? 120000 : 20000);
    auto reply = net.get(request);
    reply->setReadBufferSize(262144);
    QEventLoop loop;
    QSaveFile file(path);
    QCryptographicHash hash(QCryptographicHash::Sha256);
    Bytes data;
    qint64 size = 0, limit = binary ? info["size"].toInteger() : 8388608, last = -1;
    QString error;
    auto drain = [&] {
        while (reply->bytesAvailable() > 0 && error.isEmpty()) {
            auto chunk = reply->read(262144);
            if (chunk.isEmpty())
                break;
            if (reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() != 200)
                continue;
            size += chunk.size();
            if (size > limit)
                error = binary ? "integrity" : "format";
            else if (!binary)
                data += chunk;
            else if ((!file.isOpen() && !file.open(QIODevice::WriteOnly)) ||
                     file.write(chunk) != chunk.size())
                error = "disk";
            else {
                hash.addData(chunk);
                auto pct = size * 100 / limit;
                if (last != pct) {
                    last = pct;
                    output({{"progress", pct}});
                }
            }
            if (!error.isEmpty()) {
                reply->abort();
                break;
            }
        }
    };
    QObject::connect(reply, &QIODevice::readyRead, &loop, drain);
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    if (!reply->isFinished())
        loop.exec();
    drain();
    require(error.isEmpty(), error);
    int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (binary && redirect && QList<int>{301, 302, 303, 307, 308}.contains(status)) {
        auto next = reply->attribute(QNetworkRequest::RedirectionTargetAttribute).toUrl();
        require(next.isValid() && next.scheme() == "https" &&
                next.host().endsWith(".githubusercontent.com") && next.userInfo().isEmpty() &&
                next.port() == -1);
        return fetch(next, info, path, false);
    }
    if (status != 200 || reply->error() != QNetworkReply::NoError) {
        if (status == 429 || reply->rawHeader("X-RateLimit-Remaining") == "0")
            throw Failure{"rate"};
        if (status == 401 || status == 403 || status == 404)
            throw Failure{"access"};
        throw Failure{binary ? "download" : "network"};
    }
    if (binary) {
        require(size == limit && "sha256:" + hash.result().toHex() == info["digest"].toString().toLatin1(),
                "integrity");
        require(file.commit(), "disk");
    }
    return data;
}
inline Object run(QStringList args) {
    auto info = select(QJsonDocument::fromJson(fetch(api + "?per_page=100")).array());
    if (args.isEmpty())
        return info;
    require(args.size() == 2 && info.contains("tag") && args[0] == info["tag"].toString() &&
                args[1] == info["digest"].toString(),
            "changed");
    auto dir = root + "/config/studio-updates/";
    require(QDir().mkpath(dir), "disk");
    auto file = uuid() + ".exe";
    for (int attempt = 0;; attempt++) {
        try {
            fetch(attempt ? QString("https://github.com/RazerDisa/KR4V3R-Studio/releases/download/") +
                                args[0] + "/" + name
                          : api + "/assets/" + QString::number(info["id"].toInteger()),
                  info, dir + file);
            break;
        } catch (const Failure &e) {
            if (attempt == 2 || !(e.reason == "download" || e.reason == "rate" || e.reason == "access"))
                throw;
            QThread::sleep(attempt + 1);
        }
    }
    info["name"] = file;
    return info;
}
inline void install(QStringList args) {
#ifdef Q_OS_WIN
    auto pid = args.value(0).toUInt();
    require(pid && matches(args.value(1), "[a-f0-9-]{36}[.]exe") &&
            matches(args.value(2), "sha256:[a-f0-9]{64}"));
    auto parent = OpenProcess(SYNCHRONIZE, FALSE, pid);
    if (parent) {
        auto status = WaitForSingleObject(parent, 120000);
        CloseHandle(parent);
        require(status == WAIT_OBJECT_0);
    } else
        require(GetLastError() == ERROR_INVALID_PARAMETER);
    require(!QDir(root).entryList({"unins*.exe"}, QDir::Files).isEmpty());
    auto path = root + "/config/studio-updates/" + args[1];
    auto handle = CreateFileW(QDir::toNativeSeparators(path).toStdWString().c_str(), GENERIC_READ,
                              FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    require(handle != INVALID_HANDLE_VALUE);
    auto closeFile = qScopeGuard([&] { CloseHandle(handle); });
    QFile file(path);
    QCryptographicHash hash(QCryptographicHash::Sha256);
    require(file.open(QIODevice::ReadOnly) && hash.addData(&file) &&
            "sha256:" + hash.result().toHex() == args[2].toLatin1());
    qunsetenv("KR4V3R_MODULE_TOKEN");
    require(QProcess::startDetached(path,
                                    {"/SP-", "/SILENT", "/NORESTART", "/NOCLOSEAPPLICATIONS", "/STUDIOAUTO=1",
                                     "/DIR=" + QDir::toNativeSeparators(root)},
                                    root));
#else
    Q_UNUSED(args)
    throw Failure{"unsupported"};
#endif
}
inline void test() {
    Object asset{{"name", name},
                 {"size", 42},
                 {"state", "uploaded"},
                 {"id", 1},
                 {"digest", "sha256:" + QString(64, 'a')}};
    Object release{{"tag_name", "v0.9.0"}, {"assets", Array{asset}}};
    require(select({release, Object{{"tag_name", "v1.0.0"}, {"draft", true}}})["tag"] == "v0.9.0");
    asset["digest"] = "invalid";
    release["assets"] = Array{asset};
    try {
        select({release});
    } catch (const Failure &) {
        return;
    }
    throw Failure{"digest"};
}
} // namespace Update
