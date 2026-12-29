"""Import into new files only. Preserve rollback manifests from previous Studio builds."""
from pathlib import Path
import json,re,sys,hashlib,uuid,shutil,os
ROOT=Path(__file__).resolve().parents[1]/'config'
DOCK='BasicWindow/ExtraBrowserDocks'
def pack(x):return json.dumps(x,ensure_ascii=False,separators=(',',':'),allow_nan=False)
def require(cond):
    if not cond:raise ValueError()
def plain(p):return not p.is_symlink() and not p.is_junction()
def read(p):
    require(plain(p) and p.is_file() and p.stat().st_size<=67108864)
    return p.read_bytes().decode('utf-8-sig')
def write(p,s):
    p.parent.mkdir(parents=True,exist_ok=True)
    tmp=p.with_name(uuid.uuid4().hex+'.tmp')
    try:
        with tmp.open('xb') as f:f.write(s.encode())
        tmp.replace(p)
    finally:tmp.unlink(missing_ok=True)
def ini(raw):
    result={};section=''
    for line in raw.splitlines():
        head=re.match(r'^\s*\[([^\]]+)\]',line)
        if head:section=head[1];continue
        if '=' not in line or line.strip().startswith(('#',';')):continue
        key,value=line.split('=',1)
        result[section+'/'+key.strip()]=re.sub(r'\\([\\nr])',lambda m:{'n':'\n','r':'\r','\\':'\\'}[m[1]],value)
    return result
def patch(raw,key,value):
    section,name=key.split('/')
    lines=raw.splitlines();head='['+section+']'
    pos=next((i for i,l in enumerate(lines) if l.strip()==head),None)
    if pos is None:
        if value is None:return raw
        pos=len(lines);lines.append(head)
    i=pos+1
    while i<len(lines) and not lines[i].strip().startswith('['):
        if lines[i].partition('=')[0].strip()==name:lines.pop(i)
        else:i+=1
    if value is not None:lines.insert(pos+1,name+'='+value.replace('\\','\\\\').replace('\n','\\n').replace('\r','\\r'))
    return '\n'.join(lines)+'\n'
def sanitize(raw,opt):
    keep=[];section=''
    for line in raw.splitlines():
        text=line.strip()
        if text.startswith('['):section=text[1:].partition(']')[0]
        if section not in ('General','Video','Audio','Hotkeys','Output','SimpleOutput','AdvOut','Stream1','Panels'):continue
        if not opt.get('hotkeys') and section=='Hotkeys':continue
        if not opt.get('audio') and (section=='Audio' or re.match(r'(Track\d+|Audio|RecTracks|StreamMultiTrack|MonitoringDevice)',text,re.I)):continue
        if not opt.get('stream') and (section=='Stream1' or re.match(r'(Stream|VBitrate|ABitrate|Encoder|BindIP|Reconnect|RetryDelay|MaxRetries|VodTrack|Multitrack|UseStream)',text,re.I)):continue
        if re.match(r'(CookieId|Token|Password|StreamKey|FFURL|Auth|UUID)\s*=',text,re.I):continue
        keep.append(line)
    return '\n'.join(keep)
def walk(obj):
    if isinstance(obj,dict):
        yield obj
        for child in obj.values():yield from walk(child)
    elif isinstance(obj,list):
        for child in obj:yield from walk(child)
def entries(folder):
    require(plain(folder))
    return sorted(folder.iterdir(),key=lambda x:x.name) if folder.exists() else []
def scan(root,opt):
    src=Path(opt['source'])
    require(src.is_absolute())
    src=src.resolve(strict=True)
    require(not src.is_relative_to(root) and not root.is_relative_to(src))
    basic=src/'basic';require(plain(basic) and basic.is_dir())
    digest=hashlib.sha256()
    def get(p):
        s=read(p);digest.update(pack([str(p),s]).encode());return s
    user=next((ini(get(src/f)) for f in ('user.ini','global.ini') if (src/f).is_file()),{})
    warnings=[];profiles=[];scenes=[];missing=set();unknown=set();ids=set(opt.get('types',[]))
    for folder in entries(basic/'profiles'):
        if not plain(folder) or not folder.is_dir():continue
        try:
            raw=get(folder/'basic.ini');require('[General]' in raw)
            files={'basic.ini':sanitize(raw,opt)}
            for file in ('recordEncoder.json','service.json','streamEncoder.json'):
                if (folder/file).exists():
                    s=get(folder/file);json.loads(s)
                    if opt.get('stream') or file=='recordEncoder.json':files[file]=s
            profiles.append((ini(raw).get('General/Name') or folder.name,files,user.get('Basic/ProfileDir')==folder.name))
        except Exception:warnings.append('Пропущен профиль '+folder.name)
    for p in entries(basic/'scenes'):
        if p.suffix!='.json':continue
        try:
            scene=json.loads(get(p));require(isinstance(scene['sources'],list) and isinstance(scene['name'],str))
            scene.pop('modules',None)
            if not opt.get('audio'):
                for key in list(scene):
                    if re.fullmatch(r'(DesktopAudioDevice|AuxAudioDevice)\d+',key):scene.pop(key)
            for x in walk(scene):
                if not opt.get('hotkeys'):x.pop('hotkeys',None)
                if isinstance(x.get('id'),str) and 'settings' in x:
                    if ids and x['id'] not in ids and x.get('versioned_id') not in ids:unknown.add(x['id'])
                    if not opt.get('audio'):
                        for k in 'volume balance mixers monitoring_type sync muted push-to-talk push-to-mute kr4v3r_monitor kr4v3r_track1 kr4v3r_track2'.split():x.pop(k,None)
                for k in ('file','local_file','text_file','local_file_path','image_path','value'):
                    f=x.get(k)
                    if isinstance(f,str) and not f.startswith(('\\\\','//')) and Path(f).is_absolute() and not Path(f).exists():missing.add(Path(f).name)
            scenes.append((scene['name'],scene,user.get('Basic/SceneCollectionFile')==p.stem))
        except Exception:warnings.append('Пропущена коллекция '+p.name)
    try:docks=[d for d in json.loads(user.get(DOCK) or '[]') if d.get('title') and re.match('https?://',d.get('url',''),re.I)]
    except Exception:docks=[];warnings.append('Не удалось прочитать список веб-панелей.')
    summary=dict(profiles=[p[0] for p in profiles],scenes=[s[0] for s in scenes],digest=digest.hexdigest(),warnings=warnings,docks=len(docks),unknown=sorted(unknown),missing=sorted(missing))
    return summary,profiles,scenes,docks
def migrate(root,opt):
    root=root.resolve();base=root/'obs-studio';basic=base/'basic';backups=root/'studio-migrations';latest=backups/'latest.json';user=base/'user.ini'
    for p in (base,basic,basic/'profiles',basic/'scenes',backups):require(plain(p) and (not p.exists() or p.is_dir()))
    raw=read(user) if user.exists() else '';current=ini(raw);updated=raw
    def target(item):
        require(re.fullmatch('Imported_[0-9a-f]{16}',item['id']))
        return basic/'profiles'/item['id'] if item['profile'] else basic/'scenes'/(item['id']+'.json')
    if opt['action']=='undo':
        uid=json.loads(read(latest))['id'];require(re.fullmatch('[0-9a-f-]{36}',uid))
        folder=backups/uid;require(plain(folder))
        plan=json.loads(read(folder/'manifest.json'));prior=ini(read(folder/'user.ini'))
        for key,val in plan['keys'].items():
            if key==DOCK:
                rest=[d for d in json.loads(current.get(key) or '[]') if d.get('uuid') not in plan['added']]
                updated=patch(updated,key,pack(rest) if rest else prior.get(key))
            elif current.get(key)==val:updated=patch(updated,key,prior.get(key))
        recovery=folder/('recovery-'+str(uuid.uuid4()));write(recovery/'user.ini',raw);moved=[]
        try:
            for item in plan['items']:
                for suffix in ([''] if item['profile'] else ['','.bak']):
                    src=Path(str(target(item))+suffix);require(plain(src))
                    if src.exists():moved.append((src.rename(recovery/src.name),src))
            write(user,updated)
            if plan.get('previous'):write(latest,pack(dict(id=plan['previous'])))
            else:latest.unlink()
        except Exception:
            for frm,to in reversed(moved):frm.rename(to)
            write(user,raw);raise
        return dict(message='Перенос отменён. Копии сохранены в config/studio-migrations.')
    summary,profiles,scenes,docks=scan(root,opt)
    if opt['action']=='scan':return summary
    require(opt['action']=='apply' and summary['digest']==opt['digest'])
    uid=str(uuid.uuid4());folder=backups/uid;folder.mkdir(parents=True)
    previous=json.loads(read(latest))['id'] if latest.exists() else None
    keys={};added=[];items=[];created=[]
    for category,records in [('profiles',profiles),('scenes',scenes)]:
        profile=category=='profiles';used=set()
        for p in entries(basic/category):
            require(plain(p))
            if profile and (p/'basic.ini').exists():used.add(ini(read(p/'basic.ini')).get('General/Name','').lower())
            if not profile and p.suffix=='.json':used.add(json.loads(read(p)).get('name','').lower())
        for i,(label,data,active) in enumerate(records):
            if i not in opt.get(category,[]):continue
            label=re.sub(r'[\r\n\x00]',' ',label).strip() or 'OBS';name=label;n=1
            while name.lower() in used:name=f'{label} (OBS {n})';n+=1
            used.add(name.lower())
            item=dict(id='Imported_'+uuid.uuid4().hex[:16],profile=profile)
            if profile:data['basic.ini']=patch(data['basic.ini'],'General/Name',name)
            else:data={'scene':pack(dict(data,name=name))}
            items.append((item,data))
            key='Basic/Profile' if profile else 'Basic/SceneCollection'
            if active or key not in keys:
                keys[key]=name;keys['Basic/ProfileDir' if profile else 'Basic/SceneCollectionFile']=item['id']
    if opt.get('docks'):
        existing=json.loads(current.get(DOCK) or '[]')
        for d in docks:
            if any(x.get('title')==d['title'] or x.get('url')==d['url'] for x in existing):continue
            added.append(uuid.uuid4().hex);existing.append(dict(uuid=added[-1],url=d['url'],title=d['title']))
        if added:keys[DOCK]=pack(existing)
    require(items or added)
    for key,val in keys.items():updated=patch(updated,key,val)
    write(folder/'user.ini',raw);write(folder/'manifest.json',pack(dict(previous=previous,items=[item for item,data in items],keys=keys,added=added)))
    try:
        for item,files in items:
            p=target(item);p.parent.mkdir(parents=True,exist_ok=True)
            if item['profile']:p.mkdir()
            else:p.touch(exist_ok=False)
            created.append(p)
            for k,v in files.items():write(p/k if item['profile'] else p,v)
        write(user,updated);write(latest,pack(dict(id=uid)))
    except Exception:
        write(user,raw)
        for p in reversed(created):
            if p.is_dir():shutil.rmtree(p)
            else:p.unlink(missing_ok=True)
        raise
    return dict(message='Перенос завершён. Резервная копия в config/studio-migrations.')
if __name__=='__main__':
    try:print(json.dumps(migrate(ROOT,json.load(sys.stdin.buffer))))
    except Exception:print(json.dumps(dict(error='Проверьте папку OBS и повторите сканирование. Исходные данные могли измениться.')))
