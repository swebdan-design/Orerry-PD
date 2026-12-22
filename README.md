# ORRERY

**By Synth Centric, for Playdate — version 1.0** · *Music you keep alive by turning it.*

Dan Schwebel, known as Synth Centric, is an Australian beat maker, music producer, writer and educator. ORRERY is the ambient counterpart to his ETCH series: music you keep alive by turning it.

ORRERY is an ambient-acid instrument and a living album. You play glowing drone rings with the crank, record phrases that keep spinning on their own, and nine generators improvise around them: bells, arpeggios, an acid line, answers, a bass from the rings' chord, pizzicato rain, a pond of bubbles and slow swells. A SYNTH page shapes the voice and a MIXER sets the levels and effects. Every ring has momentum: left alone it slows, fades and stops, so every piece has a natural ending and none can be repeated exactly. There are no seeds.

## Download (test build)

[`release/ORRERY.pdx.zip`](release/ORRERY.pdx.zip), build 14, checksum in [`release/SHA256SUMS`](release/SHA256SUMS). Sideload it at play.date (Account › Sideload), or unzip it and open `ORRERY.pdx` in the Playdate Simulator.

**Status:** built with Playdate SDK 3.1.2 and played through in the Simulator and tested on a Playdate by Synth Centric (audio load is shown in SETTINGS; see `docs/ARCHITECTURE.md`). The zip holds the device build and the Linux Simulator build; on macOS or Windows, run `make` with the SDK to build the Simulator library for that system.

![PLAY](docs/images/04_play.png)

* **The crank is the instrument.** Its direction and the buttons you hold pick one of eight notes, a full octave of the current scale, so nothing you play is ever out of key. Turning speed is expression: slow turns are soft and closed, fast turns open the filter. Stopping doesn't cut the note off; it spins down.
* **Rings.** Hold Down to record a phrase. It becomes a ring that keeps playing what you cranked, and slowly loses momentum. Push it with the crank to keep it alive, brake it to bend it out of tune, or overdub new notes into it. Two rings at once.
* **Nine generators** listen to the chord the rings are holding and play only notes that fit it: MOTE (sparse bells), ORBIT (arpeggios at the rings' speed), DRIFT (a quiet acid line from ETCH's CORROSION), ECHO (answers your last phrase), CHIME (euclidean bells), ROOT, RAIN, SILT (the music pond) and SWELL. Each has its own page in TANK. There is also a small 808-style DRUMS sequencer.
* **The album.** Eight authored scenes, and SYZYGY, a bonus track with an 808 groove, play by themselves with the crank docked. Each sounds different on every play. Unfold the crank to take over.
* **Four save slots** keep exactly what you played. Loading restarts your rings; the generators improvise afresh.

With admiration for Toshio Iwai's Electroplankton.

## Controls

| | |
|---|---|
| crank (clockwise / anticlockwise) | play degree 1 / 2 |
| A, B, A+B held + crank | degrees 3/4, 5/6, 7/8 |
| quick back-and-forth | trill between the layer's two notes |
| Up / Down (tap) | octave up / down (±2) |
| Left / Right (tap) | focus: LIVE → ring 1 → ring 2 … |
| crank with a ring focused | push the ring (clockwise) or brake it (anticlockwise) |
| hold Down | arm a recording; hold again to close the loop |
| hold Up (ring focused) | overdub into that ring |
| hold Left (ring focused) | sample the microphone into that ring (MIC on in Settings) |
| B + hold Down | TANK, the generator rack |
| dock the crank | album mode: it plays by itself |
| system menu | key, scale, view (Play, Tank, Album, Slots, Settings) |

The full map is in [`docs/CONTROLS.md`](docs/CONTROLS.md).

## Screens

| | |
|---|---|
| ![TANK](docs/images/05_tank.png) | ![ALBUM](docs/images/06_album.png) |
| ![SLOTS](docs/images/07_slots.png) | ![SETTINGS](docs/images/08_settings.png) |

## Building

ORRERY is C on the Playdate SDK (no Lua), set up the same way as ETCH CRANK.

```sh
export PLAYDATE_SDK_PATH=/path/to/PlaydateSDK
make            # ORRERY.pdx: device pdex.elf + Simulator pdex.so
```

Without the SDK, everything except the Playdate glue builds and runs on any machine:

```sh
make test       # host tests, plus CORROSION's own 44 checks
make tour       # every screen as a PNG in build/screens
make audio      # a 3-minute performance as build/orrery_performance.wav
make soak       # 60 minutes of music with everything on
make launcher   # regenerate Source/launcher/*.png
```

`src/` is the game (engine, sound, screens), `platform/main.c` is the only file that touches the SDK, `host/sim.c` drives the same code on a desktop, and `corrosion/` is CORROSION from ETCH, unmodified and checked by every build. The design is in [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md) and the album format in [`docs/SCENES.md`](docs/SCENES.md).

## Credits and licence

Concept, sound and design: Synth Centric. Built with Claude Code.

Source code is MIT. The name ORRERY, the album scenes, built-in recordings, sounds, artwork and fonts are reserved by Synth Centric. CORROSION is from ETCH (MIT). See [`LICENSE`](LICENSE).
