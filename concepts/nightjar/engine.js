// Nightjar concept renderer. Draws 256x192 frames in software within Nintendo DS limits:
// flat polygons, one small wall texture, one fog table, 15-bit colour. No DOM access in this file.
const DS = (() => {
  const hex = h => [1, 3, 5].map(i => parseInt(h.slice(i, i + 2), 16));
  const mix = (a, b, t) => [a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, a[2] + (b[2] - a[2]) * t];
  const clamp = (v, a, b) => v < a ? a : v > b ? b : v;
  const NIGHTS = [
    ['Ember', '#140405', '#a81c10', '#0b0304', '#e0451c', '#ffd9b0', '#ffb347'],
    ['East River', '#050a24', '#2450a8', '#04081a', '#3f86e0', '#eaf4ff', '#ffe08a'],
    ['Verdigris', '#03181c', '#1c8a86', '#031012', '#3cc4a8', '#f6ffe8', '#ffc766'],
    ['Brass', '#1c1004', '#c07818', '#140b04', '#f0ac38', '#fff4cc', '#fff0a0'],
    ['Newsprint', '#0c0c0e', '#8c8c90', '#08080a', '#c8c8cc', '#ffffff', '#ffffff'],
    ['Cherry Walk', '#1c0618', '#c04878', '#12040f', '#f088a8', '#fff0f4', '#ffd0a0'],
    ['Ink', '#101010', '#dcdcdc', '#000000', '#484848', '#ffffff', '#ffffff'],
  ].map(([name, ...c]) => { const [sky, fog, wall, glow, moon, win] = c.map(hex); return { name, sky, fog, wall, glow, moon, win }; });

  const screen = (w = 256, h = 192) => ({ w, h, px: new Uint8ClampedArray(w * h * 4).fill(255), z: new Float32Array(w * h), id: new Uint8Array(w * h) });
  const q = v => { v = v < 0 ? 0 : v > 255 ? 31 : v >> 3; return v << 3 | v >> 2; };       // 5 bits a channel
  const BAYER = [0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5];
  const put = (s, x, y, c) => { x |= 0; y |= 0; if (x < 0 || y < 0 || x >= s.w || y >= s.h) return; const i = (y * s.w + x) * 4; s.px[i] = q(c[0]); s.px[i + 1] = q(c[1]); s.px[i + 2] = q(c[2]); };
  const blend = (s, x, y, c, a) => { x |= 0; y |= 0; if (x < 0 || y < 0 || x >= s.w || y >= s.h) return; const i = (y * s.w + x) * 4; for (let k = 0; k < 3; k++) s.px[i + k] = q(s.px[i + k] + (c[k] - s.px[i + k]) * a); };

  // ---- 32x32 wall textures: 0 stone, 1 pier, 2 lit window, 3 dark window, 4 lights up when the music swells
  const TEX = new Uint8Array(1024), GLASS = new Uint8Array(1024);
  { let r = 7; const rnd = () => (r = (r * 1103515245 + 12345) & 0x7fffffff) / 0x7fffffff, w = () => { const v = rnd(); return v < .17 ? 2 : v < .4 ? 4 : 3; };
    for (let y = 0; y < 32; y++) for (let x = 0; x < 32; x++) { TEX[y * 32 + x] = x % 8 < 2 ? 1 : 0; GLASS[y * 32 + x] = y % 4 === 0 ? 1 : 3; }
    for (let y = 1; y < 32; y += 4) for (let x = 3; x < 32; x += 8) for (const o of [0, 2]) { const v = w(); for (let j = 0; j < 2; j++) { TEX[(y + j) * 32 + x + o] = v; TEX[(y + j) * 32 + x + o + 1] = o ? 0 : v; } }
    for (let y = 1; y < 32; y += 4) for (let x = 0; x < 32; x += 4) { const v = w(); if (v !== 3) for (let i = 0; i < 3; i++) GLASS[(y + 1) * 32 + x + i] = v; } }

  // ---- buildings: stacks of frusta [sides, rx0, rz0, rx1, rz1, y0, y1, material, dx, dz]
  // materials: 0 masonry, 1 trim, 2 lantern, 7 glass curtain wall
  const tank = (h, w, d) => [[4, 2.2, 2.2, 2.2, 2.2, h, h + 3, 1, w * .35, d * .3], [8, 2.8, 2.8, 2.8, 2.8, h + 3, h + 8, 1, w * .35, d * .3], [8, 3.1, 3.1, 0, 0, h + 8, h + 11, 1, w * .35, d * .3]];
  const B = (rx, rz, y0, y1, m = 0, k = 1) => [4, rx, rz, rx * k, rz * k, y0, y1, m];
  const PARTS = {
    'Wedding-cake setback': (h, w, d) => [B(w, d, 0, h * .5), B(w * .78, d * .78, h * .5, h * .74), B(w * .52, d * .54, h * .74, h * .93), B(w * .3, d * .3, h * .93, h, 1)],
    'Water-tower walk-up': (h, w, d) => [B(w, d, 0, h * .96), B(w * 1.06, d * 1.06, h * .96, h, 1), ...tank(h, w, d)],
    'Glass slab': (h, w, d) => [B(w * .95, d * .95, 0, h, 7), [4, w * .2, d * .5, w * .2, d * .5, h, h + 5, 1, w * .72, 0]],
    'Twin-peak apartments': (h, w, d) => [B(w, d, 0, h * .66), ...[-1, 1].flatMap(s => [[4, w * .3, d * .5, w * .3, d * .5, h * .66, h * .92, 0, s * w * .62, 0], [4, w * .2, d * .3, w * .08, d * .12, h * .92, h * 1.06, 2, s * w * .62, 0]])],
    'Empire tower': () => [B(17, 13, 0, 34), B(13, 10, 34, 128), B(10, 8, 128, 146), B(6, 6, 146, 158, 1), [8, 3, 3, 2.6, 2.6, 158, 172, 2], [4, .9, .9, 0, 0, 172, 200, 1]],
    'Chrome crown': () => [B(13, 13, 0, 50), B(9.5, 9.5, 50, 112), B(9.5, 9.5, 112, 122, 2, .82), B(7.8, 7.8, 122, 131, 1, .74), B(5.8, 5.8, 131, 139, 2, .66), B(3.8, 3.8, 139, 148, 1, .35), B(1.3, 1.3, 148, 180, 1, 0)],
    'Wedge': () => [[3, 11, 15, 11, 15, 0, 58, 0], [3, 12, 16.4, 12, 16.4, 58, 62, 1]],
  };
  const KIT = Object.values(PARTS), box1 = (h, w, d) => [B(w * .92, d * .92, 0, h * .97)], far2 = (h, w, d) => [B(w, d, 0, h * .66), B(w * .6, d * .6, h * .66, h)];
  const unit = {}; for (const n of [3, 4, 8]) unit[n] = Array.from({ length: n }, (_, i) => { const a = (i + .5) / n * Math.PI * 2, k = 1 / Math.cos(Math.PI / n); return [Math.cos(a) * k, Math.sin(a) * k]; });

  const SIGNS = [];                                                          // filled with lettering by ui.js

  // ---- the Nightjar: a black bat-winged jet. Built from wing stations [x, leading edge z, trailing edge z]; nose is +z
  const JET = (() => {
    const f = [], W = [[0, 3.6, -6.4], [1.5, 4, -3.5], [2.7, 4.6, -5.6], [3.8, 5, -2.9], [5.1, 5, -2.5], [6.5, 4.6, -5], [7.6, 3.9, -2.2], [9, 2.5, -1.7], [10.2, .3, -2.9], [10.9, -4.9, -5]];
    const y = x => .35 - x * x * .012;
    for (const s of [-1, 1]) {
      for (let i = 0; i < W.length - 1; i++) { const [a, l, t] = W[i], [b, m, u] = W[i + 1]; f.push([i % 2 ? 3 : 4, [s * a, y(a), l], [s * b, y(b), m], [s * b, y(b), u], [s * a, y(a), t]]); }
      f.push([3, [s * .5, .3, 3.4], [s * 1.25, .1, 8.4], [s * 1.9, .3, 3.9]], [4, [s * .5, .3, 3.4], [s * 1.25, .1, 8.4], [s * 1.2, 1, 3]]);        // twin prongs
      f.push([5, [s * 1.7, .5, .6], [s * 2.9, .5, .6], [s * 2.9, 1.3, -1.2], [s * 1.7, 1.3, -1.2]], [3, [s * 1.7, 1.3, -1.2], [s * 2.9, 1.3, -1.2], [s * 2.6, .6, -4.8], [s * 2, .6, -4.8]], [4, [s * 2.9, .5, .6], [s * 2.9, 1.3, -1.2], [s * 2.6, .6, -4.8]]); // engines
    }
    const R = [[4.6, .3, .25, .4], [2.6, 1.05, .9, .45], [.2, 1.25, 1.45, .5], [-3, .8, 1, .5], [-6.6, .15, .25, .4]].map(([z, w, h, b]) => [[-w, b, z], [-w * .5, b + h, z], [w * .5, b + h, z], [w, b, z]]);
    for (let k = 0; k < 4; k++) for (let i = 0; i < 3; i++) f.push([k === 1 ? 6 : i === 1 ? 5 : 3, R[k][i], R[k][i + 1], R[k + 1][i + 1], R[k + 1][i]]);
    return f;
  })();

  // ---- the island: wide avenues, short cross streets, rivers either side, looping north for ever
  const hash = (x, z, k) => { let n = Math.imul(x, 374761393) + Math.imul(z, 668265263) + Math.imul(k, 1274126177) | 0; n = Math.imul(n ^ n >>> 13, 1274126177); return ((n ^ n >>> 16) >>> 0) / 4294967296; };
  const AVE = 100, ST = 50, LOOP = 56, mod = (a, n) => (a % n + n) % n;
  const RIVER = [[-11, -7], [7, 11]], PARK = [-2, 2, 34, 46], BRIDGE = 2;
  const zone = (cx, cz) => { const z = mod(cz, LOOP); if (cx >= -11 && cx < -7 || cx >= 7 && cx < 11) return 'river'; if (cx < -11 || cx >= 11) return 'borough'; if (cx >= PARK[0] && cx < PARK[1] && z >= PARK[2] && z < PARK[3]) return 'park'; return z < 9 ? 'downtown' : z < 16 ? 'village' : z < 34 ? 'midtown' : 'uptown'; };
  const SIGHTS = { '-1,18': 4, '1,24': 5, '0,14': 6 };
  const lots = (cx, cz, o) => {                                                  // buildings on one block: [x, z, rx, rz, height, type]
    const n = zone(cx, cz), z = mod(cz, LOOP), X = (cx + .5) * AVE, Z = (cz + .5) * ST; if (n === 'river' || n === 'park') return [];
    const s = SIGHTS[cx + ',' + z]; if (s) return [[X, Z, s === 4 ? 17 : 13, s === 6 ? 15 : 13, (s === 4 ? 158 : s === 5 ? 148 : 62), s]];
    const out = [], tall = { downtown: 105, village: 26, midtown: 118, uptown: 48, borough: 20 }[n], base = { downtown: 34, village: 14, midtown: 38, uptown: 26, borough: 9 }[n];
    for (const k of [0, 1]) {
      if (hash(cx * 2 + k, z, 1) > o.density) continue;
      const r = hash(cx * 2 + k, z, 2), h = (base + r * r * tall) * o.height, edge = PARK[2] - 1 <= z && z <= PARK[3] && (cx === -3 || cx === 2);
      const t = edge && h < 90 ? 3 : h < 46 ? 1 : hash(cx, z, 5 + k) < .34 ? 2 : 0;
      out.push([X + (k ? 16 : -16), Z, 12.5 + hash(cx, z, 3 + k) * 2.5, 12 + hash(cx, z, 7 + k) * 2, h, t]);
    }
    return out;
  };

  // ---- 3D pipeline
  function pipeline(s, cam, N, o) {
    const cy = Math.cos(cam.yaw), sy = Math.sin(cam.yaw), cp = Math.cos(cam.pitch), sp = Math.sin(cam.pitch), cr = Math.cos(cam.roll || 0), sr = Math.sin(cam.roll || 0);
    let idNow = 0; const F = cam.f, X = s.w / 2, Y = s.h / 2, NEAR = 2.5, st = { polys: 0, verts: 0 }, fogFar = o.fogFar || 1e9;
    const view = (x, y, z) => { x -= cam.x; y -= cam.y; z -= cam.z; const a = x * cy - z * sy, b = x * sy + z * cy, c = y * cp - b * sp, d = y * sp + b * cp; return [a * cr + c * sr, c * cr - a * sr, d]; };
    // pts: [x,y,z,u,v,light]; mat 0 wall, 1 trim, 2 lantern, 3+ flat colour passed in col
    function poly(pts, mat, shade, col, two) {
      const v = [];
      for (let i = 0; i < pts.length; i++) { const a = pts[i], b = pts[(i + 1) % pts.length]; if (a[2] >= NEAR) v.push(a); if (a[2] >= NEAR !== b[2] >= NEAR) { const t = (NEAR - a[2]) / (b[2] - a[2]); v.push(a.map((n, k) => n + (b[k] - n) * t)); } }
      if (v.length < 3) return;
      const p = v.map(a => { const w = 1 / a[2]; return [X + a[0] * F * w, Y - a[1] * F * w, w, a[3] * w, a[4] * w, a[5] * w]; });
      let area = 0, x0 = 1e9, x1 = -1e9, y0 = 1e9, y1 = -1e9;
      for (let i = 0; i < p.length; i++) { const a = p[i], b = p[(i + 1) % p.length]; area += a[0] * b[1] - b[0] * a[1]; x0 = Math.min(x0, a[0]); x1 = Math.max(x1, a[0]); y0 = Math.min(y0, a[1]); y1 = Math.max(y1, a[1]); }
      if (!two && area <= 0 || x1 < 0 || y1 < 0 || x0 >= s.w || y0 >= s.h) return;
      st.polys++; st.verts += p.length; idNow = two === 2 ? 1 : 0;
      for (let i = 1; i < p.length - 1; i++) tri(p[0], p[i], p[i + 1], mat, shade, col);
    }
    function tri(a, b, c, mat, sh, col) {
      const d = (b[0] - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (b[1] - a[1]); if (Math.abs(d) < 1e-6) return;
      const ys = Math.max(0, Math.ceil(Math.min(a[1], b[1], c[1]) - .5)), ye = Math.min(s.h - 1, Math.floor(Math.max(a[1], b[1], c[1]) - .5));
      const E = [[a, b], [b, c], [c, a]];
      for (let y = ys; y <= ye; y++) {
        const Yc = y + .5; let l = 1e9, r = -1e9;
        for (const [m, n] of E) if (m[1] <= Yc !== n[1] <= Yc) { const x = m[0] + (Yc - m[1]) / (n[1] - m[1]) * (n[0] - m[0]); if (x < l) l = x; if (x > r) r = x; }
        const xs = Math.max(0, Math.ceil(l - .5)), xe = Math.min(s.w - 1, Math.ceil(r - .5) - 1);
        for (let x = xs; x <= xe; x++) {
          const px = x + .5 - a[0], py = Yc - a[1], w1 = (px * (c[1] - a[1]) - (c[0] - a[0]) * py) / d, w2 = ((b[0] - a[0]) * py - px * (b[1] - a[1])) / d, w0 = 1 - w1 - w2;
          const iz = a[2] * w0 + b[2] * w1 + c[2] * w2, i = y * s.w + x; if (iz <= s.z[i]) continue; s.z[i] = iz; s.id[i] = idNow;
          const z = 1 / iz, L = (a[5] * w0 + b[5] * w1 + c[5] * w2) * z; let R, G, B, fg = Math.min(31, z / fogFar * 32 | 0) / 31; fg = fg * (2 - fg) * (o.fogMax || 1);
          if (mat === 10) {                                                  // shopfront: lit panes, pillars and a coloured fascia
            const u = mod((a[3] * w0 + b[3] * w1 + c[3] * w2) * z, 9), v = -(a[4] * w0 + b[4] * w1 + c[4] * w2) * z, lit = v < 4.6 && v > .7 && u > .9 && mod(u, 2.7) > .35, band = v > 5 && v < 6.6, e = lit ? N.win : band ? col : N.wall;
            R = e[0]; G = e[1]; B = e[2]; if (lit || band) fg *= .4; if (lit && v < 2.2 && mod(u * 3 | 0, 3) === 1) { R *= .45; G *= .4; B *= .4; }
          } else if (mat === 11) {                                           // neon blade sign, lettered from the bitmap font
            const u = (a[3] * w0 + b[3] * w1 + c[3] * w2) * z, v = (a[4] * w0 + b[4] * w1 + c[4] * w2) * z, w = SIGNS[sh], n = w.length, on = u < .09 || u > .91 || v < .03 || v > .97 || w[Math.floor((v - .04) / .92 * n)]?.[Math.floor(mod((v - .04) / .92 * n, 1) * 9 - 1)]?.[Math.floor(u * 7 - 1)], e = on ? col : N.wall; R = e[0]; G = e[1]; B = e[2]; if (on) fg *= .3;
          } else if (mat === 12 || mat === 13) {                             // road: kerbs, lane dashes, crossings, wet shine
            const u = (a[3] * w0 + b[3] * w1 + c[3] * w2) * z, v = (a[4] * w0 + b[4] * w1 + c[4] * w2) * z, half = mat === 12 ? 19 : 11, x = (u - .5) * 2 * half, ax = Math.abs(x), kerb = mat === 12 ? 12.5 : 7, m = mod(v, mat === 12 ? ST : AVE), edge = mat === 12 ? 9 : 18;
            let k = ax > kerb ? .3 : ax > kerb - .5 ? .5 : .1; if (ax < kerb - 1) { if (Math.abs(m - edge) < 1.3 || Math.abs(m - (mat === 12 ? ST : AVE) + edge) < 1.3) k = mod(x, 2.4) < 1.3 ? .85 : .12; else if (z < 260 && m > edge + 3 && m < (mat === 12 ? ST : AVE) - edge - 3 && (mat === 12 ? Math.abs(ax - 4.1) < .22 && mod(v, 7) < 3.5 : ax < .25)) k = .75; else if (hash(x * .7 | 0, v * .35 | 0, 6) > .9) k = .26; }
            const far = z > 150 && mat === 12 && ax < 7 && ax > 1 && mod(x > 0 ? v - o.t * 16 : v + o.t * 19, 13) < 2.6, e = far ? x > 0 ? N.glow : N.moon : N.fog; if (far) { k = 1; fg *= .4; }
            R = N.wall[0] + (e[0] - N.wall[0]) * k; G = N.wall[1] + (e[1] - N.wall[1]) * k; B = N.wall[2] + (e[2] - N.wall[2]) * k;
          } else if (mat === 9) {                                                   // avenue: headlights one way, tail lights the other
            const u = (a[3] * w0 + b[3] * w1 + c[3] * w2) * z, v = (a[4] * w0 + b[4] * w1 + c[4] * w2) * z, near = u < .5, p = mod(near ? v + o.t * 9 : v - o.t * 7, 7), on = p < 1.6 && Math.abs(near ? u - .26 : u - .74) < .13;
            const e = on ? near ? N.moon : N.glow : N.wall; R = e[0]; G = e[1]; B = e[2]; if (on) fg *= .5;
          } else if (mat === 8) {                                            // water: moonlit glints
            const u = (a[3] * w0 + b[3] * w1 + c[3] * w2) * z, v = (a[4] * w0 + b[4] * w1 + c[4] * w2) * z, g = hash(u | 0, (v + o.t * .8) | 0, 4) > .86 ? .55 : .16;
            R = N.sky[0] + (N.moon[0] - N.sky[0]) * g; G = N.sky[1] + (N.moon[1] - N.sky[1]) * g; B = N.sky[2] + (N.moon[2] - N.sky[2]) * g;
          } else if (mat === 0 || mat === 7) {
            const u = (a[3] * w0 + b[3] * w1 + c[3] * w2) * z, v = (a[4] * w0 + b[4] * w1 + c[4] * w2) * z, t = (mat ? GLASS : TEX)[(v & 31) * 32 + (u & 31)];
            if ((t === 2 || t === 4 && o.swell > .3) && z < fogFar * .75) { R = N.win[0]; G = N.win[1]; B = N.win[2]; fg *= .45; }
            else { const k = L * .75 + sh * .3 + (t === 1 ? .1 : t > 2 ? -.05 : 0) + (mat ? .06 : 0); R = N.wall[0] + (N.glow[0] - N.wall[0]) * k; G = N.wall[1] + (N.glow[1] - N.wall[1]) * k; B = N.wall[2] + (N.glow[2] - N.wall[2]) * k; }
          } else if (mat === 2) { R = N.win[0]; G = N.win[1]; B = N.win[2]; fg *= .5; }
          else { const m = col || N.moon, k = col ? sh : sh * .55 + L * .2; const w = col ? [0, 0, 0] : N.wall; R = w[0] + (m[0] - w[0]) * k; G = w[1] + (m[1] - w[1]) * k; B = w[2] + (m[2] - w[2]) * k; }
          const j = i * 4; s.px[j] = q(R + (N.fog[0] - R) * fg); s.px[j + 1] = q(G + (N.fog[1] - G) * fg); s.px[j + 2] = q(B + (N.fog[2] - B) * fg);
        }
      }
    }
    const glowAt = y => clamp(1 - y / 75, 0, 1) ** 2;
    function frustum(ox, oz, g) {
      const [n, a, b, c, d, y0, y1, m, dx = 0, dz = 0, col = null] = g; ox += dx; oz += dz; const U = unit[n], S = U.map(([x, z]) => [ox + x * a, oz + z * b, ox + x * c, oz + z * d]), l0 = glowAt(y0), l1 = glowAt(y1), v0 = -y0 * .9, v1 = -y1 * .9;
      for (let i = 0; i < n; i++) {
        const A = S[i], B = S[(i + 1) % n], mx = Math.cos((i + 1) / n * Math.PI * 2), mz = Math.sin((i + 1) / n * Math.PI * 2);
        const wx = (A[0] + B[0]) / 2 - cam.x, wz = (A[1] + B[1]) / 2 - cam.z; if (c === a && wx * mx + wz * mz >= 0) continue;
        const sh = clamp(mx * -.7 + mz * .55, 0, 1), wide = Math.hypot(A[0] - B[0], A[1] - B[1]) * 1.2;
        const P = [[A[0], y0, A[1], 0, v0, l0], [A[2], y1, A[3], 0, v1, l1], [B[2], y1, B[3], wide, v1, l1], [B[0], y0, B[1], wide, v0, l0]];
        poly(P.map(p => [...view(p[0], p[1], p[2]), p[3], p[4], p[5]]), m, col && m === 3 ? .5 + sh * .4 : sh, col, true);
      }
      if (c > 0 && cam.y > y1) poly(S.map(p => [...view(p[2], y1, p[3]), 0, 0, 0]), col && m === 3 ? 3 : 1, col && m === 3 ? 1 : .16, m === 3 ? col : null, true);
    }
    function craft(c, scale = 1, tint) {
      const Cy = Math.cos(c.yaw), Sy = Math.sin(c.yaw), Cp = Math.cos(c.pitch), Sp = Math.sin(c.pitch), Cr = Math.cos(c.roll), Sr = Math.sin(c.roll);
      const W = p => { const x = p[0] * Cr - p[1] * Sr, y = p[0] * Sr + p[1] * Cr, z = p[2], Y = y * Cp + z * Sp, Z = z * Cp - y * Sp; return [c.x + (x * Cy + Z * Sy) * scale, c.y + Y * scale, c.z + (Z * Cy - x * Sy) * scale]; };
      const cols = { 3: tint || [44, 46, 58], 4: tint ? mix(tint, [0, 0, 0], .3) : [30, 31, 41], 5: tint ? mix(tint, [0, 0, 0], .5) : [66, 68, 84], 6: N.win };
      for (const [m, ...pts] of JET) {
        const w = pts.map(W), e = [0, 1, 2].map(k => w[1][k] - w[0][k]), g = [0, 1, 2].map(k => w[2][k] - w[0][k]);
        let n = [e[1] * g[2] - e[2] * g[1], e[2] * g[0] - e[0] * g[2], e[0] * g[1] - e[1] * g[0]]; const len = Math.hypot(...n) || 1; if (n[1] < 0) n = n.map(v => -v);
        poly(w.map(p => [...view(...p), 0, 0, 0]), 3, clamp(.42 + (n[1] * .5 - n[0] * .3) / len * 1.05, .22, 1), cols[m], 2);
      }
      return W;
    }
    const project = (x, y, z) => { const v = view(x, y, z); return v[2] < NEAR ? null : [X + v[0] * F / v[2], Y - v[1] * F / v[2], v[2]]; };
    // flat ground strip between x0..x1, z0..z1
    const ground = (x0, x1, z0, z1, m, us, vs, y = 0) => poly([[x0, z0], [x0, z1], [x1, z1], [x1, z0]].map(([x, z]) => [...view(x, y, z), (x - x0) / us, z / vs, 0]), m, .1, null, true);
    const bar = (a, b, r) => poly([[a[0], a[1] - r, a[2]], [a[0], a[1] + r, a[2]], [b[0], b[1] + r, b[2]], [b[0], b[1] - r, b[2]]].map(p => [...view(...p), 0, 0, 0]), 1, .5, null, true);
    const quad = (pts, m, sh, col) => poly(pts.map(([x, y, z, u = 0, v = 0]) => [...view(x, y, z), u, v, 0]), m, sh, col, true);
    // sprite: a w x h world-size block standing at x, y, z, hidden behind anything nearer
    const sprite = (x, y, z, w, h, c, a = 1) => { const p = project(x, y, z); if (!p) return; const k = F / p[2], X0 = Math.round(p[0] - w * k / 2), X1 = Math.max(X0 + 1, Math.round(p[0] + w * k / 2)), Y1 = Math.round(p[1]), Y0 = Math.min(Y1 - 1, Math.round(p[1] - h * k)), iz = 1 / p[2];
      for (let j = Math.max(0, Y0); j < Math.min(s.h, Y1); j++) for (let i = Math.max(0, X0); i < Math.min(s.w, X1); i++) if (iz > s.z[j * s.w + i]) { if (a === 1) { put(s, i, j, c); } else if ((i + j) & 1) blend(s, i, j, c, a); } };
    return { frustum, craft, project, ground, bar, quad, sprite, st };
  }

  // ---- sky: per-scanline gradient (HBlank), deco sunburst and stepped moon (one 2D layer), cloud bars (sprites)
  const MOON = 0;
  function sky(s, cam, N) {
    const hz = s.h / 2 + Math.tan(cam.pitch) * cam.f, dy = ((MOON - cam.yaw + Math.PI) % (Math.PI * 2) + Math.PI * 2) % (Math.PI * 2) - Math.PI;
    const seen = Math.abs(dy) < 1.35, mx = s.w / 2 + Math.tan(clamp(dy, -1.35, 1.35)) * cam.f, my = hz - s.h * .2, R = s.h * .098;
    for (let y = 0; y < s.h; y++) {
      const up = (hz - y) / (s.h * .85), g = up > 0 ? clamp(1 - up, 0, 1) ** 1.5 : clamp(1 + up * .9, .35, 1), base = up > 0 ? mix(N.sky, N.fog, Math.floor(g * 14) / 14) : mix(N.wall, mix(N.fog, N.glow, .35), g);
      for (let x = 0; x < s.w; x++) {
        let c = base; const d = Math.hypot(x - mx, y - my);
        if (up > 0 && seen) {
          if (d < R) c = N.moon;
          else if (d < R + 2) c = mix(N.fog, N.sky, .3);
          else { const ring = d < R * 1.45 ? .5 : d < R * 1.9 ? .3 : d < R * 2.4 ? .16 : 0, a = Math.atan2(y - my, x - mx) / Math.PI * 16, ray = (Math.floor(a + 32) & 1) ? .2 * clamp(1 - d / (s.w * .72), 0, 1) : 0, k = ring + ray; if (k > 0) c = mix(base, mix(N.glow, N.moon, ring), k); }
        }
        const b = (BAYER[(y & 3) * 4 + (x & 3)] - 7.5) * .45, i = (y * s.w + x) * 4;
        s.px[i] = q(c[0] + b); s.px[i + 1] = q(c[1] + b); s.px[i + 2] = q(c[2] + b);
      }
    }
    for (let i = 0; i < 16; i++) { // streamline clouds
      const b = ((i * .3927 + .2 - cam.yaw + Math.PI) % (Math.PI * 2) + Math.PI * 2) % (Math.PI * 2) - Math.PI; if (Math.abs(b) > 1) continue;
      const x = s.w / 2 + Math.tan(b) * cam.f, y = hz - s.h * (.14 + hash(i, 3, 9) * .42), w = 26 + hash(i, 1, 9) * 40;
      for (let k = 0; k < 3; k++) for (let j = 0; j < w - k * 9; j++) { blend(s, x + j + k * 12, y + k * 4, N.glow, .3); blend(s, x + j + k * 12, y + k * 4 + 1, N.sky, .4); }
    }
    s.z.fill(0); s.id.fill(0);
  }

  function rain(s, N, amount, t) {
    const n = amount * 70 | 0, c = mix(N.fog, N.moon, .6);
    for (let i = 0; i < n; i++) { const v = 150 + hash(i, 2, 7) * 130, y = (hash(i, 1, 7) * 230 + t * v) % 230 - 20, x = (hash(i, 3, 7) * 290 - y * .16 + 290) % 290; for (let k = 0; k < 9; k++) blend(s, x - k * .16, y + k, c, .34); }
  }

  // view: {x,y,z,yaw,pitch,roll,f, craft:[...], boost}
  function world(s, cam, N, o, crafts, t) {
    sky(s, cam, N);
    const fogFar = 640 - o.fog * 320, P = pipeline(s, cam, N, { fogFar, t, swell: o.swell || 0 }), sy = Math.sin(cam.yaw), cy = Math.cos(cam.yaw), list = [];
    const cx = Math.floor(cam.x / AVE), cz = Math.floor(cam.z / ST), Rx = Math.ceil(fogFar / AVE), Rz = Math.ceil(fogFar / ST), z0 = cam.z - fogFar, z1 = cam.z + fogFar, tan = s.w / 2 / cam.f;
    const see = (x, z, r) => { const dx = x - cam.x, dz = z - cam.z, f = dx * sy + dz * cy; return f > -r && f < fogFar && Math.abs(dx * cy - dz * sy) < Math.max(f, 0) * tan + r + 8 ? f : -1; };
    for (const [a, b] of RIVER) P.ground(a * AVE, b * AVE, z0, z1, 8, 7, 3);
    const low = cam.y < 95, near = 230;
    for (let j = cz - 5; j <= cz + 6; j++) if (low) P.quad([[-700, .2, j * ST - 11, 0, -700], [700, .2, j * ST - 11, 0, 700], [700, .2, j * ST + 11, 1, 700], [-700, .2, j * ST + 11, 1, -700]], 13, .1);
    for (let i = cx - 4; i <= cx + 5; i++) if (i > -7 && i < 7) P.quad([[i * AVE - 19, .4, z0, 0, z0], [i * AVE - 19, .4, z1, 0, z1], [i * AVE + 19, .4, z1, 1, z1], [i * AVE + 19, .4, z0, 1, z0]], 12, .1);
    if (low) for (let i = cx - 1; i <= cx + 2; i++) if (i > -7 && i < 7) {
      const X = i * AVE;
      for (const d of [-1, 1]) for (let k = -6; k <= 6; k++) {              // traffic: yellow cabs and dark sedans in both directions
        const sp = d < 0 ? -19 : 16, slot = Math.floor((cam.z - t * sp) / 34) + k, Z = slot * 34 + t * sp + hash(slot, i, 11) * 16, lane = X + d * (hash(slot, i, 12) < .5 ? 2.2 : 6.4); if (hash(slot, i + d * 9, 13) < .25 || see(lane, Z, 6) < 0 || Math.abs(Z - cam.z) > near || o.actor && Math.hypot(lane - cam.x, Z - cam.z) < 15) continue;
        const cab = hash(slot, i, 14) < .55, col = cab ? mix(N.win, N.moon, .15) : mix(N.wall, N.fog, .4);
        P.frustum(lane, Z, [4, 1.35, 3.3, 1.35, 3.3, .7, 1.8, 3, 0, 0, col]); P.frustum(lane, Z, [4, 1.2, 1.8, .95, 1.2, 1.8, 2.9, 3, 0, 0, mix(col, N.wall, .5)]);
        for (const e of [-.85, .85]) { P.sprite(lane + e, 1, Z - 3.4, .55, .55, d > 0 ? N.glow : N.moon); if (d < 0) P.sprite(lane + e, .45, Z - 5, .7, .3, N.moon, .5); }
        if (cab) P.sprite(lane, 2.9, Z, .9, .45, N.moon);
      }
      for (let j = cz - 3; j <= cz + 4; j++) for (const d of [-1, 1]) {       // corner lamps
        const Z = j * ST + 13, q = zone(d < 0 ? i - 1 : i, j); if (q === 'river' || see(X + d * 13.5, Z, 6) < 0) continue;
        P.quad([[X + d * 13.5, .4, Z], [X + d * 13.5, 9, Z], [X + d * 13.8, 9, Z], [X + d * 13.8, .4, Z]], 3, .5, N.fog); P.quad([[X + d * 13.5, 9, Z], [X + d * 11, 9.6, Z], [X + d * 11, 9.9, Z], [X + d * 13.5, 9.4, Z]], 3, .5, N.fog); P.sprite(X + d * 11, 9, Z, 1.3, .7, N.moon);
      }
    }
    for (let l = Math.floor(z0 / ST / LOOP) - 1; l <= Math.ceil(z1 / ST / LOOP); l++) {
      const pz = (l * LOOP + PARK[2]) * ST; if (pz < z1 && pz + 480 > z0) { P.ground(PARK[0] * AVE + 6, PARK[1] * AVE - 6, pz, (l * LOOP + PARK[3]) * ST, 1, 1, 1, .6); P.ground(-70, -26, pz + 190, pz + 330, 8, 7, 3, 1); }
      const bz = (l * LOOP + BRIDGE + .5) * ST; if (bz < z0 || bz > z1) continue;
      for (const [a, b] of RIVER) { const xa = a * AVE - 20, xb = b * AVE + 20, L = xb - xa, T = [xa + L * .27, xb - L * .27];         // suspension bridge
        P.frustum((xa + xb) / 2, bz, [4, L / 2, 5, L / 2, 5, 22, 25, 1]);
        for (const x of T) { for (const e of [-4, 4]) P.frustum(x, bz + e, [4, 3.4, 1.7, 3, 1.5, 0, 66, 0]); P.frustum(x, bz, [4, 3.8, 6, 3.8, 6, 60, 68, 1]); }
        for (const e of [-5, 5]) for (let i = 0; i < 12; i++) { const h = u => { const x = xa + u * L / 12, m = (T[0] + T[1]) / 2, k = x < T[0] ? (x - xa) / (T[0] - xa) : x > T[1] ? (xb - x) / (xb - T[1]) : Math.abs(x - m) / (T[1] - m); return [x, 27 + 39 * k * k, bz + e]; }; P.bar(h(i), h(i + 1), .6); } }
    }
    for (let i = -Rx; i <= Rx; i++) for (let j = -Rz; j <= Rz; j++) { if (see((cx + i + .5) * AVE, (cz + j + .5) * ST, 40) < 0) continue; for (const b of lots(cx + i, cz + j, o)) { const f = see(b[0], b[1], 20); if (f >= 0) list.push([f, b]); } }
    list.sort((a, b) => a[0] - b[0]);
    for (const [f, [x, z, w, d, h, k]] of list) { if (P.st.verts > 5350) break; for (const g of (k > 3 ? KIT[k] : f > fogFar * .55 ? h > 70 ? far2 : box1 : KIT[k])(h, w, d)) P.frustum(x, z, g);
      if (k === 2 && f < 300 && cam.y > h) { const X = x - w * .25, r = 8.6, y = h + .12, q = (x0, x1, z0, z1) => P.quad([[X + x0, y, z + z0], [X + x0, y, z + z1], [X + x1, y, z + z1], [X + x1, y, z + z0]], 3, 1, N.moon); q(-r, -r + .7, -r, r); q(r - .7, r, -r, r); if (f < 150) { q(-r, r, -r, -r + .7); q(-r, r, r - .7, r); q(-.5, .5, -4, 4); } }   // landing pad
      if (low && f < near && k < 6) { const j = Math.round(z / ST), tone = [N.glow, N.moon, N.win, mix(N.fog, N.moon, .5)], c1 = tone[hash(x | 0, j, 21) * 4 | 0], side = mod(x, AVE) < AVE / 2 ? -1 : 1;
        P.frustum(x, z, [4, w + .3, d + .3, w + .3, d + .3, 0, 7.4, 10, 0, 0, c1]);
        if (f < 190 && hash(x | 0, j, 22) < .62) { const X = x + side * (w + .3), id = hash(x | 0, j, 23) * SIGNS.length | 0, H = SIGNS[id]?.length * 3.1 || 9, Z = z + (hash(x | 0, j, 24) - .5) * d, xs = side > 0 ? [X, X + 3.6] : [X - 3.6, X], c2 = tone[hash(x | 0, j, 25) * 3 | 0]; if (SIGNS[id]) P.quad([[xs[0], 9, Z, cam.z < Z ? 0 : 1, 1], [xs[0], 9 + H, Z, cam.z < Z ? 0 : 1, 0], [xs[1], 9 + H, Z, cam.z < Z ? 1 : 0, 0], [xs[1], 9, Z, cam.z < Z ? 1 : 0, 1]], 11, id, c2); } }
    }
    if (low) {                                                                 // sprites: people under umbrellas, manhole steam, park trees
      for (let i = cx - 1; i <= cx + 2; i++) if (i > -7 && i < 7) for (const d of [-1, 1]) for (let k = -14; k <= 14; k++) {
        const sp = (hash(k & 7, i, 31) - .5) * 5, slot = Math.floor((cam.z - t * sp) / 8) + k, Z = slot * 8 + t * sp + hash(slot, i, 32) * 5, X = i * AVE + d * (14.6 + hash(slot, i, 33) * 2.8), q = zone(d < 0 ? i - 1 : i, Math.floor(Z / ST)); if (hash(slot, i + d * 5, 34) < .35 || q === 'river' || see(X, Z, 2) < 0 || Math.abs(Z - cam.z) > 105) continue;
        const bob = Math.abs(Math.sin(t * 6 + slot)) * .12, coat = mix(N.wall, N.fog, hash(slot, i, 35) * .5); P.sprite(X, .4, Z, .75, 1.7 + bob, coat); P.sprite(X, 2.1 + bob, Z, .5, .5, mix(N.moon, N.wall, .35));
        if (o.rain > .05 && hash(slot, i, 36) < .75) { const c = [N.glow, N.win, N.moon, N.wall][hash(slot, i, 37) * 4 | 0]; P.sprite(X, 2.75 + bob, Z, 1.9, .3, c); P.sprite(X, 3.05 + bob, Z, 1.2, .3, c); }
      }
      for (let i = cx; i <= cx + 1; i++) for (let j = cz - 1; j <= cz + 4; j++) if (i > -7 && i < 7 && hash(i, j, 41) < .45) for (let k = 0; k < 7; k++) { const a = (t * .35 + k / 7) % 1; P.sprite(i * AVE + 9 + Math.sin(k * 2.4 + t) * a * 2.5, .5 + a * 13, j * ST + 4, 1.5 + a * 4.5, 1.4 + a * 2.6, N.moon, .3 * (1 - a)); }
    }
    for (let i = Math.max(PARK[0], cx - 2); i <= Math.min(PARK[1] - 1, cx + 2); i++) for (let j = cz - 5; j <= cz + 5; j++) if (low && zone(i, j) === 'park') for (let k = 0; k < 4; k++) { const X = (i + .24 + hash(i * 4 + k, j, 51) * .52) * AVE, Z = (j + hash(i * 4 + k, j, 52)) * ST; if (see(X, Z, 6) < 0 || P.st.verts > 5500 || o.clear && Math.hypot(X - o.clear.x, Z - o.clear.z) < 13) continue; const H = 9 + hash(i * 4 + k, j, 53) * 7, c = mix(N.wall, N.fog, .45); P.frustum(X, Z, [4, .5, .5, .4, .4, 0, H * .4, 3, 0, 0, N.wall]); P.frustum(X, Z, [4, 3.4, 3.4, .6, .6, H * .3, H, 3, 0, 0, c]); }
    for (const c of crafts) {
      if (c.gear) for (const [gx, gz] of [[0, 4.6], [-2.3, -2], [2.3, -2]]) { const sy = Math.sin(c.yaw), cy = Math.cos(c.yaw), X = c.x + (gx * cy + gz * sy) * .8, Z = c.z + (gz * cy - gx * sy) * .8; P.frustum(X, Z, [4, .16, .16, .16, .16, c.y - 1.7, c.y + .3, 1]); P.frustum(X, Z, [4, .4, .4, .4, .4, c.y - 1.7, c.y - 1.1, 1]); }
      const W = P.craft(c, .8, c.tint), len = 5 + (c.boost || 0) * 26;
      for (const e of [-2.3, 2.3]) for (let k = 0; k < (c.off ? 0 : 30); k++) { const p = P.project(...W([e, .8, -4.8 - k / 30 * len])); if (p) for (let w = 0; w < 3; w++) blend(s, p[0] + w - 1, p[1], mix(N.moon, N.win, k / 30), .85 * (1 - k / 30)); }
    }
    if (o.actor) o.actor(P, s, cam, N);
    if (crafts.length || o.actor) for (let y = 1; y < s.h - 1; y++) for (let x = 1; x < s.w - 1; x++) { const i = y * s.w + x; if (!s.id[i] && (s.id[i - 1] || s.id[i + 1] || s.id[i - s.w] || s.id[i + s.w])) put(s, x, y, s.id[i + s.w] || s.mono ? N.moon : mix(N.moon, N.glow, .6)); }   // hardware edge marking
    if (o.rain > 0) rain(s, N, o.rain, t);
    return P.st;
  }

  function part(s, name, N, yaw) {
    const c = mix(N.fog, N.sky, .15); for (let y = 0; y < s.h; y++) for (let x = 0; x < s.w; x++) put(s, x, y, mix(c, N.sky, clamp(1 - y / s.h, 0, 1) * .6)); s.z.fill(0);
    if (name === 'Nightjar') { const P = pipeline(s, { x: 0, y: 17, z: -17, yaw: 0, pitch: -.79, f: s.w * .98 }, N, {}); P.craft({ x: 0, y: 0, z: 0, yaw: yaw + 2.5, pitch: 0, roll: .1 }); for (let y = 1; y < s.h - 1; y++) for (let x = 1; x < s.w - 1; x++) { const i = y * s.w + x; if (!s.id[i] && (s.id[i - 1] || s.id[i + 1] || s.id[i - s.w] || s.id[i + s.w])) put(s, x, y, N.moon); } return { polys: JET.length }; }
    const big = ['Empire tower', 'Chrome crown'].includes(name), wedge = name === 'Wedge', H = big ? 190 : wedge ? 66 : 100, g = PARTS[name](88, 17, 15), a = yaw, d = H * 2.15, cam = { x: Math.sin(a) * -d, y: H * 1.12, z: Math.cos(a) * -d, yaw: a, pitch: -.29, f: s.h * 1.3 }, P = pipeline(s, cam, N, {});
    for (const f of g) P.frustum(0, 0, f);
    return { polys: g.reduce((n, f) => n + f[0] + (f[3] > 0 ? 1 : 0), 0) };
  }
  // ---- Playdate: 1 bit a pixel. Greys snap to six clean 4x4 patterns, and depth jumps are inked as outlines
  const INK = [49, 47, 40], PAPER = [177, 174, 168];
  function onebit(s, ink = INK, paper = PAPER) {
    const W = s.w, H = s.h, out = new Uint8Array(W * H);
    for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) {
      const i = y * W + x, l = s.px[i * 4], id = s.id[i]; let v;
      if (id) v = l > 200; else if (l > 236) v = 1;
      else { const k = l < 34 ? 0 : l < 70 ? 2 : l < 112 ? 4 : l < 150 ? 8 : l < 190 ? 12 : 14; v = BAYER[(y & 3) * 4 + (x & 3)] < k; }
      if (!id && x && y && s.z[i] > 0) { const z = s.z[i], a = s.z[i - 1], b = s.z[i - W]; if (z > a * 1.12 || z > b * 1.12) v = z > .006 ? 1 : 0; }
      if (!id && x && y && x < W - 1 && y < H - 1 && (s.id[i - 1] || s.id[i + 1] || s.id[i - W] || s.id[i + W])) v = 1;
      out[i] = v ? 1 : 0;
    }
    for (let i = 0; i < W * H; i++) { const c = out[i] ? paper : ink; s.px[i * 4] = c[0]; s.px[i * 4 + 1] = c[1]; s.px[i * 4 + 2] = c[2]; }
  }
  return { NIGHTS, PARTS, KIT, AVE, ST, LOOP, RIVER, PARK, BRIDGE, zone, lots, mod, screen, put, blend, mix, clamp, hash, world, part, onebit, INK, PAPER, SIGNS };
})();
