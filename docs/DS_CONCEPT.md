# ORRERY for Nintendo DS: concept

By Synth Centric. A concept, not a build plan yet.

This isn't a port. It's ORRERY rethought for a machine with two screens, a stylus, a microphone and a hinge. The music, the palette and the idea stay the same: music you keep alive by turning it. The way you hold and play it changes.

---

## 1. What carries over, and what doesn't

**Kept exactly:**
- **The look.** Two tones only: warm near-black (24,22,19) and warm off-white (226,219,200), the same dithered halos, and the same pixel fonts redrawn at DS size. No colour, even though the DS has it. That restraint is what makes it ORRERY.
- **The core idea.** You play a note by turning, record it into a ring, and the ring spins on its own, slows down and eventually dies unless you push it again.
- **Nothing out of key**, the same scales, and the same generators with the same names and characters.
- **The album:** the nine scenes, by Synth Centric, in the same arcs.
- **The rules:** no seeds, no codes, no network features, nothing called "AI".

**Changed, because the DS is a different instrument:**

| Playdate | DS |
|---|---|
| The crank | **The wheel:** circle the stylus on the touch screen |
| One 400×240 screen | **Two 256×192 screens**: the orrery above, your hands below |
| Crank docked = album mode | **Lid closed = album mode**: screens off, music keeps going |
| Tilt (accelerometer) | **Breath:** blow into the mic to push the rings |
| Buttons pick degrees | Buttons still pick degrees; the wheel's position adds expression |
| Two rings (CPU) | **Three rings**, using the DS's hardware voices (see §6) |

---

## 2. The two screens

**Top screen: the orrery.** It's for watching, never touched. The rings become actual orbits round a small sun at the centre. Each recorded ring is a planet on its orbit, and its orbit speed is its momentum. Planets slow as they lose momentum, wobble as they detune, and fade out when they die. Generators show as small moons and dust:
- MOTE: drifting specks.
- CHIME: a ring of evenly spaced bells.
- RAIN: falling streaks.
- SWELL: the sun breathing.

This screen replaces the play screen's rings with something you'd leave running on a desk.

```
 ┌──────────────── TOP ─────────────────┐
 │ D DORIAN                    84 BPM   │
 │            .  ·    .                 │
 │        ╭───────○───────╮             │
 │      ╭─┼──╮         ╭──┼─╮           │
 │      │ ●  │   ☉     │  ◐ │           │  ● ◐ planets = rings
 │      ╰─┼──╯         ╰──┼─╯           │  ☉ the sun = live voice
 │        ╰───────────────╯             │
 │    ·        .       ·    .           │
 └──────────────────────────────────────┘
```

**Bottom screen: your hands.** It changes with what you're doing:
- **PLAY:** the wheel, a large ring you circle with the stylus. Ring slots sit along the bottom edge, with a REC button.
- **TANK:** the generators as touchable tiles. Tap one to toggle it; drag up and down to set its density.
- **A generator's page:** you touch the world directly (§5).
- **DRUMS:** a 16×6 grid you tap.
- **SYNTH and MIX:** sliders you drag. These are much faster than the crank-and-row model, because touch is direct.

```
 ┌──────────────── BOTTOM (touch) ──────┐
 │ PLAY   TANK   SYNTH   MIX   ALBUM    │  tabs (also L/R)
 │                                      │
 │            ╭─────────╮               │
 │         ╭──╯    ·    ╰──╮            │
 │        │   ↻ circle here │           │  the wheel
 │         ╰──╮         ╭──╯            │
 │            ╰─────────╯               │
 │  [RING 1] [RING 2] [RING 3]   ( REC )│
 └──────────────────────────────────────┘
```

---

## 3. Playing: the wheel

The crank's genius is that turning speed is expression and stopping lets the note spin down. The wheel keeps both:
- **Pitch.** The D-pad and buttons pick the scale degree, as on Playdate. The direction you circle (clockwise or anticlockwise) picks up or down, so it's the same eight-notes-per-octave grid. Left-handed players can use ABXY as the D-pad (a setting).
- **Expression.** Circling speed sets loudness and how open the filter is.
- **Stopping.** Lift the stylus and the note spins down with momentum, just as when the crank stops.
- **New: radius.** Circling near the centre is darker and closer; circling near the rim is brighter and wider in stereo. The crank can't do this, and it gives the DS version its own touch.
- **Rocking.** Flicking the stylus back and forth across the wheel trills, the same gesture as rocking the crank.

**Recording:** tap REC (or hold Down, as on Playdate), play, then tap REC again. The phrase snaps to 1, 2, 4 or 8 bars and becomes a planet on the top screen.

**Pushing a ring:** tap its slot to focus it, then circle to push it (or circle backwards to brake). Or **blow into the mic**: a sustained breath pushes every ring a little, like blowing on a pinwheel. It's the most DS thing in the design, and it replaces tilt.

---

## 4. Lid closed: album mode

On Playdate, docking the crank hands the music to the album. On DS, **closing the lid** does it. The game turns both backlights off (it doesn't sleep, so the music keeps going through the headphones), and the album or your piece plays and evolves on its own. Open the lid and you're back in control, mid-phrase.

That makes the DS a pocket ambient player. A "ring down" setting lets the piece end with its spin-down and then sleep properly, which saves the battery.

---

## 5. The generators, by touch

Every generator page becomes something you touch directly, not only a list of settings:
- **SILT** comes home: Synth Centric's SILT was a DS piece first. You place lilies straight onto the pond with the stylus, drag stones A and B anywhere, and tap the water to drop a ripple by hand. It's the full original idea, not the D-pad compromise.
- **RAIN:** draw a cloud across the top of the page. Its width sets how far the rain spreads in pitch, and how dense you draw it sets how hard it rains. Tap to start a gust.
- **CHIME:** a circle of bells. Tap bells on and off to draw the euclidean pattern yourself, then drag to rotate it.
- **ORBIT:** drag the arpeggio's path round the chord's notes (up, down, or a shape you draw).
- **DRIFT:** the acid line's 16 steps as a strip you tap. ACID is a slider.
- **ECHO:** speak or sing into the mic and ECHO answers in key. The same idea as on Playdate, with a better input for it.
- **MOTE, ROOT, SWELL:** simple touch areas, with density as height and register as left to right.
- **DRUMS:** the 16×6 grid is simply tapped, which is far faster than the D-pad.

---

## 6. Sound: making it work on the DS

The DS's ARM9 runs at 67 MHz, slower than Playdate's 168 MHz Cortex-M7, so the Playdate engine can't simply be recompiled. But the DS has something Playdate lacks: **16 hardware sound channels** on the ARM7, mixed in hardware. Channels 8–13 can be square-wave generators and 14–15 noise generators, and two **capture units** can record the output back into memory.

The plan is to let the hardware do the heavy lifting:
- **Voices are hardware channels.** No software oscillators. Each voice is a looping wavetable or a short PCM sample played on its own channel at its own pitch. There are 16 channels against Playdate's 14 voices, so there's room for **three rings**.
- **The filter becomes wavetable crossfades.** The DS has no hardware filter, so each instrument ships as about 8 wavetables pre-rendered from dark to bright. The wheel's speed and radius pick and crossfade between them, so "open the filter" still works and costs nothing at run time.
- **Hardware square waves** cover the 8-bit parts: CHIME's clicks and the RAIN pizzicato tick.
- **Noise channels** cover the drums: the hat, open hat and snare's noise. The drums are otherwise short PCM samples rendered from the same 808 synthesis as on Playdate.
- **The tape delay uses a capture unit.** The output is captured into a ring buffer and fed back at lower volume on a spare channel: a true hardware echo, with a slight wobble from modulating its playback rate.
- **Reverb** is a small software network on the ARM9 at 16 kHz, fed by the second capture unit. It's the one software DSP step, and it has a budget.
- **The composer stays on the ARM9:** generators, harmony and rings, exactly as on Playdate, just driving hardware channels instead of a software mixer. Most of `harmony.c`, `music.c` and `scenes.c` reuse directly.
- **Output** is 32 kHz, the DS's native mixer rate.

Result: the music is the same, played on different instruments. It will sound a little more "DS", with less smoothing, which suits it.

---

## 7. Other DS features

- **Mic sampling:** hold the slot and speak to give a ring a sampled voice, as on Playdate, but with the DS mic it's the main way to do it.
- **Saves:** four slots on the SD card through the flashcart (libfat). The settings file is separate. The save format matches the Playdate version's, so a piece moves between the two by copying the file. That's a manual file copy, not a network feature.
- **Shoulder buttons:** L and R switch bottom-screen tabs. Holding L while circling plays an octave down; holding R plays an octave up.
- **Start:** pause, with the album still playing. **Select:** quick save to the last slot.

**Deliberately left out:**
- **Wireless and Download Play** (no network features).
- **The colour palette.**
- **GBA-slot accessories.**

---

## 8. How it gets made

- **Platform:** homebrew. Built with devkitARM and libnds, run from a flashcart or emulator, and distributed on itch.io like Synth Centric's other work. It isn't an official Nintendo release and can't carry Nintendo branding. The store page would say "for Nintendo DS (homebrew)".
- **Code shared with Playdate:** `harmony.c`, the generator and scene logic in `music.c`, `scenes.c`, `save.c` and CORROSION (unchanged).
- **Code new for DS:**
  - An ARM7 sound driver: channel allocation and the capture-unit delay.
  - The wavetable bank.
  - A two-screen UI on the DS's tile and sprite engines. The orrery is sprites plus a bitmap layer.
  - Touch and mic input.

**Phases:**
1. **Sound proof.** One hardware voice and the wavetable "filter", running one album scene on DS hardware. This proves the sound before anything else.
2. **The wheel and the rings:** live play and recording on the bottom screen, the orrery on the top.
3. **Generators and their touch pages,** SILT first.
4. **TANK, DRUMS, SYNTH, MIX, the album and lid mode.**
5. **Device testing on a real DS Lite and DSi,** then release.

---

## 9. Open questions for Synth Centric

1. **Three rings or two?** The DS's hardware voices can afford three. Two matches Playdate.
2. **Colour:** is strictly two-tone right, or one accent colour on the top screen only?
3. **Mic breath** to push the rings: charming or gimmicky?
4. **Name:** ORRERY, or a sub-title (for example ORRERY: TWIN)?
5. **DSi:** should it use the DSi's faster mode where available, for a bigger reverb?
