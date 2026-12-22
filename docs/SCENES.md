# ORRERY — the album format

The album is eight scenes and a bonus track in `src/scenes.c`. A scene is authored, not seeded: a key and scale, a tempo, two to four pre-recorded rings, a generator mix and an arc that builds and winds down over 6–10 minutes. The generators improvise freshly on every play, so a scene keeps its character but never sounds the same twice.

The build wrote first drafts of all eight so the album is playable. Re-author them by editing `src/scenes.c`; `make test` checks every scene's ring lengths, that each ring sounds, and that each arc runs 6–10 minutes.

## A scene

```c
{ "PERIHELION", "Warm rings with CHIME at the edges.",   /* name, one-line note        */
  9, SC_MINPENT, 72,                                  /* key (0 = C), scale, BPM    */
  2, { R(ln_r0, 4, 1.0f), R(ln_r1, 4, 0.9f) },        /* rings: notes, bars, momentum */
  K(ln_k),                                            /* the arc                    */
  0,                                                  /* 1 = turns tilt on (AXIAL TILT)   */
  -1,                                                 /* ECHO also answers ring n, or -1 (CONJUNCTION uses 0) */
  0 }                                                 /* ring 2 held this many cents off (BINARY: -14) */
```

## Ring notes

Each ring is a list of notes, rendered at load into the same frames a player's cranking records, with a short swell into each note and a spin-down after it:

```c
static const scene_note_t ln_r0[] = {
    N(0, 14, 0, 0, 170),     /* start (sixteenths), length (sixteenths), degree 0..7, octave, velocity 0..255 */
    N(16, 12, 2, 0, 140),
};
```

Degrees are scale degrees, so a ring follows the key and scale menu after loading.

## The arc

```c
static const scene_key_t ln_k[] = {
    { 0,   { 2, -1, -1, 3, 2 }, 0 },   /* second, densities MOTE ORBIT DRIFT ECHO CHIME (-1 = off), push mask */
    { 120, { 3, -1, -1, 4, 5 }, 3 },   /* push mask 3: rings 1 and 2 get +0.5 momentum here */
    { 480, { 0, -1, -1, 0, 1 }, 0 },
};
```

Densities are interpolated between keys. Pushes keep the authored rings alive; once the player records over, pushes or overdubs a ring, the arc stops controlling it. When the rings have stopped and nothing has been played for 20 seconds, the generators fade over 15 seconds and the piece ends in silence.

## The scenes

| # | Scene       | Key / scale  | Character                                     |
|---|-------------|--------------|-----------------------------------------------|
| 1 | ACCRETION   | D Drone      | One ring, MOTE only; the opening              |
| 2 | PERIHELION  | A Minor pent | Warm rings, CHIME at the edges                |
| 3 | TIDAL LOCK  | E Dorian     | ORBIT locked to two rings                     |
| 4 | REGOLITH    | C Phrygian   | DRIFT's acid line under dark rings            |
| 5 | AXIAL TILT  | G Major pent | Bright, sparse, tilt-reactive                 |
| 6 | BINARY      | F Minor      | Four rings, a detuned phasing pair            |
| 7 | CONJUNCTION | A# Dorian    | ECHO answering pre-recorded phrases           |
| 8 | APHELION    | D Minor      | Everything on, then a long spin-down          |
| 9 | SYZYGY (bonus) | A Minor, 84 BPM | An 808 groove under two rings: DRUMS come in at 1:00, carry the middle, and stop at 5:30 for the spin-down |

A scene can carry a DRUMS pattern (`drums`, with `drums_in` and `drums_out` in seconds); only SYZYGY does.

The pixel font has no flat sign, so B♭ is spelled A#.
