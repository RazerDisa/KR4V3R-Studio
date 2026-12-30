auto *inspector=new QDockWidget(QStringLiteral("Свойства источника"),this);
inspector->setObjectName("StudioInspector");
auto *propsPage=new QWidget;
auto *propsLayout=new QVBoxLayout(propsPage);StudioLook::density(propsLayout,12,9);
auto *picked=new QLabel(QStringLiteral("Выберите источник"));
picked->setTextFormat(Qt::PlainText);
picked->setWordWrap(true);
StudioLook::style(picked,"font-weight:bold;font-size:16px;color:#4cecc8;padding:8px;");
propsLayout->addWidget(picked);
auto *fields=new QGridLayout;
propsLayout->addLayout(fields);StudioLook::density(fields,2,8);
std::array<QDoubleSpinBox *,9> editors{};
const QStringList captions{QStringLiteral("X"),QStringLiteral("Y"),QStringLiteral("Ширина"),QStringLiteral("Высота"),QStringLiteral("Слева"),QStringLiteral("Справа"),QStringLiteral("Сверху"),QStringLiteral("Снизу"),QStringLiteral("Поворот")};
auto *lockScale=new QCheckBox(QStringLiteral("Сохранять пропорции"));
lockScale->setChecked(true);
for(int i=0;i<9;++i){
    auto *field=editors[i]=new QDoubleSpinBox;
    field->setRange(i<2||i==8?-99999.:0.,99999.);
    field->setDecimals(i<2||i==8?1:0);
    field->setKeyboardTracking(false);
    field->setAccessibleName(captions.at(i));
    StudioLook::style(field,"background:#0d1116;color:white;border:1px solid #36414b;border-radius:6px;padding:5px;");
    if(i==0||i==2||i==4){
        auto *heading=new QLabel(i==0?QStringLiteral("Положение"):i==2?QStringLiteral("Размер"):QStringLiteral("Обрезка"));
        StudioLook::style(heading,"font-size:16px;font-weight:600;color:white;border-top:1px solid #2b343d;padding-top:8px;");
        fields->addWidget(heading,i==0?0:i==2?3:7,0,1,2);
    }
    const int y=(i/2)*2+(i>=4?4:i>=2?2:1);
    fields->addWidget(new QLabel(captions.at(i)),y,i%2);
    fields->addWidget(field,y+1,i%2);
    connect(field,&QDoubleSpinBox::editingFinished,propsPage,[this,field,i,lockScale](){
        auto item=GetCurrentSceneItem();
        if(!item||obs_sceneitem_locked(item)||field->property("uid").toLongLong()!=obs_sceneitem_get_id(item))return;
        auto *source=obs_sceneitem_get_source(item);
        if(field->property("source").toString()!=QString::fromUtf8(obs_source_get_uuid(source)))return;
        struct obs_transform_info info{};
        obs_sceneitem_get_info2(item,&info);
        const float v=float(field->value());
        struct obs_sceneitem_crop crop{};
        obs_sceneitem_get_crop(item,&crop);
        const int sw=int(obs_source_get_width(source)),sh=int(obs_source_get_height(source));
        if(i>=4&&i<8){
            const int n=int(v);
            if(i==4)crop.left=n;
            if(i==5)crop.right=n;
            if(i==6)crop.top=n;
            if(i==7)crop.bottom=n;
            if(crop.left+crop.right>=sw||crop.top+crop.bottom>=sh)return;
            obs_sceneitem_set_crop(item,&crop);
        }else{
            if(i==0)info.pos.x=v;
            if(i==1)info.pos.y=v;
            if(i==8)info.rot=v;
            if(i==2||i==3){
                if(v<1)return;
                float &dim=i==2?info.scale.x:info.scale.y;
                float &other=i==2?info.scale.y:info.scale.x;
                const int natural=i==2?sw-crop.left-crop.right:sh-crop.top-crop.bottom;
                if(natural<1||info.bounds_type!=OBS_BOUNDS_NONE)return;
                const float target=std::copysign(v/float(natural),dim);
                if(lockScale->isChecked()&&dim!=0.f)other*=target/dim;
                dim=target;
            }
            obs_sceneitem_set_info2(item,&info);
        }
        SaveProject();
    });
}
fields->addWidget(lockScale,6,0,1,2);
auto propAction=[propsLayout](QString title,auto handler){
    auto *button=new QPushButton(title);
    propsLayout->addWidget(button);
    QObject::connect(button,&QPushButton::clicked,button,handler);
    return button;
};
propAction(QStringLiteral("Точное преобразование"),[this](){ui->actionEditTransform->trigger();});
propAction(QStringLiteral("Свойства"),[this](){ui->actionSourceProperties->trigger();});
auto *studioFilterButton=propAction(QStringLiteral("Фильтры"),[this](){
    const auto item=GetCurrentSceneItem();
    OBSSource source=item?obs_sceneitem_get_source(item):nullptr;
    if(!source||obs_source_removed(source)){
        statusBar()->showMessage(QStringLiteral("Выберите источник для настройки фильтров"),4000);
        return;
    }
    OpenFilters(source);
});
studioFilterButton->setObjectName("StudioSourceFilters");
propsLayout->addStretch();
auto *propsScroll=new QScrollArea;
propsScroll->setWidgetResizable(true);propsScroll->setWidget(propsPage);inspector->setWidget(propsScroll);
AddDockWidget(inspector,Qt::RightDockWidgetArea);
tabifyDockWidget(homeDock,inspector);
inspector->hide();
auto *updateProp=new QTimer(inspector);
connect(updateProp,&QTimer::timeout,inspector,[this,editors,picked,inspector,studioFilterButton](){
    if(!inspector->isVisible())return;
    auto item=GetCurrentSceneItem();
    studioFilterButton->setEnabled(item && obs_sceneitem_get_source(item));
    for(auto *field:editors)field->setEnabled(item&&!obs_sceneitem_locked(item));
    if(!item){picked->setText(QStringLiteral("Выберите источник"));return;}
    auto *src=obs_sceneitem_get_source(item);
    picked->setText(QString::fromUtf8(obs_source_get_name(src))+(obs_sceneitem_locked(item)?QStringLiteral("  •  заблокирован"):QString()));
    struct obs_transform_info t{};obs_sceneitem_get_info2(item,&t);
    struct obs_sceneitem_crop c{};obs_sceneitem_get_crop(item,&c);
    const double values[]={t.pos.x,t.pos.y,std::abs(double(t.scale.x))*(int(obs_source_get_width(src))-c.left-c.right),
        std::abs(double(t.scale.y))*(int(obs_source_get_height(src))-c.top-c.bottom),double(c.left),double(c.right),double(c.top),double(c.bottom),t.rot};
    for(int i=0;i<9;++i){
        auto *field=editors[i];
        if((i==2||i==3)&&t.bounds_type!=OBS_BOUNDS_NONE)field->setEnabled(false);
        if(field->hasFocus())continue;
        field->setProperty("uid",qlonglong(obs_sceneitem_get_id(item)));
        field->setProperty("source",QString::fromUtf8(obs_source_get_uuid(src)));
        field->setValue(values[i]);
    }
});
connect(inspector,&QDockWidget::visibilityChanged,inspector,[updateProp](bool visible){
    if(visible)updateProp->start(230);else updateProp->stop();
});
