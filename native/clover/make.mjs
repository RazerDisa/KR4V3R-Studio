// Renders the clover and the vine of Glass Chat (glass/index.html) to the pictures used by Clover.hpp.
// Run by hand after a change of the drawing: node native/clover/make.mjs
import {createRequire} from 'module';import {fileURLToPath} from 'url';import path from 'path';
const {chromium}=createRequire(import.meta.url)('playwright');
const here=path.dirname(fileURLToPath(import.meta.url));
const b=await chromium.launch(),p=await b.newPage({viewport:{width:600,height:400}});
await p.route('http**',r=>r.abort());
await p.goto('file://'+path.join(here,'../glass/index.html'),{waitUntil:'domcontentloaded'});
// One em is 44 px. The picture has a margin of half an em for the glow and the parts that leave the box.
for(const [name,cls,symbol,w,h] of [['clover','clover-top','gc-clover',2.3,2.3],['vine','vine','gc-vine',4.6,2.95]]){
  await p.evaluate(([cls,symbol,w,h,flower])=>{
    document.body.innerHTML=document.querySelector('defs').closest('svg').outerHTML+
      `<div style="position:absolute;left:0;top:0;width:${w+1}em;height:${h+1}em;font-size:44px"><svg class="${cls}" style="animation:none;left:.5em;top:.5em;${flower?'transform:rotate(-8deg)':''}"><use href="#${symbol}" width="100%" height="100%"/></svg></div>`;
    document.documentElement.style.background=document.body.style.background='transparent';
  },[cls,symbol,w,h,name==='clover']);
  await p.screenshot({path:path.join(here,name+'.png'),omitBackground:true,clip:{x:0,y:0,width:Math.round((w+1)*44),height:Math.round((h+1)*44)}});
}
await b.close();
