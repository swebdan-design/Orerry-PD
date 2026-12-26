// node tests/rules.js   Needs Playwright with Chromium. Plays the rules by hand and exits 1 if one breaks.
const { chromium } = require('playwright'), path = require('path');
(async () => { const b = await chromium.launch(), p = await b.newPage(); let bad = 0; p.on('pageerror', e => { bad++; console.log('ERROR', e.message) })
  await p.goto('file://' + path.resolve(__dirname, '../concept/index.html')); await p.waitForTimeout(400)
  const T = async (n, f) => { const r = await p.evaluate(f); if (!r) bad++; console.log(r ? 'ok  ' : 'FAIL', n) }
  await p.evaluate(() => { paused = true; window.run = (s, f) => { for (let i = 0; i < s * 60; i++) { if (f) f(i); advance(1 / 60) } }; window.clean = () => { reset(); auto.on = false; for (const k in key) key[k] = 0; P.car = null; cars.length = folk.length = 0; for (const d of JOBS) d.done = 1; godT = 0 } })
  await T('taking a car in the dark breaks the line', () => { clean(); P.x = P.z = 36; const a = car(Fleet.rook, 36, 36, 0); enter(a); openCase(); leave(); litNow = 0; seen = false; enter(car(Fleet.cuckoo, P.x + 1, P.z, 0)); return shrike.end })
  await T('taking one in the light does not', () => { clean(); P.x = P.z = 36; const a = car(Fleet.rook, 36, 36, 0); enter(a); openCase(); leave(); litNow = 1; enter(car(Fleet.cuckoo, P.x + 1, P.z, 0)); return !shrike.end })
  await T('a shot lamp darkens the street', () => { clean(); const l = lamps.find(l => l.x > 100 && l.z > 100); P.x = l.x + sin(l.a) * 9; P.z = l.z + cos(l.a) * 9; P.cam = P.h = l.a + PI; P.gun = 1; key.a = 1; run(.3); return !l.on && light(l.x, l.z) < .01 })
  await T('a till pays and is noticed', () => { clean(); P.x = TILLS[0].x; P.z = TILLS[0].z; P.gun = 1; P.cash = 0; key.y = 1; run(2); return P.cash > 0 && heat > 0 })
  await T('heat fades in an unlit alley', () => { clean(); P.x = P.z = 36; heat = 3; last = { x: 500, z: 500 }; run(25); return heat == 0 })
  await T('standing by a policeman gets you nicked', () => { clean(); P.x = 150; P.z = 6; heat = 1; person('cop', 151, 6, 0, { gun: 1, on: 1 }); run(4); return washed[0] == 'NICKED.' })
  await T('the drawbridge: slow gets wet, fast gets over', () => [8, 22].map(v => { clean(); enter(car(Fleet.kestrel, JUMP * PITCH, CZ0 - 6, 0, null, v)); run(3, i => key.a = i < 20); return !!P.car }).join() == 'false,true')
  await b.close(); process.exit(bad ? 1 : 0) })()
