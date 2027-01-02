// "My alert theme": the pages and the preview that differ from the editor of the chat (ThemeEditor.hpp).
namespace StudioAlertTheme {
struct AlertPreview final:StudioTheme::Preview {
    Painter painter;
    int sample=0;bool media=true;
    QSize area{800,600};
    QElapsedTimer clock;QTimer beat;
    static QImage sketch(){
        QImage pic(640,360,QImage::Format_ARGB32_Premultiplied);QPainter p(&pic);p.setRenderHint(QPainter::Antialiasing);
        QLinearGradient g(0,0,640,360);g.setColorAt(0,"#6a5cff");g.setColorAt(1,"#ff6fa8");p.fillRect(pic.rect(),g);
        p.setPen(Qt::NoPen);p.setBrush(QColor(255,255,255,46));p.drawEllipse(QPointF(520,70),120,120);p.drawEllipse(QPointF(90,330),150,150);
        p.setBrush(QColor(255,255,255,230));QPolygonF play;play<<QPointF(285,130)<<QPointF(285,230)<<QPointF(372,180);p.drawPolygon(play);
        return pic;
    }
    Words words() const {
        const auto make=[](const QString &title,const QStringList &parts){        // every second part is a name or a sum
            Words w;w.title=title;for(int i=0;i<parts.size();++i){if(i%2)w.strong.append({int(w.text.size()),int(parts[i].size())});w.text+=parts[i];}return w;
        };
        if(sample==1)return make(QStringLiteral("Рейд"),{QStringLiteral("Рейд с канала "),QStringLiteral("Даша"),QStringLiteral("! К нам пришли "),QStringLiteral("42 зрителя"),QStringLiteral("!")});
        if(sample==2)return make(QStringLiteral("Фоллов"),{QString(),QStringLiteral("Боб"),QStringLiteral(" с нами!")});
        if(sample==3)return make(QStringLiteral("Донат"),{QString(),QStringLiteral("Очень_длинный_ник_зрителя"),QStringLiteral(" донатит "),QStringLiteral("12 500 рублей"),QStringLiteral("! Привет! Смотрю стримы уже третий год и каждый раз жду нового выпуска. Спасибо за настроение после работы, за шутки и за то, что отвечаешь в чате. Удачи в турнире, передай привет всей команде и коту!")});
        return make(QStringLiteral("Донат"),{QString(),QStringLiteral("Саша"),QStringLiteral(" донатит "),QStringLiteral("500 рублей"),QStringLiteral("! Классный стрим, удачи!")});
    }
    explicit AlertPreview(QWidget *parent):Preview(parent){
        beat.setInterval(16);QObject::connect(&beat,&QTimer::timeout,this,[this]{update();});
    }
    void play(){clock.restart();beat.start();update();}
    Pose now(const Spec &s){
        if(!beat.isActive())return {};
        const auto t=clock.elapsed();
        if(t<s.inTime)return pose(s.in,double(t)/s.inTime);
        if(t<s.inTime+1200)return {};
        if(t<s.inTime+1200+s.outTime)return pose(s.out,1-double(t-s.inTime-1200)/s.outTime);
        if(t<s.inTime+1700+s.outTime)return {0,0,1,0};
        beat.stop();return {};
    }
    QImage layer;QString laid;
    void content(QPainter &p) override {
        static const auto pic=sketch();
        const auto &s=as(theme);const auto ratio=devicePixelRatioF();
        const auto room=QSizeF(area).scaled(QSizeF(size()),Qt::KeepAspectRatio);const auto px=(room*ratio).toSize().expandedTo({40,30});
        em=Painter::unit(s,QSizeF(px),media)/ratio;
        const auto key=QString("%1 %2 %3 %4 %5").arg(s.edition).arg(px.width()).arg(px.height()).arg(sample).arg(media);
        if(laid!=key){layer=painter.card(s,words(),px,media);laid=key;}
        QImage page(px,QImage::Format_ARGB32_Premultiplied);page.fill(Qt::transparent);
        {QPainter q(&page);Painter::stage(q,px,layer,media?pic:QImage(),mediaArea(s,QSizeF(px),true),now(s));}
        page.setDevicePixelRatio(ratio);const QPointF at((width()-room.width())/2,(height()-room.height())/2);
        p.drawImage(at,page);p.setPen(QPen(QColor(255,255,255,70),1,Qt::DashLine));p.setBrush(Qt::NoBrush);p.drawRect(QRectF(at,room).adjusted(.5,.5,-.5,-.5));
    }
    void tools(QWidget *parent,QLayout *row) override {
        auto *what=new StudioTheme::Pick(parent);what->setObjectName("AlertSample");what->setAccessibleName(QStringLiteral("Пример"));
        for(const auto &t:{QStringLiteral("Донат"),QStringLiteral("Рейд"),QStringLiteral("Короткий текст"),QStringLiteral("Длинный текст")})what->addItem(t);row->addWidget(what);
        QObject::connect(what,&QComboBox::currentIndexChanged,this,[this](int n){sample=n;update();});
        auto *with=new QCheckBox(QStringLiteral("С картинкой"),parent);with->setObjectName("AlertMedia");with->setChecked(media);row->addWidget(with);
        QObject::connect(with,&QCheckBox::toggled,this,[this](bool on){media=on;update();});
        auto *go=StudioTheme::Editor::key(QStringLiteral("▶ Показать движение"),"plain",parent);go->setObjectName("AlertPlay");row->addWidget(go);QObject::connect(go,&QPushButton::clicked,this,[this]{play();});
    }
};
// The theme that the chat has now, in the format of chat themes.
inline QJsonObject chatLook(){
    QSettings prefs(QCoreApplication::applicationDirPath()+"/../../config/studio-glass.ini",QSettings::IniFormat);
    const auto cfg=QJsonDocument::fromJson(prefs.value("chat").toByteArray()).object();
    const auto id=StudioClover::theme(StudioTheme::library().current(cfg.value("theme").toString()),cfg.value("channel").toString());
    if(const auto own=StudioTheme::library().find(id))return own->json;
    if(id=="clover")for(const auto v:StudioAlerts::lookFiles())if(v.toObject().value("key")=="clover"){const auto o=v.toObject();return {{"bubble",o.value("card")},{"name",o.value("head")},{"text",o.value("text")}};}
    if(const auto t=id=="tavern"?StudioTheme::tavernFor(cfg.value("channel").toString()):StudioTheme::Theme())return {{"bubble",t->json.value("bubble")},{"name",t->json.value("name")},{"text",t->json.value("text")}};
    const auto all=StudioTheme::starters();
    for(const auto v:all)if(v.toObject().value("key").toString()==id)return v.toObject();
    return all.at(0).toObject();
}
inline void alertPages(StudioTheme::Editor *e){
    using StudioTheme::Editor;
    const QList<QPair<QString,QString>> moving{{"fade",QStringLiteral("Плавно")},{"left",QStringLiteral("Слева")},{"right",QStringLiteral("Справа")},{"top",QStringLiteral("Сверху")},{"bottom",QStringLiteral("Снизу")},{"zoom",QStringLiteral("Увеличение")},{"bounce",QStringLiteral("С отскоком")},{"none",QStringLiteral("Сразу")}};
    // 1. Card
    auto *p=e->page(QStringLiteral("Карточка"));
    auto *f=e->named(p);
    auto *same=Editor::key(QStringLiteral("Цвета и шрифты из темы чата"),"plain",f->parentWidget());same->setObjectName("AlertFromChat");f->addRow(same);
    QObject::connect(same,&QPushButton::clicked,e,[e]{
        const auto next=e->make(recolour(e->json,chatLook()))->json;if(next==e->json){e->say(QStringLiteral("Цвета и шрифты уже как в чате."));return;}
        e->remember("chat");e->touched.clear();e->json=next;e->fill();e->say(QStringLiteral("Цвета и шрифты взяты из темы чата. «Шаг назад» вернёт прежние."));
    });
    f=e->card(p,QStringLiteral("Фон"));e->color(f,QStringLiteral("Цвет"),"card","fill",true,0);e->color(f,QStringLiteral("Переход во второй"),"card","fill",true,1);e->color(f,QStringLiteral("Переход в третий"),"card","fill",true,2);
    e->slide(f,QStringLiteral("Направление"),"card","angle",0,360,15,QStringLiteral("°"));
    f=e->card(p,QStringLiteral("Форма"));e->choice(f,QStringLiteral("Рамка"),"card","shape",{{"rounded",QStringLiteral("Скруглённая")},{"rect",QStringLiteral("Прямая")},{"cut",QStringLiteral("Срезанные углы")},{"hexagon",QStringLiteral("Острые бока")},{"none",QStringLiteral("Без рамки")}});
    e->slide(f,QStringLiteral("Все углы"),"card","radius",0,3,.05,{},100);
    const QString corner[]={QStringLiteral("Угол слева сверху"),QStringLiteral("Угол справа сверху"),QStringLiteral("Угол справа снизу"),QStringLiteral("Угол слева снизу")};
    for(int i=0;i<4;++i)e->slide(f,corner[i],"card","radius",0,3,.05,{},i);
    e->choice(f,QStringLiteral("Ширина"),"card","width",{{"fit",QStringLiteral("По тексту")},{"full",QStringLiteral("Во всю ширину")}});
    f=e->card(p,QStringLiteral("Линия и свечение"));e->color(f,QStringLiteral("Цвет линии"),"card","border",true);e->slide(f,QStringLiteral("Толщина"),"card","borderWidth",0,.6,.01);
    e->color(f,QStringLiteral("Вторая линия внутри"),"card","innerBorder",true);e->color(f,QStringLiteral("Свечение"),"card","glow",true);e->slide(f,QStringLiteral("Размер свечения"),"card","glowSize",0,1.2,.05);
    f=e->card(p,QStringLiteral("Отступы"));e->slide(f,QStringLiteral("Сверху и снизу"),"card","padding",.2,3,.05,{},101);e->slide(f,QStringLiteral("По бокам"),"card","padding",.2,3,.05,{},102);p->addStretch();
    // 2. Words
    p=e->page(QStringLiteral("Текст"));
    f=e->card(p,QStringLiteral("Текст"));e->color(f,QStringLiteral("Цвет"),"text","color",false);e->color(f,QStringLiteral("Ник и сумма"),"text","accent",true);e->choice(f,QStringLiteral("Шрифт"),"text","font",Editor::fonts());
    e->slide(f,QStringLiteral("Размер"),"text","size",.8,3,.05);e->flag(f,QStringLiteral("Жирный"),"text","bold");e->color(f,QStringLiteral("Тень"),"text","shadow",true);
    e->choice(f,QStringLiteral("Ровнять"),"text","align",{{"center",QStringLiteral("По центру")},{"left",QStringLiteral("По левому краю")},{"right",QStringLiteral("По правому краю")}});
    f=e->card(p,QStringLiteral("Заголовок"),QStringLiteral("Название события над текстом: «Донат», «Рейд», «Подписка»."));e->flag(f,QStringLiteral("Показывать"),"head","show");e->color(f,QStringLiteral("Цвет"),"head","color",false);e->choice(f,QStringLiteral("Шрифт"),"head","font",Editor::fonts());
    e->slide(f,QStringLiteral("Размер"),"head","size",.5,1.6,.05);e->flag(f,QStringLiteral("Жирный"),"head","bold");e->flag(f,QStringLiteral("Большими буквами"),"head","uppercase");e->slide(f,QStringLiteral("Разрядка букв"),"head","spacing",0,.4,.01);e->line(f,QStringLiteral("Знак перед заголовком"),"head","prefix",6);p->addStretch();
    // 3. Place and movement
    p=e->page(QStringLiteral("Место и движение"));
    f=e->card(p,QStringLiteral("Место"),QStringLiteral("Картинку и видео для каждого события выбирают на странице «Уведомления»."));
    e->choice(f,QStringLiteral("Картинка или видео"),"layout","picture",{{"top",QStringLiteral("Над текстом")},{"bottom",QStringLiteral("Под текстом")},{"left",QStringLiteral("Слева от текста")},{"right",QStringLiteral("Справа от текста")},{"behind",QStringLiteral("За текстом, во весь алерт")}});
    e->slide(f,QStringLiteral("Доля картинки"),"layout","share",.25,.8,.01);
    e->choice(f,QStringLiteral("Карточка по высоте"),"layout","card",{{"top",QStringLiteral("Сверху")},{"center",QStringLiteral("Посередине")},{"bottom",QStringLiteral("Снизу")}});
    f=e->card(p,QStringLiteral("Движение"));
    e->choice(f,QStringLiteral("Появление"),"motion","in",moving);e->slide(f,QStringLiteral("Длится"),"motion","inTime",.1,1.5,.05,QStringLiteral(" с"));
    e->choice(f,QStringLiteral("Исчезание"),"motion","out",moving);e->slide(f,QStringLiteral("Длится"),"motion","outTime",.1,.6,.05,QStringLiteral(" с"));p->addStretch();
}
inline StudioTheme::Desk desk(bool clover){
    StudioTheme::Desk d;d.key="alerts";d.window=QStringLiteral("Своя тема алертов");d.file=QStringLiteral("Алерт KR4V3R - ");
    d.older=QStringLiteral("Файл готов. Другому стримеру нужна Studio 0.8.27 или новее: «Уведомления» → «Своя тема…» → «Из файла».");
    d.listText=QStringLiteral("Сохранено. Тема появилась в списках «Тема» и «Оформление» на странице уведомлений.");d.onText=QStringLiteral("Сохранено. Следующий алерт выйдет уже таким.");
    d.useText=QStringLiteral("Сохранить и включить для алертов");d.usedText=QStringLiteral("Тема включена для всех событий, у которых не выбрано своё оформление. Посмотреть в эфире: «Проверить» на странице уведомлений.");
    d.lostText=QStringLiteral(" Алерты вернутся к обычному виду.");d.fallback="classic";
    d.hint=QStringLiteral("Например: космос, фиолетовый неон, ракета в углу, вылетает снизу");d.idea=QStringLiteral("Придумай сам яркую и читаемую тему для игрового стрима.\n");
    d.intro=QStringLiteral("Подойдёт любой чат-бот, доступ к проекту Studio ему не нужен.\n1. Опишите, какой алерт хотите, и нажмите «Скопировать задание».\n2. Вставьте задание в ChatGPT и отправьте. Он пришлёт готовый файл темы.\n3. Скачайте файл и нажмите «Загрузить файл от GPT».\nЕсли вместо файла пришёл текст, скопируйте его целиком и нажмите «Вставить текстом».");
    d.shelf=&library();for(const auto v:StudioAlerts::lookFiles())if(clover||!v.toObject().contains("only"))d.starters.append(v);
    d.task=QString::fromUtf8(qUncompress(guideData,int(sizeof(guideData))));d.places=places();
    d.view=[](QWidget *w){return new AlertPreview(w);};d.pages=alertPages;return d;
}
}
