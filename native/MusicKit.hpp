// Look and small widgets of the music page. The layout follows the KR4V3R Music web panel.
namespace StudioMusic {
static QString sheet(){
    return QStringLiteral(R"QSS(
QWidget#StudioMusicBody{background:#0d1116;}
QWidget#StudioMusicBody QWidget{color:#eef4f8;font-size:13px;}
QWidget#StudioMusicBody QLabel{background:transparent;border:0;}
QWidget#StudioMusicBody QFrame#MusicCard{background:#151b22;border:1px solid #2b343d;border-radius:14px;}
QWidget#StudioMusicBody QFrame#MusicCardStudio{background:qlineargradient(x1:0,y1:0,x2:1,y2:1,stop:0 #18312e,stop:1 #1a212a);border:1px solid #2c5550;border-radius:14px;}
QWidget#StudioMusicBody QLabel#MusicTitle{font-size:27px;font-weight:700;}
QWidget#StudioMusicBody QLabel#MusicArtist{font-size:17px;}
QWidget#StudioMusicBody QLabel#MusicHead{font-size:18px;font-weight:700;}
QWidget#StudioMusicBody QLabel#MusicAccent{color:#4cecc8;font-size:14px;font-weight:700;}
QWidget#StudioMusicBody QLabel#MusicMuted{color:#97a6b2;font-size:12px;}
QWidget#StudioMusicBody QLabel#MusicBadge{background:#4cecc8;color:#07211c;font-weight:700;border-radius:6px;padding:4px 9px;}
QWidget#StudioMusicBody QLabel#MusicBadge[quiet="true"]{background:#303a45;color:#c3ced6;}
QWidget#StudioMusicBody QLabel#MusicValue{font-size:15px;font-weight:600;}
QWidget#StudioMusicBody QPushButton{background:#303a45;color:#f1f6f9;border:1px solid #303a45;border-radius:9px;padding:9px 13px;font-weight:600;}
QWidget#StudioMusicBody QPushButton:hover{background:#3b4855;border-color:#4b5a68;}
QWidget#StudioMusicBody QPushButton:pressed{background:#27303a;}
QWidget#StudioMusicBody QPushButton:focus{border-color:#4cecc8;}
QWidget#StudioMusicBody QPushButton:disabled{background:#1d252d;border-color:#1d252d;color:#66737e;}
QWidget#StudioMusicBody QPushButton[look="main"]{background:#4cecc8;border-color:#4cecc8;color:#07211c;}
QWidget#StudioMusicBody QPushButton[look="main"]:hover{background:#80f5da;}
QWidget#StudioMusicBody QPushButton[look="main"]:disabled{background:#1f4b43;border-color:#1f4b43;color:#7fa79e;}
QWidget#StudioMusicBody QPushButton[look="pill"]{background:#4cecc8;border-color:#4cecc8;color:#07211c;border-radius:19px;padding:10px 20px;}
QWidget#StudioMusicBody QPushButton[look="pill"]:hover{background:#80f5da;}
QWidget#StudioMusicBody QPushButton[look="like"]{color:#ff9ecb;}
QWidget#StudioMusicBody QPushButton[look="like"][on="true"]{background:#56304a;border-color:#7e4168;}
QWidget#StudioMusicBody QPushButton[look="danger"]{background:transparent;border-color:transparent;color:#ff7f8a;}
QWidget#StudioMusicBody QPushButton[look="danger"]:hover{background:#3a2228;}
QWidget#StudioMusicBody QDialog#MusicBan,QWidget#StudioMusicBody QDialog#MusicHunter{background:#151b22;}
QWidget#StudioMusicBody QFrame#MusicHalt{background:#3a2228;border:1px solid #8f2f3a;border-radius:14px;}
QWidget#StudioMusicBody QPushButton[look="ban"]{background:#8f2f3a;border-color:#8f2f3a;color:#ffffff;}
QWidget#StudioMusicBody QPushButton[look="ban"]:hover{background:#ad3b48;}
QWidget#StudioMusicBody QPushButton[look="tab"]{padding:9px 2px;background:transparent;border-color:transparent;color:#a9b7c2;}
QWidget#StudioMusicBody QPushButton[look="tab"]:hover{background:#18232a;color:#ffffff;}
QWidget#StudioMusicBody QPushButton:checked{background:#1b423d;border-color:#1b423d;color:#4cecc8;}
QWidget#StudioMusicBody QPushButton[look="row"]{padding:0;border-radius:7px;font-size:14px;}
QWidget#StudioMusicBody QPushButton[look="heart"]{padding:0;border-radius:7px;font-size:15px;color:#ff9ecb;}
QWidget#StudioMusicBody QPushButton[look="heart"][on="true"]{background:#56304a;border-color:#7e4168;color:#ff6fb3;}
QWidget#StudioMusicBody QPushButton[look="left"]{text-align:left;}
QWidget#StudioMusicBody QPushButton[look="leftMain"]{text-align:left;background:#4cecc8;border-color:#4cecc8;color:#07211c;}
QWidget#StudioMusicBody QPushButton[look="leftMain"]:hover{background:#80f5da;}
QWidget#StudioMusicBody QLineEdit,QWidget#StudioMusicBody QComboBox,QWidget#StudioMusicBody QSpinBox,QWidget#StudioMusicBody QPlainTextEdit{background:#0b0f14;color:#eef4f8;border:1px solid #36414b;border-radius:8px;padding:8px 10px;selection-background-color:#1f6f61;}
QWidget#StudioMusicBody QLineEdit:focus,QWidget#StudioMusicBody QComboBox:hover,QWidget#StudioMusicBody QSpinBox:focus,QWidget#StudioMusicBody QPlainTextEdit:focus{border-color:#4cecc8;}
QWidget#StudioMusicBody QLineEdit:read-only{color:#97a6b2;}
QWidget#StudioMusicBody QComboBox::drop-down{background:transparent;border:0;width:24px;}
QWidget#StudioMusicBody QComboBox QAbstractItemView{background:#151b22;border:1px solid #36414b;selection-background-color:#1b423d;}
QWidget#StudioMusicBody QListWidget{background:transparent;border:0;outline:0;}
QWidget#StudioMusicBody QListWidget::item{border-radius:9px;margin:1px 0;padding:0 4px;}
QWidget#StudioMusicBody QListWidget::item:hover{background:#1b242d;}
QWidget#StudioMusicBody QListWidget::item:selected{background:#1b3b39;color:#eef4f8;}
QWidget#StudioMusicBody QCheckBox{color:#c3ced6;spacing:9px;}
QWidget#StudioMusicBody QCheckBox::indicator{width:14px;height:14px;border:1px solid #5b6975;border-radius:4px;background:#26303a;image:none;}
QWidget#StudioMusicBody QCheckBox::indicator:hover{border-color:#4cecc8;}
QWidget#StudioMusicBody QCheckBox::indicator:checked{border-color:#4cecc8;background:qradialgradient(cx:0.5,cy:0.5,radius:0.5,fx:0.5,fy:0.5,stop:0 #07211c,stop:0.42 #07211c,stop:0.5 #4cecc8,stop:1 #4cecc8);}
QWidget#StudioMusicBody QCheckBox::indicator:disabled{border-color:#36414b;}
QWidget#StudioMusicBody QSlider::groove:horizontal{height:6px;background:#37424d;border-radius:3px;}
QWidget#StudioMusicBody QSlider::sub-page:horizontal{background:#4cecc8;border-radius:3px;}
QWidget#StudioMusicBody QSlider::handle:horizontal{background:#4cecc8;width:14px;height:14px;margin:-4px 0;border-radius:7px;}
QWidget#StudioMusicBody QSlider[tone="1"]::sub-page:horizontal,QWidget#StudioMusicBody QSlider[tone="1"]::handle:horizontal{background:#5aa9ff;}
QWidget#StudioMusicBody QSlider[tone="2"]::sub-page:horizontal,QWidget#StudioMusicBody QSlider[tone="2"]::handle:horizontal{background:#bd97f7;}
QWidget#StudioMusicBody QSlider::sub-page:horizontal:disabled,QWidget#StudioMusicBody QSlider::handle:horizontal:disabled{background:#4a5763;}
)QSS");
}
// Reports the visible width. The page itself never gets narrower than its columns, so it cannot tell when to fold them.
struct Scroll:QScrollArea {
    using QScrollArea::QScrollArea;
    std::function<void(int)> sized;
    void resizeEvent(QResizeEvent *event) override {if(sized)sized(viewport()->width());QScrollArea::resizeEvent(event);}
};
// Buttons go to the next line when the dock is narrow.
struct Flow:QLayout {
    QList<QLayoutItem *> items;
    Flow(){setContentsMargins(0,0,0,0);setSpacing(8);}
    ~Flow() override {qDeleteAll(items);}
    void addItem(QLayoutItem *item) override {items.append(item);}
    int count() const override {return int(items.size());}
    QLayoutItem *itemAt(int i) const override {return items.value(i);}
    QLayoutItem *takeAt(int i) override {return i>=0&&i<items.size()?items.takeAt(i):nullptr;}
    Qt::Orientations expandingDirections() const override {return {};}
    bool hasHeightForWidth() const override {return true;}
    int heightForWidth(int width) const override {return place(QRect(0,0,width,0),false);}
    QSize minimumSize() const override {QSize size;for(auto *item:items)if(!item->isEmpty())size=size.expandedTo(item->minimumSize());return size;}
    QSize sizeHint() const override {QSize size;for(auto *item:items)if(!item->isEmpty()){const auto h=item->sizeHint();size=QSize(size.width()+h.width()+spacing(),qMax(size.height(),h.height()));}return size;}
    void setGeometry(const QRect &rect) override {QLayout::setGeometry(rect);place(rect,true);}
    int place(const QRect &rect,bool move) const {
        int y=rect.y();
        for(int i=0;i<items.size();){
            // One line first, then its items centred on the tallest one.
            int width=0,tall=0,end=i;
            for(;end<items.size();++end){
                if(items.at(end)->isEmpty())continue;
                const auto size=items.at(end)->sizeHint();
                if(width&&width+size.width()>rect.width())break;
                width+=size.width()+spacing();tall=qMax(tall,size.height());
            }
            for(int x=rect.x();i<end;++i){
                if(items.at(i)->isEmpty())continue;
                const auto size=items.at(i)->sizeHint();
                if(move)items.at(i)->setGeometry({QPoint(x,y+(tall-size.height())/2),size});
                x+=size.width()+spacing();
            }
            if(tall)y+=tall+spacing();
        }
        return qMax(0,y-rect.y()-spacing());
    }
};
// One line that ends with "…" instead of stretching the page.
struct Line:QLabel {
    explicit Line(const QString &text,QWidget *parent):QLabel(text,parent){setTextFormat(Qt::PlainText);setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);setMinimumWidth(40);}
    void paintEvent(QPaintEvent *) override {
        QPainter ink(this);ink.setPen(palette().color(QPalette::WindowText));
        const auto shown=fontMetrics().elidedText(text(),Qt::ElideRight,width());
        ink.drawText(rect(),int(alignment()|Qt::AlignVCenter),shown);
        setToolTip(shown==text()?QString():text());
    }
};
static QLabel *label(const QString &text,const char *name,QWidget *parent,bool wrap=false){
    auto *item=new QLabel(text,parent);item->setObjectName(QLatin1String(name));item->setTextFormat(Qt::PlainText);item->setWordWrap(wrap);return item;
}
static void look(QWidget *widget,const char *name,const QVariant &value){
    if(widget->property(name)==value)return;
    widget->setProperty(name,value);widget->style()->unpolish(widget);widget->style()->polish(widget);
}
static QPushButton *button(const QString &text,const char *kind,QWidget *parent){
    auto *item=new QPushButton(text,parent);item->setProperty("look",QLatin1String(kind));item->setCursor(Qt::PointingHandCursor);return item;
}
static QVBoxLayout *card(QBoxLayout *into,QWidget *parent,const char *name="MusicCard"){
    auto *frame=new QFrame(parent);frame->setObjectName(QLatin1String(name));
    auto *stack=new QVBoxLayout(frame);StudioLook::density(stack,14,10);
    into->addWidget(frame);return stack;
}
// "Artist — Song" as sent by the server.
static QPair<QString,QString> split(const QString &full){
    const auto at=full.indexOf(QStringLiteral(" — "));
    return at<0?QPair<QString,QString>{QString(),full}:QPair<QString,QString>{full.left(at),full.mid(at+3)};
}
struct Key {QString text,tip;std::function<void()> run;const char *look="row";bool on=false;};
struct Row {QString id,type,title,note;bool active=false,liked=false;};
static void grow(QListWidget *list,int most){list->setFixedHeight(qBound(46,list->count()*50+6,most));}
// Fills a list with rows. Rows that did not change stay as they are: a click is never lost to a refresh.
static void fill(QListWidget *list,const QList<Row> &rows,int most,const QString &empty,const std::function<QList<Key>(const Row &)> &keys){
    QString mark=empty;
    for(const auto &row:rows)mark+=QStringList{QString(),row.id,row.type,row.title,row.note,row.active?"1":"0",row.liked?"1":"0"}.join(QChar(1));
    if(list->property("mark").toString()==mark)return;
    list->setProperty("mark",mark);
    const auto chosen=list->currentItem()?list->currentItem()->data(Qt::UserRole).toString():QString();
    const int offset=list->verticalScrollBar()->value();
    list->clear();
    int number=0;
    for(const auto &row:rows){
        auto *item=new QListWidgetItem(list);
        item->setData(Qt::UserRole,row.id);item->setData(Qt::UserRole+1,row.type);item->setData(Qt::UserRole+2,row.title);
        item->setData(Qt::AccessibleTextRole,row.title);item->setSizeHint(QSize(0,48));
        auto *box=new QWidget(list);auto *line=new QHBoxLayout(box);line->setContentsMargins(8,4,6,4);line->setSpacing(6);
        auto *index=label(row.active?QStringLiteral("▶"):QString::number(++number),row.active?"MusicAccent":"MusicMuted",box);index->setMinimumWidth(20);line->addWidget(index);
        auto *words=new QVBoxLayout;words->setSpacing(0);line->addLayout(words,1);
        auto *title=new Line(row.title,box);StudioLook::style(title,"font-weight:600;");words->addWidget(title);
        if(!row.note.isEmpty()){auto *note=new Line(row.note,box);note->setObjectName("MusicMuted");words->addWidget(note);}
        for(const auto &key:keys(row)){
            const bool word=key.text.size()>3;
            auto *btn=button(key.text,word?"danger":key.look,box);btn->setProperty("on",key.on);if(!word)btn->setFixedSize(32,30);btn->setToolTip(key.tip);btn->setAccessibleName(key.tip);line->addWidget(btn);
            // The answer of the server may rebuild this very row: run after the click is over.
            QObject::connect(btn,&QPushButton::clicked,list,[list,run=key.run](){QTimer::singleShot(0,list,run);});
        }
        box->setFixedWidth(list->viewport()->width());list->setItemWidget(item,box);
        if(!chosen.isEmpty()&&row.id==chosen)list->setCurrentItem(item);
    }
    if(rows.isEmpty()){
        auto *item=new QListWidgetItem(list);item->setFlags(Qt::NoItemFlags);item->setSizeHint(QSize(0,38));
        list->setItemWidget(item,label(empty,"MusicMuted",list));
    }
    grow(list,most);
    list->verticalScrollBar()->setValue(offset);
}
// The rows follow the width of the list at once, also after the page moved to its own window.
struct List:QListWidget {
    using QListWidget::QListWidget;
    void resizeEvent(QResizeEvent *event) override {
        QListWidget::resizeEvent(event);doItemsLayout();
        for(int i=0;i<count();++i)if(auto *row=itemWidget(item(i)))row->setFixedWidth(viewport()->width());
    }
};
// "Ban" as in the web panel: the song, its artist or the viewer. An empty viewer hides the last choice.
static void askBan(QWidget *parent,const QString &title,const QString &viewer,const std::function<void(QString)> &ban){
    auto *box=new QDialog(parent);box->setObjectName("MusicBan");box->setAttribute(Qt::WA_DeleteOnClose);box->setAttribute(Qt::WA_StyledBackground);
    box->setWindowTitle(QStringLiteral("Забанить"));box->setMinimumWidth(360);
    auto *stack=new QVBoxLayout(box);stack->setContentsMargins(18,16,18,18);stack->setSpacing(10);
    stack->addWidget(label(QStringLiteral("Забанить"),"MusicHead",box));stack->addWidget(label(title,"MusicMuted",box,true));
    static const QRegularExpression several(QStringLiteral("\\s*(?:,|&|;|\\bfeat\\.?|\\bft\\.?)\\s*"),QRegularExpression::CaseInsensitiveOption);
    const auto artist=split(title).first.split(several).first().trimmed();
    auto choice=[&](const QString &text,const char *kind,const QString &type){
        // "&" would be taken for a keyboard shortcut.
        auto *key=button(QString(text).replace("&","&&"),kind,box);stack->addWidget(key);
        QObject::connect(key,&QPushButton::clicked,box,[box,ban,type](){box->close();if(!type.isEmpty())ban(type);});
    };
    choice(QStringLiteral("🚫  Этот трек"),"ban","tracks");
    if(!artist.isEmpty())choice(QStringLiteral("🚫  Исполнителя «%1»").arg(artist.left(60)),"ban","artists");
    if(!viewer.isEmpty())choice(QStringLiteral("🚫  Зрителя «%1» — не сможет заказывать").arg(viewer),"ban","users");
    choice(QStringLiteral("Отмена"),"plain",{});
    box->open();
}
static QListWidget *list(QWidget *parent){
    QListWidget *item=new List(parent);item->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);item->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    item->setFrameShape(QFrame::NoFrame);item->setResizeMode(QListView::Adjust);item->setFixedHeight(46);return item;
}
static QPixmap cover(const QImage &image,int side){
    QPixmap out(side,side);out.fill(Qt::transparent);
    QPainter ink(&out);ink.setRenderHints(QPainter::Antialiasing|QPainter::SmoothPixmapTransform);
    QPainterPath shape;shape.addRoundedRect(0.5,0.5,side-1,side-1,14,14);ink.setClipPath(shape);
    if(image.isNull()){
        QRadialGradient glow(side*0.6,side*0.15,side);glow.setColorAt(0,QColor("#23464a"));glow.setColorAt(1,QColor("#141f20"));
        ink.fillRect(out.rect(),glow);ink.setPen(QColor("#4cecc8"));
        QFont font;font.setPixelSize(side/3);ink.setFont(font);ink.drawText(out.rect(),Qt::AlignCenter,QStringLiteral("♫"));
    }else{
        const auto big=image.scaled(side,side,Qt::KeepAspectRatioByExpanding,Qt::SmoothTransformation);
        ink.drawImage((side-big.width())/2,(side-big.height())/2,big);
    }
    ink.setClipping(false);ink.setPen(QColor("#2f5350"));ink.drawPath(shape);
    return out;
}
}
