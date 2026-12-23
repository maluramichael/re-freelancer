# re-freelancer

<!-- links:start -->
[![Support me on Ko-fi](https://malura.de/assets/badge/kofi.svg)](https://malura.de/go/kofi?ref=re-freelancer) [![Check out my page](https://malura.de/assets/badge/malura.svg)](https://malura.de/go/site?ref=re-freelancer)
<!-- links:end -->

An own engine for Freelancer (Digital Anvil / Microsoft, 2003), written in C++ for Windows XP and later. It reads the data files of your own copy of the game. It contains no code from the original executables and no game data.

## Status

<!-- status:start -->
**Features: 69 of 70 (99 %).** Data 14/14, Graphics 10/10, Front end 6/6, Story 11/11, Space 11/11, Bases 7/7, Combat 7/7, Extras 3/4. As of 2026-12-23 11:56, details in [docs/progress.md](docs/progress.md).

![Progress](docs/progress.svg)
<!-- status:end -->

<!-- gallery:start -->
| | |
|---|---|
| ![Story mission 1: pirates attack the convoy](docs/images/convoy.jpg)<br>Story mission 1: pirates attack the convoy | ![Guns against a pirate fighter between wrecks](docs/images/fight.jpg)<br>Guns against a pirate fighter between wrecks |
| ![Commodity trade on a base](docs/images/trader.jpg)<br>Commodity trade on a base | ![A bar with its guests](docs/images/bar.jpg)<br>A bar with its guests |
| ![The map of a system, a target chosen on it](docs/images/map.jpg)<br>The map of a system, a target chosen on it | ![The autopilot in a trade lane](docs/images/trade-lane.jpg)<br>The autopilot in a trade lane |
<!-- gallery:end -->

The pictures are drawn by this engine from the original game data. The art in them belongs to the rights holders of the game.

## What works

- **The story, missions 1 to 13, in one run.** A test autopilot that only gives the orders a player has starts a new game and flies the whole campaign to its end, with the money, the ship and the saved games of that one game, and without any help (0 cheats, 0 skipped parts). On the way it buys a Defender, earns a Hawk by trading and takes the Anubis for the last three missions. Mission 9, the hardest one, is won with that Hawk, a ship and guns sold at level 13 and below (the player is at 16 by then): 12 of 12 flights, though most of them lose the ship several times and go on from the save point. The route, the results of several variants and what is still simpler than in the original: [docs/durchspielen.md](docs/durchspielen.md).
- **Flight and combat.** Mouse and keyboard, chase camera or cockpit, guns, beams, missiles, mines and countermeasures, computer pilots, loot and a tractor beam, standing with the factions.
- **Space.** All star systems with their planets and stations, docking, trade lanes, jump gates and jump holes, asteroid fields and nebulae, a map of the system, the game's sounds.
- **Bases.** Rooms with their people, rumors in the bar, the job board with its random missions once the story is over, commodity trade, the dealers for equipment and ships.
- **Front end.** Intro films, main menu, options, music, save and load.
- **Launcher and setup**, and drawing with Direct3D 9, Metal or in software.

## What is missing

- It is not a finished game. A flight by the test autopilot does not show that a mission is comfortable for a person.
- Cut scenes on bases play without sound and without their light changes; none in space, no end credits.
- No jobs between the story missions: the next mission starts as soon as one is done.
- Weapon platforms do not shoot yet.
- The particle effects of stations and jumps are open.
- No joystick. The trade lane speed is an estimate.

## Install

`re-freelancer-setup.exe` installs the engine and its launcher for the current user, without administrator rights. It contains no part of the game: it looks for your installation of Freelancer and asks for the folder if it finds none. It is not signed, so Windows SmartScreen warns on the first start. Uninstalling keeps your save and settings.

Download it from the [releases](https://github.com/maluramichael/re-freelancer/releases) page, or build it with `pwsh -File tools/build-setup.ps1`. The source is often ahead of the latest release.

## Requirements

- To run: your own installation of Freelancer and Windows XP SP3 or later. The executable is checked statically for XP and has not run on a real XP machine yet.
- macOS (Apple Silicon): you build it yourself. It draws with Metal and plays the films through the FFmpeg libraries of the system, see [docs/macos.md](docs/macos.md).
- To build: Visual Studio 2022 with "MSVC v141 x86/x64" and "C++ Windows XP Support for VS 2017 (v141)", CMake 3.20 or later. On macOS: `brew install cmake sdl2 ffmpeg pkgconf`, then `sh tools/build-mac.sh -t`.

## Build and run

```
pwsh -File tools/build.ps1 -Game "<game folder>"
.local/bin/freelancer.exe -data "<game folder>"
```

Without `-data` the program looks for the game in its own folder. `re-freelancer-launcher.exe`, next to it, offers every setting and option as a control and writes `freelancer.ini`. Its window is the shared launcher of the rebuilds ([anvil](https://github.com/maluramichael/anvil)); the picture on the box is our own drawing.

![The launcher](docs/images/launcher.png)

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
| F7, then Up, Down, -, Page Down, Delete or a click | the hold: throw out one, ten or all of a ware |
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
| `-skipintro 0` | show the intro films whatever the setting says |
| `-system <nickname>` | show a star system from `DATA/UNIVERSE/universe.ini` instead of the menu |
| `-at <nickname>` | look at one object of that system (of `Li01` without `-system`) |
| `-start <base or object>` | start the flight there |
| `-autopilot <base>` | let the autopilot fly to that base |
| `-timefactor <n>` | run the flight n times as fast |
| `-after <seconds>` | with `-shot`: the picture after that much flight; without `-shot`: end after that time |
| `-ship <nickname>` | show one ship from `DATA/SHIPS/shiparch.ini` instead |
| `-renderer gdi` | draw in software, without Direct3D 9 or Metal |
| `-shot <file.bmp>` | write one picture in 1920x1080 without a window |
| `-check` | read every data file and report what fails |

## Architecture

Layers, data flow and drawing: [docs/architecture.md](docs/architecture.md).

## Credits and legal

Format knowledge comes from the community, above all from Librelancer (see `THIRD_PARTY.md` and `docs/quellen.md`).

Freelancer is a trademark of its rights holders. This project is not affiliated with or endorsed by Microsoft or Digital Anvil. Licensed under Apache-2.0, see `LICENSE` and `NOTICE`.
