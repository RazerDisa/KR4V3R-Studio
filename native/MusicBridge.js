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
  if(window===window.top && location.protocol==='http:' && ['localhost','127.0.0.1'].includes(location.hostname) &&
      (localPanel || (location.port==='3000' && (location.pathname==='/glass/settings.html'||/^\/tts\/?$/.test(location.pathname))))){
    window.kr4StudioOverlay=(url,wide=false)=>{
      if(!navigator.userActivation.isActive)return;
      const action=location.port==='3777'?'goal':wide?'wide':'local';
      window.confirm('KR4STUDIO/'+action+'|'+url);
    };
    const tts=document.getElementById('studioAddVoice');
    if(tts)tts.onclick=event=>{if(event.isTrusted)window.kr4StudioOverlay('http://127.0.0.1:3000/player')};
  }
  if (localPanel && location.port==='3777' && window===window.top) {
    const add=document.getElementById('studioAdd');
    if(add){
      add.hidden=false;
      add.onclick=event=>{
        if(!event.isTrusted)return;
        const link=document.getElementById('overlayUrl').value;
        if(link)window.kr4StudioOverlay(link);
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
  // Keep the session in the authenticated origin. Exchange only fixed player commands.
  const playlistHandles=new Map();
  let nextPlaylist=1;
  let pendingStudioRequest = false;
  window.addEventListener('kr4-player-request', async e => {
    if (pendingStudioRequest || typeof e.detail !== 'string') return;
    let cmd;
    try { cmd=JSON.parse(new TextDecoder().decode(Uint8Array.from(atob(e.detail),c=>c.charCodeAt(0)))); }
    catch { return; }
    if (cmd.origin!==location.origin || window!==window.top) return;
    const ch=new URLSearchParams(location.search).get('ch') || '';
    const suffix=ch?'?ch='+encodeURIComponent(ch):'';
    const call=async (route,body)=>{
      const res=await fetch('/api/'+route+suffix,{redirect:'error',credentials:'same-origin',signal:AbortSignal.timeout(10000),
        ...(body?{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(body)}:{cache:'no-store'})});
      if(!res.ok)throw Error('HTTP '+res.status);
      const data=await res.json();
      if(data.error||data.ok===false)throw Error(data.message||data.error||'Действие недоступно');
      return data;
    };
    const report=obj=>window.confirm('KR4STUDIO/playerState|'+JSON.stringify(obj).slice(0,3950));
    const label=item=>[item?.track?.artist||item?.track?.artists?.join?.(", "),item?.track?.title||item?.track?.name].filter(Boolean).join(' — ').slice(0,80);
    pendingStudioRequest=true;
    try {
      const current=await call('state');
      if(cmd.op!=='state' && (cmd.channel!==ch || cmd.uid!==(current.current?.uid||'')))throw Error('Трек или канал изменился. Обновите очередь.');
      let feedback='';
      switch(cmd.op){
        case 'state': break;
        case 'seek':
          if(!cmd.uid||!Number.isFinite(cmd.pos)||cmd.pos<0)throw Error('Проверьте позицию');
          await call('seek',{uid:cmd.uid,pos:cmd.pos});break;
        case 'reloadPlaylist':await call('background/reload',{});break;
        case 'select':case 'removePlaylist':{
          const link=current.background?.playlists?.[cmd.index]?.url;
          if(!link||!cmd.playlistId||playlistHandles.get(link)!==cmd.playlistId)throw Error('Обновите список плейлистов');
          await call('background/'+(cmd.op==='select'?'select':'remove'),{index:cmd.index});break;
        }
        case 'pause': await call('pause',{paused:!current.paused});break;
        case 'skip':case 'like':if(!cmd.uid)throw Error('Нет текущего трека');await call(cmd.op,{uid:cmd.uid});break;
        case 'undo':await call('undo',{});break;
        case 'open':await call('open',{open:!current.open});break;
        case 'background':await call('background/toggle',{on:!current.backgroundOn});break;
        case 'add':feedback=(await call('add',{query:cmd.query})).message||'';break;
        case 'playlist':await call('background/add',{url:cmd.query});break;
        case 'up':case 'down':case 'remove':
          if(!current.items.some(x=>x.uid===cmd.item))throw Error('Трек уже покинул очередь');
          await call((cmd.op==='remove'?'remove/':'move/')+encodeURIComponent(cmd.item),{delta:cmd.op==='up'?-1:1});break;
        default:return;
      }
      const st=cmd.op==='state'?current:await call('state');
      const slider=document.getElementById('np-seek');
      const lists=st.background?.playlists||[];
      for(const link of playlistHandles.keys())if(!lists.some(x=>x.url===link))playlistHandles.delete(link);
      const playlists=lists.map((p,index)=>{
        if(!playlistHandles.has(p.url))playlistHandles.set(p.url,String(nextPlaylist++));
        return {id:playlistHandles.get(p.url),title:String(p.title||('Плейлист '+(index+1))).slice(0,60),active:p.active};
      });
      const payload={playlists,cover:String(st.current?.track?.cover||'').slice(0,850),
        duration:st.current?.track?.durationMs/1000||Number(slider?.getAttribute('aria-valuemax'))||0,
        position:cmd.op==='seek'?cmd.pos:Number(slider?.getAttribute('aria-valuenow'))||0,
        playing:!!st.current&&!st.paused&&!!slider&&!document.getElementById('np-time')?.textContent?.startsWith('—'),
        channel:ch.slice(0,50),uid:st.current?.uid||'',title:label(st.current),paused:!!st.paused,open:!!st.open,background:!!st.backgroundOn,
        items:(st.items||[]).slice(0,15).map(x=>({uid:x.uid,title:label(x),user:String(x.requestedBy||'').slice(0,25)})),count:st.items?.length||0,feedback:String(feedback).slice(0,150)};
      while(JSON.stringify(payload).length>3800&&payload.items.length)payload.items.pop();
      while(JSON.stringify(payload).length>3800&&payload.playlists.length)payload.playlists.pop();
      report(payload);
    }catch(error){report({error:String(error.message||'Проверьте вход в музыкальную панель').slice(0,150)});}
    finally{pendingStudioRequest=false;}
  });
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
      #tab-player>#studio-library{grid-column:2;grid-row:2/span 4;min-width:0}
      #tab-player>.card:has(#queue){grid-area:2/1}
      #tab-player>.card:has(#add-form){grid-area:3/1}
      #studio-tools{grid-area:4/1}
      #tab-player>#studio-levels{align-self:stretch;align-content:center;gap:18px;background:transparent;border:0;padding:0}
      #studio-levels label{background:#12181e;border:1px solid #303b46;padding:14px 18px;border-radius:10px;font-size:17px;gap:10px}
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
    #studio-levels label:nth-child(3) input{accent-color:#c49bff}
    #studio-levels output{font-variant-numeric:tabular-nums}
    #studio-levels input{margin:0;cursor:pointer}
    #studio-levels input:disabled{cursor:default}
    .studio-links{display:flex;flex-wrap:wrap;gap:6px;margin-bottom:8px}
    .studio-links button{flex:1 1 auto;padding:8px 11px;font-size:14px}
    .studio-links button[aria-pressed=true],#like:hover{background:#193b37;border-color:var(--accent);color:var(--accent)}
    #studio-library .row,#studio-library .head,#studio-library .pager{flex-wrap:wrap}
    #studio-library input[type=search]{width:100%}
    #studio-library .tracks li{grid-template-columns:34px 36px minmax(0,1fr)}
    #studio-library .acts{grid-column:3;justify-content:start}
    #studio-library .card{padding:14px}
    #studio-library .card h2{font-size:17px}
    #queue li:hover{background:#17312f}
    #queue li{padding:11px 6px}
    #queue img{border-radius:6px}
    #pause{border-radius:24px;padding-inline:20px}
    #like{color:#ffa3cb}
    #np-seek{cursor:pointer}
    @media(min-width:960px){
      #tab-player>.card:has(.now){background:transparent;border:none;padding:0 6px}
      .now{grid-template-columns:clamp(164px,16vw,238px) minmax(0,1fr)}
      .now #cover{width:100%;height:auto;aspect-ratio:1;object-fit:cover}
      .now>.studio-meta{display:flex;flex-direction:column;align-items:start;gap:3px}
      .studio-meta .controls{margin:12px 0 4px;gap:7px;flex-wrap:wrap}
      .studio-meta .np-progress{width:100%;margin:8px 0}
      #queue{max-height:52vh;overflow:auto}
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
  const pictures = '#cover[src],#queue img[src],#history img[src],#liked img[src]';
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
  const sliders=['Я слышу','Зрители','Запись'].map((name,i)=>{
    const label=document.createElement('label'),value=document.createElement('output'),input=document.createElement('input');
    label.textContent=name;value.textContent='—';input.type='range';input.min=0;input.max=100;input.value=0;input.disabled=true;
    input.oninput=()=>value.textContent=input.value+'%';
    input.onchange=e=>{if(e.isTrusted)window.confirm('KR4STUDIO/music'+i+'|'+input.value)};
    label.append(value,input);levels.append(label);
    return n=>{input.disabled=n<0;if(!input.matches(':active')){input.value=Math.max(0,n);value.textContent=n<0?'—':n+'%'}};
  });
  levels.append(hint);
  window.addEventListener('kr4-levels',e=>{
    if(!Array.isArray(e.detail)||e.detail.length!==3||!e.detail.every(Number.isInteger))return;
    sliders.forEach((f,i)=>f(e.detail[i]));hint.hidden=e.detail[0]>=0;
  });
  playerTab.firstElementChild.after(levels);
  const wide=matchMedia('(min-width:960px)');
  const meta=byId('np-title')?.parentElement;
  const transport=byId('pause')?.closest('.controls');
  const progress=byId('np-progress');
  if(meta?.closest('.now') && transport && progress){
    meta.classList.add('studio-meta');
    const actions=document.createElement('div');
    actions.className='controls';
    const moved=[byId('pause'),byId('like'),byId('skip'),progress]
      .filter(el=>el && (transport.contains(el)||el===progress))
      .map(el=>{
        const anchor=document.createComment('transport');
        el.before(anchor);
        return {el,anchor};
      });
    const arrange=()=>{
      if(wide.matches)meta.append(actions);
      for(const {el,anchor} of moved){
        if(wide.matches)(el===progress?meta:actions).append(el);
        else anchor.after(el);
      }
      if(!wide.matches)actions.remove();
    };
    wide.addEventListener('change',arrange);
    arrange();
  }
  // Reuse live server controls, including their listeners and saved search state.
  const library=document.createElement('aside');
  library.id='studio-library';
  const switches=document.createElement('div');
  switches.className='studio-links';
  library.append(switches);
  const cards=[[bg,'Плейлисты','tab-playlists'],[byId('liked')?.closest('.card'),'♥ Понравившиеся','tab-history']]
    .filter(([el,,owner])=>el && el.closest('#'+owner))
    .map(([el,title])=>{
      const anchor=document.createComment('music library');
      el.before(anchor);
      const button=document.createElement('button');
      button.type='button';
      button.textContent=title;
      switches.append(button);
      button.onclick=()=>{selected=el;place()};
      return {el,anchor,button};
    });
  let selected=cards[0]?.el;
  const place=()=>{
    const active=wide.matches&&!playerTab.hidden;
    for(const {el,anchor,button} of cards){
      button.setAttribute('aria-pressed',String(selected===el));
      if(active && el===selected)library.append(el);
      else anchor.after(el);
    }
    if(active)playerTab.append(library);
    else library.remove();
  };
  if(cards.length){
    switches.hidden=cards.length<2;
    wide.addEventListener('change',place);
    new MutationObserver(place).observe(playerTab,{attributes:true,attributeFilter:['hidden']});
    place();
  }
  const shortcuts=document.createElement('nav');
  shortcuts.className='studio-links';
  shortcuts.setAttribute('aria-label','Разделы настроек музыки');
  for(const [id,title] of [['settings-form','Награды и лимиты'],['helper-form','Помощники'],['overlay-url','Оверлеи'],['pac-url','Прокси']]){
    const card=byId(id)?.closest('.card');
    if(!card?.closest('#tab-settings'))continue;
    const jump=document.createElement('button');
    jump.type='button';
    jump.textContent=title;
    jump.onclick=()=>card.scrollIntoView({block:'start'});
    const sync=()=>jump.hidden=card.hidden;
    new MutationObserver(sync).observe(card,{attributes:true,attributeFilter:['hidden']});
    sync();
    shortcuts.append(jump);
  }
  if(shortcuts.childElementCount)byId('tab-settings').prepend(shortcuts);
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
