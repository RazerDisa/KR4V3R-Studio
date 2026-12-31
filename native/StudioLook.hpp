#pragma once
#include <QApplication>
#include <QActionGroup>
#include <QMenu>
#include <QPointer>
#include <QSettings>
#include <QWidget>
#include <QFormLayout>
#include <QCheckBox>
#include <QLabel>
#include <QGridLayout>
#include <QTimer>
#include <functional>
#include <utility>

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
        {"#1d252d","#1b2129","#242039","#1d2224"},
        {"#1f4b43","#1c463f","#3a3160","#1d4139"},
        {"#7fa79e","#7fa79e","#9b8fc6","#7fa79e"}
    };
    for(const auto &t:colors)
        qss.replace(QLatin1String(t.base),QLatin1String(aurora?t.aurora:minimal?t.minimal:t.carbon));
    for(int r:{8,9,10,12,14})
        qss.replace(QStringLiteral("border-radius:%1px").arg(r),
                    QStringLiteral("border-radius:%1px").arg(aurora?r+3:minimal?6:4));
    if(minimal){
        qss.replace("padding:9px 13px","padding:5px 9px");
        qss.replace("padding:8px 10px","padding:5px 8px");
        qss.replace("padding:10px 20px","padding:6px 12px");
        qss.replace("font-size:25px","font-size:21px");
    }
    if(qss.contains("QWidget#ControlSurface QFrame#NativeCard")){
        if(aurora)qss+=QStringLiteral(R"LOOK(
            QWidget#ControlSurface QFrame#NativeCard {border-top:2px solid #7463aa;}
            QWidget#ControlSurface QLabel#NativeHeading {color:#ded6ff;padding-bottom:3px;}
        )LOOK");
        else if(minimal)qss+=QStringLiteral(R"LOOK(
            QWidget#ControlSurface QFrame#NativeCard {border:0;border-bottom:1px solid #364044;}
            QWidget#ControlSurface QLabel#NativeHeading {font-size:16px;}
        )LOOK");
        else qss+=QStringLiteral("QWidget#ControlSurface QFrame#NativeCard {border-left:3px solid #35887c;}");
    }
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

// Each observer lives with its layout. Coalesce Qt style/resize notifications so
// changes never rebuild form fields, move focus or reconnect action handlers.
inline int metric(int carbon,int aurora,int minimal)
{
    return current()=="Minimal"?minimal:current()=="Carbon"?carbon:aurora;
}
class LayoutWatch final : public QObject {
    QPointer<QWidget> view;
    std::function<void(int)> update;
    bool pending=false;
    bool eventFilter(QObject *,QEvent *event) override
    {
        if(!pending && (event->type()==QEvent::Resize||event->type()==QEvent::StyleChange||
                        event->type()==QEvent::Show||event->type()==QEvent::FontChange)){
            pending=true;
            QTimer::singleShot(0,this,[this](){
                pending=false;
                if(view)update(view->width());
            });
        }
        return false;
    }
public:
    LayoutWatch(QWidget *widget,QObject *owner,std::function<void(int)> fn)
        :QObject(owner),view(widget),update(std::move(fn))
    {
        widget->installEventFilter(this);
        update(widget->width());
    }
};
inline void density(QLayout *layout,int margin,int gap)
{
    auto *view=layout->parentWidget();
    if(!view)return;
    new LayoutWatch(view,layout,[layout,margin,gap](int){
        const int x=metric(margin,margin+3,margin/2);
        const int y=metric(margin*4/5,margin,margin/2);
        layout->setContentsMargins(x,y,x,y);
        layout->setSpacing(metric(gap,gap+2,qMax(3,gap/2)));
    });
}
inline int pageColumns(const QString &key,int width)
{
    // Keep chronological lists, long editors and the draggable deck in order.
    if(key=="deck"||key=="events"||key=="moments"||key=="channel"||key=="bot")return 1;
    const bool tiles=key=="stats"||key=="timers"||key=="goals";
    const bool editor=key=="tts"||key=="alerts"||key=="donate"||key=="glass";
    const int minimum=tiles?metric(480,520,440):editor?metric(630,680,580):metric(560,610,510);
    return qBound(1,(width-12)/minimum,tiles?3:2);
}
// Keep the original widget and tab order. Only move layout items when the
// number of columns changes. Hidden cards remain owned by the same surface.
inline void reflow(QGridLayout *grid,int columns)
{
    if(grid->property("lookColumns").toInt()==columns)return;
    grid->setProperty("lookColumns",columns);
    QList<QLayoutItem *> items;
    while(grid->count())items.append(grid->takeAt(0));
    for(int col=0;col<qMax(columns,grid->columnCount());++col)
        grid->setColumnStretch(col,col<columns?1:0);
    for(int i=0;i<int(items.size());++i)grid->addItem(items.at(i),i/columns,i%columns,1,1,items.at(i)->alignment());
}
inline void tabs(QWidget *viewport,QGridLayout *grid)
{
    new LayoutWatch(viewport,grid,[grid](int width){
        int unit=metric(118,126,106);
        for(int i=0;i<grid->count();++i)
            unit=qMax(unit,grid->itemAt(i)->widget()->sizeHint().width()+grid->spacing());
        reflow(grid,qBound(1,(width-44)/unit,grid->count()));
    });
}
inline void cards(QWidget *viewport,QGridLayout *grid,const QString &key)
{
    grid->setAlignment(Qt::AlignTop);
    grid->setContentsMargins(2,2,2,2);
    new LayoutWatch(viewport,grid,[grid,key](int width){
        grid->setSpacing(metric(12,16,8));
        int columns=qMin(qMax(1,grid->count()),pageColumns(key,width));
        int widest=0;
        for(int i=0;i<grid->count();++i)
            widest=qMax(widest,grid->itemAt(i)->minimumSize().width());
        while(columns>1&&columns*(widest+grid->spacing())>width-4)--columns;
        reflow(grid,columns);
    });
}
inline void formCard(QWidget *frame,QFormLayout *form,QLayout *actions=nullptr)
{
    new LayoutWatch(frame,form,[form,actions](int width){
        form->setHorizontalSpacing(metric(18,24,12));
        form->setVerticalSpacing(metric(8,11,5));
        form->setRowWrapPolicy(width<400?QFormLayout::WrapAllRows:QFormLayout::WrapLongRows);
        if(actions)actions->setSpacing(metric(8,10,6));
        // A row is as high as its field: give a label of several lines the room it needs.
        for(int row=0;row<form->rowCount();++row){
            auto *head=form->itemAt(row,QFormLayout::LabelRole),*field=form->itemAt(row,QFormLayout::FieldRole);
            auto *label=head?qobject_cast<QLabel *>(head->widget()):nullptr;
            if(!label||!label->wordWrap()||!field||!field->widget())continue;
            const int line=qobject_cast<QCheckBox *>(field->widget())?0:qMin(field->widget()->sizeHint().height(),field->widget()->maximumHeight());
            const int need=qMax(line,label->heightForWidth(qMin(label->sizeHint().width(),qMax(80,width-40))));
            if(need>0&&label->minimumHeight()!=need)label->setMinimumHeight(need);
        }
    });
}
}
