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
