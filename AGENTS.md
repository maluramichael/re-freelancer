# For coding agents

re-freelancer is an unofficial fan-made engine for Freelancer (2003), written from scratch in C++, for Windows XP and later and natively for macOS on Apple Silicon and for Linux, never through Wine. It reads the data files of the player's own copy and runs the game mechanics with its own code. It takes no code from the original programs, has no hooks and loads no original DLL. People read [CONTRIBUTING.md](CONTRIBUTING.md); this file is the short version for you, plus what you would otherwise search for.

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
| Windows | `uv run --no-project python -I tools/build.py` (Visual Studio 2022, `-A Win32 -T v141_xp`) builds into `.local/bin/` and runs the tests |
| macOS | `sh tools/build-mac.sh -t` builds into `.local/bin-mac/` and runs the tests ([docs/macos.md](docs/macos.md)) |
| Linux | `sh tools/build-linux.sh -t` builds into `.local/bin-linux/` and runs the tests ([docs/linux.md](docs/linux.md)) |
| Before a pull request | Windows `uv run --no-project python -I tools/check.py --full` (format, lint, AddressSanitizer, leaks), macOS `sh tools/check.sh`; everywhere `uv run --no-project python -I tools/check_files.py` and `tools/sauber.py` |

Requirements: [docs/building.md](docs/building.md). The game goes to `.local/game/` (`DATA`, `EXE`, `DLLS`), how to unpack it is in [docs/spieldaten.md](docs/spieldaten.md). Tests that need game data skip themselves without it, so "passed" with many skipped cases says little about the game: report the number of skipped cases. The full run with data flies whole missions and takes long; run the tests of your module first (`freelancer_test <game folder> <name>`). `uv run --no-project python -I tools/affected.py` lists the cases your change can break, each with its reason, `--run` builds and runs them (`--explain <case>`, `--full`; how it chooses: the head of [tools/affected.py](tools/affected.py)).

See a change without opening a window (needs game data):

```
freelancer -data <game folder> -autopilot <base> -shot picture.bmp -after 60
freelancer -data <game folder> -system Li01 -at <object> -shot picture.bmp
```

Look at the picture before you say it is right.

## Where things are

| | |
|---|---|
| Index of the docs: sources, formats, open points | [docs/README.md](docs/README.md) |
| The way through the campaign: goals, order, traps, known faults of the original | [docs/loesungsweg.md](docs/loesungsweg.md) |
| What was read from the original programs, with addresses | [docs/original.md](docs/original.md) |
| `engine/`, `app/` (freelancer.exe), `launcher/`, `setup/`, `tests/` | layers in [docs/architecture.md](docs/architecture.md) |
| `pilot/` | the story autopilot, `freelancer -story <mission>` |
| Shared code of the sister projects | [anvil](https://github.com/maluramichael/anvil), fetched by CMake at a fixed tag, never `master` (`tools/anvil_bump.py`) |
| Progress | `progress/features.txt`; after a wave `uv run --no-project python -I tools/progress.py --run` |
| Gallery of the README | list in `docs/images/shots.txt`; after a visible wave `uv run --no-project --with pillow python -I tools/shots.py` (needs game data) |

## Code quality

Write simple, direct code that reads from top to bottom, and leave every place you work in a little cleaner than you found it. Read these two before larger work, they hold for all our game engines: [50 C++ mistakes and how to avoid them](https://github.com/maluramichael/anvil/blob/master/docs/cpp-rules.md) and [clean code](https://github.com/maluramichael/anvil/blob/master/docs/clean-code.md) (structure, managers, ECS, call chains, comments). What this file says about this project goes first.

- Search before you write: use or extend the helper that exists. The same logic or value in two places becomes one, when both change for the same reason.
- Do not let huge files and functions grow. Put new code into a file of its own and move out the part you work on, by topic.
- Every resource has one owner that frees it. No `new`, `delete` or `malloc`, a raw pointer never owns, every member has a value where it is declared.
- Game files, saves and network data are untrusted: check sizes, counts, offsets and nesting before you allocate, index or loop. Broken data throws an exception that names the file, it never crashes.
- No chains like `a->b()->c()->d()`: pass in what is needed. Name a class after what it does, not `Manager`, `Helper` or `Util`.
- A variable earns its line when it names something new, is used more than once or is expensive. No leftovers in the diff.
- A comment says only what the code cannot: a trap, a reason, the source of a fact, an oddity of the original. Never what the next line does. Comments get old, so read the code itself, and change or delete the comment together with the code.
- A clean-up changes no behaviour and gets its own commit. Anything larger or elsewhere: tell your user and suggest a pull request of its own.
- Changed a lot? Run the tests of the modules you changed and of those that use them, and compare with the state before. A test that passed before and fails now is yours to fix, not to adapt or skip. Try `uv run --no-project python -I tools/sauber.py` too, it lists long files, duplicates and wrong layers. It is a hint: old findings elsewhere can stay.
- Everything others see is in English: code, names, comments, commits, branches, issues, pull requests, reviews, messages to other developers and their agents. What you talk about with your own user is up to you.

## Conventions

- Base branch `master`. Commit only your own files by path (`git add <paths>`). No merge commits, no force push. The one exception is a contributor's pull request: its commits keep their SHAs, and if `master` moved on, `master` is merged into the pull request's branch.
- Python only through `uv run --no-project python -I`.
- Docs in `docs/`, code comments and commit messages in English, no em dashes. README, LICENSE and THIRD_PARTY.md are English.
- The original behaviour is the default or stays selectable. An improvement is an option.
- Windows, tests and `-shot` run unseen and silent (`FREELANCER_BACKGROUND=1`). A test never opens a visible window.
- Windows XP has to keep working: 32 bit, no newer imports (`tools/xp_check.py`).
- `docs/progress.*` and the status and gallery blocks in the README are generated, do not edit them.
- One topic per pull request. Clean-up of the code you touch belongs to it as its own commit, other clean-up does not ([Code quality](#code-quality)). Fill in the template, with screenshots when something can be seen.
