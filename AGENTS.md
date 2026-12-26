# For coding agents

re-freelancer is a new engine in C++ for Freelancer (2003), for Windows XP and later and natively for macOS on Apple Silicon, never through Wine. It reads the data files of the player's own copy and rebuilds the game. It takes no code from the original programs, has no hooks and loads no original DLL. People read [CONTRIBUTING.md](CONTRIBUTING.md); this file is the short version for you, plus what you would otherwise search for.

## Hard limits

- Never add game files, original programs, memory dumps, Ghidra projects or archives (`*.gpr`, `*.rep`, `*.gar`) or decompiler output, also not renamed or translated line by line. Your user may decompile their own copy and you may read the result to understand the behaviour. Then write down in words what it does, and write new code from that, in the structure of this engine. Name program and address as the source, for example `common.dll 0x062ed780`.
- Everything checked in is public: no credentials, tokens or serial numbers, no machine names, internal addresses or user paths. What must not get out goes below `.local/`, which is ignored.
- Never download the game or ask for a download. Without game data, work with the tests that need none.
- Read other projects (listed in [docs/quellen.md](docs/quellen.md)), write your own code and name where the knowledge comes from. Run nothing from a foreign clone.
- Do not invent how the original behaves. Look in `docs/` (above all [docs/original.md](docs/original.md)), measure, or ask your user. Keep what is proven apart from what is guessed, in the code comment and in the pull request.
- Do not claim a test, a mission or a screenshot you did not run. Say what is untested.
- Do not open issues or pull requests without your user having read them.

## Build and test

| System | Command |
|---|---|
| Windows | `pwsh -File tools/build.ps1` (Visual Studio 2022, `-A Win32 -T v141_xp`) builds into `.local/bin/` and runs the tests |
| macOS | `sh tools/build-mac.sh -t` builds into `.local/bin-mac/` and runs the tests ([docs/macos.md](docs/macos.md)) |
| Before a pull request | Windows `pwsh -File tools/check.ps1 -Full` (format, lint, AddressSanitizer, leaks), macOS `sh tools/check.sh`; everywhere `uv run --no-project python -I tools/check_files.py` and `tools/sauber.py` |

Requirements: [docs/building.md](docs/building.md). The game goes to `.local/game/` (`DATA`, `EXE`, `DLLS`), how to unpack it is in [docs/spieldaten.md](docs/spieldaten.md). Tests that need game data skip themselves without it, so "passed" with many skipped cases says little about the game: report the number of skipped cases. The full run with data flies whole missions and takes long; run the tests of your module first (`freelancer_test <game folder> <name>`).

See a change without opening a window (needs game data):

```
freelancer -data <game folder> -autopilot <base> -shot picture.bmp -after 60
freelancer -data <game folder> -system Li01 -at <object> -shot picture.bmp
```

Look at the picture before you say it is right.

## Where things are

| | |
|---|---|
| Index of the docs: plan, sources, formats, state | [docs/README.md](docs/README.md) |
| The way through the campaign: goals, order, traps, known faults of the original | [docs/loesungsweg.md](docs/loesungsweg.md) |
| What was read from the original programs, with addresses | [docs/original.md](docs/original.md) |
| `engine/`, `app/` (freelancer.exe), `launcher/`, `setup/`, `tests/` | layers in [docs/architecture.md](docs/architecture.md) |
| `pilot/` | the story autopilot, `freelancer -story <mission>` |
| Shared code of the sister projects | [anvil](https://github.com/maluramichael/anvil), fetched by CMake at a fixed tag, never `master` (`tools/anvil_bump.py`) |
| Progress | `progress/features.txt`; after a wave `uv run --no-project python -I tools/progress.py --run` |
| Gallery of the README | list in `docs/images/shots.txt`; after a visible wave `uv run --no-project --with pillow python -I tools/shots.py` (needs game data) |

## Conventions

- Base branch `master`. Commit only your own files by path (`git add <paths>`). No merge commits, no force push.
- Python only through `uv run --no-project python -I`.
- Docs in `docs/`, code comments and commit messages in English, no em dashes. README, LICENSE and THIRD_PARTY.md are English. Some older documents are German.
- The original behaviour is the default or stays selectable. An improvement is an option.
- Windows, tests and `-shot` run unseen and silent (`FREELANCER_BACKGROUND=1`). A test never opens a visible window.
- Windows XP has to keep working: 32 bit, no newer imports (`tools/xp_check.py`).
- `docs/progress.*` and the status and gallery blocks in the README are generated, do not edit them.
- One topic per pull request, no unrelated clean-up. Fill in the template, with screenshots when something can be seen.
