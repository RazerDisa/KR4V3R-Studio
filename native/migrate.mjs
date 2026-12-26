// Runs locally from services/. Only new profiles/scenes and selected user.ini keys are installed.
import fs from 'node:fs';
import path from 'node:path';
import {fileURLToPath,pathToFileURL} from 'node:url';
import {randomUUID,createHash} from 'node:crypto';
const {join,resolve,dirname}=path;
const has=fs.existsSync;
const mkdir=p=>fs.mkdirSync(p,{recursive:true});
function required(ok,msg='Неверный формат данных OBS.'){if(!ok) throw new Error(msg)}
function read(p){
  const stat=fs.lstatSync(p);
  required(stat.isFile() && stat.size<=64*1024*1024,'Проверьте размер и тип файла.');
  return fs.readFileSync(p,'utf8').replace(/^\uFEFF/,'');
}
function atomic(p,text){
  mkdir(dirname(p));
  const temp=p+'.'+randomUUID()+'.tmp';
  try{fs.writeFileSync(temp,text,{flag:'wx',mode:0o600});fs.renameSync(temp,p)}
  finally{fs.rmSync(temp,{force:true})}
}
const encode=s=>s.replaceAll('\\','\\\\').replaceAll('\n','\\n').replaceAll('\r','\\r');
const decode=s=>s.replace(/\\([\\nr])/g,(_,v)=>v==='n'?'\n':v==='r'?'\r':'\\');
function ini(text){
  let group='';
  const out=new Map();
  for(const line of text.split(/\r?\n/)){
    const section=line.match(/^\s*\[([^\]]+)\]/);
    if(section){group=section[1];continue}
    const k=line.indexOf('=');
    if(k>0 && !/^\s*[#;]/.test(line))out.set(group+'/'+line.slice(0,k).trim(),decode(line.slice(k+1)));
  }
  return out;
}
function patch(text,key,value){
  const [section,name]=key.split('/');
  const lines=text.split(/\r?\n/);
  let start=lines.findIndex(l=>l.trim()==='['+section+']');
  if(start<0){if(value==null)return text; start=lines.push('['+section+']')-1}
  let i=start+1;
  while(i<lines.length&&!lines[i].trim().startsWith('[')){
    if(lines[i].split('=')[0].trim()===name){lines.splice(i,1);continue}
    i++;
  }
  if(value!=null)lines.splice(start+1,0,name+'='+encode(value));
  return lines.join('\n');
}
function sanitize(text,options){
  let section='';
  return text.split(/\r?\n/).filter(line=>{
    if(line.startsWith('['))section=line.slice(1).split(']')[0];
    if(!['General','Video','Audio','Hotkeys','Output','SimpleOutput','AdvOut','Stream1','Panels'].includes(section))return false;
    if(!options.audio && (section==='Audio'||/^(Track\d+|Audio|RecTracks|StreamMultiTrack|MonitoringDevice)/i.test(line)))return false;
    if(!options.hotkeys&&section==='Hotkeys')return false;
    if(!options.stream && (/^(Stream|VBitrate|ABitrate|Encoder|BindIP|Reconnect|RetryDelay|MaxRetries|VodTrack|Multitrack|UseStream)/i.test(line)||section==='Stream1'))return false;
    return !/^(CookieId|Token|Password|StreamKey|FFURL|Auth|UUID)=/i.test(line)
  }).join('\n');
}
const audioKey=/^(DesktopAudioDevice|AuxAudioDevice)\d+$/;
function walk(obj,fn){
  if(!obj||typeof obj!=='object')return;
  fn(obj);
  for(const x of Object.values(obj))walk(x,fn);
}
function sceneCopy(data,opt){
  const s=structuredClone(data);
  delete s.modules; // never activate third-party scripts from the original collection
  if(!opt.audio)for(const k of Object.keys(s))if(audioKey.test(k))delete s[k];
  walk(s,x=>{
    if(!opt.hotkeys)delete x.hotkeys;
    if(!opt.audio&&x.id&&x.settings)
      for(const key of ['volume','balance','mixers','monitoring_type','sync','muted','push-to-talk','push-to-mute','kr4v3r_monitor','kr4v3r_track1','kr4v3r_track2'])delete x[key];
  });
  return s;
}
function dir(p){
  if(!has(p))return [];
  required(fs.lstatSync(p).isDirectory(),'Ссылки на каталоги не поддерживаются.');
  return fs.readdirSync(p,{withFileTypes:true});
}
function parseDocks(raw){
  const data=JSON.parse(raw||'[]');
  required(Array.isArray(data));
  return data;
}
const dockKey='BasicWindow/ExtraBrowserDocks';
function inspect(root,src,opt){
  required(path.isAbsolute(src));
  src=fs.realpathSync(src);
  const local=fs.realpathSync(root);
  for(const [a,b] of [[local,src],[src,local]]){
    const rel=path.relative(a,b);
    required(rel==='..'||rel.startsWith('..'+path.sep)||path.isAbsolute(rel),'Выберите отдельную папку исходного OBS.');
  }
  const profiles=[],scenes=[],missing=new Set(),unknown=new Set(),warnings=[];
  const ids=new Set(opt.types||[]);
  const hash=createHash('sha256');
  const get=p=>{const t=read(p);hash.update(JSON.stringify([p,t]));return t};
  const sourceIni=has(join(src,'user.ini'))?'user.ini':'global.ini';
  const user=ini(has(join(src,sourceIni))?get(join(src,sourceIni)):'');
  const basic=join(src,'basic');
  required(has(basic)&&fs.lstatSync(basic).isDirectory(),'Выберите папку obs-studio с каталогом basic.');
  for(const d of dir(join(basic,'profiles'))){
    if(!d.isDirectory())continue;
    const folder=join(basic,'profiles',d.name);
    try{
      const text=get(join(folder,'basic.ini'));
      const name=ini(text).get('General/Name')||d.name;
      required(text.includes('[General]'));
      const files={'basic.ini':text};
      for(const key of ['service.json','streamEncoder.json','recordEncoder.json']){
        const file=join(folder,key);
        if(has(file)){files[key]=get(file);JSON.parse(files[key])}
      }
      profiles.push({name,files,active:user.get('Basic/ProfileDir')===d.name});
    }catch{warnings.push('Пропущен профиль '+d.name)}
  }
  for(const d of dir(join(basic,'scenes'))){
    if(!d.isFile()||!d.name.endsWith('.json'))continue;
    try{
      const scene=JSON.parse(get(join(basic,'scenes',d.name)));
      required(Array.isArray(scene.sources)&&typeof scene.name==='string');
      walk(scene,x=>{
        if(x.id&&x.settings&&typeof x.id==='string'&&ids.size&&!ids.has(x.id)&&!ids.has(x.versioned_id))unknown.add(x.id);
        for(const k of ['file','local_file','text_file','local_file_path','image_path','value']){
          const file=x[k];
          if(typeof file==='string'&&path.isAbsolute(file)&&!file.startsWith('\\\\')&&!file.startsWith('//')&&!has(file))missing.add(path.basename(file));
        }
      });
      scenes.push({name:scene.name,data:scene,active:user.get('Basic/SceneCollectionFile')===d.name.slice(0,-5)});
    }catch{warnings.push('Пропущена коллекция '+d.name)}
  }
  let docks=[];
  try{docks=parseDocks(user.get(dockKey)).filter(d=>typeof d?.title==='string'&&d.title&&typeof d.url==='string'&&/^https?:\/\//i.test(d.url))}
  catch{warnings.push('Не удалось прочитать список веб-панелей.')}
  return {profiles,scenes,docks,summary:{digest:hash.digest('hex'),profiles:profiles.map(x=>x.name),scenes:scenes.map(x=>x.name),docks:docks.length,missing:[...missing],unknown:[...unknown],warnings}};
}
const profileKey='Basic/Profile',dirKey='Basic/ProfileDir',sceneKey='Basic/SceneCollection',fileKey='Basic/SceneCollectionFile';
export function migrate(root,opt){
  const base=join(root,'obs-studio'),backups=join(root,'studio-migrations'),userFile=join(base,'user.ini');
  const basic=join(base,'basic');
  const latest=join(backups,'latest.json');
  for(const p of [base,basic,join(basic,'profiles'),join(basic,'scenes'),backups])
    if(has(p))required(fs.lstatSync(p).isDirectory(),'Нельзя переносить данные через ссылки.');
  const raw=has(userFile)?read(userFile):'';
  const current=ini(raw);
  if(opt.action==='scan')return inspect(root,opt.source,opt).summary;
  function location(id){
    required(/^[0-9a-f-]{36}$/.test(id));
    return join(backups,id)
  }
  function itemPath(item){
    required(/^Imported_[0-9a-f]{16}$/.test(item.id));
    return item.profile?join(basic,'profiles',item.id):join(basic,'scenes',item.id+'.json');
  }
  if(opt.action==='undo'){
    const id=JSON.parse(read(latest)).id;
    const folder=location(id);
    const plan=JSON.parse(read(join(folder,'manifest.json')));
    const previous=ini(read(join(folder,'user.ini')));
    let next=raw;
    for(const [key,val] of Object.entries(plan.keys)){
      if(key===dockKey){
        const kept=parseDocks(current.get(key)).filter(d=>!plan.added.includes(d.uuid));
        next=patch(next,key,kept.length?JSON.stringify(kept):previous.get(key));
      }else if(current.get(key)===val)next=patch(next,key,previous.get(key));
    }
    const moved=[];
    const recovery=join(folder,'recovery-'+randomUUID());
    atomic(join(recovery,'user.ini'),raw);
    try{
      for(const item of plan.items){
        const p=itemPath(item);
        for(const suffix of item.profile?['']:['','.bak']){
          if(!has(p+suffix))continue;
          const dest=join(recovery,path.basename(p)+suffix);
          fs.renameSync(p+suffix,dest); moved.push([dest,p+suffix]);
        }
      }
      atomic(userFile,next);
      if(plan.previous)atomic(latest,JSON.stringify({id:plan.previous}));
      else fs.unlinkSync(latest);
    }catch(e){
      for(const [a,b] of moved.reverse())fs.renameSync(a,b);
      atomic(userFile,raw);throw e;
    }
    return {message:'Перенос отменён. Копии сохранены в config/studio-migrations.'};
  }
  required(opt.action==='apply');
  const data=inspect(root,opt.source,opt);
  required(data.summary.digest===opt.digest,'Данные OBS изменились. Повторите проверку.');
  const id=randomUUID(),folder=location(id),items=[],keys={},added=[];
  const previous=has(latest)?JSON.parse(read(latest)).id:null;
  const counts=[];
  for(const profile of [true,false]){
    const category=profile?'profiles':'scenes';
    const used=new Set();
    for(const entry of dir(join(basic,category))){
      const p=join(basic,category,entry.name);
      if(profile && entry.isDirectory() && has(join(p,'basic.ini')))used.add(ini(read(join(p,'basic.ini'))).get('General/Name')?.toLowerCase());
      if(!profile&&entry.isFile()&&entry.name.endsWith('.json'))used.add(JSON.parse(read(p)).name?.toLowerCase());
    }
    const chosen=data[category].filter((x,i)=>opt[category]?.includes(i));
    counts.push(chosen.length);
    for(const x of chosen){
      const label=x.name.replace(/[\r\n\0]/g,' ').trim()||'OBS';
      let name=label,n=1;
      while(used.has(name.toLowerCase()))name=label+' (OBS '+(n++)+')';
      used.add(name.toLowerCase());
      const item={id:'Imported_'+randomUUID().replaceAll('-','').slice(0,16),profile};
      required(!has(itemPath(item)));
      const files=profile?{'basic.ini':patch(sanitize(x.files['basic.ini'],opt),'General/Name',name)}:
        {scene:JSON.stringify({...sceneCopy(x.data,opt),name})};
      if(profile)for(const file of ['recordEncoder.json',...(opt.stream?['service.json','streamEncoder.json']:[])])
        if(x.files[file])files[file]=x.files[file];
      items.push({...item,files});
      if(x.active||x===chosen[0]){
        keys[profile?profileKey:sceneKey]=name;
        keys[profile?dirKey:fileKey]=item.id;
      }
    }
  }
  if(opt.docks){
    const docks=parseDocks(current.get(dockKey));
    for(const d of data.docks){
      if(docks.some(x=>x.url===d.url||x.title===d.title))continue;
      const uuid=randomUUID().replaceAll('-','');
      docks.push({uuid,title:d.title,url:d.url});added.push(uuid);
    }
    if(added.length)keys[dockKey]=JSON.stringify(docks);
  }
  required(items.length||added.length,'Нет новых элементов для переноса.');
  let next=raw;
  for(const [k,v] of Object.entries(keys))next=patch(next,k,v);
  atomic(join(folder,'user.ini'),raw);
  atomic(join(folder,'manifest.json'),JSON.stringify({previous,items:items.map(({profile,id})=>({profile,id})),keys,added}));
  const created=[];
  try{
    for(const item of items){
      const p=itemPath(item);
      mkdir(dirname(p));
      if(item.profile)fs.mkdirSync(p);
      created.push(p);
      for(const [key,text] of Object.entries(item.files))atomic(item.profile?join(p,key):p,text);
    }
    atomic(userFile,next);
    atomic(latest,JSON.stringify({id}));
  }catch(e){
    atomic(userFile,raw);
    for(const p of created)fs.rmSync(p,{recursive:true,force:true});
    throw e;
  }
  return {message:'Перенесено профилей — '+counts[0]+', коллекций — '+counts[1]+', веб-панелей — '+added.length+'. Резервная копия в config/studio-migrations.'};
}
if(process.argv[1]&&pathToFileURL(process.argv[1]).href===import.meta.url){
  try{
    const root=resolve(dirname(fileURLToPath(import.meta.url)),'../config');
    const result=migrate(root,JSON.parse(fs.readFileSync(0,'utf8')));
    console.log(JSON.stringify(result));
  }catch(e){
    console.log(JSON.stringify({error:e.message.match(/^[А-ЯЁ]/)?e.message:'Не удалось завершить операцию. Проверьте файлы, права и свободное место.'}));
    process.exitCode=1;
  }
}
