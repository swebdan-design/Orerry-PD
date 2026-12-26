# Nightjar Afterimage

A concept for an anime mech game in the Nightjar family. A city sold endless daylight, a winged suit, and copies of yourself that cut when you cut.

Open `concept/index.html`. There is nothing to install or build. It is a browser mock-up at DS size, not a ROM.

| File | What it holds |
| --- | --- |
| `core.js` | Software 3D, the ink pass and flat drawing, grown from Nightjar Noir. The same file in Aphelion and Afterimage |
| `pad.js` | Buttons, keys and the frame loop. Also the same file in both |
| `city.js` | The district, its signs and which mast lights which block |
| `suit.js` | The suit and its poses, the machines, the masts, the pilot |
| `game.js` | Moving, cutting, copies, machines, masts, autopilot. `TUNE` holds the main settings |
| `view.js` | Both screens, the cut-in and the ghost drawing |
| `sound.js` | The beat that thins out as the masts fall |

Check it with `node tests/tour.js` (needs Playwright with Chromium): the autopilot plays to the ending, then random buttons are pressed.
