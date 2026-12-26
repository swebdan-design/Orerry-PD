// Eight bodies and six places to stand. Sizes and distances are squashed; the order, the gravity ranking and the air are real.
const n3 = (x, y, z, s) => { const c = floor(z), t = sm(z - c); return mix(noise(x + c * 17.3, y - c * 9.1, s), noise(x + (c + 1) * 17.3, y - (c + 1) * 9.1, s), t) }
const f3 = (p, k, s, n = 4) => { let v = 0, a = .5; for (let i = 0; i < n; i++) { v += n3(p[0] * k, p[1] * k, p[2] * k, s + i) * a; k *= 2.1; a *= .5 } return v }
// craters: bowls with a raised lip, scattered on a loose grid
const crater = (x, z, g, s) => { let v = 0; const a = floor(x / g), b = floor(z / g); for (let i = -1; i < 2; i++) for (let j = -1; j < 2; j++) { const q = h2(a + i, b + j, s); if (q < .35) continue; const r = g * (.14 + q * .28), d = hypot(x - (a + i + .2 + h2(a + i, b + j, s + 1) * .6) * g, z - (b + j + .2 + h2(a + i, b + j, s + 2) * .6) * g) / r; if (d < 1.5) v += r * .3 * (d < 1 ? d * d - .75 : .25 * (1.5 - d) * 2) } return v }
const lvl = (d, a, b) => sm(clamp((d - a) / (b - a), 0, 1))
const WORLDS = [
  { id: 'earth', name: 'Earth', pos: [3800, 0, -2200], R: 200, g: 9.8, air: 1, tint: [[1, 3, 7], [27, 29, 28], [31, 18, 6]], haze: 74, top: 6, seen: 700, lamp: [292, 96], notes: [57, 0, 64, 0, 60, 0, 67, 64, 57, 0, 69, 0, 60, 64, 0, 67], voice: 'sine',
    skin: p => { const l = f3(p, 2.1, 3, 5), c = f3([p[0], p[1] * 2.2, p[2]], 3.2, 40, 4); return c > .56 ? 250 : abs(p[1]) > .88 ? 240 : l > .49 ? 150 + (l - .49) * 300 : 62 }, sea: 0,
    h: (x, z) => { const c = 240 + noise(z / 130, 3, 5) * 120 + 90 * exp2(-(((z - 96) / 45) ** 2)); return (fbm(x / 170, z / 170, 7) - .2) * 74 * (1 - lvl(x, c - 110, c) * .8) - 40 * lvl(x, c - 30, c + 40) + 3 }, tone: 86, air_: 'Thin, cool and yours' },
  { id: 'moon', name: 'The Moon', pos: [4420, 90, -1840], R: 72, g: 1.62, air: 0, tint: [[2, 2, 3], [29, 29, 28], [31, 22, 8]], haze: 4, top: 0, seen: 1400, lamp: [-190, 170], notes: [81, 0, 0, 0, 76, 0, 0, 0, 84, 0, 0, 0, 0, 0, 79, 0], voice: 'bell',
    skin: p => { let v = 190 - (f3(p, 1.7, 11, 4) > .5 ? 80 : 0); const a = atan2(p[0], p[2]) * 5, b = p[1] * 5; return v + clamp(crater(a, b, 1.1, 5) * 900, -70, 60) },
    h: (x, z) => crater(x, z, 90, 3) + crater(x, z, 34, 9) * .8 + fbm(x / 260, z / 260, 4) * 50, tone: 168, sky: [['earth', [-.55, .42, .72], .11]], relic: [120, 60], tale: 'Someone left the bottom half of a ship' },
  { id: 'venus', name: 'Venus', pos: [2500, 60, 1300], R: 190, g: 8.9, air: 1.4, tint: [[5, 2, 1], [31, 26, 11], [31, 9, 3]], haze: 168, top: 120, seen: 150, lamp: [170, 190], notes: [45, 0, 0, 52, 0, 0, 57, 0, 45, 0, 0, 56, 0, 0, 52, 0], voice: 'reed',
    skin: p => 190 + sin(p[1] * 11 + f3(p, 2.4, 21, 4) * 9) * 42, h: (x, z) => { const a = floor(x / 120), b = floor(z / 120); let v = 0; for (let i = -1; i < 2; i++) for (let j = -1; j < 2; j++) { const d = hypot(x - (a + i + h2(a + i, b + j, 5)) * 120, z - (b + j + h2(a + i, b + j, 6)) * 120) / 48; if (d < 1) v = max(v, (1 - d ** 6) * 15) } return v + abs(fr(fbm(x / 90, z / 90, 8) * 5) - .5) * 5 }, tone: 104, relic: [-90, 90], tale: 'A probe. It lasted two hours, in 1982' },
  { id: 'mars', name: 'Mars', pos: [-1800, -120, -5200], R: 130, g: 3.7, air: .4, tint: [[6, 1, 1], [31, 22, 14], [15, 29, 31]], haze: 128, top: 40, seen: 620, lamp: [60, 330], notes: [50, 0, 53, 57, 0, 0, 62, 0, 50, 0, 57, 0, 53, 0, 0, 60], voice: 'pluck',
    skin: p => abs(p[1]) > .93 ? 250 : 120 + (f3(p, 2.3, 31, 5) - .5) * 260 - (abs(p[1] + .1 + sin(atan2(p[0], p[2]) * 2) * .06) < .035 && p[2] > 0 ? 80 : 0),
    h: (x, z) => { const m = fbm(x / 170, z / 170, 14), t = m * 9, s = floor(t) + sm(clamp((fr(t) - .35) / .3, 0, 1)); return s * 13 + fbm(x / 30, z / 30, 6, 2) * 4 }, tone: 110, relic: [-70, 140], tale: 'A rover, asleep under the dust' },
  { id: 'jupiter', name: 'Jupiter', pos: [-8200, 200, 2600], R: 620, gas: 1, tint: [[5, 2, 2], [31, 26, 20], [31, 11, 5]], notes: [33, 0, 0, 0, 40, 0, 0, 0, 33, 0, 0, 0, 45, 0, 43, 0], voice: 'reed',
    skin: p => { const e = hypot((atan2(p[0], p[2]) - .4) / .34, (p[1] + .36) / .13); if (e < 1) return -1; return 165 + sin(p[1] * 19 + (f3([p[0], p[1] * 5, p[2]], 2.2, 51, 4) - .5) * 5) * 62 } },
  { id: 'europa', name: 'Europa', pos: [-6750, 260, 2000], R: 78, g: 1.31, air: 0, tint: [[1, 3, 7], [28, 31, 31], [31, 10, 12]], haze: 6, top: 0, seen: 1300, lamp: [-240, -120], notes: [88, 0, 83, 0, 0, 79, 0, 0, 86, 0, 0, 0, 83, 0, 0, 76], voice: 'bell',
    skin: p => { const c = f3(p, 2.6, 61, 3), d = f3(p, 4.4, 65, 3); return abs(c - .45) < .012 || abs(d - .45) < .012 ? 60 : 225 + (c - .5) * 60 },
    h: (x, z) => { const a = abs(fbm(x / 210, z / 210, 21, 3) - .44), b = abs(fbm(x / 120, z / 120, 25, 3) - .42), r = (d, w, k) => d < w ? (1 - abs(d / w - .5) * 2) * k : 0; return r(a, .03, 9) + r(b, .025, 5) + fbm(x / 90, z / 90, 2, 2) * 7 }, tone: 205, sky: [['jupiter', [.5, .3, -.8], .42]], tale: 'Nobody has stood here. Those are the first' , relic: [-120, -30], none: 1 },
  { id: 'saturn', name: 'Saturn', pos: [1500, -300, 10500], R: 470, gas: 1, ring: [600, 1080], tint: [[4, 3, 2], [31, 28, 19], [31, 16, 8]], notes: [38, 0, 45, 0, 50, 0, 54, 0, 57, 0, 54, 0, 50, 0, 45, 0], voice: 'pluck', skin: p => 185 + sin(p[1] * 15 + f3(p, 1.2, 71, 2)) * 34 },
  { id: 'titan', name: 'Titan', pos: [-150, 40, 9500], R: 112, g: 1.35, air: 2, tint: [[4, 2, 4], [31, 23, 10], [12, 27, 31]], haze: 150, top: 96, seen: 300, sea: 0, lamp: [-90, 300], notes: [64, 0, 0, 71, 0, 69, 0, 0, 62, 0, 0, 0, 66, 0, 0, 57], voice: 'sine',
    skin: p => 200 + (f3(p, 1.6, 81, 3) - .5) * 50, h: (x, z) => (fbm(x / 140, z / 140, 33) - .43) * 60 + sin(x / 13 + noise(x / 60, z / 60, 3) * 5) * 1.6, tone: 96, relic: [100, 90], tale: 'A probe the size of a table. It came by parachute' }]
function exp2(v) { return Math.exp(v) }
const byId = id => WORLDS.find(w => w.id == id), LAND = WORLDS.filter(w => !w.gas)
// ground height, levelled where the ship comes down and where the lighthouse stands
function ground(w, x, z) { const a = lvl(hypot(x, z), 26, 95), [lx, lz] = w.lamp, b = lvl(hypot(x - lx, z - lz), 12, 48); let h = w.h(x, z); if (a < 1) h = mix(w.y0 ??= max(w.sea == null ? -1e9 : 3, w.h(0, 0)), h, a); if (b < 1) h = mix(w.y1 ??= max(w.sea == null ? -1e9 : 4, w.h(lx, lz)) + 1, h, b); return h }
const stand = (w, x, z) => { const h = ground(w, x, z); return w.sea != null ? max(h, w.sea - .5) : h }
const TW = 384, TH = 192
for (const w of WORLDS) { w.tex = new Int16Array(TW * TH); for (let y = 0; y < TH; y++) for (let x = 0; x < TW; x++) { const la = (y + .5) / TH * PI - PI / 2, lo = x / TW * TAU; w.tex[y * TW + x] = clamp(w.skin([sin(lo) * cos(la), sin(la), cos(lo) * cos(la)]), -1, 255) } }

// a lit ball, one ray a pixel. c is its centre from the eye, L points to the sun. far puts it behind everything
function globe(w, c, R, L, far = 0) { const { r, u, f } = cam, D = vec.dot, cx = D(c, r), cy = D(c, u), cz = D(c, f), d2 = D(c, c), d = sqrt(d2); if (cz < -R || d < R) return
  let x0 = 0, x1 = X - 1, y0 = 0, y1 = Y - 1; const wide = w.ring ? 0 : 1; if (wide && cz > R * 1.6) { const q = FL * R / cz * 1.3 + 4, sx = 128 + FL * cx / cz, sy = 96 - FL * cy / cz; if (q < 5.2) return dot(sx - 1, sy - 1, far ? 1e6 : cz, 2, 255); x0 = max(0, floor(sx - q)); x1 = min(X - 1, floor(sx + q)); y0 = max(0, floor(sy - q)); y1 = min(Y - 1, floor(sy + q)) }
  const k = d2 - R * R, id = far ? 0 : 1 + WORLDS.indexOf(w), rim = w.air ? R * 1.05 : 0
  for (let y = y0; y <= y1; y++) { const Yc = (95.5 - y) / FL; for (let x = x0; x <= x1; x++) { const Xc = (x - 127.5) / FL, a = Xc * Xc + Yc * Yc + 1, b = Xc * cx + Yc * cy + cz, e = b * b - a * k, i = y * X + x
    if (w.ring) { const dy = r[1] * Xc + u[1] * Yc + f[1], tilt = r[0] * Xc + u[0] * Yc + f[0], n = dy + tilt * .32, t = (c[1] + c[0] * .32) / n; if (t > 0 && 1 / t > zb[i]) { const px = tilt * t - c[0], py = dy * t - c[1], pz = (r[2] * Xc + u[2] * Yc + f[2]) * t - c[2], q = hypot(px, py, pz) / R * w.R; if (q > w.ring[0] && q < w.ring[1] && !(q > 880 && q < 915)) { const s = px * L[0] + py * L[1] + pz * L[2], sh = s < 0 && hypot(px - L[0] * s, py - L[1] * s, pz - L[2] * s) < R; const v = noise(q / 14, 1, 4) * 150 + 90; if (v > 128 || q > 640) { zb[i] = far ? 1e-7 : 1 / t; gb[i] = sh ? 0 : min(235, v); rd[i] = 0; ib[i] = 0 } } } }
    if (e < 0) { if (rim && b > 0) { const m = sqrt(max(0, d2 - b * b / a)); if (m < rim && !zb[i]) { const t = b / a, l = ((r[0] * Xc + u[0] * Yc + f[0]) * t - c[0]) * L[0] + ((r[1] * Xc + u[1] * Yc + f[1]) * t - c[1]) * L[1] + ((r[2] * Xc + u[2] * Yc + f[2]) * t - c[2]) * L[2]; if (l > -.1 * R) gb[i] = max(gb[i], 120 * (rim - m) / (rim - R) + 20) } } continue }
    const t = (b - sqrt(e)) / a; if (t < .3) continue; const z = far ? 1e-7 : 1 / t; if (z <= zb[i]) continue
    const nx = (Xc * t - cx) / R, ny = (Yc * t - cy) / R, nz = (t - cz) / R, wx = r[0] * nx + u[0] * ny + f[0] * nz, wy = r[1] * nx + u[1] * ny + f[1] * nz, wz = r[2] * nx + u[2] * ny + f[2] * nz, l = wx * L[0] + wy * L[1] + wz * L[2]
    const tx = floor((atan2(wx, wz) / TAU + 1) * TW) % TW, ty = clamp(floor((Math.asin(clamp(wy, -1, 1)) / PI + .5) * TH), 0, TH - 1), v = w.tex[ty * TW + tx], q = clamp(l * 1.5 + .17, .17, 1.15)
    let g = (v < 0 ? 200 : v) * q, h = 0; if (v < 0 && q > .35) h = 1; if (l < -.02 && w.id == 'earth' && v > 140 && v < 235 && h2(tx >> 1, ty >> 1, 9) > .82) g = 255
    zb[i] = z; gb[i] = min(255, g); rd[i] = h; ib[i] = id } } }

// ---- the sky behind everything
const STARS = Array.from({ length: 420 }, (_, i) => { const a = h2(i, 1, 1) * TAU, y = h2(i, 2, 1) * 2 - 1, r = sqrt(1 - y * y); return [r * cos(a), y, r * sin(a), h2(i, 3, 1)] })
const stars = (k = 1, sky = 0) => { for (const s of STARS) { if (s[3] > k) continue; const x = vec.dot(s, cam.r), y = vec.dot(s, cam.u), z = vec.dot(s, cam.f); if (z < .2 || sky && s[1] < .02) continue; dot(128 + FL * x / z, 96 - FL * y / z, 1e8, s[3] < .07 ? 2 : 1, 255) } }
const wipe = v => { zb.fill(0); ib.fill(0); rd.fill(0); gb.fill(v); tris = 0; pid = 0 }

// ---- the ground: five rings of squares, each coarser than the last
const NG = 20, GV = new Float32Array((NG + 3) ** 2)
let shadeFn; const LGT = vec.unit([-.55, .62, -.45])
function land(w, alt) { const t = w.tone, sea = w.sea, seed = WORLDS.indexOf(w)
  const grain = (u, v, z, l) => { if (l < -.5) { if (z > 260) return 34 + noise(u / 90, v / 40 + clock * .1, 3) * 26; const s = noise(u / 9 + clock * .3, v / 2.2, 3) + (z < 90 ? noise(u / 2, v / .7 + clock, 5) * .5 : .25); return s > 1.02 + z / 900 ? 255 : 14 + s * 40 } let q = t * l; if (z < 130) q += (noise(u / 2.3, v / 2.3, seed) - .5) * 46 * (1 - z / 130); if (z < 28) q += (h2(floor(u * 3), floor(v * 3), 2) > .93 ? 60 : 0); return clamp(q + (noise(u / 26, v / 26, seed + 3) - .5) * 40, 0, 232) }
  let hole = 0; for (const s of [4, 10, 28, 84, 260]) { if (s < 200 && s * NG * .5 < alt * .55) continue; const cx = floor(cam.x / s / 2) * 2, cz = floor(cam.z / s / 2) * 2, H = NG / 2, M = NG + 3
    for (let j = 0; j < M; j++) for (let i = 0; i < M; i++) GV[j * M + i] = ground(w, (cx - H - 1 + i) * s, (cz - H - 1 + j) * s)
    const V = (i, j) => { const x = (cx - H + i) * s, z = (cz - H + j) * s, h = GV[(j + 1) * M + i + 1], wetd = sea != null && h < sea, v = tocam(x, wetd ? sea : h, z); v[3] = x; v[4] = z; const nx = GV[(j + 1) * M + i] - GV[(j + 1) * M + i + 2], nz = GV[j * M + i + 1] - GV[(j + 2) * M + i + 1], n = vec.unit([nx, 2 * s, nz]); v[5] = wetd ? -1 : clamp(.25 + vec.dot(n, LGT) * 1.1, .12, 1.5); return v }
    const row = []; for (let j = 0; j <= NG; j++) for (let i = 0; i <= NG; i++) row.push(V(i, j)); const Q = (i, j) => row[j * (NG + 1) + i]
    for (let j = 0; j < NG; j++) for (let i = 0; i < NG; i++) { const x = (cx - H + i + .5) * s, z = (cz - H + j + .5) * s; if (max(abs(x - hole[0]), abs(z - hole[1])) + s / 2 < hole[2]) continue
      const a = Q(i, j), b = Q(i + 1, j), c = Q(i + 1, j + 1), d = Q(i, j + 1); if (a[2] < .3 && b[2] < .3 && c[2] < .3 && d[2] < .3) continue; const m = max(a[2], b[2], c[2], d[2]) * .7; if (min(a[0], b[0], c[0], d[0]) > m || max(a[0], b[0], c[0], d[0]) < -m || max(a[1], b[1], c[1], d[1]) < -m) continue; poly([a, b, c], grain); poly([a, c, d], grain) }
    hole = [cx * s, cz * s, (H - 1) * s] } }
let clock = 0
