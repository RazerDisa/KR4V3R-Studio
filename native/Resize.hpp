#pragma once
// Overlays of Studio have a real width and height that can be dragged with the mouse on the scene.
// A side handle changes the size of the overlay itself: letters keep their size and the text is laid out again.
// A corner enlarges the whole picture as in OBS, Shift + corner changes both sides freely.
#include <obs.hpp>
#include <QString>
#include <QUrl>
#include <cmath>
#include <string>
namespace StudioResize {
// Pages of the local services: the browser cannot follow the mouse, so they are resized when the button is released.
inline bool web(obs_source_t *source){
    if(!source||QByteArray(obs_source_get_unversioned_id(source))!="browser_source")return false;
    OBSDataAutoRelease cfg=obs_source_get_settings(source);
    const QUrl url(QString::fromUtf8(obs_data_get_string(cfg,"url")));
    return !obs_data_get_bool(cfg,"is_local_file")&&(url.host()=="127.0.0.1"||url.host()=="localhost")&&(url.port()==3000||url.port()==3777);
}
// The current size of an overlay. With width and height it is changed at once.
inline bool size(obs_source_t *source,long long &width,long long &height,bool change=false){
    if(web(source)){
        OBSDataAutoRelease cfg=obs_source_get_settings(source);
        if(change&&(width!=obs_data_get_int(cfg,"width")||height!=obs_data_get_int(cfg,"height"))){
            OBSDataAutoRelease next=obs_data_create();
            obs_data_set_int(next,"width",qBound(80LL,width,3840LL));obs_data_set_int(next,"height",qBound(40LL,height,2160LL));
            obs_source_update(source,next);
        }
        width=obs_data_get_int(cfg,"width");height=obs_data_get_int(cfg,"height");
        return width>0&&height>0;
    }
    if(!source||QByteArray(obs_source_get_unversioned_id(source)).left(7)!="kr4v3r_")return false;
    calldata_t data;
    uint8_t stack[256];
    calldata_init_fixed(&data,stack,sizeof(stack));
    calldata_set_int(&data,"width",change?width:0);
    calldata_set_int(&data,"height",change?height:0);
    if(!proc_handler_call(obs_source_get_proc_handler(source),"studio_size",&data))return false;
    width=calldata_int(&data,"width");height=calldata_int(&data,"height");
    return width>0&&height>0;
}
inline bool overlay(obs_sceneitem_t *item){
    long long w=0,h=0;
    return item&&obs_sceneitem_get_bounds_type(item)==OBS_BOUNDS_NONE&&size(obs_sceneitem_get_source(item),w,h);
}
// want: wanted size on the scene, before the rotation. Returns the size that was really set.
inline bool drag(obs_sceneitem_t *item,vec2 &want,bool sides,bool ends){
    if(!overlay(item))return false;
    vec2 scale;
    obs_sceneitem_crop crop;
    obs_sceneitem_get_scale(item,&scale);obs_sceneitem_get_crop(item,&crop);
    if(std::fabs(scale.x)<.01f||std::fabs(scale.y)<.01f)return false;
    auto *source=obs_sceneitem_get_source(item);
    long long width=0,height=0;
    size(source,width,height);
    const int cutX=crop.left+crop.right,cutY=crop.top+crop.bottom;
    if(sides)width=qMax(1LL,(long long)std::llround(want.x/scale.x)+cutX);
    if(ends)height=qMax(1LL,(long long)std::llround(want.y/scale.y)+cutY);
    if(!size(source,width,height,true))return false;
    want.x=float(width-cutX)*scale.x;want.y=float(height-cutY)*scale.y;
    return true;
}
// What was taken with the mouse. Undo keeps the size next to the position of the item.
struct Grip {std::string uuid;vec2 scale{};};
inline Grip &grip(){static Grip held;return held;}
inline void write(obs_data_t *state){
    if(!state||grip().uuid.empty())return;
    OBSSourceAutoRelease source=obs_get_source_by_uuid(grip().uuid.c_str());
    long long w=0,h=0;
    if(!size(source,w,h))return;
    obs_data_set_string(state,"studio_overlay",grip().uuid.c_str());
    obs_data_set_int(state,"studio_width",w);obs_data_set_int(state,"studio_height",h);
}
inline void take(obs_data_t *state,obs_sceneitem_t *item){
    grip().uuid.clear();
    if(!overlay(item))return;
    grip().uuid=obs_source_get_uuid(obs_sceneitem_get_source(item));
    obs_sceneitem_get_scale(item,&grip().scale);
    write(state);
}
// The zoom of a released page becomes its real size. Equal zoom of both sides is a usual enlargement.
inline void settle(obs_sceneitem_t *item){
    if(!item||!web(obs_sceneitem_get_source(item))||!overlay(item)||grip().uuid!=obs_source_get_uuid(obs_sceneitem_get_source(item)))return;
    vec2 now;
    const auto was=grip().scale;
    obs_sceneitem_get_scale(item,&now);
    if(std::fabs(was.x)<.01f||std::fabs(was.y)<.01f)return;
    const float x=now.x/was.x,y=now.y/was.y;
    if(x<=0||y<=0||std::fabs(x-y)<.005f)return;
    obs_sceneitem_crop crop;
    obs_sceneitem_get_crop(item,&crop);
    auto *source=obs_sceneitem_get_source(item);
    const int cutX=crop.left+crop.right,cutY=crop.top+crop.bottom;
    long long w=0,h=0;
    if(!size(source,w,h))return;
    w=std::llround(float(w-cutX)*x)+cutX;h=std::llround(float(h-cutY)*y)+cutY;
    if(size(source,w,h,true))obs_sceneitem_set_scale(item,&was);
}
inline void restore(const char *text){
    OBSDataAutoRelease state=obs_data_create_from_json(text);
    OBSSourceAutoRelease source=obs_get_source_by_uuid(obs_data_get_string(state,"studio_overlay"));
    long long w=obs_data_get_int(state,"studio_width"),h=obs_data_get_int(state,"studio_height");
    if(source&&w>0&&h>0)size(source,w,h,true);
}
}
