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

* **Focus** cycles LIVE → RING 1 → RING 2 → LIVE, skipping empty slots.
* **B + hold Down** opens TANK.
* With LIVE focused the crank plays notes. With a ring focused it pushes that ring: clockwise adds momentum (2% per 10°), anticlockwise brakes it and pulls it up to 20 cents flat; the detune relaxes over about 10 s. While a ring is overdubbing, the crank plays notes into it.

### Recording

Hold Down to arm (the status line says ARMED). Recording starts with your first crank movement. Hold Down again to close the loop: its length snaps to the nearest of 1, 2, 4 or 8 bars at the current tempo. A recording under half a second is dropped. You can record two rings (to leave the Playdate's CPU room for everything else); a third recording replaces the quieter of the two. Holding Down while armed and silent cancels.

### Crank docked

Docking the crank hands the piece to album mode: the live voice stops taking input and the rings, generators and any scene carry on. Undocking gives control back without a break in the sound.

## TANK

Up/Down picks a generator, the crank sets its density (one step per 36°), Left switches it off and Right on, **A opens its page**, B returns.

| Generator | What it plays | At the start |
|-----------|---------------|--------------|
| MOTE  | sparse bell notes drifting past | on, 4 |
| ORBIT | arpeggios of the ring chord at ring speed | off |
| DRIFT | a slow, quiet acid line (CORROSION) | off |
| ECHO  | answers your last phrase | on, 5 |
| CHIME | quiet euclidean FM bells at the edges | off |
| ROOT  | the rings' chord as bass: its strongest note, low, on the bar; on the half bar from 3, every beat from 6, with fifths from 8 | on, 4 |
| RAIN  | pizzicato rainfall, off the grid, coming in gusts | off |
| SILT  | a little music pond: stones A and B send ripples in time, and each lily plays as a ripple reaches it | off |
| SWELL | a slow pad that breathes in a chord tone every two bars (two from 6) | off |

## A generator's page

A on a TANK row. The top half is the generator's own little world, drawn from the notes it plays: RAIN falls from a cloud and splashes on the water, SILT is its pond (below), ROOT pulses up from the floor, SWELL breathes, and so on. Below are six rows. Up/Down picks one; Left/Right, A or the crank change it; B goes back to TANK.

| Row | What it does |
|-----|--------------|
| ON | A switches it on or off |
| DENSITY | how often it plays, 0–10 (as the crank in TANK) |
| LEVEL | its volume, 0–10, 7 = as designed (as in MIXER) |
| REGISTER | −2 to +2 octaves |
| NOTE LENGTH | 0–10, 5 = as designed |
| its own | see below |

| Generator | Own control | Range (as designed) |
|-----------|-------------|---------------------|
| MOTE  | WANDER: bigger leaps, a wider range | 0–10 (0) |
| ORBIT | PATTERN | AUTO, UP, DOWN, RANDOM (AUTO) |
| DRIFT | ACID: how hard the filter snaps | 0–10 (5) |
| ECHO  | WAIT: how long before it answers | 0–10, about 0.4–5.4 s (5, about 2 s) |
| CHIME | PULSES: bells in each euclidean cycle | AUTO, 1–7 (AUTO) |
| ROOT  | PATTERN | AUTO, BAR, HALF BAR, BEAT, EIGHTHS (AUTO) |
| RAIN  | GUSTS: 0 steady, 10 squalls | 0–10 (5) |
| SILT  | SPEED: how fast the ripples spread | 0–10 (5) |
| SWELL | VOICES: notes in each breath | AUTO, 1–3 (AUTO) |

### SILT's pond

SILT is the little music pond from Synth Centric's SILT, here as one of ORRERY's generators. A 10 × 5 grid of water holds lilies; stones A and B each drop a ripple in time with the tempo (DENSITY sets how often: every four bars at 1, every half bar at 10), and every lily plays its note as a ripple's edge passes it. A lily's pitch rises to the right and up the pond, in the current key and scale; its type is its sound: **BELL**, **PLUCK**, **BASS** or **CLICK**. Every piece starts with the same garden of twelve lilies.

The page has a seventh row, **POND**: A (or Right) on it starts placing lilies. The D-pad moves the cursor, A or the crank changes the lily under it (empty, BELL, PLUCK, BASS, CLICK), B finishes. The stones can't be covered. The pond is saved with the piece.

ON and DENSITY belong to the piece (saved in slots); the other four are sound settings, saved with the settings. At their defaults every generator plays exactly as before, so the album scenes are unchanged unless you change them.

## DRUMS

The tenth TANK row: a little 808-style step sequencer, one bar of sixteen steps, in time with everything else. In TANK, Left/Right switch it off and on; A opens its page.

The top of the page is the grid: six drums (KICK, SNARE, CLAP, HAT, OPEN, TOM) by sixteen steps, with the playhead moving across. Below:

| Row | What it does |
|-----|--------------|
| ON | A switches the drums on or off |
| LEVEL | their volume, 0–10, 7 = as designed |
| SWING | the off-beat sixteenths play late, up to a third of a sixteenth |
| TUNE | all the drums up or down, ±half an octave |
| PATTERN | Left/Right pick one of EMPTY, PULSE, DRIFT, BROKEN, HALF TIME, SPARSE; A loads it (it replaces your steps) |
| STEPS | A edits the grid: the D-pad moves, A or the crank sets a step off, on or accented, B finishes |

The steps and ON are saved with the piece (new pieces start with PULSE, drums off); LEVEL, SWING and TUNE with the settings. HAT cuts OPEN off, as on the 808. Only the album's bonus track, SYZYGY, has drums; turning DRUMS on or off there takes them over from the scene, as any TANK change does.

## SYNTH

The sound of the live voice and every ring. Changes apply at once, to rings already playing too, so you can record and then reshape the sound. Up/Down picks a row; Left/Right, A or the crank change it (one turn of the crank covers a row's whole range). Saved with the settings, not in pieces.

| Row | Range | Default |
|-----|-------|---------|
| WAVE | square to saw, 0–100% | saw 70% |
| DETUNE | second oscillator, 0–30 cents | 6 cents |
| SUB | a sine an octave below, 0–10 | 0 |
| ATTACK | how softly notes swell in, 0–10 (30 ms to 0.8 s) | 0 |
| RELEASE | how long a note fades when it stops, 60 ms to 3 s | 60 ms |
| GLIDE | 0–200 ms | 0 |
| VIBRATO | about 4.5 Hz, deeper as you push, 0–10 | 0 |
| FILTER | LOW PASS, BAND PASS, HIGH PASS | low pass |
| CUTOFF | where the filter sits, 0–10 (5 = as designed) | 5 |
| RESONANCE | filter peak, 0–10 | 4 |
| EXPRESSION | how far crank speed opens the filter, 0–10 (0: fixed; 10: 300 Hz to 6 kHz) | 10 |
| ENVELOPE | the filter opens on each new note and closes over about a second, 0–10 | 0 |
| LFO RATE | speed of a slow filter sweep, 0.05–4.5 Hz | 0.3 Hz |
| LFO DEPTH | how far it sweeps, up to ±2 octaves | 0 |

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

## Settings

**START** plays from the top: an album scene restarts with your current mix and sound settings, and keeps any generators you changed in TANK; your own piece restarts its rings from their first beat. **STOP** stops time: rings, generators and drums halt and every sound rings out.
