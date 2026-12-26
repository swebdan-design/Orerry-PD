// Aphelion. Walk to the ship, leave Earth, cut an orbit, come down, light the lamp.
const S = { mode: 'foot', w: byId('earth'), lit: {}, cut: [], found: {}, prints: {}, route: [], order: [], target: byId('moon'), first: 1 }
const P = { x: 0, y: 0, z: 0, vx: 0, vy: 0, vz: 0, yaw: 0, cam: 0, ph: 0, ground: 1, open: 0, look: 0, sp: 0, last: [0, 0] }
const T = { x: 0, y: 0, z: 0, vx: 0, vy: 0, vz: 0, yaw: 0, on: 1, th: 0, lean: 0, t: 0 }
const C = { p: [0, 0, 0], f: [0, 0, 1], u: [0, 1, 0], v: 40, th: 0, free: 0, cf: [0, 0, 1], cu: [0, 1, 0] }
const O = { d: [1, 0, 0], n: [0, 1, 0], r: 1.3, a: 0, step: -1, lap: 0, done: 0 }
let msg = '', msgT = 0, flash = 0, glow = 0, eT = 0, shake = 0, chart = null, bit = []
const say = (s, t = 4) => { msg = s; msgT = t }, nLit = () => Object.keys(S.lit).length, dist2 = (x, z) => hypot(P.x - x, P.z - z)
const rot = (v, k, a) => { const c = cos(a), s = sin(a), d = vec.dot(v, k), x = vec.cross(k, v); return [0, 1, 2].map(i => v[i] * c + x[i] * s + k[i] * d * (1 - c)) }
const tintTo = w => setTint(...w.tint)
// a chart of the ground, drawn once on arrival: 4 m a dot
const CH = 200; function survey(w) { chart = new Uint8Array(CH * CH); for (let j = 0; j < CH; j++) for (let i = 0; i < CH; i++) { const x = (i - 100) * 4, z = (100 - j) * 4, h = ground(w, x, z), e = ground(w, x + 4, z - 4); chart[j * CH + i] = w.sea != null && h < w.sea ? 0 : clamp(70 + (h - e) * 40 + (floor(h / 8) != floor(e / 8) ? 130 : 0), 20, 255) } }
function arrive(w) { S.w = w; tintTo(w); survey(w); w.low = stand(w, 0, 0) }

function go(name) { S.first = 0; const w = byId(name) || S.w; if (name == 'start') { S.first = 1; arrive(byId('earth')); Object.assign(T, { x: 0, z: 0, y: S.w.low, vx: 0, vy: 0, vz: 0, on: 1, yaw: 0 }); foot(-66, -92); P.yaw = P.cam = .62; S.mode = 'foot'; S.target = byId('moon'); say('SOMEWHERE COLD, BEFORE DAWN') }
  else if (name == 'launch') { go('start'); S.mode = 'ship'; launch() }
  else if (name == 'fly') { const e = byId('earth'); tintTo(e); C.p = vec.add(e.pos, [90, 60, 330]); C.f = vec.unit(vec.sub(byId('moon').pos, C.p)); C.u = [0, 1, 0]; C.cf = C.f; C.cu = C.u; C.v = 60; C.free = 2; S.mode = 'space'; S.target = byId('moon'); say('HOLD R TO BURN FOR THE MOON') }
  else if (w.gas) { S.target = w; capture(w, vec.unit([-.4, .25, -.88]), [1, .1, -.2]) }
  else { arrive(w); S.mode = 'ship'; const h = atan2(...w.lamp); Object.assign(T, { x: -sin(h) * 40, z: -cos(h) * 40, vx: 0, vy: -18, vz: 0, yaw: h, on: 0, t: 0 }); T.y = stand(w, T.x, T.z) + 150; say('FLY FOR THE DARK TOWER') } }
function foot(x, z) { Object.assign(P, { x, z, y: stand(S.w, x, z), vx: 0, vy: 0, vz: 0, ground: 1, open: 0, sp: 0 }) }

// ---- on foot
function stepFoot(dt) { const w = S.w, side = (key.right ? 1 : 0) - (key.left ? 1 : 0), fwd = (key.up ? 1 : 0) - (key.down ? 1 : 0), go_ = side || fwd, h0 = stand(w, P.x, P.z)
  if (go_) P.yaw += an(P.cam + atan2(side, fwd) - P.yaw) * min(1, dt * 9); P.cam += side * (fwd < 0 ? .6 : 1.5) * dt; if (fwd > 0 && !side) P.cam += an(P.yaw - P.cam) * dt * 2
  P.look += ((key.l ? 1 : 0) - P.look) * min(1, dt * 4); const wade = w.sea != null && ground(w, P.x, P.z) < w.sea - .2, top = P.open > .5 ? 15 : (key.b ? 10.5 : 6) * (wade ? .4 : 1)
  const want = go_ || P.open > .5 ? top : 0, k = P.ground ? 8 : P.open > .5 ? 2 : .9; P.vx += (sin(P.yaw) * want - P.vx) * min(1, dt * k); P.vz += (cos(P.yaw) * want - P.vz) * min(1, dt * k)
  const nx = P.x + P.vx * dt, nz = P.z + P.vz * dt, h1 = stand(w, nx, nz), steep = P.ground && h1 > h0 ? clamp(1.25 - (h1 - h0) / max(.01, hypot(nx - P.x, nz - P.z)) * .7, .15, 1) : 1; P.x += P.vx * dt * steep; P.z += P.vz * dt * steep
  for (const [x, z, r] of [[T.x, T.z, T.on ? 3 : 0], [...w.lamp, 5.4], ...(w.id == 'earth' ? SOLID : [])]) { const d = dist2(x, z); if (d < r) { P.x = x + (P.x - x) / d * r; P.z = z + (P.z - z) / d * r } }
  const h = stand(w, P.x, P.z)
  if (hit.a) { if (P.ground) { P.vy = 5.3; P.ground = 0; Sound.play('jump') } else if (w.air == 2) { P.vy = min(6.5, max(P.vy, 0) + 3.4); Sound.play('jump') } }
  const open = !P.ground && key.a && w.air && P.vy < 3 ? 1 : 0; P.open += (open - P.open) * min(1, dt * 7)
  if (!P.ground) { P.vy -= w.g * dt; if (open) P.vy = max(P.vy, w.air == 2 ? -.8 : w.air > 1 ? -1.4 : w.air == 1 ? -2 : -4.5); P.y += P.vy * dt; if (P.y <= h) { if (P.vy < -4) { Sound.play('land'); for (let i = 0; i < 6; i++) puff(P.x + random() - .5, h, P.z + random() - .5, .5, 160) } P.y = h; P.vy = 0; P.ground = 1 } } else if (P.y - h > .7 + hypot(P.vx, P.vz) * dt * 1.4) P.ground = 0; else P.y = h
  P.sp = hypot(P.vx, P.vz) * steep; P.ph += dt * (P.open > .3 ? 5 : P.sp * 1.25)
  const pr = S.prints[w.id] ??= []; if (P.ground && !wade && hypot(P.x - P.last[0], P.z - P.last[1]) > .95) { P.last = [P.x, P.z]; const s = pr.n = -(pr.n || 1); pr.push([P.x + cos(P.yaw) * .13 * s, P.z - sin(P.yaw) * .13 * s, P.yaw]); if (pr.length > 900) pr.shift(); Sound.play('step') }
  if (w.relic && !S.found[w.id] && dist2(...w.relic) < 11) { S.found[w.id] = 1; Sound.play('found'); say(w.tale.toUpperCase(), 6) }
  const nl = !S.lit[w.id] && dist2(...w.lamp) < 11, ns = T.on && dist2(T.x, T.z) < 9
  if (hit.y) { if (nl) light(w); else if (ns) { S.mode = 'ship'; T.t = 0; Sound.play('board'); say(S.first ? 'R: LAUNCH' : 'A: HOVER   R: LEAVE FOR ORBIT', 5) } else if (dist2(T.x, T.z) > 30) { const a = P.cam + .5; T.x = P.x + sin(a) * 26; T.z = P.z + cos(a) * 26; T.y = stand(w, T.x, T.z) + 90; T.vy = -20; T.vx = T.vz = 0; T.on = 0; S.call = 1; say('THE TERN IS COMING') } }
  if (S.call) { T.vy = -min(24, 2 + (T.y - stand(w, T.x, T.z)) * .6); T.y += T.vy * dt; T.th = .8; if (T.y <= stand(w, T.x, T.z) + .1) { T.y = stand(w, T.x, T.z); T.on = 1; T.th = 0; S.call = 0; Sound.play('land') } }
  Sound.tick(S.call ? .5 : 0, (w.air ? .3 : 0) + P.open * .8) }
function light(w) { S.lit[w.id] = 1; S.order.push(w.id); glow = 3.2; flash = .22; Sound.chord(w); const n = nLit(); say(n == 6 ? 'SIX LAMPS. NOW GO UP AND LOOK' : w.id == 'earth' ? 'HOME CAN SEE YOU NOW' : w.name.toUpperCase() + ' IS LIT. ' + (6 - n) + (n == 5 ? ' TO GO' : ' TO GO'), 6) }

// ---- the Tern near the ground: it hangs on its engine and always lets itself down gently
function stepShip(dt) { const w = S.w, h = stand(w, T.x, T.z), alt = T.y - h; T.t += dt; T.yaw += ((key.right ? 1 : 0) - (key.left ? 1 : 0)) * 1.3 * dt; const fwd = (key.up ? 1 : 0) - (key.down ? 1 : 0)
  if (hit.r) return launch()
  if (T.on) { T.th = 0; T.vx = T.vz = 0; if (hit.y && T.t > .3) { S.mode = 'foot'; const a = T.yaw; foot(T.x + sin(a) * 6, T.z + cos(a) * 6); P.yaw = P.cam = a; Sound.play('board'); return } if (key.a && T.t > .3) { T.on = 0; T.vy = 4; Sound.play('blast') } }
  else { const vy = key.a ? 17 : key.b ? -min(38, 4 + alt * .7) : -min(5, 1.5 + alt * .25); T.vy += (vy - T.vy) * min(1, dt * 2.2); T.vy = max(T.vy, -2 - alt * .9); T.th = key.a ? 1 : key.b ? .25 : .6; T.lean += (fwd * .32 - T.lean) * min(1, dt * 3); const s = fwd * 46; T.vx += (sin(T.yaw) * s - T.vx) * min(1, dt * .9); T.vz += (cos(T.yaw) * s - T.vz) * min(1, dt * .9); T.x += T.vx * dt; T.z += T.vz * dt; T.y += T.vy * dt; const g = stand(w, T.x, T.z)
    if (alt < 26 && random() < .5) puff(T.x + (random() - .5) * 7, g + .4, T.z + (random() - .5) * 7, 2.2, 190); if (T.y <= g) { T.y = g; T.on = 1; T.t = 0; T.lean = 0; shake = .3; Sound.play('land'); say('Y: GET OUT', 4) } if (T.y - g > 700) launch(1) }
  Sound.tick(T.th, w.air ? .5 : 0) }
function launch(now) { S.mode = 'launch'; T.t = now ? 9 : S.w.id == 'earth' && S.first ? -3.2 : -.7; S.sec = 4; S.up = T.y; T.lean = 0; say('', 0) }
function stepLaunch(dt) { const b = T.t; T.t += dt; if (T.t < 0) { const s = Math.ceil(-T.t); if (s < S.sec && s <= 3) { S.sec = s; Sound.play('count') } T.th = T.t > -1 ? .6 : 0; if (random() < .4) puff(T.x + (random() - .5) * 8, T.y + .5, T.z + (random() - .5) * 8, 2.5, 230); return Sound.tick(T.th, 0) }
  if (b < 0) { Sound.play('blast'); T.on = 0; T.vy = 1 } T.th = 1; shake = .12 * (1 - clamp((T.y - S.up) / 900, 0, 1)); T.vy = min(230, T.vy + (9 + T.t * 11) * dt); T.y += T.vy * dt; T.x += T.vx * dt; T.z += T.vz * dt; if (T.y - S.up < 80) for (let i = 0; i < 2; i++) puff(T.x + (random() - .5) * 12, S.up + 1, T.z + (random() - .5) * 12, 4, 240); else if (S.w.air && random() < .5) puff(T.x + (random() - .5) * 60, T.y + 60, T.z + (random() - .5) * 60, 6, 170)
  Sound.tick(1, S.w.air ? .8 : 0); if (T.y - S.up > 1500) { const w = S.w; S.first = 0; capture(w, vec.unit([-.5, .3, -.8]), [.8, .1, -.5]); say('ONE LAP CUTS A LOOP THAT KEEPS PLAYING', 7) } }

// ---- open space
function capture(w, d, v) { S.mode = 'orbit'; S.w = w; tintTo(w); O.d = d; O.n = vec.unit(vec.cross(d, vec.unit(v))); O.r = clamp(C.r0 || 1.45, 1.2, 1.8); C.r0 = 0; O.a = O.lap = O.done = 0; O.step = -1; O.t = 0; O.goal = 1.24; orbitPose(1); if (S.target == w) nextTarget(); say(w.name.toUpperCase() + (S.cut.some(c => c.w == w) ? '. YOUR LOOP IS STILL PLAYING' : ''), 4) }
function orbitPose(snap) { const w = S.w; C.f = vec.cross(O.n, O.d); C.u = O.d; C.p = vec.add(w.pos, O.d, O.r * w.R); if (snap) { C.cf = C.f; C.cu = C.u } }
function stepOrbit(dt) { const w = S.w; O.t += dt; const ud = (key.up ? 1 : 0) - (key.down ? 1 : 0), lr = (key.right ? 1 : 0) - (key.left ? 1 : 0); if (O.goal) { O.r += (O.goal - O.r) * dt * 1.5; if (abs(O.r - O.goal) < .01 || ud) O.goal = 0 } O.r = clamp(O.r + ud * .3 * dt, 1.1, 2.3); if (lr) O.n = vec.unit(rot(O.n, O.d, lr * .6 * dt)); if (ud || lr) O.lap = 0
  // Kepler's third law: twice as far out is nearly three times as slow
  const om = .62 * (1.3 / O.r) ** 1.5; O.a += om * dt; O.lap += om * dt; O.d = vec.unit(rot(O.d, O.n, om * dt)); orbitPose(); C.th = .15; bitRing = floor(O.a / TAU * 16) % 16
  if (bitRing != O.step) { O.step = bitRing; Sound.note(w, O.step, (O.r - 1.1) / 1.2) }
  if (O.lap > TAU && !O.done) { O.done = 1; S.cut = S.cut.filter(c => c.w != w); S.cut.push({ w, n: O.n, d: O.d, r: O.r, om, a: O.a, step: -1 }); Sound.play('cut'); flash = .1; say('LOOP CUT. ' + S.cut.length + ' OF 8 WORLDS PLAYING', 5) }
  if (hit.b) { if (w.gas) say(w.id == 'saturn' ? 'NO GROUND HERE. STAY FOR THE RINGS' : 'NO GROUND HERE. ONLY WEATHER') ; else { S.mode = 'entry'; eT = 0; say('', 0) } }
  else if (hit.a || hit.r) { S.mode = 'space'; C.v = 70; C.free = 4; S.left = w; Sound.play('blast'); if (S.target == w) nextTarget(); say(nLit() == 6 ? 'YOUR ROUTE IS A CONSTELLATION NOW' : 'HOLD R TO BURN FOR ' + S.target.name.toUpperCase(), 6) } if (hit.x) nextTarget(); Sound.tick(.08, 0) }
let bitRing = 0
const PLAN = ['moon', 'mars', 'jupiter', 'europa', 'saturn', 'titan', 'venus', 'earth'], nextTarget = () => { const i = PLAN.indexOf(S.target.id); S.target = byId(PLAN[(i + 1) % 8]); if (S.mode == 'orbit' && S.target == S.w) nextTarget() }
function stepSpace(dt) { const lr = (key.right ? 1 : 0) - (key.left ? 1 : 0), ud = (key.up ? 1 : 0) - (key.down ? 1 : 0); let { f, u } = C; C.free -= dt; if (hit.x || hit.y) nextTarget()
  f = rot(f, u, lr * 1.2 * dt); const r = vec.cross(u, f); f = rot(f, r, ud * 1.0 * dt); let near = 1e9, nw = null; for (const w of WORLDS) { const d = vec.len(vec.sub(w.pos, C.p)) - w.R; if (d < near) { near = d; nw = w } }
  if (key.r) { const to = vec.sub(S.target.pos, C.p); let t = vec.unit(to); const o = vec.unit(vec.sub(C.p, nw.pos)), dn = vec.dot(t, o); if (nw != S.target && near < nw.R * 1.1 && dn < .3) t = vec.unit(vec.add(t, o, .3 - dn))   // go round a world that is in the way, not through it
    f = vec.unit(vec.mix(f, t, min(1, dt * 1.8))) }
  f = vec.unit(f); u = vec.unit(vec.add(u, [0, 1, 0], dt * .5)); u = vec.unit(vec.add(u, f, -vec.dot(u, f))); C.f = f; C.u = u; C.bank = (C.bank || 0) + (lr * .5 - (C.bank || 0)) * min(1, dt * 4)
  const cap = clamp(near * .8 + 60, 90, 1700), want = key.r ? cap : key.a ? min(260, cap) : key.b ? 0 : min(C.v, cap); C.v += (want - C.v) * min(1, dt * (key.b ? 2 : 1.1)); C.th = key.r ? 1 : key.a ? .6 : .05; C.p = vec.add(C.p, f, C.v * dt)
  const sd = vec.len(C.p); if (sd < 760) C.p = vec.mul(C.p, 760 / sd); const last = S.route.at(-1); if (!last || hypot(last[0] - C.p[0], last[1] - C.p[2]) > 220) { S.route.push([C.p[0], C.p[2]]); if (S.route.length > 600) S.route.shift() }
  if (S.left && vec.len(vec.sub(S.left.pos, C.p)) > S.left.R * 2) S.left = 0
  if (nw != S.left && C.free < 0 && near < nw.R * .7 && (!key.r || nw == S.target)) { const d = vec.sub(C.p, nw.pos), l = vec.len(d); C.r0 = l / nw.R; const un = vec.unit(d), side = vec.add(f, un, -vec.dot(f, un)); capture(nw, un, vec.len(side) < .1 ? vec.cross(un, [0, 1, .1]) : side) } else if (near < nw.R * .16) C.p = vec.add(nw.pos, vec.unit(vec.sub(C.p, nw.pos)), nw.R * 1.16)
  Sound.tick(C.th * .8, 0) }
function stepEntry(dt) { eT += dt / 3; shake = S.w.air ? .5 * eT : .05; Sound.tick(.3 + eT * .6, S.w.air ? eT * 2 : 0); if (eT >= 1) { const w = S.w; go(w.id); flash = .12; say(S.lit[w.id] ? 'YOUR LAMP IS STILL ON' : 'SOMEWHERE DOWN THERE IS A DARK TOWER', 5) } }

// ---- the ship can fly itself
let bt = 0; function bot(dt) { bt += dt; for (const k in key) key[k] = 0; const w = S.w, wantLamp = !S.lit[w.id] && !(w.id == 'earth' && nLit() < 5)
  if (S.mode == 'foot') { const [gx, gz] = wantLamp ? w.lamp : [T.x, T.z], d = dist2(gx, gz); if (glow > 0) return; const e = an(atan2(gx - P.x, gz - P.z) - P.cam); if (d < (wantLamp ? 9.5 : 8)) { hit.y = 1; bt = 0 } else { key.up = abs(e) < 1.2; key.b = d > 25 || w.id != 'earth'; if (e > .08) key.right = 1; if (e < -.08) key.left = 1; if (P.ground && bt > 2.2) { hit.a = 1; bt = 0 } else if (!P.ground && w.air) { key.a = bt < 1.8; if (w.air == 2 && P.vy < .5) hit.a = 1 } } }
  else if (S.mode == 'ship') { if (T.on) { if (T.t > 1.2) hit[wantLamp && dist2(0, 0) < 1e9 && hypot(T.x - w.lamp[0], T.z - w.lamp[1]) < 90 ? 'y' : wantLamp ? 'a' : 'r'] = 1, key.a = hit.a } else { const dx = w.lamp[0] - T.x, dz = w.lamp[1] - T.z, d = hypot(dx, dz), e = an(atan2(dx, dz) - T.yaw), alt = T.y - stand(w, T.x, T.z); key.right = e > .06; key.left = e < -.06; key.up = d > 75; key.down = d < 40; key.b = d < 110 || alt > 110; key.a = d > 110 && alt < 40 } }
  else if (S.mode == 'orbit') { const seen = S.lit[w.id] || w.gas || w.id == 'earth' && nLit() < 5; if (O.done && O.lap > TAU + .8) { if (seen) { let n = PLAN.find(i => !S.cut.some(c => c.w.id == i) || !byId(i).gas && !S.lit[i]); S.target = byId(n || 'moon'); if (S.target == w) nextTarget(); hit.a = 1 } else hit.b = 1 } else if (O.t < 2 && O.t > .5) key.right = 1 }
  else if (S.mode == 'space') key.r = 1 }

function step(dt) { clock += dt; if (auto.on) bot(dt); msgT -= dt; flash -= dt; glow -= dt; shake *= .9
  for (const c of S.cut) if (!(S.mode == 'orbit' && S.w == c.w)) { c.a += c.om * dt; const s = floor(c.a / TAU * 16) % 16; if (s != c.step) { c.step = s; Sound.note(c.w, s, (c.r - 1.1) / 1.2, S.mode == 'foot' && c.w == S.w ? .7 : .32) } }
  ({ foot: stepFoot, ship: stepShip, launch: stepLaunch, orbit: stepOrbit, space: stepSpace, entry: stepEntry })[S.mode](dt); const q = min(1, dt * (S.mode == 'orbit' ? 3 : 2.6)); C.cf = vec.unit(vec.mix(C.cf, C.f, q)); C.cu = vec.unit(vec.mix(C.cu, C.u, q)); for (const k in hit) hit[k] = 0; dtDraw = dt }
let dtDraw = .016
function touch(x, y) { if (y > 154) return; if (S.mode == 'space' || S.mode == 'orbit') { let b = null, bd = 18; for (const w of WORLDS) { const [a, c] = chartAt(w.pos, w), d = hypot(a - x, c - y); if (d < bd) { bd = d; b = w } } if (b) { S.target = b; say('NEXT: ' + b.name.toUpperCase(), 3) } } }
