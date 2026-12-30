// A button of the deck: a click runs it, a drag moves it to the place of another button.
class StudioDeckTile final:public QPushButton {
    static QString kind(){return QStringLiteral("application/x-kr4v3r-deck");}
    QString id;
    QPoint pressed;
    bool armed=false;
    void light(bool on){if(property("drop").toBool()==on)return;setProperty("drop",on);style()->unpolish(this);style()->polish(this);}
    static QString carried(const QMimeData *data){return data->hasFormat(kind())?QString::fromUtf8(data->data(kind())):QString();}
public:
    std::function<void(QString)> dropped;
    StudioDeckTile(const QString &text,const QString &key,QWidget *parent):QPushButton(text,parent),id(key){setAcceptDrops(!id.isEmpty());}
protected:
    void mousePressEvent(QMouseEvent *e) override {
        armed=e->button()==Qt::LeftButton&&!id.isEmpty();pressed=e->position().toPoint();
        QPushButton::mousePressEvent(e);
    }
    void mouseMoveEvent(QMouseEvent *e) override {
        if(!armed||!(e->buttons()&Qt::LeftButton)||(e->position().toPoint()-pressed).manhattanLength()<QApplication::startDragDistance()){QPushButton::mouseMoveEvent(e);return;}
        armed=false;setDown(false);
        // The page may be drawn again before the button is dropped, so the drag belongs to the window.
        auto *drag=new QDrag(window());
        auto *data=new QMimeData;data->setData(kind(),id.toUtf8());
        drag->setMimeData(data);drag->setPixmap(grab());drag->setHotSpot(pressed);
        drag->exec(Qt::MoveAction);
    }
    void dragEnterEvent(QDragEnterEvent *e) override {
        const auto other=carried(e->mimeData());
        if(other.isEmpty()||other==id)return;
        e->setDropAction(Qt::MoveAction);e->accept();light(true);
    }
    void dragMoveEvent(QDragMoveEvent *e) override {
        if(carried(e->mimeData()).isEmpty())return;
        e->setDropAction(Qt::MoveAction);e->accept();
        for(auto *w=parentWidget();w;w=w->parentWidget())if(auto *area=qobject_cast<QScrollArea *>(w)){
            const auto at=mapTo(area->widget(),e->position().toPoint());area->ensureVisible(at.x(),at.y(),0,60);break;
        }
    }
    void dragLeaveEvent(QDragLeaveEvent *) override {light(false);}
    void dropEvent(QDropEvent *e) override {
        light(false);
        const auto other=carried(e->mimeData());
        if(other.isEmpty()||other==id||!dropped)return;
        e->setDropAction(Qt::MoveAction);e->accept();
        // The page is rebuilt by the move: leave the drag first.
        QTimer::singleShot(0,this,[this,other](){if(dropped)dropped(other);});
    }
};
