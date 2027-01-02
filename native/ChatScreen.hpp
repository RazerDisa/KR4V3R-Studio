// The chat on the screen of the streamer, above games and other programs. An ordinary Windows window:
// nothing is loaded into the game. It is drawn only when the chat changes.
namespace StudioChat {
class Screen final:public QWidget {
    Paper paper;
    QImage frame;
    QTimer tick;
    int seen=-1;
    QPoint placed;
    qint64 raised=0;
    QSize drawn;
    bool counted=false;
    int grip=0;                 // edges under the mouse: 1 left, 2 top, 4 right, 8 bottom, 16 the middle
    QPoint from;QRect was;
    QPushButton *done;
    static QString file(){return QCoreApplication::applicationDirPath()+"/../../config/studio-glass.ini";}
public:
#ifdef _WIN32
    StudioPane::Pane pane;
#endif
    QJsonObject cfg;
    bool editing=false,hidden=false,samples=false,secret=false;
    std::function<void(QString)> said;
    static constexpr int key=0x43e0;
    static QJsonObject load(){return QJsonDocument::fromJson(QSettings(file(),QSettings::IniFormat).value("screen").toByteArray()).object();}
    static bool store(const QJsonObject &obj){QSettings s(file(),QSettings::IniFormat);s.setValue("screen",QJsonDocument(obj).toJson(QJsonDocument::Compact));s.sync();return s.status()==QSettings::NoError;}
    static QList<Message> examples(){
        const char *all[][3]={{"Зритель","Так выглядит чат поверх игры","Зритель|#c8d6e6"},{"Модератор","Клики проходят сквозь него прямо в игру","Модератор|#2ee59d"},{"Анна","Всем привет!","Подписчик|#8c7bff"}};
        QList<Message> out;
        for(const auto &r:all){Message m;m.id="s"+QString::number(out.size());m.login=m.name=QString::fromUtf8(r[0]);m.text=QString::fromUtf8(r[1]);m.role=QString::fromUtf8(r[2]);m.at=QDateTime::currentMSecsSinceEpoch();out<<m;}
        return out;
    }
    bool on() const {return cfg.value("on").toBool();}
    explicit Screen(QWidget *parent=nullptr):QWidget(parent){
        setObjectName("StudioChatScreen");setWindowTitle(QStringLiteral("Чат KR4V3R Studio"));
        setAttribute(Qt::WA_TranslucentBackground);setAttribute(Qt::WA_NoSystemBackground);setAttribute(Qt::WA_ShowWithoutActivating);setAttribute(Qt::WA_QuitOnClose,false);
        setMinimumSize(200,120);setMaximumSize(1920,2160);setMouseTracking(true);
        done=new QPushButton(QStringLiteral("Готово"),this);done->setCursor(Qt::PointingHandCursor);done->setFixedSize(110,34);done->hide();
        done->setStyleSheet("QPushButton{background:#4cecc8;color:#07211c;border:0;border-radius:8px;font:700 14px 'Segoe UI';}");
        connect(done,&QPushButton::clicked,this,[this]{edit(false);});
        tick.setInterval(120);connect(&tick,&QTimer::timeout,this,[this]{refresh();});
    }
    ~Screen() override {count(false);}
    void count(bool yes){if(yes==counted)return;counted=yes;buffer().showing+=yes?1:-1;}
    // The place of the window. A monitor can be gone since the last time.
    void place(){
        QRect at(cfg.value("x").toInt(),cfg.value("y").toInt(),qBound(200,cfg.value("w").toInt(420),1920),qBound(120,cfg.value("h").toInt(600),2160));
        bool visible_=false;
        if(cfg.contains("x"))for(auto *s:QGuiApplication::screens()){const auto part=s->availableGeometry().intersected(at);visible_|=part.width()>=80&&part.height()>=60;}
        if(!visible_){
            const auto area=QGuiApplication::primaryScreen()->availableGeometry();
            at.setSize(at.size().boundedTo(area.size()));at.moveTopRight(area.topRight()-QPoint(24,0));at.moveTop(area.top()+(area.height()-at.height())/2);
        }
        setGeometry(at);
    }
    void setup(const QJsonObject &next){
        cfg=next;seen=-1;frame={};
        // Only this window: the chat of the viewers has its own Paper.
        const double fill=qBound(0,cfg.value("fill").toInt(100),100)/100.,shade=qBound(0,cfg.value("shade").toInt(60),100)/100.;
        if(fill!=paper.fill||shade!=paper.shade){paper.fill=fill;paper.shade=shade;paper.art.ready.clear();}
        if(!on()){editing=false;hidden=false;done->hide();tick.stop();dim();count(false);return;}
        count(true);open();
    }
    void open(){
        if(hidden&&!editing){tick.stop();dim();return;}
        const auto flags=Qt::Tool|Qt::FramelessWindowHint|Qt::WindowStaysOnTopHint|Qt::NoDropShadowWindowHint;
        const Qt::WindowFlags want=editing?Qt::WindowFlags(flags):flags|Qt::WindowTransparentForInput|Qt::WindowDoesNotAcceptFocus;
        if(windowFlags()!=want)setWindowFlags(want);
        place();done->setVisible(editing);
#ifdef _WIN32
        // Recording and streaming of the whole monitor do not see it, otherwise the chat would be there twice.
        const bool conceal=cfg.value("private").toBool(true);
        if(!pane.protect(conceal))blog(LOG_WARNING,"Studio chat on screen: Windows cannot hide it from capture, error %lu",pane.error);
        secret=pane.secret;
        if(editing){pane.hide();show();}else hide();
#else
        show();
#endif
        if(editing){activateWindow();setFocus();}
        seen=-1;tick.start();refresh();
    }
    // On Windows the chat itself is a Pane, see there why; this widget is only for moving it.
    bool shown() const {
#ifdef _WIN32
        return pane.visible()||isVisible();
#else
        return isVisible();
#endif
    }
    double ratio() const {
        const auto *s=QGuiApplication::screenAt(geometry().center());
        return s?s->devicePixelRatio():devicePixelRatioF();
    }
    void present(bool changed){
#ifdef _WIN32
        if(editing){if(changed)update();return;}
        if(frame.isNull()){pane.hide();return;}                       // an empty chat costs the game nothing
        const auto *s=QGuiApplication::screenAt(geometry().center());
        const QPoint base=s?s->geometry().topLeft():QPoint();
        const QPoint at=base+(QPointF(pos()-base)*(s?s->devicePixelRatio():1.)).toPoint();
        if(!changed&&at==placed&&pane.visible())return;
        QImage page(frame.size(),QImage::Format_ARGB32_Premultiplied);page.fill(Qt::transparent);
        QPainter p(&page);p.setOpacity(qBound(20,cfg.value("opacity").toInt(90),100)/100.);
        p.drawImage(QRect(QPoint(),page.size()),frame);p.end();
        placed=at;pane.show(at.x(),at.y(),page.width(),page.height(),page.constBits(),int(page.bytesPerLine()));
#else
        if(changed)update();
#endif
    }
    void dim(){
        hide();
#ifdef _WIN32
        pane.hide();
#endif
    }
    void toggle(){if(!on()||editing)return;hidden=!hidden;open();}
    void edit(bool yes){
        if(!on()||yes==editing)return;
        editing=yes;grip=0;
        if(yes)hidden=false;
        else{
            const auto g=geometry();cfg["x"]=g.x();cfg["y"]=g.y();cfg["w"]=g.width();cfg["h"]=g.height();
            if(said)said(store(cfg)?QStringLiteral("Место чата поверх игры сохранено"):QStringLiteral("Не удалось сохранить место чата"));
        }
        open();
    }
    void refresh(){
        const auto now=QDateTime::currentMSecsSinceEpoch();
        if(now-raised>2000&&!editing){
            raised=now;
#ifdef _WIN32
            pane.above();present(false);                    // the game may have changed the resolution of the monitor
#endif
        }
        auto &data=buffer();
        QList<Message> rows;QJsonObject look;QHash<QString,QImage> pictures;
        const double scale=ratio();const QSize area=(QSizeF(size())*scale).toSize();
        {
            QMutexLocker lock(&data.guard);
            if(seen==data.revision&&drawn==area&&(!paper.expiry||now<paper.expiry))return;
            seen=data.revision;rows=data.messages;look=data.prefs;pictures=data.images;
        }
        drawn=area;
        if(samples||(editing&&rows.isEmpty()))rows=examples();
        // The look is the one of the stream, the rest belongs to this window. Letters are as large as Windows is scaled.
        look["fontSize"]=qRound(qBound(40,cfg.value("fontSize").toInt(100),175)*scale);
        look["lifetime"]=editing||samples?0:qBound(0,cfg.value("lifetime").toInt(30),3600);
        look["maxMessages"]=qBound(0,cfg.value("maxMessages").toInt(8),100);
        if(!cfg.value("flow").toBool(true))look["flowMode"]="classic";
        auto next=paper.compose(rows,look,pictures,StudioTheme::library().find(look.value("theme").toString()),area.width(),area.height(),now);
        if(next.isNull()&&frame.isNull()&&!editing){present(false);return;}
        tick.setInterval(paper.step?qMax(33,paper.step):120);
        frame=next;present(true);
    }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);p.setCompositionMode(QPainter::CompositionMode_Source);p.fillRect(rect(),editing?QColor(10,16,24,130):QColor(0,0,0,0));
        p.setCompositionMode(QPainter::CompositionMode_SourceOver);
        p.setOpacity(qBound(20,cfg.value("opacity").toInt(90),100)/100.);
        if(!frame.isNull())p.drawImage(rect(),frame);
        if(!editing)return;
        p.setOpacity(1);p.setRenderHint(QPainter::Antialiasing);
        p.setPen(QPen(QColor("#4cecc8"),2,Qt::DashLine));p.setBrush(Qt::NoBrush);p.drawRoundedRect(QRectF(rect()).adjusted(2,2,-2,-2),8,8);
        p.setPen(Qt::NoPen);p.setBrush(QColor(10,16,24,225));p.drawRoundedRect(QRectF(8,8,width()-16,86),8,8);
        QFont f;f.setFamily("Segoe UI");f.setPixelSize(13);p.setFont(f);p.setPen(QColor("#eef4f8"));
        p.drawText(QRectF(18,12,width()-36,38),Qt::AlignLeft|Qt::AlignVCenter|Qt::TextWordWrap,QStringLiteral("Тяните за середину, чтобы передвинуть, за край — чтобы изменить размер"));
    }
    void resizeEvent(QResizeEvent *) override {done->move(18,54);if(editing)refresh();}
    int edges(const QPoint &p) const {
        int out=0;constexpr int e=12;
        if(p.x()<e)out|=1;if(p.y()<e)out|=2;if(p.x()>=width()-e)out|=4;if(p.y()>=height()-e)out|=8;
        return out?out:16;
    }
    void mousePressEvent(QMouseEvent *e) override {if(editing&&e->button()==Qt::LeftButton){grip=edges(e->position().toPoint());from=e->globalPosition().toPoint();was=geometry();}}
    void mouseReleaseEvent(QMouseEvent *) override {grip=0;}
    void mouseMoveEvent(QMouseEvent *e) override {
        if(!editing)return;
        if(!grip){
            const int at=edges(e->position().toPoint());
            setCursor(at==16?Qt::SizeAllCursor:at==3||at==12?Qt::SizeFDiagCursor:at==6||at==9?Qt::SizeBDiagCursor:at&5?Qt::SizeHorCursor:Qt::SizeVerCursor);return;
        }
        const auto by=e->globalPosition().toPoint()-from;auto g=was;
        if(grip==16)g.translate(by);
        if(grip&1)g.setLeft(qBound(was.right()-1919,was.left()+by.x(),was.right()-199));
        if(grip&2)g.setTop(qBound(was.bottom()-2159,was.top()+by.y(),was.bottom()-119));
        if(grip&4)g.setRight(qBound(was.left()+199,was.right()+by.x(),was.left()+1919));
        if(grip&8)g.setBottom(qBound(was.top()+119,was.bottom()+by.y(),was.top()+2159));
        setGeometry(g);
    }
    void keyPressEvent(QKeyEvent *e) override {if(editing&&(e->key()==Qt::Key_Return||e->key()==Qt::Key_Enter||e->key()==Qt::Key_Escape))edit(false);}
    void closeEvent(QCloseEvent *e) override {e->ignore();if(editing)edit(false);}      // Alt+F4 in the wrong moment
};
static QPointer<Screen> &screen(){static QPointer<Screen> one;return one;}
// "ctrl + alt + c" is good too. A letter alone would be taken away from every program, also while typing.
static QString shortcut(const QString &text){
    if(text.trimmed().isEmpty())return {};
    const auto out=QKeySequence::fromString(QString(text).remove(' '),QKeySequence::PortableText).toString(QKeySequence::PortableText);
    static const QRegularExpression good("^(?:(?:Ctrl|Alt|Shift|Meta)\\+.+|F\\d{1,2})$");
    return !out.contains(',')&&good.match(out).hasMatch()?out:QStringLiteral("?");
}
// Made only when somebody turns it on. False: the key belongs to another program.
static bool screenOn(const QJsonObject &cfg){
    auto &one=screen();
    if(!one){
        if(!cfg.value("on").toBool()){StudioEngine::keys().clear(Screen::key,Screen::key+1);return true;}
        one=new Screen;
        QObject::connect(qApp,&QCoreApplication::aboutToQuit,one,[]{delete screen().data();});
        QObject::connect(qApp,&QGuiApplication::screenRemoved,one,[](QScreen *){QTimer::singleShot(500,screen(),[]{if(screen()&&screen()->on()&&!screen()->editing)screen()->open();});});
    }
    one->setup(cfg);
    return StudioEngine::keys().bind(Screen::key,cfg.value("on").toBool()?shortcut(cfg.value("key").toString()):QString(),[]{if(screen())screen()->toggle();});
}
}
