// Donate Goal designs without a browser. Data is exported by native/designs/export.cjs;
// this file only paints it, so any thread that owns the target QImage may use it.
namespace StudioDesigns {
struct Track {
    QString fixed;
    QList<QPair<int,QString>> steps;
    static QString blend(const QString &a,const QString &b,double t){
        if(a==b||t<=0)return a;
        static const QRegularExpression number(QStringLiteral("-?[0-9]*\\.?[0-9]+(?:e-?[0-9]+)?"));
        QString out;
        auto left=number.globalMatch(a),right=number.globalMatch(b);
        qsizetype at=0,bt=0;
        while(left.hasNext()&&right.hasNext()){
            const auto x=left.next(),y=right.next();
            const auto gap=a.mid(at,x.capturedStart()-at);
            if(gap!=b.mid(bt,y.capturedStart()-bt))return a;
            const double v=x.captured().toDouble();
            out+=gap+QString::number(v+(y.captured().toDouble()-v)*t,'f',3);
            at=x.capturedEnd();bt=y.capturedEnd();
        }
        if(left.hasNext()||right.hasNext()||a.mid(at)!=b.mid(bt))return a;
        return out+a.mid(at);
    }
    QString at(double percent,bool smooth) const {
        if(steps.isEmpty())return fixed;
        const int step=int(percent);
        qsizetype i=-1;
        while(i+1<steps.size()&&steps.at(i+1).first<=step)++i;
        if(i<0)return {};
        const auto &now=steps.at(i).second;
        if(smooth&&i+1<steps.size()&&steps.at(i+1).first==step+1)return blend(now,steps.at(i+1).second,percent-step);
        return now;
    }
};
struct Node {
    QString tag,id,css;
    int parent=-1,from=0,to=1000;
    double delay=0,time=0;
    QPointF origin;
    QHash<QString,Track> attributes;
    QList<int> children;
};
struct Design {
    QString id,name;
    bool row=false;
    QRectF box;
    QList<Node> nodes;
    QHash<QString,int> ids;
};
static QList<Design> parse(const QByteArray &json){
    QList<Design> list;
    for(const auto value:QJsonDocument::fromJson(json).array()){
        const auto source=value.toObject();
        Design d;
        d.id=source.value("id").toString();d.name=source.value("name").toString();d.row=source.value("layout")=="row";
        const auto box=source.value("box").toArray();
        if(box.size()==4)d.box=QRectF(box.at(0).toDouble(),box.at(1).toDouble(),box.at(2).toDouble(),box.at(3).toDouble());
        for(const auto entry:source.value("nodes").toArray()){
            const auto raw=entry.toObject();
            Node n;
            n.tag=raw.value("t").toString();n.id=raw.value("id").toString();n.css=raw.value("c").toString();
            n.parent=raw.value("p").toInt(-1);n.from=raw.value("from").toInt(0);n.to=raw.value("to").toInt(1000);
            n.delay=raw.value("delay").toDouble();n.time=raw.value("time").toDouble();
            const auto origin=raw.value("o").toArray();
            if(origin.size()==2)n.origin=QPointF(origin.at(0).toDouble(),origin.at(1).toDouble());
            const auto attributes=raw.value("a").toObject();
            for(auto it=attributes.begin();it!=attributes.end();++it){
                Track track;
                if(it.value().isString())track.fixed=it.value().toString();
                else for(const auto step:it.value().toArray())track.steps.append({step.toArray().at(0).toInt(),step.toArray().at(1).toString()});
                n.attributes.insert(it.key(),track);
            }
            const int index=int(d.nodes.size());
            if(!n.id.isEmpty())d.ids.insert(n.id,index);
            d.nodes.append(n);
            if(n.parent>=0&&n.parent<index)d.nodes[n.parent].children.append(index);
        }
        list.append(d);
    }
    return list;
}
static QColor color(const QString &text){
    static const QRegularExpression rgba(QStringLiteral("^rgba?\\(([^)]*)\\)$"));
    const auto hit=rgba.match(text);
    if(!hit.hasMatch())return QColor(text);
    const auto part=hit.captured(1).split(',');
    if(part.size()<3)return {};
    QColor c(part.at(0).trimmed().toInt(),part.at(1).trimmed().toInt(),part.at(2).trimmed().toInt());
    if(part.size()>3)c.setAlphaF(float(qBound(0.,part.at(3).trimmed().toDouble(),1.)));
    return c;
}
static QList<double> numbers(const QString &text){
    static const QRegularExpression number(QStringLiteral("-?[0-9]*\\.?[0-9]+(?:e-?[0-9]+)?"));
    QList<double> out;
    for(auto it=number.globalMatch(text);it.hasNext();)out.append(it.next().captured().toDouble());
    return out;
}
static QTransform transform(const QString &text){
    static const QRegularExpression step(QStringLiteral("(translate|scale|rotate)\\(([^)]*)\\)"));
    QTransform out;
    for(auto it=step.globalMatch(text);it.hasNext();){
        const auto hit=it.next();
        const auto v=numbers(hit.captured(2));
        if(v.isEmpty())continue;
        const auto kind=hit.captured(1);
        if(kind=="translate")out.translate(v.at(0),v.size()>1?v.at(1):0);
        else if(kind=="scale")out.scale(v.at(0),v.size()>1?v.at(1):v.at(0));
        else if(v.size()==3){out.translate(v.at(1),v.at(2));out.rotate(v.at(0));out.translate(-v.at(1),-v.at(2));}
        else out.rotate(v.at(0));
    }
    return out;
}
// Elliptic arc from the SVG specification, appendix B.2.4.
static void arc(QPainterPath &path,double rx,double ry,double tilt,bool large,bool sweep,QPointF to){
    const QPointF from=path.currentPosition();
    rx=std::abs(rx);ry=std::abs(ry);
    if(from==to)return;
    if(rx==0||ry==0){path.lineTo(to);return;}
    QTransform turn;turn.rotate(-tilt);
    const QPointF half=turn.map((from-to)/2);
    const double excess=half.x()*half.x()/(rx*rx)+half.y()*half.y()/(ry*ry);
    if(excess>1){rx*=std::sqrt(excess);ry*=std::sqrt(excess);}
    const double below=rx*rx*half.y()*half.y()+ry*ry*half.x()*half.x();
    double k=below>0?std::sqrt(qMax(0.,(rx*rx*ry*ry-below)/below)):0;
    if(large==sweep)k=-k;
    const QPointF middle(k*rx*half.y()/ry,-k*ry*half.x()/rx);
    QTransform back;back.rotate(tilt);
    const QPointF center=back.map(middle)+(from+to)/2;
    const double start=std::atan2((half.y()-middle.y())/ry,(half.x()-middle.x())/rx);
    double span=std::atan2((-half.y()-middle.y())/ry,(-half.x()-middle.x())/rx)-start;
    const double full=2*M_PI;
    if(sweep&&span<0)span+=full;
    if(!sweep&&span>0)span-=full;
    const int parts=qMax(1,int(std::ceil(std::abs(span)/(M_PI/2)-1e-9)));
    const double delta=span/parts,weight=4./3.*std::tan(delta/4);
    double angle=start;
    auto place=[&](double x,double y){return back.map(QPointF(x*rx,y*ry))+center;};
    for(int i=0;i<parts;++i,angle+=delta){
        const double c0=std::cos(angle),s0=std::sin(angle),c1=std::cos(angle+delta),s1=std::sin(angle+delta);
        path.cubicTo(place(c0-weight*s0,s0+weight*c0),place(c1+weight*s1,s1-weight*c1),i==parts-1?to:place(c1,s1));
    }
}
static QPainterPath outline(const QString &text){
    static const QRegularExpression token(QStringLiteral("([MmLlHhVvCcQqTtAaZz])|(-?[0-9]*\\.?[0-9]+(?:e-?[0-9]+)?)"));
    QPainterPath path;
    QList<double> v;
    QChar command;
    QPointF control;
    auto run=[&](){
        const bool relative=command.isLower();
        const char kind=command.toUpper().toLatin1();
        const int need=kind=='C'?6:kind=='Q'?4:kind=='A'?7:kind=='H'||kind=='V'?1:2;
        if(kind=='Z'){path.closeSubpath();return;}
        for(qsizetype i=0;i+need<=v.size();i+=need){
            const QPointF here=path.currentPosition(),base=relative?here:QPointF();
            auto point=[&](int n){return base+QPointF(v.at(i+n),v.at(i+n+1));};
            QPointF next=here;
            if(kind=='M'&&i==0)path.moveTo(point(0));
            else if(kind=='M'||kind=='L')path.lineTo(point(0));
            else if(kind=='H')path.lineTo(base.x()+v.at(i),here.y());
            else if(kind=='V')path.lineTo(here.x(),base.y()+v.at(i));
            else if(kind=='C')path.cubicTo(point(0),point(2),point(4));
            else if(kind=='Q'){next=point(0);path.quadTo(next,point(2));}
            else if(kind=='T'){next=here*2-control;path.quadTo(next,point(0));}
            else if(kind=='A')arc(path,v.at(i),v.at(i+1),v.at(i+2),v.at(i+3)!=0,v.at(i+4)!=0,point(5));
            control=kind=='Q'||kind=='T'?next:path.currentPosition();
        }
    };
    for(auto it=token.globalMatch(text);it.hasNext();){
        const auto hit=it.next();
        if(hit.capturedLength(1)){
            if(!command.isNull())run();
            command=hit.captured(1).at(0);v.clear();
        }else v.append(hit.captured(2).toDouble());
    }
    if(!command.isNull())run();
    return path;
}
// Remembers when a brick, coin or slice appeared: its entrance is played once.
struct Clock {
    QString design;
    double last=-1;
    QHash<int,double> born;
};
class Painter {
    const Design &design;
    QPainter &out;
    const double percent,now;
    Clock &clock;
    QString value(const Node &n,const char *key,bool smooth=true) const {
        const auto it=n.attributes.constFind(QLatin1String(key));
        return it==n.attributes.constEnd()?QString():it->at(percent,smooth);
    }
    double number(const Node &n,const char *key,double fallback=0) const {
        const auto text=value(n,key);
        if(text.isEmpty())return fallback;
        return text.endsWith('%')?text.chopped(1).toDouble()/100:text.toDouble();
    }
    static double ease(double t){return .5-.5*std::cos(qBound(0.,t,1.)*M_PI);}
    static double wave(double time,double period){return .5-.5*std::cos(2*M_PI*time/period);}
    static double swing(double time,double period){const double t=std::fmod(time/period,2.);return ease(t<1?t:2-t);}
    static double jump(double t){t=qBound(0.,t,1.)-1;return 1+2.2*t*t*t+1.2*t*t;}
    // CSS animations of the web overlay. Returns true when the animation owns the transform.
    bool animate(const Node &n,int index,QTransform &move,double &opacity) const {
        double time=now-n.delay;
        const auto parent=n.parent>=0?design.nodes.at(n.parent).css:QString();
        const double age=now-clock.born.value(index,-100);
        auto around=[&](auto change){move.translate(n.origin.x(),n.origin.y());change();move.translate(-n.origin.x(),-n.origin.y());};
        if(n.tag=="circle"&&parent=="dg-bubbles"){
            const double t=time<0?-1:std::fmod(time/(n.time>0?n.time:4),1.);
            const auto rise=value(design.nodes.at(n.parent),"rise").toDouble();
            opacity=t<0?0:t<.15?t/.15:t>.85?(1-t)/.15:1;
            move.translate(0,rise*qMax(0.,t)*qMax(0.,t));return true;
        }
        if(n.css.contains("dg-wave-slow")){move.translate(-100+100*std::fmod(now/4.2,1.),0);return true;}
        if(n.css=="dg-wave"){move.translate(-100*std::fmod(now/2.6,1.),0);return true;}
        if(n.css=="dg-twinkle"){opacity=.25+.75*wave(qMax(0.,time),2.4);return false;}
        if(n.css=="bt-bolt"||n.css=="an-glow"){opacity=.55+.45*wave(now,n.css=="bt-bolt"?1.4:1.6);return false;}
        if(n.css=="an-blink"){opacity=std::fmod(now,1.)<.5?1:0;return false;}
        if(n.css=="cn-brick"){
            const double t=age/.5;
            if(t<1){move.translate(0,-60*(1-jump(t)));opacity=qMin(1.,t/.6);}
            return true;
        }
        if(n.css=="an-pop"){
            const double t=age/.5;
            if(t<1){const double k=qMax(.01,jump(t));around([&](){move.scale(k,k);});opacity=t;}
            return true;
        }
        if(n.css=="cn-flag-cloth"){const double t=swing(now,1);around([&](){move.scale(1-.15*t,1);move.shear(0,.105*t);});return true;}
        if(n.css=="rk-shake"){move.translate(0,-.8+1.6*swing(now,.18));return true;}
        if(n.css=="rk-flame"){const double k=.75+.5*swing(now,.12);around([&](){move.scale(k,1);});return true;}
        if(n.css=="pl-petals"||n.css=="an-spin"){around([&](){move.rotate(std::fmod(now*360/(n.css=="an-spin"?6:14),360.));});return true;}
        if(n.css=="an-flicker"){const double t=swing(time+10,.35);around([&](){move.scale(1-.08*t,1+.08*t);move.shear(-.035+.087*t,0);});return true;}
        if(n.css=="an-sway"){const double a=-3+6*swing(time+10,2.4);around([&](){move.rotate(a);});return true;}
        if(n.css=="an-float"){move.translate(0,-6*wave(time+10,3));return true;}
        if(n.css=="an-swim"){move.translate(-18+36*swing(time+18,9),0);return true;}
        if(n.css=="an-steam"){
            const double t=time<0?0:std::fmod(time/3,1.);
            move.translate(0,-30*t*t);opacity=t<.3?t/.3*.7:.7*(1-t)/.7;return true;
        }
        if(n.css=="an-fall"){const double t=std::fmod((time+14)/1.4,1.);move.translate(0,-14+28*t);opacity=1-.8*t;return true;}
        return false;
    }
    QPainterPath shape(const Node &n) const {
        QPainterPath path;
        if(n.tag=="path")return outline(value(n,"d"));
        if(n.tag=="rect"){
            const double w=number(n,"width"),h=number(n,"height");
            if(w<=0||h<=0)return path;
            const double r=qMin(number(n,"rx"),qMin(w,h)/2);
            path.addRoundedRect(QRectF(number(n,"x"),number(n,"y"),w,h),r,r);
        }else if(n.tag=="circle"){
            const double r=number(n,"r");
            // Starts at three o'clock like SVG, so dash patterns match.
            path.moveTo(number(n,"cx")+r,number(n,"cy"));
            path.arcTo(QRectF(number(n,"cx")-r,number(n,"cy")-r,2*r,2*r),0,-360);
        }else if(n.tag=="ellipse")path.addEllipse(QPointF(number(n,"cx"),number(n,"cy")),number(n,"rx"),number(n,"ry"));
        else if(n.tag=="line"){path.moveTo(number(n,"x1"),number(n,"y1"));path.lineTo(number(n,"x2"),number(n,"y2"));}
        return path;
    }
    QBrush brush(const QString &text,const QRectF &box) const {
        if(!text.startsWith("url(#"))return color(text.isEmpty()?QStringLiteral("#000"):text);
        const int index=design.ids.value(text.mid(5,text.size()-6),-1);
        if(index<0)return {};
        const auto &g=design.nodes.at(index);
        QGradient gradient;
        if(g.tag=="linearGradient")gradient=QLinearGradient(number(g,"x1"),number(g,"y1"),number(g,"x2",1),number(g,"y2"));
        else gradient=QRadialGradient(QPointF(number(g,"cx",.5),number(g,"cy",.5)),number(g,"r",.5));
        for(const int child:g.children){
            const auto &stop=design.nodes.at(child);
            auto c=color(value(stop,"stop-color"));
            c.setAlphaF(float(c.alphaF()*number(stop,"stop-opacity",1)));
            gradient.setColorAt(qBound(0.,number(stop,"offset"),1.),c);
        }
        QBrush result(gradient);
        result.setTransform(QTransform(box.width(),0,0,box.height(),box.x(),box.y()));
        return result;
    }
    void words(const Node &n) const {
        const auto text=value(n,"text",false);
        if(text.isEmpty())return;
        QFont font(value(n,"font-family").contains("mono")?QStringLiteral("Consolas"):QStringLiteral("Segoe UI"));
        if(value(n,"font-family").contains("mono"))font.setStyleHint(QFont::Monospace);
        font.setPixelSize(qMax(1,qRound(number(n,"font-size",14))));
        font.setWeight(number(n,"font-weight",400)>=700?QFont::Bold:QFont::Normal);
        out.setFont(font);
        const double width=out.fontMetrics().horizontalAdvance(text);
        const auto anchor=value(n,"text-anchor");
        const double x=number(n,"x")-(anchor=="middle"?width/2:anchor=="end"?width:0);
        out.setPen(color(value(n,"fill",false)));
        out.drawText(QPointF(x,number(n,"y")),text);
    }
    void node(int index){
        const auto &n=design.nodes.at(index);
        const int step=int(percent);
        if(n.tag=="defs"||step<n.from||step>=n.to||value(n,"hidden",false)=="1")return;
        if(!clock.born.contains(index))clock.born.insert(index,clock.last<0||n.from==0?-100:now);
        out.save();
        const auto opacityText=value(n,"opacity",false);
        double opacity=opacityText.isEmpty()?1:opacityText.toDouble();
        QTransform move;
        const auto clip=value(n,"clip-path");
        if(!animate(n,index,move,opacity)){
            const auto css=value(n,"css");
            if(!css.isEmpty()){
                move.translate(n.origin.x(),n.origin.y());
                move=transform(css)*move;
                move=QTransform::fromTranslate(-n.origin.x(),-n.origin.y())*move;
            }else move=transform(value(n,"transform"))*move;
        }
        out.setTransform(move,true);
        if(clip.startsWith("url(#")){
            const int source=design.ids.value(clip.mid(5,clip.size()-6),-1);
            QPainterPath area;
            if(source>=0)for(const int child:design.nodes.at(source).children)area.addPath(shape(design.nodes.at(child)));
            out.setClipPath(area,Qt::IntersectClip);
        }
        out.setOpacity(out.opacity()*qBound(0.,opacity,1.));
        if(out.opacity()>0){
            if(n.tag=="text")words(n);
            else if(n.tag!="g"&&n.tag!="svg"){
                const auto path=shape(n);
                const auto box=path.boundingRect();
                const auto fill=value(n,"fill",false),stroke=value(n,"stroke",false);
                const double blur=value(n,"filter").isEmpty()?number(n,"blur"):12;
                if(blur>0&&!box.isEmpty()){
                    // A blurred disc is close to a radial gradient and far cheaper.
                    const double radius=box.width()/2+blur*1.5,inner=qMax(0.,(box.width()/2-blur*1.5)/radius);
                    QRadialGradient soft(box.center(),radius);
                    auto edge=color(fill);
                    soft.setColorAt(inner,edge);edge.setAlpha(0);soft.setColorAt(1,edge);
                    out.fillRect(QRectF(box.center()-QPointF(radius,radius),QSizeF(2*radius,2*radius)),soft);
                }else{
                    if(fill!="none"&&n.tag!="line")out.fillPath(path,brush(fill,box));
                    const double width=number(n,"stroke-width",1);
                    if(!stroke.isEmpty()&&stroke!="none"&&width>0){
                        QPen pen(brush(stroke,box),width);
                        pen.setCapStyle(value(n,"stroke-linecap")=="round"?Qt::RoundCap:Qt::FlatCap);
                        pen.setJoinStyle(value(n,"stroke-linejoin")=="round"?Qt::RoundJoin:Qt::MiterJoin);
                        auto dash=numbers(value(n,"stroke-dasharray"));
                        if(!dash.isEmpty()){
                            if(dash.size()%2)dash+=dash;
                            for(auto &part:dash)part=qMax(.0001,part/width);
                            pen.setDashPattern(dash);
                            pen.setDashOffset(number(n,"stroke-dashoffset")/width);
                        }
                        out.strokePath(path,pen);
                    }
                }
            }
            for(const int child:n.children)node(child);
        }
        out.restore();
    }
public:
    Painter(const Design &d,QPainter &p,double progress,double seconds,Clock &memory)
        :design(d),out(p),percent(qBound(0.,progress,1.)*100),now(seconds),clock(memory){}
    void run(const QRectF &target){
        if(clock.design!=design.id||percent<clock.last-.5){clock.design=design.id;clock.born.clear();clock.last=-1;}
        const double scale=qMin(target.width()/design.box.width(),target.height()/design.box.height());
        out.save();
        out.translate(target.center());
        out.scale(scale,scale);
        out.translate(-design.box.center());
        if(!design.nodes.isEmpty())node(0);
        out.restore();
        clock.last=percent;
    }
};
}
