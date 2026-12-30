// Start together with Windows: a shortcut in the Startup folder. The registry has no working folder, and Studio needs one.
#ifdef _WIN32
#include <shlobj.h>
#include <shobjidl.h>
#include <wrl/client.h>
#pragma comment(lib,"ole32.lib")
#pragma comment(lib,"shell32.lib")
#pragma comment(lib,"uuid.lib")
#endif
namespace StudioStartup {
inline QString place(){
    QString folder;
#ifdef _WIN32
    PWSTR path=nullptr;
    if(SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Startup,0,nullptr,&path)))folder=QString::fromWCharArray(path);
    CoTaskMemFree(path);
#endif
    if(folder.isEmpty())return {};
    // The native and the full edition may be installed side by side.
    const bool nativeOnly=QFileInfo::exists(QCoreApplication::applicationDirPath()+"/../../native.build");
    return QDir::fromNativeSeparators(folder)+(nativeOnly?"/KR4V3R Studio Native.lnk":"/KR4V3R Studio.lnk");
}
inline QString target(const QString &link){
    return QFileInfo::exists(link)?QDir::cleanPath(QFileInfo(link).symLinkTarget()):QString();
}
// Another copy of Studio may own the shortcut.
inline bool enabled(const QString &link){
    return !link.isEmpty()&&target(link).compare(QDir::cleanPath(QCoreApplication::applicationFilePath()),Qt::CaseInsensitive)==0;
}
inline bool set(const QString &link,bool on){
    if(link.isEmpty())return false;
    if(!on)return !QFileInfo::exists(link)||QFile::remove(link);
#ifdef _WIN32
    Microsoft::WRL::ComPtr<IShellLinkW> shell;
    Microsoft::WRL::ComPtr<IPersistFile> file;
    const auto program=QDir::toNativeSeparators(QCoreApplication::applicationFilePath()).toStdWString();
    const auto folder=QDir::toNativeSeparators(QCoreApplication::applicationDirPath()).toStdWString();
    if(FAILED(CoCreateInstance(CLSID_ShellLink,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&shell))))return false;
    if(FAILED(shell->SetPath(program.c_str()))||FAILED(shell->SetWorkingDirectory(folder.c_str()))||
       FAILED(shell->SetArguments(L"--portable --minimize-to-tray"))||FAILED(shell.As(&file)))return false;
    return SUCCEEDED(file->Save(QDir::toNativeSeparators(link).toStdWString().c_str(),TRUE))&&enabled(link);
#else
    return false;
#endif
}
}
