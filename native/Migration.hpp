#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLockFile>
#include <QMessageBox>
#include <QProcess>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTimer>
#include <QSettings>
#include <QFileDialog>
#include <QListWidget>
#include <QMenu>
#include <QPlainTextEdit>
namespace StudioTransfer {
inline QString root() { return QDir::cleanPath(QCoreApplication::applicationDirPath()+"/../../config"); }
inline QString pending() { return root()+"/studio-transfer.json"; }
inline QString standardPath() { return QDir(qEnvironmentVariable("APPDATA")).filePath("obs-studio"); }
inline QJsonObject run(const QJsonObject &request) {
    const auto service=root()+"/../services/";
    QProcess job;
    QSettings prefs(root()+"/studio-deck.ini",QSettings::IniFormat);
    if(qEnvironmentVariable("KR4V3R_NATIVE_ONLY")=="1"||prefs.value("runtime/noNode",false).toBool()||!QFileInfo::exists(service+"node.exe"))
        job.start(service+"voice/python.exe",QStringList{"-I",service+"studio-import.py"});
    else job.start(service+"node.exe",QStringList{service+"migrate.mjs"});
    if (job.waitForStarted(5000)) {
        job.write(QJsonDocument(request).toJson(QJsonDocument::Compact));
        job.closeWriteChannel();
        if (job.waitForFinished(request.value("action").toString()=="scan" ? 30000 : -1)) {
            const auto response=QJsonDocument::fromJson(job.readAllStandardOutput()).object();
            if (!response.isEmpty()) return response;
        } else {
            job.kill();
            job.waitForFinished();
        }
    }
    return QJsonObject{{"error",QStringLiteral("Мастер недоступен. Проверьте папку services и доступ к файлам.")}};
}
inline void beforeConfig() {
    static QLockFile lock(root()+"/studio-transfer.lock");
    lock.setStaleLockTime(0);
    if (!lock.tryLock(0)) {
        if (QFileInfo::exists(pending())) throw "Please close the other Studio instance before importing.";
        return;
    }
    qApp->setProperty("studioTransferOwner",true);
    QFile file(pending());
    if (!file.exists()) return;
    if (!file.open(QIODevice::ReadOnly)) throw "Cannot read pending Studio import.";
    auto plan=QJsonDocument::fromJson(file.readAll()).object();
    file.close();
    if (!file.remove()) throw "Cannot consume pending Studio import.";
    const auto result=run(plan);
    const auto title=QStringLiteral("Перенос из OBS");
    if (result.contains("error")) QMessageBox::warning(nullptr,title,result.value("error").toString());
    else QMessageBox::information(nullptr,title,result.value("message").toString());
}
}
