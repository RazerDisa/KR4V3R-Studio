import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import assert from 'node:assert/strict';
import {createHash} from 'node:crypto';
import {gunzipSync,gzipSync} from 'node:zlib';
import {pack,stage,choose,check,filename,revision} from '../native/updates.mjs';
const hash=b=>'sha256:'+createHash('sha256').update(b).digest('hex');
const v=revision+1;
process.env.KR4V3R_MODULE_TOKEN='fixture';
for(const mode of ['panel','donate']){
  const root=fs.mkdtempSync(path.join(os.tmpdir(),'studio-update-'));
  try{
    for(const dir of ['public','lib'])fs.mkdirSync(path.join(root,dir));
    const file=mode==='panel'?'lib/panel-server.js':'lib/app.js';
    fs.writeFileSync(path.join(root,file),'export default 1');
    fs.writeFileSync(path.join(root,'public/index.html'),'тест');
    fs.writeFileSync(path.join(root,'package-lock.json'),'{}');
    const blob=pack(root,mode,v);
    assert.throws(()=>stage(root,mode,v,blob,'invalid'));
    const bad=JSON.parse(gunzipSync(blob));
    bad.files.push(['public/../../outside','']);
    const malicious=gzipSync(JSON.stringify(bad));
    assert.throws(()=>stage(root,mode,v,malicious,hash(malicious)));
    fs.writeFileSync(path.join(root,'package-lock.json'),'changed');
    assert.throws(()=>stage(root,mode,v,blob,hash(blob)));
    fs.writeFileSync(path.join(root,'package-lock.json'),'{}');
    const mock=async (url,args)=>{
      if(String(url).includes('githubusercontent.com')){
        assert.equal(args.headers,undefined);
        return new Response(blob);
      }
      assert.equal(args.headers.Authorization,'Bearer fixture');
      if(String(url).endsWith('/assets/123'))return Response.redirect('https://release-assets.githubusercontent.com/test');
      return Response.json([{tag_name:'modules-api3-r'+v,assets:[{name:filename(mode,v),digest:hash(blob),id:123,size:blob.length,state:'uploaded'}]}]);
    };
    assert.equal(await check(root,mode,mock),'STAGED');
    assert.equal(choose(root,mode,false).folder,root);
    const selected=choose(root,mode);
    assert.equal(selected.v,v);
    assert.equal(await check(root,mode,mock),'CURRENT');
    assert.equal(fs.readFileSync(path.join(selected.folder,'public/index.html'),'utf8'),'тест');
    fs.writeFileSync(path.join(selected.folder,'.rejected'),'');
    assert.equal(choose(root,mode).folder,root);
    assert.equal(await check(root,mode,mock),'REJECTED');
    console.log(mode,'OK');
  }finally{fs.rmSync(root,{recursive:true,force:true})}
}
