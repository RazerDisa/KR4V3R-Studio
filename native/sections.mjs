import {createInterface} from 'node:readline';
const allowed={
  "category": [
    "enabled",
    "onlyLive",
    "gameSeconds",
    "desktopSeconds",
    "useProcesses",
    "announce",
    "announceText"
  ],
  "shout": [
    "autoRaid",
    "announce",
    "command",
    "text"
  ],
  "clips": [
    "enabled",
    "clip",
    "clipDuration",
    "marker",
    "replay",
    "useMic",
    "sensitivity",
    "cooldown",
    "maxPerStream"
  ],
  "tts": [
    "enabled",
    "volume",
    "prefix",
    "voiceCommand",
    "maxDuration",
    "defaultVoice"
  ]
};
const pick=(page,obj)=>Object.fromEntries(allowed[page].filter(k=>Object.hasOwn(obj,k)).map(k=>[k,obj[k]]));
export async function section(s,page,op='',id='',p={}){
  switch(page){
    case 'category': {
      if(op==='save')s.autoCategory.setSettings(pick(page,p));
      if(op==='check')await s.autoCategory.tick();
      if(op==='undo')await s.autoCategory.undo();
      const st=s.autoCategory.public();
      return {title:st.current?.title||st.current?.exe,settings:pick(page,st.settings)};
    }
    case 'shout':
      if(op==='save')s.saveNative('shoutout',{...s.config.shoutout,...pick(page,p)});
      if(op==='send')await s.shoutout({login:p.login});
      return {settings:pick(page,s.config.shoutout)};
    case 'clips':
      if(op==='save')s.saveNative('highlights',s.highlights.setSettings({...s.highlights.settings,...pick(page,p)}));
      return {settings:pick(page,s.highlights.settings)};
    case 'tts': {
      const t=s.tts;
      if(op==='save')t.settings.update(pick(page,p));
      if(['skip','clear','togglePause','say'].includes(op))await t.control(op,p);
      const {queue,players,paused}=t.summary(),v=t.settings.data;
      return {queue,players,paused,voices:v.voices.filter(x=>x.enabled).map(x=>x.id),settings:pick(page,v)};
    }
    case 'deck':
      if(op==='run')await s.runMacro(id);
      return {macros:s.macros.list.map(({id,name})=>({id,name}))};
    case 'donate':
      if(op==='save')s.editNativeGoal(id,p);
      return {goals:s.nativeGoals().map(({goalId,title,target,total,currency})=>({goalId,title,target,total,currency}))};
    default: throw Error('Неизвестный раздел Studio');
  }
}
export function attachSections(service,mode){
 const input=createInterface({input:process.stdin,crlfDelay:Infinity});
 input.on('line',async line=>{
   if(!line.startsWith('SECTION '))return;
   let req;
   try{req=JSON.parse(line.slice(8))}catch{return}
   const {page,op,id,fields}=req;
   if((mode==='donate')!==(page==='donate'))return;
   const reply=data=>process.stdout.write('SECTION '+JSON.stringify({page,...data})+'\n');
   try{reply({state:await section(service,page,op,id,fields)})}
   catch(e){reply({error:String(e.message).slice(0,200)})}
 });
}
