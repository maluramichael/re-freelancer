# Web build: what a browser version would take

Exploration of 2026-12-31 (FRL-8862). There is no web build in this repository. This page says what was tried, what is still open and which way is recommended.

**Short answer:** it works, and with little change. A throwaway trial of the engine ran in Chrome, Firefox and WebKit at 1280x720 with 59 to 104 frames a second, with the game files read from the player's own folder. The program is a download of about 1 MB. What is missing is what a player needs around it: a start page, saves that stay, the films, and touch controls for a tablet.

Marks: **run** was tried here, **read** comes from the linked documentation, **assumed** is neither.

## What was run

Emscripten 7.0.5 on an Apple M5 Max, anvil 0.43.0, the state of `master` before this page (505 cases in the last full run). All browsers ran unseen through Playwright.

| Trial | Result |
|---|---|
| Compile engine, pilot, launcher and tests with the real CMake files | works after the changes below, about 200 lines in both repositories; the program is 3.5 MB, 1.33 MB with gzip, 0.99 MB with brotli |
| The tests in Node, software renderer, with threads | of 528 case names in the sources 484 pass, 25 exist on Windows only, 19 fail. The 19 open a window or start a second program, neither of which works there. Among those that pass are the playthrough and all story scenes on bases |
| Picture of system Li01, 1920x1080, against the native Mac build | equal in every byte |
| Picture of a ship | one byte off by one |
| Picture of a flight | only regions with text of the HUD differ, the trial draws with another font |
| Flight from Manhattan and back, WebGL2 | Chrome 159, Firefox 156 and Playwright's WebKit 26.6, no fault seen in the pictures looked at |
| Main menu, click on "New game", opening scene | Chrome |
| Story pilot in M01a, eight times as fast | Chrome, 434 s of game time in about a minute, then the trial was ended. The mission was not flown to its end there |

Not tried: Safari itself, any iPad or phone, Windows or Linux browsers, a weak graphics card, whether the sound is right (the device opened, nobody listened), full screen, a flight with the mouse by a person, the threaded build in a browser.

### Speed and memory

Time of the processor per frame at 1280x720. It leaves out the work of the graphics card. Single frames took up to half a second while a scene was loading.

| | Chrome | Firefox | WebKit |
|---|---|---|---|
| Menu, WebGL2 | 5 ms | 6 ms | 8 ms |
| On the base after the flight, WebGL2 | 7 ms | 10 ms | 8 ms |
| Flight, software renderer on one thread | 61 ms | 79 ms | 57 ms |

In Node with eight threads the software renderer takes 14 ms a frame, the native build 7 ms (`data_software_renderer_flight_time`).

The program's memory was 128 MB in the menu, 382 MB after the flight and 459 MB in the mission. That leaves out the textures on the card and what the browser itself needs.

## Toolchain

**Emscripten.** It brings SDL2, FreeType, WebGL2, files and a CMake toolchain file, so `emcmake cmake` takes the project as it is. The alternatives leave exactly these parts to us: plain clang with WASI has no window, no graphics and no sound, and a rewrite in TypeScript would be a second engine.

In CMake the web is one more platform beside Windows, macOS and Linux: `if(EMSCRIPTEN)` picks its files, as `if(APPLE)` does. Nothing in the Windows part changes, so XP is not touched. A web build has its own script and its own folder, and the version of Emscripten has to be pinned.

Two switches decide the design:

| Way to wait (files, next frame) | Needs | Verdict |
|---|---|---|
| **JSPI**, the program is suspended by the browser | Chrome 137, Firefox 153, Safari 27 ([caniuse](https://caniuse.com/wf-wasm-jspi), [WebKit](https://webkit.org/blog/18325/webkit-features-for-safari-27-0/)) | recommended: the game loop stays as it is, no special headers, used in the trial |
| Asyncify, the compiler rewrites the program | any browser | larger and slower, about 50 % ([Emscripten](https://emscripten.org/docs/porting/asyncify.html)); a fallback for older browsers |
| Threads, `main` runs in a worker | the headers COOP and COEP on the server ([Emscripten](https://emscripten.org/docs/porting/pthreads.html)) | only worth it if one thread turns out too slow |

## anvil, part by part

"As it is" means that it compiled; what is said about running it is said separately.

| Part | In a browser |
|---|---|
| `core` (files, ini, log, PNG, inflate, clock, ...) | as it is. `clock`: `sleep_ms` has to give control back to the browser |
| `audio`, `mp3`, `video` (Smacker) | as they are |
| `sdl`: key map, game pad, audio output | as they are. The audio goes through SDL's ScriptProcessor, which browsers call deprecated. A run without a sound device starts a thread and needs another way |
| `sdl`: window | asks for OpenGL ES 3.0 instead of 3.3 core |
| `gl` | small web version, see below |
| `text` | web version: FreeType with a font that is shipped. There are no system fonts |
| `launcher` core | as it is, but only the settings list would be of use |
| `launcher_ui` | compiles after a missing `#include <cstdlib>`; makes no sense there, the start page takes its place |
| `lua` | assumed to work, plain C |
| `lobby` | no: a page has no sockets of its own, see multiplayer |
| `setup`, `win32` | no |

## re-freelancer, part by part

| Part | In a browser |
|---|---|
| `engine/assets`, `data`, `game`, `config`, `ui`, `audio`, `pilot` | as they are. Eleven files use `std::atoi` and the like without `<cstdlib>`, which other compilers forgive |
| `engine/core/files.cpp` | the one place all game files go through. Its reading and its folder listing get a web version |
| `engine/render`: software | as it is, on one thread. Good for comparing pictures, too slow to play |
| `engine/render`: OpenGL | becomes WebGL2 with small changes |
| `engine/platform` | the SDL window as it is, text needs the shipped font |
| `engine/video` | `movie_none.cpp` for a start: the films are skipped |
| `app` | the loop as it is with JSPI. Folder of saves and ini has to be one that stays |
| `launcher`, `setup` | not needed |
| `tests` | run in Node, apart from those with windows or a second program |

## Drawing

**WebGL2 with the renderer we have.** All that had to change in the trial:

- Shaders begin with `#version 300 es` and name their precision. The rest of `gl_shader.h` compiles unchanged.
- `glDrawElementsBaseVertex` does not exist: the vertex attributes are pointed at the mesh before each draw.
- `glMapBufferRange` does not exist: `glBufferSubData`, which `StreamBuffer` already has as its slow way.
- No BGRA: the frame is made as RGBA and red and blue change places when a picture is read back.
- `glClearDepthf` instead of `glClearDepth`, and the loader has to accept that seven functions of the list in `re/gl/api.h` are missing (the three above among them, the other four are not used here).

WebGPU would mean a new renderer and new shaders. It runs in fewer places ([status](https://github.com/gpuweb/gpuweb/wiki/Implementation-Status): Firefox on Linux only in test versions) and solves no problem we have: WebGL2 already keeps up with the screen. azeroth-survivors-re uses it because Bevy brings it along.

## Loop, input, sound, films, saves

- **Loop:** `play.cpp` keeps its `while`. For an even picture it should wait for `requestAnimationFrame` instead of sleeping.
- **Mouse:** the ship follows the place of the pointer, so the game needs no captured mouse. That matters, as Safari on iOS has no pointer lock ([caniuse](https://caniuse.com/pointerlock)).
- **Keys:** the browser keeps some for itself (Ctrl+W, Escape in full screen). Assumed; needs a look at the defaults.
- **Full screen:** works on computers, only partly on iOS ([caniuse](https://caniuse.com/fullscreen)).
- **Sound:** starts only after a click, which the start page gives us anyway.
- **Films:** WMV2 with WMA sound, which browsers do not play (assumed). `movie_libav.cpp` could be linked with an FFmpeg cut down to these decoders, as the Linux package does. Its size as WebAssembly was not measured.
- **Saves and `freelancer.ini`:** in the trial they are lost on reload. They belong in the browser's private storage (OPFS or IndexedDB), with buttons to export and import a save. Safari may delete the data of a page that was not used for seven days ([MDN](https://developer.mozilla.org/en-US/docs/Web/API/Storage_API/Storage_quotas_and_eviction_criteria)), so the export is not a luxury.

## Game data

We never host game files. The player picks the folder of their own copy, and nothing leaves the computer.

**Reading on demand works.** The trial got the list of 8448 files in about 10 ms and read a file only when the engine asked for it. A flight read about 840 files with 109 MB in 0.3 to 0.4 s altogether. The mission read 1.26 GB in 1968 reads, more than the whole game: files are read again and again. That cost only 1.8 s here, but a small cache would help slower devices.

| Way in | Chrome, Edge | Firefox | Safari | iPad |
|---|---|---|---|---|
| Pick a folder (`webkitdirectory`) | run | run | run in WebKit | read: from iOS 18.4 ([caniuse](https://caniuse.com/input-file-directory)) |
| Keep a handle to the folder (`showDirectoryPicker`) | read: yes | no | no ([caniuse](https://caniuse.com/mdn-api_window_showdirectorypicker)) | no |
| Copy into private storage (OPFS) | run | run | run in WebKit | not tried |
| Drop a ZIP | assumed: possible, needs a reader that takes parts of the file | the same | the same | the same |

Without a copy the player picks the folder on every visit. Copying all 910 MB (8444 files) took 6 s in Chrome, 21 s in Firefox and 5 s in WebKit, once. The storage offered was 10 GB or more in all three. So: pick the folder, play at once, and offer "keep the game in this browser" as an option. Loading everything into memory is not needed and would be the surest way to lose an iPad.

## What it would be good for

| Idea | Benefit | Effort | Remark |
|---|---|---|---|
| Try the game without installing anything | high | medium | the trial plus start page and saves |
| Test a pull request or a report by link | high | small | every state of `master` as a page; testers need no build |
| Viewer for ships and systems | medium | small | `-ship` and `-system` exist; needs lists to choose from |
| Web target in anvil for the sister projects | high | medium | window, sound and GL serve all. re-roborumble and re-sacredgold also use `re/gl`; the others need a look at their own renderer |
| iPad in the browser | medium | large | touch controls, memory, Safari 27. The flight needs a design of its own |
| iPad as a native app | medium | large | the Metal renderer exists, but each player has to build and sign it: with a free account it expires after 7 days ([Apple](https://developer.apple.com/support/compare-memberships/)). [OpenRCT2Touch](https://github.com/chrissotraidis/OpenRCT2Touch) goes this way and has no store release either |
| Phone | low | large | the HUD is not made for that size |
| Multiplayer from the browser | low for now | very large | multiplayer itself is planned (FRL-8873), but first for the native builds. A page has no UDP, it needs a server that speaks WebSocket or WebTransport |
| Picture tests of the OpenGL renderer in a browser | medium | small | WebGL2 as one more card in the comparison |

Touch controls are the same work for browser and native app. The browser reaches more people and needs no signing, so it goes first.

## Hosting

Static files over HTTPS: the page, a script (186 KB before packing) and the program (about 1 MB with brotli). With the recommended way no special headers are needed. Only a build with threads needs COOP and COEP, which also keep other sites from embedding the page.

freelancer-webgl2 ([quellen.md](quellen.md)) works the same way: it ships no game data, the page hands it the bytes of the player's copy. It is a library that draws scenes, not the game.

## Risks

1. **iPad memory.** Apple names no limit. Reports from 2026 range from about 1.5 to 5 GB for a page, depending on the device. We are at 459 MB plus textures, not measured on a device. Try this before any work on touch controls.
2. **Safari.** Only Playwright's WebKit was tried. JSPI came with Safari 27 in September 2026, older ones need the Asyncify build or are turned away with a clear sentence.
3. **Weaker computers.** All numbers come from a very fast Mac.
4. **Upkeep.** A fourth platform in CI and in every platform question. The tests in Node keep that cheap: they need no browser.
5. **Lost saves**, see above.

## Recommendation

Build it, as **one thread, JSPI, WebGL2, files read on demand from the player's folder**, desktop browsers first. Put the general parts into anvil from the start. Decide about tablets after a measurement on a real iPad.

Size: S is one small card, M one full card, L several cards.

| Step | Where | Size | Result |
|---|---|---|---|
| 1. Missing `<cstdlib>` in both repos | both | S | useful for every compiler |
| 2. `gl`, window and clock for the web, chosen by CMake; a sample that draws in a browser | anvil | M | first picture in a browser, without game data |
| 3. Font shipped with the program for `text` | anvil | S | text on the web |
| 4. Files on demand, `tools/build-web.sh`, plain page with the folder button | re-freelancer | M | **the game runs in the browser**, as in the trial |
| 5. Tests in Node and the build in CI | re-freelancer | S | it stays working |
| 6. Saves and settings that stay, export and import | anvil (storage), re-freelancer | M | playable over several days |
| 7. Start page: check of the folder, "keep the game", settings, clear words for old browsers | re-freelancer | M | fit to be shown |
| 8. Measure on a real iPad and in Safari 27 | re-freelancer | S | decides about step 11 |
| 9. Films | re-freelancer | M | complete start |
| 10. Viewer page | re-freelancer | M | ships and systems to look at |
| 11. Touch controls | anvil (input), re-freelancer | L | tablet |

The smallest step that shows something in a browser is step 2, the smallest that shows the game is step 4. Publishing a page anywhere is a decision of its own.
