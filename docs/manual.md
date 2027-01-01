# Manual

re-freelancer is an unofficial fan-made engine for Freelancer. It brings no game files, you play with your own copy of the game.

## What you need

Your own installed copy of Freelancer (the folder with `EXE` and `DATA`) and Windows XP SP3 or later. The engine only reads your copy. The programs are checked for XP but have not run on a real XP machine yet. So far only the German version 1.0 of the game has been tested.

On a Mac with Apple Silicon and on Linux you build the engine yourself, see [macos.md](macos.md) and [linux.md](linux.md). The launcher is there too.

## Install

1. Download `re-freelancer-setup.exe` from the [latest release](https://github.com/maluramichael/re-freelancer/releases/latest) and start it. It is not signed, so Windows SmartScreen warns you: choose "More info", then "Run anyway".
2. The setup looks for your game. If the folder field is empty or wrong, click "Browse..." and pick the folder with `EXE` and `DATA`.
3. Click "Install". No administrator rights are needed.
4. Start "re-freelancer" from the Start menu and press Play.

The engine goes to `%LOCALAPPDATA%\Programs\re-freelancer`. Your saved games (folder `saves`) and your settings (`freelancer.ini`) are there too. Uninstalling keeps them. If the folder of the program cannot be written (a copy below `C:\Program Files`, a read only medium), settings, saved games and the log go to `%APPDATA%\re-freelancer` instead (macOS `~/Library/Application Support/re-freelancer`, Linux `~/.config/re-freelancer`). What is there keeps being used when the program folder can be written again. Nothing is moved.

The game writes `freelancer.log` beside its program: version, system, game folder, one line per step of the start and the error that ended it. If nothing comes up after Play, send that file with your report. If the game ends right after Play, the launcher says so, names the log and offers to open it. Uninstalling removes it.

## Launcher

![The launcher](images/launcher.png)

`re-freelancer-launcher.exe` shows Play and one card for each group of settings: Game, Picture, Sound and Controls. It has a control for every setting and key and writes `freelancer.ini`. "Browse" names another game folder, "Check installation" under Game reads all of it and says what is missing. The switches for one start are on the [command line](#command-line).

With `-story <mission>` (`M01a` to `M13`) a test pilot flies a new game up to the success of that mission while you watch. Your own save is left alone.

## Keys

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
| F2, F3 | fly to the target, dock with it (the base of a faction that is hostile to you refuses) |
| F6, then Up, Down or a click | map of the system, choose a target on it |
| F7, then Up, Down, -, Page Down, Delete or a click | the hold: throw out one, ten or all of what is in it, ammunition and kits too |
| F8, then Up, Down, Page Up, Page Down or a click | standings: how every faction stands to you, from friend to enemy, in flight and on a base |
| F1 | open or close the pause menu |
| Ctrl+V | chase camera or cockpit |
| Enter | launch again after docking |
| F5, F9 | take and restore a snapshot (developer tool) |
| F10 | options: window, size, renderer, half resolution (software renderer, faster and coarser, HUD and text stay sharp), performance display, music, sounds, intro films, keys, saved games; also in the main menu, the game stands still |
| Ctrl+F11 | performance display (frames per second and frame time): off, small, detailed |
| Esc, Enter, Space or a click | skip an intro film |
| Esc | skip a scene, close a window or stop the autopilot first. Otherwise, pause or resume the game |
| Alt+Enter | windowed or borderless (full screen) |

The keys can be changed in the options and in the launcher, F10 too ("Options menu" under Controls).

## Saved games

The game saves by itself into `saves/autosave.fl`, in the folder of the program (on an installed Windows game `%LOCALAPPDATA%\Programs\re-freelancer`): at every launch and landing, after trading, at the save points of the missions and after a mission. Every other `*.fl` in that folder is a saved game too.

"Load game" in the pause menu and on the title screen lists them, the autosave first, then the newest: description, place, mission, money and date. Choose with Up, Down, Page Up, Page Down or the mouse and load with Enter or a click. Delete (or Backspace) removes a saved game after asking once, the autosave stays. Escape goes back.

On a base, "Save game" writes a file of its own, named after the base and the system. Find it in the pause menu or on the Saves tab in options. In flight, while a scene plays and in a flight that saves nothing the row is grey.

The pause menu selects Resume first. Loading, returning to the title, starting a new game and closing the game ask before discarding unsaved progress. When the new game first autosaves, the previous autosave moves to a separate entry you can load.

A version before this one kept a single `autosave.fl` beside the program. The list shows it until the folder has its own autosave.

## Cheats: the teleporter

Tick "Cheats" under Game in the launcher (or write `cheats = 1` below `[testing]` in `freelancer.ini`). The options (F10) then have one more tab, Cheats, with the teleporter; Page Up from the first tab goes straight to it.

1. **Ship and money** says what you have after the jump: as carried (in the main menu before the first flight: as your saved game has it), as in a new game, or everything (the dearest ship with the best guns, missiles, repair kits and ten million credits).
2. **Mission** and "Start this mission" begin any of the story missions `M01a` to `M13`.
3. **Star system** and **Place** with "Go there" put you into open space at a jump gate, or onto any base of that system.

After a jump nothing is saved, your saved game stays as it was. "Load game" or "New game" in the main menu lead back to a game that saves. The original has no teleporter.

## Start in a mission

`-mission <mission>` on the command line lets you play from the start of any story mission, with a ship and money that fit it. It counts for one start, and nothing is saved: your saved game stays as it was. More in [testing.md](testing.md#start-in-a-mission).

## Command line

Without `-data` the program looks for the game in its own folder, then in the folder `freelancer.ini` names.

An unknown switch, or one that lacks its value, ends the program with exit code 2.

| Option | Effect |
|---|---|
| `-help` | list the switches |
| `-data <folder>` | the game folder |
| `-skipintro` | no intro films (also the default setting) |
| `-skipintro 0` | show the intro films whatever the setting says |
| `-system <nickname>` | show a star system from `DATA/UNIVERSE/universe.ini` instead of the menu |
| `-at <nickname>` | look at one object of that system (of `Li01` without `-system`) |
| `-start <base or object>` | start the flight there |
| `-autopilot <base>` | let the autopilot fly to that base |
| `-story <mission>` | a new game that the test pilot flies up to that mission |
| `-mission <mission>` | you take over at the start of that mission (`M01a`, `M01b`, `M02` to `M13`), nothing is saved |
| `-timefactor <n>` | run the flight n times as fast |
| `-after <seconds>` | with `-shot`: the picture after that much flight; without `-shot`: end after that time |
| `-ship <nickname>` | show one ship from `DATA/SHIPS/shiparch.ini` instead |
| `-renderer gdi` | draw in software, without Direct3D 9, Metal or OpenGL |
| `-shot <file.bmp>` | write one picture in 1920x1080 without a window |
| `-showcase-record <file.mp4>` | film `-story` (without it M13), needs ffmpeg in PATH |
| `-showcase-speed <n>` | game seconds in one second of the video |
| `-showcase-nomusic` | leave the music out of the video |
| `-check` | read every data file and report what fails |
