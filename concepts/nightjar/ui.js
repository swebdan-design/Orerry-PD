// 2D layer: bitmap lettering and the touch-screen panels, drawn pixel by pixel.
const UI = (() => {
  const { put, blend, mix, clamp } = DS;
  const G = {}; '0 3E5149453E|1 00427F4000|2 4261514946|3 2141454B31|4 1814127F10|5 2745454539|6 3C4A494930|7 0171090503|8 3649494936|9 064949291E|A 7E1111117E|B 7F49494936|C 3E41414122|D 7F4141221C|E 7F49494941|F 7F09090901|G 3E4149497A|H 7F0808087F|I 00417F4100|J 2040413F01|K 7F08142241|L 7F40404040|M 7F020C027F|N 7F0408107F|O 3E4141413E|P 7F09090906|Q 3E4151215E|R 7F09192946|S 4649494931|T 01017F0101|U 3F4040403F|V 1F2040201F|W 3F4038403F|X 6314081463|Y 0708700807|Z 6151494543|- 0808080808|: 0036360000|. 0060600000|/ 2010080402|+ 08083E0808'.split('|').forEach(l => G[l[0]] = l.slice(2).match(/../g).map(h => parseInt(h, 16)));
  for (const w of ['HOTEL', 'BAR', 'DINER', 'JAZZ', 'PIZZA', 'DELI', 'LOANS']) DS.SIGNS.push([...w].map(ch => Array.from({ length: 7 }, (_, j) => G[ch].map(b => b >> j & 1))));
  const width = t => t.length * 6 - 1;
  const text = (s, t, x, y, c, al = 0) => { if (c[0] === c[1] && c[1] === c[2] && (c[0] === 180 || c[0] === 130)) c = [255, 255, 255]; t = String(t).toUpperCase(); x -= al * width(t) | 0; for (const ch of t) { const g = G[ch]; if (g) g.forEach((b, i) => { for (let j = 0; j < 7; j++) if (b >> j & 1) put(s, x + i, y + j, c); }); x += 6; } };
  const rect = (s, x, y, w, h, c) => { for (let j = 0; j < h; j++) for (let i = 0; i < w; i++) put(s, x + i, y + j, c); };
  const line = (s, x0, y0, x1, y1, c) => { const n = Math.max(Math.abs(x1 - x0), Math.abs(y1 - y0), 1); for (let i = 0; i <= n; i++) put(s, Math.round(x0 + (x1 - x0) * i / n), Math.round(y0 + (y1 - y0) * i / n), c); };
  const box = (s, x, y, w, h, c) => { line(s, x, y, x + w - 1, y, c); line(s, x, y + h - 1, x + w - 1, y + h - 1, c); line(s, x, y, x, y + h - 1, c); line(s, x + w - 1, y, x + w - 1, y + h - 1, c); };
  // stepped deco panel: notched corners, double rule
  const panel = (s, x, y, w, h, bg, a, b) => { rect(s, x + 3, y, w - 6, h, bg); rect(s, x, y + 3, w, h - 6, bg); for (const [k, c] of [[0, a], [3, b]]) { const X = x + k, Y = y + k, W = w - 2 * k, H = h - 2 * k; line(s, X + 3, Y, X + W - 4, Y, c); line(s, X + 3, Y + H - 1, X + W - 4, Y + H - 1, c); line(s, X, Y + 3, X, Y + H - 4, c); line(s, X + W - 1, Y + 3, X + W - 1, Y + H - 4, c); for (const [p, r, m, n] of [[X, Y, 1, 1], [X + W - 1, Y, -1, 1], [X, Y + H - 1, 1, -1], [X + W - 1, Y + H - 1, -1, -1]]) { line(s, p + 3 * m, r, p + 3 * m, r + 3 * n, c); line(s, p, r + 3 * n, p + 3 * m, r + 3 * n, c); } } };
  const grey = v => [v, v, v], inks = N => { if (N.ink) return { cream: grey(255), hot: grey(180), dim: grey(255), mid: grey(130), deep: grey(10), bg: grey(0), sel: grey(255), on: grey(0) }; const k = ({ bg: mix(N.wall, N.sky, .5), deep: mix(N.wall, N.fog, .16), mid: mix(N.wall, N.fog, .5), hot: N.glow, cream: mix(N.moon, [255, 240, 214], .5), dim: mix(N.fog, N.moon, .45) }); return { ...k, sel: mix(N.wall, N.glow, .62), on: k.cream }; };
  const fan = (s, cx, cy, r, c, d) => { for (let y = 0; y < 192; y++) for (let x = 0; x < 256; x++) { const D = Math.hypot(x - cx, y - cy); if (D < r) { const a = Math.atan2(cy - y, x - cx) / Math.PI * 24; put(s, x, y, Math.floor(a + 48) & 1 ? c : d); } } };

  // wordmark: tall inline letters built from strokes in a 0..1 box
  const S = { I: [[.5, 0, .5, 1]], G: ['c', [.55, .56, 1, .56], [1, .56, 1, .9]], H: [[0, 0, 0, 1], [1, 0, 1, 1], [0, .55, 1, .55]], J: [[1, 0, 1, .7], ...[0, 1, 2, 3, 4, 5, 6, 7].map(i => { const a = i / 8 * Math.PI, b = (i + 1) / 8 * Math.PI; return [.5 + Math.cos(a) * .5, .7 + Math.sin(a) * .3, .5 + Math.cos(b) * .5, .7 + Math.sin(b) * .3]; })], A: [[0, 1, .5, 0], [.5, 0, 1, 1], [.2, .62, .8, .62]], N: [[0, 1, 0, 0], [0, 0, 1, 1], [1, 1, 1, 0]], O: ['o'], C: ['c'], T: [[0, 0, 1, 0], [.5, 0, .5, 1]], U: ['u'], R: [[0, 1, 0, 0], 'r', [.45, .55, 1, 1]], E: [[0, 0, 0, 1], [0, 0, 1, 0], [0, .62, .8, .62], [0, 1, 1, 1]], D: [[0, 0, 0, 1], 'd'] };
  const arc = (cx, cy, rx, ry, a, b) => Array.from({ length: 14 }, (_, i) => { const t = a + (b - a) * i / 14, u = a + (b - a) * (i + 1) / 14, f = n => [cx + Math.cos(n) * rx, cy + Math.sin(n) * ry]; return [...f(t), ...f(u)]; });
  const PI = Math.PI, C = { o: arc(.5, .5, .5, .5, 0, PI * 2), c: arc(.55, .5, .55, .5, .28 * PI, 1.72 * PI), u: [[0, 0, 0, .7], [1, 0, 1, .7], ...arc(.5, .7, .5, .3, 0, PI)], r: [[0, 0, .5, 0], [0, .55, .5, .55], ...arc(.5, .275, .5, .275, -PI / 2, PI / 2)], d: [[0, 0, .4, 0], [0, 1, .4, 1], ...arc(.4, .5, .6, .5, -PI / 2, PI / 2)] };
  const word = (s, t, x, y, w, h, gap, c, sh) => { for (const [ox, oy, col] of [[1, 2, sh], [0, 0, c]]) { let X = x; for (const ch of t) { for (const st of S[ch].flatMap(k => typeof k === 'string' ? C[k] : [k])) for (let k = 0; k < 3; k++) line(s, X + ox + k + st[0] * w, y + oy + st[1] * h, X + ox + k + st[2] * w, y + oy + st[3] * h, col); X += w + gap; } } };

  function title(s, N) { const k = inks(N); const x = (s.w - 208) / 2 | 0, y = s.h > 200 ? 34 : 20; word(s, 'NIGHTJAR', x, y, 19, 42, 8, k.cream, N.wall); for (const [a, b] of [[0, 52], [156, 208]]) { line(s, x + a, y + 51, x + b, y + 51, k.cream); line(s, x + a, y + 54, x + b, y + 54, k.hot); } text(s, 'City at night', s.w / 2, y + 49, k.cream, .5); }
  const frame = (s, N) => { const k = inks(N); rect(s, 0, 0, 256, 192, k.bg); return k; };

  const MENU = [['fly', 'Fly'], ['score', 'Score'], ['tune', 'Tune the city'], ['link', 'Link flight']];
  function menu(s, N, sel) { const k = frame(s, N); if (!N.ink) { fan(s, 128, 192, 210, k.deep, k.bg); fan(s, 128, 192, 46, k.mid, k.deep); }
    MENU.forEach(([, t], i) => { const on = i === sel; panel(s, 44, 10 + i * 39, 168, 32, on ? k.sel : k.bg, on ? k.cream : k.dim, on ? k.hot : k.mid); text(s, t, 128, 23 + i * 39, on ? k.on : k.dim, .5); });
    text(s, 'Touch or press A', 128, 176, k.cream, .5); }

  function fly(s, N, g) { const k = frame(s, N); const { x, z, yaw, y: alt, speed, throttle, way, o, st } = g;
    panel(s, 56, 6, 144, 128, k.deep, k.cream, k.mid);
    const M = g.M, cx = 128, cy = 70, { AVE, ST, LOOP, zone } = DS, px = X => cx + (X - x) * M, py = Z => cy - (Z - z) * M, bx = Math.floor(x / AVE), bz = Math.floor(z / ST);
    const cut = (X0, Y0, X1, Y1, c) => { for (let Y = Math.max(11, Math.round(Y0)); Y < Math.min(130, Math.round(Y1)); Y++) for (let X = Math.max(61, Math.round(X0)); X < Math.min(196, Math.round(X1)); X++) put(s, X, Y, c); };
    for (let i = -6; i <= 6; i++) for (let j = -9; j <= 9; j++) { const q = zone(bx + i, bz + j), X = (bx + i) * AVE, Z = (bz + j) * ST; if (q === 'river' || q === 'park') cut(px(X), py(Z + ST), px(X + AVE), py(Z), q === 'river' ? N.sky : mix(k.deep, k.dim, .55)); else for (const l of DS.lots(bx + i, bz + j, o)) cut(px(l[0] - l[2]), py(l[1] + l[3]), px(l[0] + l[2]), py(l[1] - l[3]), l[4] > alt - 8 ? k.hot : mix(k.deep, k.dim, .22 + l[4] / 300)); }
    { const bZ = (Math.round((z / ST - DS.BRIDGE) / LOOP) * LOOP + DS.BRIDGE + .5) * ST; for (const [a, b] of DS.RIVER) cut(px(a * AVE), py(bZ) - 1, px(b * AVE), py(bZ) + 1, k.cream); }
    if (way) { const X = clamp(px(way[0]), 66, 190), Y = clamp(py(way[1]), 16, 125); for (const [a, b, c, d] of [[-5, 0, 0, -5], [0, -5, 5, 0], [5, 0, 0, 5], [0, 5, -5, 0]]) line(s, X + a, Y + b, X + c, Y + d, k.cream); }
    const R = (a, b) => [cx + a * Math.cos(yaw) + b * Math.sin(yaw), cy + a * Math.sin(yaw) - b * Math.cos(yaw)]; const A = R(0, 7), B = R(-5, -5), D = R(5, -5), E = R(0, -2); for (let t = 0; t <= 1; t += .1) { line(s, ...A, B[0] + (E[0] - B[0]) * t, B[1] + (E[1] - B[1]) * t, k.cream); line(s, ...A, D[0] + (E[0] - D[0]) * t, D[1] + (E[1] - D[1]) * t, k.cream); }
    if (g.jetAt) { const X = clamp(px(g.jetAt.x), 68, 188), Y = clamp(py(g.jetAt.z), 16, 125) | 0; for (let u = -7; u <= 7; u++) for (let v = -3; v <= 3; v++) { const a = Math.abs(u), on = v >= a * .3 - 2 && v <= 1.6 - (a % 3) * .8 - a * .06; if (on) put(s, X + u, Y + v, k.cream); } }
    if (g.hint) { panel(s, 56, 138, 144, 24, g.busy ? k.bg : k.sel, k.cream, g.busy ? k.mid : k.sel); text(s, (g.busy || g.hint[0] === 'J' ? '' : 'Y: ') + g.hint, 128, 147, g.busy ? k.cream : k.on, .5); }
    // altimeter: a skyscraper that fills
    const fill = clamp(alt / 220, 0, 1); for (let j = 0; j < 118; j++) { const w = j < 60 ? 14 : j < 88 ? 10 : j < 104 ? 6 : 1, on = j / 118 < fill; for (let i = -w; i <= w; i++) put(s, 28 + i, 134 - j, Math.abs(i) === w ? k.cream : on ? (i & 3 ? k.hot : k.mid) : k.deep); }
    rect(s, 13, 135, 31, 2, g.street ? k.cream : k.mid); text(s, g.street ? 'Street' : 'Alt', 28, 140, g.street ? k.cream : k.dim, .5); text(s, Math.round(alt), 28, 150, k.cream, .5);
    // throttle: drag with the stylus
    panel(s, 216, 14, 24, 120, k.deep, k.cream, k.mid); for (let i = 0; i < 9; i++) line(s, 222, 24 + i * 12, 233, 24 + i * 12, k.mid); const ty = 118 - throttle * 94 | 0; rect(s, 212, ty, 32, 9, k.cream); rect(s, 212, ty + 4, 32, 1, k.hot);
    text(s, 'Speed', 228, 140, k.dim, .5); text(s, Math.round(speed * 2.2), 228, 150, k.cream, .5);
    ribbon(s, k, g); }

  // the ribbon: a strip of felt under the stylus that bends the lead and opens the filter
  function ribbon(s, k, g) { const y = 166; panel(s, 6, y, 244, 22, k.deep, k.cream, k.mid); for (let i = 0; i < 25; i++) line(s, 12 + i * 9.6, y + 5, 12 + i * 9.6, y + (i % 6 ? 9 : 16), k.mid); const w = 116 * g.swell | 0; rect(s, 128 - w, y + 12, w * 2, 4, k.hot); const x = 128 + g.bend / 2 * 112 | 0; rect(s, x - 3, y + 3, 7, 16, k.cream); if (!g.touch) text(s, 'Ribbon', 14, y + 8, k.dim); }

  const LAYERS = ['Drone', 'Brass', 'Bass', 'Drum', 'Lead', 'Air'], SECT = ['Emergence', 'Accumulation', 'Sustain', 'Fragmentation', 'Dissolution', 'Silence', 'Renewal'];
  function score(s, N, g, v) { const k = frame(s, N); fan(s, 128, 104, 230, k.deep, k.bg); panel(s, 6, 6, 244, 40, k.bg, k.cream, k.mid);
    word3(s, v.chord || '- -', 18, 15, k.cream); text(s, SECT[v.section], 238, 14, k.hot, 1); text(s, v.on ? 'Playing' : 'Sound off', 238, 28, k.dim, 1);
    LAYERS.forEach((t, i) => { const x = 14 + i * 39, on = !g.mute[i], n = Math.round(clamp(Math.sqrt(v.level[i]) * 1.5, 0, 1) * 16); panel(s, x, 54, 34, 92, k.bg, on ? k.cream : k.mid, k.mid); for (let j = 0; j < 16; j++) rect(s, x + 7, 136 - j * 5, 20, 3, on && j < n ? j > 11 ? k.cream : k.hot : k.deep); text(s, t, x + 17, 151, on ? k.cream : k.mid, .5); });
    ribbon(s, k, g); }
  const word3 = (s, t, x, y, c) => { for (const ch of t.toUpperCase()) { const g = G[ch] || (ch === '#' ? [20, 127, 20, 127, 20] : null); if (g) g.forEach((b, i) => { for (let j = 0; j < 7; j++) if (b >> j & 1) rect(s, x + i * 3, y + j * 3, 3, 3, c); }); x += 18; } };

  // Playdate overlay: a small dial for the crank, height and speed
  function pd(s, g) { const { INK: a, PAPER: b } = DS, cx = 370, cy = 208; for (let y = -22; y <= 22; y++) for (let x = -22; x <= 22; x++) { const d = Math.hypot(x, y); if (d < 22) put(s, cx + x, cy + y, d > 20 ? b : d > 18 ? a : d > 16 && (Math.atan2(x, -y) + Math.PI * 2) % (Math.PI * 2) < g.swell * Math.PI * 2 ? b : a); } const t = g.crank; for (const o of [0, 1]) line(s, cx + o, cy, cx + o + Math.sin(t) * 13, cy - Math.cos(t) * 13, b);
    const l = g.tip || `Alt ${Math.round(g.y)}  Spd ${Math.round(g.speed * 2.2)}`; rect(s, 8, 222, width(l) + 8, 13, a); text(s, l, 12, 225, b); }

  const tip = (s, t, a, b) => { rect(s, 6, s.h - 17, width(t) + 8, 12, a); text(s, t, 10, s.h - 14, b); };
  const SL = [['height', 'Height', .5, 1.6], ['density', 'Density', .35, 1], ['fog', 'Fog', 0, 1], ['rain', 'Rain', 0, 1]];
  function tune(s, N, o, night) { const k = frame(s, N); text(s, 'Night', 10, 8, k.dim); text(s, N.name, 246, 8, k.cream, 1);
    [6, 0, 1, 2, 3, 4, 5].forEach((i, j) => { const n = DS.NIGHTS[i], x = 6 + j * 35; panel(s, x, 20, 33, 44, n.sky, i === night ? k.cream : k.mid, i === night ? k.hot : n.sky); for (let y = 0; y < 34; y++) for (let u = 0; u < 25; u++) { const d = Math.hypot(u - 13, y - 13), h = 20 + (DS.hash(u >> 2, i, 3) * 11 | 0); put(s, x + 4 + u, 25 + y, y > h ? n.wall : d < 6 ? n.moon : mix(n.sky, n.fog, Math.floor(y / 5) / 6)); } });
    SL.forEach(([id, t, a, b], i) => { const y = 82 + i * 27, v = (o[id] - a) / (b - a); text(s, t, 10, y, k.cream); for (let j = 0; j < 24; j++) { const h = 3 + j * .5 | 0; rect(s, 78 + j * 7, y + 9 - h, 5, h, j / 23 <= v ? k.hot : k.mid); } const X = 80 + v * 161 | 0; rect(s, X - 2, y - 6, 5, 18, k.cream); }); }

  const CREW = [['You', [150, 154, 176]], ['Pilot 2', [120, 190, 220]], ['Pilot 3', [240, 180, 70]], ['Open', null]];
  function link(s, N) { const k = frame(s, N); fan(s, 128, 96, 220, k.deep, k.bg);
    CREW.forEach(([t, c], i) => { const x = 10 + (i & 1) * 122, y = 10 + (i >> 1) * 62; panel(s, x, y, 114, 54, k.bg, c ? k.cream : k.mid, k.mid); const X = x + 25, Y = y + 27, d = c || k.mid; for (let j = -9; j <= 9; j++) { const w = j < -4 ? 0 : j < 4 ? 18 - (j < 0 ? j * j : j) : 0; for (let u = -w; u <= w; u++) if ((c || (u + j & 1)) && j < 7 - Math.abs(Math.sin(u * .5)) * 5) put(s, X + u, Y + j, d); } text(s, t, x + 50, y + 18, c ? k.cream : k.dim); text(s, c ? i ? 'Ready' : 'Host' : 'Waiting', x + 50, y + 30, c ? k.hot : k.mid); });
    panel(s, 10, 138, 114, 42, k.sel, k.cream, k.hot); text(s, 'Launch', 67, 156, k.on, .5); panel(s, 132, 138, 114, 42, k.bg, k.dim, k.mid); text(s, 'Flare', 189, 156, k.dim, .5); }
  return { title, menu, fly, tune, link, score, pd, tip, MENU, SL, CREW };
})();
