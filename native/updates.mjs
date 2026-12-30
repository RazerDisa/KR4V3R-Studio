import fs from 'node:fs';
import path from 'node:path';
import {createHash} from 'node:crypto';
import {gunzipSync,gzipSync} from 'node:zlib';
import {execFile} from 'node:child_process';
import {promisify} from 'node:util';

export const revision = 1;
const api='https://api.github.com/repos/RazerDisa/KR4V3R-Studio/releases';
const limit=48*1024*1024;
const hash=b=>createHash('sha256').update(b).digest('hex');
const lock=root=>hash(fs.readFileSync(path.join(root,'package-lock.json')));
export const filename=(mode,v)=>'studio-'+mode+'-api3-r'+v+'.json.gz';
const entry=mode=>mode==='panel'?'lib/panel-server.js':'lib/app.js';

export function pack(root,mode,v=revision){
  const files=[];
  function walk(rel){
    for(const d of fs.readdirSync(path.join(root,rel),{withFileTypes:true})){
      const name=rel+'/'+d.name;
      if(d.isDirectory())walk(name);
      else if(d.isFile())files.push([name,fs.readFileSync(path.join(root,name),'base64')]);
      else throw Error('Unsupported file');
    }
  }
  walk('lib'); walk('public');
  const raw=JSON.stringify({mode,v,lock:lock(root),files});
  if(Buffer.byteLength(raw)>128*1024*1024)throw Error('Large module');
  const bytes=gzipSync(raw);
  if(bytes.length>limit)throw Error('Large archive');
  return bytes;
}

const cache=root=>path.join(root,'.studio-api3-'+lock(root).slice(0,16));
export function choose(root,mode,enabled=true){
  if(enabled){
    try{
      const dir=cache(root);
      const versions=fs.readdirSync(dir).filter(n=>/^[1-9]\d{0,8}$/.test(n)).map(Number).sort((a,b)=>b-a);
      for(const v of versions){
        const folder=path.join(dir,String(v));
        if(v>revision && !fs.existsSync(path.join(folder,'.rejected')) && fs.existsSync(path.join(folder,entry(mode))))
          return {v,folder};
      }
    }catch{}
  }
  return {v:revision,folder:root};
}

export function stage(root,mode,v,bytes,digest){
  if(!Number.isSafeInteger(v)||v<=revision||v>999999999||bytes.length>limit||'sha256:'+hash(bytes)!==digest)
    throw Error('Invalid release');
  const data=JSON.parse(gunzipSync(bytes,{maxOutputLength:128*1024*1024}));
  if(data.mode!==mode||data.v!==v||data.lock!==lock(root)||!Array.isArray(data.files)||data.files.length>12000)
    throw Error('Incompatible module');
  const dir=cache(root);
  fs.mkdirSync(dir,{recursive:true});
  const tmp=fs.mkdtempSync(path.join(dir,'stage-'));
  try{
    for(const [rel,content] of data.files){
      const parts=rel.split('/');
      if(!['lib','public'].includes(parts[0])||parts.length<2||parts.some(s=>!s||/[\\:\x00-\x1f<>|"?*]|[. ]$/.test(s)||/^(con|prn|aux|nul|com\d|lpt\d)(\.|$)/i.test(s)))
        throw Error('Unsafe path');
      const target=path.join(tmp,...parts);
      fs.mkdirSync(path.dirname(target),{recursive:true});
      fs.writeFileSync(target,Buffer.from(content,'base64'),{flag:'wx'});
    }
    if(!fs.existsSync(path.join(tmp,entry(mode)))||!fs.existsSync(path.join(tmp,'public')))throw Error('Incomplete module');
    fs.renameSync(tmp,path.join(dir,String(v)));
  }finally{fs.rmSync(tmp,{recursive:true,force:true})}
}

export async function githubRequest(get,url,options,auth){
  const first=await get(url,options);
  if(![401,403,404,429].includes(first.status))return first;
  const key=auth??await token();
  if(!key)return first;
  await first.body?.cancel();
  const retry=await get(url,{...options,headers:{...options.headers,Authorization:'Bearer '+key}});
  if([403,429].includes(first.status)&&retry.status===401)return first;
  return retry;
}
export async function token(){
  if(process.env.KR4V3R_MODULE_TOKEN)return process.env.KR4V3R_MODULE_TOKEN;
  if(process.platform==='win32'){
    const gh=path.join(process.env.ProgramFiles,'GitHub CLI','gh.exe');
    if(fs.existsSync(gh)){
      try{return (await promisify(execFile)(gh,['auth','token','--hostname','github.com'],{windowsHide:true,timeout:4000})).stdout.trim()}catch{}
    }
  }
  return '';
}

export async function check(root,mode,request=fetch){
  async function get(suffix,binary=false){
    const headers={Accept:binary?'application/octet-stream':'application/vnd.github+json'};
    const signal=AbortSignal.timeout(binary?60000:12000);
    let response=await githubRequest(request,api+suffix,{headers,signal,redirect:'manual'});
    if(binary && [301,302,307,308].includes(response.status)){
      const url=new URL(response.headers.get('location'));
      if(url.protocol!=='https:'||!url.hostname.endsWith('.githubusercontent.com'))throw Error('Unexpected CDN');
      response=await request(url,{signal,redirect:'error'});
    }
    if([401,403,404,429].includes(response.status))throw Error('Access');
    if(!response.ok)throw Error('Offline');
    const chunks=[];
    let size=0;
    for await(const chunk of response.body){
      size+=chunk.length;
      if(size>(binary?limit:4*1024*1024))throw Error('Limit');
      chunks.push(chunk);
    }
    return Buffer.concat(chunks);
  }
  const releases=JSON.parse(await get('?per_page=30'));
  const current=choose(root,mode);
  const versions=[];
  for(const r of releases){
    if(r.draft||!(r.tag_name==='v0.8.13'||/^modules-api3-r[1-9]\d{0,8}$/.test(r.tag_name)))continue;
    const v=r.tag_name==='v0.8.13'?1:Number(r.tag_name.split('-r').pop());
    const asset=r.assets.find(a=>a.name===filename(mode,v)&&a.state==='uploaded');
    if(asset&&v>current.v&&Number.isSafeInteger(asset.id)&&asset.size<=limit&&asset.digest)
      versions.push({v,asset});
  }
  const next=versions.sort((a,b)=>b.v-a.v)[0];
  if(!next)return 'CURRENT';
  if(fs.existsSync(path.join(cache(root),String(next.v))))return 'REJECTED';
  const bytes=await get('/assets/'+next.asset.id,true);
  stage(root,mode,next.v,bytes,next.asset.digest);
  return 'STAGED';
}
