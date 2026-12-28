// Release checks run outside the UI process. Only this repository's stable builds qualify.
import fs from 'node:fs';
import path from 'node:path';
import {fileURLToPath} from 'node:url';
import {createHash,randomUUID} from 'node:crypto';
import {githubRequest} from './updates.mjs';
export const current='0.8.10';
const api='https://api.github.com/repos/RazerDisa/KR4V3R-Studio/releases';
const filename='KR4V3R-Studio-Setup-x64.exe';
const parse=s=>/^v(0|[1-9]\d{0,6})\.(0|[1-9]\d{0,6})\.(0|[1-9]\d{0,6})$/.test(s)?s.slice(1).split('.').map(Number):null;
const compare=(a,b)=>a[0]-b[0]||a[1]-b[1]||a[2]-b[2];
function fail(msg){throw Error(msg)}
export function select(list){
  if(!Array.isArray(list))fail('format');
  const stable=list.filter(r=>!r.draft&&!r.prerelease&&parse(r.tag_name))
    .sort((a,b)=>compare(parse(b.tag_name),parse(a.tag_name)));
  const r=stable[0];
  if(!r)fail('empty');
  if(compare(parse(r.tag_name),parse('v'+current))<=0)return {current};
  const asset=r.assets.find(a=>a.name===filename && a.state==='uploaded');
  if(!asset||!Number.isSafeInteger(asset.id)||asset.id<=0||!Number.isSafeInteger(asset.size)||asset.size<1||
     asset.size>1024*1024*1024||!/^sha256:[a-f0-9]{64}$/.test(asset.digest))fail('format');
  return {current,tag:r.tag_name,notes:String(r.body||'').slice(0,10000),id:asset.id,size:asset.size,digest:asset.digest};
}
async function request(suffix,auth,binary,get){
  const headers={Accept:binary?'application/octet-stream':'application/vnd.github+json'};
  const signal=AbortSignal.timeout(binary?900000:20000);
  let r=await githubRequest(get,api+suffix,{redirect:'manual',headers,signal},auth);
  if(binary&&[301,302,303,307,308].includes(r.status)){
    const dest=new URL(r.headers.get('location'));
    if(dest.protocol!=='https:'||!dest.hostname.endsWith('.githubusercontent.com')||dest.username||dest.password||dest.port)fail('format');
    r=await get(dest,{redirect:'error',signal});
  }
  if(r.status===429||r.status===403&&r.headers.get('x-ratelimit-remaining')==='0')fail('rate');
  if([401,403,404].includes(r.status))fail('access');
  if(r.status!==200)fail('network');
  return r;
}
export async function run({auth,dir,expected,get=fetch,progress=()=>{}}){
  const response=await request('?per_page=100',auth,false,get);
  const chunks=[];
  let total=0;
  for await(const part of response.body){
    total+=part.length;
    if(total>8*1024*1024)fail('format');
    chunks.push(part);
  }
  const rel=select(JSON.parse(Buffer.concat(chunks).toString()));
  if(!expected)return rel;
  if(!rel.tag||rel.tag!==expected.tag||rel.digest!==expected.digest)fail('changed');
  const r=await request('/assets/'+rel.id,auth,true,get);
  fs.mkdirSync(dir,{recursive:true});
  const name=randomUUID()+'.exe', dest=path.join(dir,name),tmp=dest+'.part';
  const hash=createHash('sha256');
  let size=0,last=-1,fd;
  try{
    fd=fs.openSync(tmp,'wx',0o600);
    for await(const part of r.body){
      size+=part.length;
      if(size>rel.size)fail('integrity');
      hash.update(part);
      if(fs.writeSync(fd,part)!==part.length)fail('disk');
      const pct=Math.floor(100*size/rel.size);
      if(pct!==last){last=pct;progress(pct)}
    }
    fs.closeSync(fd);fd=undefined;
    if(size!==rel.size||'sha256:'+hash.digest('hex')!==rel.digest)fail('integrity');
    fs.renameSync(tmp,dest);
    return {...rel,name};
  }finally{
    if(fd!==undefined)fs.closeSync(fd);
    fs.rmSync(tmp,{force:true});
  }
}
if(process.argv[1]&&path.resolve(process.argv[1])===fileURLToPath(import.meta.url)){
  const [dir,tag,digest]=process.argv.slice(2);
  const print=data=>console.log(JSON.stringify(data));
  try{
    if(fs.existsSync(dir))for(const file of fs.readdirSync(dir)){
      if(!/^[a-f0-9-]{36}\.exe(\.part)?$/.test(file))continue;
      try{const p=path.join(dir,file);if(Date.now()-fs.statSync(p).mtimeMs>86400000)fs.unlinkSync(p)}catch{}
    }
    print(await run({dir,expected:tag?{tag,digest}:null,progress:p=>print({progress:p})}));
  }catch(e){
    print({error:['access','rate','changed','format','integrity','empty'].includes(e.message)?e.message:
      ['disk','ENOSPC','EACCES','EPERM'].includes(e.code||e.message)?'disk':'network'});
  }
}
