# Building

How to build re-freelancer, an unofficial fan-made engine for Freelancer, from source.

## Requirements

- Windows: Visual Studio 2022 with "MSVC v141 x86/x64 (14.16)" and "C++ Windows XP Support for VS 2017 (v141)", CMake 3.20 or later, git, [uv](https://docs.astral.sh/uv/) for the Python tools.
- macOS (Apple Silicon): `brew install cmake sdl2 ffmpeg pkgconf`, details in [macos.md](macos.md).
- Linux: CMake, git, a C++17 compiler, SDL2, FreeType and fontconfig, details in [linux.md](linux.md).
- For the tests with game data: your own copy of the game in `.local/game/`, how to unpack it is in [spieldaten.md](spieldaten.md).

## Build and test

```
uv run --no-project python -I tools/build.py              # builds and runs the tests
uv run --no-project python -I tools/build.py --no-test    # builds only
uv run --no-project python -I tools/build.py --game <folder>  # another game folder
sh tools/build-mac.sh -t                      # macOS
sh tools/build-linux.sh -t                    # Linux
```

Windows builds go to `.local/bin/`: `freelancer.exe`, `re-freelancer-launcher.exe`, `re-freelancer-setup.exe` and `freelancer_test.exe`. With game data every case runs in a process of its own, half as many at once as the machine has cores, and the run ends with the list of failed cases; `--test-timeout` is the limit of each case in seconds. The output of each case is in `.local/bin/logs/`. Run a part of the tests with `freelancer_test.exe <game folder> <name>`. Cases that need game data are skipped without it.

On Windows, `uv run --no-project python -I tools/desktop_link.py` puts a link "re-freelancer (dev)" on the desktop that starts the newest build from `.local/bin` with the data of `.local/game`.

## Checks

```
uv run --no-project python -I tools/check.py --full                  # format, lint, AddressSanitizer, leaks
uv run --no-project python -I tools/sauber.py                # size and duplication of files
uv run --no-project python -I tools/check_files.py           # no game files or programs
uv run --no-project python -I tools/progress.py --check      # progress chart fits the feature list
uv run --no-project python -I tools/shots.py --check         # gallery fits docs/images/shots.txt
```

On macOS and Linux `sh tools/check.sh` takes the place of `check.py`.

## Setup and release

`uv run --no-project python -I tools/build_setup.py --version 0.1.0` builds the setup, details in [installer.md](installer.md).

## Layout

| Folder | What is in it |
|---|---|
| `engine/` | readers for the game files, renderers, flight, combat, bases, story, menu, sound |
| `app/` | the program and its command line |
| `pilot/` | the test pilot that flies the story, for the tests and for `-story` |
| `launcher/` | what re-freelancer adds to the launcher of [anvil](https://github.com/maluramichael/anvil) |
| `setup/` | the setup |
| `tests/` | tests, many of them need the game data |
| `tools/` | build, checks, progress chart, gallery |
| `docs/` | notes on the game and the engine |

How the layers fit together: [architecture.md](architecture.md).
