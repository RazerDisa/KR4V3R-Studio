#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <QtCore>
#include <QtNetwork>
#include <cstdio>
#include <thread>
#include <mutex>
#include <atomic>
#include <iostream>
#include <memory>
#ifdef Q_OS_WIN
#include <windows.h>
#include <wincrypt.h>
#include <winhttp.h>
#include <io.h>
#include <fcntl.h>
#endif

using Object = QJsonObject;
using Array = QJsonArray;
using Bytes = QByteArray;
static QString root;
struct Failure {
    QString reason;
    int status = 0;
    QString detail = {};
};
static void require(bool ok, QString reason = "format") {
    if (!ok)
        throw Failure{reason};
}
static Bytes pack(Object obj) { return QJsonDocument(obj).toJson(QJsonDocument::Compact); }
static Bytes pack(Array arr) { return QJsonDocument(arr).toJson(QJsonDocument::Compact); }
static void output(Object obj) {
    static std::mutex guard;
    std::lock_guard lock(guard);
    const auto line = pack(obj) + '\n';
    fwrite(line.constData(), 1, line.size(), stdout);
    fflush(stdout);
}
static QString uuid() { return QUuid::createUuid().toString(QUuid::WithoutBraces); }
static void save(QString path, Bytes data) {
    QSaveFile file(path);
    require(QDir().mkpath(QFileInfo(path).absolutePath()) && file.open(QIODevice::WriteOnly) &&
                file.write(data) == data.size() && file.commit(),
            "disk");
}
static Bytes readFile(QString path) {
    QFile file(path);
    require(file.open(QIODevice::ReadOnly) && file.size() <= 67108864, "disk");
    auto data = file.read(67108865);
    require(data.size() <= 67108864 && file.error() == QFileDevice::NoError, "disk");
    return data;
}
static bool matches(QString text, QString regex) {
    return QRegularExpression(QRegularExpression::anchoredPattern(regex)).match(text).hasMatch();
}
#include "transfer.hpp"
#include "update.hpp"
#include "twitch.hpp"
#include "voice.hpp"
#include "neural.hpp"
#include "speech.hpp"
int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    root = QDir::cleanPath(app.applicationDirPath() + "/../..");
    if (QFileInfo::exists(root + "/native.build"))
        Update::name = "KR4V3R-Studio-Native-Setup-x64.exe";
    const auto args = app.arguments().mid(1);
    try {
        const auto cmd = args.value(0);
        if (cmd == "silero") return Neural::run(args.contains("--test"));
        if (cmd == "speech") return Speech::run();
        if (cmd == "transfer") {
            QFile input;
            require(input.open(stdin, QIODevice::ReadOnly));
            output(Transfer::run(root + "/config", QJsonDocument::fromJson(input.readAll()).object()));
        } else if (cmd == "update")
            output(Update::run(args.mid(1)));
        else if (cmd == "install")
            Update::install(args.mid(1));
        else if (cmd == "voice")
            return Voice::run(args.mid(1));
        else if (cmd == "broadcast" || cmd == "automation")
            Twitch::run(args);
        else if (cmd == "tls") {
            require(QSslSocket::supportsSsl(), "tls");
            output({{"backend", QSslSocket::activeBackend()}});
        } else if (cmd == "test") {
            Update::test();
            Twitch::test();
            Voice::test();
            Speech::test();
            output({{"ok", true}});
        } else
            return 2;
    } catch (const Failure &e) {
        if (args.value(0) == "transfer")
            output({{"error", "Ошибка переноса. Проверьте папку OBS и повторите сканирование."}});
        else if (args.value(0) == "install") {
#ifdef Q_OS_WIN
            MessageBoxW(nullptr, L"Не удалось запустить обновление. Повторите проверку в Studio.",
                        L"KR4V3R Studio", MB_ICONERROR);
#endif
            return 1;
        } else {
            output({{"error", e.reason}});
            if (args.value(0) == "silero" || args.value(0) == "tls" || args.value(0) == "voice" || args.value(0) == "test" ||
                args.value(0) == "automation")
                return 1;
        }
    }
}
