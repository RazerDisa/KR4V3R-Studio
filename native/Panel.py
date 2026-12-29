"""Customize the bundled Stream Panel only."""
from pathlib import Path
import sys
root = Path(sys.argv[1]) / 'public'
def change(name, old, new):
    p = root / name
    s = p.read_text(encoding="utf-8")
    if s.count(old)!=1:
        raise RuntimeError(f'Unexpected {name} revision: {old}')
    p.write_text(s.replace(old,new), encoding="utf-8")

legend = '<legend>Вид на компьютере</legend>'
change('index.html',legend,legend+'''
        <label class="check"><input type="checkbox" id="studio-count">Показывать число зрителей во время эфира</label>''')
change('app.js', 'function setTwitch(st) {', '''function countVisible() {
  return localStorage.getItem('studio.showViewers') === '1';
}
const countOption = document.getElementById('studio-count');
countOption.checked = countVisible();
countOption.addEventListener('change', () => {
  localStorage.setItem('studio.showViewers', countOption.checked ? '1' : '0');
  if (S.twitch) setTwitch(S.twitch);
});
function setTwitch(st) {''')
change('app.js', "$('#pill-viewers').hidden = !live;", "$('#pill-viewers').hidden = !live || !countVisible();")
change('app.js',' · ${st.stream.viewers} зрителей`',"${countVisible() ? ' · ' + st.stream.viewers + ' зрителей' : ''}`")
with (root/'app.css').open('a', encoding='utf-8') as out:
    out.write("""
:root{--bg:#0b1014;--card:#141c22;--card-2:#1d2931;--line:#30404a;
--text:#eaf3f7;--muted:#a1b4bf;--accent:#176b60;--accent-2:#61efd0;--ok:#4ee9c3}
.btn.primary{background:#52eac6;color:#08201a}
#pill-viewers[hidden]{display:none!important}
""")

change('tts/index.html','</a> Озвучка</h1>', '</a> Озвучка и алерты</h1>')
change('tts/index.html','<h2>Пульт</h2>','<h2>Озвучка сообщений</h2>')
change('tts/index.html','<h2>Сейчас звучит</h2>','<h2>Предпросмотр озвучки</h2>')
change('tts/index.html','>🎧</button>','>🎧 Только мне</button>')
change('tts/index.html','>▶ В очередь</button>','>▶ В эфир</button>')
with (root/'tts/panel.css').open('a',encoding='utf-8') as out:
    out.write("""
:root{color-scheme:dark;--bg:#0c1014;--card:#151b21;--line:#303b46;--text:#eff6fa;--muted:#a3b2c1;--accent:#4ceeca}
body,header{background:#0d1115;color:#edf4fb;font-family:"Segoe UI",sans-serif}
header{border-bottom:1px solid #29363e}
nav{border-bottom:2px solid #4ceeca}
nav button.active{background:#4ceeca;color:#09221c;border-radius:8px 8px 0 0}
.card{background:#141a20;border:1px solid #2e3942;border-radius:12px;min-width:0}
.card h2{color:#f2f7fc;font-size:18px;text-transform:none;letter-spacing:0}
input[type=range]{accent-color:#4ceeca}
#previewBtn{background:#4ceeca;color:#082620;font-weight:600;width:auto;white-space:nowrap}
#testBtn{background:#202d36;color:#fff;border:1px solid #45545e}
#current{background:linear-gradient(120deg,#153f3d,#122328);border:1px solid #309c89;border-radius:9px;padding:14px}
@media(min-width:1000px){#tab-main .dash{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:15px}
#tab-main .dash>.card:nth-child(n+3){grid-column:1/-1}}
""")

change('tts/index.html','<div class="dash">','''<div class="dash">
      <div id="studioAlert" class="card">
        <h2>Предпросмотр алерта</h2>
        <div class="studioChoose">
          <select id="studioEvent" aria-label="Событие">
            <option value="sub">Подписка</option><option value="follow">Фоллов</option>
            <option value="resub">Продление подписки</option><option value="subgift">Подарочная подписка</option>
            <option value="submysterygift">Несколько подписок</option><option value="raid">Рейд</option>
            <option value="cheer">Битсы</option>
          </select><span id="studioFlag"></span>
        </div>
        <div class="studioStage"><div id="studioMedia"></div><strong id="studioText"></strong></div>
        <div class="studioChoose"><small>Пример с тестовыми данными, только для вас</small><button id="studioEdit">Настроить алерт</button></div>
      </div>''')
change('tts/index.html','<script src="/tts/alerts.js"></script>','<script src="/tts/alerts.js"></script>\n<script src="/tts/studio-preview.js"></script>')
change('tts/index.html','<b class="l">Управление</b>','<b class="l">Озвучка</b>')
change('tts/index.html','<b class="l">Уведомления</b>','<b class="l">Алерты</b>')
change('tts/alerts.js',"' Проверить'","' В эфир'")
(root/'tts/studio-preview.js').write_text(Path(__file__).with_name('AlertPreview.js').read_text(encoding='utf8'),encoding='utf8')
with (root/'tts/panel.css').open('a',encoding='utf8') as out:
    out.write("""
:root{--accent2:#52eac7}
header h1{color:#f2f6fa;font-size:23px}
header nav{width:100%;margin-left:0;gap:6px}
nav button{background:#192227;color:#e1edef;padding:9px 14px;font-size:14px}
button.primary{color:#08251c}
button:not(.primary):not(.warn):not(.danger):not(.active){background-color:#1a252c}
.card h2{padding-bottom:10px;border-bottom:1px solid #2e3942;margin-bottom:12px}
.studioChoose{display:flex;align-items:center;justify-content:space-between;gap:10px;flex-wrap:wrap}
.studioChoose small,#studioFlag{color:#9eafbc}
.studioStage{margin:12px 0;min-height:180px;padding:22px 10px;display:grid;place-items:center;gap:16px;background:radial-gradient(ellipse,#163b36,#0c1316 72%);border-radius:8px}
#studioMedia:empty:before{content:'★';font-size:68px;line-height:1;color:#58f6d2;text-shadow:0 0 22px #38d7ac}
#studioMedia img,#studioMedia video{max-width:100%;max-height:200px}
#studioText{color:white;font-size:clamp(18px,1.65vw,28px);font-style:italic;overflow-wrap:anywhere;max-width:100%;text-align:center;border-block:2px solid #54ebcc;padding:8px 18px}
#studioEdit{border:1px solid var(--accent);padding:8px 12px}
#studioAlert{order:2}
#tab-main .dash>.card:nth-child(n+4){order:3}
@media(min-width:1000px){
 header{padding:16px 22px 0;gap:16px}nav button{padding:12px 24px;font-size:16px}
 main{padding:18px 22px}body{font-size:15px}.card{padding:18px}
 #tab-main .dash{grid-template-columns:minmax(0,1.1fr) minmax(0,1fr)}
 #tab-main .dash>#studioAlert{grid-column:2;grid-row:1/span 2;align-self:stretch}
 #tab-main .dash>.card:nth-child(2){grid-column:1;grid-row:1}
 #tab-main .dash>.card:nth-child(3){grid-column:1;grid-row:2}
 #tab-main .dash>.card:nth-child(n+4){grid-column:1/-1}
 .studioStage{min-height:260px}
}
@media(max-width:999px){#tab-main .dash{grid-template-columns:1fr}#tab-main .dash>.card{grid-column:1/-1}}
@media(max-width:680px){header nav{flex-wrap:wrap}nav button{flex:1;padding:7px 5px}}
""")

# Use the same typography and controls for the optional bundled Stream Panel.
change('index.html','<div class="brand"><img src="/icon.svg" alt=""><span>Stream Panel</span></div>',
       '<div class="brand"><svg aria-hidden="true" viewBox="0 0 24 24"><path d="M4 3v18l17-9Z" stroke="#52ebc6" stroke-width="3" stroke-linejoin="round" fill="none"/></svg><span>KR4V3R Studio</span></div>')
with (root/'app.css').open('a', encoding='utf8') as out:
    out.write("""
:root{--bg:#0c1014;--card:#13191e;--card-2:#1a232b;--line:#2c3941;--accent:#176459;--accent-2:#57ebc8;--radius:10px;accent-color:var(--accent-2)}
body{font-family:"Segoe UI",sans-serif}
.topbar,.tabbar{background:#0e1317;backdrop-filter:none;border-color:var(--line)}
.brand svg{height:27px;width:27px}
.brand{font-size:18px}
.card h2{color:#f2f7fa;border-bottom:1px solid var(--line);padding-bottom:10px;font-size:18px}
.card h3{color:#bdd0db;text-transform:none;font-size:15px;letter-spacing:0}
.btn:not(.on,.armed,.primary,.danger),.card input:not([type=checkbox],[type=range],[type=color]),.card select,.card textarea,.card-help,.scene:not(.program,.preview){background:#11191e;color:#edf6f9;border-color:#344049;border-radius:7px}
.btn.primary{background:#52ebc6;color:#082620;border-color:#52ebc6}
.btn.primary:hover{background:#80f8da}
.btn:not(.armed,.danger):hover,.scene:hover{border-color:var(--accent-2)}
:focus-visible{outline:2px solid #52ebc6;outline-offset:2px}
@media(min-width:950px){.topbar{padding:14px 20px}.card{padding:17px}.scene-grid{gap:12px}}
""")

# Serve the Studio overlay at the existing Stream Panel URL.
(root / 'timer.html').write_bytes(Path(__file__).with_name('timer.html').read_bytes())

# The packaged panel uses only the Studio child-process pipe.
(root.parent/'lib/obs.js').write_bytes(Path(__file__).with_name('EngineClient.js').read_bytes())
ac = root.parent/'lib/auto-category.js'
source = ac.read_text(encoding='utf8')
start = source.index('  async obsCaptures()')
end = source.index('  async detect()',start)
source = source[:start]+'''  async obsCaptures() {
    const {scene,sources} = await this.obs.call('StudioCaptures');
    if (!scene || !Array.isArray(sources)) throw Error('Нет данных о сцене');
    const games = [], result = {scene, games, monitor:false, desktop:null};
    for (const item of sources) {
      if (item.kind === 'monitor_capture') {
        result.monitor = true;
        result.desktop ??= item.source;
        continue;
      }
      const exe = String(item.exe || '').trim().toLowerCase();
      if (!item.hooked || !exe || NOT_GAMES.has(exe)) {
        result.desktop ??= item.source;
        continue;
      }
      games.push({exe, title:item.title || '', source:item.source, kind:item.kind});
    }
    games.sort((a,b)=>Number(b.kind==='game_capture')-Number(a.kind==='game_capture'));
    return result;
  }

''' + source[end:]
start=source.index('    // источник захвата игры')
end=source.index('    if (caps.games.length) {\n      const known',start)
source=source[:start]+source[end:]
source=source.replace('const TICK_MS = 2_000;', 'const TICK_MS = 500;').replace('OBS: «','Studio: «').replace('OBS: сцена','Studio: сцена')
source=source.replace('          this.appliedFor = found.exe;', '''          // Twitch search may have finished after a scene switch or stream stop.
          if (!this.settings.enabled || (this.settings.onlyLive && !this.isLive())) return;
          const latest = await this.detect();
          if (!latest || latest.exe !== found.exe) return;
          this.appliedFor = found.exe;''')
source=source.replace('  async detect() {',"""  async detect() {
    if (!this.obs.connected) return null;
    if (this.obs.studioCategory) {
      const cfg={scenes:this.settings.scenes,known:Object.keys(this.mappings),ignore:[...NOT_GAMES],useProcesses:this.settings.useProcesses};
      try {
        const match=await this.obs.studioCategory(cfg);
        if (!match.needProcesses) return match;
        const now=this.now();
        if (!this.allProcs || now-this.allProcs.at>10000)
          this.allProcs={at:now,set:new Set(await this.procs().catch(()=>null)||[])};
        cfg.running=Object.values(this.mappings).filter(m=>m.category&&this.allProcs.set.has(m.exe)).map(({exe,title})=>({exe,title}));
        return await this.obs.studioCategory(cfg);
      } catch { return null; }
    }""")
ac.write_text(source,encoding='utf8')

page=root/'index.html'
html=page.read_text(encoding='utf8')
start=html.index('<legend>OBS WebSocket</legend>')
end=html.index('</fieldset>',start)
html=html[:start]+'''<legend>KR4V3R Studio</legend>
        <p class="hint">Панель подключается к движку Studio автоматически. Адрес и пароль не нужны.</p>
        <input type="hidden" name="obsUrl"><input type="hidden" name="obsPassword">
      '''+html[end:]
page.write_text(html.replace('title="OBS"><i></i>OBS','title="Studio"><i></i>Studio'),encoding='utf8')
app=root/'app.js'
lines=app.read_text(encoding='utf8').splitlines()
for i,line in enumerate(lines):
    if 'toast(' in line and 'Настройки сервера WebSocket' in line:
        lines[i]="  toast('Нет связи с движком Studio. Перезапустите Stream Panel в локальных сервисах.');"
    elif 'Подключите OBS' in line and 'Настройки сервера WebSocket' in line:
        lines[i]="    { done: !!S.obs.connected, text: 'Связь со Studio', hint: 'Панель подключается автоматически.', btn: 'Проверить', go: () => $('#pill-obs').click() },"
    elif line.startswith('setTab(localStorage.getItem(TAB_KEY)'):
        lines[i]="""if (location.hash === '#autocat-card') {
  setTab(LITE?'live':'twitch');
  setTimeout(()=>document.getElementById('autocat-card')?.scrollIntoView(),600);
} else """+line
    else:
        lines[i]=line.replace('OBS не подключён','Studio не подключена').replace('OBS подключён','Studio подключена').replace('к OBS…','к Studio…').replace('в OBS','в Studio').replace('сцене OBS','сцене Studio')
app.write_text('\n'.join(lines)+'\n',encoding='utf8')

# A dedicated native event requests a real Twitch clip without changing chat preferences.
change('../lib/clip-requests.js', "async add({ phrase =", "async add({ studioClip = false, phrase =")
change('../lib/clip-requests.js', "if (st.clip) {", "if (studioClip || st.clip) {")
change('../lib/panel-server.js', "  twitch.on('event', (ev) => highlights.onEvent(ev));", """
  obs.on('event', (type, payload) => {
    if (type !== 'StudioVoiceClip' || !obs.connected || !/^[а-яё]{2,32}$/u.test(payload?.word || '')) return;
    if (!twitch.user) return notice('Голосовые клипы требуют входа в Twitch');
    addClipRequest({ source: 'voice', phrase: payload.word, studioClip: true })
      .then(r => { if (r && !r.clip) notice('Клип не создан. Проверьте права Twitch и настройки записи эфира.'); })
      .catch(() => notice('Ошибка голосового клипа Twitch'));
  });
  twitch.on('event', (ev) => highlights.onEvent(ev));""")

def snippet(name):
    return Path(__file__).with_name(name+'.js').read_text(encoding='utf8')
change('index.html','<section class="card" data-sec="deck">','<section class="card" data-sec="deck" id="studio-deck-card">')
change('index.html','Клавиша работает в любой программе, даже в игре (приложение для Windows)','Глобальная клавиша • во всех приложениях при работающей Studio')
change('app.js','function fieldInput(a, key, label, src) {','function fieldInput(a, key, label, src) {\n'+snippet('StudioFields'))
change('app.js','!(APP && x.global)','!x.global')
change('app.js',"    case 'state':","    case 'studioKeys': S.studioFailed=m.failed||[]; updateKeyHint(); break;\n    case 'state':\n      S.studioFailed=m.studioFailed||[];")
change('app.js','appState?.globalFailed?.includes(editId)','S.studioFailed?.includes(editId)')
change('app.js','Глобальная клавиша работает в приложении Stream Panel для Windows. В браузере — только пока окно панели активно.','Работает без открытой панели, пока запущен сервис Stream Panel в Studio.')
with app.open('a',encoding='utf8') as out:
    out.write('\n'+snippet('StudioCards')+'\n')
change('../lib/panel-server.js','  tts.onSummary((summary) =>',snippet('StudioBindings')+'\n  tts.onSummary((summary) =>')
change('../lib/panel-server.js','      macros: macros.list,','      macros: macros.list, studioFailed,')

# All overlay buttons use the same local Studio bridge.
change('index.html','Копировать → в OBS: Источники → + → <b>Браузер</b>.','Нажмите «На сцену», чтобы добавить источник в выбранную сцену Studio.')
change('index.html','Скопировать адрес оверлея для OBS: опрос и прогноз на экране стрима','Добавить опрос и прогноз в текущую сцену')
change('index.html','📺 На экран','＋ На сцену')
change('tts/index.html','<span id="playerBadge"', '<button type="button" id="studioAddVoice" title="Добавить озвучку и алерты в текущую сцену">＋ На сцену</button><span id="playerBadge"')
ttsPage=root/'tts/index.html'
s=ttsPage.read_text(encoding='utf8')
start=s.index('<h2>Подключение к OBS</h2>')
end=s.index('</p>',s.index('Плеер показывает и алерты',start))+4
s=s[:start]+'''<h2>Озвучка и алерты на сцене</h2><p>Нажмите «На сцену» вверху панели. Studio добавит плеер 1920×1080 и отдельную дорожку в микшере. Повторное нажатие использует тот же источник.</p><code hidden id="playerUrl"></code>'''+s[end:]
ttsPage.write_text(s,encoding='utf8')

s=app.read_text(encoding='utf8')
def between(begin,end,new):
    global s
    start=s.index(begin)
    stop=s.index(end,start)
    s=s[:start]+new+s[stop:]
between('async function copyTimerUrl(t)', 'async function editTimer(t)', '''
function addStudioOverlay(url,wide=false) {
  if(typeof window.kr4StudioOverlay!=='function'){
    toast('Откройте раздел в KR4V3R Studio', 'err');
    return;
  }
  window.kr4StudioOverlay(url,wide);
}
function addTimer(t) {
  addStudioOverlay(overlayBase()+'/timer.html?name='+encodeURIComponent(t.name));
}
''')
between("  const copy = h('button', {","  ttsRefs.status =", """
  const copy = h('button',{class:'btn small',type:'button',onclick:()=>addStudioOverlay(playerUrl)},'＋ На сцену');
""")
between('async function copyOverlay(', 'function renderOverlays()',"""
function addOverlay(path) {
  addStudioOverlay(overlayBase()+path,path==='/poll.html' && S.pollOverlay?.layout==='row');
}
""")
between("$('#poll-overlay')?.addEventListener", 'function goalFields(', """
$('#poll-overlay')?.addEventListener('click',()=>addOverlay('/poll.html'));
function addGoal(g) {
  addOverlay('/goal.html?name='+encodeURIComponent(g.name));
}
""")
s=s.replace('copyGoalUrl(g)','addGoal(g)').replace('copyTimerUrl(t)','addTimer(t)').replace('copyOverlay(', 'addOverlay(')
s=s.replace('Адрес для источника «Браузер» в Studio','Добавить браузерный источник в текущую сцену').replace("}, 'OBS')","}, '＋ На сцену')")
s=s.replace("}, 'Копировать')","}, '＋ На сцену')").replace("btn: 'Скопировать адрес'","btn: '＋ На сцену'")
s=s.replace('«Копировать» → в Studio: Источники → + → Браузер → вставьте адрес и размер.', 'Нажмите «На сцену». Размер источника задаётся автоматически.')
s=s.replace('Добавьте в Studio источник «Браузер» с этим адресом, 1920×1080, и включите «Управлять аудио через OBS».','Нажмите «На сцену» для подключения источника 1920×1080 с отдельным звуком.')
app.write_text(s,encoding='utf8')

# Studio's local goal overlay handles completion per goal, never per scene.
(root/'goal.html').write_bytes(Path(__file__).with_name('goal.html').read_bytes())

for f in ['silero.cjs','silero-worker.py']:
    (root.parent/'lib/tts'/f).write_bytes(Path(__file__).with_name(f).read_bytes())
for f in ['../lib/tts/settings.js','tts/panel.js']:
    change(f,"'google', 'piper', 'browser'","'google', 'piper', 'silero', 'browser'")
change('../lib/tts/tts.js',"  if (voice.engine === 'browser') return null;", """  if (voice.engine === 'silero') return require('./silero.cjs')(text,voice.voice);
  if (voice.engine === 'browser') return null;""")
change('tts/index.html','<details class="card fold" id="voicesCard">','''<section class="card">
<h2>Голоса для зрителей</h2>
<p class="hint">Общий каталог Studio. Настройки канала и личные данные в ссылку не входят.</p>
<input readonly id="studioCatalog" style="width:95%" value="https://github.com/RazerDisa/KR4V3R-Studio/blob/redesign/0.8.0/VOICES.md">
<button type="button" id="copyCatalog">Копировать ссылку</button>
<h3>Silero • 5 русских голосов</h3>
<p>Айдар, Бая, Ксения, Ксения 2 и Евгений. Для локального синтеза установите Python 3.12 x64 и запустите Install-Silero.cmd из папки Studio. Проверьте условия использования модели перед эфиром.</p>
<button type="button" id="addSilero">Добавить набор Silero</button>
</section>
<details class="card fold" id="voicesCard">''')
change('tts/panel.js',"  $('#addVoiceBtn').onclick", """  $('#copyCatalog').onclick=async()=>{
    const field=$('#studioCatalog');
    field.select();
    try {await navigator.clipboard.writeText(field.value);toast('Ссылка скопирована')}
    catch {toast(document.execCommand('copy')?'Ссылка скопирована':'Нажмите Ctrl+C')}
  };
  $('#addSilero').onclick=()=>{
    if(!S?.voices)return toast('Дождитесь подключения');
    if(voicesDraft)return toast('Сначала сохраните таблицу голосов');
    const used=new Set(S.voices.flatMap(v=>[v.id,...(v.aliases||[])]));
    const list=[["айдар","aidar"],["бая","baya"],["ксения","kseniya"],["ксения2","xenia"],["евгений","eugene"]].filter(([id,name])=>!used.has(id)&&!used.has(name));
    if(!list.length)return toast('Имена уже есть в библиотеке');
    update({voices:[...S.voices,...list.map(([id,voice])=>({id,voice,engine:'silero',aliases:[voice],rate:0,pitch:0,effect:'none',enabled:true}))]});
    $('#voicesCard').open=true;
    toast('Отправлено на добавление: '+list.length+' из 5. Занятые имена пропущены.');
  };
  $('#addVoiceBtn').onclick""")

change('../lib/panel-server.js','bus, config, obs, twitch, macros, lanUrls, tts, goals, chatbot, stats, highlights, clipRequests, autoCategory,',"""bus, config, obs, twitch, macros, lanUrls, tts, goals, chatbot, stats, highlights, clipRequests, autoCategory,
        timers, shoutout, saveNative(key,value){
          config[key]=value;
          saveConfig();
          broadcast(fullState());
        },""")

(root.parent/'lib/counter-bridge.js').write_bytes(Path(__file__).with_name('CounterBridge.js').read_bytes())
change('../lib/panel-server.js',"import { Timers } from './timers.js';","""import { Timers } from './timers.js';
import { NativeTimers, NativeGoals } from './counter-bridge.js';""")
for kind in ('Timers','Goals'):
    change('../lib/panel-server.js','new '+kind+'({',"new (process.env.STUDIO_COUNTERS==='1'?Native"+kind+":"+kind+")({")
    call=kind.lower()+'.action(msg.op, msg.params || {})'
    change('../lib/panel-server.js',call,'await '+call)
for call in ('this.timers.update(t.id, { minutes: a.minutes });','this.timers.reset(t.id);'):
    change('../lib/macros.js',call,'await '+call)

change('../lib/panel-server.js','  const highlights = new Highlights({','  const highlights = new Highlights({\n    studio:obs,')
change('../lib/highlights.js','constructor({ settings, fire, isLive, onStatus, now = () => Date.now() }) {',"""constructor({ studio, settings, fire, isLive, onStatus, now = () => Date.now() }) {
    this.studio=studio;""")
change('../lib/highlights.js','    const base = Math.max(2, median(windows));',"""    if(this.studio?.studioMoment){
      const levels=[];
      if(this.settings.useMic)for(let k=nowSec-120;k<nowSec-3;k++){
        const level=this.secs.get(k)?.mic;
        if(level!=null&&level>-60)levels.push(level);
      }
      const recent=Math.max(-100,...[0,1,2].map(i=>this.secs.get(nowSec-i)?.mic??-100));
      return {msgs,windows,levels,recent,events,eventText,counts:Object.fromEntries(Object.entries(kindUsers).map(([k,v])=>[k,v.size]))};
    }
    const base = Math.max(2, median(windows));""")
change('../lib/highlights.js','  tick() {',"""  async studioTick(){
    if(this.busy||!this.studio.connected)return;
    this.busy=true;
    try{
      const live=!!this.isLive(),now=this.now(),settings=this.settings;
      if(live&&!this.wasLive)this.count=0;
      this.wasLive=live;
      const {pending,fire,...status}=await this.studio.studioMoment({...this.evaluate(),live,now,settings,pending:this.pending,count:this.count,lastFire:this.lastFire});
      if(settings!==this.settings||live!==!!this.isLive()||this.stopped||this.now()-now>3000){this.pending=null;return}
      this.last={...status,live,count:this.count};
      this.onStatus(this.status());
      this.pending=pending||null;
      if(fire&&live&&this.settings.enabled)this.#fire(fire,now);
    }catch{this.pending=null}
    finally{this.busy=false}
  }

  tick() {
    if(this.studio?.studioMoment)return this.studioTick();""")
change('../lib/highlights.js','stop() { clearInterval(this.timer); }','stop() { this.stopped=true; clearInterval(this.timer); }')
