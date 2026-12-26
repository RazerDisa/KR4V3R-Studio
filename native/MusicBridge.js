(() => {
  // Only suspend visual work. Audio elements, WebSockets and event handlers stay live.
  const localPanel = ['127.0.0.1','localhost'].includes(location.hostname) &&
    ['3000','3777'].includes(location.port) && location.pathname === '/';
  let dockHidden = false;
  function watchVisibility(update) {
    window.addEventListener('kr4-dock-hide',()=>{ dockHidden=true; update(); });
    window.addEventListener('kr4-dock-show',()=>{ dockHidden=false; update(); });
    document.addEventListener('visibilitychange',update);
    update();
  }
  if (localPanel && location.port==='3777' && window===window.top) {
    const add=document.getElementById('studioAdd');
    if(add){
      add.hidden=false;
      add.onclick=event=>{
        if(!event.isTrusted)return;
        const link=document.getElementById('overlayUrl').value;
        if(link)window.confirm('KR4STUDIO/goal|'+link);
      };
    }
  }
  if (localPanel) {
    const rule = document.createElement('style');
    rule.textContent = 'html.kr4-paused body{content-visibility:hidden}html.kr4-paused *{animation-play-state:paused!important}';
    document.head.append(rule);
    watchVisibility(()=>document.documentElement.classList.toggle('kr4-paused',dockHidden||document.hidden));
    return;
  }
  const byId = id => document.getElementById(id);
  if (location.protocol !== 'https:' || byId('studio-tools') ||
      !byId('tab-player')?.firstElementChild || !document.querySelector('main .tabs') ||
      !(byId('player-url') || byId('overlay-url')) || window!==window.top) return;
  const style = document.createElement('style');
  style.textContent = `
    html.kr4-paused :is(#queue,#history,.tabs,.topbar,.now,#studio-tools){content-visibility:hidden}
    html.kr4-paused main *{animation-play-state:paused!important}
    #queue li,#history li{content-visibility:auto;contain-intrinsic-size:auto 54px}
    :root{color-scheme:dark;--bg:#101419;--panel:#191f26;--line:#303b46;--text:#eff6fa;--muted:#a3b2c1;--accent:#4ce1c3;--red:#ff8392;accent-color:var(--accent)}
    body{font:14px/1.45 'Segoe UI',sans-serif}
    main,.tab{gap:12px;min-width:0;grid-template-columns:minmax(0,1fr)}
    main{padding:14px}.card{padding:14px;border-radius:14px;min-width:0}
    .card h2,h1,.title{font-size:17px;letter-spacing:-.25px}
    .topbar,.tw-actions,.copy{flex-wrap:wrap}
    .tabs{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(108px,100%),1fr));gap:3px;border:none;padding:6px 0}
    .tabs button{border:0;border-radius:8px;font-size:13px;padding:9px 3px}
    .tabs button[aria-selected=true]{background:#173c39;color:var(--accent)}
    .tabs .ti{display:none}
    button{border-radius:8px;font-weight:550;transition:background .15s}
    button.primary,#studio-tools button:first-child{background:var(--accent);color:#082925}
    button:focus-visible,input:focus-visible,summary:focus-visible{outline:2px solid var(--accent);outline-offset:2px}
    .now{grid-template-columns:84px minmax(0,1fr);gap:12px}
    .now img,.cover-ph{width:84px;height:84px;border-radius:12px}
    .title,.card{overflow-wrap:anywhere}input,select,.now>*{min-width:0}
    #studio-tools{background:linear-gradient(115deg,#18312f,#192128 68%);border-color:#30534e}
    #studio-tools summary{cursor:pointer;font-weight:650;color:var(--accent)}
    #studio-tools div{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:7px;margin-top:12px}
    #studio-tools button{text-align:left;font-size:13px;padding:10px 12px}
    #studio-tools button:last-child:nth-child(odd){grid-column:1/-1}
    #studio-tools output{display:block;color:var(--muted);font-size:12px;margin-top:8px}
    :root{--bg:#0c1014;--panel:#12181e;--accent:#4ceeca}
    #studio-levels{display:grid;gap:12px}
    #studio-levels label{display:grid;grid-template-columns:1fr auto;gap:10px;font-size:16px;font-weight:600}
    #studio-levels input{width:100%;grid-column:1/-1;padding:0;accent-color:var(--accent)}
    #studio-levels label:nth-child(2) input{accent-color:#58aafa}
    #studio-levels small{color:var(--muted)}
    @media(min-width:960px){
      main{max-width:1480px;padding:20px}
      #tab-player{grid-template-columns:minmax(0,2fr) minmax(332px,1fr);align-items:start}
      #tab-player>*{grid-column:1}
      #tab-player>#studio-levels{grid-area:1/2}
      #tab-player>#bg-card{grid-column:2;grid-row:2/span 4}
      #tab-player>.card:has(#queue){grid-area:2/1}
      #tab-player>.card:has(#add-form){grid-area:3/1}
      #studio-tools{grid-area:4/1}
      #tab-player>#studio-levels{align-self:stretch;align-content:center;gap:18px;background:transparent;border:0;padding:0}
      #studio-levels label{background:#12181e;border:1px solid #303b46;padding:20px;border-radius:10px;font-size:18px;gap:20px}
      #studio-levels small{padding-left:12px}
      .card h2{font-size:20px}
      .now .cover-ph{display:grid;place-items:center;font-size:56px;color:var(--accent);background:radial-gradient(ellipse at 60% 10%,#21413f,#11191c);border:1px solid #345350}
      .controls button{padding:9px 13px}
      .now{grid-template-columns:154px minmax(0,1fr);gap:22px}
      .now img,.now .cover-ph{width:154px;height:154px}
      #np-title{font-size:clamp(23px,2.4vw,36px);line-height:1.15;margin:8px 0}
      #np-artist{font-size:19px}
      .now .muted:first-child{color:#09221c;background:var(--accent);border-radius:6px;display:inline-block;padding:3px 9px;font-weight:700}
    }
    @media(max-width:480px){#studio-tools div{grid-template-columns:1fr}main{padding:8px}.card{padding:11px}.tabs{display:flex;flex-wrap:wrap}.tabs button{flex:auto;font-size:12px;padding:7px}.now{grid-template-columns:60px minmax(0,1fr)}.now img,.cover-ph{width:60px;height:60px}.copy input{flex-basis:135px}}
  `;
  document.head.append(style);
  const tools = document.createElement('details');
  tools.id = 'studio-tools';
  tools.className = 'card';
  tools.open = true;
  const label = document.createElement('summary');
  label.textContent = 'KR4V3R Studio  ·  Сцены и звук';
  const grid = document.createElement('div'), info = document.createElement('output');
  const memory = document.createElement('small');
  memory.className = 'muted';
  tools.append(label,grid,info,memory);
  const pictures = '#cover[src],#queue img[src],#history img[src]';
  const release = () => {
    for (const img of document.querySelectorAll(pictures)) {
      if (!img.getAttribute('src')?.startsWith('/cover/')) continue;
      img.dataset.kr4Cover = img.getAttribute('src');
      img.removeAttribute('src');
    }
  };
  const observer = new MutationObserver(release);
  let sampleTimer;
  function measureHeap() {
    const bytes = performance.memory?.usedJSHeapSize;
    memory.textContent = bytes ? 'Память JavaScript (оценка) ≈ '+Math.round(bytes/1048576)+' МиБ' : '';
  }
  function visibility() {
    clearInterval(sampleTimer);
    observer.disconnect();
    const hidden = dockHidden || document.hidden;
    document.documentElement.classList.toggle('kr4-paused',hidden);
    if (hidden) {
      release();
      observer.observe(document.querySelector('main'),{childList:true,subtree:true});
    } else {
      for (const img of document.querySelectorAll('img[data-kr4-cover]')) {
        img.src = img.dataset.kr4Cover;
        delete img.dataset.kr4Cover;
      }
      if (tools.open && performance.memory) {
        measureHeap();
        sampleTimer = setInterval(measureHeap,15000);
      }
    }
  }
  tools.addEventListener('toggle',visibility);
  watchVisibility(visibility);
  const playerTab=byId('tab-player'), bg=byId('bg-card');
  const levels=document.createElement('section');
  levels.className='card';levels.id='studio-levels';
  const hint=document.createElement('small');
  hint.textContent='Добавьте плеер на сцену через меню Studio.';
  const sliders=['Я слышу','Зрители'].map((name,i)=>{
    const label=document.createElement('label'),value=document.createElement('output'),input=document.createElement('input');
    label.textContent=name;value.textContent='—';input.type='range';input.min=0;input.max=100;input.value=0;input.disabled=true;
    input.oninput=()=>value.textContent=input.value+'%';
    input.onchange=e=>{if(e.isTrusted)window.confirm('KR4STUDIO/music'+i+'|'+input.value)};
    label.append(value,input);levels.append(label);
    return n=>{input.disabled=n<0;if(!input.matches(':active')){input.value=Math.max(0,n);value.textContent=n<0?'—':n+'%'}};
  });
  levels.append(hint);
  window.addEventListener('kr4-levels',e=>{
    if(!Array.isArray(e.detail)||e.detail.length!==2||!e.detail.every(Number.isInteger))return;
    sliders.forEach((f,i)=>f(e.detail[i]));hint.hidden=e.detail[0]>=0;
  });
  playerTab.firstElementChild.after(levels);
  if(bg && bg.closest('#tab-playlists')){
    const placeholder=document.createComment('playlists');
    bg.before(placeholder);
    const wide=matchMedia('(min-width:960px)');
    const place=()=>wide.matches&&!playerTab.hidden?playerTab.append(bg):placeholder.after(bg);
    wide.addEventListener('change',place);
    new MutationObserver(place).observe(playerTab,{attributes:true,attributeFilter:['hidden']});
    place();
  }
  byId('tab-player').firstElementChild.after(tools);
  info.textContent = 'Один плеер для всех сцен. Оверлей показывает трек без звука.';
  for (const [action,title] of [
    ['player','Добавить плеер на сцену'],['overlay','Добавить «Сейчас играет» на сцену'],
    ['all','Добавить плеер во все сцены'],['mix','Настроить разделение громкости'],
    ['pac','Подключить прокси автоматически']
  ]) {
    const button = document.createElement('button');
    const field=(action==='overlay'||action==='pac'?action:'player')+'-url';
    if(action!=='mix'&&!byId(field))continue;
    button.type = 'button';
    button.textContent = title;
    grid.append(button);
    button.onclick = event => {
      if (!event.isTrusted) return;
      const link = action === 'mix' ? '' : byId(field)?.value;
      if (!link && action !== 'mix') {
        info.textContent = action === 'pac' ? 'Сервер не предоставил адрес PAC. Проверьте настройки прокси.' : 'Ссылка пока недоступна. Проверьте вход в канал.';
        return;
      }
      info.textContent = 'Подтвердите действие в Studio.';
      window.confirm('KR4STUDIO/'+action+'|'+link);
      info.textContent = 'Один плеер для всех сцен. Оверлей показывает трек без звука.';
    };
  }
})();
