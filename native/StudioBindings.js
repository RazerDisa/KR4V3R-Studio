  let studioFailed=[];
  const studioArmed=new Map();
  async function syncStudioKeys(){
    studioArmed.clear();
    if(!obs.connected)return;
    const bindings=macros.list.filter(m=>m.global&&m.key).map(({id,key})=>({id,key}));
    try{
      const data=await obs.request('StudioBindings',{bindings});
      studioFailed=data.failed||[];
    }catch{studioFailed=bindings.map(m=>m.id);}
    broadcast({type:'studioKeys',failed:studioFailed});
    if(studioFailed.length)notice('Сочетание занято или не поддерживается. Проверьте кнопки пульта.');
  }
  bus.on('macros',syncStudioKeys);
  obs.on('status',syncStudioKeys);
  obs.on('event',(type,data)=>{
    if(type!=='StudioMacroKey')return;
    const item=macros.list.find(m=>m.id===data.id&&m.global&&m.key);
    if(!item)return;
    if(item.confirm && (studioArmed.get(item.id)||0)<Date.now()){
      studioArmed.set(item.id,Date.now()+3000);
      notice('Нажмите ещё раз для подтверждения: '+item.name);
      return;
    }
    studioArmed.delete(item.id);
    macros.run(item.id).catch(e=>notice(e.message));
  });