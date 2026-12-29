#pragma once
#include <obs-frontend-api.h>
#include <QPointer>
#include <QProcess>
#include <QJsonObject>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSet>
#include "../../plugins/obs-websocket/lib/obs-websocket-api.h"

#include <QAbstractNativeEventFilter>
#include <QKeySequence>
#include <QHash>
#include <functional>
#include <windows.h>
namespace StudioEngine {
class Shortcuts final : public QAbstractNativeEventFilter {
    QHash<int,std::function<void()>> callbacks;
public:
    Shortcuts(){qApp->installNativeEventFilter(this);}
    void clear(int first,int end){
        for(int id:callbacks.keys())if(id>=first&&id<end){
            UnregisterHotKey(nullptr,id);
            callbacks.remove(id);
        }
    }
    bool bind(int id,QString combo,std::function<void()> callback){
        clear(id,id+1);
        if(combo.isEmpty())return true;
        QStringList parts=combo.split('+');
        QString key=parts.takeLast().toUpper();
        UINT mods=MOD_NOREPEAT;
        for(const auto &mod:parts){
            if(mod=="Ctrl")mods|=MOD_CONTROL;
            else if(mod=="Alt")mods|=MOD_ALT;
            else if(mod=="Shift")mods|=MOD_SHIFT;
            else if(mod=="Meta")mods|=MOD_WIN;
            else return false;
        }
        static const QHash<QString,int> codes={
            {"SPACE",VK_SPACE},{QStringLiteral("ПРОБЕЛ"),VK_SPACE},{"TAB",VK_TAB},{"ENTER",VK_RETURN},{"RETURN",VK_RETURN},
            {"HOME",VK_HOME},{"END",VK_END},{"INSERT",VK_INSERT},{"INS",VK_INSERT},{"DELETE",VK_DELETE},{"DEL",VK_DELETE},
            {"PAGEUP",VK_PRIOR},{"PAGEDOWN",VK_NEXT},{"PGUP",VK_PRIOR},{"PGDOWN",VK_NEXT},
            {"UP",VK_UP},{"DOWN",VK_DOWN},{"LEFT",VK_LEFT},{"RIGHT",VK_RIGHT},
            {QStringLiteral("↑"),VK_UP},{QStringLiteral("↓"),VK_DOWN},{QStringLiteral("←"),VK_LEFT},{QStringLiteral("→"),VK_RIGHT},
            {"-",VK_OEM_MINUS},{"=",VK_OEM_PLUS},{",",VK_OEM_COMMA},{".",VK_OEM_PERIOD},
            {"[",VK_OEM_4},{"]",VK_OEM_6},{";",VK_OEM_1},{"/",VK_OEM_2},{"'",VK_OEM_7},{"\\",VK_OEM_5}
        };
        int vk=codes.value(key);
        if(key.size()==1 && ((key[0]>='A'&&key[0]<='Z')||(key[0]>='0'&&key[0]<='9')))vk=key[0].unicode();
        if(key.startsWith('F')&&key.mid(1).toInt()>0&&key.mid(1).toInt()<=24)vk=VK_F1+key.mid(1).toInt()-1;
        if(key.startsWith("NUM")&&key.size()==4&&key[3].isDigit())vk=VK_NUMPAD0+key[3].digitValue();
        if(!vk||!RegisterHotKey(nullptr,id,mods,static_cast<UINT>(vk)))return false;
        callbacks.insert(id,std::move(callback));
        return true;
    }
    bool nativeEventFilter(const QByteArray &,void *message,qintptr *) override {
        auto *m=static_cast<MSG *>(message);
        if(!m || m->message!=WM_HOTKEY || m->hwnd)return false;
        const auto fn=callbacks.value(static_cast<int>(m->wParam));
        if(!fn)return false;
        fn();
        return true;
    }
    ~Shortcuts() override {clear(0x4300,0x4800);}
};
static Shortcuts &keys(){static Shortcuts instance;return instance;}
}

// The bundled command handler is callable in process, even with its TCP server off.
// Only the child process launched by Studio owns the two ends of the IPC channel.
namespace StudioEngine {
static QPointer<QProcess> panel;
static bool meters = false;
static void send(QProcess *p,const QJsonObject &obj)
{
    if(p && p->state()==QProcess::Running && !p->property("stopping").toBool())
        p->write(QJsonDocument(obj).toJson(QJsonDocument::Compact)+'\n');
}
static void onEvent(uint64_t,const char *name,const char *json,void *)
{
    const QByteArray type(name), data(json);
    QMetaObject::invokeMethod(qApp,[type,data](){
        if(!panel || (type=="InputVolumeMeters" && panel->bytesToWrite()>262144))return;
        send(panel,{{"event",QString::fromUtf8(type)},{"data",QJsonDocument::fromJson(data).object()}});
    },Qt::QueuedConnection);
}
static void subscribe(bool active)
{
    if(active==meters)return;
    calldata_t args{};
    calldata_set_bool(&args,"active",active);
    if(proc_handler_call(obs_get_proc_handler(),"studio_panel_meters",&args))meters=active;
    calldata_free(&args);
}
static void detach(QProcess *worker)
{
    if(panel!=worker)return;
    keys().clear(0x4400,0x4800);
    subscribe(false);
    obs_websocket_unregister_event_callback(onEvent,nullptr);
    panel.clear();
}

struct Snapshot {
    QSet<obs_scene_t *> visited;
    QJsonArray sources;
    bool valid=true;
    void walk(obs_scene_t *scene)
    {
        if(!scene||visited.contains(scene))return;
        visited.insert(scene);
        obs_scene_enum_items(scene,[](obs_scene_t *,obs_sceneitem_t *item,void *opaque){
            auto &state=*static_cast<Snapshot *>(opaque);
            if(!obs_sceneitem_visible(item))return true;
            auto *src=obs_sceneitem_get_source(item);
            if(!src||!obs_source_enabled(src))return true;
            if(obs_sceneitem_is_group(item)){
                state.walk(obs_sceneitem_group_get_scene(item));
                return true;
            }
            if(auto *child=obs_scene_from_source(src)){state.walk(child);return true;}
            const QByteArray kind(obs_source_get_unversioned_id(src));
            if(kind!="game_capture" && kind!="window_capture" && kind!="monitor_capture")return true;
            QJsonObject info{{"kind",QString::fromUtf8(kind)},{"source",QString::fromUtf8(obs_source_get_name(src))}};
            if(kind!="monitor_capture"){
                calldata_t args{};
                if(!proc_handler_call(obs_source_get_proc_handler(src),"get_hooked",&args))state.valid=false;
                const bool hooked=calldata_bool(&args,"hooked");
                info["hooked"]=hooked;
                if(hooked){
                    info["exe"]=QString::fromUtf8(calldata_string(&args,"executable")).toLower();
                    info["title"]=QString::fromUtf8(calldata_string(&args,"title"));
                    if(info["exe"].toString().isEmpty())state.valid=false;
                }
                calldata_free(&args);
            }
            state.sources.append(info);
            return true;
        },this);
    }
};
// DIRECT_CONTROL
static void receive(QProcess *worker,const QByteArray &line)
{
    const auto request=QJsonDocument::fromJson(line).object();
    const auto id=request.value("id");
    const auto type=request.value("type").toString().toUtf8();
    if(!id.isDouble() || type.isEmpty() || type.contains('\0'))return;
    QJsonObject reply{{"id",id}};
    if(type=="StudioHello"){
        if(!panel){
            panel=worker;
            if(!obs_websocket_register_event_callback(onEvent,nullptr))blog(LOG_WARNING,"Studio event compatibility bridge unavailable");
        }
        if(panel!=worker)reply["error"]="Studio engine unavailable";
    }else if(panel!=worker){
        reply["error"]="Studio disconnected";
    }else if(type=="StudioBindings"){
        auto &registry=keys();
        registry.clear(0x4400,0x4800);
        QJsonArray failed;
        int code=0x4400;
        for(const auto entry:request.value("data").toObject().value("bindings").toArray()){
            const auto binding=entry.toObject();
            const auto macro=binding.value("id").toString();
            const auto combo=binding.value("key").toString();
            if(macro.isEmpty()||combo.isEmpty())continue;
            if(code>=0x4800||!registry.bind(code++,combo,[macro](){
                if(panel)send(panel,{{"event","StudioMacroKey"},{"data",QJsonObject{{"id",macro}}}});
            }))failed.append(macro);
        }
        reply["data"]=QJsonObject{{"failed",failed}};
    }else if(type=="StudioMeters"){
        subscribe(request.value("data").toObject().value("active").toBool());
    }else if(type=="StudioCaptures"){
        OBSSourceAutoRelease current=obs_frontend_get_current_scene();
        auto *scene=obs_scene_from_source(current);
        Snapshot snap;
        snap.walk(scene);
        if(scene&&snap.valid){
            reply["data"]=QJsonObject{{"scene",QString::fromUtf8(obs_source_get_name(current))},{"sources",snap.sources}};
        }else reply["error"]="Capture state unavailable";
    }else if(!directControl(type,request.value("data").toObject(),reply)){
        const auto data=QJsonDocument(request.value("data").toObject()).toJson(QJsonDocument::Compact);
        calldata_t args{};
        calldata_set_string(&args,"request_type",type.constData());
        calldata_set_string(&args,"request_data",data.constData());
        proc_handler_call(obs_websocket_get_ph(),"call_request",&args);
        auto *res=static_cast<obs_websocket_request_response *>(calldata_ptr(&args,"response"));
        if(!res)reply["error"]="Studio engine is loading";
        else if(res->status_code!=100)reply["error"]=res->comment?QString::fromUtf8(res->comment):QStringLiteral("Studio error %1").arg(res->status_code);
        else if(res->response_data)reply["data"]=QJsonDocument::fromJson(QByteArray(res->response_data)).object();
        obs_websocket_request_response_free(res);
        calldata_free(&args);
    }
    send(worker,reply);
}
}
