#pragma once
#include <QApplication>
#include <QActionGroup>
#include <QMenu>
#include <QPointer>
#include <QSettings>
#include <QWidget>

namespace StudioLook {
inline QString path() { return QCoreApplication::applicationDirPath()+"/../../config/studio-look.ini"; }
inline QString &current()
{
    static QString name=[]{
        const auto choice=QSettings(path(),QSettings::IniFormat).value("appearance/name").toString();
        return choice=="Carbon"||choice=="Minimal"?choice:QStringLiteral("Aurora");
    }();
    return name;
}

// Translate only Studio's UI palette. Do not recolor the OBS base theme, video or web pages.
inline QString render(QString qss)
{
    const bool aurora=current()=="Aurora", minimal=current()=="Minimal";
    struct Token {const char *base,*carbon,*aurora,*minimal;};
    static constexpr Token colors[]={
        {"#0b0f14","#090c10","#0c0b1c","#0d1011"},
        {"#0d1116","#0d1015","#111023","#101315"},
        {"#151b22","#181d24","#1a192f","#191d20"},
        {"#1b242d","#1e252e","#23213e","#1d2225"},
        {"#303a45","#29323d","#302c4b","#252c30"},
        {"#36414b","#394654","#494266","#364044"},
        {"#2b343d","#303740","#363353","#272e30"},
        {"#3b4855","#344251","#433a65","#303a3d"},
        {"#1b423d","#183c38","#392e59","#193832"},
        {"#4cecc8","#55ebca","#bba4ff","#62e4c3"},
        {"#80f5da","#89f9df","#ddd0ff","#95f3da"},
        {"#07211c","#06211c","#170e30","#09251e"},
        {"#eef4f8","#f3f5fc","#f5f3ff","#f1f5f5"},
        {"#97a6b2","#a2adba","#b4b1d1","#a9b5b7"},
        {"#c3ced6","#c6d0dc","#d4d0ee","#c7d1d1"},
        {"#66737e","#8493a3","#908cae","#859393"},
        {"#1d252d","#1b2129","#242039","#1d2224"}
    };
    for(const auto &t:colors)
        qss.replace(QLatin1String(t.base),QLatin1String(aurora?t.aurora:minimal?t.minimal:t.carbon));
    for(int r:{8,9,10,12,14})
        qss.replace(QStringLiteral("border-radius:%1px").arg(r),
                    QStringLiteral("border-radius:%1px").arg(aurora?r+3:minimal?6:4));
    if(qss.contains("QToolBar#StudioRail")){
        if(aurora)qss+=QStringLiteral(R"LOOK(
            QWidget#StudioHead {background:qlineargradient(x1:0,y1:0,x2:1,y2:0,stop:0 #21193a,stop:0.65 #15152c,stop:1 #11272e);}
            QDockWidget::title {background:#201f39;color:#f5f3ff;padding:9px 13px;}
            QTabBar::tab:selected {background:#30294e;border-bottom:2px solid #55ebca;}
            QToolBar#StudioRail QToolButton:checked {border:1px solid #806ab5;border-left:3px solid #bba4ff;}
        )LOOK");
        else qss+=QStringLiteral(R"LOOK(
            QToolBar#StudioRail QToolButton:checked {border:none;border-bottom:2px solid #55ebca;}
            QToolBar#StudioRail QScrollBar:horizontal {height:7px;}
            QToolBar#StudioRail QScrollBar::handle:horizontal {background:#52636d;min-width:32px;border-radius:3px;}
            QToolBar#StudioRail QScrollBar::add-line:horizontal,QToolBar#StudioRail QScrollBar::sub-line:horizontal {width:0;}
        )LOOK");
        if(minimal)qss+=QStringLiteral(R"LOOK(
            QMainWindow::separator {width:4px;height:4px;}
            QDockWidget {border:0;background:#191d20;}
            QDockWidget::title {padding:5px 9px;font-size:15px;}
            QDockWidget QToolButton {padding:2px;}
            QWidget#StudioHead QPushButton {padding:5px 10px;}
            QWidget#StudioHome QPushButton {min-height:16px;padding:5px;}
            QTabBar::tab {padding:4px 8px;}
        )LOOK");
    }
    return qss;
}

inline void applyApp(const QString &base,const QString &studio)
{
    qApp->setProperty("studioBaseQss",base);
    qApp->setProperty("studioDialogQss",studio);
    qApp->setStyleSheet(base+render(studio));
}

// Retain the original sheet for reversible switches and dynamically created controls.
inline void style(QWidget *widget,const QString &source)
{
    widget->setProperty("studioOriginalQss",source);
    widget->setStyleSheet(render(source));
}
inline void select(const QString &name)
{
    if(name==current())return;
    current()=name;
    QSettings(path(),QSettings::IniFormat).setValue("appearance/name",name);
    const auto dialogs=qApp->property("studioDialogQss");
    if(dialogs.isValid())qApp->setStyleSheet(qApp->property("studioBaseQss").toString()+render(dialogs.toString()));
    QList<QPointer<QWidget>> targets;
    for(auto *w:QApplication::allWidgets())
        if(w->property("studioOriginalQss").isValid())targets.append(QPointer<QWidget>(w));
    for(const auto &w:targets)
        if(w)w->setStyleSheet(render(w->property("studioOriginalQss").toString()));
}
}
