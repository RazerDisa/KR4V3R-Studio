const assert = require('node:assert/strict');
const fs = require('node:fs');
const {chromium} = require('playwright-core');
(async () => {
  const browser = await chromium.launch(process.env.CHROMIUM ? {executablePath:process.env.CHROMIUM} : {channel:'msedge'});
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
    for(let i=0;i<5;i++) await buttons.nth(i).click();
    assert.deepEqual(messages,['player|'+player,'overlay|'+base,'all|'+player,'mix|','pac|'+pac].map(s=>'KR4STUDIO/'+s));
    const ranges=page.locator('#studio-levels input');
    assert.equal(await ranges.first().isDisabled(),true);
    await page.evaluate(()=>window.dispatchEvent(new CustomEvent('kr4-levels',{detail:[15,60,0]})));
    assert.equal(await ranges.first().inputValue(),'15');
    assert.equal(await ranges.nth(1).inputValue(),'60');
    await ranges.first().press('ArrowRight');
    assert.equal(messages.at(-1),'KR4STUDIO/music0|16');
    assert.equal(await ranges.nth(1).inputValue(),'60');
    assert.equal(await ranges.nth(2).inputValue(),'0');
    await ranges.nth(2).press('ArrowRight');
    assert.equal(messages.at(-1),'KR4STUDIO/music2|1');
    assert.equal(await ranges.nth(1).inputValue(),'60');
    await ranges.nth(2).press('ArrowLeft');
    await page.setViewportSize({width:1280,height:930});
    await page.locator('#studio-library button').nth(1).click();
    await page.locator('#studio-library #liked-q').fill('Север');
    await page.evaluate(()=>document.querySelector('#tab-player').hidden=true);
    assert.equal(await page.locator('#tab-history #liked-q').inputValue(),'Север');
    await page.evaluate(()=>document.querySelector('#tab-player').hidden=false);
    await page.locator('#studio-library button').first().click();
    assert.equal(await page.locator('#studio-library #bg-liked-first').count(),1);
    for(const width of [1280,720,360]){
      await page.setViewportSize({width,height:width===720?930:1200});
      await page.evaluate(()=>window.scrollTo(0,0));
      await page.waitForSelector(width===1280?'#studio-library #bg-card':'#tab-playlists #bg-card',{state:'attached'});
      assert.equal(await page.locator('#bg-card').evaluate(el=>el.parentElement.id),width===1280?'studio-library':'tab-playlists');
      const png = await page.screenshot({path:'music'+width+'.png'});
      for(const chunk of png.toString('base64').match(/.{1,3000}/g)) console.log('MUSIC'+width+'_'+chunk);
      assert.equal(await page.evaluate(()=>document.documentElement.scrollWidth),width);
      assert.equal(await buttons.evaluateAll(list=>new Set(list.map(b=>b.offsetLeft)).size),width>=720?2:1);
    }
    const restored = await page.evaluate(async () => {
      const cover = document.createElement('img');
      cover.src='/cover/fixture';
      const audio=document.querySelector('audio');
      document.getElementById('queue').append(cover);
      window.dispatchEvent(new Event('kr4-dock-hide'));
      if (cover.hasAttribute('src')) return false;
      const next = new Image();
      next.src='/cover/next';
      document.getElementById('queue').append(next);
      await Promise.resolve();
      if (next.hasAttribute('src')) return false;
      window.dispatchEvent(new Event('kr4-dock-show'));
      return cover.getAttribute('src')==='/cover/fixture' &&
        next.getAttribute('src')==='/cover/next' && document.querySelector('audio')===audio;
    });
    assert.equal(restored,true);
    // A provider release can add tabs and remove optional capabilities.
    await page.goto('https://music.invalid/next');
    await page.evaluate(()=>{
      document.getElementById('tab-bans').remove();
      document.getElementById('pac-url').remove();
      const next=document.createElement('button');
      next.textContent='Новая вкладка';
      document.querySelector('main .tabs').append(next);
    });
    await inject();
    assert.equal(await buttons.count(),4);
    assert.ok(await page.getByText('Новая вкладка').isVisible());
    assert.equal(await page.locator('#studio-levels input').count(),3);
    await page.goto('http://music.invalid/');
    await inject();
    assert.equal(await buttons.count(),0);
  } finally { await browser.close(); }
})().catch(err=>{console.error(err);process.exitCode=1});
