// The load page: look and the cards of the black box. Colours are the ones of the music page, StudioLook turns them into the chosen look.
namespace StudioGuard {
inline QString sheet(){
    return QStringLiteral(R"QSS(
QDialog#StudioLoad{background:#0d1116;}
QDialog#StudioLoad QWidget{color:#eef4f8;font-size:13px;}
QDialog#StudioLoad QLabel{background:transparent;border:0;}
QDialog#StudioLoad QLabel#LoadTitle{font-size:22px;font-weight:700;}
QDialog#StudioLoad QLabel#LoadHead{font-size:18px;font-weight:700;}
QDialog#StudioLoad QLabel#LoadStrong{font-size:14px;font-weight:700;}
QDialog#StudioLoad QLabel#LoadMuted{color:#97a6b2;font-size:12px;}
QDialog#StudioLoad QLabel#LoadTip{color:#c3ced6;}
QDialog#StudioLoad QLabel#LoadValue{font-size:19px;font-weight:700;}
QDialog#StudioLoad QLabel#LoadValue[tone="warn"]{color:#ffd38a;}
QDialog#StudioLoad QLabel#LoadChip{background:#303a45;color:#c3ced6;font-weight:700;font-size:12px;border-radius:6px;padding:4px 9px;}
QDialog#StudioLoad QLabel#LoadChip[tone="good"]{background:#1b423d;color:#4cecc8;}
QDialog#StudioLoad QLabel#LoadChip[tone="warn"]{background:#4a3414;color:#ffd38a;}
QDialog#StudioLoad QLabel#LoadChip[tone="live"]{background:#4cecc8;color:#07211c;}
QDialog#StudioLoad QLabel#LoadSign{background:#1b423d;color:#4cecc8;border-radius:20px;font-size:19px;font-weight:700;}
QDialog#StudioLoad QLabel#LoadSign[tone="warn"]{background:#4a3414;color:#ffd38a;}
QDialog#StudioLoad QLabel#LoadSign[tone="off"]{background:#303a45;color:#c3ced6;}
QDialog#StudioLoad QFrame#LoadCard{background:#151b22;border:1px solid #2b343d;border-radius:14px;}
QDialog#StudioLoad QFrame#LoadHero{background:qlineargradient(x1:0,y1:0,x2:1,y2:1,stop:0 #18312e,stop:1 #1a212a);border:1px solid #2c5550;border-radius:14px;}
QDialog#StudioLoad QFrame#LoadHero[tone="off"]{background:#151b22;border:1px solid #2b343d;}
QDialog#StudioLoad QFrame#LoadHero[tone="warn"]{background:qlineargradient(x1:0,y1:0,x2:1,y2:1,stop:0 #3a2a14,stop:1 #221f1d);border:1px solid #b98432;}
QDialog#StudioLoad QFrame#LoadTile{background:#0b0f14;border:1px solid #2b343d;border-radius:10px;}
QDialog#StudioLoad QScrollArea,QDialog#StudioLoad QWidget#LoadList{background:transparent;border:0;}
QDialog#StudioLoad QPushButton{background:#303a45;color:#f1f6f9;border:1px solid #303a45;border-radius:9px;padding:9px 13px;font-weight:600;}
QDialog#StudioLoad QPushButton:hover{background:#3b4855;border-color:#4b5a68;}
QDialog#StudioLoad QPushButton:focus{border-color:#4cecc8;}
QDialog#StudioLoad QPushButton[look="quiet"]{background:transparent;border-color:transparent;color:#4cecc8;padding:6px 8px;}
QDialog#StudioLoad QPushButton[look="quiet"]:hover{background:#18232a;}
QDialog#StudioLoad QPushButton#StudioCombat:checked{background:#4a3414;color:#ffd38a;border:1px solid #b98432;}
QDialog#StudioLoad QCheckBox{color:#eef4f8;spacing:9px;font-weight:600;}
QDialog#StudioLoad QCheckBox::indicator{width:14px;height:14px;border:1px solid #5b6975;border-radius:4px;background:#26303a;image:none;}
QDialog#StudioLoad QCheckBox::indicator:hover{border-color:#4cecc8;}
QDialog#StudioLoad QCheckBox::indicator:checked{border-color:#4cecc8;background:qradialgradient(cx:0.5,cy:0.5,radius:0.5,fx:0.5,fy:0.5,stop:0 #07211c,stop:0.42 #07211c,stop:0.5 #4cecc8,stop:1 #4cecc8);}
QDialog#StudioLoad QPlainTextEdit{background:#151b22;color:#eef4f8;border:1px solid #2b343d;border-radius:14px;padding:12px;}
QDialog#StudioLoad QTabWidget::pane{border:0;background:transparent;}
QDialog#StudioLoad QTabBar{background:transparent;}
QDialog#StudioLoad QTabBar::tab{background:transparent;border:0;border-radius:9px;color:#a9b7c2;padding:9px 16px;margin:0 4px 8px 0;font-weight:600;}
QDialog#StudioLoad QTabBar::tab:hover{background:#18232a;color:#ffffff;}
QDialog#StudioLoad QTabBar::tab:selected{background:#1b423d;border:0;color:#4cecc8;}
)QSS");
}
inline QLabel *label(const char *name,const QString &text=QString(),bool wrap=false){
    auto *l=new QLabel(text);l->setObjectName(name);l->setTextFormat(Qt::PlainText);l->setWordWrap(wrap);return l;
}
inline void tone(QWidget *w,const char *name){
    if(w->property("tone").toString()==name)return;
    w->setProperty("tone",name);w->style()->unpolish(w);w->style()->polish(w);
}
inline void put(QLabel *l,const QString &text){if(l->text()!=text)l->setText(text);}
inline QString problems(int n){
    const int a=n%10,b=n%100;
    return QString::number(n)+(a==1&&b!=11?QStringLiteral(" проблема"):a>=2&&a<=4&&(b<12||b>14)?QStringLiteral(" проблемы"):QStringLiteral(" проблем"));
}
// The whole broadcast as one line, the moments with lost frames are marked.
struct Timeline:QWidget {
    QList<QPair<double,double>> marks;
    Timeline(){setFixedHeight(10);}
    void set(const Session &s){
        QList<QPair<double,double>> next;
        const double all=double(qMax<qint64>(1,s.to-s.from));
        for(const auto &e:s.events)next<<qMakePair(double(e.from-s.from)/all,double(e.to-s.from)/all);
        if(next!=marks){marks=next;update();}
    }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);p.setPen(Qt::NoPen);
        const QRectF line(0,2,width(),6);
        p.setBrush(QColor(255,255,255,30));p.drawRoundedRect(line,3,3);
        p.setBrush(QColor("#ffb84d"));
        for(const auto &m:marks){
            const double w=qMax(6.0,(m.second-m.first)*width()),x=qBound(0.0,m.first*width(),width()-w);
            p.drawRoundedRect(QRectF(x,2,w,6),3,3);
        }
    }
};
// One broadcast or record. The numbers change every second, the rows only when a problem is added.
struct Card:QFrame {
    static constexpr int most=12;
    QLabel *length=label("LoadMuted"),*chip=label("LoadChip"),*saving=label("LoadMuted",{},true);
    std::array<QLabel *,4> values{};
    Timeline *line=new Timeline;
    QList<QLabel *> costs;
    QWidget *details=new QWidget;
    static QString key(const Session &s,bool running){
        QString k=QString::number(s.day)+(running?"r":s.open?"o":"-");
        for(const auto &e:s.events)k+=QString("|%1 %2").arg(int(e.cause)).arg(e.source);
        return k;
    }
    Card(const Session &s,bool running,bool open){
        setObjectName("LoadCard");
        auto *box=new QVBoxLayout(this);StudioLook::density(box,16,10);
        auto *top=new QHBoxLayout;top->setSpacing(10);
        top->addWidget(label("LoadHead",QDateTime::fromMSecsSinceEpoch(s.day).toString("dd.MM.yyyy  HH:mm")));top->addWidget(length);top->addStretch();top->addWidget(chip);
        box->addLayout(top);box->addWidget(line);
        auto *body=new QVBoxLayout(details);body->setContentsMargins(0,0,0,0);body->setSpacing(10);
        auto *grid=new QGridLayout;grid->setSpacing(8);
        const QStringList names{QStringLiteral("Отрисовка"),QStringLiteral("Кодировщик"),QStringLiteral("Интернет"),QStringLiteral("Самый низкий FPS")};
        for(int i=0;i<4;++i){
            auto *tile=new QFrame;tile->setObjectName("LoadTile");auto *in=new QVBoxLayout(tile);in->setContentsMargins(12,9,12,9);in->setSpacing(3);
            in->addWidget(label("LoadMuted",names[i]));in->addWidget(values[i]=label("LoadValue"));
            grid->addWidget(tile,0,i);grid->setColumnStretch(i,1);
        }
        body->addWidget(label("LoadMuted",QStringLiteral("Потеряно кадров")));
        body->addLayout(grid);
        new StudioLook::LayoutWatch(details,grid,[grid](int width){StudioLook::reflow(grid,width<560?2:4);});
        for(int i=0;i<qMin(most,int(s.events.size()));++i){
            const auto &e=s.events[i];
            auto *row=new QHBoxLayout;row->setSpacing(10);
            auto *when=label("LoadChip",span(e.from-s.from));when->setFixedWidth(68);when->setAlignment(Qt::AlignCenter);when->setToolTip(QStringLiteral("Время от начала записи или эфира"));
            row->addWidget(when,0,Qt::AlignTop);
            auto *text=new QVBoxLayout;text->setSpacing(3);
            text->addWidget(label("LoadStrong",title(e),true));
            costs<<label("LoadMuted",{},true);text->addWidget(costs.last());
            bool said=false;for(int k=0;k<i;++k)said=said||advice(s.events[k])==advice(e);
            if(!said)text->addWidget(label("LoadTip",advice(e),true));
            row->addLayout(text,1);body->addLayout(row);
        }
        if(s.events.size()>most)body->addWidget(label("LoadMuted",QStringLiteral("И ещё %1. Полный список есть в скопированном отчёте.").arg(problems(int(s.events.size())-most)),true));
        if(!running&&s.open)body->addWidget(label("LoadMuted",QStringLiteral("Studio закрылась до конца этой записи или эфира."),true));
        body->addWidget(saving);
        box->addWidget(details);details->setVisible(open);
        if(!running){
            auto *more=new QPushButton(open?QStringLiteral("Свернуть"):QStringLiteral("Подробнее"));more->setProperty("look","quiet");
            connect(more,&QPushButton::clicked,this,[this,more](){const bool show=details->isHidden();details->setVisible(show);more->setText(show?QStringLiteral("Свернуть"):QStringLiteral("Подробнее"));});
            box->addWidget(more,0,Qt::AlignLeft);
        }
        refresh(s,running);
    }
    void refresh(const Session &s,bool running){
        put(length,span(s.to-s.from));line->set(s);
        const int n=int(s.events.size());
        put(chip,running?QStringLiteral("Идёт сейчас"):n?problems(n):QStringLiteral("Без проблем"));tone(chip,running?"live":n?"warn":"good");
        auto lost=[](QLabel *l,qint64 part,qint64 all){put(l,part?QString::number(part)+"  •  "+share(part,all):QStringLiteral("0"));tone(l,part*100>=all&&part?"warn":"");};
        lost(values[0],s.lagged,s.frames);lost(values[1],s.skipped,s.encoded);
        if(s.sent)lost(values[2],s.dropped,s.sent);else put(values[2],QStringLiteral("—"));
        put(values[3],s.least>0?QString::number(s.least,'f',1):QStringLiteral("—"));
        for(int i=0;i<costs.size()&&i<n;++i)put(costs[i],QStringLiteral("Потеряно кадров: %1   •   длилось %2 с").arg(s.events[i].lost).arg(qMax<qint64>(1,(s.events[i].to-s.events[i].from)/1000)));
        QStringList more;
        if(s.peak>0)more<<QStringLiteral("Память Studio: до %1 МБ").arg(qRound(s.peak));
        if(s.saving>0)more<<QStringLiteral("Автопилот снижал нагрузку: ")+span(s.saving);
        put(saving,more.join(QStringLiteral("   •   ")));
    }
};
struct Box:QWidget {
    QFrame *hero=new QFrame;
    QLabel *sign=label("LoadSign"),*heading=label("LoadHead",{},true),*tip=label("LoadTip",{},true),*empty=label("LoadMuted",QStringLiteral("Отчётов пока нет. Первый появится после записи или эфира."),true);
    QVBoxLayout *cards=new QVBoxLayout;
    QList<QPair<QString,Card *>> made;
    QPushButton *copy=new QPushButton(QStringLiteral("Скопировать отчёт"));
    QString text;                                            // the same reports as plain text
    Box(){
        auto *outer=new QVBoxLayout(this);outer->setContentsMargins(0,0,0,0);
        auto *scroll=new QScrollArea;scroll->setWidgetResizable(true);scroll->setFrameShape(QFrame::NoFrame);scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        auto *list=new QWidget;list->setObjectName("LoadList");auto *column=new QVBoxLayout(list);column->setContentsMargins(0,0,6,0);column->setSpacing(12);
        scroll->setWidget(list);outer->addWidget(scroll);
        hero->setObjectName("LoadHero");auto *row=new QHBoxLayout(hero);row->setContentsMargins(16,14,16,14);row->setSpacing(14);
        sign->setFixedSize(40,40);sign->setAlignment(Qt::AlignCenter);row->addWidget(sign,0,Qt::AlignTop);
        auto *words=new QVBoxLayout;words->setSpacing(4);words->addWidget(heading);words->addWidget(tip);row->addLayout(words,1);
        column->addWidget(hero);
        auto *top=new QHBoxLayout;top->addWidget(label("LoadHead",QStringLiteral("Записи и эфиры")));top->addStretch();top->addWidget(copy);
        column->addLayout(top);column->addWidget(empty);
        cards->setSpacing(12);column->addLayout(cards);column->addStretch();
        connect(copy,&QPushButton::clicked,this,[this](){
            QGuiApplication::clipboard()->setText(text);copy->setText(QStringLiteral("Скопировано"));
            QTimer::singleShot(1500,copy,[this](){copy->setText(QStringLiteral("Скопировать отчёт"));});
        });
    }
    void show(const Guard &guard,const QList<Session> &old){
        const auto *now=guard.trouble();const bool active=guard.active();
        const char *state=now?"warn":active?"good":"off";
        tone(hero,state);tone(sign,state);put(sign,now?QStringLiteral("!"):active?QStringLiteral("✓"):QStringLiteral("●"));
        put(heading,now?title(*now):active?QStringLiteral("Всё в порядке, кадры не теряются"):QStringLiteral("Запись и эфир не идут"));
        put(tip,now?advice(*now):active?QStringLiteral("Если начнутся потери, здесь появятся причина и совет."):QStringLiteral("Здесь видно, почему терялись кадры и что с этим сделать. Хранятся последние 5 записей и эфиров."));
        QList<QPair<const Session *,bool>> want;
        if(active)want<<qMakePair(&guard.session,true);
        for(const auto &s:old)if(want.size()<5)want<<qMakePair(&s,false);
        QStringList keys,plain;
        for(const auto &w:want){keys<<Card::key(*w.first,w.second);plain<<report(*w.first,w.second);}
        text=plain.join("\n\n");empty->setVisible(want.isEmpty());copy->setEnabled(!want.isEmpty());
        QList<QPair<QString,Card *>> next;
        for(int i=0;i<want.size();++i){
            Card *card=nullptr;
            for(auto &m:made)if(m.second&&m.first==keys[i]){card=m.second;m.second=nullptr;break;}
            if(card)card->refresh(*want[i].first,want[i].second);
            else card=new Card(*want[i].first,want[i].second,i==0);
            next<<qMakePair(keys[i],card);
        }
        for(auto &m:made)if(m.second){m.second->hide();m.second->deleteLater();}
        for(int i=0;i<next.size();++i)if(cards->indexOf(next[i].second)!=i){cards->removeWidget(next[i].second);cards->insertWidget(i,next[i].second);}
        made=next;
    }
};
}
