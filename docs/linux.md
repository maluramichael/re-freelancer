# Linux build

The engine, the game, the launcher and the tests build natively on Linux with gcc or clang and SDL2, without Wine. As of 2026-12-29. There is no download and no setup, you build it yourself.

## Build and start

Requirements: CMake 3.20 or later, a C++17 compiler, git, and the development files of SDL2, FreeType and fontconfig. FFmpeg 5.1 or later with `pkg-config` adds the films, without it the game skips them. The list the CI uses on Ubuntu 24.04:

```
sudo apt-get install -y cmake clang libsdl2-dev libgl1-mesa-dev libfreetype-dev libfontconfig1-dev libpng-dev
```

```
sh tools/build-linux.sh              # builds into .local/bin-linux
sh tools/build-linux.sh -t           # and runs all tests
sh tools/build-linux.sh -t launcher  # only the cases with this in their name
cp .local/bin-linux/freelancer .local/bin-linux/re-freelancer-launcher "<game folder>/"
"<game folder>/re-freelancer-launcher"
```

The launcher takes the game it lies beside, writes `freelancer.ini` next to itself and Play starts `freelancer` from the same folder. The game folder is your own installation with `EXE` and `DATA` (capitals do not matter, the engine finds the files either way). `freelancer` also runs without the launcher.

"Browse" opens the folder dialog of `zenity` or `kdialog`; without either, type the folder.

## What differs from Windows

The platform parts are those of macOS ([macos.md](macos.md)) with two exceptions: text comes from the fonts of the system through fontconfig and FreeType, and the picture is drawn in software.

## Tested

On Arch Linux (x86_64, gcc 16.2, sdl2-compat 2.32, FFmpeg 9.1) over SSH, with a virtual screen and without sound: all 375 test cases pass with game data, the launcher finds the game beside it, and Play starts the game with the chosen settings and switches. The CI (`.github/workflows/platforms.yml`) builds with clang on Ubuntu 24.04 and runs the launcher tests that need no game data.

Not tried: a visible window on a real desktop (X11 or Wayland), sound and films by ear and eye, the folder dialog, a gamepad, other distributions.
