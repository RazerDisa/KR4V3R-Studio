// "My theme": the editor of chat looks, files to share and the task for ChatGPT.
namespace StudioTheme {
inline QJsonArray starters(){
    static const auto list=QJsonDocument::fromJson(qUncompress(starterData,int(sizeof(starterData)))).array();return list;
}
inline QString instruction(){return QString::fromUtf8(qUncompress(guideData,int(sizeof(guideData))));}
inline QString sheet(){
    auto base=StudioGuard::sheet();base.replace("QDialog#StudioLoad","QDialog#StudioThemes");
    return base+QStringLiteral(R"QSS(
QDialog#StudioThemes QPushButton[look="main"]{background:#4cecc8;border-color:#4cecc8;color:#07211c;}
QDialog#StudioThemes QPushButton[look="main"]:hover{background:#80f5da;}
QDialog#StudioThemes QPushButton[look="danger"]{background:transparent;border-color:transparent;color:#ff7f8a;}
QDialog#StudioThemes QPushButton:disabled{background:#1d252d;border-color:#1d252d;color:#66737e;}
QDialog#StudioThemes QLineEdit,QDialog#StudioThemes QComboBox{background:#0b0f14;color:#eef4f8;border:1px solid #36414b;border-radius:8px;padding:8px 10px;selection-background-color:#1f6f61;}
QDialog#StudioThemes QLineEdit:focus,QDialog#StudioThemes QComboBox:hover{border-color:#4cecc8;}
QDialog#StudioThemes QComboBox::drop-down{background:transparent;border:0;width:24px;}
QDialog#StudioThemes QComboBox QAbstractItemView{background:#151b22;color:#eef4f8;border:1px solid #36414b;selection-background-color:#1b423d;}
QDialog#StudioThemes QTabWidget::pane{border:0;}
QDialog#StudioThemes QListWidget{background:#0b0f14;border:1px solid #36414b;border-radius:9px;outline:0;padding:4px;}
QDialog#StudioThemes QListWidget::item{border-radius:7px;padding:6px 8px;}
QDialog#StudioThemes QListWidget::item:selected{background:#1b423d;color:#eef4f8;}
QDialog#StudioThemes QSlider::groove:horizontal{height:6px;background:#37424d;border-radius:3px;}
QDialog#StudioThemes QSlider::sub-page:horizontal{background:#4cecc8;border-radius:3px;}
QDialog#StudioThemes QSlider::handle:horizontal{background:#4cecc8;width:14px;height:14px;margin:-4px 0;border-radius:7px;}
)QSS");
}
// The same drawing as on the scene. An element of the theme can be moved with the mouse.
struct Preview:QWidget {
    StudioChat::Paper paper;
    Theme theme;
    QList<StudioChat::Message> rows;
    int ground=0;
    double em=16;
    QPointF last;bool moving=false;
    std::function<void(double,double)> moved;
    explicit Preview(QWidget *parent):QWidget(parent){
        setMinimumSize(270,200);
        const char *who[][3]={{"live_viewer","Можно длинное сообщение? Хочу проверить, как рамка переносит строки, когда текста становится действительно много","Зритель|#c8d6e6"},
            {"Модератор","Не спамим, ребята 🙂","Модератор|#2ee59d"},{"Анна","Всем привет!","Подписчик|#8c7bff"},{"VIP_гость","Какая это игра и сколько уже идёт стрим?","VIP|#e05dff"},{"Стример","Спасибо за фоллоу ❤","Стример|#ff4d6d"}};
        for(const auto &r:who){StudioChat::Message m;m.id=QString::number(rows.size());m.login=m.name=QString::fromUtf8(r[0]);m.text=QString::fromUtf8(r[1]);m.role=QString::fromUtf8(r[2]);m.at=QDateTime::currentMSecsSinceEpoch();rows<<m;}
    }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);const QRectF box=rect();
        if(ground==0){QLinearGradient g(box.topLeft(),box.bottomRight());g.setColorAt(0,"#31506e");g.setColorAt(.45,"#5d7f62");g.setColorAt(.75,"#a88a55");g.setColorAt(1,"#3b2f4d");p.fillRect(box,g);}
        else p.fillRect(box,ground==1?QColor("#0c0e14"):ground==2?QColor("#f1f3f7"):QColor("#00b140"));
        if(!theme)return;
        const auto ratio=devicePixelRatioF();
        QJsonObject cfg{{"theme",theme->id},{"lifetime",0},{"showTime",true},{"fontSize",qRound(em/16*100*ratio)}};
        auto pic=paper.compose(rows,cfg,{},theme,qRound(width()*ratio),qRound(height()*ratio),QDateTime::currentMSecsSinceEpoch());
        pic.setDevicePixelRatio(ratio);p.drawImage(0,0,pic);
    }
    void mousePressEvent(QMouseEvent *e) override {last=e->position();moving=e->button()==Qt::LeftButton;}
    void mouseReleaseEvent(QMouseEvent *) override {moving=false;}
    void mouseMoveEvent(QMouseEvent *e) override {
        if(!moving||!moved)return;
        const auto to=e->position()-last;last=e->position();moved(to.x()/em,to.y()/em);
    }
};
struct Swatch:QPushButton {
    QColor color;
    using QPushButton::QPushButton;
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);const auto box=QRectF(rect()).adjusted(1,1,-1,-1);
        QPainterPath shape;shape.addRoundedRect(box,8,8);p.setClipPath(shape);
        for(int y=0;y<height();y+=7)for(int x=0;x<width();x+=7)p.fillRect(x,y,7,7,(x/7+y/7)%2?QColor("#8b929b"):QColor("#c9ced4"));
        if(color.isValid())p.fillRect(rect(),color);
        else{p.setPen(QPen(QColor("#d4455a"),2));p.drawLine(box.bottomLeft(),box.topRight());}
        p.setClipping(false);p.setPen(QPen(hasFocus()?QColor("#4cecc8"):QColor("#5b6975"),1.4));p.drawPath(shape);
    }
};
// A slider does not catch the wheel while the page is scrolled.
struct Slide:QSlider {using QSlider::QSlider;void wheelEvent(QWheelEvent *e) override {e->ignore();}};
struct Pick:QComboBox {using QComboBox::QComboBox;void wheelEvent(QWheelEvent *e) override {e->ignore();}};
struct Editor:QDialog {
    QJsonObject json,stored;            // on screen and on disk
    QString id;
    QStringList notes;
    QStringList undo;
    bool filling=false;
    std::function<void(QString)> use;   // turns the theme on in the chat
    std::function<QString()> inUse;
    std::function<void()> listed;       // the list of themes has changed
    Pick *themes=nullptr;
    QTabWidget *tabs=nullptr;
    Preview *view=nullptr;
    QListWidget *parts=nullptr;
    QWidget *partBox=nullptr;
    QLabel *said=nullptr;
    QLineEdit *title=nullptr;
    QLineEdit *wish=nullptr;
    QPushButton *keep=nullptr,*apply=nullptr,*drop=nullptr,*back=nullptr;
    QList<std::function<void()>> whole,showPart;
    int edition=0;
    static QPushButton *key(const QString &text,const char *look,QWidget *parent){auto *b=new QPushButton(text,parent);b->setProperty("look",QLatin1String(look));b->setCursor(Qt::PointingHandCursor);b->setAutoDefault(false);return b;}
    static QLabel *label(const QString &text,const char *name,QWidget *parent){auto *l=new QLabel(text,parent);l->setObjectName(name);l->setTextFormat(Qt::PlainText);l->setWordWrap(true);return l;}
    QJsonValue get(const QString &part,const QString &name) const {
        if(part=="decor"){const int row=parts?parts->currentRow():-1;return json.value("decor").toArray().at(qMax(0,row)).toObject().value(name);}
        return json.value(part).toObject().value(name);
    }
    void put(const QString &part,const QString &name,const QJsonValue &value){
        if(filling||get(part,name)==value)return;
        remember(part+"."+name+(part=="decor"?QString::number(parts->currentRow()):QString()));
        if(part=="decor"){
            auto all=json.value("decor").toArray();const int row=parts->currentRow();if(row<0||row>=all.size())return;
            auto one=all.at(row).toObject();one[name]=value;all[row]=one;json["decor"]=all;
        }else{auto obj=json.value(part).toObject();obj[name]=value;json[part]=obj;}
        redraw();
    }
    // Moving one slider is one step back.
    QString touched;QElapsedTimer pause;
    void remember(const QString &what){
        if(what!=touched||!pause.isValid()||pause.elapsed()>1200){undo<<QString::fromUtf8(QJsonDocument(json).toJson(QJsonDocument::Compact));qsizetype all=0;for(const auto &u:undo)all+=u.size();while(undo.size()>1&&(undo.size()>60||all>40*1024*1024)){all-=undo.first().size();undo.removeFirst();}}
        touched=what;pause.restart();
    }
    bool dirty() const {return json!=stored;}
    void redraw(){
        view->theme=build(json);view->theme->id=id.isEmpty()?"my-00000000":id;view->theme->edition=++edition;view->update();
        keep->setEnabled(dirty()||id.isEmpty());back->setEnabled(!undo.isEmpty());
        keep->setText(id.isEmpty()||dirty()?QStringLiteral("Сохранить"):QStringLiteral("Сохранено"));
    }
    void say(const QString &text){said->setText(text);said->setVisible(!text.isEmpty());}
    void fill(){
        filling=true;title->setText(json.value("title").toString());
        for(const auto &f:whole)f();
        fillParts(parts->currentRow());filling=false;redraw();
        drop->setEnabled(!id.isEmpty());
    }
    static QString partName(const QJsonObject &one){
        static const QHash<QString,QString> names{{"star",QStringLiteral("Звезда")},{"sparkle",QStringLiteral("Блик")},{"heart",QStringLiteral("Сердце")},{"flower",QStringLiteral("Цветок")},{"circle",QStringLiteral("Круг")},{"square",QStringLiteral("Прямоугольник")},{"triangle",QStringLiteral("Треугольник")},{"path",QStringLiteral("Рисунок")},{"text",QStringLiteral("Символ")},{"image",QStringLiteral("Картинка")}};
        const auto type=one.value("type").toString();
        return names.value(type,type)+(type=="text"?"  "+one.value("text").toString():QString());
    }
    void fillParts(int row){
        const bool was=filling;filling=true;
        const auto all=json.value("decor").toArray();parts->clear();
        for(const auto entry:all)parts->addItem(partName(entry.toObject()));
        parts->setCurrentRow(all.isEmpty()?-1:qBound(0,row,int(all.size())-1));
        filling=was;fillPart();
    }
    void fillPart(){
        const bool was=filling;filling=true;partBox->setVisible(parts->currentRow()>=0);
        if(parts->currentRow()>=0)for(const auto &f:showPart)f();
        filling=was;
    }
    QList<std::function<void()>> &into(const QString &part){return part=="decor"?showPart:whole;}
    void color(QFormLayout *form,const QString &text,const QString &part,const QString &name,bool empty,int index=-1){
        auto *line=new QWidget(form->parentWidget());auto *row=new QHBoxLayout(line);row->setContentsMargins(0,0,0,0);
        auto *box=new Swatch(line);box->setFixedSize(74,32);box->setCursor(Qt::PointingHandCursor);box->setAccessibleName(text);box->setAutoDefault(false);
        box->setObjectName("Theme_"+part+"_"+name+(index>0?QString::number(index):QString()));
        row->addWidget(box);auto *off=key(QStringLiteral("Убрать"),"quiet",line);row->addWidget(off);row->addStretch();off->setVisible(empty);
        form->addRow(text,line);
        const auto set=[=](const QColor &c){
            const QJsonValue v=c.isValid()?QJsonValue(hex(c)):QJsonValue();
            if(index<0){put(part,name,v);return;}
            auto list=get(part,name).toArray();
            if(c.isValid()){while(list.size()<=index)list.append(v);list[index]=v;}
            else while(list.size()>index)list.removeLast();
            put(part,name,list);
        };
        const auto read_=[=]{const auto v=get(part,name);box->color=paint((index<0?v:v.toArray().at(index)).toString());off->setEnabled(box->color.isValid());box->update();};
        into(part)<<read_;
        QObject::connect(box,&QPushButton::clicked,this,[=]{
            const auto old=box->color;
            QColorDialog ask(old.isValid()?old:QColor("#ffffff"),this);ask.setOption(QColorDialog::ShowAlphaChannel);ask.setOption(QColorDialog::DontUseNativeDialog);ask.setWindowTitle(text);
            QObject::connect(&ask,&QColorDialog::currentColorChanged,this,[=](const QColor &c){set(c);read_();});
            if(ask.exec()==QDialog::Accepted)set(ask.selectedColor());else set(old);
            read_();
        });
        QObject::connect(off,&QPushButton::clicked,this,[=]{set({});read_();});
    }
    // The value is shown in percent of the letter height, it is easier to understand than em.
    void slide(QFormLayout *form,const QString &text,const QString &part,const QString &name,double low,double high,double step,const QString &unit=QString(),int index=-1){
        auto *line=new QWidget(form->parentWidget());auto *row=new QHBoxLayout(line);row->setContentsMargins(0,0,0,0);
        auto *bar=new Slide(Qt::Horizontal,line);bar->setRange(qRound(low/step),qRound(high/step));bar->setAccessibleName(text);bar->setObjectName("Theme_"+part+"_"+name+(index>=0?QString::number(index):QString()));bar->setMinimumWidth(90);
        auto *value=new QLabel(line);value->setMinimumWidth(48);value->setAlignment(Qt::AlignRight|Qt::AlignVCenter);
        row->addWidget(bar,1);row->addWidget(value);form->addRow(text,line);
        const auto print=[=](double v){value->setText(unit.isEmpty()?QString::number(qRound(v*100))+"%":QString::number(v)+unit);};
        QObject::connect(bar,&QSlider::valueChanged,this,[=](int v){
            const double out=std::round(v*step*1000)/1000;print(out);if(filling)return;
            if(index<0){put(part,name,out);return;}
            // 100: all four corners at once, 101 and 102: the sides of the padding
            auto list=get(part,name).toArray();if(list.size()!=4)return;
            for(int i=0;i<4;++i)if(index==100||(index==101&&i%2==0)||(index==102&&i%2==1)||index==i)list[i]=out;
            put(part,name,list);
        });
        into(part)<<[=]{const auto v=get(part,name);const double d=(index<0?v:v.toArray().at(index==100||index==101?0:index==102?1:index)).toDouble();bar->setValue(qRound(d/step));print(d);};
    }
    void choice(QFormLayout *form,const QString &text,const QString &part,const QString &name,const QList<QPair<QString,QString>> &all){
        auto *box=new Pick(form->parentWidget());box->setObjectName("Theme_"+part+"_"+name);for(const auto &one:all)box->addItem(one.second,one.first);
        box->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);box->setMinimumContentsLength(10);box->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);form->addRow(text,box);
        QObject::connect(box,&QComboBox::currentIndexChanged,this,[=](int){if(box->currentIndex()>=0)put(part,name,box->currentData().toString());});
        into(part)<<[=]{
            const auto v=get(part,name).toString();int at=box->findData(v);
            if(at<0&&name=="font"){box->addItem(v,v);at=box->count()-1;}
            box->setCurrentIndex(at);
        };
    }
    void flag(QFormLayout *form,const QString &text,const QString &part,const QString &name){
        auto *box=new QCheckBox(text,form->parentWidget());box->setObjectName("Theme_"+part+"_"+name);form->addRow(QString(),box);
        QObject::connect(box,&QCheckBox::toggled,this,[=](bool on){put(part,name,on);});into(part)<<[=]{box->setChecked(get(part,name).toBool());};
    }
    QLineEdit *line(QFormLayout *form,const QString &text,const QString &part,const QString &name,int most){
        auto *box=new QLineEdit(form->parentWidget());box->setObjectName("Theme_"+part+"_"+name);box->setMaxLength(most);form->addRow(text,box);
        QObject::connect(box,&QLineEdit::textEdited,this,[=](const QString &v){put(part,name,v);if(part=="decor"&&parts->currentItem())parts->currentItem()->setText(partName(json.value("decor").toArray().at(parts->currentRow()).toObject()));});
        into(part)<<[=]{const auto v=get(part,name).toString();if(box->text()!=v)box->setText(v);};
        return box;
    }
    QVBoxLayout *page(const QString &text){
        auto *scroll=new QScrollArea(tabs);scroll->setWidgetResizable(true);scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        auto *body=new QWidget(scroll);body->setObjectName("LoadList");auto *stack=new QVBoxLayout(body);stack->setContentsMargins(0,0,8,0);stack->setSpacing(12);scroll->setWidget(body);tabs->addTab(scroll,text);return stack;
    }
    QFormLayout *card(QVBoxLayout *into_,const QString &head,const QString &hint=QString()){
        auto *box=new QFrame(into_->parentWidget());box->setObjectName("LoadCard");auto *stack=new QVBoxLayout(box);stack->setContentsMargins(16,14,16,14);stack->setSpacing(10);
        stack->addWidget(label(head,"LoadHead",box));if(!hint.isEmpty())stack->addWidget(label(hint,"LoadMuted",box));
        auto *holder=new QWidget(box);auto *form=new QFormLayout(holder);form->setContentsMargins(0,0,0,0);form->setHorizontalSpacing(16);form->setVerticalSpacing(8);
        form->setFieldGrowthPolicy(QFormLayout::ExpandingFieldsGrow);form->setRowWrapPolicy(QFormLayout::WrapLongRows);form->setLabelAlignment(Qt::AlignLeft|Qt::AlignVCenter);
        stack->addWidget(holder);into_->addWidget(box);return form;
    }
    static QList<QPair<QString,QString>> fonts(){
        QList<QPair<QString,QString>> out;for(const char *f:{"Segoe UI","Arial","Verdana","Trebuchet MS","Georgia","Times New Roman","Consolas","Courier New","Comic Sans MS","Impact","Franklin Gothic Medium"})out<<qMakePair(QString(f),QString(f));return out;
    }
    // Words stand in the middle of the line of their field.
    void align(){
        for(auto *form:tabs->findChildren<QFormLayout *>())for(int i=0;i<form->rowCount();++i){
            auto *name=form->itemAt(i,QFormLayout::LabelRole),*field=form->itemAt(i,QFormLayout::FieldRole);
            if(!name||!field||!name->widget()||!field->widget())continue;
            auto *text=static_cast<QLabel *>(name->widget());text->setAlignment(Qt::AlignLeft|Qt::AlignVCenter);text->setMinimumHeight(field->widget()->sizeHint().height());
        }
    }
    void fillThemes(){
        const bool was=filling;filling=true;themes->clear();
        const auto all=library().names();for(auto it=all.begin();it!=all.end();++it)themes->addItem(it.value(),it.key());
        if(id.isEmpty())themes->insertItem(0,QStringLiteral("Новая, не сохранена"),QString());
        themes->setCurrentIndex(themes->findData(id));filling=was;
    }
    bool leave(){
        if(!dirty())return true;
        QMessageBox ask(QMessageBox::Question,QStringLiteral("Своя тема"),QStringLiteral("Сохранить изменения в теме?"),QMessageBox::Save|QMessageBox::Discard|QMessageBox::Cancel,this);
        ask.setTextFormat(Qt::PlainText);ask.button(QMessageBox::Save)->setText(QStringLiteral("Сохранить"));ask.button(QMessageBox::Discard)->setText(QStringLiteral("Не сохранять"));ask.button(QMessageBox::Cancel)->setText(QStringLiteral("Отмена"));
        const int a=ask.exec();return a==QMessageBox::Save?save():a==QMessageBox::Discard;
    }
    bool save(){
        QString error;const auto done=library().save(json,id,error);
        if(done.isEmpty()){say(error);return false;}
        id=done;json=stored=library().find(id)->json;touched.clear();fillThemes();redraw();drop->setEnabled(true);
        // The chat on the scenes is drawn again at once.
        if(use&&inUse&&inUse()==id)use(id);else if(listed)listed();
        return true;
    }
    void load(const QString &which){
        const auto t=library().find(which);if(!t)return;
        id=which;json=stored=t->json;undo.clear();touched.clear();fillThemes();fill();
    }
    // Something new on screen: a template, a file or an answer of a bot. It is stored only by the button.
    void start(const QJsonObject &what,const QString &text){
        json=what;stored={};id.clear();undo.clear();touched.clear();fillThemes();fill();say(text);
    }
    void begin(int n){
        auto o=starters().at(qBound(0,n,int(starters().size())-1)).toObject();o.remove("key");
        o["title"]=QStringLiteral("Моя тема: ")+o.value("title").toString();start(build(o)->json,{});
    }
    static QString remarks(const QStringList &list){
        QString out;for(int i=0;i<qMin<int>(6,int(list.size()));++i)out+="\n• "+list[i];
        if(list.size()>6)out+=QStringLiteral("\n• и ещё %1").arg(list.size()-6);return out;
    }
    bool accept_(const QByteArray &data,bool same){
        QString error;QStringList list;Spec now;now.json=json;
        const auto t=read(data,error,&list,same?&now:nullptr);notes=list;
        if(!t){say(error);return false;}
        const auto text=QStringLiteral("Тема «%1» загружена. Проверьте её в предпросмотре и сохраните.").arg(t->name)+(list.isEmpty()?QString():QStringLiteral("\nStudio поправила:")+remarks(list));
        if(same&&!id.isEmpty()){remember("answer");json=t->json;fill();say(text+QStringLiteral("\n«Шаг назад» вернёт прежний вид."));}
        else{if(!leave())return false;start(t->json,text);}
        return true;
    }
    void fromFile(){
        const auto name=QFileDialog::getOpenFileName(this,QStringLiteral("Добавить тему чата"),{},QStringLiteral("Тема чата (*.json *.txt)"));if(name.isEmpty())return;
        fileIn(name);
    }
    bool fileIn(const QString &name){
        QFile f(name);if(f.size()>fileLimit){say(QStringLiteral("Файл больше 3 МБ. Уменьшите картинки."));return false;}
        if(!f.open(QIODevice::ReadOnly)){say(QStringLiteral("Файл не открывается."));return false;}
        // The file may be the changed version of the open theme, with "keep-N" instead of its pictures.
        const bool same=asked;if(!accept_(f.readAll(),same))return false;
        asked=false;return true;
    }
    void toFile(){
        auto name=json.value("title").toString().remove(QRegularExpression("[\\\\/:*?\"<>|.]")).trimmed();if(name.isEmpty())name="theme";
        name=QFileDialog::getSaveFileName(this,QStringLiteral("Сохранить тему в файл"),QStringLiteral("Чат KR4V3R - ")+name+".json",QStringLiteral("Тема чата (*.json)"));if(name.isEmpty())return;
        say(fileOut(name)?QStringLiteral("Файл готов. Другому стримеру нужна Studio 0.8.23 или новее: «Чат OBS» → «Своя тема» → «Из файла»."):QStringLiteral("Не удалось записать файл."));
    }
    bool fileOut(const QString &name){QSaveFile f(name);return f.open(QIODevice::WriteOnly)&&f.write(QJsonDocument(build(json)->json).toJson())>0&&f.commit();}
    void task(bool change){
        auto text=instruction();const auto ask=wish->text().trimmed();
        if(change)text+=QStringLiteral("Измени готовую тему ниже: %1. Верни её целиком готовым файлом .json, остальное оставь как есть.\n\n```json\n").arg(ask.isEmpty()?QStringLiteral("сделай аккуратнее и интереснее"):ask)+QString::fromUtf8(forBot(*build(json)))+"\n```\n";
        else text+=ask.isEmpty()?QStringLiteral("Придумай сам яркую и читаемую тему для игрового стрима.\n"):ask+"\n";
        QGuiApplication::clipboard()->setText(text);
        say(QStringLiteral("Задание скопировано. Вставьте его в ChatGPT (Ctrl+V), скачайте файл из ответа и нажмите «Загрузить файл от GPT»."));
    }
    void add(const QString &type){
        auto all=json.value("decor").toArray();
        if(all.size()>=decorLimit){say(QStringLiteral("Не больше %1 украшений.").arg(decorLimit));return;}
        QJsonObject one{{"type",type},{"anchor","top-right"},{"x",-.8},{"y",0},{"width",1.4},{"height",1.4},{"fill",QJsonArray{type=="flower"?"#ffb0ca":"#ffffff"}}};
        if(type=="text")one["text"]=QStringLiteral("★");
        if(type=="image"){
            const auto name=QFileDialog::getOpenFileName(this,QStringLiteral("Картинка для темы"),{},QStringLiteral("Картинки (*.png *.jpg *.jpeg *.webp)"));if(name.isEmpty())return;
            if(!imageIn(name,one))return;
        }
        append(one);
    }
    bool imageIn(const QString &name,QJsonObject &one){
        QFile f(name);QString why=QStringLiteral("файл не открывается");QImage pic;
        if(f.size()<=12*1024*1024&&f.open(QIODevice::ReadOnly))pic=picture(f.readAll(),&why);else if(f.size()>12*1024*1024)why=QStringLiteral("картинка больше 12 МБ");
        if(pic.isNull()){say(QStringLiteral("Не получилось добавить: %1.").arg(why));return false;}
        one["image"]=packed(pic);const double part=double(pic.width())/pic.height();
        one["width"]=std::round(qMin(3.,3*part)*100)/100;one["height"]=std::round(qMin(3.,3/part)*100)/100;return true;
    }
    void append(const QJsonObject &one){
        auto all=json.value("decor").toArray();all.append(one);auto next=json;next["decor"]=all;QStringList list;const auto t=build(next,&list);
        if(t->decor.size()!=all.size()){say(QStringLiteral("Не получилось добавить:")+remarks(list));return;}
        remember("add");json=t->json;fillParts(int(all.size())-1);redraw();
    }
    void reject() override {if(leave()){undo.clear();json=stored;QDialog::reject();}}
    explicit Editor(QWidget *parent):QDialog(parent){
        setObjectName("StudioThemes");setWindowTitle(QStringLiteral("Своя тема чата"));setWindowFlag(Qt::WindowMaximizeButtonHint);
        StudioLook::style(this,sheet());resize(1080,760);setMinimumSize(680,560);
        auto *all=new QVBoxLayout(this);all->setContentsMargins(18,16,18,16);all->setSpacing(12);
        auto *bar=new StudioMusic::Flow;all->addLayout(bar);
        themes=new Pick(this);themes->setObjectName("ThemeList");themes->setMinimumWidth(220);themes->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);themes->setMinimumContentsLength(18);bar->addWidget(themes);
        auto *fresh=key(QStringLiteral("＋ Новая на основе…"),"plain",this);fresh->setObjectName("ThemeNew");bar->addWidget(fresh);
        auto *menu=new QMenu(fresh);for(int i=0;i<starters().size();++i)QObject::connect(menu->addAction(starters().at(i).toObject().value("title").toString()),&QAction::triggered,this,[this,i]{if(leave())begin(i);});
        QObject::connect(fresh,&QPushButton::clicked,this,[=]{menu->popup(fresh->mapToGlobal(QPoint(0,fresh->height())));});
        auto *in=key(QStringLiteral("Из файла…"),"plain",this),*out=key(QStringLiteral("В файл…"),"plain",this);bar->addWidget(in);bar->addWidget(out);
        drop=key(QStringLiteral("Удалить"),"danger",this);bar->addWidget(drop);
        QObject::connect(in,&QPushButton::clicked,this,[this]{fromFile();});QObject::connect(out,&QPushButton::clicked,this,[this]{toFile();});
        said=label({},"LoadTip",this);said->setObjectName("ThemeSaid");said->setTextInteractionFlags(Qt::TextSelectableByMouse);said->hide();all->addWidget(said);
        auto *middle=new QHBoxLayout;middle->setSpacing(16);all->addLayout(middle,1);
        tabs=new QTabWidget(this);tabs->tabBar()->setUsesScrollButtons(true);tabs->tabBar()->setDrawBase(false);middle->addWidget(tabs,5);
        auto *side=new QVBoxLayout;middle->addLayout(side,4);view=new Preview(this);side->addWidget(view,1);
        auto *look=new StudioMusic::Flow;side->addLayout(look);
        auto *ground=new Pick(this);for(const auto &t:{QStringLiteral("Фон: игра"),QStringLiteral("Фон: тёмный"),QStringLiteral("Фон: светлый"),QStringLiteral("Фон: зелёный")})ground->addItem(t);look->addWidget(ground);
        QObject::connect(ground,&QComboBox::currentIndexChanged,this,[this](int n){view->ground=n;view->update();});
        look->addWidget(label(QStringLiteral("Украшение можно двигать мышкой прямо здесь"),"LoadMuted",this));
        view->moved=[this](double x,double y){
            if(parts->currentRow()<0||tabs->currentIndex()!=3)return;
            const auto cut=[](double v,double most){return std::round(qBound(-most,v,most)*1000)/1000;};
            put("decor","x",cut(get("decor","x").toDouble()+x,12));put("decor","y",cut(get("decor","y").toDouble()+y,4));fillPart();
        };
        // 1. Bubble
        auto *p=page(QStringLiteral("Рамка"));
        auto *f=card(p,QStringLiteral("Название"));title=new QLineEdit(f->parentWidget());title->setObjectName("ThemeTitle");title->setMaxLength(40);f->addRow(title);
        QObject::connect(title,&QLineEdit::textEdited,this,[this](const QString &t){if(filling)return;remember("title");json["title"]=t;redraw();});
        f=card(p,QStringLiteral("Фон"));color(f,QStringLiteral("Цвет"),"bubble","fill",true,0);color(f,QStringLiteral("Переход во второй"),"bubble","fill",true,1);color(f,QStringLiteral("Переход в третий"),"bubble","fill",true,2);
        slide(f,QStringLiteral("Направление"),"bubble","angle",0,360,15,QStringLiteral("°"));
        f=card(p,QStringLiteral("Форма"));choice(f,QStringLiteral("Рамка"),"bubble","shape",{{"rounded",QStringLiteral("Скруглённая")},{"rect",QStringLiteral("Прямая")},{"cut",QStringLiteral("Срезанные углы")},{"hexagon",QStringLiteral("Острые бока")},{"speech",QStringLiteral("С хвостиком")},{"none",QStringLiteral("Без рамки")}});
        slide(f,QStringLiteral("Все углы"),"bubble","radius",0,3,.05,{},100);
        const QString corner[]={QStringLiteral("Угол слева сверху"),QStringLiteral("Угол справа сверху"),QStringLiteral("Угол справа снизу"),QStringLiteral("Угол слева снизу")};
        for(int i=0;i<4;++i)slide(f,corner[i],"bubble","radius",0,3,.05,{},i);
        choice(f,QStringLiteral("Ширина"),"bubble","width",{{"fit",QStringLiteral("По тексту")},{"full",QStringLiteral("Во всю ширину чата")}});
        f=card(p,QStringLiteral("Линия и свечение"));color(f,QStringLiteral("Цвет линии"),"bubble","border",true);slide(f,QStringLiteral("Толщина"),"bubble","borderWidth",0,.6,.01);
        color(f,QStringLiteral("Вторая линия внутри"),"bubble","innerBorder",true);color(f,QStringLiteral("Свечение"),"bubble","glow",true);slide(f,QStringLiteral("Размер свечения"),"bubble","glowSize",0,1.2,.05);
        f=card(p,QStringLiteral("Отступы"));slide(f,QStringLiteral("Сверху и снизу"),"bubble","padding",.2,2.5,.05,{},101);slide(f,QStringLiteral("По бокам"),"bubble","padding",.2,2.5,.05,{},102);slide(f,QStringLiteral("Между сообщениями"),"margin","bottom",0,2,.05);p->addStretch();
        // 2. Words
        p=page(QStringLiteral("Ник и текст"));
        f=card(p,QStringLiteral("Ник"));color(f,QStringLiteral("Цвет"),"name","color",false);choice(f,QStringLiteral("Шрифт"),"name","font",fonts());slide(f,QStringLiteral("Размер"),"name","size",.6,1.4,.05);slide(f,QStringLiteral("Разрядка букв"),"name","spacing",0,.4,.01);line(f,QStringLiteral("Знак перед ником"),"name","prefix",6);flag(f,QStringLiteral("БОЛЬШИМИ БУКВАМИ"),"name","uppercase");
        f=card(p,QStringLiteral("Текст"));color(f,QStringLiteral("Цвет"),"text","color",false);choice(f,QStringLiteral("Шрифт"),"text","font",fonts());color(f,QStringLiteral("Тень"),"text","shadow",true);
        f=card(p,QStringLiteral("Роль рядом с ником"));choice(f,QStringLiteral("Вид"),"role","style",{{"outline",QStringLiteral("Контур")},{"solid",QStringLiteral("Заливка")},{"text",QStringLiteral("Только слово")},{"none",QStringLiteral("Не показывать")}});slide(f,QStringLiteral("Скругление"),"role","radius",0,1,.05);p->addStretch();
        // 3. Avatar
        p=page(QStringLiteral("Аватарка"));
        f=card(p,QStringLiteral("Аватарка"));choice(f,QStringLiteral("Форма"),"avatar","shape",{{"circle",QStringLiteral("Круг")},{"rounded",QStringLiteral("Скруглённый квадрат")},{"square",QStringLiteral("Квадрат")},{"hexagon",QStringLiteral("Шестиугольник")},{"none",QStringLiteral("Не показывать")}});
        slide(f,QStringLiteral("Размер"),"avatar","size",1.4,4,.05);color(f,QStringLiteral("Обводка"),"avatar","ring",true);slide(f,QStringLiteral("Толщина обводки"),"avatar","ringWidth",0,.4,.01);color(f,QStringLiteral("Фон под буквой"),"avatar","fill",true,0);p->addStretch();
        // 4. Decorations
        p=page(QStringLiteral("Украшения"));
        f=card(p,QStringLiteral("Украшения"),QStringLiteral("Картинки PNG с прозрачностью, фигуры и символы. Они всегда под словами и текст не закроют."));
        parts=new QListWidget(f->parentWidget());parts->setObjectName("ThemeParts");parts->setFixedHeight(132);f->addRow(parts);
        auto *holder=new QWidget(f->parentWidget());auto *keys=new StudioMusic::Flow;holder->setLayout(keys);f->addRow(holder);
        auto *pic=key(QStringLiteral("＋ Картинка…"),"main",holder),*fig=key(QStringLiteral("＋ Фигура"),"plain",holder),*gone=key(QStringLiteral("Убрать"),"danger",holder);keys->addWidget(pic);keys->addWidget(fig);keys->addWidget(gone);
        auto *figures=new QMenu(fig);for(const auto &t:decorTypes())if(t!="image"&&t!="path")QObject::connect(figures->addAction(partName({{"type",t}}).trimmed()),&QAction::triggered,this,[this,t]{add(t);});
        QObject::connect(fig,&QPushButton::clicked,this,[=]{figures->popup(fig->mapToGlobal(QPoint(0,fig->height())));});QObject::connect(pic,&QPushButton::clicked,this,[this]{add("image");});
        QObject::connect(gone,&QPushButton::clicked,this,[this]{auto a=json.value("decor").toArray();const int row=parts->currentRow();if(row<0||row>=a.size())return;remember("remove");a.removeAt(row);json["decor"]=a;fillParts(row);redraw();});
        QObject::connect(parts,&QListWidget::currentRowChanged,this,[this](int){if(!filling)fillPart();});
        f=card(p,QStringLiteral("Выбранное украшение"));partBox=f->parentWidget()->parentWidget();
        choice(f,QStringLiteral("Где"),"decor","anchor",{{"top-left",QStringLiteral("Слева сверху")},{"top",QStringLiteral("Сверху")},{"top-right",QStringLiteral("Справа сверху")},{"left",QStringLiteral("Слева")},{"center",QStringLiteral("По центру")},{"right",QStringLiteral("Справа")},{"bottom-left",QStringLiteral("Слева снизу")},{"bottom",QStringLiteral("Снизу")},{"bottom-right",QStringLiteral("Справа снизу")},{"avatar",QStringLiteral("На аватарке")}});
        slide(f,QStringLiteral("Вправо / влево"),"decor","x",-12,12,.05);slide(f,QStringLiteral("Вниз / вверх"),"decor","y",-4,4,.05);slide(f,QStringLiteral("Ширина"),"decor","width",.05,12,.05);slide(f,QStringLiteral("Высота"),"decor","height",.05,10,.05);
        slide(f,QStringLiteral("Поворот"),"decor","rotate",-180,180,5,QStringLiteral("°"));slide(f,QStringLiteral("Непрозрачность"),"decor","opacity",0,1,.05);
        choice(f,QStringLiteral("Слой"),"decor","layer",{{"front",QStringLiteral("Поверх рамки")},{"back",QStringLiteral("Позади рамки")},{"inside",QStringLiteral("Внутри, по краю рамки")}});
        flag(f,QStringLiteral("Отразить"),"decor","mirror");flag(f,QStringLiteral("На всю ширину рамки"),"decor","stretch");line(f,QStringLiteral("Символ или эмодзи"),"decor","text",12);
        color(f,QStringLiteral("Цвет"),"decor","fill",false,0);color(f,QStringLiteral("Второй цвет"),"decor","fill",true,1);color(f,QStringLiteral("Обводка"),"decor","border",true);slide(f,QStringLiteral("Толщина обводки"),"decor","borderWidth",0,.6,.01);
        slide(f,QStringLiteral("Повторить"),"decor","count",1,24,1,QStringLiteral(" шт."));slide(f,QStringLiteral("Шаг вправо"),"decor","stepX",-6,6,.05);slide(f,QStringLiteral("Шаг вниз"),"decor","stepY",-6,6,.05);p->addStretch();
        // Only what matters for the chosen kind
        showPart<<[=]{
            const auto type=get("decor","type").toString();const bool picture_=type=="image",word=type=="text";
            for(int i=0;i<f->rowCount();++i){auto *item=f->itemAt(i,QFormLayout::FieldRole);auto *w=item?item->widget():nullptr;if(!w)continue;
                auto has=[&](const char *n){return w->objectName()==QLatin1String(n)||w->findChild<QWidget *>(QLatin1String(n));};
                if(has("Theme_decor_text"))f->setRowVisible(i,word);
                else if(has("Theme_decor_fill"))f->setRowVisible(i,!picture_);
                else if(has("Theme_decor_fill1")||has("Theme_decor_border")||has("Theme_decor_borderWidth"))f->setRowVisible(i,!picture_&&!word);
                else if(has("Theme_decor_stretch"))f->setRowVisible(i,!word);}
        };
        // 5. ChatGPT
        p=page(QStringLiteral("ChatGPT"));
        f=card(p,QStringLiteral("Тема от ChatGPT"),QStringLiteral("Подойдёт любой чат-бот, доступ к проекту Studio ему не нужен.\n1. Опишите, какой чат хотите, и нажмите «Скопировать задание».\n2. Вставьте задание в ChatGPT и отправьте. Он пришлёт готовый файл темы.\n3. Скачайте файл и нажмите «Загрузить файл от GPT».\nЕсли вместо файла пришёл текст, скопируйте его целиком и нажмите «Вставить текстом»."));
        wish=new QLineEdit(f->parentWidget());wish->setObjectName("ThemeWish");wish->setMaxLength(1500);wish->setPlaceholderText(QStringLiteral("Например: космос, фиолетовый неон, справа сверху планета"));f->addRow(wish);
        auto *gpt=new QWidget(f->parentWidget());auto *flow=new StudioMusic::Flow;gpt->setLayout(flow);f->addRow(gpt);
        auto *copy=key(QStringLiteral("Скопировать задание"),"main",gpt),*got=key(QStringLiteral("Загрузить файл от GPT…"),"plain",gpt),*paste=key(QStringLiteral("Вставить текстом"),"quiet",gpt),*fix=key(QStringLiteral("Доработать эту тему"),"plain",gpt);
        copy->setObjectName("ThemeTask");paste->setObjectName("ThemePaste");fix->setObjectName("ThemeFix");got->setObjectName("ThemeGot");flow->addWidget(copy);flow->addWidget(got);flow->addWidget(fix);flow->addWidget(paste);
        QObject::connect(got,&QPushButton::clicked,this,[this]{fromFile();});
        fix->setToolTip(QStringLiteral("Скопировать задание вместе с открытой темой. Напишите в поле, что поменять."));
        f->addRow(label(QStringLiteral("«Доработать эту тему» копирует задание вместе с открытой темой: напишите в поле, что поменять. Картинки остаются у вас и в чат-бот не отправляются."),"LoadMuted",f->parentWidget()));p->addStretch();
        QObject::connect(copy,&QPushButton::clicked,this,[this]{asked=false;task(false);});QObject::connect(fix,&QPushButton::clicked,this,[this]{asked=true;task(true);});
        QObject::connect(paste,&QPushButton::clicked,this,[this]{accept_(QGuiApplication::clipboard()->text().toUtf8(),asked);});
        auto *foot=new StudioMusic::Flow;all->addLayout(foot);
        keep=key(QStringLiteral("Сохранить"),"plain",this);apply=key(QStringLiteral("Сохранить и включить в чате"),"main",this);back=key(QStringLiteral("↶ Шаг назад"),"quiet",this);keep->setObjectName("ThemeSave");apply->setObjectName("ThemeUse");back->setObjectName("ThemeBack");
        foot->addWidget(apply);foot->addWidget(keep);foot->addWidget(back);
        QObject::connect(keep,&QPushButton::clicked,this,[this]{if(save())say(inUse&&inUse()==id?QStringLiteral("Сохранено. Чат на сцене уже выглядит так."):QStringLiteral("Сохранено. Тема появилась в списке «Тема» на странице чата."));});
        QObject::connect(apply,&QPushButton::clicked,this,[this]{if(!save())return;if(use)use(id);say(QStringLiteral("Тема включена. Если чата ещё нет на сцене, нажмите «На сцены • нативный чат…» на странице чата."));});
        QObject::connect(back,&QPushButton::clicked,this,[this]{if(undo.isEmpty())return;json=QJsonDocument::fromJson(undo.takeLast().toUtf8()).object();touched.clear();fill();});
        QObject::connect(themes,&QComboBox::activated,this,[this](int n){const auto to=themes->itemData(n).toString();if(filling||to==id)return;if(leave()){say({});load(to);}else fillThemes();});
        QObject::connect(drop,&QPushButton::clicked,this,[this]{
            QMessageBox ask(QMessageBox::Question,QStringLiteral("Своя тема"),QStringLiteral("Удалить тему «%1»? Вернуть её нельзя.").arg(json.value("title").toString())+(inUse&&inUse()==id?QStringLiteral(" Чат перейдёт на «Стекло»."):QString()),QMessageBox::Yes|QMessageBox::No,this);
            ask.setTextFormat(Qt::PlainText);ask.setDefaultButton(QMessageBox::No);if(ask.exec()!=QMessageBox::Yes)return;
            const bool on=inUse&&inUse()==id;library().remove(id);if(on&&use)use("glass");stored=json;if(listed)listed();
            const auto left=library().names();if(left.isEmpty())begin(0);else load(left.firstKey());
        });
        align();
        const auto have=library().names();if(have.isEmpty())begin(0);else load(have.firstKey());
    }
    bool asked=false;
};
}
