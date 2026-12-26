import fs from 'node:fs';
import {spawn} from 'node:child_process';
import {once} from 'node:events';
import {createHash} from 'node:crypto';
import {gunzipSync,gzipSync} from 'node:zlib';
import assert from 'node:assert/strict';
import {setTimeout as wait} from 'node:timers/promises';
import {choose,check,stage,filename} from './updates.mjs';
const hash=b=>'sha256:'+createHash('sha256').update(b).digest('hex');
const original=process.env.KR4V3R_MODULE_TOKEN;
for(const mode of ['panel','donate']){
  process.env.KR4V3R_MODULE_TOKEN=original;
  assert.equal(await check(mode,mode),'CURRENT');
  delete process.env.KR4V3R_MODULE_TOKEN;
  const file=process.env.GITHUB_WORKSPACE+'/modules/'+filename(mode,1);
  const pkg=JSON.parse(gunzipSync(fs.readFileSync(file)));
  assert.equal(pkg.mode,mode);
  assert.equal(pkg.v,1);
  const [port,route]=mode==='panel'?[3000,'timer.html']:[3777,'panel.html'];
  const page=pkg.files.find(([name])=>name==='public/'+route);
  if(mode==='panel')assert.match(Buffer.from(page[1],'base64').toString(),/scaleX/);
  page[1]=Buffer.from(Buffer.from(page[1],'base64').toString()+'<!-- revision-two -->').toString('base64');
  pkg.v=2;
  const upload=()=>{
    const blob=gzipSync(JSON.stringify(pkg));
    stage(mode,mode,pkg.v,blob,hash(blob));
  };
  upload();
  assert.equal(choose(mode,mode).v,2);
  async function launch(flag,expected,broken=false){
    const p=spawn(process.execPath,['services.mjs',mode,flag]);
    const exit=once(p,'exit');
    const guard=setTimeout(()=>p.kill(),18000);
    let output='';
    p.stdout.on('data',d=>output+=d);
    p.stderr.pipe(process.stderr);
    try{
      if(!broken){
        for(let i=0;i<120&&!output.includes('STUDIO_READY')&&p.exitCode===null;i++)await wait(100);
        assert.ok(output.includes('STUDIO_READY'));
        const r=await fetch('http://127.0.0.1:'+port+'/'+(mode==='panel'?route:''));
        assert.ok(r.ok);
        assert.equal((await r.text()).includes('revision-two'),expected);
      }
    }finally{
      if(!broken)p.stdin.end();
      const [code]=await exit;
      clearTimeout(guard);
      assert.equal(code,broken?42:0);
    }
  }
  await launch('auto',true);
  await launch('bundled',false);
  pkg.v=3;
  pkg.files.find(([n])=>n===(mode==='panel'?'lib/panel-server.js':'lib/app.js'))[1]=Buffer.from("throw Error('test')").toString('base64');
  upload();
  await launch('auto',false,true);
  assert.equal(choose(mode,mode).v,2);
  await launch('bundled',false);
  console.log(mode,'module update and startup recovery OK');
}
