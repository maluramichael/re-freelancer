# re-freelancer

<!-- links:start -->
[![Support me on Ko-fi](https://malura.de/assets/badge/kofi.svg)](https://malura.de/go/kofi?ref=re-freelancer) [![Check out my page](https://malura.de/assets/badge/malura.svg)](https://malura.de/go/site?ref=re-freelancer)
<!-- links:end -->

An own engine for Freelancer (Digital Anvil / Microsoft, 2003), written in C++, for Windows XP and later, with a native macOS build planned. It reads the data files of your own copy of the game. It contains no code from the original executables and no game data.

There is nothing to play yet. The program starts into the main menu with music, can show the intro films, and has an options screen and a launcher. "New game" shows the system the story begins in: the camera circles its planet, with stations and other objects where the game places them, drawn with Direct3D 9 (GDI as fallback). Flight, bases and combat do not exist yet; suns, atmospheres, nebulae and asteroid fields are not drawn.

## Status

<!-- status:start -->
**Features: 19 of 50 (38 %).** Data 9/11, Graphics 4/8, Front end 4/6, Space 1/8, Bases 0/6, Combat 0/4, Story 0/3, Extras 1/4. As of 2026-12-16 21:22, details in [docs/progress.md](docs/progress.md).

![Progress](docs/progress.svg)
<!-- status:end -->

<!-- gallery:start -->
| | |
|---|---|
| ![The main menu](docs/images/menu.jpg)<br>The main menu | ![The system the story begins in](docs/images/start-system.jpg)<br>The system the story begins in |
| ![Another system: planet and station](docs/images/second-system.jpg)<br>Another system: planet and station | ![A station seen from close by](docs/images/station.jpg)<br>A station seen from close by |
| ![A ship, textured and lit](docs/images/ship.jpg)<br>A ship, textured and lit |  |
<!-- gallery:end -->

The pictures are drawn by this engine from the original game data. The art in them belongs to the rights holders of the game.

## Requirements

- To run: your own installation of Freelancer. Windows XP SP3 or later. The executable is checked statically for XP and has not run on a real XP machine yet. A macOS build is planned and not tested yet.
- To build: Visual Studio 2022 with "MSVC v141 x86/x64" and "C++ Windows XP Support for VS 2017 (v141)", CMake 3.20 or later.

## Build and run

```
pwsh -File tools/build.ps1 -Game "<game folder>"
.local/bin/freelancer.exe -data "<game folder>"
```

Without `-data` the program looks for the game in its own folder. `re-freelancer-launcher.exe`, next to it, offers every setting and option as a control and writes `freelancer.ini`.

| Key | Effect |
|---|---|
| Up, Down, Enter or the mouse | choose in the menu |
| F10 | options: window, size, renderer, music, sounds, intro films |
| Esc, Enter, Space or a click | skip an intro film |
| Esc | close the options, leave the game view |
| Alt+Enter | window or full screen |

| Option | Effect |
|---|---|
| `-skipintro` | no intro films (also the default setting) |
| `-system <nickname>` | show a star system from `DATA/UNIVERSE/universe.ini` instead of the menu |
| `-at <nickname>` | look at one object of that system (of `Li01` without `-system`) |
| `-ship <nickname>` | show one ship from `DATA/SHIPS/shiparch.ini` instead |
| `-renderer d3d9` or `gdi` | force a renderer |
| `-shot <file.bmp>` | write one picture in 1920x1080 without a window |
| `-check` | read every data file and report what fails |

## Architecture

Layers, data flow and drawing: [docs/architecture.md](docs/architecture.md).

## Credits and legal

Format knowledge comes from the community, above all from Librelancer (see `THIRD_PARTY.md` and `docs/quellen.md`).

Freelancer is a trademark of its rights holders. This project is not affiliated with or endorsed by Microsoft or Digital Anvil. Licensed under Apache-2.0, see `LICENSE` and `NOTICE`.
