// The handheld's shell: buttons, keys, touch, sound switch and the frame loop. Shared by Aphelion and Afterimage.
// A game provides: step(dt), draw(), touch(x, y), go(name), and auto, which is on while the game plays itself.
const key = {}, hit = {}, auto = { on: true }
const calm = matchMedia('(prefers-reduced-motion:reduce)').matches   // no flashes, and nothing moves until asked
let paused = calm
const ui = () => { for (const [id, on, a, b] of [['auto', auto.on, 'Autopilot', 'Autopilot'], ['snd', Sound.on, 'Sound off', 'Sound on'], ['pause', paused, 'Play', 'Pause']]) { $(id).textContent = on ? a : b; $(id).classList.toggle('on', on && id != 'pause'); if (id != 'pause') $(id).setAttribute('aria-pressed', on) } }
const press = k => { if (!key[k]) hit[k] = 1; key[k] = 1; if (auto.on || paused) { auto.on = false; paused = false; ui() } }
function padStart() {
  document.querySelectorAll('[data-k]').forEach(b => { const k = b.dataset.k, up = () => { key[k] = 0; b.classList.remove('on') }
    b.onpointerdown = e => { e.preventDefault(); try { b.setPointerCapture(e.pointerId) } catch {} b.classList.add('on'); press(k) }
    b.onpointerup = b.onpointercancel = b.onlostpointercapture = up; b.oncontextmenu = e => e.preventDefault()
    b.onkeydown = e => { if ((e.key == 'Enter' || e.key == ' ') && !e.repeat) { e.preventDefault(); press(k) } }; b.onkeyup = up })
  const KM = { ArrowLeft: 'left', ArrowRight: 'right', ArrowUp: 'up', ArrowDown: 'down', z: 'a', x: 'b', c: 'r', v: 'y', s: 'x', a: 'l' }, kk = e => KM[e.key] || KM[e.key.toLowerCase()]
  addEventListener('keydown', e => { const k = kk(e); if (k && !e.ctrlKey && !e.metaKey && !e.altKey) { e.preventDefault(); if (!e.repeat) press(k) } })
  addEventListener('keyup', e => { const k = kk(e); if (k) key[k] = 0 }); addEventListener('blur', () => { for (const k in key) key[k] = 0 })
  $('auto').onclick = () => { auto.on = !auto.on; for (const k in key) key[k] = 0; paused = false; ui() }; $('pause').onclick = () => { paused = !paused; ui() }; $('snd').onclick = async () => { await Sound.set(!Sound.on); ui() }
  $('bot').onpointerdown = e => { const r = $('bot').getBoundingClientRect(); if (auto.on || paused) { auto.on = false; paused = false; ui() } touch((e.clientX - r.left) / r.width * 256, (e.clientY - r.top) / r.height * 192) }
  document.querySelectorAll('[data-go]').forEach(b => b.onclick = () => { for (const k in key) key[k] = 0; go(b.dataset.go); auto.on = false; paused = false; ui(); $('unit').scrollIntoView({ block: 'nearest' }) })
  document.addEventListener('visibilitychange', () => { if (document.hidden && Sound.on) { Sound.set(false); document.body.dataset.was = 1 } else if (!document.hidden && document.body.dataset.was) { delete document.body.dataset.was; Sound.set(true) } })
  let last = 0; const frame = t => { requestAnimationFrame(frame); const dt = min(.05, (t - last) / 1000 || .016); last = t; if (!paused) { step(dt); draw() } }
  ui(); step(.016); draw(); requestAnimationFrame(frame) }
const flip = () => { tctx.putImageData(im, 0, 0); bctx.putImageData(bim, 0, 0) }
