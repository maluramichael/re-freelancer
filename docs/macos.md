# macOS build

The engine, the game and the tests build natively on Apple Silicon with clang and SDL2, without Wine. As of 2026-12-22. The launcher (`re-freelancer-launcher`) is built too, its window comes from SDL. Setup and the comparison with the original program stay on Windows. Linux builds the same way ([linux.md](linux.md)).

## Build, run, test

```
brew install cmake sdl2 ffmpeg pkgconf
sh tools/build-mac.sh                # builds into .local/bin-mac
sh tools/build-mac.sh -t             # and runs all tests, several processes at once (JOBS=9 on 18 cores: 100 s)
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
| Drawing | `render/d3d9_renderer.cpp`, else software | `render/metal_renderer.mm`, else software |
| Clock | `re/clock.h` of anvil | the same header |
| Films | `video/movie.cpp` (Windows Media Format) | `video/movie_libav.cpp` (FFmpeg libraries of the system), without them `video/movie_none.cpp` |

`app/display.cpp` joins window and renderer, so that `play.cpp` and `viewer.cpp` are the same on both. With Metal, sizes and mouse positions are real pixels (`Window::use_pixels`); in software they are points, so on a Retina screen that picture is drawn at half the pixels and enlarged. Alt+Enter, Option+Enter and Cmd+Enter switch to the full screen.

## Metal renderer

`render/metal_renderer.mm` draws the same `Scene` as the other two. `app/display.cpp` takes it if there is an Apple GPU; `-renderer gdi` or `renderer=gdi` in `freelancer.ini` forces software. The idea comes from re-sacredgold (`engine/gfx/metal_renderer.mm`).

- **Same arithmetic as in software:** the shader (`render/metal_shader.h`) repeats the steps of `soft_renderer.cpp`, with fast math off: corners on 1/256 pixel, bilinear weights in 1/256, one rounding at the end. It blends by reading the target pixel, which every Apple GPU can do.
- **Difference** (`tests/test_metal.cpp`, cases in `tests/card_cases.cpp`): none for flat triangles, textures one to one, backdrops and the flat layer. Scenes from the game data differ in at most 0.06 % of the pixels, by more than one level in at most 0.008 %. The interpolation between the corners is the card's own.
- **A shader that does not compile** means software and about 25 times the frame time; the game only prints `drawing in software`. macOS 26.6 refuses a fragment function that calls another one, so shared steps are plain `static` functions. The tests of `tests/test_metal.cpp` fail then, they skip only without an Apple GPU.
- **Data per frame:** vertices and indices are copied every frame, each mesh once however many draws point into it. Textures only when they are new or their `revision` changed.
- **Window:** the picture is drawn into a texture and copied into the Metal layer that SDL's renderer already has. A hidden window has no layer, there the picture can only be read back.
- **OpenGL:** the renderer of Linux ([linux.md](linux.md)) is built on the Mac too, but only its tests use it. The Mac has a real card for them.

Frame times on an M5 Max with 18 cores, 2026-12-23, middle one of several frames, including the way back into memory (`data_metal_is_faster_than_software` prints them):

| Picture | Menu, Metal | Menu, software | Flight, Metal | Flight, software |
|---|---|---|---|---|
| 1280x720 | 1.2 ms | 16 ms | 1.4 ms | 73 ms |
| 1920x1080 | 1.8 ms | 33 ms | 2.2 ms | 144 ms |
| 3840x2160 | 5.8 ms | 149 ms | 4.8 ms | 495 ms |

In a visible window of 2000x1200 pixels the flight keeps the 120 Hz of the screen (8.3 ms per frame with everything).

## Films

The three films of the start are WMV2 with WMA 2 sound. macOS decodes neither, so `video/movie_libav.cpp` uses the FFmpeg libraries installed on the system. The idea comes from re-sacredgold (`engine/video/movie_player_libav.cpp`).

- **Build:** `engine/CMakeLists.txt` finds them with `pkg-config`, FFmpeg 5.1 or later. Without them `movie_none.cpp` is built, CMake says so and the game skips the films.
- **Run:** they are linked weakly. If FFmpeg was removed or got a new major version the game still starts, skips the films and prints the reason. After a new major version, build again.
- **License:** nothing of FFmpeg is in this repository or in the program. Homebrew's FFmpeg is under the GPL 3 or later: whoever passes on a Mac program together with these libraries has to follow that license.
- **Sound:** goes to the mixer without the time stamps of its pieces. In these files it begins 93 ms after the picture by its stamps; this silence is left out.

Checked on 2026-12-23 with FFmpeg 9.0.2: 302, 450 and 6608 pictures, 10.08, 16.25 and 227.23 seconds of sound, as many as `ffmpeg` decodes (`data_films_decode`). `data_program_start_plays_the_film_sound` starts the real program and reads how much film sound the mixer has played.

## Checks before a push

On a Mac `.githooks/pre-push` runs `tools/check.sh` in place of `tools/check.py`: format of all files, the build with AddressSanitizer, clang-tidy with the rules of `.clang-tidy` over the changed `.cpp`, and the tests without game data as on Windows. After that `tools/sauber.py --gate` runs in full. clang-format and clang-tidy come from PyPI through `uvx` in fixed versions. A few checks that give false alarms on macOS are off (`TIDY_OFF` in `check.sh`); these, the leak check, the gallery and the 32-bit build run in the CI.

## Same result as on Windows

`data_story_first_mission_flown` flies M01a with the autopilot. Its log (objectives, trade lanes and docking, to a tenth of a second) is line for line the same on both systems, compared on 2026-12-22 with a Windows build of `38989dd`. clang builds with `-ffp-contract=off` for that.

All flown story cases pass here. `known` in `tools/build-mac.sh` is the place for a case that fails on the Mac only, with its cause noted here; it is empty now.

- **What happens:** the test autopilot flies to the marker of the lair's shield. The last generator is 3.4 km from there and he only looks for enemies within 2 km, so he waits until the time of the mission is up.
- **Cause:** a gap in the autopilot (`pilot/plan_m11.cpp`), not in the engine. Which generator is left depends on the course of the fight. Moving the ship by millimetres at the start gave 1 success in 41 flights on the Mac.
- **Assumption:** the fight runs differently from Windows because the math libraries round the last digit differently. Not measured.

## Known gaps

- **Intel Macs:** no Metal renderer, they draw in software. Not tried.
- **Font:** without "Agency FB" on the Mac the texts use "Avenir Next Condensed".
- **Files:** `freelancer.ini` and the save lie next to the program. There is no app bundle and no signature.
- **Not tried by hand:** the full screen and audible sound, of the films too. The tests cover the hidden window and its events; the visible window was compared once with the software picture (2026-12-23).
