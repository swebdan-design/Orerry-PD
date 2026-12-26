// The island. Nine avenues by nine streets, 72 m apart, cut in two by a canal, with the elevated railway down the middle.
// Every lamp is real: LM is the light on the ground, a value per square metre, and putting a lamp out changes it.
const PITCH = 72, NB = 8, SIZE = PITCH * NB, ROAD = 7, WALK = 11, EL = 4, LMW = 640, LM0 = 32
const CZ0 = 4 * PITCH + 23, CZ1 = 5 * PITCH - 23, BRIDGE = [1, EL, 7], JUMP = 5, LEAF = 7, RISE = 2.5
const LM = new Float32Array(LMW * LMW), light = (x, z) => { const a = x + LM0 | 0, b = z + LM0 | 0; return a < 0 || b < 0 || a >= LMW || b >= LMW ? 0 : LM[b * LMW + a] }
const solids = new Map(), HC = 12, skey = (a, b) => a * 4096 + b
function solid(x0, z0, x1, z1, h) { const r = [x0, z0, x1, z1, h]; for (let b = floor((z0 - 2) / HC); b <= floor((z1 + 2) / HC); b++) for (let a = floor((x0 - 2) / HC); a <= floor((x1 + 2) / HC); a++) { const k = skey(a + 99, b + 99); solids.has(k) ? solids.get(k).push(r) : solids.set(k, [r]) } return r }
const NONE = [], near4 = (x, z) => solids.get(skey(floor(x / HC) + 99, floor(z / HC) + 99)) || NONE
const inside = (x, z, h = 2) => { for (const r of near4(x, z)) if (r[4] > h && x > r[0] && x < r[2] && z > r[1] && z < r[3]) return true; return false }
const clear = (x0, z0, x1, z1) => { const d = hypot(x1 - x0, z1 - z0), n = floor(d / 2.2); for (let i = 1; i < n; i++) if (inside(mix(x0, x1, i / n), mix(z0, z1, i / n))) return false; return true }

// ---- what stands where: D docks, T tenements, M midtown, C the business district, P park, Y the Herons' yard, B one big tower
const ZONE = ['DDTTMTTM', 'DTCCCMMM', 'YTCBCMMT', 'DDTCCMTT', '~~~~~~~~', 'TTTTMMMM', 'TTTTMPPM', 'DTTTMMMT']
const zone = (i, j) => i < 0 || j < 0 || i >= NB || j >= NB ? '.' : ZONE[j][i]
const buildings = [], lamps = [], trees = [], props = [], pillars = []
{ const H = { D: [8, 5], T: [15, 9], M: [26, 26], C: [48, 60] }
  const tower = (x0, z0, x1, z1, h, seed, z) => { const b = { x0, z0, x1, z1, h, seed, tiers: [[x0, z0, x1, z1, 0, h]], zone: z, shop: z != 'D' && hash(seed, 3, 1) < .75 }; solid(x0, z0, x1, z1, h); let t = b.tiers[0]; if (h > 24) for (let i = 0; i < (h > 60 ? 3 : 1 + (seed & 1)); i++) { const c = 2.2 + i * .6, e = t[5] + h * (.28 - i * .07); t = [t[0] + c, t[1] + c, t[2] - c, t[3] - c, t[5], e]; b.tiers.push(t) } b.top = t[5]; b.spire = h > 58; b.tank = z == 'T' && hash(seed, 5, 2) < .6; buildings.push(b) }
  for (let j = 0; j < NB; j++) for (let i = 0; i < NB; i++) { const z = zone(i, j), x = i * PITCH + WALK, y = j * PITCH + WALK, e = PITCH - 2 * WALK
    if (z == 'B') { tower(x + 3, y + 3, x + e - 3, y + e - 3, 78, 777, 'C'); continue }
    if (z == 'P') { for (let n = 0; n < 26; n++) { const a = x + 3 + hash(n, i, 7) * (e - 6), b = y + 3 + hash(n, j, 9) * (e - 6); if (abs(a - x - e / 2) < 3 || abs(b - y - e / 2) < 3) continue; trees.push([a, b, 5 + hash(n, 1, i) * 4]); solid(a - .3, b - .3, a + .3, b + .3, 6) } continue }
    if (z == 'Y') { for (const [a, b, w, d, h] of [[4, 5, 10, 5, 2.6], [22, 9, 5, 11, 2.6], [35, 5, 11, 5, 5.2], [6, 24, 5, 12, 5.2], [20, 30, 12, 5, 2.6], [38, 24, 5, 10, 2.6], [10, 42, 12, 5, 2.6], [32, 42, 10, 5, 5.2]]) { solid(x + a, y + b, x + a + w, y + b + d, h); buildings.push({ x0: x + a, z0: y + b, x1: x + a + w, z1: y + b + d, h, seed: a * 7 + b, tiers: [[x + a, y + b, x + a + w, y + b + d, 0, h]], crate: 1, top: h, zone: 'Y' }) } continue }
    if (z == '~') { for (const s of [0, 1]) for (let n = 0; n < 2; n++) if (hash(i, s, n) < .6) { const a = x + 6 + n * 24, b = s ? CZ1 + 3 : CZ0 - 7, h = 2.6 + 2.6 * (hash(i, n, s + 4) < .4); solid(a, b, a + 9, b + 4, h); buildings.push({ x0: a, z0: b, x1: a + 9, z1: b + 4, h, seed: i * 9 + n, tiers: [[a, b, a + 9, b + 4, 0, h]], crate: 1, top: h, zone: 'Y' }) } continue }
    const [lo, hi] = H[z], g = 2.6, m = e / 2; for (const a of [0, 1]) for (const b of [0, 1]) { const s = (i * 31 + j * 17) * 4 + a * 2 + b, h = lo + hash(s, i, j) * hi; tower(x + a * (m + g), y + b * (m + g), x + a * (m + g) + m - g, y + b * (m + g) + m - g, h, s, z) } }
  // the harbour wall, and the canal's rails with gaps for bridges
  for (const [a, b, c, d] of [[-16, -16, SIZE + 16, -13], [-16, SIZE + 13, SIZE + 16, SIZE + 16], [-16, -16, -13, SIZE + 16], [SIZE + 13, -16, SIZE + 16, SIZE + 16]]) solid(a, b, c, d, 1)
  // lamps either side of each road, kept off the crossings, the canal and the alleys. Rich streets have more of them
  const post = (x, z, a) => { if (z > CZ0 - 2 && z < CZ1 + 2) return; lamps.push({ x, z, a, on: 1, up: 1 }) }
  for (let i = 0; i <= NB; i++) for (let j = 0; j < NB; j++) { for (const k of [.24, .5, .76]) { const n = lamps.length, s = (n & 1) * 2 - 1, u = (j + k) * PITCH, poor = q => 'DTYP'.includes(q); if (i != EL && !(poor(zone(i, j)) && hash(i, j, k * 100 | 0) < .5)) post(i * PITCH + s * 7.8, u, s > 0 ? -PI / 2 : PI / 2); if (!(poor(zone(j, i)) && hash(j, i, 50 + k * 100 | 0) < .5) && abs(u - EL * PITCH) > 12) post(u, i * PITCH + s * 7.8, s > 0 ? PI : 0) } }
  // the El: posts in pairs, and a deck six metres up
  for (let z = -6; z <= SIZE + 6; z += 12) { const d = abs(z - round(z / PITCH) * PITCH); if (d < 9 || z > CZ0 - 1 && z < CZ1 + 1) continue; for (const s of [-5.4, 5.4]) { pillars.push([EL * PITCH + s, z]); solid(EL * PITCH + s - .35, z - .35, EL * PITCH + s + .35, z + .35, 1.9) } } }
function glow(l, k) { const R = 11, cx = l.x + sin(l.a) * 1.6, cz = l.z + cos(l.a) * 1.6; for (let z = floor(cz - R); z <= cz + R; z++) for (let x = floor(cx - R); x <= cx + R; x++) { const d = hypot(x + .5 - cx, z + .5 - cz) / R; if (d < 1) { const a = x + LM0, b = z + LM0; if (a >= 0 && b >= 0 && a < LMW && b < LMW) LM[b * LMW + a] += k * (1 - d * d) ** 1.4 } } }
for (const l of lamps) glow(l, 1)
let darkened = 0
function lampOut(l, fell) { if (l.on) { l.on = 0; glow(l, -1); darkened++; for (let i = 0; i < 9; i++) spark(l.x + sin(l.a) * 1.6, 5.4, l.z + cos(l.a) * 1.6); Sound.play('glass') } if (fell && l.up) { l.up = 0; l.fall = 0 } }
const lampFix = () => { for (const l of lamps) { if (!l.on) glow(l, 1); l.on = l.up = 1 } }

// ---- ground: flat streets, a canal four metres down, and one drawbridge stuck half open
const deck = (x, z) => BRIDGE.some(i => abs(x - i * PITCH) < WALK), leafAt = (x, z) => abs(x - JUMP * PITCH) < ROAD + .5 ? z > CZ0 - 1 && z < CZ0 + LEAF ? (z - CZ0 + 1) / (LEAF + 1) * RISE : z < CZ1 + 1 && z > CZ1 - LEAF ? (CZ1 + 1 - z) / (LEAF + 1) * RISE : 0 : 0
const ground = (x, z) => { if (z > CZ0 - 1 && z < CZ1 + 1) { const l = leafAt(x, z); if (l) return l; if (z > CZ0 && z < CZ1 && !deck(x, z)) return -4 } return x < -13 || z < -13 || x > SIZE + 13 || z > SIZE + 13 ? -4 : 0 }
const roadOff = x => x - round(x / PITCH) * PITCH
const onRoad = (x, z) => abs(roadOff(x)) < ROAD || abs(roadOff(z)) < ROAD
// lights that move: [x, z, heading, reach, spread, red]. Spread over 3 means all round
let beams = []
function lamplight(x, z) { let v = 0; for (const b of beams) { const dx = x - b[0], dz = z - b[1]; if (b[4] > 3) { const d = hypot(dx, dz); if (d < b[3]) v = max(v, 1 - d / b[3]); continue } const f = dx * sin(b[2]) + dz * cos(b[2]), l = abs(dx * cos(b[2]) - dz * sin(b[2])); if (f > 0 && f < b[3] && l < f * b[4] + .9) v = max(v, 1 - f / b[3]) } return v }

function street(clock) { const nb = beams.length, S_ = beams.map(b => sin(b[2])), C_ = beams.map(b => cos(b[2])); let red = 0
  for (let y = 0; y < Y; y++) { const cy = (95.5 - y) / FL, dy = cy * cam.cp - cam.sp; if (dy > -.004) continue; const t = cam.y / -dy, q = (cam.cp + cy * cam.sp) * t, z = 1 / t; if (t > 330 * ZM) continue
    const fog = clamp((t / ZM - 46) / 150, 0, .9), f1 = t < 60 * ZM, f2 = t < 28 * ZM; let wx = cam.x + q * cam.s + (-127.5 / FL) * t * cam.c, wz = cam.z + q * cam.c + (127.5 / FL) * t * cam.s; const sx = t / FL * cam.c, sz = -t / FL * cam.s
    for (let x = 0; x < X; x++, wx += sx, wz += sz) { const i = y * X + x; if (zb[i] >= z) continue; let v, r = 0, w = 0
      const canal = wz > CZ0 && wz < CZ1 && !(BRIDGE.some(n => abs(wx - n * PITCH) < WALK)), sea = wx < -13 || wz < -13 || wx > SIZE + 13 || wz > SIZE + 13
      if (canal || sea) { const k = (cam.y + 4) / cam.y, ax = cam.x + (wx - cam.x) * k, az = cam.z + (wz - cam.z) * k; if (canal && (az > CZ1 && cam.z < wz || az < CZ0 && cam.z > wz)) v = fr((wx + wz) * .25) < .12 ? 60 : 20; else { const g = sin(ax * .7 + clock * 1.3 + sin(az * .31) * 2) * sin(az * 1.1 - clock); v = g > .72 ? 190 : g > .45 ? 40 : 6 } }
      else { const dx = abs(roadOff(wx)), dz = abs(roadOff(wz)), A = dx < ROAD, S = dz < ROAD; let L = light(wx, wz); if (L > 1) L = 1
        const under = abs(wx - EL * PITCH) < 4.6; if (under) L = max(L * .5, f1 && fr(wz / 1.5) < .4 ? .5 * (1 - abs(wx - EL * PITCH) / 6) : 0)
        for (let n = 0; n < nb; n++) { const b = beams[n], ex = wx - b[0], ez = wz - b[1]; let k = 0; if (b[4] > 3) { const d = ex * ex + ez * ez; if (d < b[3] * b[3]) k = 1 - sqrt(d) / b[3] } else { const f = ex * S_[n] + ez * C_[n]; if (f > 0 && f < b[3]) { const l = abs(ex * C_[n] - ez * S_[n]); if (l < f * b[4] + .9) k = (1 - f / b[3]) * (l < (f * b[4] + .9) * .75 ? 1 : .55) } } if (b[5]) { if (k > .06) { r = 1; L = max(L, k * .8) } } else if (k > L) { L = k; r = 0 } }
        if (A || S) { w = 1; v = 5; if (f1) { if (A && !S) { if (dz > 8 && dz < 11 && fr(wx / 1.3) < .5) v = 90; else if (dx < .16 && fr(wz / 6) < .5 && !under) v = 130 } else if (S && !A) { if (dx > 8 && dx < 11 && fr(wz / 1.3) < .5) v = 90; else if (dz < .16 && fr(wx / 6) < .5) v = 130 } } v += L * L * 215 }
        else { const kerb = dx < ROAD + .3 || dz < ROAD + .3, walk = dx < WALK || dz < WALK, park = zone(floor(wx / PITCH), floor(wz / PITCH)) == 'P'; v = kerb && f1 ? 110 : walk ? f2 && (fr(wx / 2) < .06 || fr(wz / 2) < .06) ? 8 : 30 : park ? hash(floor(wx * 2), floor(wz * 2), 3) < .22 ? 70 : 8 : 14; v += L * L * (r ? 150 : 235) } }
      if (v > 255) v = 255; if (fog) v = mix(v, HAZE, fog); gb[i] = v; zb[i] = z * .999; rd[i] = r && !fog ? 1 : 0; ib[i] = 0; wet[i] = w } } }

const MOONA = -.75, clouds = (a, h) => sin(a * 5 + h * 9) + sin(a * 11 - h * 17 + 2) * .6
function sky(clock) { zb.fill(0); ib.fill(0); rd.fill(0); wet.fill(0); const hy = 96 - FL * cam.sp / cam.cp, sx = 128 + FL * an(MOONA - cam.a), sy = hy - 62
  for (let y = 0; y < Y; y++) { const h = (hy - y) / 100, base = clamp(HAZE - h * 95, 4, HAZE); for (let x = 0; x < X; x++) { const a = cam.a + (x - 128) / FL, c = h > .15 ? clouds(a, h) : 0, d = (x - sx) ** 2 + (y - sy) ** 2; gb[y * X + x] = d < 400 && c < 1.05 ? 255 : c > .85 && h > .15 ? base + 34 : d < 1100 ? max(base, 60) : base } } }

// ---- walls
const litWall = (x, z, v) => { const L = light(x, z); return v < 11 ? (L > 1 ? 1 : L) * (1 - v / 11) * 150 : 0 }
function wall(b, ax, c, dark) { const s = b.seed + (ax ? 7 : 0) + (dark ? 0 : 3), base = b.zone == 'C' ? dark ? 10 : 44 : b.zone == 'D' ? dark ? 6 : 24 : dark ? 8 : 32, off = c
  return (u, v, z) => { const wx = ax ? off : u, wz = ax ? u : off
    if (b.crate) return (fr(u / 1.2) < .14 || v < .2 || abs(v - 2.6) < .15 ? 120 : 24) * (dark ? .6 : 1) + litWall(wx, wz, v) * .7
    if (v < 4.4 && b.tiers[0][5] > 6 && z < 120) { const k = floor(u / 5.5), f = fr(u / 5.5); if (b.shop && hash(k, s, 11) < .42) { if (v > 3.5) return hash(k, s, 12) < .3 ? RED : 230; if (v > .7 && f > .08 && f < .92) return abs(f - .5) < .02 ? 0 : hash(floor(u * 1.4), floor(v * 1.6), s) < .22 ? 60 : 255 } return base * .6 + (f > .4 && f < .6 && v < 3 ? 0 : 8) + litWall(wx, wz, v) }
    if (b.zone == 'D') { const f = fr(u / 7); if (v > 4.6 && v < 6 && f > .2 && f < .8) return hash(floor(u / 7), 1, s) < .3 ? 220 : 4; return base + (fr(u / .9) < .12 ? 26 : 0) + litWall(wx, wz, v) }
    const fu = fr(u / 2.9), fv = fr(v / 3.5); if (fu > .26 && fu < .74 && fv > .24 && fv < .78) { if (hash(floor(u / 2.9), floor(v / 3.5), s) < .19) return z < 34 && fr(v * 2.6) < .3 ? 60 : 255; return dark ? 0 : 8 }
    if (b.zone == 'C' && fu > .9 && z < 90) return base + 60; return base + litWall(wx, wz, v) } }
const QUAD = (a, b, c, d, m) => poly([a, b, c, d], m)
function blockBox(b, [x0, z0, x1, z1, y0, y1]) { const e = b.mats || (b.mats = [wall(b, 1, b.x0 - .6, 0), wall(b, 1, b.x1 + .6, 1), wall(b, 0, b.z0 - .6, 1), wall(b, 0, b.z1 + .6, 0)])
  const side = (xa, za, xb, zb_, ua, ub, m) => { const p = (x, y, z, u) => { const v = tocam(x, y, z); v[3] = u; v[4] = y; return v }; QUAD(p(xa, y0, za, ua), p(xb, y0, zb_, ub), p(xb, y1, zb_, ub), p(xa, y1, za, ua), m) }
  if (cam.x < x0) side(x0, z0, x0, z1, z0, z1, e[0]); if (cam.x > x1) side(x1, z0, x1, z1, z0, z1, e[1]); if (cam.z < z0) side(x0, z0, x1, z0, x0, x1, e[2]); if (cam.z > z1) side(x0, z1, x1, z1, x0, x1, e[3])
  if (cam.y > y1) QUAD(tocam(x0, y1, z0), tocam(x1, y1, z0), tocam(x1, y1, z1), tocam(x0, y1, z1), 26) }
const flat = (x, y, z, h = 0) => ({ p: [x, y, z], r: [cos(h), 0, -sin(h)], u: [0, 1, 0], f: [sin(h), 0, cos(h)] })
const view = (x, z, r, far) => { const dx = x - cam.x, dz = z - cam.z, f = dx * cam.s + dz * cam.c, l = abs(dx * cam.c - dz * cam.s); return f > -r && f < far * ZM && l < f * 135 / FL + r * 1.35 + 1 ? max(.1, f / ZM) : 0 }
const cube = (t, id, x0, y0, z0, x1, y1, z1) => [[t, id, [x0, y0, z0], [x1, y0, z0], [x1, y1, z0], [x0, y1, z0]], [t, id, [x0, y0, z1], [x1, y0, z1], [x1, y1, z1], [x0, y1, z1]], [t, id, [x0, y0, z0], [x0, y0, z1], [x0, y1, z1], [x0, y1, z0]], [t, id, [x1, y0, z0], [x1, y0, z1], [x1, y1, z1], [x1, y1, z0]], [t, id, [x0, y1, z0], [x1, y1, z0], [x1, y1, z1], [x0, y1, z1]]]
const LAMP = { on: [[0, 180, [-.07, 0, 0], [.07, 0, 0], [.05, 5.6, 0], [-.05, 5.6, 0]], [0, 181, [-.04, 5.5, 0], [.04, 5.6, 0], [.04, 5.85, 1.7], [-.04, 5.75, 1.7]], [255, 182, [-.32, 5.5, 1.4], [.32, 5.5, 1.4], [.32, 5.72, 1.4], [-.32, 5.72, 1.4]], [255, 182, [0, 5.5, 1.05], [0, 5.5, 1.85], [0, 5.74, 1.85], [0, 5.74, 1.05]]] }
LAMP.off = LAMP.on.map(f => f[0] == 255 ? [0, ...f.slice(1)] : f)
const TANK = [...cube(0, 190, -.15, 0, -.15, .15, 2.6, .15), ...cube(20, 191, -1.6, 2.6, -1.6, 1.6, 5.6, 1.6), [60, 192, [-1.8, 5.6, -1.8], [1.8, 5.6, -1.8], [0, 7, 0]], [60, 192, [1.8, 5.6, -1.8], [1.8, 5.6, 1.8], [0, 7, 0]], [60, 192, [1.8, 5.6, 1.8], [-1.8, 5.6, 1.8], [0, 7, 0]], [60, 192, [-1.8, 5.6, 1.8], [-1.8, 5.6, -1.8], [0, 7, 0]]]
const CARRIAGE = [...cube(0, 195, -1.5, .5, -9, 1.5, 3.4, 9)]; for (const s of [-1.52, 1.52]) for (let i = 0; i < 7; i++) CARRIAGE.push([255, 196, [s, 1.7, -8 + i * 2.35], [s, 1.7, -6.3 + i * 2.35], [s, 2.8, -6.3 + i * 2.35], [s, 2.8, -8 + i * 2.35]]); for (const s of [-9.03, 9.03]) CARRIAGE.push([255, 196, [-.9, 1.7, s], [.9, 1.7, s], [.9, 2.8, s], [-.9, 2.8, s]])
const train = clock => fr(clock / 34) * (SIZE + 420) - 210
function city(clock) { const L = []; for (const b of buildings) { const r = max(b.x1 - b.x0, b.z1 - b.z0) * .75, d = view((b.x0 + b.x1) / 2, (b.z0 + b.z1) / 2, r, b.h > 40 ? 300 : 190); if (d) L.push([d, b]) } L.sort((a, b) => a[0] - b[0]); let n = 0
  for (const [d, b] of L) { pid = d < 85 ? 200 + n++ % 50 : 0; b.tiers.forEach((t, i) => (i == 0 || d < 300) && blockBox(b, t)); if (b.tank && d < 80) { B = flat((b.x0 + b.x1) / 2 + 3, b.top, (b.z0 + b.z1) / 2); show(TANK) } if (b.spire) { const x = (b.x0 + b.x1) / 2, z = (b.z0 + b.z1) / 2, h = b.seed == 777 ? 26 : 12; B = flat(x, b.top, z, cam.a); show([[30, 0, [-1.6, 0, 0], [1.6, 0, 0], [0, h, 0]]]); const s = screen(x, b.top + h, z); if (s && fr(clock * .6) < .5) dot(s[0] - 1, s[1], s[2], 2, 255, 1) } } pid = 0
  for (const l of lamps) { const d = view(l.x, l.z, 2, 95); if (!d) continue; B = l.up ? flat(l.x, 0, l.z, l.a) : axes([l.x, .1, l.z], l.a, -(l.fall = min(1.5, (l.fall || 0) + .12))); show(l.on ? LAMP.on : LAMP.off) }
  // the El
  const ex = EL * PITCH; if (view(ex, clamp(cam.z, 0, SIZE), 40, 200) || abs(cam.x - ex) < 60) { for (const [x, z] of pillars) if (view(x, z, 1, 110)) { B = flat(x, 0, z); const w = .32; show([[0, 170, [-w, 0, -w], [w, 0, -w], [w, 6, -w], [-w, 6, -w]], [30, 170, [-w, 0, w], [w, 0, w], [w, 6, w], [-w, 6, w]], [30, 171, [w, 0, -w], [w, 0, w], [w, 6, w], [w, 6, -w]], [0, 171, [-w, 0, -w], [-w, 0, w], [-w, 6, w], [-w, 6, -w]]]) }
    const m = (u, v, z) => z < 60 ? fr(v / 1.5) < .4 ? 0 : abs(abs(u) - 1.7) < .5 ? 0 : 70 : 20, z0 = max(-13, floor((cam.z - 130) / 24) * 24); for (let z = z0; z < min(SIZE + 13, cam.z + 150); z += 24) { if (!view(ex, z + 12, 16, 150)) continue; const e = min(SIZE + 13, z + 24), p = (x, y, zz, v = zz) => { const c = tocam(x, y, zz); c[3] = x - ex; c[4] = v; return c }; pid = 172; QUAD(p(ex - 4.6, 6, z), p(ex + 4.6, 6, z), p(ex + 4.6, 6, e), p(ex - 4.6, 6, e), m); for (const s of [-4.6, 4.6]) { pid = s < 0 ? 173 : 174; QUAD(p(ex + s, 5.6, z), p(ex + s, 5.6, e), p(ex + s, 7.1, e), p(ex + s, 7.1, z), (u, v) => fr(v / 3) < .1 ? 120 : 12) } } pid = 0
    const tz = train(clock); for (let i = 0; i < 4; i++) { const z = tz - i * 19; if (z > -20 && z < SIZE + 20 && view(ex, z, 10, 180)) { B = flat(ex, 6.3, z); show(CARRIAGE, i) } } }
  for (const [x, z, h] of trees) { const d = view(x, z, 2, 75); if (!d) continue; B = flat(x, 0, z, cam.a); const w = h * .32; show([[0, 183, [-.14, 0, 0], [.14, 0, 0], [.1, h * .6, 0], [-.1, h * .6, 0]], [10, 184 + (x & 3), [-w, h * .55, 0], [-w * .7, h * .35, 0], [w * .6, h * .32, 0], [w, h * .6, 0], [w * .5, h * .95, 0], [-w * .3, h, 0]]]) }
  // the drawbridge, and rails along the canal
  const jx = JUMP * PITCH; if (view(jx, (CZ0 + CZ1) / 2, 20, 150)) for (const s of [0, 1]) { const a = s ? CZ1 + 1 : CZ0 - 1, e = s ? CZ1 - LEAF : CZ0 + LEAF, q = (x, y, z) => { const c = tocam(x, y, z); c[3] = x; c[4] = z; return c }, w = ROAD + .5; pid = 176 + s; QUAD(q(jx - w, 0, a), q(jx + w, 0, a), q(jx + w, RISE, e), q(jx - w, RISE, e), (u, v) => abs(u - jx) < .2 ? 230 : fr(v) < .12 ? 110 : 34); QUAD(q(jx - w, RISE - .7, e), q(jx + w, RISE - .7, e), q(jx + w, RISE, e), q(jx - w, RISE, e), (u) => fr(u / 2) < .5 ? RED : 255); pid = 0 }
  for (let i = 0; i <= NB; i++) for (const z of [CZ0, CZ1]) { const x = i * PITCH; if (deck(x, z) || i == JUMP || !view(x, z, 8, 90)) continue; B = flat(x, 0, z); show([[255, 178, [-7, .7, 0], [7, .7, 0], [7, 1.1, 0], [-7, 1.1, 0]], [0, 179, [-6.8, 0, 0], [-6.4, 0, 0], [-6.4, .7, 0], [-6.8, .7, 0]], [0, 179, [6.4, 0, 0], [6.8, 0, 0], [6.8, .7, 0], [6.4, .7, 0]]]) }
  for (const i of BRIDGE) for (const s of [-WALK, WALK]) { const x = i * PITCH + s; if (view(x, (CZ0 + CZ1) / 2, 16, 120)) { B = flat(x, 0, 0); show([[90, 175, [0, .9, CZ0], [0, .9, CZ1], [0, 1.2, CZ1], [0, 1.2, CZ0]], ...[0, 1, 2, 3, 4].map(n => { const z = CZ0 + n * (CZ1 - CZ0) / 4; return [90, 175, [0, 0, z - .12], [0, 0, z + .12], [0, .9, z + .12], [0, .9, z - .12]] })]) } } }
// rain-wet roads: each lamp drops a broken streak below its foot
function shine(clock) { for (const l of lamps) { if (!l.on || !l.up || !view(l.x, l.z, 2, 62)) continue; const hx = l.x + sin(l.a) * 1.6, hz = l.z + cos(l.a) * 1.6, a = screen(hx, 0, hz), b = screen(hx, 5.6, hz); if (!a || !b) continue; const n = min(Y - 1, 2 * a[1] - b[1]), w = max(1, 60 / a[2] | 0); for (let y = max(0, a[1] | 0); y < n; y++) { const h = hash(y, floor(clock * 9), l.x | 0); if (h < .35) continue; for (let x = floor(a[0] - w * h); x <= a[0] + w * h; x++) if (x >= 0 && x < X) { const i = y * X + x; if (wet[i]) gb[i] = max(gb[i], 215) } } } }
function rain(clock) { const n = 34; for (let i = 0; i < n; i++) { const s = hash(i, floor(clock * 14), 5), x = s * 276 - 10, y = hash(i, floor(clock * 14), 6) * 192, l = 5 + i % 6; for (let k = 0; k < l; k++) { const a = floor(x - k * .25), b = floor(y + k); if (a >= 0 && a < X && b < Y) tb[b * X + a] = PP } } }
