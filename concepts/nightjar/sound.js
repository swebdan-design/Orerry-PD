// HUSH generative music (Synth Centric, MIT) compiled to WebAssembly, streamed in short chunks.
const Sound = (() => {
  const F32 = Float32Array, RATE = 44100, N = 2048; let ctx, x, gain, next = 0, timer, want = false, booting; const mute = [0, 0, 0, 0, 0, 0], VOL = [.7, .95, .75, .7, 1, .35];
  const env = { sinf: Math.sin, cosf: Math.cos, tanf: Math.tan, expf: Math.exp, powf: Math.pow, exp2f: v => 2 ** v };
  let world = [0, .5, .3, .3, .3, .4, .4, -1, 0], play = [0, 0];
  async function load() { const b = Uint8Array.from(atob(NIGHTJAR_WASM), c => c.charCodeAt(0)); x = (await WebAssembly.instantiate(b, { env })).instance.exports; x.nj_init(RATE, 1, 1982); mute.forEach((m, i) => m && x.nj_vol(i, 0)); }
  const pump = () => { if (!ctx || ctx.state !== 'running') return; if (next < ctx.currentTime) next = ctx.currentTime + .05;
    x.nj_env(...world); x.nj_play(...play);
    while (next < ctx.currentTime + .28) { const p = x.nj_render(N), d = new F32(x.memory.buffer, p, N * 2), b = ctx.createBuffer(2, N, RATE), L = b.getChannelData(0), R = b.getChannelData(1); for (let i = 0; i < N; i++) { L[i] = d[2 * i]; R[i] = d[2 * i + 1]; } const s = ctx.createBufferSource(); s.buffer = b; s.connect(gain); s.start(next); next += N / RATE; } };
  async function set(on) { want = on; if (on && !ctx) { const A = window.AudioContext || window.webkitAudioContext; ctx = new A({ sampleRate: RATE }); gain = ctx.createGain(); gain.gain.value = .9; gain.connect(ctx.destination); ctx.resume(); booting = load(); }
    await booting; if (!ctx) return; if (want) { await ctx.resume(); clearInterval(timer); timer = setInterval(pump, 40); pump(); } else { clearInterval(timer); await ctx.suspend(); } }
  document.addEventListener('visibilitychange', () => { if (!ctx || !want) return; document.hidden ? ctx.suspend() : ctx.resume(); });
  const str = p => { const u = new Uint8Array(x.memory.buffer); let s = ''; while (u[p]) s += String.fromCharCode(u[p++]); return s; };
  return { set, get on() { return want; }, world: (...a) => world = a, play: (b, s) => play = [b, s], toggle: i => { mute[i] = mute[i] ? 0 : 1; if (x) x.nj_vol(i, mute[i] ? 0 : VOL[i]); }, mute,
    seed: s => x && x.nj_seed(s), view: () => x ? { on: want, chord: str(x.nj_chord()), section: x.nj_section(), level: mute.map((_, i) => x.nj_level(i)) } : { on: false, chord: '', section: 0, level: [0, 0, 0, 0, 0, 0] } };
})();
