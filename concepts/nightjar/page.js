{
  const $ = id => document.getElementById(id), { NIGHTS, clamp, AVE, ST, LOOP, mod } = DS, still = matchMedia('(prefers-reduced-motion: reduce)').matches;
  // each DS pixel becomes a sharp 4x4 block, which the browser then scales evenly to any size
  const buf = document.createElement('canvas');
  const show = (c, s) => { if (buf.width !== s.w || buf.height !== s.h) { buf.width = s.w; buf.height = s.h; } buf.getContext('2d').putImageData(new ImageData(s.px, s.w, s.h), 0, 0); if (c.width !== s.w * 4) { c.width = s.w * 4; c.height = s.h * 4; } const x = c.getContext('2d'); x.imageSmoothingEnabled = false; x.drawImage(buf, 0, 0, c.width, c.height); };
  const opts = () => ({ height: 1, density: .92, fog: .25, rain: .35 });
  const g = { mode: 'fly', sel: 0, night: 6, o: opts(), x: 0, z: 560, y: 100, yaw: 0, pitch: 0, roll: 0, speed: 40, throttle: .4, way: null, auto: true, t: 0, cam: 0, bend: 0, swell: 0, crank: 0, touch: false, street: false, altT: 100, idle: 0, cd: 27, M: .2, mute: Sound.mute, p: null, mix: 0, jet: { state: 'fly', x: 0, y: 0, z: 0, yaw: 0, roll: 0, pitch: 0 } };
  const top = DS.screen(), bot = DS.screen(), pds = DS.screen(400, 240); pds.mono = true; const keys = new Set();

  const lowness = y => clamp((55 - y) / 40, 0, 1);
  const inside = (x, y, z, r) => { const cx = Math.floor(x / AVE), cz = Math.floor(z / ST); for (let j = -1; j < 2; j++) for (const b of DS.lots(cx, cz + j, g.o)) if (y < b[4] + r && Math.abs(x - b[0]) < b[2] + r && Math.abs(z - b[1]) < b[3] + r) return b; return null; };
  // chase camera: drops and levels out near the street, and moves in when a wall is behind it
  const camera = (g, f = 165) => { const a = g.cam, l = lowness(g.y), up = 10 - l * 4.6; let d = 27 - l * 3; while (d > 7 && inside(g.x - Math.sin(a) * d, g.y + up, g.z - Math.cos(a) * d, 1.5)) d -= 2; g.cd += (d - g.cd) * (d < g.cd ? .6 : .08); return { x: g.x - Math.sin(a) * g.cd, y: Math.max(3, g.y + up), z: g.z - Math.cos(a) * g.cd, yaw: a, pitch: -.18 + l * .15 + g.pitch * .35, roll: g.roll * -.16, f }; };
  // the view slides between the jet and the pilot when he gets in or out
  const view = (g, f = 165) => { const a = camera(g, f); if (!g.p && g.mix < .01) return a; if (g.p) g.eye = Pilot.camera(g, f); const b = g.eye; if (!b) return a; const m = g.mix * g.mix * (3 - 2 * g.mix), l = k => a[k] + (b[k] - a[k]) * m; return { x: l('x'), y: l('y'), z: l('z'), yaw: a.yaw + Pilot.wrap(b.yaw - a.yaw) * m, pitch: l('pitch'), roll: l('roll'), f }; };
  const extras = g => ({ actor: g.p && g.mode === 'fly' ? (P, s, cam, N) => Pilot.stamp(P, s, cam, N, g.p) : null, clear: g.jet && g.jet.state !== 'fly' ? g.jet.to : null });
  const cockpit = g => !g.jet ? g : { ...g, ...(g.p ? { x: g.p.x, y: Math.max(0, g.p.y), z: g.p.z, yaw: g.p.yaw, speed: Math.hypot(g.p.vx, g.p.vz) / 2.2, M: .42, way: null, jetAt: g.jet } : {}), hint: Pilot.hint(g), tip: Pilot.tip(g), busy: g.jet.state === 'coming' };
  const scenic = (t, f = 165) => ({ x: 40 + Math.sin(t * .1) * 14, y: 128, z: 540 + t * 4, yaw: Math.sin(t * .05) * .2, pitch: -.1, f });
  const fleet = g => { const me = { x: g.x, y: g.y, z: g.z, yaw: g.yaw, pitch: g.pitch, roll: g.roll, boost: g.boost || 0, off: g.jet?.state === 'parked', gear: g.jet?.state !== 'fly' && g.jet?.gear }; if (g.mode !== 'link') return g.mode === 'fly' ? [me] : [];
    const at = (r, f, u, i) => ({ ...me, x: g.x + Math.cos(g.yaw) * r + Math.sin(g.yaw) * f, z: g.z - Math.sin(g.yaw) * r + Math.cos(g.yaw) * f, y: g.y + u + Math.sin(g.t * 1.3 + i) * .6, tint: UI.CREW[i][1] }); return [me, at(-17, 16, 4, 1), at(18, 24, 6, 2)]; };
  // Ink: the DS wearing the Playdate's art. Same scene and dot patterns, brighter paper because the DS is backlit
  const INK = [26, 23, 22], PAPER = [226, 220, 205], INKUI = { ...NIGHTS[6], ink: true, sky: [60, 60, 60] };
  const black = f => f.map(c => ({ ...c, tint: null }));
  const plate = (S, x0, x1, y0, y1, a, b) => { for (let y = y0; y < y1; y++) for (let x = x0; x < x1; x++) DS.put(S, x, y, a); UI.title(S, { ...NIGHTS[6], ink: false, wall: a, moon: b, glow: b, fog: b }); };
  const crisp = (S, a, b) => { for (let i = 0; i < S.px.length; i += 4) { const c = S.px[i] > 112 ? b : a; S.px[i] = c[0]; S.px[i + 1] = c[1]; S.px[i + 2] = c[2]; } };
  function draw(g, T, B, v = Sound.view()) {
    const ink = g.night === 6, N = NIGHTS[g.night], U = ink ? INKUI : N, o = { ...g.o, swell: g.swell, ...extras(g) }, moving = g.mode === 'fly' || g.mode === 'link'; T.mono = ink;
    const st = DS.world(T, moving ? view(g) : scenic(g.t), N, o, ink ? black(fleet(g)) : fleet(g), g.t); g.st = st;
    if (ink) DS.onebit(T, INK, PAPER); if (g.p && g.mode === 'fly') UI.tip(T, Pilot.tip(g), ink ? INK : N.wall, ink ? PAPER : N.moon);
    if (g.mode === 'menu') { if (ink) { plate(T, 11, 245, 12, 82, INK, PAPER); crisp(T, INK, PAPER); } else UI.title(T, N); }
    if (g.mode === 'fly') UI.fly(B, U, cockpit(g)); else if (g.mode === 'menu') UI.menu(B, U, g.sel); else if (g.mode === 'score') UI.score(B, U, g, v); else if (g.mode === 'tune') UI.tune(B, U, g.o, g.night); else UI.link(B, U);
    if (ink) DS.onebit(B, INK, PAPER);
    return st;
  }
  function drawPd(g, S) { S.mono = true; const N = NIGHTS[6], moving = g.mode === 'fly' || g.mode === 'link'; DS.world(S, moving ? view(g, 206) : scenic(g.t, 206), N, { ...g.o, swell: g.swell, ...extras(g) }, black(fleet(g)), g.t); DS.onebit(S); if (g.mode === 'menu') plate(S, 84, 318, 26, 96, DS.INK, DS.PAPER); UI.pd(S, cockpit(g)); crisp(S, DS.INK, DS.PAPER); }
  const { wrap } = Pilot;
  function step(dt) {
    g.t += dt; if (keys.has('wind')) { g.crank += dt * 5; g.swell = Math.min(1, g.swell + dt * .7); } if (keys.has('unwind')) { g.crank -= dt * 5; g.swell = Math.max(0, g.swell - dt * .7); } if (!g.touch) { g.bend *= Math.exp(-dt * 7); g.swell = Math.max(0, g.swell - dt * .09); }
    music(); g.mix = clamp(g.mix + (g.p ? dt : -dt) * 1.3, 0, 1); if (g.mode === 'link' && g.jet.state !== 'fly') { g.p = null; g.jet.state = 'fly'; g.altT = Math.max(60, g.y); g.street = false; } if (g.mode !== 'fly' && g.mode !== 'link') return;
    let tx = (keys.has('right') ? 1 : 0) - (keys.has('left') ? 1 : 0), ty = (keys.has('down') ? 1 : 0) - (keys.has('up') ? 1 : 0);
    if (g.jet.state !== 'fly') {
      const j = g.jet; Pilot.jetStep(g, dt); g.x = j.x; g.y = j.y; g.z = j.z; g.yaw = j.yaw; g.roll = j.roll; g.pitch = j.pitch; g.boost = j.boost || 0; g.speed = 0; if (!g.p || g.mix > .99) g.cam += wrap(g.yaw - g.cam) * Math.min(1, dt * 2.5);
      if (!g.p && j.state === 'parked') Pilot.out(g); if (g.p) Pilot.step(g, dt, tx, -ty, keys.has('b')); return;
    }
    if (tx || ty) { g.auto = false; g.way = null; } if (ty) g.altT = null;
    const low = lowness(g.y), man = tx;
    if (g.auto) { g.idle += dt; if (g.idle > (g.street ? 24 : 12)) street(!g.street); }          // the attract flight visits the street too
    if (g.way) { const dx = g.way[0] - g.x, dz = g.way[1] - g.z; if (Math.hypot(dx, dz) < 22) g.way = null; else { let e = Math.atan2(dx, dz) - g.yaw; e = Math.atan2(Math.sin(e), Math.cos(e)); tx = clamp(e * 2, -1, 1); } }
    else if (!tx && (g.street || low > .5)) {      // street assist: settle down the middle of the nearest avenue or cross street
      const card = Math.round(g.yaw / (Math.PI / 2)) * Math.PI / 2, ns = Math.abs(Math.cos(card)) > .5, off = ns ? Math.round(g.x / AVE) * AVE - g.x : Math.round(g.z / ST) * ST - g.z, aim = card + clamp(off * (ns ? Math.cos(card) : -Math.sin(card)) * .03, -.6, .6); tx = clamp(wrap(aim - g.yaw) * 2.4, -1, 1);
    }
    else if (g.auto) { tx = clamp(Math.sin(g.t * .3) * .16 - Math.sin(g.yaw) * 1.1, -1, 1); }
    if (!ty && g.altT !== null) ty = clamp((g.altT + (g.auto && !g.street ? Math.sin(g.t * .3) * 14 : 0) - g.y) / 22, -1.5, 1);
    g.boost = keys.has('a') ? 1 : 0; const want = (18 + g.throttle * 55) * (g.boost ? 1.9 : keys.has('b') ? .4 : 1) * (1 - low * .3), k = 1 - Math.exp(-dt * 3);
    g.speed += (want - g.speed) * k; g.roll += (tx * -.75 - g.roll) * k; g.pitch += (ty * .5 - g.pitch) * k; g.yaw += tx * dt * (.85 + low * .55);
    g.x += Math.sin(g.yaw) * g.speed * dt; g.z += Math.cos(g.yaw) * g.speed * dt; g.y = clamp(g.y + Math.sin(g.pitch) * g.speed * dt, 6, 215);
    if (g.y > 48 && g.altT !== 8) g.street = false; else if (g.y < 24 && g.altT === null && !ty) { g.street = true; g.altT = Math.max(8, g.y); }
    g.M += (.2 + lowness(g.y) * .16 - g.M) * .06;
    g.cam += (g.yaw - g.cam) * (1 - Math.exp(-dt * 3.2));
    // roofs lift you; walls push you back out and turn you along them
    const cx = Math.floor(g.x / AVE), cz = Math.floor(g.z / ST), R = 5;
    for (let j = -1; j < 2; j++) for (const b of DS.lots(cx, cz + j, g.o)) {
      const px = b[2] + R - Math.abs(g.x - b[0]), pz = b[3] + R - Math.abs(g.z - b[1]), py = b[4] + 5 - g.y; if (px <= 0 || pz <= 0 || py <= 0) continue;
      if (py < 10 && py < Math.min(px, pz) + 6) { g.y += Math.min(py, dt * 95); continue; }
      if (px < pz) g.x += Math.sign(g.x - b[0]) * Math.min(px, dt * 120); else g.z += Math.sign(g.z - b[1]) * Math.min(pz, dt * 120);
      const card = px < pz ? (Math.cos(g.yaw) >= 0 ? 0 : Math.PI) : (Math.sin(g.yaw) >= 0 ? Math.PI / 2 : -Math.PI / 2); g.yaw += wrap(card - g.yaw) * Math.min(1, dt * (man ? 2 : 4)); g.speed *= 1 - dt * .8;
    }
  }
  function street(on) { g.street = on; g.altT = on ? 8 : 100; g.idle = 0; }
  // where you are and how you fly becomes the engine's world input
  const DIST = { midtown: 0, downtown: 1, village: 2, uptown: 2, borough: 2, park: 3, river: 3 };
  function music() { if (!Sound.on) return; const p = g.p, X = g; { const g = p ? { ...X, x: p.x, y: Math.max(0, p.y), z: p.z, speed: Math.hypot(p.vx, p.vz) * 1.6, swell: p.state === 'glide' ? Math.max(.55, X.swell) : X.swell } : X; const q = DS.zone(Math.floor(g.x / AVE), Math.floor(g.z / ST)), z = mod(g.z / ST, LOOP), near = (x, zz) => clamp(1 - Math.hypot(g.x - x, (z - zz) * ST) / 260, 0, 1), choir = near(-AVE / 2, 18.5), sub = q === 'river' ? near(g.x, DS.BRIDGE + .5) : 0, moving = g.mode === 'fly' || g.mode === 'link';
    Sound.world(DIST[q], moving ? clamp(g.y / 200, 0, 1) : .6, moving ? clamp(g.speed / 110, 0, 1) : .2, g.o.rain, g.o.fog, moving ? .15 + lowness(g.y) * .8 : .2, .3 + lowness(g.y) * .6, sub > choir ? 3 : choir > 0 ? 0 : -1, Math.max(sub, choir)); Sound.play(g.bend, Math.max(g.swell, g.boost ? .5 : 0)); } }
  const num = n => n.toLocaleString('en-US');
  function frame() { const act = 'Menu: ' + Pilot.hint(g).toLowerCase(); if ($('act').textContent !== act) $('act').textContent = act; $('try').textContent = g.p ? 'Back to the jet' : 'Get out and run'; const lk = g.night === 6 ? 'Show in colour' : 'Show in ink'; if ($('look').textContent !== lk) $('look').textContent = lk; if (seenPd) { drawPd(g, pds); show($('pd'), pds); } if (!seen) return; const st = draw(g, top, bot); show($('top'), top); show($('bot'), bot); $('pc').textContent = `${num(st.polys)} of 2,048`; $('vc').textContent = `${num(st.verts)} of 6,144`; $('pb').style.width = st.polys / 20.48 + '%'; $('vb').style.width = st.verts / 61.44 + '%'; }

  function press(k) {
    if (still) awake = true;
    if (k === 'start') g.mode = g.mode === 'menu' ? 'fly' : 'menu';
    else if (k === 'x') g.night = (g.night + 1) % 7;
    else if (k === 'y') { if (g.mode === 'fly' || g.mode === 'menu') { g.mode = 'fly'; Pilot.button(g); } }
    else if (g.p && g.mode === 'fly' && k === 'a') { Pilot.jump(g); keys.add('a'); }
    else if (g.p && g.mode === 'fly' && k === 'b') { Pilot.fold(g.p); keys.add('b'); }
    else if (k === 'drop' && g.jet.state !== 'fly') return;
    else if (k === 'drop') { g.mode = 'fly'; g.auto = false; street(!g.street); }
    else if (g.mode === 'menu') { if (k === 'up') g.sel = (g.sel + 3) % 4; if (k === 'down') g.sel = (g.sel + 1) % 4; if (k === 'a') g.mode = UI.MENU[g.sel][0]; if (k === 'b') g.mode = 'fly'; if (k !== 'up' && k !== 'down') return; }
    else if (g.mode !== 'fly' && k === 'b') g.mode = 'menu';
    else if (g.mode === 'link' && k === 'a') g.mode = 'fly';
    else if (g.mode === 'tune' && k === 'left') g.night = (g.night + 6) % 7; else if (g.mode === 'tune' && k === 'right') g.night = (g.night + 1) % 7;
    else keys.add(k);
  }
  const KEY = { ArrowUp: 'up', ArrowDown: 'down', ArrowLeft: 'left', ArrowRight: 'right', z: 'a', x: 'b', Enter: 'start', s: 'x', a: 'y', e: 'y', ' ': 'a', c: 'drop', '.': 'wind', ',': 'unwind' }, ds = $('ds'), pdh = $('pdh');
  for (const d of [ds, pdh]) d.addEventListener('keydown', e => { if (e.ctrlKey || e.metaKey || e.altKey) return; const btn = e.target.dataset.k; if (btn && (e.key === 'Enter' || e.key === ' ')) { e.preventDefault(); if (!e.repeat) press(btn); return; } const k = KEY[e.key] || KEY[e.key.toLowerCase()]; if (k) { e.preventDefault(); if (!e.repeat) press(k); } });
  addEventListener('keyup', e => { const k = KEY[e.key] || KEY[e.key.toLowerCase()] || e.target.dataset?.k; if (k) keys.delete(k); }); addEventListener('blur', () => keys.clear());
  document.querySelectorAll('[data-k]').forEach(b => { b.onpointerdown = e => { b.setPointerCapture(e.pointerId); press(b.dataset.k); b.classList.add('on'); }; b.onpointerup = b.onpointercancel = () => { keys.delete(b.dataset.k); b.classList.remove('on'); }; });

  const stylus = (e, first) => {
    const r = $('bot').getBoundingClientRect(), x = (e.clientX - r.left) / r.width * 256, y = (e.clientY - r.top) / r.height * 192; if (still) awake = true;
    if ((g.mode === 'fly' || g.mode === 'score') && (first ? y > 160 : g.touch)) { g.touch = true; g.bend = clamp((x - 128) / 112, -1, 1) * 2; g.swell = Math.min(1, g.swell + .06); }
    else if (g.mode === 'fly') { if (y > 136 && y < 164 && x > 56 && x < 200) { if (first) press('y'); } else if (g.jet.state !== 'fly') return; else if (x < 54 && y < 150) { g.auto = false; const h = (134 - y) / 118 * 220; if (h < 26) street(true); else { g.street = false; g.altT = Math.min(210, h); } } else if (x > 204 && y < 142) g.throttle = clamp((122 - y) / 94, 0, 1); else if (first && x > 58 && x < 198 && y > 8 && y < 132) g.way = [g.x + (x - 128) / g.M, g.z - (y - 70) / g.M]; }
    else if (g.mode === 'score') { if (first && y > 50) { const i = clamp((x - 11) / 39 | 0, 0, 5); Sound.toggle(i); } }
    else if (g.mode === 'menu') { if (first && y > 8 && y < 164) { g.sel = clamp((y - 8) / 39 | 0, 0, 3); g.mode = UI.MENU[g.sel][0]; } }
    else if (g.mode === 'tune') { if (y < 68) { if (first) g.night = [6, 0, 1, 2, 3, 4, 5][clamp((x - 6) / 35 | 0, 0, 6)]; } else { const [id, , a, b] = UI.SL[clamp((y - 72) / 27 | 0, 0, 3)]; g.o[id] = a + clamp((x - 80) / 161, 0, 1) * (b - a); } }
    else if (first && y > 134 && x < 128) g.mode = 'fly';
  };
  $('bot').onpointerdown = e => { $('bot').setPointerCapture(e.pointerId); stylus(e, true); }; $('bot').onpointermove = e => { if (e.buttons) stylus(e, false); }; $('bot').onpointerup = $('bot').onpointercancel = () => g.touch = false;

  // crank: drag round, or , and . keys
  const crank = $('crank'); let ca = null; const angle = e => { const r = crank.getBoundingClientRect(); return Math.atan2(e.clientX - r.left - r.width / 2, r.top + r.height / 2 - e.clientY); };
  crank.onpointerdown = e => { crank.setPointerCapture(e.pointerId); ca = angle(e); if (still) awake = true; };
  crank.onpointermove = e => { if (ca === null) return; const a = angle(e), d = Math.atan2(Math.sin(a - ca), Math.cos(a - ca)); ca = a; g.crank += d; g.swell = clamp(g.swell + d * .11, 0, 1); };
  crank.onpointerup = crank.onpointercancel = () => ca = null;

  const snd = [...document.querySelectorAll('.snd[aria-pressed]')]; snd.forEach(b => b.onclick = async () => { const on = !Sound.on; snd.forEach(n => { n.textContent = on ? 'Turn music off' : 'Turn music on'; n.setAttribute('aria-pressed', on); }); try { await Sound.set(on); music(); } catch (e) { snd.forEach(n => n.textContent = 'Music unavailable here'); console.warn(e); } });
  $('look').onclick = () => { g.night = g.night === 6 ? 0 : 6; if (still) awake = true; frame(); };
  // jump straight to a rooftop pad with the jet parked beside him
  const rooftop = (g, x = 0, z = 1000) => { let best = null; for (let i = -3; i < 3; i++) for (let j = 0; j < 14; j++) for (const [X, Z, w, , h, k] of DS.lots(Math.floor(x / AVE) + i, Math.floor(z / ST) + j, g.o)) if (k === 2 && (!best || Math.abs(h - 95) < Math.abs(best.y - 95))) best = { x: X - w * .25, y: h, z: Z, yaw: 0, pad: true }; Object.assign(g.jet, { state: 'parked', to: best, ...best, y: best.y + Pilot.GEAR, roll: 0, pitch: 0, boost: 0, gear: true }); Object.assign(g, { x: best.x, y: g.jet.y, z: best.z, yaw: 0, cam: 0, roll: 0, pitch: 0, mode: 'fly', auto: false, way: null }); Pilot.out(g); g.p.vy = 0; g.p.y = best.y; g.p.state = 'ground'; g.mix = 1; return best; };
  $('try').onclick = () => { if (g.p) { g.p = null; g.jet.state = 'fly'; g.street = false; g.altT = 120; g.y = Math.max(g.y, 120); g.speed = 40; } else if (!rooftop(g)) return; if (still) awake = true; frame(); $('ds').scrollIntoView({ block: 'center', behavior: still ? 'auto' : 'smooth' }); $('ds').focus({ preventScroll: true }); };
  $('seed').onclick = () => Sound.seed(Math.random() * 1e6 | 0);

  // ---- fixed text and still pictures
  document.querySelectorAll('.sp').forEach(e => e.innerHTML = '<i></i>'.repeat(12));
  const pose = { cd: 27, M: .2, x: 0, z: 620, y: 104, yaw: .1, cam: .04, pitch: .06, roll: -.32, speed: 64, throttle: .65, boost: 1, way: [-150, 900], t: 3, sel: 0, bend: 0, swell: .45, crank: 1, mute: [0, 0, 0, 0, 0, 0] };
  const BOARDS = [['menu', 0, 'Title', 'The wordmark sits over the live city.'], ['fly', 0, 'Fly', 'Chase view above. Map, altitude tower, throttle and ribbon below.'], ['score', 2, 'Score', 'The current chord and six layers. Tap a layer to mute it.'], ['tune', 3, 'Tune the city', 'Height, density, fog and rain, changed live.'], ['link', 1, 'Link flight', 'Four pilots over one city, by local wireless.']];
  $('boards').innerHTML = BOARDS.map(b => `<figure><canvas></canvas><canvas></canvas><figcaption><h3>${b[2]}</h3>${b[3]}</figcaption></figure>`).join('');
  BOARDS.forEach((b, i) => { const c = $('boards').children[i].querySelectorAll('canvas'), T = DS.screen(), B = DS.screen(); draw({ ...pose, mode: b[0], night: 6, o: opts() }, T, B, { on: true, chord: 'Dm9', section: 2, level: [.1, .32, .16, .08, .4, .03] }); show(c[0], T); show(c[1], B); });
  const names = ['Nightjar', ...Object.keys(DS.PARTS)], NOTE = { 'Empire tower': 'Midtown landmark, brings in a choir', 'Chrome crown': 'Midtown landmark, lit tiers', 'Wedge': 'Where Broadway cuts the grid' };
  $('kit').innerHTML = names.map(n => `<figure><canvas></canvas><figcaption><h3>${n === 'Nightjar' ? 'The Nightjar' : n}</h3><span></span></figcaption></figure>`).join('');
  names.forEach((n, i) => { const f = $('kit').children[i], s = DS.screen(128, 144), r = DS.part(s, n, NIGHTS[6], .62); DS.onebit(s, INK, PAPER); show(f.querySelector('canvas'), s); f.querySelector('span').textContent = `${r.polys} polygons${NOTE[n] ? '. ' + NOTE[n] : ''}`; });
  const low = { mode: 'fly', y: 9, pitch: 0, boost: 0, cd: 24, street: true, M: .36, way: null, swell: .4 };
  const PDB = [[{ mode: 'menu', t: 9 }, 'Title card'], [{ ...low, x: 0, z: 1010, yaw: 0, cam: 0, roll: -.12 }, 'Street level in midtown'], [{ x: 0, z: 1470, y: 96, yaw: 0, cam: 0, roll: -.15, mode: 'fly', swell: .8 }, 'Approaching the park, crank wound up']];
  const DOWN = [[{ ...low, x: 0, z: 860, yaw: 0, cam: 0, roll: .1, t: 5 }, 0, 'Up the avenue', 'Cabs, crossings and corner lamps, with the moon at the end of the canyon.'], [{ ...low, x: 200, z: 1160, y: 13, yaw: .1, cam: .05, roll: -.4, t: 11, o: { ...opts(), rain: .9 } }, 1, 'Neon in the rain', 'Hotels, diners and bars hang lettered signs. Rain brings out umbrellas.'], [{ ...low, x: -300, z: 440, y: 8, yaw: 0, cam: 0, roll: 0, t: 21 }, 3, 'Through the village', 'Low walk-ups, water towers overhead and steam from the manholes.']];
  $('down').innerHTML = DOWN.map(b => `<figure><canvas></canvas><figcaption><h3>${b[2]}</h3>${b[3]}</figcaption></figure>`).join('');
  DOWN.forEach((b, i) => { const s = DS.screen(), p = { ...pose, o: opts(), ...b[0] }; s.mono = true; DS.world(s, camera(p), NIGHTS[6], { ...p.o, swell: .4 }, fleet(p), p.t); DS.onebit(s, INK, PAPER); show($('down').children[i].querySelector('canvas'), s); });
  const BG = i => { const y = i / 384 | 0; return y === 79 || y > 79 && (i + y & 3) === 0 && y & 1 ? PAPER : y > 79 ? INK : (i % 384 & 3) === 1 && (y & 3) === 1 ? [90, 86, 80] : INK; };
  // ---- the Pilot: sprite sheet and staged stills
  const sheet = DS.screen(384, 96); for (let i = 0; i < 384 * 96; i++) { const v = BG(i); sheet.px[i * 4] = v[0]; sheet.px[i * 4 + 1] = v[1]; sheet.px[i * 4 + 2] = v[2]; }
  [['idle', 4, 0], ['run', 2, .02], ['run', 2, .27], ['run', 2, .52], ['run', 1, .77], ['jump', 2, 0], ['fall', 3, 0], ['land', 2, 0], ['call', 5, 0], ['glide', 0, 0]].forEach(([p, d, ph], i) => { const S = Pilot.sprite(i === 9 ? 12 : 20, d / 8 * Math.PI * 2, p, ph, 0, p === 'glide' ? .8 : .1), ox = (i === 9 ? 343 : 20 + i * 33) - S.R, oy = (i === 9 ? 52 : 78) - (i === 9 ? S.R : S.foot) | 0; for (let y = 0; y < S.W; y++) for (let x = 0; x < S.W; x++) { const v = S.px[y * S.W + x]; if (v) DS.put(sheet, ox + x, oy + y, v < 3 ? INK : PAPER); } });
  show($('sheet'), sheet);
  const stage = (pad, fn) => { const s = { ...g, o: opts(), jet: { ...g.jet }, p: null, mode: 'fly', t: 7, swell: .4 }; const top = rooftop(s, pad[0], pad[1]); fn(s, top); Object.assign(s, { x: s.jet.x, y: s.jet.y, z: s.jet.z, yaw: s.jet.yaw, roll: s.jet.roll }); for (let i = 0; i < 40; i++) Pilot.camera(s, 165); return s; };
  const FOOT = [[stage([0, 1000], (s, b) => { Object.assign(s.p, { x: b.x + 3, z: b.z - 10.5, y: b.y, pose: 'idle', yaw: .5, cam: .25 }); }), 'Step out', 'Land on a marked rooftop pad or a quiet cross street. He hops down and the jet waits.'],
    [stage([0, 1000], (s, b) => { Object.assign(s.p, { x: 0, z: b.z - 60, y: 62, pose: 'glide', state: 'glide', yaw: .1, cam: 0, bank: .3, gs: 27, sink: 6 }); }), 'Open the coat', 'Jump off the edge and glide the avenue. Dive for speed, then pull up to swoop.'],
    [stage([0, 1000], (s, b) => { const to = { x: 50, y: .45, z: 1100, yaw: Math.PI / 2 }; Object.assign(s.jet, { state: 'coming', to, x: 54, y: 9, z: 1101, yaw: 1.2, roll: -.12, gear: true }); Object.assign(s.p, { x: 26, z: 1096, y: .45, pose: 'call', yaw: 1.4, cam: 1.4 }); }), 'Call it down', 'One button. The jet climbs over the rooftops and settles at the nearest clear spot.']];
  $('foot').innerHTML = FOOT.map(b => `<figure><canvas></canvas><figcaption><h3>${b[1]}</h3>${b[2]}</figcaption></figure>`).join('');
  FOOT.forEach(([p], i) => { const s = DS.screen(); s.mono = true; const c = Pilot.camera(p, 165); DS.world(s, c, NIGHTS[6], { ...p.o, swell: .4, ...extras(p) }, fleet(p).map(c => ({ ...c, off: true })), p.t); DS.onebit(s, INK, PAPER); show($('foot').children[i].querySelector('canvas'), s); });
  $('pdb').innerHTML = PDB.map(b => `<figure><canvas></canvas><figcaption>${b[1]}</figcaption></figure>`).join('');
  PDB.forEach((b, i) => { const s = DS.screen(400, 240); drawPd({ ...pose, o: opts(), ...b[0] }, s); show($('pdb').children[i].querySelector('canvas'), s); });
  const six = NIGHTS.slice(0, 6);
  $('nights').innerHTML = six.map((n, i) => `<figure><button data-n="${i}" aria-label="Load ${n.name} on the console"><canvas></canvas></button><figcaption><h3>${n.name}</h3></figcaption></figure>`).join('');
  const SHOT = [[40, 118, 650, 0], [-640, 90, -240, .5], [-20, 120, 1350, 0], [250, 128, 1230, Math.PI - .2], [40, 110, -410, .05], [-10, 105, 1660, .06]];
  six.forEach((n, i) => { const s = DS.screen(256, 144), [x, y, z, yaw] = SHOT[i]; DS.world(s, { x, y, z, yaw, pitch: -.08, f: 150 }, n, { ...opts(), rain: 0, swell: .4 }, [], 0); show($('nights').children[i].querySelector('canvas'), s); });
  $('nights').onclick = e => { const b = e.target.closest('[data-n]'); if (b) { g.night = +b.dataset.n; frame(); $('ds').scrollIntoView({ block: 'center', behavior: still ? 'auto' : 'smooth' }); } };
  $('fit').innerHTML = [['Vertices', 'up to about 5,450 of 6,144', 89, 'The tightest limit: the peak from a sweep of the whole island. Far blocks are dropped to stay under it.'], ['Ink pass', 'under 45 cycles a pixel', 50, '45 is everything the main processor has at 30 frames a second. The aim is to use less than half, leaving room for the game and music. Untested.'], ['Wall textures', '1 KB of 512 KB', 1, 'Two 32×32 textures in 16 colours: masonry and glass.'], ['Wireless', 'about 1.3 KB a second', 1, 'Four pilots, a 16-byte position 20 times a second.']].map(([a, b, w, c]) => `<div class="row"><b>${a}</b><span>${b}</span><div class="bar"><b style="width:${w}%"></b></div><small>${c}</small></div>`).join('');
  $('chg').innerHTML = [['Picture', 'Two 256×192 screens in the same ink art, or in colour', 'One 400×240 screen, black or white only'], ['Hands', 'Stylus, D-pad, four face buttons', 'Crank, D-pad, two buttons'], ['Reaching the street', 'Touch the base of the altitude tower, press Select, or dive', 'Dive, or use the Menu button'], ['Expression', 'Ribbon: bend the lead, open the brass', 'Crank: wind the brass open, and the city lights up'], ['Map', 'Always on the lower screen', 'Pause menu only; you steer by landmarks'], ['Making music', 'Composer runs live and triggers short samples on 16 hardware channels', 'Composer and a trimmed synth both run live'], ['Main risk', 'Its processor has to add the dot patterns and run the music, so the synth needs sampled voices', 'Drawing the 3D city fast enough while the synth runs'], ['Players', 'Up to four, local wireless', 'One']].map(r => `<tr>${r.map(c => `<td>${c}</td>`).join('')}</tr>`).join('');

  let last = 0, awake = !still, seen = true, seenPd = true; const io = new IntersectionObserver(es => es.forEach(e => e.target === ds ? seen = e.isIntersecting : seenPd = e.isIntersecting)); io.observe(ds); io.observe(pdh);
  for (let i = 0; i < 60; i++) step(1 / 30); frame();
  const loop = n => { requestAnimationFrame(loop); crank.style.setProperty('--a', g.crank + 'rad'); if (!awake || !(seen || seenPd || Sound.on) || n - last < 30) return; const dt = Math.min(.05, (n - last) / 1000); last = n; step(dt); frame(); }; requestAnimationFrame(loop);
}
