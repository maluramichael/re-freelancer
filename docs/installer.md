# Setup (re-freelancer-setup.exe)

Anvil builds the installer with `anvil_add_setup` and handles the window, command line and file operations.
`setup/setup.cpp` supplies the game description and connects `setup/game_check.cpp` and `setup/game_hooks.cpp`.

## What the setup does

A Win32 program with one English dialog, built like the engine (v141_xp, static runtime, subsystem 5.01). It holds only our own programs and documents as `RCDATA`: `freelancer.exe`, `re-freelancer-launcher.exe`, `LICENSE`, `NOTICE` and `THIRD_PARTY.md` (as text files with CRLF). No file of the game.

1. Game folder: from `/game`, else the first usable one of: our own Apps entry (last installation), `HKLM\SOFTWARE\Microsoft\Microsoft Games\Freelancer\1.0`, value `AppPath` (as a 32-bit program under `WOW6432Node`), `%ProgramFiles%\Microsoft Games\Freelancer`. Else "Browse...".
2. Check (`setup/game_check.cpp`): `EXE\Freelancer.ini` and the data folder it names, plus the lists for universe, objects and ships.
3. Installation to `%LOCALAPPDATA%\Programs\re-freelancer`, without admin rights: programs, documents, a copy of the setup, `freelancer.ini` with `[game] folder`, a shortcut "re-freelancer" to the launcher in the start menu and on request on the desktop, an Apps entry under `HKCU\...\Uninstall\re-freelancer`. The game folder is only read.
4. Uninstall (button in the setup or Apps entry): programs, documents, setup copy, shortcuts and Apps entry are removed. The folder `saves` with the saved games stays. `freelancer.ini` stays only if it holds more than the folder written by the setup; else it goes too, and nothing of the program folder is left. The setup copy deletes itself through a briefly waiting `cmd`.

## How the program finds the game data

Without `-data`, `freelancer.exe` takes its own folder if the game is there, else `[game] folder` from the `freelancer.ini` next to it (`app/game_folder.cpp`). It reads the folder also in background mode, where the other settings are not read. Paths are UTF-8 inside the engine, `freelancer.ini` stays in the code page of the system. The setup cannot take a folder outside that code page; the launcher can, hands it over with `-data` and asks for it again at its next start.

## Calls

Run `re-freelancer-setup.exe /S [/game <folder>] [/dir <target>] [/desktop] [/force]` to install silently.
Use absolute paths. `/dir` selects the program folder. Without it, updates use the previous location and new installs use the default above.
Use `/S /uninstall` to remove the installation. Switches accept either `/` or `-`.
The log stays in `%TEMP%\re-freelancer-setup.log` after uninstalling.

| Exit code | Meaning |
|---|---|
| 0 | ok |
| 1 | error (message in the log) |
| 2 | unknown edition without `/force` (reserved by Anvil) |
| 3 | no game data in the folder |

Code 2 (unknown edition) does not occur: the engine runs nothing from the programs of the game and only reads data, so there is no hash comparison. `/force` is accepted so that calls work as in the other re projects, and has no effect.

## Build and release

| Command | Effect |
|---|---|
| `uv run --no-project python -I tools/build_setup.py --version 0.1.0 [--full] [--portable]` | builds everything, tests without game data (with `--full` also with), tries the setup; `--portable` also packs `re-freelancer-0.1.0-portable.zip`, the files of the setup to unpack |
| `uv run --no-project python -I tools/setup_test.py [--game <folder>]` | only the trial of the built setup |
| `uv run --no-project python -I tools/release.py 0.1.0 [--dry-run]` | sets the tag `v0.1.0` and pushes it; `.github/workflows/build.yml` builds the GitHub release from it with the text from `tools/release-notes.md` |

`tools/release-notes.md` has to be brought up to date before every release.

## Test switches

- `/testroot <folder>` puts the program in `<folder>\app` by default, shortcuts under `<folder>\startmenu` and `<folder>\desktop`, and the entry under `HKCU\Software\anvil-setup-test\<folder hash>\re-freelancer`. None of this shows up in the user's Start menu, desktop or Apps.
- `-set -autopilot=<base>` (any switch of the program), `-play` presses Play; unattended, what the game prints goes to the launcher's output
- `-background -shot <picture.png> -quit` captures the setup window offscreen and closes it without activation or message boxes.

From Git Bash set `MSYS_NO_PATHCONV=1` first, else `/S`, `/game` and `/testroot` turn into file paths.

## Icon

`app/freelancer.ico`, own design (`tools/make_icon.py`: "F" on dark petrol with the red "re" badge of the re projects), as resource 1 in engine, launcher and setup.

## Checked and open

Checked on Windows 11:

- `tools/build_setup.py --version 0.1.0 --full`: setup test with `/testroot` (an empty folder is refused, install, the installed program finds the game without `-data` and reaches the main menu, with the counter-check without ini, uninstall without leftovers, save and changed ini stay) and `tools/xp_check.py` over setup, program and launcher.
- `tools/prove.py`: build, install into an empty folder, Play in the installed launcher (`-play`), the flight autopilot docks in the same system and in another one, the installed game plays the story from New Game by itself (`-story`, see [durchspielen.md](durchspielen.md)), uninstall. Log in `.local/prove.log`.

Not checked: install into the real user profile (without `/testroot`), buttons and message boxes by hand, the entry in the Windows settings, the registry value `AppPath` on an installation made by the original setup, start on Windows XP, the GitHub workflow run.
