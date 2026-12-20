# ORRERY — controls

## PLAY

### Notes from the crank

The direction you turn and the buttons you hold pick one of eight scale degrees, a full octave of the current scale.

| Held  | Clockwise | Anticlockwise     |
|-------|-----------|-------------------|
| none  | degree 1  | degree 2          |
| A     | degree 3  | degree 4          |
| B     | degree 5  | degree 6          |
| A + B | degree 7  | degree 8 (octave) |

* **Dead zone:** below 2° a frame the live note gets no new energy.
* **Speed is expression:** crank speed is smoothed (about 80 ms) and 2–40° a frame maps to filter cutoff (300 Hz → 6 kHz) and level (−30 dB → 0 dB).
* **Momentum release:** when you stop, the note keeps sounding and decays over 1.5 s after a slow turn, up to 4 s after a fast one.
* **Rocking:** a direction reversal within 120 ms (4 frames) of the previous one is a rock. The voice re-pitches between the layer's two notes without re-triggering. A new direction after a pause, or a new button layer, starts a new note with a short crossfade.

### D-pad

A tap (under 400 ms) navigates; holding for 500 ms acts.

| Button | Tap                          | Hold 500 ms                                        |
|--------|------------------------------|----------------------------------------------------|
| Up     | octave +1 (range −2…+2)      | overdub the focused ring                           |
| Down   | octave −1                    | record: arm, then hold again to close the loop     |
| Left   | focus to the previous item   | sample the microphone into the focused ring        |
| Right  | focus to the next item       | (reserved)                                         |

* **Focus** cycles LIVE → RING 1 → RING 2 → RING 3 → RING 4 → LIVE, skipping empty slots.
* **B + hold Down** opens TANK.
* With LIVE focused the crank plays notes. With a ring focused it pushes that ring: clockwise adds momentum (2% per 10°), anticlockwise brakes it and pulls it up to 20 cents flat; the detune relaxes over about 10 s. While a ring is overdubbing, the crank plays notes into it.

### Recording

Hold Down to arm (the status line says ARMED). Recording starts with your first crank movement. Hold Down again to close the loop: its length snaps to the nearest of 1, 2, 4 or 8 bars at the current tempo. A recording under half a second is dropped. A new ring takes the first empty slot; with all four full it replaces the quietest. Holding Down while armed and silent cancels.

### Crank docked

Docking the crank hands the piece to album mode: the live voice stops taking input and the rings, generators and any scene carry on. Undocking gives control back without a break in the sound.

## TANK

Up/Down picks a generator, the crank sets its density (one step per 30°), A switches it on or off, B returns.

| Generator | What it plays | At the start |
|-----------|---------------|--------------|
| MOTE  | sparse bell notes drifting past | on, 4 |
| ORBIT | arpeggios of the ring chord at ring speed | off |
| DRIFT | a slow, quiet acid line (CORROSION) | off |
| ECHO  | answers your last phrase | on, 5 |
| CHIME | quiet euclidean FM bells at the edges | off |
| ROOT  | the rings' chord as bass: its strongest note, low, on the bar; on the half bar from 3, every beat from 6, with fifths from 8 | on, 4 |
| RAIN  | pizzicato rainfall, off the grid, coming in gusts | off |
| SILT  | a pond: something stirs the silt and a few bubbles rise, each a little higher; sometimes the surface rings | off |
| SWELL | a slow pad that breathes in a chord tone every two bars (two from 6) | off |

## SYNTH

The sound of the live voice and the rings. Up/Down picks a row; Left/Right, A or the crank (one step per 20°) change it. Saved with the settings, not in pieces.

| Row | Range | Default |
|-----|-------|---------|
| WAVE | square to saw, 0–100% | saw 70% |
| DETUNE | second oscillator, 0–30 cents | 6 cents |
| SUB | a sine an octave below, 0–10 | 0 |
| RESONANCE | filter peak, 0–10 | 4 |
| BRIGHTNESS | how far the filter opens, 0–10 (5 = as designed) | 5 |
| ATTACK | how softly notes swell in, 0–10 (30 ms to 0.8 s) | 0 |
| VIBRATO | about 4.5 Hz, deeper as you push, 0–10 | 0 |
| GLIDE | 0–200 ms | 0 |

## MIXER

Levels, then FX, in one scrolling list. Same controls as SYNTH.

* **Levels (0–10, 7 = as designed):** LIVE, RINGS, and each of the nine generators.
* **REVERB** (how much of the room, 5), **SPACE** (how long it rings, 6), **DELAY** (send into the tape delay, 5), **DELAY TIME** (1/4, 1/2, 3/4, 1, 1½ or 2 beats, in tempo; 3/4), **FEEDBACK** (repeats, 5; tilt still nudges it), **WOBBLE** (tape wow on the repeats, 3), **TONE** (master low-pass; 10 is open), **DRIVE** (warm saturation, 0).

## ALBUM

Up/Down (or the crank) picks a scene, A loads it with a crossfade from what's playing, B returns.

## SLOTS

Up/Down picks a slot. A on an empty slot saves there; A on a full slot asks LOAD / OVERWRITE / CANCEL (Left/Right, A to confirm, B to cancel).

## SETTINGS

Up/Down picks a row; Left/Right, A or the crank change it.

| Setting  | Range                 | Default |
|----------|-----------------------|---------|
| TEMPO    | 60–90 BPM             | 72      |
| MOMENTUM | 120–240 s             | 150     |
| TILT     | on / off              | off     |
| MIC      | on / off              | off     |
| SPEAKER  | auto / on / off       | auto    |
| ABOUT    | A opens the About page | —      |

## System menu

**key** (C … B), **scale** (Minor, Dorian, Phrygian, Major pent, Minor pent, Drone) and **view** (Play, Tank, Synth, Mixer, Album, Slots, Settings).

## Tuned on the host, to confirm on hardware

The dead zone (2° a frame), the rock window (4 frames) and the crank speed range (2–40° a frame) were chosen on the host simulator. They are constants at the top of `live_frame()` in `src/music.c`; record the values chosen on a real Playdate here.
