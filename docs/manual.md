# Manual

## What you need

Your own installed copy of Freelancer (the folder with `EXE` and `DATA`) and Windows XP SP3 or later. The engine only reads your copy. The programs are checked for XP but have not run on a real XP machine yet. So far only the German version 1.0 of the game has been tested.

On a Mac with Apple Silicon you build the engine yourself, see [macos.md](macos.md).

## Install

1. Download `re-freelancer-setup.exe` from the [latest release](https://github.com/maluramichael/re-freelancer/releases/latest) and start it. It is not signed, so Windows SmartScreen warns you: choose "More info", then "Run anyway".
2. The setup looks for your game. If the folder field is empty or wrong, click "Browse..." and pick the folder with `EXE` and `DATA`.
3. Click "Install". No administrator rights are needed.
4. Start "re-freelancer" from the Start menu and press Play.

The engine goes to `%LOCALAPPDATA%\Programs\re-freelancer`. Your save (`autosave.fl`) and your settings (`freelancer.ini`) are there too. Uninstalling keeps them.

## Launcher

![The launcher](images/launcher.png)

`re-freelancer-launcher.exe` shows Play and one card for each group of settings: Game, Picture, Sound, Controls, and Workshop with the switches for one start. It has a control for every setting, key and switch and writes `freelancer.ini`. "Browse" names another game folder.

Workshop also has "Story plays itself up to": give a mission from `M01a` to `M13` and a test pilot flies a new game up to the success of that mission while you watch. Your own save is left alone.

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
| F2, F3 | fly to the target, dock with it |
| F6, then Up, Down or a click | map of the system, choose a target on it |
| F7, then Up, Down, -, Page Down, Delete or a click | the hold: throw out one, ten or all of what is in it, ammunition and kits too |
| Ctrl+V | chase camera or cockpit |
| Enter | launch again after docking |
| F5, F9 | take and restore a snapshot (developer tool) |
| F10 | options: window, size, renderer, music, sounds, intro films |
| Esc, Enter, Space or a click | skip an intro film |
| Esc | stop the autopilot, open the menu, close the options |
| Alt+Enter | window or full screen |

The keys can be changed in the options and in the launcher.

## Command line

Without `-data` the program looks for the game in its own folder, then in the folder `freelancer.ini` names.

| Option | Effect |
|---|---|
| `-data <folder>` | the game folder |
| `-skipintro` | no intro films (also the default setting) |
| `-skipintro 0` | show the intro films whatever the setting says |
| `-system <nickname>` | show a star system from `DATA/UNIVERSE/universe.ini` instead of the menu |
| `-at <nickname>` | look at one object of that system (of `Li01` without `-system`) |
| `-start <base or object>` | start the flight there |
| `-autopilot <base>` | let the autopilot fly to that base |
| `-story <mission>` | a new game that the test pilot flies up to that mission |
| `-timefactor <n>` | run the flight n times as fast |
| `-after <seconds>` | with `-shot`: the picture after that much flight; without `-shot`: end after that time |
| `-ship <nickname>` | show one ship from `DATA/SHIPS/shiparch.ini` instead |
| `-renderer gdi` | draw in software, without Direct3D 9 or Metal |
| `-shot <file.bmp>` | write one picture in 1920x1080 without a window |
| `-check` | read every data file and report what fails |
