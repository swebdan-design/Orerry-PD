# Nightjar Noir

A concept for an open-world crime game in the Nightjar family: a rainy 1940s city in black, paper and one red, on two DS-size screens.
Open `concept/index.html`. There is nothing to install or build.

| File | What it holds |
| --- | --- |
| `draw.js` | Software 3D, the ink pass and flat drawing. Font and panel come from Nightjar |
| `city.js` | The island, its lamps and light map, the El, canal and drawbridge |
| `fleet.js`, `icons.js` | Cars, bikes, people and the map pictures |
| `drive.js` | Handling, collisions, route finding and traffic. `TUNE` holds the main settings |
| `law.js` | Who can see you, heat, patrol cars, and Inspector Shrike's line |
| `street.js` | On foot, guns, bystanders, and getting in and out |
| `snipe.js` | The rifle: ballistics, scope, breath, wind, rooftops and its contract |
| `jobs.js` | The six jet jobs, the Perch and the tills |
| `game.js`, `page.js`, `sound.js` | Camera, both screens and autopilot; buttons and cards; all the audio |

Check the rules with `node tests/rules.js` (needs Playwright with Chromium).
