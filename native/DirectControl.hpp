// Called only on the main Qt thread. Return false for legacy panel operations.
static bool directControl(const QByteArray &type,const QJsonObject &args,QJsonObject &reply)
{
    auto fail=[&](QString msg){reply["error"]=msg;return true;};
    auto ok=[&](QJsonObject result=QJsonObject{}){reply["data"]=result;return true;};
    auto name=[&](const char *k){return args.value(k).toString().toUtf8();};
    auto str=[](const char *s){return QString::fromUtf8(s?s:"");};
    if(type=="GetVersion")return ok({{"obsVersion",str(obs_get_version_string())},{"studioNative",true}});
    if(type=="GetStudioModeEnabled")return ok({{"studioModeEnabled",obs_frontend_preview_program_mode_active()}});
    if(type=="SetStudioModeEnabled"&&args.value("studioModeEnabled").isBool()){
        obs_frontend_set_preview_program_mode(args.value("studioModeEnabled").toBool());return ok();
    }
    if(type=="TriggerStudioModeTransition"){
        if(!obs_frontend_preview_program_mode_active())return fail(QStringLiteral("Включите режим студии"));
        obs_frontend_preview_program_trigger_transition();return ok();
    }
    if(type=="GetCurrentProgramScene"||type=="GetSceneList"||type=="GetCurrentPreviewScene"){
        OBSSourceAutoRelease current=obs_frontend_get_current_scene();
        OBSSourceAutoRelease preview=obs_frontend_preview_program_mode_active()?obs_frontend_get_current_preview_scene():nullptr;
        QJsonObject data;
        if(current)data["currentProgramSceneName"]=str(obs_source_get_name(current));
        if(preview)data["currentPreviewSceneName"]=str(obs_source_get_name(preview));
        if(type=="GetSceneList"){
            obs_frontend_source_list list{};
            obs_frontend_get_scenes(&list);
            QJsonArray rows;
            for(size_t i=0;i<list.sources.num;++i){
                auto *src=list.sources.array[i];
                rows.append(QJsonObject{{"sceneName",str(obs_source_get_name(src))},{"sceneUuid",str(obs_source_get_uuid(src))},{"sceneIndex",int(i)}});
            }
            obs_frontend_source_list_free(&list);
            data["scenes"]=rows;
        }
        return ok(data);
    }
    if(type=="SetCurrentProgramScene"||type=="SetCurrentPreviewScene"||type=="GetSceneItemList"||
       type=="GetSceneItemId"||type=="GetSceneItemEnabled"||type=="SetSceneItemEnabled"){
        OBSSourceAutoRelease src=obs_get_source_by_name(name("sceneName").constData());
        auto *scene=src?obs_scene_from_source(src):nullptr;
        if(!scene)return fail(QStringLiteral("Сцена недоступна"));
        if(type=="SetCurrentProgramScene"){obs_frontend_set_current_scene(src);return ok();}
        if(type=="SetCurrentPreviewScene"){
            if(!obs_frontend_preview_program_mode_active())return fail(QStringLiteral("Включите режим студии"));
            obs_frontend_set_current_preview_scene(src);return ok();
        }
        if(type=="GetSceneItemList"){
            QJsonArray rows;
            obs_scene_enum_items(scene,[](obs_scene_t *,obs_sceneitem_t *item,void *opaque){
                auto *out=static_cast<QJsonArray *>(opaque);
                auto *child=obs_sceneitem_get_source(item);
                if(child)out->append(QJsonObject{{"sourceName",QString::fromUtf8(obs_source_get_name(child))},
                    {"inputKind",QString::fromUtf8(obs_source_get_unversioned_id(child))},
                    {"sceneItemId",double(obs_sceneitem_get_id(item))},{"sceneItemEnabled",obs_sceneitem_visible(item)},
                    {"sceneItemIndex",int(out->size())},{"isGroup",obs_sceneitem_is_group(item)}});
                return true;
            },&rows);
            return ok({{"sceneItems",rows}});
        }
        if(type=="GetSceneItemId"&&args.contains("searchOffset"))return false;
        OBSSceneItem item=type=="GetSceneItemId"?obs_scene_find_source(scene,name("sourceName").constData()):
            obs_scene_find_sceneitem_by_id(scene,args.value("sceneItemId").toInteger(-1));
        if(!item||!obs_sceneitem_get_source(item))return fail(QStringLiteral("Источник отсутствует на сцене"));
        if(type=="SetSceneItemEnabled"){
            const auto v=args.value("sceneItemEnabled");
            if(!v.isBool())return fail(QStringLiteral("Укажите видимость"));
            if(obs_sceneitem_visible(item)!=v.toBool()&&!obs_sceneitem_set_visible(item,v.toBool()))
                return fail(QStringLiteral("Не удалось изменить видимость"));
        }
        return ok({{"sceneItemId",double(obs_sceneitem_get_id(item))},{"sceneItemEnabled",obs_sceneitem_visible(item)}});
    }
    if(type=="GetInputMute"||type=="SetInputMute"||type=="ToggleInputMute"||
       type=="GetInputVolume"||type=="SetInputVolume"||type=="TriggerMediaInputAction"||
       type=="SetInputSettings"||type=="GetInputSettings"){
        OBSSourceAutoRelease src=obs_get_source_by_name(name("inputName").constData());
        if(!src||obs_source_removed(src))return fail(QStringLiteral("Источник недоступен"));
        if(type=="GetInputSettings"||type=="SetInputSettings"){
            const auto patch=args.value("inputSettings").toObject();
            if(type=="SetInputSettings"){
                if(patch.size()!=1||!patch.value("text").isString()||!args.value("overlay").toBool(true))return false;
                OBSDataAutoRelease cfg=obs_data_create();
                obs_data_set_string(cfg,"text",patch.value("text").toString().toUtf8().constData());
                obs_source_update(src,cfg);
                return ok();
            }
            OBSDataAutoRelease cfg=obs_source_get_settings(src);
            return ok({{"inputKind",str(obs_source_get_unversioned_id(src))},{"inputSettings",QJsonDocument::fromJson(obs_data_get_json(cfg)).object()}});
        }
        if(type=="TriggerMediaInputAction"){
            if(!(obs_source_get_output_flags(src)&OBS_SOURCE_CONTROLLABLE_MEDIA))return fail(QStringLiteral("Источник не поддерживает воспроизведение"));
            auto op=name("mediaAction");
            if(op.endsWith("_RESTART"))obs_source_media_restart(src);
            else if(op.endsWith("_PLAY"))obs_source_media_play_pause(src,false);
            else if(op.endsWith("_PAUSE"))obs_source_media_play_pause(src,true);
            else if(op.endsWith("_STOP"))obs_source_media_stop(src);
            else if(op.endsWith("_NEXT"))obs_source_media_next(src);
            else if(op.endsWith("_PREVIOUS"))obs_source_media_previous(src);
            else return false;
            return ok();
        }
        if(!(obs_source_get_output_flags(src)&OBS_SOURCE_AUDIO))return fail(QStringLiteral("У источника нет звука"));
        if(type.endsWith("Mute")){
            if(type=="ToggleInputMute")obs_source_set_muted(src,!obs_source_muted(src));
            if(type=="SetInputMute"){
                if(!args.value("inputMuted").isBool())return fail(QStringLiteral("Не указан режим звука"));
                obs_source_set_muted(src,args.value("inputMuted").toBool());
            }
            return ok({{"inputMuted",obs_source_muted(src)}});
        }
        if(type=="SetInputVolume"){
            const auto db=args.value("inputVolumeDb"),mul=args.value("inputVolumeMul");
            if(db.isDouble()==mul.isDouble())return fail(QStringLiteral("Проверьте громкость"));
            double gain=mul.toDouble();
            if(db.isDouble()){
                if(db.toDouble() < -100||db.toDouble()>26)return fail(QStringLiteral("Громкость вне диапазона"));
                gain=std::pow(10.0,db.toDouble()/20.);
            }
            if(gain<0||gain>20)return fail(QStringLiteral("Громкость вне диапазона"));
            obs_source_set_volume(src,float(gain));
        }
        const double gain=obs_source_get_volume(src);
        return ok({{"inputVolumeMul",gain},{"inputVolumeDb",gain>0?20*std::log10(gain):-100.}});
    }
    if(type=="GetSourceFilter"||type=="SetSourceFilterEnabled"){
        OBSSourceAutoRelease src=obs_get_source_by_name(name("sourceName").constData());
        if(!src)return fail(QStringLiteral("Источник не найден"));
        OBSSourceAutoRelease filter=obs_source_get_filter_by_name(src,name("filterName").constData());
        if(!filter)return fail(QStringLiteral("Фильтр не найден"));
        if(type=="SetSourceFilterEnabled"){
            if(!args.value("filterEnabled").isBool())return fail(QStringLiteral("Не указан режим фильтра"));
            obs_source_set_enabled(filter,args.value("filterEnabled").toBool());
        }
        OBSDataAutoRelease cfg=obs_source_get_settings(filter);
        return ok({{"filterEnabled",obs_source_enabled(filter)},{"filterKind",str(obs_source_get_id(filter))},
                   {"filterSettings",QJsonDocument::fromJson(obs_data_get_json(cfg)).object()}});
    }
    if(type=="PauseRecord"||type=="ResumeRecord"||type=="ToggleRecordPause"){
        if(!obs_frontend_recording_active())return fail(QStringLiteral("Запись не запущена"));
        obs_frontend_recording_pause(type=="ToggleRecordPause"?!obs_frontend_recording_paused():type=="PauseRecord");
        return ok();
    }
    if(type=="SaveReplayBuffer"){
        if(!obs_frontend_replay_buffer_active())return fail(QStringLiteral("Буфер повтора выключен"));
        obs_frontend_replay_buffer_save();return ok();
    }
    struct Output {const char *kind;bool (*active)();void (*start)();void (*stop)();obs_output_t *(*get)();};
    const Output outputs[]={
        {"Stream",obs_frontend_streaming_active,obs_frontend_streaming_start,obs_frontend_streaming_stop,obs_frontend_get_streaming_output},
        {"Record",obs_frontend_recording_active,obs_frontend_recording_start,obs_frontend_recording_stop,obs_frontend_get_recording_output},
        {"ReplayBuffer",obs_frontend_replay_buffer_active,obs_frontend_replay_buffer_start,obs_frontend_replay_buffer_stop,obs_frontend_get_replay_buffer_output},
        {"VirtualCam",obs_frontend_virtualcam_active,obs_frontend_start_virtualcam,obs_frontend_stop_virtualcam,obs_frontend_get_virtualcam_output}};
    for(const auto &out:outputs){
        const QByteArray k(out.kind);
        if(type=="Get"+k+"Status"){
            QJsonObject state{{"outputActive",out.active()}};
            if(k=="Record")state["outputPaused"]=obs_frontend_recording_paused();
            OBSOutputAutoRelease handle=out.get();
            if(handle&&out.active()){
                const auto frames=obs_output_get_total_frames(handle);
                const auto ms=qint64(double(frames)*double(obs_get_frame_interval_ns())/1000000.0);
                state["outputBytes"]=double(obs_output_get_total_bytes(handle));
                state["outputTotalFrames"]=frames;
                state["outputSkippedFrames"]=obs_output_get_frames_dropped(handle);
                state["outputReconnecting"]=obs_output_reconnecting(handle);
                state["outputDuration"]=double(ms);
                state["outputTimecode"]=QString("%1:%2:%3.%4").arg(ms/3600000,2,10,QChar('0')).arg(ms/60000%60,2,10,QChar('0')).arg(ms/1000%60,2,10,QChar('0')).arg(ms%1000,3,10,QChar('0'));
            }
            return ok(state);
        }
        if(type=="Start"+k||type=="Stop"+k||type=="Toggle"+k){
            const bool active=out.active();
            const bool start=type=="Toggle"+k?!active:type=="Start"+k;
            if(start==active)return fail(start?QStringLiteral("Уже запущено"):QStringLiteral("Уже остановлено"));
            if(start)out.start();else out.stop();
            return ok();
        }
    }
    return false;
}
