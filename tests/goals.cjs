const {chromium}=require('playwright-core');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const os=require('node:os');
const path=require('node:path');
(async()=>{
 const {startServer}=await import('../donate/lib/app.js');
 const dataDir=fs.mkdtempSync(path.join(os.tmpdir(),'studio-goals-'));
 const service=await startServer({port:3777,host:'127.0.0.1',dataDir});
 let browser;
 try {
  browser=await chromium.launch({channel:'msedge'});
  const page=await browser.newPage();
  const errors=[],messages=[];
  page.on('pageerror',e=>errors.push(e.message));
  page.on('dialog',async d=>{messages.push(d.message());await d.dismiss()});
  page.setDefaultTimeout(7500);
  await page.goto('http://localhost:3777/',{waitUntil:'domcontentloaded'});
  await page.waitForSelector('.goal-card.active');
  assert.equal(await page.locator('#studioAdd').isVisible(),false);
  await page.addScriptTag({path:'native/MusicBridge.js'});
  for(const w of [1366,360,760]){
   await page.setViewportSize({width:w,height:850});
   for(const name of ['home','donations','designs','custom','settings']){
    await page.locator('nav [data-tab="'+name+'"]').click();
    await page.locator('.tab.active[data-tab="'+name+'"]').waitFor();
    await page.waitForTimeout(name==='designs'?3500:500);
    if(w===1366||w===360&&name==='home'){
     const key='goal-'+name+'-'+w;
     const png=await page.screenshot({path:key+'.png'});
     for(const chunk of png.toString('base64').match(/.{1,3500}/g))console.log('GOAL_'+key+':'+chunk);
    }
    assert.equal(await page.evaluate(()=>document.documentElement.scrollWidth),w,name+' '+w);
   }
  }
  await page.click('nav [data-tab=home]');
  await page.click('.goal-card.add');
  await page.waitForSelector('.goal-card:nth-child(2).active');
  await page.fill('#g_title','Камера');
  await page.fill('#g_target','23000');
  await page.click('#saveGoal');
  await page.getByText('Камера',{exact:true}).first().waitFor();
  for(const view of ['bar','top','']){
   await page.selectOption('#studioView',view);
   const url=new URL(await page.inputValue('#overlayUrl'));
   assert.ok(url.searchParams.get('goal'));
   assert.equal(url.searchParams.get('view')||'',view);
   await page.click('#studioAdd');
   assert.equal(messages.at(-1),'KR4STUDIO/goal|'+url.href);
  }
  await page.reload({waitUntil:'domcontentloaded'});
  await page.getByText('Камера',{exact:true}).first().click();
  assert.equal(await page.inputValue('#g_target'),'23000');
  assert.deepEqual(errors,[]);
 }finally{await browser?.close();await service.close();}
})().then(()=>process.stdout.write('Donate Goal checks passed\n',()=>process.exit(0))).catch(err=>{console.error(err);process.stderr.write('Donate Goal checks failed\n',()=>process.exit(1))});
