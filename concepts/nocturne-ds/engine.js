// Nocturne DS concept renderer. Draws 256x192 frames in software within Nintendo DS limits:
// flat polygons, one small wall texture, one fog table, 15-bit colour. No DOM access in this file.
const DS = (() => {
  const hex = h => [1, 3, 5].map(i => parseInt(h.slice(i, i + 2), 16));
  const mix = (a, b, t) => [a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, a[2] + (b[2] - a[2]) * t];
  const clamp = (v, a, b) => v < a ? a : v > b ? b : v;
  const NIGHTS = [
    ['Blood Moon', '#140405', '#a81c10', '#0b0304', '#e0451c', '#ffd9b0', '#ffb347'],
    ['Cobalt Night', '#050a24', '#2450a8', '#04081a', '#3f86e0', '#eaf4ff', '#ffe08a'],
    ['Teal Twilight', '#03181c', '#1c8a86', '#031012', '#3cc4a8', '#f6ffe8', '#ffc766'],
    ['Gilded Metropolis', '#1c1004', '#c07818', '#140b04', '#f0ac38', '#fff4cc', '#fff0a0'],
    ['Silver Nitrate', '#0c0c0e', '#8c8c90', '#08080a', '#c8c8cc', '#ffffff', '#ffffff'],
    ['Sakura Noir', '#1c0618', '#c04878', '#12040f', '#f088a8', '#fff0f4', '#ffd0a0'],
  ].map(([name, ...c]) => { const [sky, fog, wall, glow, moon, win] = c.map(hex); return { name, sky, fog, wall, glow, moon, win }; });

  const screen = (w = 256, h = 192) => ({ w, h, px: new Uint8ClampedArray(w * h * 4).fill(255), z: new Float32Array(w * h) });
  const q = v => { v = v < 0 ? 0 : v > 255 ? 31 : v >> 3; return v << 3 | v >> 2; };       // 5 bits a channel
  const BAYER = [0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5];
  const put = (s, x, y, c) => { x |= 0; y |= 0; if (x < 0 || y < 0 || x >= s.w || y >= s.h) return; const i = (y * s.w + x) * 4; s.px[i] = q(c[0]); s.px[i + 1] = q(c[1]); s.px[i + 2] = q(c[2]); };
  const blend = (s, x, y, c, a) => { x |= 0; y |= 0; if (x < 0 || y < 0 || x >= s.w || y >= s.h) return; const i = (y * s.w + x) * 4; for (let k = 0; k < 3; k++) s.px[i + k] = q(s.px[i + k] + (c[k] - s.px[i + k]) * a); };

  // ---- wall texture, 32x32: 0 stone, 1 pier, 2 lit window, 3 dark window
  const TEX = new Uint8Array(1024);
  { let r = 7; const rnd = () => (r = (r * 1103515245 + 12345) & 0x7fffffff) / 0x7fffffff;
    for (let y = 0; y < 32; y++) for (let x = 0; x < 32; x++) TEX[y * 32 + x] = x % 8 < 2 ? 1 : 0;
    for (let y = 1; y < 32; y += 4) for (let x = 3; x < 32; x += 8) for (const o of [0, 2]) { const v = rnd() < .2 ? 2 : 3; for (let j = 0; j < 2; j++) { TEX[(y + j) * 32 + x + o] = v; TEX[(y + j) * 32 + x + o + 1] = o ? 0 : v; } } }

  // ---- parts: every shape is a stack of frusta [sides, rx0, rz0, rx1, rz1, y0, y1, material]
  const PARTS = {
    'Setback tower': (h, w) => [[4, w, w, w, w, 0, h * .5, 0], [4, w * .74, w * .74, w * .74, w * .74, h * .5, h * .74, 0], [4, w * .48, w * .48, w * .48, w * .48, h * .74, h * .9, 0], [4, w * .3, w * .3, w * .2, w * .2, h * .9, h, 1], [4, w * .07, w * .07, 0, 0, h, h * 1.28, 1]],
    'Finned slab': (h, w) => [[4, w, w * .55, w, w * .55, 0, h * .86, 0], [4, w * .62, w * .62, w * .62, w * .62, 0, h * .94, 0], [4, w * .2, w * .7, w * .2, w * .7, 0, h, 1]],
    'Ziggurat': (h, w) => [[4, w * 1.15, w * 1.15, w * 1.15, w * 1.15, 0, h * .3, 0], [4, w * .9, w * .9, w * .9, w * .9, h * .3, h * .52, 0], [4, w * .64, w * .64, w * .64, w * .64, h * .52, h * .74, 0], [4, w * .5, w * .5, 0, 0, h * .74, h, 1]],
    'Lantern tower': (h, w) => [[4, w, w, w, w, 0, h * .3, 0], [8, w * .82, w * .82, w * .7, w * .7, h * .3, h * .82, 0], [8, w * .52, w * .52, w * .52, w * .52, h * .82, h * .92, 2], [8, w * .66, w * .66, 0, 0, h * .92, h * 1.08, 1]],
    'Radio needle': (h, w) => [[4, w * .8, w * .8, w * .5, w * .5, 0, h * .7, 0], [4, w * .5, w * .5, w * .16, w * .16, h * .7, h, 1], [4, w * .08, w * .08, 0, 0, h, h * 1.5, 1]],
  };
  const KIT = Object.values(PARTS), far1 = (h, w) => [[4, w * .9, w * .9, w * .9, w * .9, 0, h * .7, 0], [4, w * .5, w * .5, w * .4, w * .4, h * .7, h, 0]];
  const unit = {}; for (const n of [4, 8]) unit[n] = Array.from({ length: n }, (_, i) => { const a = (i + .5) / n * Math.PI * 2, k = 1 / Math.cos(Math.PI / n); return [Math.cos(a) * k, Math.sin(a) * k]; });

  // ---- the Heron, an original streamlined racer. Faces: [material, ...points]; nose is +z
  const HERON = (() => {
    const f = [], ring = (z, rx, ry, y) => Array.from({ length: 6 }, (_, i) => { const a = i / 6 * Math.PI * 2; return [Math.cos(a) * rx, y + Math.sin(a) * ry, z]; });
    const R = [ring(9, .12, .12, 0), ring(5.5, 1.05, .95, 0), ring(1, 1.45, 1.35, .1), ring(-4, .85, .9, .25), ring(-8.5, .15, .3, .6)];
    for (let k = 0; k < 4; k++) for (let i = 0; i < 6; i++) { const j = (i + 1) % 6; f.push([k === 1 && i > 0 && i < 2 ? 4 : i < 3 ? 3 : 5, R[k][i], R[k][j], R[k + 1][j], R[k + 1][i]]); }
    for (const s of [-1, 1]) {
      f.push([3, [s * 1, 0, 3.4], [s * 5.4, .25, 1.4], [s * 5.4, .25, -1.3], [s * 1, 0, -1.4]]);
      f.push([6, [s * 5.4, .25, 1.4], [s * 7.6, .4, -.4], [s * 7.9, .4, -1.9], [s * 5.4, .25, -1.3]]);
      f.push([3, [s * .3, .5, -6], [s * 3, .8, -7.6], [s * 3, .8, -8.7], [s * .2, .5, -8.3]]);
      f.push([5, [s * 2.6, -.5, 3.6], [s * 3.5, -.5, 3.6], [s * 3.4, -.3, -2.6], [s * 2.7, -.3, -2.6]]);
    }
    f.push([6, [0, .9, -4.6], [0, 3.6, -7.6], [0, 3.4, -9], [0, .5, -8.4]]);
    return f;
  })();

  const hash = (x, z, k) => { let n = Math.imul(x, 374761393) + Math.imul(z, 668265263) + Math.imul(k, 1274126177) | 0; n = Math.imul(n ^ n >>> 13, 1274126177); return ((n ^ n >>> 16) >>> 0) / 4294967296; };
  const CELL = 46;
  const cell = (cx, cz, o) => { if (hash(cx, cz, 1) > o.density) return null; const r = hash(cx, cz, 2), big = hash(cx, cz, 4) > .86 ? 1.55 : 1; return { h: (28 + r * r * 100) * big * o.height, w: 11 + hash(cx, cz, 3) * 5, t: hash(cx, cz, 5) * 5 | 0 }; };

  // ---- 3D pipeline
  function pipeline(s, cam, N, o) {
    const cy = Math.cos(cam.yaw), sy = Math.sin(cam.yaw), cp = Math.cos(cam.pitch), sp = Math.sin(cam.pitch), cr = Math.cos(cam.roll || 0), sr = Math.sin(cam.roll || 0);
    const F = cam.f, X = s.w / 2, Y = s.h / 2, NEAR = 2.5, st = { polys: 0, verts: 0 }, fogFar = o.fogFar || 1e9;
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
      st.polys++; st.verts += p.length;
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
          const iz = a[2] * w0 + b[2] * w1 + c[2] * w2, i = y * s.w + x; if (iz <= s.z[i]) continue; s.z[i] = iz;
          const z = 1 / iz, L = (a[5] * w0 + b[5] * w1 + c[5] * w2) * z; let R, G, B, fg = Math.min(31, z / fogFar * 32 | 0) / 31; fg = fg * (2 - fg) * (o.fogMax || 1);
          if (mat === 0) {
            const u = (a[3] * w0 + b[3] * w1 + c[3] * w2) * z, v = (a[4] * w0 + b[4] * w1 + c[4] * w2) * z, t = TEX[(v & 31) * 32 + (u & 31)];
            if (t === 2 && z < fogFar * .75) { R = N.win[0]; G = N.win[1]; B = N.win[2]; fg *= .45; }
            else { const k = L * .75 + sh * .3 + (t === 1 ? .1 : t === 3 ? -.05 : 0); R = N.wall[0] + (N.glow[0] - N.wall[0]) * k; G = N.wall[1] + (N.glow[1] - N.wall[1]) * k; B = N.wall[2] + (N.glow[2] - N.wall[2]) * k; }
          } else if (mat === 2) { R = N.win[0]; G = N.win[1]; B = N.win[2]; fg *= .5; }
          else { const m = col || N.moon, k = col ? sh : sh * .55 + L * .2; const w = col ? [0, 0, 0] : N.wall; R = w[0] + (m[0] - w[0]) * k; G = w[1] + (m[1] - w[1]) * k; B = w[2] + (m[2] - w[2]) * k; }
          const j = i * 4; s.px[j] = q(R + (N.fog[0] - R) * fg); s.px[j + 1] = q(G + (N.fog[1] - G) * fg); s.px[j + 2] = q(B + (N.fog[2] - B) * fg);
        }
      }
    }
    const glowAt = y => clamp(1 - y / 75, 0, 1) ** 2;
    function frustum(ox, oz, g) {
      const [n, a, b, c, d, y0, y1, m] = g, U = unit[n], S = U.map(([x, z]) => [ox + x * a, oz + z * b, ox + x * c, oz + z * d]), l0 = glowAt(y0), l1 = glowAt(y1), v0 = -y0 * .9, v1 = -y1 * .9;
      for (let i = 0; i < n; i++) {
        const A = S[i], B = S[(i + 1) % n], mx = Math.cos((i + 1) / n * Math.PI * 2), mz = Math.sin((i + 1) / n * Math.PI * 2);
        const wx = (A[0] + B[0]) / 2 - cam.x, wz = (A[1] + B[1]) / 2 - cam.z; if (c === a && wx * mx + wz * mz >= 0) continue;
        const sh = clamp(mx * -.7 + mz * .55, 0, 1), wide = Math.hypot(A[0] - B[0], A[1] - B[1]) * 1.2;
        const P = [[A[0], y0, A[1], 0, v0, l0], [A[2], y1, A[3], 0, v1, l1], [B[2], y1, B[3], wide, v1, l1], [B[0], y0, B[1], wide, v0, l0]];
        poly(P.map(p => [...view(p[0], p[1], p[2]), p[3], p[4], p[5]]), m, sh, null, true);
      }
      if (c > 0 && cam.y > y1) poly(S.map(p => [...view(p[2], y1, p[3]), 0, 0, 0]), 1, .16, null, true);
    }
    function craft(c, scale = 1, tint) {
      const Cy = Math.cos(c.yaw), Sy = Math.sin(c.yaw), Cp = Math.cos(c.pitch), Sp = Math.sin(c.pitch), Cr = Math.cos(c.roll), Sr = Math.sin(c.roll);
      const W = p => { const x = p[0] * Cr - p[1] * Sr, y = p[0] * Sr + p[1] * Cr, z = p[2], Y = y * Cp + z * Sp, Z = z * Cp - y * Sp; return [c.x + (x * Cy + Z * Sy) * scale, c.y + Y * scale, c.z + (Z * Cy - x * Sy) * scale]; };
      const cols = { 3: tint || [244, 232, 208], 4: [30, 44, 60], 5: [70, 30, 28], 6: [214, 54, 30] };
      for (const [m, ...pts] of HERON) {
        const w = pts.map(W), e = [0, 1, 2].map(k => w[1][k] - w[0][k]), g = [0, 1, 2].map(k => w[2][k] - w[0][k]);
        let n = [e[1] * g[2] - e[2] * g[1], e[2] * g[0] - e[0] * g[2], e[0] * g[1] - e[1] * g[0]]; const len = Math.hypot(...n) || 1; if (n[1] < 0) n = n.map(v => -v);
        poly(w.map(p => [...view(...p), 0, 0, 0]), 3, clamp(.42 + (n[1] * .5 - n[0] * .3) / len * 1.05, .22, 1), cols[m], true);
      }
      return W;
    }
    const project = (x, y, z) => { const v = view(x, y, z); return v[2] < NEAR ? null : [X + v[0] * F / v[2], Y - v[1] * F / v[2], v[2]]; };
    return { frustum, craft, project, st };
  }

  // ---- sky: per-scanline gradient (HBlank), deco sunburst and stepped moon (one 2D layer), cloud bars (sprites)
  const MOON = 0;
  function sky(s, cam, N) {
    const hz = s.h / 2 + Math.tan(cam.pitch) * cam.f, dy = ((MOON - cam.yaw + Math.PI) % (Math.PI * 2) + Math.PI * 2) % (Math.PI * 2) - Math.PI;
    const seen = Math.abs(dy) < 1.35, mx = s.w / 2 + Math.tan(clamp(dy, -1.35, 1.35)) * cam.f, my = hz - s.h * .3, R = s.h * .098;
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
    s.z.fill(0);
  }

  function rain(s, N, amount, t) {
    const n = amount * 70 | 0, c = mix(N.fog, N.moon, .6);
    for (let i = 0; i < n; i++) { const v = 150 + hash(i, 2, 7) * 130, y = (hash(i, 1, 7) * 230 + t * v) % 230 - 20, x = (hash(i, 3, 7) * 290 - y * .16 + 290) % 290; for (let k = 0; k < 9; k++) blend(s, x - k * .16, y + k, c, .34); }
  }

  // view: {x,y,z,yaw,pitch,roll,f, craft:[...], boost}
  function world(s, cam, N, o, crafts, t) {
    sky(s, cam, N);
    const fogFar = 560 - o.fog * 300, P = pipeline(s, cam, N, { fogFar });
    const cx = Math.floor(cam.x / CELL), cz = Math.floor(cam.z / CELL), R = Math.ceil(fogFar / CELL), list = [], sy = Math.sin(cam.yaw), cy = Math.cos(cam.yaw);
    for (let i = -R; i <= R; i++) for (let j = -R; j <= R; j++) { const x = (cx + i + .5) * CELL, z = (cz + j + .5) * CELL, dx = x - cam.x, dz = z - cam.z, f = dx * sy + dz * cy, r = Math.abs(dx * cy - dz * sy); if (f < -16 || r > f * (s.w / 2 / cam.f) + 30 || f > fogFar) continue; const b = cell(cx + i, cz + j, o); if (b) list.push([f, x, z, b]); }
    list.sort((a, b) => a[0] - b[0]);
    for (const [f, x, z, b] of list) { if (P.st.verts > 5600) break; for (const g of (f > fogFar * .62 ? far1 : KIT[b.t])(b.h, b.w)) P.frustum(x, z, g); }
    for (const c of crafts) {
      const W = P.craft(c, 1, c.tint), len = 10 + (c.boost || 0) * 22;
      for (const e of [-3.05, 3.05]) for (let k = 0; k < 26; k++) { const p = P.project(...W([e, -.4, -2.8 - k / 26 * len])); if (p) for (let w = 0; w < 2; w++) blend(s, p[0] + w, p[1], mix(N.moon, N.glow, k / 26), .75 * (1 - k / 26)); }
    }
    if (o.rain > 0) rain(s, N, o.rain, t);
    return P.st;
  }

  function part(s, name, N, yaw) {
    const c = mix(N.fog, N.sky, .15); for (let y = 0; y < s.h; y++) for (let x = 0; x < s.w; x++) put(s, x, y, mix(c, N.sky, clamp(1 - y / s.h, 0, 1) * .6)); s.z.fill(0);
    if (name === 'Heron') { const P = pipeline(s, { x: 0, y: 11, z: -19, yaw: 0, pitch: -.52, f: s.w * 1.05 }, N, {}); P.craft({ x: 0, y: 0, z: 0, yaw: yaw + 2.5, pitch: 0, roll: .12 }); return { polys: HERON.length }; }
    const g = PARTS[name](100, 17), a = yaw, d = 215, cam = { x: Math.sin(a) * -d, y: 112, z: Math.cos(a) * -d, yaw: a, pitch: -.27, f: s.h * 1.28 }, P = pipeline(s, cam, N, {});
    for (const f of g) P.frustum(0, 0, f);
    return { polys: g.reduce((n, f) => n + f[0] + (f[3] > 0 ? 1 : 0), 0) };
  }
  return { NIGHTS, PARTS, CELL, screen, put, blend, mix, clamp, cell, hash, world, part };
})();
