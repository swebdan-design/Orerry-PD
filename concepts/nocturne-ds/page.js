{
  const $ = id => document.getElementById(id), { NIGHTS, clamp, CELL } = DS, still = matchMedia('(prefers-reduced-motion: reduce)').matches;
  // each DS pixel becomes a sharp 4x4 block, which the browser then scales evenly to any size
  const buf = document.createElement('canvas');
  const show = (c, s) => { if (buf.width !== s.w || buf.height !== s.h) { buf.width = s.w; buf.height = s.h; } buf.getContext('2d').putImageData(new ImageData(s.px, s.w, s.h), 0, 0); if (c.width !== s.w * 4) { c.width = s.w * 4; c.height = s.h * 4; } const x = c.getContext('2d'); x.imageSmoothingEnabled = false; x.drawImage(buf, 0, 0, c.width, c.height); };
  const opts = () => ({ height: 1, density: .86, fog: .3, rain: .35 });
  const g = { mode: 'fly', sel: 0, night: 0, o: opts(), x: 23, z: 0, y: 92, yaw: .0, pitch: 0, roll: 0, speed: 40, throttle: .4, way: null, auto: true, t: 0, cam: 0, bump: 0 };
  const top = DS.screen(), bot = DS.screen(), keys = new Set();

  const camera = g => { const a = g.cam; return { x: g.x - Math.sin(a) * 27, y: g.y + 8.5, z: g.z - Math.cos(a) * 27, yaw: a, pitch: -.13 + g.pitch * .35, roll: g.roll * -.16, f: 165 }; };
  const scenic = (t, night) => { const a = Math.sin(t * .05) * .35; return { x: 40 + t * 1.5, y: 118, z: t * 3, yaw: a, pitch: -.07, f: 165 }; };
  function draw(g, T, B) {
    const N = NIGHTS[g.night]; let st;
    const me = { x: g.x, y: g.y, z: g.z, yaw: g.yaw, pitch: g.pitch, roll: g.roll, boost: g.boost };
    if (g.mode === 'fly') st = DS.world(T, camera(g), N, g.o, [me], g.t);
    else if (g.mode === 'link') { const at = (r, f, u, i) => ({ ...me, x: g.x + Math.cos(g.yaw) * r + Math.sin(g.yaw) * f, z: g.z - Math.sin(g.yaw) * r + Math.cos(g.yaw) * f, y: g.y + u + Math.sin(g.t * 1.3 + i) * .6, tint: UI.CREW[i][1] }); st = DS.world(T, camera(g), N, g.o, [me, at(-15, 14, 3, 1), at(16, 22, 5, 2)], g.t); }
    else { st = DS.world(T, scenic(g.t), N, g.o, [], g.t); if (g.mode === 'menu') UI.title(T, N); }
    g.st = st;
    if (g.mode === 'fly') UI.fly(B, N, g); else if (g.mode === 'menu') UI.menu(B, N, g.sel); else if (g.mode === 'tune') UI.tune(B, N, g.o, g.night); else UI.link(B, N);
    return st;
  }
  function step(dt) {
    g.t += dt; if (g.mode !== 'fly' && g.mode !== 'link') return;
    let tx = (keys.has('right') ? 1 : 0) - (keys.has('left') ? 1 : 0), ty = (keys.has('down') ? 1 : 0) - (keys.has('up') ? 1 : 0);
    if (tx || ty) { g.auto = false; g.way = null; }
    if (g.way) { const dx = g.way[0] - g.x, dz = g.way[1] - g.z; if (Math.hypot(dx, dz) < 22) g.way = null; else { let e = Math.atan2(dx, dz) - g.yaw; e = Math.atan2(Math.sin(e), Math.cos(e)); tx = clamp(e * 2, -1, 1); } }
    else if (g.auto) { tx = Math.cos(g.t * .4) * .28 - Math.sin(g.yaw) * .3; ty = clamp((88 + Math.sin(g.t * .4) * 14 - g.y) / 30, -.5, .5); }
    g.boost = keys.has('a') ? 1 : 0; const want = (18 + g.throttle * 55) * (g.boost ? 1.9 : keys.has('b') ? .45 : 1), k = 1 - Math.exp(-dt * 3);
    g.speed += (want - g.speed) * k; g.roll += (tx * -.75 - g.roll) * k; g.pitch += (ty * .5 - g.pitch) * k; g.yaw += tx * dt * .85;
    g.x += Math.sin(g.yaw) * g.speed * dt; g.z += Math.cos(g.yaw) * g.speed * dt; g.y = clamp(g.y + Math.sin(g.pitch) * g.speed * dt, 14, 215);
    g.cam += (g.yaw - g.cam) * (1 - Math.exp(-dt * 3.2));
    const cx = Math.floor(g.x / CELL), cz = Math.floor(g.z / CELL), b = DS.cell(cx, cz, g.o);
    if (b && Math.max(Math.abs(g.x - (cx + .5) * CELL), Math.abs(g.z - (cz + .5) * CELL)) < b.w + 5 && g.y < b.h + 5) g.y += Math.min(b.h + 5 - g.y, dt * 90);
  }
  const num = n => n.toLocaleString('en-US');
  function frame() { const st = draw(g, top, bot); show($('top'), top); show($('bot'), bot); $('pc').textContent = `${num(st.polys)} of 2,048`; $('vc').textContent = `${num(st.verts)} of 6,144`; $('pb').style.width = st.polys / 20.48 + '%'; $('vb').style.width = st.verts / 61.44 + '%'; }

  function press(k) {
    if (still) awake = true;
    if (k === 'start') g.mode = g.mode === 'menu' ? 'fly' : 'menu';
    else if (k === 'x') g.night = (g.night + 1) % NIGHTS.length;
    else if (k === 'y') g.o.rain = g.o.rain ? 0 : .5;
    else if (g.mode === 'menu') { if (k === 'up') g.sel = (g.sel + 2) % 3; if (k === 'down') g.sel = (g.sel + 1) % 3; if (k === 'a') g.mode = UI.MENU[g.sel][0]; if (k === 'b') g.mode = 'fly'; if (k !== 'up' && k !== 'down') return; }
    else if (g.mode !== 'fly' && k === 'b') g.mode = 'menu';
    else if (g.mode === 'link' && k === 'a') g.mode = 'fly';
    else if (g.mode === 'tune' && k === 'left') g.night = (g.night + 5) % 6; else if (g.mode === 'tune' && k === 'right') g.night = (g.night + 1) % 6;
    else keys.add(k);
  }
  const KEY = { ArrowUp: 'up', ArrowDown: 'down', ArrowLeft: 'left', ArrowRight: 'right', z: 'a', x: 'b', Enter: 'start', s: 'x', a: 'y' }, ds = $('ds');
  ds.addEventListener('keydown', e => { if (e.ctrlKey || e.metaKey || e.altKey) return; const btn = e.target.dataset.k; if (btn && (e.key === 'Enter' || e.key === ' ')) { e.preventDefault(); if (!e.repeat) press(btn); return; } const k = KEY[e.key] || KEY[e.key.toLowerCase()]; if (k) { e.preventDefault(); if (!e.repeat) press(k); } });
  addEventListener('keyup', e => { const k = KEY[e.key] || KEY[e.key.toLowerCase()] || e.target.dataset?.k; if (k) keys.delete(k); }); addEventListener('blur', () => keys.clear());
  ds.querySelectorAll('[data-k]').forEach(b => { b.onpointerdown = e => { b.setPointerCapture(e.pointerId); press(b.dataset.k); b.classList.add('on'); }; b.onpointerup = b.onpointercancel = () => { keys.delete(b.dataset.k); b.classList.remove('on'); }; });

  const stylus = (e, first) => {
    const r = $('bot').getBoundingClientRect(), x = (e.clientX - r.left) / r.width * 256, y = (e.clientY - r.top) / r.height * 192; if (still) awake = true;
    if (g.mode === 'fly') { if (x > 204 && y < 142) g.throttle = clamp((122 - y) / 94, 0, 1); else if (first && x > 58 && x < 198 && y > 8 && y < 148) g.way = [g.x + (x - 128) / 11 * CELL, g.z - (y - 78) / 11 * CELL]; }
    else if (g.mode === 'menu') { if (first && y > 18 && y < 156) { g.sel = clamp((y - 20) / 46 | 0, 0, 2); g.mode = UI.MENU[g.sel][0]; } }
    else if (g.mode === 'tune') { if (y < 68) { if (first) g.night = clamp((x - 6) / 41 | 0, 0, 5); } else { const [id, , a, b] = UI.SL[clamp((y - 72) / 27 | 0, 0, 3)]; g.o[id] = a + clamp((x - 80) / 161, 0, 1) * (b - a); } }
    else if (first && y > 134 && x < 128) g.mode = 'fly';
  };
  $('bot').onpointerdown = e => { $('bot').setPointerCapture(e.pointerId); stylus(e, true); }; $('bot').onpointermove = e => { if (e.buttons) stylus(e, false); };

  // ---- fixed text and still pictures
  document.querySelectorAll('.sp').forEach(e => e.innerHTML = '<i></i>'.repeat(12));
  const pose = { x: 23, z: 60, y: 84, yaw: .16, cam: .1, pitch: .08, roll: -.3, speed: 64, throttle: .65, boost: 1, way: [190, 260], t: 3, sel: 0 };
  const BOARDS = [['menu', 0, 'Title', 'The logo sits over the live city. Three large lacquer buttons, sized for a thumb.'], ['fly', 0, 'Fly', 'Chase view above. Below: map, altitude tower and a throttle you drag.'], ['tune', 3, 'Tune the city', 'The generator controls. Height, density, fog and rain change the view as you slide.'], ['link', 1, 'Link flight', 'Up to four players share one city by local wireless. Flares show where you are.']];
  $('boards').innerHTML = BOARDS.map(b => `<figure><canvas class="fit" width="256" height="192"></canvas><canvas class="fit" width="256" height="192"></canvas><figcaption><h3>${b[2]}</h3>${b[3]}</figcaption></figure>`).join('');
  BOARDS.forEach((b, i) => { const c = $('boards').children[i].querySelectorAll('canvas'), T = DS.screen(), B = DS.screen(); draw({ ...pose, mode: b[0], night: b[1], o: opts() }, T, B); show(c[0], T); show(c[1], B); });
  const names = ['Heron', ...Object.keys(DS.PARTS)];
  $('kit').innerHTML = names.map(n => `<figure><canvas class="fit" width="128" height="160"></canvas><figcaption><h3>${n === 'Heron' ? 'The Heron' : n}</h3><span></span></figcaption></figure>`).join('');
  names.forEach((n, i) => { const f = $('kit').children[i], s = DS.screen(128, 160), r = DS.part(s, n, NIGHTS[0], .62); show(f.querySelector('canvas'), s); f.querySelector('span').textContent = `${r.polys} polygons`; });
  $('nights').innerHTML = NIGHTS.map((n, i) => `<figure><button data-n="${i}" aria-label="Load ${n.name} on the console" style="all:unset;cursor:pointer;display:block"><canvas class="fit" width="256" height="144"></canvas></button><figcaption><h3>${n.name}</h3></figcaption></figure>`).join('');
  NIGHTS.forEach((n, i) => { const s = DS.screen(256, 144); DS.world(s, { x: 40 + i * 150, y: 112, z: i * 90, yaw: (i % 3 - 1) * .16, pitch: -.1, f: 150 }, n, { ...opts(), rain: 0 }, [], 0); show($('nights').children[i].querySelector('canvas'), s); });
  $('nights').onclick = e => { const b = e.target.closest('[data-n]'); if (b) { g.night = +b.dataset.n; frame(); $('ds').scrollIntoView({ block: 'center', behavior: still ? 'auto' : 'smooth' }); } };
  $('fit').innerHTML = [['Vertices', 'about 3,700 of 6,144', 60, 'The highest seen in a short test flight at default settings. Denser cities use more, so far blocks are dropped before the limit.'], ['Texture memory', 'about 0.5 KB of 512 KB', 1, 'One 32×32 wall texture in 16 colours, shared by every building. Plenty is left for signs and lettering.'], ['Music and sound', 'about 2.6 MB of an 8 MB target', 33, 'Four minutes of mono ADPCM at 22 kHz, streamed from the cartridge.'], ['Wireless', 'about 1.3 KB a second', 1, 'Four pilots sending a 16-byte position 20 times a second.']].map(([a, b, w, c]) => `<div class="row"><b>${a}</b><span>${b}</span><div class="bar"><b style="width:${w}%"></b></div><small>${c}</small></div>`).join('');
  $('chg').innerHTML = [['Film grain and bloom', 'Dithered sky and a stepped moon halo', 'Rings and rays suit art deco better than blur does.'], ['Volumetric mist', 'One hardware fog table', 'Distant towers still sink into the sky colour, and it hides where drawing stops.'], ['Smooth sky gradient', 'Palette colour changed on each scanline', 'Banding becomes a style, like a printed travel poster.'], ['Rain on the lens', 'Sprite streaks over the 3D view', 'It reads as weather without a second drawing pass.'], ['Side panel of sliders', 'A whole touch screen', 'Nothing covers the view, which was the web version’s weak spot on phones.'], ['Online rooms for six', 'Local wireless for four', 'It needs no server.']].map(r => `<tr>${r.map(c => `<td>${c}</td>`).join('')}</tr>`).join('');

  let last = 0, awake = !still, seen = true; const io = new IntersectionObserver(e => seen = e[0].isIntersecting); io.observe(ds);
  for (let i = 0; i < 60; i++) step(1 / 30); frame();
  const loop = n => { requestAnimationFrame(loop); if (!awake || !seen || n - last < 30) return; const dt = Math.min(.05, (n - last) / 1000); last = n; step(dt); frame(); }; requestAnimationFrame(loop);
}
