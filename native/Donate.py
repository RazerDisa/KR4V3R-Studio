"""Apply the Studio skin only to the bundled control panel. Keep overlay routes untouched."""
from pathlib import Path
import re
import sys
root = Path(sys.argv[1]) / 'public'
html = (root/'panel.html').read_text(encoding='utf8')
js = (root/'panel.js').read_text(encoding='utf8')
def replace(s, before, after):
    if s.count(before)!=1:
        raise ValueError(f'Unexpected Donate Goal version: {before}')
    return s.replace(before,after)
def icon(path):
    return '<svg aria-hidden="true" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"><path d="'+path+'"/></svg>'
html = re.sub(r'<link [^>]+fonts.googleapis.com[^>]*>', '', html)
html = replace(html,'</head>', '<style>\n'+Path(__file__).with_name('Donate.css').read_text(encoding='utf8')+'\n</style></head>')
html = replace(html,'<h1>Donate <span>Goal</span></h1>', '<h1>'+icon('M21 12a9 9 0 1 1-9-9m4 9a4 4 0 1 1-4-4m0 4 9-9m-4 4V3m0 4h4')+'Сборы <span>Donate Goal</span></h1>')
for old,title,path in [
 ('🏠 Главная','Сборы','M2 10 12 2l10 8v11h-7v-7H9v7H2z'),
 ('💸 Донаты','Донаты','M3 4h18v16H3z M7 9h10M7 14h6'),
 ('🎨 Дизайны','Оформление','M3 3h7v7H3z M14 3h7v7h-7z M3 14h7v7H3z M14 14h7v7h-7z'),
 ('🖼 Свой дизайн','Свой дизайн','M3 3h18v18H3z M3 17l6-6 4 4 3-3 5 5M15 7h1'),
 ('⚙️ Настройки','Настройки','M5 3v9m0 4v5M12 3v4m0 4v10M19 3v9m0 4v5M3 12h4v4H3zM10 7h4v4h-4zM17 12h4v4h-4z')]:
    html=replace(html,old,icon(path)+title)
html=replace(html,'📺 Для OBS','Предпросмотр оверлея')
html=replace(html,'нажмите на сбор, чтобы настроить его','выберите цель для редактирования')
html=re.sub(r'(<h2[^>]*>)[^а-яА-Яa-zA-Z<]+ ',r'\1',html)
html=replace(html,'<div class="obs">','''<div class="obs">
          <div class="send-row"><select id="studioView" aria-label="Вид оверлея"><option value="">Весь оверлей</option><option value="bar">Только шкала</option><option value="top">Топ донатеров</option></select>
          <button id="studioAdd" hidden>＋ На сцену</button></div>''')
html=replace(html,'OBS → Источники → «+» → <b>Браузер</b>, размер <b>640×300</b>, фон прозрачный. Тестовый донат в сумму не идёт.', 'Тест увидят зрители, если оверлей в эфире. Сумма сбора не изменится.')
html=replace(html,'id="livePreview"','id="livePreview" title="Оверлей выбранного сбора"')
html=replace(html,'<div class="goal-cards"', '<div id="studioSummary" aria-live="polite"></div><div class="goal-cards"')
js=replace(js,'✏️ Сбор «','Сбор «')
js=replace(js,'Ссылка OBS','＋ На сцену')
html=replace(html,'<button class="small" data-copy="overlayUrl">Копировать</button>','')
js=replace(js,'navigator.clipboard.writeText(overlayUrlFor(g.id)).then(() => flash(`Ссылка для «${g.title}» скопирована`));',"""if(window.kr4StudioOverlay)window.kr4StudioOverlay(overlayUrlFor(g.id));
      else flash('Откройте «Сборы» в KR4V3R Studio');""")
js=js.replace("(g.isMain ? '⭐ ' : '') + g.title","g.title")
js=replace(js,"  const box = $('#goalCards');","""  const current=S.goals.find(g=>g.id===selGoal);
  if(current) {
    const left=current.target-current.summary.total;
    $('#studioSummary').textContent=left>0?'Осталось '+fmt(left):'Цель достигнута';
  }
  const box = $('#goalCards');""")
js=replace(js,"    card.className = 'goal-card'", """    card.tabIndex=0;
    card.onkeydown=e=>{if(e.target===card&&['Enter',' '].includes(e.key)){e.preventDefault();card.click()}};
    card.className = 'goal-card'""")
js=replace(js,"  add.className = 'goal-card add';","""  add.tabIndex=0;
  add.onkeydown=e=>{if(['Enter',' '].includes(e.key)){e.preventDefault();add.click()}};
  add.className = 'goal-card add';""")
js=replace(js,"    $('#overlayUrl').value = overlayUrlFor(g.id);","    updateStudioView(g.id);")
js=replace(js,"    setFrame($('#livePreview'), '/overlay?bg' + q);","")
js+="""
function updateStudioView(id) {
  const view=document.getElementById('studioView').value;
  const url=new URL(overlayUrlFor(id));
  if(view)url.searchParams.set('view',view);
  document.getElementById('overlayUrl').value=url.href;
  url.searchParams.set('bg','');
  setFrame(document.getElementById('livePreview'),url.pathname+url.search);
}
document.getElementById('studioView').onchange=()=>{if(S)updateStudioView(selGoal)};
"""
(root/'panel.html').write_text(html,encoding='utf8')
(root/'panel.js').write_text(js,encoding='utf8')

api=root.parent/'lib/app.js'
api.write_text(replace(api.read_text(encoding='utf8'),'flush: () => store.flush(),',"""flush: () => store.flush(),
      nativeGoals:()=>allGoals().map(g=>publicState(g.id)),
      editNativeGoal(id,p){
        if(!goalById(id))throw Error('Сбор не найден');
        const err=setGoalFields(id,{title:p.title,target:p.target});
        if(err)throw Error(err);
        broadcast();
      },"""),encoding='utf8')
