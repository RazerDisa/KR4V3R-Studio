# Темы встроенного чата: что нужно от дизайнера

Встроенный чат («Чат OBS» → «На сцены • нативный чат») рисуется самой Studio, без браузера. HTML, CSS и анимация в нём не работают.
Готовый пример — тема «Клевер»: рисунки в `native/clover/`, код в `native/Clover.hpp`. Она доступна только каналу `live_el`, её не менять.

## Темы

| Ключ | Название |
|---|---|
| glass | Стекло |
| aurora | Северное сияние |
| manga | Манга |
| console | Терминал |
| sakura | Сакура |
| lunar | Лунное золото |
| arcade | Аркада |
| paper | Блокнот |
| ember | Пламя |
| ocean | Океан |
| minimal | Минимализм |
| berry | Ягодный джем |
| cyber | Киберпанк |
| broadcast | Спорт |

## Размеры

- Источник 420×720 px, новые сообщения снизу. Всё задаётся в em, 1em = 16 px (100 % шрифта).
- Высота и ширина окошка зависят от текста: от одной до пяти строк. Рамка не может быть одной картинкой на всё окошко.
- Украшения не должны закрывать ник, роль, текст и аватарку и выходить за край 420 px.

## Что сдать

Ветка `design/chat-themes` от `claude/native-donate-goal`, папка `native/chat-themes/<ключ>/`:

1. `theme.json` — описание (ниже).
2. Рисунки украшений: PNG с прозрачностью, 44 px на 1em, до 60 КБ каждый, не больше четырёх на тему. Рядом исходник SVG.
3. `preview.png` — как должно выглядеть: 420×720, пять сообщений (короткое, на пять строк, со стримером, модератором и VIP).

Код `native/*.hpp`, `*.inc`, `apply.py` не менять: темы подключит разработчик.
Рисунки и шрифты — только свои или со свободной лицензией. Лицензию указать в `theme.json`.

```json
{
  "key": "sakura",
  "license": "свой рисунок",
  "avatar": {"size": 2.75, "shape": "circle", "ring": "#ffa7d4", "ringWidth": 0.1, "place": "outside"},
  "bubble": {
    "shape": "rounded", "radius": [0.35, 1.7, 0.35, 1.7],
    "fill": ["#451d36ed"], "fillAngle": 0,
    "border": "#f8a5c7", "borderWidth": 0.12,
    "innerBorder": null, "glow": "#f8a5c755", "glowSize": 0.3,
    "padding": [0.7, 1.2, 0.72, 1.2]
  },
  "name": {"font": "Segoe UI", "size": 0.95, "color": "#ffb5d6", "uppercase": false, "spacing": 0, "prefix": "✿ "},
  "role": {"size": 0.6, "radius": 0.25, "style": "outline"},
  "text": {"font": "Segoe UI", "color": "#ffffff"},
  "margin": {"top": 1.2, "bottom": 0.9},
  "images": [
    {"file": "branch.png", "width": 4.6, "height": 2.9, "anchor": "top-right", "dx": 0.9, "dy": -1.5, "layer": "front", "mirror": false}
  ]
}
```

- `shape`: `rounded`, `hexagon`, `rect` или `cut` (срезанный угол). `radius` — четыре угла по часовой стрелке от левого верхнего.
- `fill`: один цвет или несколько для плавного перехода под углом `fillAngle`. Цвета `#rrggbb` или `#rrggbbaa`.
- `anchor`: `top-left`, `top`, `top-right`, `left`, `right`, `bottom-left`, `bottom`, `bottom-right`. `dx`, `dy` — сдвиг в em, вправо и вниз.
- `layer`: `back` (под текстом) или `front` (поверх рамки).
- `role.style`: `outline`, `solid` или `none`. Цвета ролей общие: стример `#ff4d6d`, модератор `#2ee59d`, VIP `#e05dff`, подписчик `#8c7bff`, зритель `#c8d6e6`.
- `font`: шрифты Windows — Segoe UI, Consolas, Cascadia Mono, Georgia. Другой шрифт — только файлом с лицензией OFL.

## Как встроено

`native/chat-themes/themes.js` — эскиз дизайнера. В Studio его повторяет `native/ChatArt.hpp`: те же координаты, рисует QPainter в фоновом потоке, готовые сообщения не перерисовываются. Правка в `themes.js` сама в Studio не попадает, её надо повторить в `ChatArt.hpp`.

Отличия от эскиза: справа оставлено место под украшение в углу, месяц в «Лунном золоте» поднят выше плашки роли, на крупном шрифте сначала исчезает время, потом роль, а ник остаётся; без аватаров рамка сдвигается влево.
