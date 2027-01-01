#include <obs-audio-controls.h>
#include <atomic>
#include <cmath>
#include <QProgressBar>
#include <QSpinBox>
#include <QStyle>
#include <QPointer>
#include <QShortcut>
#include <QKeySequenceEdit>
#include <QScrollBar>
#include <QSplitter>
#include <QImageReader>
#include <QScreen>
#include <QDateTime>
#include <QMenu>
#include <QFileDialog>
#include <QToolButton>
#include <QPropertyAnimation>
#include <QGraphicsOpacityEffect>
#include <array>
namespace KrStudio {
struct Meter {
    obs_volmeter_t *meter = obs_volmeter_create(OBS_FADER_LOG);
    std::atomic<float> level{0.f};
    static void update(void *data,const float *,const float *peak,const float *) {
        auto &v=*static_cast<Meter *>(data);
        float db=peak[0];
        if (peak[1]>db) db=peak[1];
        if (std::isfinite(db)) v.level.store(std::pow(10.f,db/20.f),std::memory_order_relaxed);
    }
    explicit Meter(obs_source_t *src) {
        if (meter) {
            obs_volmeter_add_callback(meter,update,this);
            obs_volmeter_attach_source(meter,src);
        }
    }
    ~Meter() {
        if (!meter) return;
        obs_volmeter_remove_callback(meter,update,this);
        obs_volmeter_destroy(meter);
    }
};
class Routing final : public QWidget {
    struct Strip {
        QString uid;
        std::shared_ptr<Meter> meter;
        float hold=0;
        QCheckBox *listen=nullptr;
        QSlider *gain[3]{};
        QSpinBox *value[3]{};
        QToolButton *mute[3]{};
        QCheckBox *route[3]{};
        QProgressBar *bars[3]{};
    };
    QScrollArea *area;
    QComboBox *device,*presets;
    QSettings *prefs;
    QStringList signature;
    std::vector<Strip> strips;
    QTimer tick,inventory;
    std::function<void()> save;
    std::function<void(QString,QString)> saveDevice;
public:
    std::function<bool(obs_source_t *)> first;              // its row goes to the top
    std::function<QWidget *(obs_source_t *)> extra;         // more controls under the name
private:
    const QStringList colors{"#4cecc8","#5aa9ff","#bd97f7"};
    void devices() {
        const char *id=nullptr;
        obs_get_audio_monitoring_device(nullptr,&id);
        const auto current=QString::fromUtf8(id?id:"default");
        QSignalBlocker block(device);
        device->clear();
        device->addItem(QStringLiteral("По умолчанию"),"default");
        obs_enum_audio_monitoring_devices([](void *data,const char *name,const char *key){
            auto *box=static_cast<QComboBox *>(data);
            if (box->findData(QString::fromUtf8(key))<0) box->addItem(QString::fromUtf8(name),QString::fromUtf8(key));
            return true;
        },device);
        device->setCurrentIndex(device->findData(current));
        device->setEnabled(obs_audio_monitoring_available());
    }
    QString last(const QString &uid,int bus) const {return "router/"+uid+"/"+QString::number(bus);}
    void change(const QString &uid,int bus,int percent) {
        OBSSourceAutoRelease src=obs_get_source_by_uuid(uid.toUtf8().constData());
        if (!src) return;
        const int before=studio_get_gain(src,bus);
        if (before>0 && percent==0) prefs->setValue(last(uid,bus),before);
        studio_set_gain(src,bus,percent);
        save();
        refresh();
    }
    void refresh() {
        for (auto &row:strips) {
            OBSSourceAutoRelease src=obs_get_source_by_uuid(row.uid.toUtf8().constData());
            if (!src) continue;
            const auto type=obs_source_get_monitoring_type(src);
            const auto mask=obs_source_get_audio_mixers(src);
            row.hold=qMax(row.hold*.78f,row.meter->level.exchange(0.f));
            for(int bus=0;bus<3;++bus){
                const int pct=studio_get_gain(src,bus);
                const bool on=bus ? (mask&(1u<<(bus-1)))!=0 : type!=OBS_MONITORING_TYPE_NONE;
                const bool active=on && !obs_source_muted(src) && (!bus || type!=OBS_MONITORING_TYPE_MONITOR_ONLY);
                const QSignalBlocker a(row.gain[bus]),b(row.value[bus]),c(row.route[bus]);
                if (!row.gain[bus]->isSliderDown()) row.gain[bus]->setValue(pct);
                if (!row.value[bus]->hasFocus()) row.value[bus]->setValue(pct);
                row.route[bus]->setChecked(on);
                auto *key=row.mute[bus];
                if (key->property("levelOn").isNull() || key->property("levelOn").toBool()!=(pct>0)) {
                    key->setProperty("levelOn",pct>0);
                    key->setIcon(style()->standardIcon(pct?QStyle::SP_MediaVolume:QStyle::SP_MediaVolumeMuted));
                    key->setToolTip(pct?QStringLiteral("Отключить звук"):QStringLiteral("Восстановить уровень"));
                }
                const float amplitude=active ? row.hold*float(pct)/100.f : 0.f;
                const int level=amplitude>0 ? qBound(0,int(100.f+40.f*std::log10(amplitude)),100) : 0;
                row.bars[bus]->setValue(level);
            }
        }
    }
    void syncRows() {
        QStringList ids;
        obs_enum_sources([](void *data,obs_source_t *src){
            if (obs_source_get_output_flags(src)&OBS_SOURCE_AUDIO)
                static_cast<QStringList *>(data)->append(QString::fromUtf8(obs_source_get_uuid(src)));
            return true;
        },&ids);
        if(first)std::stable_partition(ids.begin(),ids.end(),[this](const QString &uid){
            OBSSourceAutoRelease src=obs_get_source_by_uuid(uid.toUtf8().constData());
            return src&&first(src);
        });
        QStringList names;
        for (const auto &uid:ids) {
            OBSSourceAutoRelease src=obs_get_source_by_uuid(uid.toUtf8().constData());
            names.append(src?QString::fromUtf8(obs_source_get_name(src)):QString());
        }
        const auto next=ids+names;
        if (area->widget() && next==signature)return;
        signature=next;
        strips.clear();
        const int pos=area->verticalScrollBar()->value();
        auto *page=new QWidget;
        page->setMinimumWidth(790);
        auto *grid=new QGridLayout(page);
        StudioLook::density(grid,0,6);
        const QStringList heads{QStringLiteral("Я слышу"),QStringLiteral("Зрители  ·  1"),QStringLiteral("Запись  ·  2")};
        for(int bus=0;bus<3;++bus){
            auto *title=new QLabel(heads.at(bus));
            title->setAlignment(Qt::AlignCenter);
            StudioLook::style(title,QStringLiteral("font-size:21px;font-weight:700;color:%1;padding:15px;border:1px solid %1;border-radius:9px;background:%2;").arg(colors.at(bus),QStringList{"#1b423d","#142b44","#2b2340"}.at(bus)));
            grid->addWidget(title,0,bus+1);
            grid->setColumnStretch(bus+1,3);
        }
        grid->setColumnStretch(0,2);
        auto *heading=new QLabel(QStringLiteral("Источники"));
        StudioLook::style(heading,"font-weight:bold;font-size:16px;");
        grid->addWidget(heading,0,0);
        if(ids.isEmpty())grid->addWidget(new QLabel(QStringLiteral("Добавьте аудиоисточник в сцену. Он появится здесь автоматически.")),1,0,1,4);
        for(int i=0;i<ids.size();++i) {
            const auto uid=ids.at(i);
            OBSSourceAutoRelease src=obs_get_source_by_uuid(uid.toUtf8().constData());
            if(!src) continue;
            auto &row=strips.emplace_back();
            row.uid=uid;
            row.meter=std::make_shared<Meter>(src);
            auto *name=new QLabel;
            name->setTextFormat(Qt::PlainText);
            name->setText(names.at(i));
            name->setWordWrap(true);
            name->setToolTip(names.at(i));
            name->setMinimumWidth(125);
            name->setMaximumWidth(228);
            const bool special=names.at(i).startsWith("KR4V3R Music")||names.at(i).contains("TTS")||names.at(i).contains(QStringLiteral("музык"),Qt::CaseInsensitive)||names.at(i).contains(QStringLiteral("алерт"),Qt::CaseInsensitive);
            StudioLook::style(name,special?"background:#1b423d;border:1px solid #4cecc8;color:#80f5da;padding:10px;border-radius:9px;font-weight:700;":"background:#151b22;padding:10px;border-radius:9px;font-weight:600;");
            StudioLook::style(name,name->property("studioOriginalQss").toString()+"font-size:16px;");
            if(auto *more=extra?extra(src):nullptr){
                auto *column=new QWidget;auto *stack=new QVBoxLayout(column);stack->setContentsMargins(0,0,0,0);stack->setSpacing(6);
                more->setMaximumWidth(228);stack->addWidget(name);stack->addWidget(more);grid->addWidget(column,i+1,0);
            }else grid->addWidget(name,i+1,0);
            for(int bus=0;bus<3;++bus){
                auto *cell=new QWidget;
                cell->setObjectName("RouteCell");
                auto *controls=new QGridLayout(cell);
                controls->setSpacing(5);
                controls->setContentsMargins(10,12,10,11);
                const auto color=colors.at(bus);
                StudioLook::style(cell,QStringLiteral("QWidget#RouteCell{background:%3;border:1px solid %2;border-radius:14px;} QSlider::groove:horizontal{background:#303a45;height:6px;border-radius:3px;} QSlider::sub-page:horizontal{background:%1;border-radius:3px;} QSlider::handle:horizontal{background:#f1faf9;width:14px;border-radius:7px;margin:-4px 0;} QProgressBar{border:0;background:#303a45;}QProgressBar::chunk{background:%1;} QSpinBox{font-size:15px;background:#0b0f14;color:#eef4f8;border:1px solid #36414b;border-radius:8px;padding:4px;} QToolButton{background:#303a45;border-radius:9px;padding:4px;}QToolButton:hover{background:#3b4855;}").arg(color,special?"#1b423d":"#303a45",special?"#1b242d":"#151b22"));
                auto *route=row.route[bus]=new QCheckBox;
                route->setToolTip(bus?QStringLiteral("Отправлять на дорожку %1").arg(bus):QStringLiteral("Слушать в наушниках"));
                route->setAccessibleName(names.at(i)+" "+route->toolTip());
                auto *key=row.mute[bus]=new QToolButton;
                key->setIconSize(QSize(20,20));key->setMinimumSize(34,34);
                key->setAccessibleName(names.at(i)+" "+heads.at(bus)+QStringLiteral(" • звук"));
                auto *slider=row.gain[bus]=new QSlider(Qt::Horizontal);
                slider->setRange(0,100);
                slider->setAccessibleName(names.at(i)+" "+heads.at(bus));
                slider->setMinimumWidth(50);
                auto *value=row.value[bus]=new QSpinBox;
                value->setRange(0,100);value->setSuffix("%");
                value->setKeyboardTracking(false);
                value->setButtonSymbols(QAbstractSpinBox::NoButtons);
                value->setFixedWidth(62);value->setAlignment(Qt::AlignCenter);
                auto *bar=row.bars[bus]=new QProgressBar;
                bar->setRange(0,100);bar->setTextVisible(false);bar->setFixedHeight(3);
                bar->setToolTip(QStringLiteral("Оценка пика по входному сигналу и уровню этой шины"));
                controls->addWidget(route,0,0);controls->addWidget(key,0,1);
                controls->addWidget(slider,0,2);controls->addWidget(value,0,3);
                controls->addWidget(bar,1,2,1,2);
                controls->setColumnStretch(2,1);
                connect(slider,&QSlider::valueChanged,cell,[this,uid,bus](int n){change(uid,bus,n);});
                connect(value,&QSpinBox::valueChanged,cell,[this,uid,bus](int n){change(uid,bus,n);});
                connect(key,&QToolButton::clicked,cell,[this,uid,bus,slider](){
                    change(uid,bus,slider->value()?0:prefs->value(last(uid,bus),bus?100:15).toInt());
                });
                connect(route,&QCheckBox::clicked,cell,[this,uid,bus](bool checked){
                    OBSSourceAutoRelease target=obs_get_source_by_uuid(uid.toUtf8().constData());
                    if(!target)return;
                    if(!bus){
                        if(obs_source_get_monitoring_type(target)==OBS_MONITORING_TYPE_MONITOR_ONLY){
                            QMessageBox::information(this,QStringLiteral("Только мониторинг"),QStringLiteral("Этот источник исключён из эфира. Смените режим в расширенных свойствах аудио."));
                            refresh();return;
                        }
                        obs_source_set_monitoring_type(target,checked?OBS_MONITORING_TYPE_MONITOR_AND_OUTPUT:OBS_MONITORING_TYPE_NONE);
                    }else{
                        const auto mask=obs_source_get_audio_mixers(target);
                        const auto bit=1u<<(bus-1);
                        obs_source_set_audio_mixers(target,checked?mask|bit:mask&~bit);
                    }
                    save();refresh();
                });
                grid->addWidget(cell,i+1,bus+1);
            }
        }
        grid->setRowStretch(int(ids.size())+2,1);
        area->setWidget(page);
        area->verticalScrollBar()->setValue(pos);
        refresh();
    }
    void listPresets() {
        presets->clear();prefs->beginGroup("mixPresets");presets->addItems(prefs->childKeys());prefs->endGroup();
    }
public:
    Routing(QSettings *settings,std::function<void()> store,std::function<void(QString,QString)> changeDevice)
        :prefs(settings),save(store),saveDevice(changeDevice) {
        auto *layout=new QVBoxLayout(this);
        StudioLook::density(layout,14,11);
        auto *top=new QHBoxLayout;
        auto *title=new QLabel(QStringLiteral("Микшер — Расширенная маршрутизация"));
        StudioLook::style(title,"font-size:24px;font-weight:700;color:#eef4f8;");
        top->addWidget(title);top->addStretch();
        top->addWidget(new QLabel(QStringLiteral("Наушники")));
        device=new QComboBox;device->setMaximumWidth(330);device->setMinimumWidth(165);
        top->addWidget(device);layout->addLayout(top);
        new StudioLook::LayoutWatch(this,top,[top](int width){
            top->setDirection(width<820?QBoxLayout::TopToBottom:QBoxLayout::LeftToRight);
        });
        connect(device,&QComboBox::activated,this,[this](int i){
            const auto id=device->itemData(i).toString(), name=device->itemText(i);
            if (!obs_set_audio_monitoring_device(name.toUtf8().constData(),id.toUtf8().constData())) {
                devices(); QMessageBox::warning(this,QStringLiteral("Мониторинг"),QStringLiteral("Не удалось переключить устройство."));return;
            }
            saveDevice(name,id);
        });
        auto *tip=new QLabel(QStringLiteral("Галочка включает маршрут. В настройках вывода назначьте дорожку 1 эфиру, 2 записи. Основной фейдер влияет на все три колонки."));
        StudioLook::style(tip,"color:#97a6b2;");tip->setWordWrap(true);layout->addWidget(tip);
        area=new QScrollArea;area->setWidgetResizable(true);area->setFrameShape(QFrame::NoFrame);layout->addWidget(area,1);
        auto *bottom=new QHBoxLayout;
        presets=new QComboBox;presets->setPlaceholderText(QStringLiteral("Свои уровни"));presets->setMinimumWidth(138);
        bottom->addWidget(new QLabel(QStringLiteral("Уровни")));bottom->addWidget(presets);
        auto *apply=new QPushButton(QStringLiteral("Применить"));
        auto *add=new QPushButton(QStringLiteral("Сохранить пресет"));
        bottom->addWidget(apply);bottom->addWidget(add);bottom->addStretch();
        auto *reload=new QPushButton(QStringLiteral("Обновить"));
        bottom->addWidget(reload);layout->addLayout(bottom);
        connect(reload,&QPushButton::clicked,this,[this](){devices();syncRows();});
        connect(add,&QPushButton::clicked,this,[this](){
            const auto key=QInputDialog::getText(this,QStringLiteral("Пресет"),QStringLiteral("Новое название")).trimmed();
            if(key.isEmpty())return;
            if(key.contains('/')||key.contains('\\')||presets->findText(key)>=0||strips.empty()){
                QMessageBox::warning(this,QStringLiteral("Пресет"),QStringLiteral("Проверьте источники и укажите уникальное имя без слешей."));return;
            }
            QVariantMap values;
            for(const auto &row:strips)for(int bus=0;bus<3;++bus)values[row.uid+QString::number(bus)]=row.gain[bus]->value();
            prefs->setValue("mixPresets/"+key,values);prefs->sync();listPresets();presets->setCurrentText(key);
        });
        connect(apply,&QPushButton::clicked,this,[this](){
            if(presets->currentIndex()<0)return;
            const auto values=prefs->value("mixPresets/"+presets->currentText()).toMap();
            if(QMessageBox::question(this,QStringLiteral("Пресет"),QStringLiteral("Применить уровни к совпадающим источникам?"),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
            for(auto &row:strips)for(int bus=0;bus<3;++bus){
                const auto id=row.uid+QString::number(bus);
                if(values.contains(id))row.gain[bus]->setValue(values.value(id).toInt());
            }
        });
        connect(&tick,&QTimer::timeout,this,[this](){refresh();});
        connect(&inventory,&QTimer::timeout,this,[this](){syncRows();});
    }
    void showEvent(QShowEvent *e) override {
        QWidget::showEvent(e);devices();listPresets();syncRows();tick.start(80);inventory.start(1000);
    }
    void hideEvent(QHideEvent *e) override {
        tick.stop();inventory.stop();strips.clear();signature.clear();
        if(auto *old=area->takeWidget()) old->deleteLater();
        QWidget::hideEvent(e);
    }
};
}
