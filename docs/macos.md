# macOS build

The engine, the game and the tests build natively on Apple Silicon with clang and SDL2, without Wine. As of 2026-12-22. Setup, launcher and the comparison with the original program stay on Windows.

## Build, run, test

```
brew install cmake sdl2
sh tools/build-mac.sh                # builds into .local/bin-mac
sh tools/build-mac.sh -t             # and runs all tests, several processes at once (about 2 minutes on 18 cores)
sh tools/build-mac.sh -t story_m03   # only the cases with this in their name
.local/bin-mac/freelancer -data "<game folder>"
```

The first configure fetches anvil from GitHub. The tests look for the game in `FREELANCER_GAME_DIR`, then `.local/game`, then `~/Games/freelancer`; how to unpack it is in [spieldaten.md](spieldaten.md). Without the game those cases are skipped. The output of every case is in `.local/bin-mac/logs`.

`FREELANCER_BACKGROUND=1` hides the window, takes no focus, shows no Dock icon and opens no sound device. The tests and the autopilot set it themselves. `-shot <file.bmp>` writes a picture without any window.

## Platform layer

CMake picks one implementation per platform (`engine/CMakeLists.txt`).

| Part | Windows | macOS |
|---|---|---|
| Window, keys, mouse | `platform/window.cpp` (Win32) | `platform/window_sdl.cpp`, on `re::sdl::Window` of anvil |
| Text | `platform/text.cpp` (GDI) | `platform/text_mac.cpp` (Core Text) |
| Sound | `audio/output.cpp` (waveOut) | `audio/output_sdl.cpp`, on `re::sdl::AudioOutput` of anvil |
| Drawing | `render/d3d9_renderer.cpp`, else software | `render/soft_renderer.cpp` |
| Clock | `core/clock.h` | the same file |
| Films | `video/movie.cpp` (Windows Media Format) | none |

`app/display.cpp` joins window and renderer, so that `play.cpp` and `viewer.cpp` are the same on both. Sizes and mouse positions are points: on a Retina screen the picture is drawn at half the pixels and enlarged. Alt+Enter, Option+Enter and Cmd+Enter switch to the full screen.

## Checks before a push

On a Mac `.githooks/pre-push` runs `tools/check.sh` in place of `tools/check.ps1`: format of all files, the build and the tests with AddressSanitizer, without game data as on Windows. After that `tools/sauber.py --gate` runs in full. clang-format and clang-tidy come from PyPI through `uvx` in fixed versions. The strict lint, the leak check, the gallery and the 32-bit build run in the CI.

## Same result as on Windows

`data_story_first_mission_flown` flies M01a with the autopilot. Its log (objectives, trade lanes and docking, to a tenth of a second) is line for line the same on both systems, compared on 2026-12-22 with a Windows build of `38989dd`. clang builds with `-ffp-contract=off` for that.

Two flown cases pass on Windows and fail here: `data_story_m12_flown` and `data_story_m12_lost_after_its_save_point`. `tools/build-mac.sh -t` reports them as known.

- **What happens:** the test autopilot flies to the marker of the lair's shield. The last generator is 3.4 km from there and he only looks for enemies within 2 km, so he waits until the time of the mission is up.
- **Cause:** a gap in the autopilot (`tests/test_story_m11.cpp`), not in the engine. Which generator is left depends on the course of the fight. Moving the ship by millimetres at the start gave 1 success in 41 flights on the Mac.
- **Assumption:** the fight runs differently from Windows because the math libraries round the last digit differently. Not measured.

## Known gaps

- **Films:** skipped, the game starts in the menu. macOS has no decoder for WMV.
- **Speed:** software drawing only. On an 18-core Mac a frame of the flight takes 34 ms at 1280x720 and 64 ms at 1920x1080, the menu 11 and 20 ms.
- **Font:** without "Agency FB" on the Mac the texts use "Avenir Next Condensed".
- **Files:** `freelancer.ini` and the save lie next to the program. There is no app bundle and no signature.
- **Not tried by hand:** the visible window, the full screen and audible sound. The tests cover the hidden window and its events.
