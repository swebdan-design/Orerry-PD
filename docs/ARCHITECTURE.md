# ORRERY — architecture

## Layout

```
src/
  orr.h          constants, xorshift32 (the only randomness; never shown or saved)
  harmony.c/h    keys, scales, degree → MIDI, snapping, the ring chord
  dsp.c/h        the voice pool (12 voices, 4 for generators), voice types,
                 reverb, tape delay, speaker profile, limiter
  music.c/h      the engine: live voice, rings, generators, scenes, endings,
                 the command queue, the screen snapshot, note events
  scenes.c       the album (docs/SCENES.md)
  save.c/h       the slot format
  gfx.c/h        1-bit renderer into the Playdate frame layout
  font.c         Synth Centric's pixel fonts (from the ETCH series)
  ui.c/h         screens, input, settings, slots, particles
platform/
  main.c         the only file that touches the Playdate SDK
  syscalls.c     newlib stubs for the device (from ETCH CRANK)
host/sim.c       drives ui.c + music.c on a desktop: screens, audio, soak
tests/           host tests
corrosion/       CORROSION from ETCH, unmodified (SHA256SUMS checked by make)
```

## Two contexts

The audio callback runs `music_render()`. Everything musical happens there: commands are drained, a **control frame** runs every 1470 samples (30 a second) and a **sixteenth-note clock** drives the generators sample-accurately. Nothing in the audio path allocates, draws or touches files; every buffer is static.

The update loop runs `ui_frame()` at 30 fps. It reads buttons, crank and accelerometer, posts **commands** to a lock-free single-producer queue, reads a **view snapshot** written at each control frame, and drains a **note-event** queue to spawn particles. Torn reads of the snapshot are harmless (it's only drawn).

Save and load go through a **stage**: `CMD_STAGE_OUT` copies the piece into it on the audio side and raises a flag; the update loop then serialises it. Loading fills the stage and posts `CMD_STAGE_IN`. Pause and exit stage the piece directly from the update loop, because there may be no next frame.

## The live voice (control frame)

Crank degrees accumulate between frames. Speed is smoothed (one-pole, about 80 ms). Above the 2° dead zone, energy approaches `(speed − 2) / 38` with a fast attack; below it, energy decays with a time constant set by the peak of the gesture (1.5–4 s). Energy maps to level (−30 → 0 dB, with a soft floor to silence) and cutoff (300 Hz → 6 kHz). Degree = button layer × 2 + direction. A reversal within 4 frames of the last is a rock and re-pitches the same voice; anything else crossfades to a new voice over about 20 ms.

## Rings

A recording stores the live voice's own control frames (degree, octave, energy, legato flag): the gesture, not audio. Playback re-synthesises it, so key and scale changes re-map it. Each ring drives its own expressive channel, scaled by momentum: level (−36 dB at 0.05 → 0 dB at 1.0), cutoff (×0.25–1.0) and a slow pitch wander up to ±8 cents that grows as momentum falls. Momentum falls linearly over the MOMENTUM setting; at zero the ring fades over 2 s and its slot empties.

The **ring chord** is a per-pitch-class weight, decayed with a one-bar time constant and refreshed from every sounding ring each frame. Its four strongest in-scale pitch classes are published each beat.

## Generators

Effective density = density × (0.3 + 0.7 × average ring momentum) × the end fade.

* **MOTE:** first-order Markov steps (seconds and thirds favoured) pulled toward chord tones; register follows tilt X. Up to 6 notes a bar. Sine bell.
* **ORBIT:** arpeggio of the chord's tones over two octaves; eighths, quarters or halves by ring momentum; up, down or random, changing every 16–32 bars. Pluck.
* **DRIFT:** `corr_generate` with the sparse or minimal grammar at half tempo, reseeded internally each piece (never shown), mutated with `corr_mutate(EVO_DRIFT)` every 8 bars, snapped into the current scale. Resonant saw with slides.
* **ECHO:** listens for phrases (onsets, then 1.5 s of quiet), answers once within 1–3 s with the same rhythm and contour, 1–3 notes swapped for chord tones and sometimes moved by a third. In CALL it also answers ring 1.
* **CHIME:** euclidean k-of-n (3–7 of 8–16), rotating every 8 bars, upper-octave chord tones. Two-operator FM bell.

## Sound

Voices: two polyBLEP oscillators (saw/square mix, ±6 cents) into a zero-delay-feedback state-variable low-pass, or sine/FM/sample oscillators. A shared ping-pong tape delay (dotted eighth, 35% feedback, 0.3 Hz wobble) feeds a Freeverb-style reverb (four combs, two all-passes, about a 10 s tail, darkened). Then a DC blocker, the speaker profile (a cut below about 120 Hz), and a soft limiter.

## Built against the real SDK

Playdate SDK **3.1.2** (Linux), `arm-none-eabi-gcc` 13.2.1. Built with `make`: `platform/main.c` compiled against the real `pd_api.h` with no changes, and both the device and Simulator builds have no warnings. Device `.elf` sizes: text 81,204 B, data 688 B, bss 1,339,828 B (~1.28 MB, as expected; not yet booted).

## Run in the real Simulator (SDK 3.1.2, Linux)

`tools/sim_walk.py` (with `--video`, a ~100 s screen and sound recording to `build/simulator/orrery_sim.mp4`, not committed) drives the Simulator headless (Xvfb, xdotool, a PulseAudio null sink) through the whole walkthrough: boot card, title, first-run cards, PLAY, cranking in all four button layers, spin-down, rocking, recording two rings, push and brake, overdub, TANK, ALBUM (BINARY loaded, crank docked), SLOTS save and load, SETTINGS, About, quit, relaunch and resume. Everything worked first time with no code changes and no crashes.

* **Screens:** settings, About, TANK, slots and album match the host renders pixel for pixel; the only differing pixels are state (the SAVED notice, the build date, the selected row, moving rings).
* **Drawing straight into the frame** works: the Simulator shows `getFrame()` and nothing clears it.
* **Autosave:** quitting the Simulator (Ctrl+Q, `kEventTerminate`) writes `Data/com.synthcentric.orrery/last.orr`; the relaunch offers RESUME LAST PIECE? and A brings back the key, scale and rings.
* **Audio:** no gaps while playing. The sound goes quiet only while the system menu is open (the game is paused) and while the Simulator quits. That is the Simulator's behaviour, not ORRERY's; confirm on the device (phase 6).
* **Driver notes (decided):** the Simulator opens a "test on a Playdate" notice and a mailing-list prompt on launch; the driver closes both with Escape. The system menu opens with Escape and starts on *volume*, so *view* is one row up. Its value follows the current screen, so the driver counts steps from there.

## The expansion (December 2026, asked for by Synth Centric)

* **Nine generators.** CHIME now starts off and plays quieter (velocity 0.055, was 0.09). New: **ROOT** (the ring chord's strongest pitch class as a bass, VT_BASS: sine plus a little second harmonic, softly saturated), **RAIN** (pizzicato rainfall on the control frame, off the sixteenth grid, with a 23-second gust cycle; VT_PIZZ), **SILT** (a pond: bursts of two to five bubbles that rise into their note, VT_BUBBLE, and sometimes a low surface bell) and **SWELL** (a slow pad, VT_PAD). Every note still passes through `harm_snap`/the ring chord; a bubble's pitch rises *into* an in-key target.
* **Voices:** pool 12 → 14, generator budget 4 → 6. When the budget is full the *quietest* generator note is stolen (was the oldest), so a fading raindrop goes before a bass note that is still sounding. `make soak` (all nine at 10): max 12 of 14 voices, clean; host cost about 8% more than before (136× → 126× realtime). **Device CPU is still unmeasured**; if phase 4 runs short, ORR_GEN_VOICES back to 4 is the first lever after the reverb savings.
* **SYNTH and MIXER screens** set 27 sound parameters (`P_...` in `music.h`) through one command, `CMD_PARAM`. They are global and live in `settings.bin` (now `ORS2`; `ORS1` files are migrated, keeping glide and wave). Pieces still store glide and wave for format compatibility, but loading a piece no longer changes the sound settings. Defaults reproduce the 1.0 sound exactly.
* **FX** in `dsp_master`: the reverb return, delay send, wobble depth and feedback are now variables; TONE is a one-pole master low-pass and DRIVE a soft saturator before the limiter (two multiplies and a divide per sample).
* **Saves:** version 2 writes a generator count; version 1 (five generators) still loads, with the four new generators off.
* **Album scenes are unchanged:** they script the first five generators (`ORR_SCENE_GENS`) and keep the new four off.
* **Decided myself:** ROOT on by default (it only plays once rings make a chord); RAIN, SILT and SWELL off; level 7 of 10 = unity so every part can be lifted as well as lowered; GLIDE and OSC MIX moved from SETTINGS to SYNTH (as WAVE).

## Build 3: the engine at 22.05 kHz (after build 2 failed on hardware)

Build 2 played with glitches, distortion and dropouts on a real Playdate: the audio callback overran. Its own estimate had warned of this (full load 70% of the core at CPI 1.5, 117% at 2.5). Build 3:

* **The whole engine runs at 22.05 kHz** and is upsampled 2x to 44.1 kHz on output (even samples direct, odd samples a four-point (-1, 9, 9, -1)/16 interpolation). ETCH CRANK does the same at 32.7 kHz. Everything is still sounded below 9.3 kHz (filter cutoffs are capped at 0.42 × the engine rate), which the Playdate's speaker cannot reproduce anyway. Per-sample constants designed at 44.1 kHz were rescaled; the microphone sample (recorded at 44.1 kHz) is stepped accordingly; the reverb keeps its half-length lines, now at the engine rate. The output has 1 dB more headroom for the interpolator's overshoot.
* **The reverb runs a block at a time**, one comb or allpass across all 32 samples, so its state stays in registers; the master stage hoists its settings out of the loop.
* **Result** (qemu, M instructions a second; % of core at CPI 1.0 / 1.5 / 2.5): idle 12.7 (8 / 11 / 19), two rings 23.1 (14 / 21 / 34), full load 40.2 (24 / 36 / 60). Build 2 was 24.1, 44.8 and 78.7.

## Build 4: still dropping out on hardware

Build 3 was better on the device but still dropped out badly, at instruction counts (12–40 M/s) that should fit. So the remaining cost is the kind qemu cannot see: cache misses, branches and divides on a Cortex-M7 running from SDRAM. Build 4 goes after those:

* **128-sample blocks, not 32.** Every block runs all the voice, reverb, master and upsampler code once; on a core with a few KB of instruction cache, four times fewer passes means four times fewer refills from SDRAM. ETCH CRANK uses 128.
* **Voices decide their type once a block.** `voice_run` was one loop with a `switch` on the voice type every sample. It's now three passes: pitch, then the oscillator and filter in a loop of their own per type, then envelope, gain and mix. Same arithmetic, no per-sample branching on type.
* **No divides per sample.** The master's soft knee and ROOT's bass saturator were `x / (1 + |x| k)`, a 14-cycle VDIV per sample per channel or voice; both are polynomials now.
* **Only changed rows go to the display** (ETCH CRANK's rule), with a full refresh once a second, instead of all 240 rows 30 times a second.
* qemu: idle 12.2, two rings 21.2, full 34.9 M/s. The instruction counts barely move; the gains are in cycles per instruction, which only the device can show.

## Build 6: no file writes while playing; one reverb; a load meter

* **Settings are saved when the game pauses** (system menu, lock, exit), not 1.5 s after a change. A file write on the Playdate can hold up the audio callback; with the generator pages, settings change often.
* **One comb network for both sides.** The send is summed to mono for the four combs; each side keeps its own allpass chain, fed a different mix of the combs, for width.
* **SETTINGS shows the audio load** measured on the device: milliseconds spent in the callback against the audio made, from the SDK's millisecond clock (the device has no finer clock a game may read). Over two seconds the sum is a fair average; the worst block is coarse (a whole millisecond or none).
* qemu: idle 11.7, two rings 20.7, full 35.3 M/s.

## Build 7: audio rendered ahead

Build 6's meter on the device, two rings and all nine generators: average load 44%, worst block 128%. The average fits; single blocks don't. So on the device the engine now renders into a 46 ms FIFO at the start of each update frame, and the audio callback only copies out of it: a slow block is absorbed by the buffer. When the update loop stops (the system menu) the callback renders the shortfall itself, as before. One core, so the callback (which preempts the update loop) never renders while the update loop is rendering. The Simulator calls back from its own thread, so there the callback still renders for itself. Cost: about 46 ms more latency from crank to sound. SETTINGS shows the load and the number of GAPS (callbacks the FIFO could not fill).

## Build 8: SYNTH reaches the rings; a filter section; input

* Every SYNTH setting now reaches voices already sounding, every control frame (WAVE, DETUNE, SUB and RESONANCE were set only when a note started, so a ring kept its old sound until it changed note).
* New rows: FILTER (low, band or high pass: the SVF computes all three, so free), RELEASE, EXPRESSION (how far crank speed opens the filter), ENVELOPE (per-note filter envelope) and an LFO on the cutoff (computed once a frame). BRIGHTNESS is now CUTOFF. All cost nothing per sample beyond the existing filter, except that a long RELEASE keeps voices sounding longer.
* Settings file ORS4 (ORS3 migrated).
* A D-pad tap pressed and released between two frames (when frames run long) is no longer lost.
* The crank moves a setting one step per 36° (360° over the row's range), not 20°; TANK density too.

## Build 9: DRUMS

An 808-style step sequencer as the tenth TANK row, built for the CPU budget: the six drums are synthesised once at boot (`src/drums.c`: kick and tom from pitch-swept sines, snare from tones and noise, clap from three noise bursts, the hats from the 808's six inharmonic square waves, high-passed) into 2.5 s of 16-bit samples at the engine rate (about 110 KB). A hit is then a sample read with linear interpolation for TUNE: about a dozen instructions a sample, at most six hits (one per drum), outside the voice pool, so drums never steal a note. Steps fire on the engine's sixteenth, sample-accurate; SWING delays the off-beat steps by a sample count. Save version 4 (pattern and on/off in the piece), settings ORS5.

## Build 10: two rings; the menu keeps playing

* **Two recordable rings** (`ORR_REC_RINGS`), at Synth Centric's request after the device meter: each ring is a full synth voice and the rings were the load that tipped the device over. A third recording replaces the quieter ring; older pieces load their first two rings. (Build 12: the album scenes too.)
* **Nothing is written when the system menu opens.** The piece and the settings were saved on kEventPause; those file writes held up the audio, which is why the music stopped when the menu came up. They are now written on lock and exit only. While the menu is open the update loop stops, so the audio callback renders for itself (build 7's fallback).

## Build 11: review and optimisation

* **Review.** The host tests, the screen tour and a 10-minute soak under AddressSanitizer and UBSan; `-Wshadow`, `-Wdouble-promotion` and clang-tidy's analyser and bugprone checks over every file. Found and fixed: the tape delay could read one sample past its buffer (a read position just under zero rounds up to the buffer length in float), on the device a read of whatever memory followed it, a possible click; and a shadowed variable in the drum loader that was correct only by accident.
* **The master stage holds its state in locals** for the block (each global costs an address load on the device build), builds the reverb's mono send in the delay loop, computes the tape wobble once a block, and skips the speaker filter on headphones: `dsp_master` 7.7 → 6.3 M/s.
* **File operations brace the FIFO:** before any read or write the device fills the audio FIFO to about 180 ms, so saving to a slot doesn't run the audio dry.
* **SYZYGY**, the album's bonus track: an 808 groove (scenes can now carry a DRUMS pattern with in and out times).
* qemu now: idle 10.3, two rings 19.4, full 28.6 M/s (from 24.1, 44.8 and 78.7 in build 2).

## Build 12: two rings everywhere

Synth Centric: two rings, full stop. The album scenes now load at most two rings too (BINARY keeps its phasing pair, APHELION its first two rings), and the play screen shows the two rings either side of the live note. The engine's arrays and the save format still hold four, so older saves load (their first two rings).

## Build 13: the album's mix; START and STOP

* **The album mix** sits under the player's mixer (`album_mix`, on while a scene is loaded): the rings +10 dB, MOTE's bells −10 dB, ORBIT −6, DRIFT −4, CHIME −5, ECHO +4, the drums −15. `dsp.warm` makes notes started in a scene slower and warmer: bells swell in over 180 ms and ring 3.2 s, plucks and the acid line open far less, ECHO is darker, and the master gets a warm top (about 2.8 kHz) and more reverb. Each scene then has a level trim, measured, so all nine play at −22 dB average (within 0.2 dB). The musical content is unchanged.
* **START / STOP** in SETTINGS (`CMD_TRANSPORT`). STOP freezes the clock (no sixteenths, no control frames) and releases every voice over 1.5 s; the effects keep running so tails ring out. START reloads the scene, keeping the mixer and sound settings, or rewinds the player's rings.

## Build 14: review fixes

From a review in a separate session; each has a regression test in `test_review_fixes`.

* **Rings stay on the beat.** A bar is 7200/bpm control frames, a whole number only at 60, 72, 75, 80 and 90 BPM, so loops ran short and crept ahead of the sixteenth clock (2.5 s by 5:30 in SYZYGY). Each ring now keeps its loop's true length: the remainder is made up by holding its last frame, so it stays within a frame of the bar line at any tempo. Its tempo and notes are unchanged. Scenes also reset the sixteenth clock, so their rings start on the bar.
* **DRIFT evolves in the album.** Its step now follows the bar clock, so its every-eight-bars evolution actually lines up.
* **TANK changes during a scene stick.** A generator, or DRUMS, the player changes is theirs until another scene loads; START keeps them.
* **SETTINGS changes only what you change.** Changing SPEAKER no longer resets the tempo to the saved one (and no longer floods the command queue); TEMPO shows and steps from what is playing.
* **A new recording doesn't inherit the replaced ring's mic sample.**
* STOP keeps the screen alive (its snapshot no longer stops with the clock).

## CPU estimate without hardware (tools/arm_cost.py)

The engine built with the SDK's device flags, run under qemu-arm with instruction tracing (ETCH CRANK's method), steady state per second of audio. Instructions are exact; cycles per instruction on the Playdate (code and data in SDRAM behind small caches) are not, so the share of the 168 MHz core is given at CPI 1.0 / 1.5 / 2.5.

| Load | M instr/s | % of core |
|------|-----------|-----------|
| idle (MOTE, ECHO, ROOT, no rings) | 24.1 | 14 / 21 / 36 |
| two rings | 44.8 | 27 / 40 / 67 |
| full: four rings, all nine generators at 10, crank turning | 78.7 | 47 / 70 / 117 |

With the half-rate reverb (phase-4 saving 1, applied at Synth Centric's request): the send is averaged in pairs and the comb/allpass network runs at 22.05 kHz with halved lengths (same room size and decay), its damping coefficient squared to keep the corner, and the return linearly interpolated back to 44.1 kHz. That took `dsp_master` from 24.9 to 20.5 M/s. Before it, the reverb and delay were a fixed 24.9 M/s; the rest is voices. Two savings that leave the sound unchanged took full load from 101 to 83 M/s: filter coefficients once per 32-sample block instead of every sample, and the square wave built from two saws (three BLEPs per oscillator, not four). At a plausible CPI of 1.5, full load is over the brief's 60% line; the phase-4 savings (half-rate reverb, three combs, fewer generator voices) are next, to be confirmed by the device meter.

## Measured on the host

* `make test`: 45,000+ checks, including every generator note in key across all six scales, the voice budgets, momentum maths, loop snapping, save round trips and APHELION ending in silence on its own.
* `make soak` (before the expansion): 60 minutes with all generators at full density and four rings being pushed. Never more than 10 of 12 voices, no NaN, peak −1.8 dBFS, about 138× real time on the build machine.

## To measure on hardware

Device CPU load is the open question: the engine is float DSP at 44.1 kHz on a 168 MHz Cortex-M7. If it's tight, the cheapest savings are, in order: render the reverb at half rate, drop to three comb filters, and cap generator voices at three.
