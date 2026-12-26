# Nightjar Aphelion

A concept for a space exploration game in the Nightjar family. Walk to a rocket on Earth, launch, orbit eight worlds and land on six.
Every orbit you fly cuts a loop of music that keeps playing.

Open `concept/index.html`. There is nothing to install or build. It is a browser mock-up at DS size, not a ROM.

| File | What it holds |
| --- | --- |
| `core.js` | Software 3D, the ink pass and flat drawing, grown from Nightjar Noir. The same file in Aphelion and Afterimage |
| `pad.js` | Buttons, keys and the frame loop. Also the same file in both |
| `worlds.js` | The eight bodies, their ground, gravity, air, notes and ink; the planet and terrain drawing |
| `models.js` | The Tern, the pilot, the lighthouses, Earth's launch field and the old probes |
| `game.js` | On foot, hovering, launch, orbit, open space, re-entry, autopilot |
| `view.js` | Both screens |
| `sound.js` | The orbit loops and engine noise |

Check it with `node tests/tour.js` (needs Playwright with Chromium): the autopilot plays to the ending, then random buttons are pressed.
