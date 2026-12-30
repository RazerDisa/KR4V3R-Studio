// Выгружает дизайны Donate Goal в designs.json: структура SVG и значения атрибутов на каждом проценте.
// Запуск: node native/designs/export.cjs <папка donate-goal>. В сборке не участвует: готовый файл лежит в репозитории.
const fs = require('fs'), path = require('path');
const { chromium } = require('playwright');
const source = process.argv[2];
if (!source) throw new Error('Укажите папку donate-goal');
const pub = path.join(source, 'public');
const html = fs.readFileSync(path.join(pub, 'overlay.html'), 'utf8');
const order = [...html.matchAll(/static\/designs\/([\w]+\.js)/g)].map((m) => m[1]).filter((f) => f !== 'custom.js');
(async () => {
  const browser = await chromium.launch();
  const page = await browser.newPage({ viewport: { width: 1000, height: 1000 } });
  await page.setContent(`<style>${fs.readFileSync(path.join(pub, 'overlay.css'), 'utf8')}</style><div id="graphic"></div>`);
  // Одинаковая «случайная» картинка при каждой выгрузке
  await page.evaluate(() => { let s = 7; Math.random = () => ((s = (s * 16807) % 2147483647) - 1) / 2147483646; });
  for (const f of order) await page.addScriptTag({ content: fs.readFileSync(path.join(pub, 'designs', f), 'utf8') });
  const data = await page.evaluate(() => {
    const STEPS = 100, out = [];
    const short = (v) => String(v).replace(/-?\d+\.\d{3,}(e-?\d+)?/g, (n) => String(Math.round(Number(n) * 100) / 100));
    for (const def of Object.values(DESIGNS.list)) {
      const item = { id: def.id, name: def.name, layout: def.layout };
      out.push(item);
      if (def.id === 'classic') continue; // не SVG, рисуется отдельно
      const el = document.getElementById('graphic');
      el.innerHTML = '';
      const design = def.mount(el);
      const svg = el.querySelector('svg');
      item.box = svg.getAttribute('viewBox').split(' ').map(Number);
      const index = new Map(), nodes = [];
      const read = (n) => {
        const a = {};
        for (const { name, value } of n.attributes) if (!['id', 'class', 'style', 'viewBox', 'preserveAspectRatio'].includes(name)) a[name] = short(value);
        const st = n.style;
        if (st.display === 'none') a.hidden = '1';
        if (st.opacity !== '') a.opacity = short(st.opacity);
        if (st.transform) { delete a.transform; a.css = short(st.transform.replace(/px|deg/g, '')); }
        if (st.strokeDasharray) a['stroke-dasharray'] = short(st.strokeDasharray.replace(/px/g, ''));
        if (st.strokeDashoffset) a['stroke-dashoffset'] = short(st.strokeDashoffset.replace(/px/g, ''));
        const rise = st.getPropertyValue('--rise');
        if (rise) a.rise = short(rise.replace('px', ''));
        const blur = /blur\((\d+)px\)/.exec(st.filter);
        if (blur) a.blur = blur[1];
        if (n.tagName === 'text') a.text = n.textContent;
        return a;
      };
      for (let step = 0; step <= STEPS; step++) {
        design.update(step / STEPS);
        const seen = new Set();
        const walk = (n, parent) => {
          if (n.tagName === 'filter') return;
          let i = index.get(n);
          if (i === undefined) {
            i = nodes.length; index.set(n, i);
            const node = { t: n.tagName, p: parent, a: {}, last: {} };
            const cls = n.getAttribute('class');
            if (n !== svg && cls) node.c = cls;
            if (n.id) node.id = n.id;
            if (step) node.from = step;
            const cs = getComputedStyle(n);
            if (n !== svg && (cls || n.style.transform)) {
              let [ox, oy] = cs.transformOrigin.split(' ').map(parseFloat);
              if (cs.transformBox === 'fill-box') { const b = n.getBBox(); ox += b.x; oy += b.y; }
              if (ox || oy) node.o = [Math.round(ox * 100) / 100, Math.round(oy * 100) / 100];
            }
            if (n.style.animationDelay) node.delay = parseFloat(n.style.animationDelay);
            if (n.style.animationDuration) node.time = parseFloat(n.style.animationDuration);
            nodes.push(node);
          }
          seen.add(i);
          const node = nodes[i], now = read(n);
          for (const k of new Set([...Object.keys(now), ...Object.keys(node.last)])) {
            if (now[k] === node.last[k]) continue;
            (node.a[k] ||= []).push([step, now[k] ?? '']);
          }
          node.last = now;
          for (const c of n.children) walk(c, i);
        };
        walk(svg, -1);
        nodes.forEach((n, i) => { if (!seen.has(i) && n.to === undefined) n.to = step; });
      }
      for (const n of nodes) {
        delete n.last;
        // Одно значение на все проценты хранится строкой
        for (const k of Object.keys(n.a)) if (n.a[k].length === 1 && n.a[k][0][0] === (n.from || 0)) n.a[k] = n.a[k][0][1];
        if (!Object.keys(n.a).length) delete n.a;
      }
      item.nodes = nodes;
    }
    return out;
  });
  await browser.close();
  const file = path.join(__dirname, 'designs.json');
  fs.writeFileSync(file, '[\n' + data.map((d) => JSON.stringify(d)).join(',\n') + '\n]\n');
  const classes = new Set(data.flatMap((d) => (d.nodes || []).flatMap((n) => (n.c || '').split(' ').filter(Boolean))));
  const attrs = new Set(data.flatMap((d) => (d.nodes || []).flatMap((n) => Object.keys(n.a || {}))));
  console.log(data.length, 'дизайнов,', fs.statSync(file).size, 'байт');
  console.log([...classes].join(' ')); console.log([...attrs].join(' '));
})();
