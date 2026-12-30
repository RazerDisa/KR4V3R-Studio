// The whole donation overlay: goal page, top donors page, popup and confetti.
// Pure QPainter code. Each source owns one View and calls frame() from its own worker thread.
namespace StudioDonate {
static QString money(double amount,const QString &currency){
    static const QHash<QString,QString> signs{{"RUB",QStringLiteral("₽")},{"USD","$"},{"EUR",QStringLiteral("€")},{"KZT",QStringLiteral("₸")},
        {"UAH",QStringLiteral("₴")},{"BYN","Br"},{"TRY",QStringLiteral("₺")},{"PLN",QStringLiteral("zł")},{"BRL","R$"}};
    auto digits=QString::number(qRound64(amount));
    for(qsizetype i=digits.size()-3;i>(digits.startsWith('-')?1:0);i-=3)digits.insert(i,QChar(0xa0));
    return digits+QChar(0xa0)+signs.value(currency,currency);
}
class View {
    std::function<StudioDesigns::Design(const QString &)> load;
    StudioDesigns::Design current;         // the only unpacked one
    QString chosen;
    bool picked=false;
    StudioDesigns::Clock clock;
    QJsonObject row;
    QString record;
    double shownPart=0,shownTotal=0,fromPart=0,fromTotal=0,toPart=0,toTotal=0,moveAt=-100,moveTime=1;
    double toastAt=-100,partyAt=-100,testUntil=0,testAmount=0,pageAt=0,turnAt=-100;
    qint64 seen=-1;
    bool top=false,ready=false;
    QString toastText,toastName;
    QHash<QString,QImage> images;
    int width=0,height=0;
    double unit=1;

    QFont font(double size,int weight) const {
        QFont f(QStringLiteral("Segoe UI"));
        f.setPixelSize(qMax(1,qRound(size*unit)));f.setWeight(QFont::Weight(weight));return f;
    }
    void label(QPainter &p,const QRectF &box,int flags,const QString &text,const QColor &tint) const {
        for(const auto &shift:{QPointF(0,.5*unit),QPointF(.25*unit,.25*unit),QPointF(-.25*unit,.25*unit)}){
            p.setPen(QColor(0,0,0,tint.alpha()*150/255));p.drawText(box.translated(shift),flags,text);
        }
        p.setPen(tint);p.drawText(box,flags,text);
    }
    void neon(QPainter &p,QRectF box,double part,double now) const {
        const double h=qBound(24.,14*unit,qMax(24.,box.height()));
        box=QRectF(box.x(),box.center().y()-h/2,box.width(),h).adjusted(unit,unit,-unit,-unit);
        const double r=box.height()/2;
        for(int i=3;i>0;--i){
            p.setPen(QPen(QColor(124,77,255,38),i*1.6*unit));p.setBrush(Qt::NoBrush);
            p.drawRoundedRect(box,r,r);
        }
        QPainterPath inside;inside.addRoundedRect(box,r,r);
        p.fillPath(inside,QColor(0,0,0,128));
        p.save();p.setClipPath(inside,Qt::IntersectClip);
        if(part>0){
            const QRectF fill(box.x(),box.y(),qMax(box.height(),box.width()*part),box.height());
            QLinearGradient hue(fill.x()-fill.width()*2*std::fmod(now/4,1.),0,fill.x()+fill.width()*2*(1-std::fmod(now/4,1.)),0);
            hue.setSpread(QGradient::RepeatSpread);
            hue.setColorAt(0,QColor("#00e5ff"));hue.setColorAt(.33,QColor("#7c4dff"));hue.setColorAt(.66,QColor("#ff4081"));hue.setColorAt(1,QColor("#00e5ff"));
            QPainterPath shape;shape.addRoundedRect(fill,r,r);
            p.fillPath(shape,hue);
            const double x=fill.x()+fill.width()*(-.5+2*std::fmod(now/2.2,1.));
            QLinearGradient shine(x,0,x+fill.width()*.35,0);
            shine.setColorAt(0,QColor(255,255,255,0));shine.setColorAt(.5,QColor(255,255,255,140));shine.setColorAt(1,QColor(255,255,255,0));
            p.fillPath(shape,shine);
        }
        for(const double k:{.25,.5,.75})p.fillRect(QRectF(box.x()+box.width()*k,box.y()+box.height()*.15,2,box.height()*.7),QColor(255,255,255,90));
        p.restore();
        p.setBrush(Qt::NoBrush);p.setPen(QPen(QColor(255,255,255,217),.6*unit));p.drawRoundedRect(box,r,r);
    }
    QImage picture(const QString &file,bool gray){
        const auto key=(gray?"g|":"|")+file;
        const auto it=images.constFind(key);
        if(it!=images.constEnd())return *it;
        if(images.size()>8)images.clear();
        QImageReader reader(file);
        reader.setAutoTransform(true);
        const auto size=reader.size();
        if(size.isValid()&&(size.width()>1600||size.height()>1600))reader.setScaledSize(size.scaled(1600,1600,Qt::KeepAspectRatio));
        auto image=reader.read().convertToFormat(QImage::Format_ARGB32_Premultiplied);
        if(gray)for(int y=0;y<image.height();++y){
            auto *line=reinterpret_cast<QRgb *>(image.scanLine(y));
            for(int x=0;x<image.width();++x){const int v=qGray(line[x])*45/100;line[x]=qRgba(v,v,v,qAlpha(line[x]));}
        }
        images.insert(key,image);return image;
    }
    void custom(QPainter &p,const QRectF &area,const QJsonObject &d,double part,double now){
        const auto full=picture(d.value("full").toString(),false);
        if(full.isNull())return;
        const auto emptyFile=d.value("empty").toString();
        const auto empty=picture(emptyFile.isEmpty()?d.value("full").toString():emptyFile,emptyFile.isEmpty());
        const auto fit=[&](const QSize &s){const auto z=QSizeF(s).scaled(area.size(),Qt::KeepAspectRatio);return QRectF(area.center()-QPointF(z.width()/2,z.height()/2),z);};
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        const auto box=fit(full.size());
        if(!empty.isNull()){p.save();if(emptyFile.isEmpty())p.setOpacity(p.opacity()*.85);p.drawImage(fit(empty.size()),empty);p.restore();}
        const auto way=d.value("direction").toString();
        QPainterPath open;
        if(part>=1)open.addRect(box);
        else if(way=="radial"){
            const double r=std::hypot(box.width(),box.height());
            open.moveTo(box.center());open.arcTo(QRectF(box.center()-QPointF(r,r),QSizeF(2*r,2*r)),90,-360*part);open.closeSubpath();
        }else if(way=="right")open.addRect(QRectF(box.x(),box.y(),box.width()*part,box.height()));
        else if(way=="left")open.addRect(QRectF(box.right()-box.width()*part,box.y(),box.width()*part,box.height()));
        else if(way=="center")open.addRect(QRectF(box.center().x()-box.width()*part/2,box.y(),box.width()*part,box.height()));
        else if(way=="down")open.addRect(QRectF(box.x(),box.y(),box.width(),box.height()*part));
        else open.addRect(QRectF(box.x(),box.bottom()-box.height()*part,box.width(),box.height()*part));
        p.save();p.setClipPath(open,Qt::IntersectClip);p.drawImage(box,full);
        if(part>=1){p.setOpacity(p.opacity()*(.12+.12*std::sin(now*4)));p.setCompositionMode(QPainter::CompositionMode_Plus);p.drawImage(box,full);}
        p.restore();
    }
    static bool shown(const QJsonObject &options,const char *key,bool fallback=true){return options.value(QLatin1String(key)).toBool(fallback);}
    void goalPage(QPainter &p,double now){
        const auto options=row.value("options").toObject();
        const auto currency=row.value("currency").toString();
        QColor tint(options.value("textColor").toString());if(!tint.isValid())tint=Qt::white;
        const auto wanted=row.value("design").toString();
        const auto own=row.value("custom").toObject();
        const auto name=wanted+(own.isEmpty()?"":"/own");
        if(!picked||name!=chosen){
            picked=true;chosen=name;current=load(wanted);
            if(current.id.isEmpty()&&own.isEmpty())current=load("jug");
        }
        const StudioDesigns::Design *design=current.id.isEmpty()?nullptr:&current;
        const bool side=own.isEmpty()?design&&design->row:own.value("layout")!="column";
        const double pad=3*unit;
        QRectF stage(pad,pad,width-2*pad,height-2*pad),art=stage;
        const auto title=shown(options,"showTitle")?row.value("title").toString():QString();
        const auto amount=shown(options,"showAmount")?money(shownTotal,currency):QString();
        const auto target=amount.isEmpty()?QString():QStringLiteral("/ ")+money(row.value("target").toDouble(),currency);
        const auto percent=shown(options,"showPercent")?QString::number(int(std::floor(shownTotal/qMax(1.,row.value("target").toDouble())*100+1e-9)))+'%':QString();
        QStringList parts;
        if(shown(options,"showBreakdown",false))for(const auto entry:row.value("breakdown").toArray())
            parts<<entry.toObject().value("title").toString()+": "+money(entry.toObject().value("amount").toDouble(),currency);
        auto pills=[&](double x,double y,double limit){
            p.setFont(font(3.2,QFont::Medium));
            double left=x;
            for(const auto &text:parts){
                const double w=p.fontMetrics().horizontalAdvance(text)+3.2*unit,h=p.fontMetrics().height()+.8*unit;
                if(left>x&&left+w>limit){left=x;y+=h+.8*unit;}
                p.setPen(Qt::NoPen);p.setBrush(QColor(0,0,0,115));p.drawRoundedRect(QRectF(left,y,w,h),h/2,h/2);
                p.setPen(tint);p.drawText(QRectF(left,y,w,h),Qt::AlignCenter,text);
                left+=w+.8*unit;
            }
        };
        const QColor faded(tint.red(),tint.green(),tint.blue(),190);
        if(side){
            double ratio=1;
            if(own.isEmpty())ratio=design->box.width()/design->box.height();
            else{const auto image=picture(own.value("full").toString(),false);if(!image.isNull())ratio=double(image.width())/image.height();}
            const bool words=!title.isEmpty()||!amount.isEmpty()||!percent.isEmpty()||!parts.isEmpty();
            art.setWidth(qMin(stage.height()*ratio,words?stage.width()*.55:stage.width()));
            const double x=art.right()+4*unit,w=stage.right()-x;
            if(words&&w>10){
                auto wrapped=font(8,QFont::ExtraBold);
                QRectF titleBox;
                for(;;wrapped.setPixelSize(wrapped.pixelSize()-1)){
                    titleBox=QFontMetricsF(wrapped).boundingRect(QRectF(0,0,w,1000),Qt::TextWordWrap,title);
                    if(wrapped.pixelSize()<=4*unit||wrapped.pixelSize()<9||(titleBox.height()<=30*unit&&titleBox.width()<=w))break;
                }
                auto line=font(6.5,QFont::Bold);
                while(line.pixelSize()>8&&QFontMetricsF(line).horizontalAdvance(amount+' '+target)>w)line.setPixelSize(line.pixelSize()-1);
                const double gap=1.2*unit,ht=title.isEmpty()?0:qMin(titleBox.height(),34*unit),ha=amount.isEmpty()?0:QFontMetricsF(line).height();
                const double hp=percent.isEmpty()?0:QFontMetricsF(font(7,QFont::ExtraBold)).height(),hb=parts.isEmpty()?0:6*unit;
                double y=stage.center().y()-(ht+ha+hp+hb+3*gap)/2;
                if(ht>0){p.setFont(wrapped);label(p,QRectF(x,y,w,ht),Qt::TextWordWrap|Qt::AlignLeft|Qt::AlignVCenter,title,tint);y+=ht+gap;}
                if(ha>0){
                    p.setFont(line);label(p,QRectF(x,y,w,ha),Qt::AlignLeft|Qt::AlignVCenter,amount,tint);
                    const double shift=QFontMetricsF(line).horizontalAdvance(amount+' ');
                    label(p,QRectF(x+shift,y,w-shift+4,ha),Qt::AlignLeft|Qt::AlignVCenter,target,faded);y+=ha+gap;
                }
                if(hp>0){p.setFont(font(7,QFont::ExtraBold));label(p,QRectF(x,y,w,hp),Qt::AlignLeft|Qt::AlignVCenter,percent,QColor("#ffd54f"));y+=hp+gap;}
                if(hb>0)pills(x,y,stage.right());
            }
        }else{
            auto minor=font(6,QFont::Bold);
            const double right=QFontMetricsF(minor).horizontalAdvance(amount+' '+target)+(percent.isEmpty()?0:3*unit+QFontMetricsF(minor).horizontalAdvance(percent));
            const double lineHeight=QFontMetricsF(font(7,QFont::ExtraBold)).height();
            double y=stage.y();
            if(!title.isEmpty()||!amount.isEmpty()||!percent.isEmpty()){
                p.setFont(font(7,QFont::ExtraBold));
                const bool stacked=!title.isEmpty()&&right+p.fontMetrics().horizontalAdvance(title)+3*unit>stage.width()&&stage.width()-right<stage.width()*.4;
                const double room=stacked?stage.width():stage.width()-right-3*unit;
                label(p,QRectF(stage.x(),y,room,lineHeight),Qt::AlignLeft|Qt::AlignVCenter,p.fontMetrics().elidedText(title,Qt::ElideRight,int(room)),tint);
                if(stacked)y+=lineHeight;
                p.setFont(minor);
                double x=stage.right()-right;
                const QFontMetricsF metric(minor);
                if(!amount.isEmpty()){
                    label(p,QRectF(x,y,right,lineHeight),Qt::AlignLeft|Qt::AlignVCenter,amount,tint);x+=metric.horizontalAdvance(amount+' ');
                    label(p,QRectF(x,y,right,lineHeight),Qt::AlignLeft|Qt::AlignVCenter,target,faded);x+=metric.horizontalAdvance(target)+3*unit;
                }
                if(!percent.isEmpty())label(p,QRectF(x,y,right,lineHeight),Qt::AlignLeft|Qt::AlignVCenter,percent,QColor("#ffd54f"));
                y+=lineHeight+unit;
            }
            if(!parts.isEmpty()){pills(stage.x(),y,stage.right());y+=6*unit;}
            art.setTop(qMin(y,stage.bottom()-10));
        }
        p.save();
        const double pulse=now-toastAt;
        if(pulse<.6){const double k=1+.06*std::sin(pulse/.6*M_PI);p.translate(art.center());p.scale(k,k);p.translate(-art.center());}
        if(!own.isEmpty())custom(p,art,own,shownPart,now);
        else if(design&&design->id=="classic")neon(p,art,shownPart,now);
        else if(design)StudioDesigns::Painter(*design,p,shownPart,now,clock).run(art);
        p.restore();
    }
    void topPage(QPainter &p,double now){
        const auto options=row.value("options").toObject();
        QColor tint(options.value("textColor").toString());if(!tint.isValid())tint=Qt::white;
        const QRectF stage(4*unit,3*unit,width-8*unit,height-6*unit);
        p.setFont(font(8,QFont::ExtraBold));
        const auto heading=QStringLiteral("🏆 Топ донатеров");
        const double h=p.fontMetrics().height(),used=p.fontMetrics().horizontalAdvance(heading)+3*unit;
        label(p,QRectF(stage.x(),stage.y(),stage.width(),h),Qt::AlignLeft|Qt::AlignVCenter,heading,tint);
        p.setFont(font(4.4,QFont::Medium));
        const auto scope=options.value("topScope")=="all"?QStringLiteral("по всем сборам"):row.value("title").toString();
        if(stage.width()-used>20)label(p,QRectF(stage.x()+used,stage.y(),stage.width()-used,h),Qt::AlignRight|Qt::AlignVCenter,p.fontMetrics().elidedText(scope,Qt::ElideRight,int(stage.width()-used)),QColor(tint.red(),tint.green(),tint.blue(),204));
        const auto people=row.value("top").toArray();
        const double gap=1.4*unit,first=stage.y()+h+1.6*unit;
        const int count=qMax(1,int(people.size()));
        const double each=qMin(15*unit,(stage.bottom()-first-gap*(count-1))/count);
        const double best=qMax(1.,people.isEmpty()?1:people.at(0).toObject().value("amount").toDouble());
        static const QHash<QString,QColor> dots{{"donationalerts",QColor("#f57c00")},{"donatepay",QColor("#1e88e5")},{"donatex",QColor("#ab47bc")}};
        for(int i=0;i<count;++i){
            const double age=now-turnAt-.35-i*.12,k=qBound(0.,age/.6,1.),slide=1-std::pow(1-k,3);
            const QRectF box(stage.x()+(1-slide)*stage.width()*.12,first+i*(each+gap),stage.width(),each);
            p.save();p.setOpacity(p.opacity()*slide);
            QPainterPath shape;shape.addRoundedRect(box,2.4*unit,2.4*unit);
            p.fillPath(shape,QColor(10,10,25,140));
            if(people.isEmpty()){
                p.setFont(font(6,QFont::Bold));label(p,box.adjusted(2.6*unit,0,0,0),Qt::AlignLeft|Qt::AlignVCenter,QStringLiteral("Пока нет донатов"),tint);
                p.restore();break;
            }
            const auto person=people.at(i).toObject();
            const double grow=qBound(0.,(age-.25)/1.1,1.);
            QRectF bar=box;bar.setWidth(box.width()*qMax(.06,person.value("amount").toDouble()/best)*(1-std::pow(1-grow,2)));
            QLinearGradient ramp(bar.topLeft(),bar.topRight());
            ramp.setColorAt(0,QColor(124,77,255,140));ramp.setColorAt(1,QColor(255,64,129,140));
            p.save();p.setClipPath(shape,Qt::IntersectClip);p.fillRect(bar,ramp);p.restore();
            if(!i){p.setBrush(Qt::NoBrush);p.setPen(QPen(QColor(255,213,79,204),.5*unit));p.drawPath(shape);}
            auto text=font(6,QFont::Bold);text.setPixelSize(qMax(1,qMin(text.pixelSize(),int(each*.62))));p.setFont(text);
            double x=box.x()+2.6*unit;
            static const QStringList medals{QStringLiteral("🥇"),QStringLiteral("🥈"),QStringLiteral("🥉")};
            label(p,QRectF(x,box.y(),7*unit,each),Qt::AlignCenter,i<3?medals.at(i):QString::number(i+1),tint);x+=9.4*unit;
            const auto sum=money(person.value("amount").toDouble(),row.value("currency").toString());
            const double sumWidth=p.fontMetrics().horizontalAdvance(sum)+unit;
            label(p,QRectF(box.right()-2.6*unit-sumWidth,box.y(),sumWidth,each),Qt::AlignRight|Qt::AlignVCenter,sum,QColor("#ffd54f"));
            const auto services=person.value("services").toArray();
            double dot=box.right()-2.6*unit-sumWidth-2.4*unit-services.size()*3*unit;
            const double room=dot-x-2*unit;
            for(const auto service:services){
                p.setPen(QPen(QColor(255,255,255,153),.3*unit));p.setBrush(dots.value(service.toString(),QColor("#90a4ae")));
                p.drawEllipse(QPointF(dot+1.1*unit,box.center().y()),1.1*unit,1.1*unit);dot+=3*unit;
            }
            if(room>10)label(p,QRectF(x,box.y(),room,each),Qt::AlignLeft|Qt::AlignVCenter,p.fontMetrics().elidedText(person.value("name").toString(),Qt::ElideRight,int(room)),tint);
            p.restore();
        }
    }
    void aim(double part,double total,double now,double time){
        if(ready&&qFuzzyCompare(1+part,1+toPart)&&qFuzzyCompare(1+total,1+toTotal))return;
        fromPart=shownPart;fromTotal=shownTotal;toPart=part;toTotal=total;moveAt=now;moveTime=time;
    }
public:
    explicit View(std::function<StudioDesigns::Design(const QString &)> source):load(std::move(source)){}
    // mode: auto, bar or top. next is the latest snapshot of the goal.
    void frame(QPainter &p,QSize size,const QJsonObject &next,const QString &mode,double now){
        width=size.width();height=size.height();unit=qMin(width,height)/100.;
        const auto id=next.value("id").toString();
        if(id!=record){record=id;seen=-1;ready=false;shownPart=shownTotal=toPart=toTotal=0;testUntil=0;top=false;pageAt=now;images.clear();}
        if(next.value("designStamp")!=row.value("designStamp"))images.clear();
        const auto event=next.value("event").toObject();
        const auto serial=event.value("seq").toInteger();
        const bool fresh=seen>=0&&serial>seen;
        const bool finished=toPart>=1;
        seen=serial;row=next;
        if(id.isEmpty())return;
        const auto options=row.value("options").toObject();
        const double target=qMax(1.,row.value("target").toDouble());
        if(fresh){
            if(event.value("test").toBool()){testAmount=event.value("amount").toDouble();testUntil=now+6;}
            if(shown(options,"showLastDonation")){toastText='+'+money(event.value("amount").toDouble(),row.value("currency").toString());toastName=event.value("name").toString().left(40);}
            else toastText.clear();
            toastAt=now;
            if(top&&mode!="top"){top=false;turnAt=now;}
            pageAt=now;
        }
        const double total=row.value("total").toDouble()+(now<testUntil?testAmount:0);
        aim(qBound(0.,total/target,1.),total,now,fresh?2.2:.9);
        if(fresh&&!finished&&toPart>=1)partyAt=now+1.5;
        ready=true;
        const double k=qBound(0.,(now-moveAt)/moveTime,1.),e=1-std::pow(1-k,3);
        shownPart=fromPart+(toPart-fromPart)*e;shownTotal=fromTotal+(toTotal-fromTotal)*e;
        const bool turning=shown(options,"showTop")&&!row.value("top").toArray().isEmpty();
        if(mode=="top"||mode=="bar"){if(top!=(mode=="top")){top=mode=="top";turnAt=now-1;}}
        else if(!turning){if(top){top=false;turnAt=now;}pageAt=now;}
        else if(now-pageAt>=qBound(10,options.value("topInterval").toInt(60),600)){top=!top;turnAt=now;pageAt=now;}
        p.setRenderHints(QPainter::Antialiasing|QPainter::TextAntialiasing|QPainter::SmoothPixmapTransform);
        auto page=[&](bool people){if(people)topPage(p,now);else goalPage(p,now);};
        const double turn=now-turnAt;
        if(turn<1&&turn>=0&&mode=="auto"){
            // The old page swings away around its left edge, the new one comes forward.
            const double ahead=1-std::pow(1-turn,2);
            p.save();p.setOpacity(.3+.7*ahead);p.translate(width/2.,height/2.);p.scale(.94+.06*ahead,.94+.06*ahead);p.translate(-width/2.,-height/2.);page(top);p.restore();
            const double angle=115*turn*turn*(3-2*turn);
            if(angle<88){
                QImage sheet(size,QImage::Format_ARGB32_Premultiplied);sheet.fill(Qt::transparent);
                {QPainter inner(&sheet);inner.setRenderHints(p.renderHints());const double keep=turnAt;turnAt=now-100;
                 if(top)goalPage(inner,now);else topPage(inner,now);
                 turnAt=keep;}
                p.save();p.translate(0,height/2.);p.setTransform(QTransform().rotate(-angle,Qt::YAxis),true);p.translate(0,-height/2.);
                p.drawImage(0,0,sheet);p.restore();
            }
        }else page(top);
        const double toast=now-toastAt;
        if(!toastText.isEmpty()&&toast<5.35){
            const double in=qBound(0.,toast/.35,1.),out=qBound(0.,(5.35-toast)/.35,1.),alpha=qMin(in,out);
            const auto big=font(4.5,QFont::ExtraBold),thin=font(3.1,QFont::Medium);
            const double a=QFontMetricsF(big).horizontalAdvance(toastText),h=QFontMetricsF(big).height()+2.4*unit;
            const auto name=QFontMetricsF(thin).elidedText(toastName,Qt::ElideRight,qMax(20.,width-a-12*unit));
            const double b=name.isEmpty()?0:QFontMetricsF(thin).horizontalAdvance(name)+2*unit;
            const QRectF box(width-3*unit-(a+b+4.8*unit),3*unit-(1-alpha)*20,a+b+4.8*unit,h);
            p.save();p.setOpacity(alpha);
            QLinearGradient ramp(box.topLeft(),box.bottomRight());ramp.setColorAt(0,QColor("#ff4081"));ramp.setColorAt(1,QColor("#7c4dff"));
            p.setPen(Qt::NoPen);p.setBrush(QColor(0,0,0,70));p.drawRoundedRect(box.translated(0,.8*unit),2*unit,2*unit);
            p.setBrush(ramp);p.drawRoundedRect(box,2*unit,2*unit);
            p.setPen(Qt::white);p.setFont(big);p.drawText(box.adjusted(2.4*unit,0,0,0),Qt::AlignLeft|Qt::AlignVCenter,toastText);
            p.setPen(QColor(255,255,255,217));p.setFont(thin);p.drawText(box.adjusted(2.4*unit+a+2*unit,0,0,0),Qt::AlignLeft|Qt::AlignVCenter,name);
            p.restore();
        }
        const double party=now-partyAt;
        if(party>=0&&party<6){
            static const QList<QColor> tones{QColor("#ff4081"),QColor("#7c4dff"),QColor("#00e5ff"),QColor("#ffd54f"),QColor("#69f0ae"),QColor("#ff6e40")};
            QRandomGenerator dice(quint32(qRound64(partyAt*10)));
            for(int i=0;i<90;++i){
                const double x=dice.bounded(1.)*width,time=2.5+dice.bounded(2.5),delay=dice.bounded(.8);
                const bool disc=dice.bounded(2);
                const double t=(party-delay)/time;
                if(t<0||t>1)continue;
                p.save();p.translate(x,-20+t*height*1.15);p.rotate(720*t);
                p.setPen(Qt::NoPen);p.setBrush(tones.at(i%tones.size()));
                const QRectF piece(-.8*unit,-1.3*unit,1.6*unit,2.6*unit);
                if(disc)p.drawEllipse(piece);else p.drawRect(piece);
                p.restore();
            }
        }
    }
};
}
