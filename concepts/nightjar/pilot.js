// The Pilot: on-foot play. Runs, jumps, glides on a coat that opens into nightjar wings, and calls the jet back.
const Pilot = (() => {
  const { AVE, ST, LOOP, RIVER, BRIDGE, KIT, clamp, mod, zone, lots } = DS, TAU = Math.PI * 2, H = 2.7;
  const wrap = a => Math.atan2(Math.sin(a), Math.cos(a)), ease = u => u * u * (3 - 2 * u);

  // ---------------------------------------------------------------- the sprite
  // A small 3D skeleton posed in code and drawn as flat pixels, the way a sprite sheet would be baked: 8 directions a pose.
  // colours: 1 black, 2 dark seam, 3 paper (scarf, goggles, gloves, boots, wing patches), 4 outline
  const cache = new Map();
  function sprite(k, rel, pose, ph = 0, bank = 0, tilt = .2) {
    const dir = mod(Math.round(rel / TAU * 8), 8), f = pose === 'run' ? mod(Math.floor(ph * 8), 8) : pose === 'glide' || pose === 'idle' ? mod(Math.floor(ph * 2), 2) : 0, b = Math.round(bank * 3), key = [k, dir, pose, f, b, tilt].join();
    if (cache.has(key)) return cache.get(key); if (cache.size > 900) cache.clear();
    const S = k * H, R = Math.ceil(S * 1.25) + 2, W = R * 2 + 1, px = new Uint8Array(W * W), zb = new Float32Array(W * W).fill(-99), a = dir / 8 * TAU, ca = Math.cos(a), sa = Math.sin(a), ct = Math.cos(tilt), st = Math.sin(tilt), cb = Math.cos(b / 3), sb = Math.sin(b / 3);
    // local x right, y up, z forward -> screen. Direction 0 is seen from behind
    const P = ([x, y, z]) => { [x, y] = [x * cb + y * sb, y * cb - x * sb]; const X = x * ca + z * sa, Z = z * ca - x * sa; return [R + X * S, R + S * .5 - (y * ct + Z * st) * S, -(Z * ct - y * st)]; };
    const dot = (x, y, z, c) => { x = Math.round(x); y = Math.round(y); if (x < 1 || y < 1 || x >= W - 1 || y >= W - 1) return; const i = y * W + x; if (z >= zb[i]) { zb[i] = z; px[i] = c; } };
    const limb = (p, q, r, c, lift = 0) => { const A = P(p), B = P(q), n = Math.ceil(Math.hypot(A[0] - B[0], A[1] - B[1])) + 1, rr = r * S; for (let i = 0; i <= n; i++) { const t = i / n, x = A[0] + (B[0] - A[0]) * t, y = A[1] + (B[1] - A[1]) * t, z = A[2] + (B[2] - A[2]) * t + lift; for (let v = -Math.ceil(rr); v <= rr; v++) for (let u = -Math.ceil(rr); u <= rr; u++) if (u * u + v * v <= rr * rr + .3) dot(x + u, y + v, z, c); } };
    const tri = (p, q, r, c, lift = 0) => { const [A, B, C] = [p, q, r].map(P), d = (B[0] - A[0]) * (C[1] - A[1]) - (B[1] - A[1]) * (C[0] - A[0]); if (Math.abs(d) < .01) return; for (let y = Math.floor(Math.min(A[1], B[1], C[1])); y <= Math.max(A[1], B[1], C[1]); y++) for (let x = Math.floor(Math.min(A[0], B[0], C[0])); x <= Math.max(A[0], B[0], C[0]); x++) { const u = ((x - A[0]) * (C[1] - A[1]) - (y - A[1]) * (C[0] - A[0])) / d, v = ((B[0] - A[0]) * (y - A[1]) - (B[1] - A[1]) * (x - A[0])) / d; if (u >= -.02 && v >= -.02 && u + v <= 1.02) dot(x, y, A[2] + (B[2] - A[2]) * u + (C[2] - A[2]) * v + lift, c); } };
    const head = (c, fwd) => { limb(c, [c[0], c[1] + .03, c[2]], .075, 1); if (dir > 1 && dir < 7) for (const s of [-1, 1]) limb([c[0] + s * .04, c[1] + .02 + fwd[1] * .07, c[2] + fwd[0] * .07], [c[0] + s * .045, c[1] + .02 + fwd[1] * .07, c[2] + fwd[0] * .07], .02, 3, .06); };
    if (pose === 'glide') {
      const fl = f ? .03 : 0; limb([0, 0, .3], [0, 0, -.12], .1, 1); head([0, .05, .43], [1, 0]); for (const s of [-1, 1]) {
        limb([s * .05, 0, -.12], [s * .07, -.01, -.42], .045, 1); limb([s * .07, -.01, -.42], [s * .08, -.01, -.56], .04, 3, .02);
        const edge = [[.05, .02, .33], [.42, .07 + fl, .46], [.86, .08 + fl, .3], [1.14, .01, -.12]], hem = [[.05, 0, -.34], [.3, 0, -.18], [.44, 0, -.36], [.6, 0, -.16], [.74, 0, -.32], [.88, 0, -.12], [1.14, .01, -.12]], m = p => [p[0] * s, p[1], p[2]];
        for (let i = 0; i < 3; i++) { tri(m(edge[i]), m(edge[i + 1]), m(hem[1 + i * 2]), 1); tri(m(edge[i]), m(hem[i * 2]), m(hem[1 + i * 2]), 1); tri(m(edge[i + 1]), m(hem[1 + i * 2]), m(hem[Math.min(6, 2 + i * 2)]), 1); }
        tri(m([.68, .08 + fl, .3]), m([.92, .07 + fl, .17]), m([.78, .05, -.1]), 3, .12);                                                  // the pale patch a real nightjar has
        limb(m([.12, .03, .3]), m([.42, .06 + fl, .4]), .03, 1);
      }
      limb([-.06, .06, .33], [.06, .06, .33], .035, 3, .04); limb([.03, .07, .3], [.05 + fl, .12, .02], .03, 3, .12);
    } else {
      const run = pose === 'run', jump = pose === 'jump', fall = pose === 'fall', land = pose === 'land', call = pose === 'call', dip = land ? -.17 : run ? Math.abs(Math.sin(f / 8 * TAU)) * .035 : f ? -.012 : 0, lean = run ? .13 : land ? .16 : jump ? .06 : 0, hip = [0, .47 + dip, 0], neck = [0, .79 + dip * 1.25, lean];
      limb(hip, [0, neck[1] - .04, neck[2]], .088, 1); limb([-.1, neck[1] - .05, neck[2]], [.1, neck[1] - .05, neck[2]], .055, 1); head([0, neck[1] + .115, neck[2] + .03], [1, 0]);
      [-1, 1].forEach((s, i) => {
        const p = f / 8 * TAU + i * Math.PI, th = run ? Math.sin(p) * .95 : jump ? (i ? 1.1 : -.35) : fall ? (i ? .5 : -.1) : land ? (i ? 1.25 : .2) : s * .06, kn = run ? Math.max(0, Math.cos(p)) * 1.5 + .15 : jump ? 1.3 - i * .4 : fall ? .7 : land ? 1.75 : .05;
        const hipS = [s * .06, hip[1], 0], knee = [s * .075, hip[1] - Math.cos(th) * .235, Math.sin(th) * .235], sh = th - kn, foot = [s * .08, knee[1] - Math.cos(sh) * .22, knee[2] + Math.sin(sh) * .22];
        limb(hipS, knee, .052, 1); limb(knee, foot, .042, 1); limb([foot[0], foot[1] + .05, foot[2]], [foot[0], foot[1], foot[2] + .06], .04, 3, .02);
        const up = call && i, q = up ? 2.9 : run ? -Math.sin(p) * 1 : jump ? .9 : fall ? 1.9 : land ? -.5 : .05, el = up ? .1 : run ? 1.4 : fall ? .3 : .25, out = fall ? .16 : .035, sho = [s * .13, neck[1] - .05, neck[2]], elb = [s * (.14 + out), sho[1] - Math.cos(q) * .16, sho[2] + Math.sin(q) * .16], hnd = [elb[0] + s * out * .6, elb[1] - Math.cos(q + el) * .15, elb[2] + Math.sin(q + el) * .15];
        limb(sho, elb, .042, 1); limb(elb, hnd, .036, 1); limb(hnd, hnd, .038, 3, .02);
        // split coat tails, cut like feathers
        const sw = run ? .3 + Math.sin(p) * .06 : jump ? .12 : fall ? .3 : land ? .12 : .06, dn = run ? .3 : fall ? -.12 : .4; tri([s * .1, hip[1] + .1, -.05], [s * .01, hip[1] + .06, -.07], [s * .12, hip[1] - dn, -.08 - sw], 1, .01); tri([s * .1, hip[1] + .1, -.05], [s * .15, hip[1] - dn * .62, -.05 - sw * .8], [s * .12, hip[1] - dn, -.08 - sw], 1, .01);
      });
      limb([-.05, neck[1] + .015, neck[2]], [.05, neck[1] + .015, neck[2]], .038, 3, .05); const w = run ? [f & 1 ? .15 : .09, -.1, -.34] : fall ? [.08, .3, -.12] : jump ? [.08, -.26, -.24] : [.08, -.36, -.13]; for (const e of [0, 1]) limb([.03 - e * .05, neck[1], neck[2] - .07], [w[0] + .03 - e * .1, neck[1] + w[1] * (1 - e * .35), neck[2] + w[2] * (1 - e * .2)], .034, 3, .12);
    }
    const out = px.slice(); for (let y = 1; y < W - 1; y++) for (let x = 1; x < W - 1; x++) { const i = y * W + x; if (!px[i] && (px[i - 1] || px[i + 1] || px[i - W] || px[i + W])) out[i] = 4; }
    const r = { px: out, W, R, foot: R + S * .5 }; cache.set(key, r); return r;
  }
  // stamp the sprite into the scene with depth, so towers and the jet hide him properly
  function stamp(P, s, cam, N, p) {
    const c = P.project(p.x, p.y, p.z); if (!c || c[2] > 160) return; const k = Math.max(2, Math.round(cam.f / c[2])), g = p.pose === 'glide', S = sprite(k, p.yaw - cam.yaw, p.pose, p.ph, p.bank || 0, g ? .55 : .2), iz = 1 / (c[2] - .6), ox = Math.round(c[0]) - S.R, oy = Math.round(c[1] - S.foot + (g ? -k * .5 : 0));
    const col = [null, [30, 31, 41], [66, 68, 84], s.mono ? [255, 255, 255] : N.moon, N.moon]; for (let y = 0; y < S.W; y++) for (let x = 0; x < S.W; x++) { const v = S.px[y * S.W + x], X = ox + x, Y = oy + y; if (!v || X < 0 || Y < 0 || X >= s.w || Y >= s.h) continue; const i = Y * s.w + X; if (s.z[i] > iz) continue; DS.put(s, X, Y, col[v]); s.z[i] = iz; s.id[i] = v === 4 ? 0 : 1; }
  }

  // ---------------------------------------------------------------- the city as solid boxes [x, z, rx, rz, y0, y1]
  const solid = new Map(); let tuned = '';
  const deckEnds = ([a, b]) => [a * AVE - 20, b * AVE + 20];
  function boxes(x, z, o) {
    const tag = o.height.toFixed(2) + o.density.toFixed(2); if (tag !== tuned || solid.size > 600) { solid.clear(); tuned = tag; }
    const cx = Math.floor(x / AVE), cz = Math.floor(z / ST), key = cx + ',' + cz; if (solid.has(key)) return solid.get(key); const out = [];
    for (let i = -1; i < 2; i++) for (let j = -1; j < 2; j++) for (const [X, Z, w, d, h, k] of lots(cx + i, cz + j, o)) for (const [, a, b, c, e, y0, y1, , dx = 0, dz = 0] of KIT[k](h, w, d)) out.push([X + dx, Z + dz, (a + c) / 2, (b + e) / 2, y0, y1]);
    const bz = (Math.round((z / ST - BRIDGE - .5) / LOOP) * LOOP + BRIDGE + .5) * ST; if (Math.abs(z - bz) < 60) for (const r of RIVER) { const [a, b] = deckEnds(r); out.push([(a + b) / 2, bz, (b - a) / 2, 5, 22, 25]); }
    solid.set(key, out); return out;
  }
  const base = (x, z) => { const q = zone(Math.floor(x / AVE), Math.floor(z / ST)); return q === 'river' ? -.6 : q === 'park' ? .7 : .45; };
  const ground = (x, z, feet, o) => { let g = base(x, z); for (const b of boxes(x, z, o)) if (b[5] > g && b[5] <= feet + 1.2 && Math.abs(x - b[0]) < b[2] + .3 && Math.abs(z - b[1]) < b[3] + .3) g = b[5]; return g; };
  const blocked = (x, y, z, r, o) => boxes(x, z, o).some(b => y < b[5] + r && y > b[4] - r && Math.abs(x - b[0]) < b[2] + r && Math.abs(z - b[1]) < b[3] + r);

  // ---------------------------------------------------------------- the jet: landing spots and the flight to them
  // Two kinds of place: the quiet cross streets (no avenue traffic) and the marked pads on glass towers
  function spot(x, y, z, yaw, o) {
    const cx = Math.floor(x / AVE), cz = Math.round(z / ST); let best = null, bd = 1e9; const try_ = s => { const D = Math.hypot(s.x - x, s.z - z), d = D + Math.abs(s.y - y) * .7 - ((s.x - x) * Math.sin(yaw) + (s.z - z) * Math.cos(yaw)) / (D || 1) * 5; if (d < bd) { bd = d; best = s; } };
    for (let i = -7; i <= 7; i++) for (let j = -2; j <= 2; j++) { const q = [zone(cx + i, cz + j), zone(cx + i, cz + j - 1)]; if (q.includes('river')) continue; let X = clamp(x, (cx + i) * AVE + 27, (cx + i + 1) * AVE - 27); const Z = (cz + j) * ST; if (Math.hypot(X - x, Z - z) < 11) { const a = (cx + i) * AVE + 27, b = a + AVE - 54, s = Math.sin(yaw) >= 0 ? 1 : -1; X = x + s * 13 < a || x + s * 13 > b ? x - s * 13 : x + s * 13; } try_({ x: X, y: q[0] === 'park' ? .7 : .45, z: Z, yaw: Math.sin(yaw) >= 0 ? Math.PI / 2 : -Math.PI / 2, pad: false }); }
    for (let i = -1; i < 2; i++) for (let j = -2; j <= 2; j++) for (const [X, Z, w, , h, k] of lots(cx + i, Math.floor(z / ST) + j, o)) if (k === 2) try_({ x: X - w * .25, y: h, z: Z, yaw: Math.cos(yaw) >= 0 ? 0 : Math.PI, pad: true });
    return best;
  }
  const GEAR = 1.7;
  function send(g, to, near) {                                                // near: when called from far away it arrives out of the fog instead
    const j = g.jet, far = Math.hypot(j.x - to.x, j.z - to.z); if (near && far > 280) { const a = g.p.cam + Math.PI + .5; j.x = to.x + Math.sin(a) * 260; j.z = to.z + Math.cos(a) * 260; j.y = 170; }
    let top = Math.max(j.y, to.y + GEAR + 10); const n = Math.ceil(Math.hypot(j.x - to.x, j.z - to.z) / 10); for (let i = 0; i <= n; i++) { const x = j.x + (to.x - j.x) * i / n, z = j.z + (to.z - j.z) * i / n; for (const b of boxes(x, z, g.o)) if (Math.abs(x - b[0]) < b[2] + 10 && Math.abs(z - b[1]) < b[3] + 10 && b[2] > 2) top = Math.max(top, b[5] + 10); }
    const D = Math.hypot(j.x - to.x, j.z - to.z), rise = top - j.y; Object.assign(j, { state: 'coming', t: 0, from: { x: j.x, y: j.y, z: j.z, yaw: j.yaw }, to, top, a: rise > 1 ? .35 + rise / 90 : 0, b: D > 2 ? .7 + D / 85 : .2, c: .9 + (top - to.y) / 55 });
  }
  function jetStep(g, dt) {
    const j = g.jet; if (j.state !== 'coming') return; j.t += dt; const { from: f, to } = j, u = j.a ? clamp(j.t / j.a, 0, 1) : 1, v = clamp((j.t - j.a) / j.b, 0, 1), w = clamp((j.t - j.a - j.b) / j.c, 0, 1), e = ease(v), old = [j.x, j.z];
    j.x = f.x + (to.x - f.x) * e; j.z = f.z + (to.z - f.z) * e; j.y = f.y + (j.top - f.y) * ease(u) + (to.y + GEAR - j.top) * (1 - (1 - w) ** 2.2);
    const D = Math.hypot(to.x - f.x, to.z - f.z), head = D > 12 ? Math.atan2(to.x - f.x, to.z - f.z) : to.yaw, want = v < .75 ? head : to.yaw, turn = wrap(want - j.yaw) * Math.min(1, dt * 4); j.yaw += turn; j.roll += (clamp(-turn / dt * .35, -.6, .6) * (1 - w) - j.roll) * Math.min(1, dt * 5); j.pitch = Math.hypot(j.x - old[0], j.z - old[1]) / dt * -.002; j.boost = v > 0 && v < .6 && D > 60 ? .6 : 0; j.gear = w > .25;
    if (w >= 1) Object.assign(j, { state: 'parked', roll: 0, pitch: 0, boost: 0, yaw: to.yaw, y: to.y + GEAR });
  }

  // ---------------------------------------------------------------- him
  const out = (g) => { const j = g.jet, a = j.yaw + Math.PI / 2; g.p = { x: j.x + Math.sin(a) * 4.6 , y: j.y, z: j.z + Math.cos(a) * 4.6, vx: 0, vy: 7, vz: 0, yaw: j.yaw, cam: j.yaw, state: 'air', pose: 'jump', ph: 0, bank: 0, coy: 0, land: 0, call: 0, wet: 0, cd: 12 }; g.p.safe = [g.p.x, j.y - GEAR, g.p.z]; };
  // the one button that does the obvious thing: land, get in, or call
  function button(g) { const j = g.jet, p = g.p;
    if (!p) { if (j.state !== 'fly') return; Object.assign(j, { x: g.x, y: g.y, z: g.z, yaw: g.yaw, roll: g.roll, pitch: 0 }); g.auto = false; g.way = null; send(g, spot(g.x + Math.sin(g.yaw) * 22, g.y, g.z + Math.cos(g.yaw) * 22, g.yaw, g.o), false); return; }
    if (j.state === 'parked' && close(g)) { g.p = null; j.state = 'fly'; j.gear = false; g.x = j.x; g.y = j.y + 1; g.z = j.z; g.yaw = j.yaw; g.speed = 6; g.pitch = 0; g.roll = 0; g.boost = 0; g.street = !j.to.pad; g.altT = j.to.pad ? Math.min(205, j.to.y + 22) : 8; return; }
    if (j.state === 'coming') return; if (p.state === 'ground') p.call = .9; j.gear = false; send(g, spot(p.x, p.y, p.z, p.cam, g.o), true); }
  const close = g => Math.hypot(g.jet.x - g.p.x, g.jet.z - g.p.z) < 17 && Math.abs(g.jet.y - g.p.y) < 7;
  function jump(g) { const p = g.p; if (p.state === 'ground' || p.coy > 0) { p.vy = 17; p.y += .1; p.state = 'air'; p.coy = 0; } else if (p.state === 'air') open(p); else fold(p); }
  const open = p => { p.state = 'glide'; p.gs = Math.max(17, Math.hypot(p.vx, p.vz)); p.sink = clamp(-p.vy * .6, 2, 22); if (Math.hypot(p.vx, p.vz) > 4) p.yaw = Math.atan2(p.vx, p.vz); }, fold = p => { if (p.state !== 'glide') return; p.state = 'air'; p.vx = Math.sin(p.yaw) * p.gs; p.vz = Math.cos(p.yaw) * p.gs; p.vy = -p.sink; };
  function step(g, dt, ix, iy, sprint) {
    const p = g.p, o = g.o, was = p.y; p.call = Math.max(0, p.call - dt); p.land = Math.max(0, p.land - dt); p.wet = Math.max(0, p.wet - dt); p.ph += dt * (p.state === 'ground' ? Math.hypot(p.vx, p.vz) / 11 : 1);
    if (p.state === 'glide') {
      const want = iy > 0 ? 42 : iy < 0 ? 15 : 27, sink = iy > 0 ? 19 : iy < 0 ? 3.2 : 6; p.gs += (want - p.gs) * dt * (iy > 0 ? 1.4 : .9); const lift = iy < 0 ? Math.max(0, p.gs - 17) * .75 : 0; p.sink += (sink - lift - p.sink) * dt * 2.6;
      p.bank += (ix * .8 - p.bank) * Math.min(1, dt * 5); p.yaw += p.bank * 1.9 * dt; p.cam += wrap(p.yaw - p.cam) * Math.min(1, dt * 2.6); p.vx = Math.sin(p.yaw) * p.gs; p.vz = Math.cos(p.yaw) * p.gs; p.vy = -p.sink;
    } else {
      const m = Math.hypot(ix, iy) || 1, moving = ix || iy, top = p.land > 0 ? 7 : sprint ? 27 : 17, a = p.cam + Math.atan2(ix, iy), k = Math.min(1, dt * (p.state === 'ground' ? 11 : 3)); if (moving || p.state === 'ground') { p.vx += ((moving ? Math.sin(a) * top : 0) - p.vx) * k; p.vz += ((moving ? Math.cos(a) * top : 0) - p.vz) * k; }
      if (moving) { p.yaw += wrap(a - p.yaw) * Math.min(1, dt * 12); const d = wrap(p.yaw - p.cam); if (Math.abs(d) < 2.4) p.cam += d * Math.min(1, dt * 1.3); } p.bank *= 1 - Math.min(1, dt * 8);
      if (p.state === 'air') { p.vy = Math.max(-62, p.vy - 32 * dt); p.coy = Math.max(0, p.coy - dt); }
    }
    p.x += p.vx * dt; p.z += p.vz * dt; if (p.state !== 'ground') p.y += p.vy * dt;
    // walls, then floors
    for (const b of boxes(p.x, p.z, o)) { if (b[5] <= was + 1.2 || b[4] >= p.y + H) continue; const px = b[2] + .7 - Math.abs(p.x - b[0]), pz = b[3] + .7 - Math.abs(p.z - b[1]); if (px <= 0 || pz <= 0) continue; if (px < pz) { p.x += Math.sign(p.x - b[0] || 1) * px; p.vx = 0; } else { p.z += Math.sign(p.z - b[1] || 1) * pz; p.vz = 0; } if (p.state === 'glide') { const card = px < pz ? (Math.cos(p.yaw) >= 0 ? 0 : Math.PI) : Math.sin(p.yaw) >= 0 ? Math.PI / 2 : -Math.PI / 2; p.yaw += wrap(card - p.yaw) * Math.min(1, dt * 6); p.gs = Math.max(12, p.gs - dt * 25); } }
    if (!ix && !iy && p.state === 'ground' && g.jet.state === 'coming') p.cam += wrap(Math.atan2(g.jet.to.x - p.x, g.jet.to.z - p.z) - p.cam) * Math.min(1, dt * 1.6);   // look where it will land
    const j = g.jet; if (j.state !== 'fly' && Math.abs(j.y - p.y) < 14 && j.y > p.y - 2) { const dx = p.x - j.x, dz = p.z - j.z, d = Math.hypot(dx, dz) || .1; if (d < 4.2) { const q = Math.min(4.2 - d, dt * 14), side = d < .5 ? [Math.cos(j.yaw), -Math.sin(j.yaw)] : [dx / d, dz / d]; p.x += side[0] * q; p.z += side[1] * q; } }
    const f = ground(p.x, p.z, Math.max(was, p.y), o);
    if (p.state === 'ground') { if (p.y - f > 1.3) { p.state = 'air'; p.vy = 0; p.coy = .12; } else p.y = f; }
    else if (p.y <= f) { p.y = f; p.land = p.state === 'glide' || p.vy < -20 ? .28 : 0; p.state = 'ground'; p.vy = 0; }
    else if (p.state === 'air' && p.vy < -26 && p.y - f < 13 && p.y - f > 3) open(p);                                                      // the coat catches him if you forget
    if (p.state === 'ground') { if (f < 0) { p.wet = 1.4; [p.x, p.y, p.z] = p.safe; p.vx = p.vz = 0; } else if (Math.hypot(p.vx, p.vz) < 30) p.safe = [p.x, p.y, p.z]; }
    p.pose = p.state === 'glide' ? 'glide' : p.state === 'air' ? p.vy > -4 ? 'jump' : 'fall' : p.land > .05 ? 'land' : p.call > 0 ? 'call' : Math.hypot(p.vx, p.vz) > 2 ? 'run' : 'idle';
  }
  function camera(g, f) { const p = g.p, gl = p.state === 'glide' || p.state === 'air' && p.vy < -14, up = gl ? 7 : 4.6; let d = gl ? 14 : 11; while (d > 5 && blocked(p.x - Math.sin(p.cam) * d, p.y + up, p.z - Math.cos(p.cam) * d, 1, g.o)) d -= 1; p.cd += (d - p.cd) * (d < p.cd ? .5 : .08); p.up = (p.up ?? up) + (up - (p.up ?? up)) * .08; p.tl = (p.tl ?? -.2) + ((gl ? -.3 : -.2) - (p.tl ?? -.2)) * .08; return { x: p.x - Math.sin(p.cam) * p.cd, y: p.y + p.up, z: p.z - Math.cos(p.cam) * p.cd, yaw: p.cam, pitch: p.tl, roll: p.bank * -.12, f }; }
  const hint = g => { const j = g.jet, p = g.p; if (!p) return j.state === 'fly' ? 'Land, get out' : 'Landing'; return j.state === 'coming' ? 'Jet on its way' : close(g) ? 'Get in' : j.y < p.y - 7 && Math.hypot(j.x - p.x, j.z - p.z) < 42 ? 'Jet is below you' : 'Call jet'; };
  const tip = g => { const p = g.p; return !p ? '' : p.wet ? 'Fished out' : p.state === 'glide' ? 'A: fold wings' : p.state === 'air' ? 'A: open wings' : 'A: jump  B: sprint'; };
  return { sprite, stamp, boxes, ground, blocked, spot, send, jetStep, button, jump, fold, step, out, camera, hint, tip, close, GEAR, H, wrap };
})();
