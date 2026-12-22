# re-freelancer

<!-- links:start -->
[![Support me on Ko-fi](https://malura.de/assets/badge/kofi.svg)](https://malura.de/go/kofi?ref=re-freelancer) [![Check out my page](https://malura.de/assets/badge/malura.svg)](https://malura.de/go/site?ref=re-freelancer)
<!-- links:end -->

An own engine for Freelancer (Digital Anvil / Microsoft, 2003), written in C++, for Windows XP and later. It also builds natively on macOS, still without films and without hardware drawing. It reads the data files of your own copy of the game. It contains no code from the original executables and no game data.

"New game" starts with the first story mission: a radio talk in space, objectives, an escort, a fight with pirates and the way to Planet Manhattan. You walk between the rooms of a base, see the people there, hear their rumors in the bar, trade goods, buy equipment and ships and take off: flight with mouse and keyboard (the keys can be changed), chase camera or cockpit, a system map, shooting with guns, beams, missiles and mines, loot and a tractor beam, standing with the factions, docking, trade lanes, jump gates, asteroid fields, nebulae and the game's sounds and effects, drawn with Direct3D 9 (GDI as fallback). The story missions up to M13 are read and run. An autopilot with only the orders a player has plays every one of them to its end, the first three in a row, the others each started on its own: M01 to M08 with the starting ship (in M04 it loses the ship many times and goes on from the save point), M10 to M13 with the Anubis, which the Osiris sells for 1000 credits from level 16 (a story player gets there after M10). Only M09 still needs the best civilian ship, far better than a player would own by then. The whole story in one run is not shown yet, and it is not a finished game. Cruise and trade lane speed are estimates.

## Status

<!-- status:start -->
**Features: 57 of 66 (86 %).** Data 14/14, Graphics 6/9, Front end 6/6, Story 9/10, Space 10/11, Bases 5/7, Combat 5/5, Extras 2/4. As of 2026-12-22 20:13, details in [docs/progress.md](docs/progress.md).

![Progress](docs/progress.svg)
<!-- status:end -->

<!-- gallery:start -->
| | |
|---|---|
| ![The main menu](docs/images/menu.jpg)<br>The main menu | ![A new game: launched from Planet Manhattan](docs/images/flight.jpg)<br>A new game: launched from Planet Manhattan |
| ![The autopilot in a trade lane](docs/images/trade-lane.jpg)<br>The autopilot in a trade lane | ![A debris field across a trade lane](docs/images/debris.jpg)<br>A debris field across a trade lane |
| ![The system the story begins in](docs/images/start-system.jpg)<br>The system the story begins in | ![Another system: planet and station](docs/images/second-system.jpg)<br>Another system: planet and station |
| ![A station seen from close by](docs/images/station.jpg)<br>A station seen from close by | ![A ship, textured and lit](docs/images/ship.jpg)<br>A ship, textured and lit |
<!-- gallery:end -->

The pictures are drawn by this engine from the original game data. The art in them belongs to the rights holders of the game.

## Install

`re-freelancer-setup.exe` installs the engine and its launcher for the current user, without administrator rights. It contains no part of the game: it looks for your installation of Freelancer and asks for the folder if it finds none. It is not signed, so Windows SmartScreen warns on the first start. After the setup, start "re-freelancer" from the Start menu: it opens the launcher, and Play starts the game. Uninstalling keeps your save and settings. Download it from the [releases](https://github.com/maluramichael/re-freelancer/releases) page, or build it with `pwsh -File tools/build-setup.ps1`.

`pwsh -File tools/prove.ps1` repeats that way unattended with your game data: it builds the setup, installs into an empty folder, presses Play in the installed launcher, lets the autopilot fly to two bases, lets the story test autopilot play the missions and uninstalls. The missions are played by the test program of the same build, the installed game itself only has the flight autopilot.

## Requirements

- To run: your own installation of Freelancer. Windows XP SP3 or later. The executable is checked statically for XP and has not run on a real XP machine yet. On macOS (Apple Silicon) you build it yourself, see [docs/macos.md](docs/macos.md).
- To build: Visual Studio 2022 with "MSVC v141 x86/x64" and "C++ Windows XP Support for VS 2017 (v141)", CMake 3.20 or later. On macOS: `brew install cmake sdl2`, then `sh tools/build-mac.sh -t`.

## Build and run

```
pwsh -File tools/build.ps1 -Game "<game folder>"
.local/bin/freelancer.exe -data "<game folder>"
```

Without `-data` the program looks for the game in its own folder. `re-freelancer-launcher.exe`, next to it, offers every setting and option as a control and writes `freelancer.ini`.

| Key | Effect |
|---|---|
| Up, Down, Enter or the mouse | choose in the menu |
| W, S | throttle |
| A, D | strafe |
| Shift+W | cruise engines |
| Tab | thruster |
| X, Z | reverse, engine kill |
| Space or left mouse button | steer with the mouse |
| Right mouse button | fire the guns at the cursor |
| R | pick the nearest enemy |
| Q, Shift+Q | missile, torpedo |
| E, C | mine, countermeasure |
| B, Shift+B | tractor beam: all crates in reach, the nearest crate |
| T, Shift+T | next or previous target |
| F2, F3 | fly to the target, dock with it |
| F6, then Up, Down or a click | map of the system, choose a target on it |
| Ctrl+V | chase camera or cockpit |
| Enter | launch again after docking |
| F5, F9 | take and restore a snapshot (developer tool) |
| F10 | options: window, size, renderer, music, sounds, intro films |
| Esc, Enter, Space or a click | skip an intro film |
| Esc | stop the autopilot, open the menu, close the options |
| Alt+Enter | window or full screen |

| Option | Effect |
|---|---|
| `-skipintro` | no intro films (also the default setting) |
| `-system <nickname>` | show a star system from `DATA/UNIVERSE/universe.ini` instead of the menu |
| `-at <nickname>` | look at one object of that system (of `Li01` without `-system`) |
| `-start <base or object>` | start the flight there |
| `-autopilot <base>` | let the autopilot fly to that base |
| `-timefactor <n>` | run the flight n times as fast |
| `-after <seconds>` | with `-shot`: the picture after that much flight |
| `-ship <nickname>` | show one ship from `DATA/SHIPS/shiparch.ini` instead |
| `-renderer d3d9` or `gdi` | force a renderer |
| `-shot <file.bmp>` | write one picture in 1920x1080 without a window |
| `-check` | read every data file and report what fails |

## Architecture

Layers, data flow and drawing: [docs/architecture.md](docs/architecture.md).

## Credits and legal

Format knowledge comes from the community, above all from Librelancer (see `THIRD_PARTY.md` and `docs/quellen.md`).

Freelancer is a trademark of its rights holders. This project is not affiliated with or endorsed by Microsoft or Digital Anvil. Licensed under Apache-2.0, see `LICENSE` and `NOTICE`.
