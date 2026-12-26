#pragma once
#include <obs-frontend-api.h>
#include <QPointer>
#include <QProcess>
#include <QJsonObject>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSet>
#include "../../plugins/obs-websocket/lib/obs-websocket-api.h"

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
static void receive(QProcess *worker,const QByteArray &line)
{
    const auto request=QJsonDocument::fromJson(line).object();
    const auto id=request.value("id");
    const auto type=request.value("type").toString().toUtf8();
    if(!id.isDouble() || type.isEmpty() || type.contains('\0'))return;
    QJsonObject reply{{"id",id}};
    if(type=="StudioHello"){
        if(!panel && obs_websocket_register_event_callback(onEvent,nullptr))panel=worker;
        if(panel!=worker)reply["error"]="Studio engine unavailable";
    }else if(panel!=worker){
        reply["error"]="Studio disconnected";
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
    }else{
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
