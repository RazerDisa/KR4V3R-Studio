#pragma once
#include <QSplitter>
#include <QStatusBar>
#include <QWindow>
#include <QMainWindow>
#ifdef _WIN32
#include <windows.h>
#endif
class StudioDockPolicy final : public QObject {
    QMainWindow *owner;
    bool freed=false;
    void sync(){
#ifdef _WIN32
        const bool keep=qApp->property("studioKeepDocks").toBool();
        // Nothing to do while the option is off and no dock has been released.
        if(!keep&&!freed)return;
        freed=keep;
        for(auto *dock:owner->findChildren<QDockWidget *>(QString(),Qt::FindDirectChildrenOnly)){
            if(!dock->isFloating()||!dock->isVisible()||!dock->windowHandle()){freed=freed||dock->property("studioUnowned").toBool();continue;}
            const auto handle=reinterpret_cast<HWND>(dock->winId());
            const auto parent=reinterpret_cast<HWND>(owner->winId());
            if(!IsWindow(handle) || (GetWindowLongPtrW(handle,GWL_STYLE)&WS_CHILD))continue;
            const auto current=GetWindow(handle,GW_OWNER);
            if(keep && current==parent){
                SetWindowLongPtrW(handle,GWLP_HWNDPARENT,0);
                dock->setProperty("studioUnowned",true);
            }else if(!keep && dock->property("studioUnowned").toBool()){
                if(!current)SetWindowLongPtrW(handle,GWLP_HWNDPARENT,reinterpret_cast<LONG_PTR>(parent));
                dock->setProperty("studioUnowned",false);
            }
        }
#endif
    }
public:
    std::function<void()> beforeClose,relayout;
    explicit StudioDockPolicy(QMainWindow *mainWindow):QObject(mainWindow),owner(mainWindow){
        QSettings cfg(QCoreApplication::applicationDirPath()+"/../../config/studio-deck.ini",QSettings::IniFormat);
        qApp->setProperty("studioKeepDocks",cfg.value("workspace/keepDocks",false));
        auto *timer=new QTimer(this);
        connect(timer,&QTimer::timeout,this,[this](){sync();});
        timer->start(200);
    }
    bool eventFilter(QObject *,QEvent *event) override {
        if(event->type()==QEvent::Close && beforeClose)beforeClose();
        if(event->type()==QEvent::WindowStateChange)sync();
        if((event->type()==QEvent::Resize||event->type()==QEvent::LayoutRequest)&&relayout)
            relayout();
        return false;
    }
};
