import assert from 'node:assert/strict';
import {createHash} from 'node:crypto';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import {run,select,current} from '../native/app-update.mjs';
const dir=fs.mkdtempSync(path.join(os.tmpdir(),'studio-update-'));
const bytes=Buffer.from('test installer');
const asset={id:123,name:'KR4V3R-Studio-Setup-x64.exe',size:bytes.length,state:'uploaded',digest:'sha256:'+createHash('sha256').update(bytes).digest('hex')};
const release={tag_name:'v0.10.0',assets:[asset],body:'fixture'};
const list=[{...release,tag_name:'modules-api3-r2'},{...release,tag_name:'v1.0.0',draft:true},{...release,tag_name:'v2.0.0',prerelease:true},release,{...release,tag_name:'v0.9.9'}];
assert.equal(select(list).tag,'v0.10.0');
assert.deepEqual(select([{...release,tag_name:'v'+current}]),{current});
assert.deepEqual(select([{...release,tag_name:'v0.8.6'}]),{current});
assert.throws(()=>select([{...release,assets:[]}]),/format/);
let payload=bytes,host='release-assets.githubusercontent.com';
const get=async(url,opt)=>{
 if(String(url).includes(host)){
   assert.equal(opt.headers,undefined);
   return new Response(payload);
 }
 assert.equal(opt.headers.Authorization,undefined);
 if(String(url).endsWith('/assets/123'))return Response.redirect('https://'+host+'/download');
 return Response.json(list);
};
try{
 const params={auth:'test',dir,get};
 const expected=await run({dir,get});
 assert.deepEqual(await run({...params,get:async(url,opt)=>opt.headers.Authorization==='Bearer test'?Response.json(list):new Response(null,{status:404})}),expected);
 await assert.rejects(run({...params,auth:'',get:async()=>new Response(null,{status:429})}),/rate/);
 assert.equal(expected.notes,'fixture');
 await assert.rejects(run({...params,expected:{...expected,tag:'v9.0.0'}}),/changed/);
 payload=Buffer.alloc(bytes.length);
 await assert.rejects(run({...params,expected}),/integrity/);
 payload=Buffer.alloc(1);
 await assert.rejects(run({...params,expected}),/integrity/);
 payload=bytes;host='example.org';
 await assert.rejects(run({...params,expected}),/format/);
 assert.equal(fs.readdirSync(dir).length,0);
 host='release-assets.githubusercontent.com';
 const result=await run({...params,expected});
 assert.deepEqual(fs.readFileSync(path.join(dir,result.name)),bytes);
 for(const resume of [true,false]){
   const retry=await run({...params,expected,get:async(url,opt)=>{
     if(String(url).includes('/assets/123'))return {status:200,body:(async function*(){yield bytes.subarray(0,4);throw Error('reset')})()};
     if(String(url).startsWith('https://github.com/')){
       assert.equal(opt.headers.Range,'bytes=4-');
       assert.equal(opt.headers.Authorization,undefined);
       return resume?new Response(bytes.subarray(4),{status:206,headers:{'Content-Range':'bytes 4-'+(bytes.length-1)+'/'+bytes.length}}):new Response(bytes);
     }
     return get(url,opt);
   }});
   assert.deepEqual(fs.readFileSync(path.join(dir,retry.name)),bytes);
 }
 await assert.rejects(run({...params,get:async()=>new Response(null,{status:404})}),/access/);
 console.log('Stable release ordering, access, stale release, integrity and public download verified');
}finally{fs.rmSync(dir,{recursive:true,force:true})}
