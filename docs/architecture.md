# Architecture

## Layers

```
app/      freelancer(.exe): command line, the game loop, the viewer window, -check
launcher/ re-freelancer-launcher(.exe): every setting and switch as a control
setup/    re-freelancer-setup(.exe): installs both for one user, holds no game data (docs/installer.md)
engine/   library without any dependency upwards
  core/     files, path lookup, bounds-checked byte views, vector math, BMP output
  assets/   one reader per file format (UTF, INI, mesh, model, sphere, material, texture, resource DLL)
  data/     what the game is made of, built from assets (installation, ships, texts, universe, scenery, fields)
  render/   a scene (list of draws, built from a model or a star system) and two renderers for it: software and Direct3D 9
  platform/ the window and text drawn by the system (Win32; SDL2 and Core Text on macOS, docs/macos.md)
  audio/    software mixer and the sound card (waveOut; SDL2 on macOS)
  video/    films through the Windows Media Format SDK (Windows only)
  config/   freelancer.ini next to the program, the key bindings, the table of the launcher
  ui/       flat pictures and text over a scene
  game/     the front end (films, main menu, options) and the flight: sector, flight model, autopilot, HUD
third_party/ minimp3
tests/    freelancer_test, format cases without game data and data cases with it
tools/    build and check scripts
```

Dependencies point downwards only: `render` and `data` use `assets`, `assets` uses `core`, `platform` uses the image type of `assets`; `audio`, `video` and `ui` sit beside `render` on `assets`, and `game` puts them together. Shared code of the sister projects comes from [anvil](https://github.com/maluramichael/anvil), pinned to a tag in `CMakeLists.txt`.

## Data flow

`open_install` reads `EXE/Freelancer.ini`, finds the data folder and resolves every listed file without regard to case. Format readers take the bytes of one file and return plain values. A damaged file ends in an exception; every read goes through `ByteView`, which checks the bounds.

## Drawing

`model_scene` turns a model and its materials into a `Scene`: vertices, indices, texture, colour and world matrix per draw, one view, one projection, one light. `system_scene` puts all bodies of a `Scenery` into one scene, placed in the world, with the sun at the origin as the light. A planet is built by `load_sphere` as an ordinary model, so nothing downstream knows about planets. Both renderers take the same scene, so a test compares their pictures pixel by pixel with a small tolerance. The software renderer is the fallback with GDI output and the reference that runs everywhere. `d3d9.dll` is loaded at run time.

The window stays hidden when `FREELANCER_BACKGROUND` is set. Tests drive it with window messages, on macOS with SDL events.

A draw marked `front` (the cockpit) comes after the world: both renderers clear the depth once before it and leave the fog off. So the cockpit can be grown around the eye, clear of the near plane, without anything outside cutting into it.

## Front end

`FrontEnd` has no window and no sound card: keys, clicks and elapsed time go in, a `Scene` with flat quads on top comes out, sound goes into the `Mixer`. `app/play.cpp` connects it to the window, a renderer and the sound card; tests drive it directly. Unattended runs open no sound card and neither read nor write `freelancer.ini`.

## Flight

| File | What it does |
|---|---|
| `game/flight` | one ship, one tick of 1/60 s: controls in, position and turn out |
| `game/sector` | one system as a place: things with docks and collision hulls, fields, kinds of rock |
| `game/field` | the rocks around a place: a field's cube repeated on a grid, the same every time |
| `game/space` | the player's ship in a sector: orders (goto, dock), trade lanes, jumps, collisions, events |
| `game/lane` | riding a trade lane, ring by ring; the same for the player and for other ships |
| `game/permits` | what a mission forbids: docking, lanes, maneuvers |
| `game/pilot` | the autopilot: a route across systems, given as the orders a player would give |
| `data/mission`, `game/mission` | a story mission read from its ini and run; `MissionWorld` and `MissionEvent` are its only tie to the game |
| `game/flight_view` | chase camera or cockpit view, sky, fog, sun glow |
| `game/cockpit` | the cockpit model of the ship from its ini, and the eye at the camera node inside it |
| `game/nav_map` | the map of a system, our own drawing: places seen from above and as a list; a chosen one becomes the target |
| `data/sounds`, `game/flight_sound` | which sound belongs to what; watches the voyage and plays into the mixer |
| `data/voices`, `game/comm` | the spoken lines by voice and name; says them one after another and draws the window with the speaker |
| `config/keys` | the key bindings: one table of actions with their defaults, read from `[controls]` of freelancer.ini; the settings screen and the launcher list the same table |
| `game/voyage` | keys and mouse to controls through the bindings, fixed ticks, HUD, developer tools |
| `data/combat_data` | what a ship brings into a fight: hull, shield, power, guns and their places |
| `game/battle` | the fight without a screen: ships, orders, shots, damage, events; needs no game data |
| `game/combat_pilot` | pure functions from what a pilot sees to controls and trigger: attack with lead, go to, formation |
| `game/battle_view` | the other ships and the effects of shots, hits and explosions |
| `game/skirmish` | the battle inside a running flight: the player's guns, the combat autopilot, target marks |

## Story missions

| File | What it does |
|---|---|
| `data/mission`, `game/mission*` | the mission file and its triggers, without a game (see above) |
| `game/story` | owns runner, radio and ships of a running mission; frame of a tick, events from flight and fight, restart at a save; the state of a save point (`Story::io`, `core/archive.h`, `game/state_io.h`) for a loss and for the save file |
| `game/story_world` | `MissionWorld`: spawn, place, orders, attitudes, radio, objectives, permits, the other actions |
| `game/story_base` | on bases: room scripts, offers, people, dialog windows; the keys and clicks of a mission |
| `game/story_hud` | chosen and marked ships, objective, radio, windows |
| `game/fleet`, `game/fleet_orders` | the mission's ships by name: attitudes, protection, and how they carry out order lists |

`Voyage::begin_mission` creates the `Story`; `Voyage` calls it before and after the flight's tick. "New game" begins M01a. `tests/test_story.cpp` plays it to its success with keys and the combat autopilot.

The fleet adds ships with `Skirmish::add`, orders them through `Skirmish::battle()` (`order`, `attack`, `follow`, `idle`), asks `Battle::find` for alive, place and hull; the story reads `Skirmish::take_events()` (fired, hit, destroyed). Computer ships and the player move by the same `fly()` with the same `Controls`.

## Bases

| File | What it does |
|---|---|
| `data/room`, `data/stage` | the rooms of a base and the set scene of one: models, lights, camera, markers |
| `data/people`, `game/cast` | who stands where, put together from body, head and hands, moving as the scripts say |
| `game/room_view`, `game/visit` | the picture of a room with its baked light, and the buttons to the other rooms |
| `data/market`, `game/trade` | what a base buys and sells, and the trader's list |
| `data/dealer`, `game/outfit`, `game/dealer` | equipment and ships of the game with prices and hardpoint types, the rules of buying, selling and mounting, and the two dealers' list screens; `Voyage::refit` hands the ship as fitted to flight and fight |
| `game/talk` | the people of the bar and what they tell |
| `data/save` | the player's state, read from the game's new-player file and written when one lands, takes off, trades, reaches a save point of the mission or finishes it; with the missions done, the one under way and the state of its last save point |

The autopilot calls nothing a player cannot: it selects targets and orders goto or dock. Drawing reads the space and never changes it.

## Choices

- C++17 without `std::filesystem`: whether the v141 implementation runs on Windows XP has not been checked.
- No original code, hooks or DLLs. The game folder is read, never executed or written.
