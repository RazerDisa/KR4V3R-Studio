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
