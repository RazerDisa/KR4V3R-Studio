const assert = require('node:assert/strict');
const {chromium} = require('playwright-core');
const html = require('node:fs').readFileSync('native/timer.html','utf8');
(async () => {
  const browser = await chromium.launch({channel:'msedge'});
  try {
    const page = await browser.newPage({viewport:{width:600,height:150}});
    await page.route('**/*',r=>r.fulfill({contentType:'text/html',body:html}));
    await page.addInitScript(()=>{
      window.WebSocket = class {constructor(){window.socket=this}};
      Date.now=()=>window.clock;
      window.clock=1000;
      window.send=(status,left,name='Перерыв')=>socket.onmessage({data:JSON.stringify({
        type:'timers',now:clock,timers:[{id:'one',name,status,left,duration:600000,endsAt:clock+left}]
      })});
    });
    const open=q=>page.goto('http://localhost:3000/timer.html?'+q);
    await open('name=Перерыв');
    await page.evaluate(()=>send('running',600000));
    const pct=()=>page.locator('.fill').getAttribute('data-fraction');
    assert.equal(await pct(),'1');
    await page.evaluate(()=>window.clock+=210000);
    await page.waitForSelector('[data-fraction="0.65"]',{timeout:3000});
    assert.equal(await page.locator('.time').innerText(),'06:30');
    await page.waitForTimeout(300);
    const png=await page.screenshot({path:'timer.png',omitBackground:true});
    for (const part of png.toString('base64').match(/.{1,3000}/g)) console.log('TIMERPNG_'+part);
    await page.evaluate(()=>{send('paused',390000);window.clock+=90000;tick()});
    assert.equal(await pct(),'0.65');
    await page.evaluate(()=>send('running',660000));
    assert.equal(await pct(),'1');
    await page.evaluate(()=>send('done',0));
    assert.equal(await pct(),'0');
    await page.evaluate(()=>send('idle',600000));
    assert.equal(await pct(),'1');
    await open('');
    await page.evaluate(()=>send('paused',3600000,'Очень длинный заголовок таймера на стриме'));
    for (const [width,height] of [[600,150],[320,80]]) {
      await page.setViewportSize({width,height});
      assert.ok(await page.evaluate(()=>document.querySelector('.t').getBoundingClientRect().bottom<=innerHeight && document.body.scrollWidth<=innerWidth));
    }
    await open('name=Перерыв&classic=1&title=0&done=0');
    await page.evaluate(()=>send('done',0));
    assert.equal(await page.locator('.name,.track').count(),0);
    assert.equal(await page.locator('.time').innerText(),'00:00');
  } finally {await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
