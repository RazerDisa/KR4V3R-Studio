namespace StudioVotes {
struct State {
    QMutex guard;
    QJsonObject data[2];
    quint64 revision[2]{};
    qint64 endedAt[2]{},sample[2]{};
    void update(int i,QJsonObject value){
        QMutexLocker lock(&guard);
        data[i]=value;++revision[i];
        endedAt[i]=value["end"].toBool()?QDateTime::currentMSecsSinceEpoch():0;sample[i]=0;
    }
    // Twelve seconds of an example to place the source. A real vote is never replaced.
    void example(int i){
        const auto now=QDateTime::currentMSecsSinceEpoch();
        QMutexLocker lock(&guard);
        if(!data[i].isEmpty()&&!endedAt[i]&&!sample[i])return;
        auto row=[](const QString &name,int amount){return QJsonObject{{"name",name},{"amount",amount},{"winner",false}};};
        data[i]=i?QJsonObject{{"title",QStringLiteral("Пример прогноза: победим?")},{"rows",QJsonArray{row(QStringLiteral("Да"),5200),row(QStringLiteral("Нет"),3100)}}}:
            QJsonObject{{"title",QStringLiteral("Пример опроса: во что играем?")},{"rows",QJsonArray{row(QStringLiteral("Вариант 1"),12),row(QStringLiteral("Вариант 2"),30),row(QStringLiteral("Вариант 3"),21)}}};
        ++revision[i];endedAt[i]=0;sample[i]=now+12000;
    }
};
static State &state(){static State instance;return instance;}
static void clear(){state().update(0,{});state().update(1,{});}
struct Card final:StudioNative::Sizable {
    static constexpr QSize least{200,150},most{3840,2160};
    void resized() override {again=true;}
    std::atomic<bool> again{false};
    int index=0;
    gs_texture_t *texture=nullptr;
    quint64 version=0;
    qint64 expiry=0,next=0;
    bool visible=false;
    int hold=15,opacity=90;
    QColor heading{105,220,210},bar{140,167,255};
    static QColor color(obs_data_t *cfg,const char *key){const auto v=uint32_t(obs_data_get_int(cfg,key));return QColor(int(v&255),int((v>>8)&255),int((v>>16)&255));}
    void configure(obs_data_t *cfg){
        load(cfg);
        hold=int(qBound(qint64(0),qint64(obs_data_get_int(cfg,"hold")),qint64(3600)));opacity=int(qBound(qint64(0),qint64(obs_data_get_int(cfg,"opacity")),qint64(100)));
        heading=color(cfg,"heading");bar=color(cfg,"bar");version=~quint64(0);next=0;
    }
    void refresh(qint64 now){
        next=now+200;
        if(again.exchange(false))version=~quint64(0);
        auto &feed=state();
        QJsonObject snapshot;
        {
            QMutexLocker lock(&feed.guard);
            if(version==feed.revision[index])return;
            snapshot=feed.data[index];expiry=feed.sample[index]?feed.sample[index]:feed.endedAt[index]&&hold?feed.endedAt[index]+hold*1000:0;version=feed.revision[index];
        }
        auto rows=snapshot["rows"].toArray();
        visible=false;if(rows.isEmpty())return;
        const int areaW=int(areaWidth),areaH=int(areaHeight);
        const double zoom=qMin(areaH/600.,areaW/420.);
        const int across=qRound(areaW/zoom);
        QImage canvas(areaW,areaH,QImage::Format_ARGB32_Premultiplied);
        canvas.fill(Qt::transparent);
        QPainter p(&canvas);p.setRenderHint(QPainter::Antialiasing);p.scale(zoom,zoom);
        p.setPen(Qt::NoPen);p.setBrush(QColor(13,20,35,opacity*255/100));
        p.drawRoundedRect(QRectF(0,0,across,102+48*rows.size()),22,22);
        QFont font(QStringLiteral("Segoe UI"));font.setPixelSize(20);font.setBold(true);
        p.setFont(font);p.setPen(heading);
        QString caption=index?QStringLiteral("ПРОГНОЗ • БАЛЛЫ"):QStringLiteral("ОПРОС • ГОЛОСА");
        if(snapshot["end"].toBool())caption+=QStringLiteral("   /   ЗАВЕРШЕНО");
        else if(snapshot["locked"].toBool())caption+=QStringLiteral("   /   СТАВКИ ЗАКРЫТЫ");
        p.drawText(24,30,caption);
        font.setPixelSize(28);p.setFont(font);p.setPen(Qt::white);
        p.drawText(24,69,p.fontMetrics().elidedText(snapshot["title"].toString(),Qt::ElideRight,across-48));
        font.setPixelSize(21);p.setFont(font);
        double total=0;
        for(auto raw:rows)total+=raw.toObject()["amount"].toDouble();
        int y=82;
        for(auto raw:rows){
            auto row=raw.toObject();auto amount=row["amount"].toInteger();
            auto color=row["winner"].toBool()?QColor(87,229,161):bar;
            p.setPen(Qt::NoPen);p.setBrush(QColor(255,255,255,28));
            p.drawRoundedRect(QRectF(24,y+34,across-48,6),3,3);
            p.setBrush(color);
            if(total>0&&amount>0)p.drawRoundedRect(QRectF(24,y+34,(across-48.)*amount/total,6),3,3);
            p.setPen(row["winner"].toBool()?color:QColor(Qt::white));
            p.drawText(24,y+25,p.fontMetrics().elidedText(row["name"].toString(),Qt::ElideRight,across-285));
            p.drawText(QRect(across-258,y,234,32),Qt::AlignRight|Qt::AlignVCenter,QString::number(amount)+"  ·  "+QString::number(total?qRound(100.*amount/total):0)+"%");
            y+=48;
        }
        p.end();
        if(texture&&(int(gs_texture_get_width(texture))!=areaW||int(gs_texture_get_height(texture))!=areaH)){gs_texture_destroy(texture);texture=nullptr;}
        if(!texture)texture=gs_texture_create(uint32_t(areaW),uint32_t(areaH),GS_BGRA,1,nullptr,GS_DYNAMIC);
        if(!texture){version=~quint64(0);return;}
        gs_texture_set_image(texture,canvas.constBits(),uint32_t(canvas.bytesPerLine()),false);visible=true;
    }
};
static void install(){
    for(int i=0;i<2;++i){
        obs_source_info info{};
        info.id=i?"kr4v3r_prediction":"kr4v3r_poll";info.type=OBS_SOURCE_TYPE_INPUT;info.output_flags=OBS_SOURCE_VIDEO;
        info.get_name=i?+[](void *)->const char *{return "KR4V3R Twitch Predictions";}:
                        +[](void *)->const char *{return "KR4V3R Twitch Polls";};
        info.get_defaults=[](obs_data_t *cfg){
            StudioNative::Sizable::defaults(cfg,800,600);
            obs_data_set_default_int(cfg,"hold",15);obs_data_set_default_int(cfg,"opacity",90);
            obs_data_set_default_int(cfg,"heading",0xffd2dc69LL);obs_data_set_default_int(cfg,"bar",0xffffa78cLL);
        };
        info.update=[](void *ptr,obs_data_t *cfg){static_cast<Card *>(ptr)->configure(cfg);};
        info.get_properties=[](void *ptr){
            auto *props=obs_properties_create();
            obs_properties_add_color(props,"heading",QStringLiteral("Цвет заголовка").toUtf8().constData());
            obs_properties_add_color(props,"bar",QStringLiteral("Цвет полос").toUtf8().constData());
            obs_properties_add_int_slider(props,"opacity",QStringLiteral("Непрозрачность фона, %").toUtf8().constData(),0,100,1);
            obs_properties_add_int(props,"hold",QStringLiteral("Держать итоги, с (0 — до следующего)").toUtf8().constData(),0,3600,1);
            StudioNative::Sizable::fields(props,Card::least,Card::most);
            const bool first=ptr&&!static_cast<Card *>(ptr)->index;
            obs_properties_add_button(props,"example",QStringLiteral("Показать пример на 12 секунд").toUtf8().constData(),first?
                +[](obs_properties_t *,obs_property_t *,void *){state().example(0);return false;}:+[](obs_properties_t *,obs_property_t *,void *){state().example(1);return false;});
            return props;
        };
        info.create=[](obs_data_t *cfg,obs_source_t *src)->void *{
            auto *card=new Card;
            card->index=QByteArray(obs_source_get_unversioned_id(src))=="kr4v3r_prediction"?1:0;card->bind(src,Card::least,Card::most);card->configure(cfg);return card;
        };
        info.get_width=[](void *ptr)->uint32_t{return static_cast<Card *>(ptr)->areaWidth;};
        info.get_height=[](void *ptr)->uint32_t{return static_cast<Card *>(ptr)->areaHeight;};
        info.destroy=[](void *ptr){
            auto *card=static_cast<Card *>(ptr);
            if(card->texture){obs_enter_graphics();gs_texture_destroy(card->texture);obs_leave_graphics();}
            delete card;
        };
        info.video_render=[](void *ptr,gs_effect_t *){
            auto *card=static_cast<Card *>(ptr);auto now=QDateTime::currentMSecsSinceEpoch();
            if(card->again||now>=card->next||card->next>now+200)card->refresh(now);
            if(card->visible&&(!card->expiry||now<card->expiry))obs_source_draw(card->texture,0,0,0,0,false);
        };
        obs_register_source(&info);
    }
}
}
