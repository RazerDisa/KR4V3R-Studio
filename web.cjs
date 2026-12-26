const assert = require('node:assert/strict');
const fs = require('node:fs');
const {chromium} = require('playwright-core');
(async () => {
  const browser = await chromium.launch({channel:'msedge'});
  try {
    const page = await browser.newPage({viewport:{width:720,height:930}});
    const html = fs.readFileSync('tests/music.html','utf8');
    await page.route('**/*',route=>route.fulfill({contentType:'text/html',body:html}));
    await page.goto('https://music.invalid/');
    const inject = () => page.addScriptTag({path:'native/MusicBridge.js'});
    await inject();
    await inject();
    const buttons = page.locator('#studio-tools button');
    assert.equal(await buttons.count(),5);
    const messages = [];
    page.on('dialog',async dialog=>{messages.push(dialog.message());await dialog.dismiss()});
    await buttons.last().click();
    assert.equal(messages.length,0);
    const base = 'https://music.invalid/overlay.html?key=fixture';
    const player = base+'&sound=1&view=0';
    const pac = 'https://music.invalid/proxy.pac';
    await page.evaluate(([base,player,pac])=>{
      const el = id=>document.getElementById(id);
      el('player-url').value=player;
      el('overlay-url').value=base;
      el('pac-url').value=pac;
      el('ch-name').textContent='KR4V3R Music';
      el('np-title').textContent='Лунный свет';
      el('np-artist').textContent='Live_El';
      el('np-by').textContent='Заказ от KR4V3R';
      el('cover').textContent='♫';
      el('toggle-open').textContent='Закрыть заказы';
      el('toggle-bg').textContent='Фон выключен';
      el('status').textContent='Демо';
      el('np-progress').hidden=false;
      el('np-bar').style.width='42%';
      el('np-time').textContent='1:34 / 3:44';
      document.querySelector('[data-tab=player]').setAttribute('aria-selected','true');
    },[base,player,pac]);
    await page.setViewportSize({width:860,height:820});
    for(const key of ['player','playlists','history','bans','settings']){
      await page.evaluate(k=>{
        document.querySelectorAll('.tab').forEach(t=>t.hidden=t.id!=='tab-'+k);
        document.querySelectorAll('[data-tab]').forEach(t=>t.setAttribute('aria-selected',String(k===t.dataset.tab)));
        document.querySelectorAll('#tab-settings details').forEach(t=>t.open=true);
      },key);
      await page.screenshot({path:'shots/music-'+key+'.png',fullPage:true});
    }
    const {spawn}=require('node:child_process');
    for(const [mod,port] of [['panel',3000],['donate',3777]]){
      const worker=spawn('app/services/node.exe',['app/services/services.mjs',mod]);
      try {
        await new Promise((ok,fail)=>{worker.stdout.on('data',d=>String(d).includes('READY')?ok():fail(Error(String(d))));worker.on('error',fail)});
        const tab=await browser.newPage({viewport:{width:1050,height:850}});
        await tab.route('**/*',route=>new URL(route.request().url()).hostname==='127.0.0.1'?route.continue():route.abort());
        await tab.goto('http://127.0.0.1:'+port+'/');
        await tab.waitForTimeout(1000);
        const capture=async name=>tab.screenshot({path:'shots/'+name+'.png',fullPage:true});
        await capture(mod);
        const menu=tab.locator('nav button:visible');
        console.log(mod,await menu.allTextContents());
        for(let i=0;i<await menu.count();i++){
          const btn=menu.nth(i);
          const key=await btn.getAttribute('data-tab');
          if(!key) continue;
          await btn.click({timeout:1500});
          await tab.waitForTimeout(400);
          await capture(mod+'-'+key);
        }
        if(mod==='panel'){
          await tab.setViewportSize({width:740,height:900});
          console.log('HIDDEN',await tab.locator('nav button').allTextContents());
          if(await tab.locator('button[data-tab=chat]').count()){
            await tab.locator('button[data-tab=chat]').first().evaluate(btn=>btn.click());
            await tab.waitForTimeout(500);
            console.log('TAB',await tab.locator('body').getAttribute('data-tab'));
            await capture('panel-chat');
          }
          await tab.locator('#btn-settings').click({timeout:1500});
          await tab.waitForTimeout(500);
          await capture('panel-settings');
          console.log('Settings',await tab.locator('dialog[open] button:visible').allTextContents());
        }
        await tab.close();
      }catch(e){console.log(e.message)}finally{worker.kill()}
    }
  }finally{await browser.close()}
})().catch(err=>{console.error(err);process.exitCode=1});
