// Scene covers are cached per collection. Do not start inactive capture sources.
new StudioLook::LayoutWatch(ui->scenes->viewport(),ui->scenes,[this](int width){
    const int units=qBound(3,(width-105)/16,StudioLook::metric(6,7,4));
    const QSize tileSize(units*16,units*9);
    if(ui->scenes->iconSize()!=tileSize)ui->scenes->setIconSize(tileSize);
});
auto coverCache=std::make_shared<QHash<QString,QIcon>>();
auto *covers=new QTimer(rail);
connect(covers,&QTimer::timeout,rail,[this,coverCache](){
    if(!ui->scenes->isVisible()||isMinimized())return;
    if(coverCache->size()>128)coverCache->clear();
    for(int n=0;n<ui->scenes->count();++n){
        auto *item=ui->scenes->item(n);
        auto scene=GetOBSRef<OBSScene>(item);
        if(!scene)continue;
        const QString uid=QString::fromUtf8(obs_source_get_uuid(obs_scene_get_source(scene)));
        if(item->data(Qt::UserRole+854).toString()==uid && !item->icon().isNull())continue;
        if(!coverCache->contains(uid)){
            struct Cover {QString file;QColor color;};
            Cover cover;
            obs_scene_enum_items(scene,[](obs_scene_t *,obs_sceneitem_t *entry,void *data){
                if(!obs_sceneitem_visible(entry))return true;
                auto *src=obs_sceneitem_get_source(entry);
                const auto kind=QString::fromUtf8(obs_source_get_unversioned_id(src));
                if(kind!="image_source"&&kind!="color_source")return true;
                auto &out=*static_cast<Cover *>(data);
                OBSDataAutoRelease cfg=obs_source_get_settings(src);
                if(kind=="image_source"){
                    out.file=QString::fromUtf8(obs_data_get_string(cfg,"file"));
                    return out.file.isEmpty();
                }
                const auto rgb=quint32(obs_data_get_int(cfg,"color"));
                out.color=QColor(int(rgb&255),int((rgb>>8)&255),int((rgb>>16)&255));return true;
            },&cover);
            QPixmap pic(156,88);
            pic.fill(cover.color.isValid()?cover.color:QColor("#1a313e"));
            QPainter paint(&pic);
            bool loaded=false;
            if(!cover.file.isEmpty() && !QDir::fromNativeSeparators(cover.file).startsWith("//") && QFileInfo(cover.file).isFile()){
                QImageReader reader(cover.file);reader.setScaledSize(pic.size());
                const auto img=reader.read();
                if(!img.isNull()){paint.drawImage(0,0,img);loaded=true;}
            }
            if(!loaded){
                QLinearGradient g(0,0,156,88);g.setColorAt(0,QColor::fromHsv(int(qHash(uid)%245+10),135,145,145));g.setColorAt(1,QColor(11,14,24,90));paint.fillRect(pic.rect(),g);
                paint.setPen(Qt::white);QFont font("Segoe UI");font.setBold(true);font.setPixelSize(31);paint.setFont(font);
                paint.drawText(pic.rect(),Qt::AlignCenter,QString::number(n+1).rightJustified(2,'0'));
            }
            paint.end();coverCache->insert(uid,QIcon(pic));
        }
        item->setData(Qt::UserRole+854,uid);item->setIcon(coverCache->value(uid));
    }
});
covers->start(1700);
