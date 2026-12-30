// Speech from Microsoft Edge, Azure, Google and Piper. One JSON request per line, one JSON reply per line.
namespace Speech {
struct Trouble {
    QString text;
    bool again = false; // worth repeating
    int status = 0;
    qint64 server = 0;
};
// Small blocking RFC 6455 client: the Edge service needs its own handshake headers.
struct Socket {
    QSslSocket tcp;
    Bytes buffer, message;
    int closeCode = 0;
    void fill(int ms) {
        if (!tcp.bytesAvailable() && !tcp.waitForReadyRead(ms))
            throw Trouble{tcp.state() == QAbstractSocket::ConnectedState ? QStringLiteral("Edge не отвечает") : QStringLiteral("Edge закрыл соединение"), true};
        buffer += tcp.readAll();
    }
    Bytes take(qsizetype n, int ms) {
        while (buffer.size() < n)
            fill(ms);
        auto out = buffer.left(n);
        buffer.remove(0, n);
        return out;
    }
    void open(QUrl url, QList<QPair<Bytes, Bytes>> headers) {
        const bool secure = url.scheme() == "wss";
        if (secure) {
            tcp.connectToHostEncrypted(url.host(), quint16(url.port(443)));
            if (!tcp.waitForEncrypted(8000))
                throw Trouble{QStringLiteral("Нет связи с Edge • ") + tcp.errorString(), true};
        } else {
            tcp.connectToHost(url.host(), quint16(url.port(80)));
            if (!tcp.waitForConnected(8000))
                throw Trouble{QStringLiteral("Нет связи с Edge • ") + tcp.errorString(), true};
        }
        Bytes nonce(16, 0);
        QRandomGenerator::system()->fillRange(reinterpret_cast<quint32 *>(nonce.data()), 4);
        const auto key = nonce.toBase64();
        Bytes req = "GET " + url.toEncoded(QUrl::RemoveScheme | QUrl::RemoveAuthority) + " HTTP/1.1\r\nHost: " + url.host().toUtf8() +
                    "\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Version: 13\r\nSec-WebSocket-Key: " + key + "\r\n";
        for (const auto &h : headers)
            req += h.first + ": " + h.second + "\r\n";
        tcp.write(req + "\r\n");
        while (!buffer.contains("\r\n\r\n")) {
            require(buffer.size() < 65536);
            fill(8000);
        }
        const auto end = buffer.indexOf("\r\n\r\n");
        const auto lines = buffer.left(end).split('\n');
        buffer.remove(0, end + 4);
        const int status = lines.value(0).split(' ').value(1).toInt();
        Bytes accept;
        qint64 date = 0;
        for (const auto &line : lines) {
            const auto name = line.left(line.indexOf(':')).trimmed().toLower(), value = line.mid(line.indexOf(':') + 1).trimmed();
            if (name == "sec-websocket-accept")
                accept = value;
            if (name == "date")
                date = QDateTime::fromString(QString::fromLatin1(value).replace("GMT", "+0000"), Qt::RFC2822Date).toMSecsSinceEpoch();
        }
        if (status != 101)
            throw Trouble{QStringLiteral("Edge отклонил подключение: %1").arg(status), false, status, date};
        require(accept == QCryptographicHash::hash(key + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11", QCryptographicHash::Sha1).toBase64());
    }
    void send(Bytes data, int opcode = 1) {
        Bytes head(1, char(0x80 | opcode)), mask(4, 0);
        const auto n = quint64(data.size());
        if (n < 126)
            head += char(0x80 | n);
        else if (n < 65536) {
            head += char(0x80 | 126);
            head += char(n >> 8);
            head += char(n);
        } else {
            head += char(0x80 | 127);
            for (int i = 7; i >= 0; --i)
                head += char(n >> (8 * i));
        }
        QRandomGenerator::system()->fillRange(reinterpret_cast<quint32 *>(mask.data()), 1);
        for (qsizetype i = 0; i < data.size(); ++i)
            data[i] = char(data[i] ^ mask[i % 4]);
        tcp.write(head + mask + data);
        tcp.flush();
    }
    // True for a binary message; throws when the server closes.
    bool receive(Bytes &out, int ms) {
        int kind = 0;
        message.clear();
        for (;;) {
            const auto head = take(2, ms);
            const int opcode = head[0] & 15;
            quint64 n = head[1] & 127;
            if (n >= 126) {
                const auto more = take(n == 126 ? 2 : 8, ms);
                n = 0;
                for (auto c : more)
                    n = n << 8 | quint8(c);
            }
            require(!(head[1] & 0x80) && n <= 16777216 && message.size() + qsizetype(n) <= 33554432);
            const auto body = take(qsizetype(n), ms);
            if (opcode == 8) {
                closeCode = body.size() >= 2 ? quint8(body[0]) << 8 | quint8(body[1]) : 1005;
                throw Trouble{QStringLiteral("Edge закрыл соединение, код %1").arg(closeCode), true};
            }
            if (opcode == 9)
                send(body, 10);
            if (opcode > 7)
                continue;
            if (opcode)
                kind = opcode;
            message += body;
            if (head[0] & 0x80)
                break;
        }
        out = message;
        return kind == 2;
    }
};
const Bytes token = "6A5AA1D4EAFF4E9FB37E23D68491D6F4", chromium = "143.0.3650.75";
inline qint64 &drift() {
    static qint64 ms = 0;
    return ms;
}
// Sec-MS-GEC of the Edge "read aloud" service: a checksum and SHA-256, as in the msedge-tts package used by Stream Panel.
inline Bytes signature(Bytes text) {
    const auto message = "Copyright (C) Microsoft Corporation. All rights reserved." + text;
    const auto digest = QCryptographicHash::hash(message, QCryptographicHash::Sha256);
    auto word = [](const Bytes &data, qsizetype at) { return qFromLittleEndian<quint32>(data.constData() + at); };
    auto swap = [](quint32 v) { return v << 16 | v >> 16; };
    auto term = [&](quint32 v, quint32 key, quint32 a, quint32 b, quint32 c) {
        const quint32 sum = v * key + swap(v) * a, product = swap(sum) * b;
        return swap(product) * c + product;
    };
    auto stir = [&](quint32 v, std::initializer_list<quint32> list) {
        for (auto m : list)
            v = swap(v) * m;
        return v;
    };
    const quint32 one = word(digest, 0) | 1, two = word(digest, 4) | 1;
    const auto padded = message + Bytes((8 - message.size() % 8) % 8, 0);
    quint32 sums = 0, last = 0, mix = 0, mixes = 0;
    for (qsizetype at = 0; at < padded.size(); at += 8) {
        const auto a = word(padded, at), b = word(padded, at + 4);
        const auto head = term(a, one, 0xEF0569FB, 0x76F50F34, 0xC3EFEA97);
        last = term(b, two, 0xC31713DB, 0x1881CE3C, 0x35BD1EC9);
        sums += head + last;
        mix = stir((mix + a) * one, {0xCF98B111, 0x87085B9F, 0x12CEB96D, 0x257E1D83});
        mixes += mix;
        mix = stir((mix + b) * two, {0xA27416F5, 0xD38396FF, 0x7C932B89, 0xBFA49F69});
        mixes += mix;
    }
    Bytes sum(8, 0);
    qToLittleEndian<quint32>(last ^ mix, sum.data());
    qToLittleEndian<quint32>(sums ^ mixes, sum.data() + 4);
    return (sum.toHex() + "-" + digest.toHex()).toUpper();
}
inline Bytes signature(qint64 ms) {
    auto ticks = ms / 1000 + 11644473600LL;
    ticks -= ticks % 300;
    return signature(Bytes::number(ticks * 10000000LL) + token);
}
inline QString change(double n, QString unit) { return (n >= 0 ? "+" : "") + QString::number(qRound(n)) + unit; }
inline QString ssml(QString text, QString voice, double rate, double pitch, QString lang = "en-US") {
    text.replace(QRegularExpression("[\\x00-\\x08\\x0B\\x0C\\x0E-\\x1F]"), " ");
    return "<speak version='1.0' xmlns='http://www.w3.org/2001/10/synthesis' xml:lang='" + lang + "'><voice name='" + voice.toHtmlEscaped() +
           "'><prosody pitch='" + change(pitch, "Hz") + "' rate='" + change(qMax(-90., rate), "%") + "' volume='+0%'>" + text.toHtmlEscaped() +
           "</prosody></voice></speak>";
}
inline Bytes edgeOnce(QString text, QString voice, double rate, double pitch) {
    const auto id = [] { return uuid().remove('-').toUtf8(); };
    const auto base = qEnvironmentVariable("KR4V3R_EDGE_URL", "wss://speech.platform.bing.com/consumer/speech/synthesize/readaloud/edge/v1");
    QUrl url(base + "?TrustedClientToken=" + token + "&ConnectionId=" + id() + "&Sec-MS-GEC=" + signature(qint64(QDateTime::currentMSecsSinceEpoch() + drift())) +
             "&Sec-MS-GEC-Version=2-" + chromium);
    const Bytes major = chromium.split('.').first();
    Socket ws;
    ws.open(url, {{"Pragma", "no-cache"}, {"Cache-Control", "no-cache"}, {"Origin", "chrome-extension://jdiccldimpdaibmpdkjnbmckianbfold"},
                  {"User-Agent", "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/" + major + ".0.0.0 Safari/537.36 Edg/" + major + ".0.0.0"},
                  {"Accept-Language", "en-US,en;q=0.9"}, {"Cookie", "muid=" + id().toUpper() + ";"}});
    const auto stamp = QLocale::c().toString(QDateTime::currentDateTimeUtc(), "ddd MMM dd yyyy HH:mm:ss").toUtf8() + " GMT+0000 (Coordinated Universal Time)";
    ws.send("X-Timestamp:" + stamp + "\r\nContent-Type:application/json; charset=utf-8\r\nPath:speech.config\r\n\r\n"
            "{\"context\":{\"synthesis\":{\"audio\":{\"metadataoptions\":{\"sentenceBoundaryEnabled\":\"false\",\"wordBoundaryEnabled\":\"false\"},"
            "\"outputFormat\":\"audio-24khz-48kbitrate-mono-mp3\"}}}}\r\n");
    ws.send("X-RequestId:" + id() + "\r\nContent-Type:application/ssml+xml\r\nX-Timestamp:" + stamp + "Z\r\nPath:ssml\r\n\r\n" +
            ssml(text, voice, rate, pitch).toUtf8());
    Bytes audio, part;
    for (;;) {
        if (ws.receive(part, 15000)) {
            if (part.size() < 2)
                continue;
            const int head = quint8(part[0]) << 8 | quint8(part[1]);
            if (part.mid(2, head).contains("Path:audio"))
                audio += part.mid(2 + head);
        } else if (part.left(part.indexOf("\r\n\r\n")).contains("Path:turn.end"))
            break;
    }
    if (audio.size() < 500)
        throw Trouble{QStringLiteral("Голос не смог прочитать этот текст. Проверьте имя голоса")};
    return audio;
}
inline Bytes edge(QString text, QString voice, double rate, double pitch) {
    for (int attempt = 0;; ++attempt) {
        try {
            return edgeOnce(text, voice, rate, pitch);
        } catch (const Trouble &e) {
            // A wrong Windows clock breaks the signature: use the time of the server.
            if (e.status == 403 && e.server > 0 && attempt == 0) {
                drift() = e.server - QDateTime::currentMSecsSinceEpoch();
                continue;
            }
            if (!e.again || attempt >= 2)
                throw;
            QThread::msleep(attempt ? 2000 : 1000);
        }
    }
}
inline Bytes fetch(QNetworkRequest req, Bytes body, QString who, int limit = 33554432, QFile *file = nullptr) {
    static auto *net = new QNetworkAccessManager;
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setTransferTimeout(20000);
    auto *reply = body.isNull() ? net->get(req) : net->post(req, body);
    QEventLoop loop;
    bool full = true;
    qint64 total = 0;
    if (file)
        QObject::connect(reply, &QNetworkReply::readyRead, reply, [&] {
            const auto data = reply->readAll();
            total += data.size();
            full = full && total <= limit && file->write(data) == data.size();
            if (!full)
                reply->abort();
        });
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    if (!reply->isFinished())
        loop.exec();
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    auto data = reply->readAll();
    const auto error = reply->error();
    const auto problem = reply->errorString();
    reply->deleteLater();
    if (status == 401 || (status == 403 && who == "Azure"))
        throw Trouble{who + QStringLiteral(": неверный ключ или регион"), false, status};
    if (status == 429)
        throw Trouble{who + QStringLiteral(": превышен лимит запросов"), false, status};
    if (status < 200 || status > 299 || error != QNetworkReply::NoError)
        throw Trouble{who + ": " + (status ? QStringLiteral("ответ %1").arg(status) : problem), true, status};
    if (file && !data.isEmpty())
        full = full && file->write(data) == data.size();
    require(full && data.size() <= limit, "disk");
    return data;
}
inline Bytes azure(QString text, QString voice, double rate, double pitch, QString key, QString region) {
    region = region.toLower().remove(QRegularExpression("[^a-z0-9]"));
    if (key.isEmpty() || region.isEmpty())
        throw Trouble{QStringLiteral("Azure: укажите ключ и регион")};
    QNetworkRequest req{QUrl("https://" + region + ".tts.speech.microsoft.com/cognitiveservices/v1")};
    req.setRawHeader("Ocp-Apim-Subscription-Key", key.trimmed().toUtf8());
    req.setRawHeader("Content-Type", "application/ssml+xml");
    req.setRawHeader("X-Microsoft-OutputFormat", "audio-24khz-48kbitrate-mono-mp3");
    req.setRawHeader("User-Agent", "KR4V3R-Studio");
    const auto lang = QRegularExpression("^[a-z]{2,3}-[A-Z]{2}").match(voice).captured();
    auto data = fetch(req, ssml(text, voice, rate, pitch, lang.isEmpty() ? "ru-RU" : lang).toUtf8(), "Azure");
    if (data.size() < 500)
        throw Trouble{QStringLiteral("Azure: пустой ответ. Проверьте имя голоса")};
    return data;
}
inline QStringList pieces(QString rest, int max = 190) {
    QStringList parts;
    rest = rest.trimmed();
    while (rest.size() > max) {
        qsizetype cut = -1;
        for (auto mark : {". ", "! ", "? ", ", "})
            cut = qMax(cut, rest.lastIndexOf(QLatin1String(mark), max));
        if (cut < max / 2)
            cut = rest.lastIndexOf(' ', max);
        if (cut <= 0)
            cut = max;
        parts << rest.left(cut + 1).trimmed();
        rest = rest.mid(cut + 1).trimmed();
    }
    if (!rest.isEmpty())
        parts << rest;
    return parts;
}
inline Bytes google(QString text, QString lang, double rate) {
    Bytes all;
    const auto parts = pieces(text);
    for (int i = 0; i < parts.size(); ++i) {
        const auto query = Twitch::encode({{"ie", "UTF-8"}, {"client", "tw-ob"}, {"tl", lang.isEmpty() ? "ru" : lang}, {"q", parts[i]}, {"total", int(parts.size())},
                                           {"idx", i}, {"textlen", int(parts[i].size())}, {"ttsspeed", rate <= -30 ? "0.24" : "1"}});
        QNetworkRequest req{QUrl::fromEncoded("https://translate.google.com/translate_tts?" + query)};
        req.setRawHeader("User-Agent", "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/120 Safari/537.36");
        all += fetch(req, {}, "Google");
    }
    if (all.size() < 500)
        throw Trouble{QStringLiteral("Google: пустой ответ")};
    return all;
}
// Piper: offline models in the folder shared with Stream Panel.
const Bytes piperHash = "f3c58906402b24f3a96d92145f58acba6d86c9b5db896d207f78dc80811efcea";
inline QString piperDir() { return root + "/config/studio-services/panel/data/piper"; }
inline QString piperExe() { return qEnvironmentVariable("PIPER_BIN", piperDir() + "/bin/piper/piper.exe"); }
inline bool safeName(QString name) { return matches(name, "[A-Za-z0-9_][A-Za-z0-9_.-]{0,79}"); }
inline Bytes piper(QString text, QString voice, double rate, int speaker) {
    if (!QFileInfo::exists(piperExe()))
        throw Trouble{QStringLiteral("Piper не установлен. Установите его в разделе озвучки")};
    const auto model = piperDir() + "/voices/" + voice + ".onnx";
    if (!safeName(voice) || !QFileInfo::exists(model))
        throw Trouble{QStringLiteral("Голос Piper не найден • ") + voice};
    // Relative names and stdout: Piper cannot open a path with Cyrillic letters.
    const auto config = QJsonDocument::fromJson(readFile(model + ".json")).object();
    const int hz = config["audio"].toObject()["sample_rate"].toInt(22050);
    QStringList args{"--model", voice + ".onnx", "--output_raw", "--quiet", "--length_scale", QString::number(1 / qMax(0.3, 1 + rate / 100), 'f', 3)};
    if (speaker > 0)
        args << "--speaker" << QString::number(speaker);
    QProcess p;
    p.setStandardErrorFile(QProcess::nullDevice());
    p.setWorkingDirectory(piperDir() + "/voices");
    p.start(piperExe(), args);
    p.write(text.simplified().toUtf8() + '\n');
    p.closeWriteChannel();
    if (!p.waitForFinished(30000)) {
        p.kill();
        p.waitForFinished(2000);
        throw Trouble{QStringLiteral("Piper не ответил вовремя")};
    }
    const auto pcm = p.readAllStandardOutput();
    if (p.exitCode() || p.exitStatus() != QProcess::NormalExit || pcm.size() < 100)
        throw Trouble{QStringLiteral("Piper завершился с ошибкой")};
    Bytes wave;
    QDataStream out(&wave, QIODevice::WriteOnly);
    out.setByteOrder(QDataStream::LittleEndian);
    out.writeRawData("RIFF", 4);
    out << quint32(36 + pcm.size());
    out.writeRawData("WAVEfmt ", 8);
    out << quint32(16) << quint16(1) << quint16(1) << quint32(hz) << quint32(hz * 2) << quint16(2) << quint16(16);
    out.writeRawData("data", 4);
    out << quint32(pcm.size());
    return wave + pcm;
}
inline void download(QUrl url, QString path, int limit, Bytes hash = {}) {
    require(QDir().mkpath(QFileInfo(path).absolutePath()), "disk");
    QTemporaryFile file(path + ".XXXXXX.part");
    require(file.open(), "disk");
    fetch(QNetworkRequest(url), {}, QStringLiteral("Загрузка"), limit, &file);
    require(file.flush() && file.size() > 0, "disk");
    if (!hash.isEmpty()) {
        QCryptographicHash sum(QCryptographicHash::Sha256);
        file.seek(0);
        require(sum.addData(&file) && sum.result().toHex() == hash, "hash");
    }
    QFile::remove(path);
    require(file.rename(path), "disk");
    file.setAutoRemove(false);
}
inline void installPiper() {
    const auto zip = piperDir() + "/piper.zip", bin = piperDir() + "/bin";
    download(QUrl("https://github.com/rhasspy/piper/releases/download/2023.11.14-2/piper_windows_amd64.zip"), zip, 134217728, piperHash);
    auto cleanup = qScopeGuard([&] { QFile::remove(zip); });
    require(QDir().mkpath(bin), "disk");
    const auto tar = qEnvironmentVariable("SystemRoot", "C:/Windows") + "/System32/tar.exe";
    require(QProcess::execute(tar, {"-xf", QDir::toNativeSeparators(zip), "-C", QDir::toNativeSeparators(bin)}) == 0 && QFileInfo::exists(piperExe()), "disk");
}
inline void installVoice(QString name) {
    // ru_RU-dmitri-medium -> ru/ru_RU/dmitri/medium/
    const auto parts = name.split('-');
    require(safeName(name) && parts.size() == 3);
    const auto base = "https://huggingface.co/rhasspy/piper-voices/resolve/v1.0.0/" + parts[0].left(2) + "/" + parts[0] + "/" + parts[1] + "/" + parts[2] + "/" + name + ".onnx";
    download(QUrl(base + ".json"), piperDir() + "/voices/" + name + ".onnx.json", 4194304);
    download(QUrl(base), piperDir() + "/voices/" + name + ".onnx", 268435456);
}
inline Object handle(Object msg) {
    static int failures = 0;
    static qint64 restUntil = 0;
    static QString lastProblem;
    const auto id = msg["id"];
    try {
        if (msg["op"] == "piper") {
            msg["voice"].toString().isEmpty() ? installPiper() : installVoice(msg["voice"].toString());
            return {{"id", id}, {"installed", msg["voice"].toString()}};
        }
        const auto parts = msg["parts"].toArray();
        require(!parts.isEmpty() && parts.size() <= 12);
        const double rate = msg["rate"].toDouble(), pitch = msg["pitch"].toDouble();
        const auto key = msg["key"].toString(), region = msg["region"].toString();
        auto all = [&](QString engine) {
            Array data;
            for (auto v : parts) {
                const auto part = v.toObject();
                const auto text = part["text"].toString().left(600), voice = part["voice"].toString();
                const auto sound = engine == "edge"    ? edge(text, voice, rate, pitch)
                                   : engine == "azure" ? azure(text, voice, rate, pitch, key, region)
                                   : engine == "piper" ? piper(text, voice, rate, part["speaker"].toInt())
                                                       : google(text, part["google"].toString(), rate);
                data.append(QString::fromLatin1(sound.toBase64()));
            }
            return Object{{"id", id}, {"data", data}, {"engine", engine}};
        };
        const auto engine = msg["engine"].toString();
        require(matches(engine, "edge|azure|google|piper"));
        if (engine != "edge")
            return all(engine);
        auto mode = msg["fallback"].toString();
        if (mode == "auto" || mode.isEmpty())
            mode = key.isEmpty() || region.isEmpty() ? "google" : "azure";
        QString problem;
        const auto now = QDateTime::currentMSecsSinceEpoch();
        try {
            // Edge has just failed twice: do not make the viewers wait for another timeout.
            if (now < restUntil && mode != "none")
                throw Trouble{lastProblem};
            auto done = all("edge");
            failures = 0;
            return done;
        } catch (const Trouble &e) {
            problem = e.text;
            if (e.again && ++failures >= 2) {
                restUntil = QDateTime::currentMSecsSinceEpoch() + 120000;
                lastProblem = e.text;
            }
            if (mode == "none")
                throw;
        }
        auto done = all(mode);
        done["note"] = problem;
        return done;
    } catch (const Trouble &e) {
        return {{"id", id}, {"error", e.text}};
    } catch (const Failure &e) {
        return {{"id", id}, {"error", e.reason == "hash" ? QStringLiteral("Файл повреждён при загрузке") : e.reason == "disk" ? QStringLiteral("Не удалось записать или прочитать файл") : QStringLiteral("Неверный запрос озвучки")}};
    }
}
inline int run() {
#ifdef Q_OS_WIN
    _setmode(_fileno(stdin), _O_BINARY);
#endif
    std::string line;
    while (std::getline(std::cin, line))
        output(handle(QJsonDocument::fromJson(Bytes::fromStdString(line)).object()));
    return 0;
}
inline void test() {
    // Values computed by the client of Stream Panel.
    require(signature(qint64(1767225600000)) == "723A6EBC411B23BB-214991EA6B1E401F3D777A699DDDEE75E29740EA7A5DCD1007366FA1090DD267");
    require(ssml("a<b&\"c\"\v", "ru-RU-DmitryNeural", 10, -5.4).contains("pitch='-5Hz' rate='+10%' volume='+0%'>a&lt;b&amp;&quot;c&quot; <"));
    const auto parts = pieces(QStringLiteral("Привет, это очень длинное сообщение. ").repeated(15));
    require(parts.size() > 1 && std::all_of(parts.begin(), parts.end(), [](const QString &p) { return p.size() <= 191; }));
    require(handle({{"id", 1}, {"engine", "edge"}}).contains("error") && handle({{"id", 1}, {"engine", "piper"}, {"parts", Array{Object{{"text", "x"}, {"voice", "../x"}}}}}).contains("error"));
}
} // namespace Speech
