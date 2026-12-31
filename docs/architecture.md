# Architecture

All documents: [index](README.md).

## Layers

```
app/      freelancer(.exe): command line, the game loop, the viewer window, -check
launcher/ re-freelancer-launcher(.exe): the launcher of anvil with a control per setting, key and switch; own art in art/
setup/    re-freelancer-setup(.exe): installs both for one user, holds no game data (docs/installer.md)
engine/   library without any dependency upwards
  core/     path lookup as the original writes paths (the other file access is re/file.h of anvil), bounds-checked byte views, vector math, BMP output
  assets/   one reader per file format (UTF, INI, mesh, model, sphere, material, texture, resource DLL)
  data/     what the game is made of, built from assets (installation, ships, texts, universe, scenery, fields)
  render/   a scene (list of draws, built from a model or a star system) and the renderers for it: software, Direct3D 9 (Windows), Metal (macOS) and OpenGL 3.3 (Linux)
  platform/ the window and text drawn by the system (Win32; SDL2 and Core Text on macOS, docs/macos.md)
  audio/    software mixer and the sound card (waveOut; SDL2 on macOS)
  video/    films through the Windows Media Format SDK (macOS: the FFmpeg libraries of the system)
  config/   freelancer.ini next to the program, the key bindings
  ui/       flat pictures and text over a scene
  game/     the front end (films, main menu, options) and the flight: sector, flight model, autopilot, HUD
pilot/    the story pilot: flies the missions in the tests and in `freelancer -story`
tests/    freelancer_test, format cases without game data and data cases with it
tools/    build and check scripts
```

Dependencies point downwards only: `render` and `data` use `assets`, `assets` uses `core`, `platform` uses the image type of `assets`; `audio`, `video` and `ui` sit beside `render` on `assets`, and `game` puts them together. Shared code of the sister projects comes from [anvil](https://github.com/maluramichael/anvil), pinned to a tag in `CMakeLists.txt`.

## Data flow

`open_install` reads `EXE/Freelancer.ini`, finds the data folder and resolves every listed file without regard to case. Format readers take the bytes of one file and return plain values. A damaged file ends in an exception; every read goes through `ByteView`, which checks the bounds.

## Drawing

`model_scene` turns a model and its materials into a `Scene`: vertices, indices, texture, colour, lighting and world matrix per draw, one view, one projection. A `SceneLighting` is a coloured ambient light with up to four coloured lights, each from a direction or from a point; the scene holds a list of them and every draw names one. `world_light` makes one for an object of a star system from `[Ambient]` and `[LightSource]` of the system file and the nebula around it, as the original does ([original.md](original.md)). Rooms and scenes light their corners themselves (`prelit`). `system_scene` puts all bodies of a `Scenery` into one scene, placed in the world and lit by the system. A planet is built by `load_sphere` as an ordinary model, so nothing downstream knows about planets. All renderers take the same scene, so a test compares their pictures pixel by pixel ("Two renderers" below). The software renderer is the fallback with GDI output and the reference that runs everywhere. `d3d9.dll` is loaded at run time.

The window stays hidden when `FREELANCER_BACKGROUND` is set. Tests drive it with window messages, on macOS with SDL events.

A draw marked `front` (the cockpit) comes after the world: every renderer clears the depth once before it and leave the fog off. So the cockpit can be grown around the eye, clear of the near plane, without anything outside cutting into it.

## Two renderers

The software renderer does what the card does, so that the pictures are as close as a test can ask for:

- projection * view * world in double (`clip_matrix`): in float the world's distances cancel badly, small far geometry lands a pixel beside the card's, and where depends on the compiler
- corners on a grid of 1/256 pixel, edge functions exact in double, top-left rule
- one rounding to 8 bit at the end of a pixel; a backdrop is rounded before it is blended
- bilinear weights in steps of 1/256
- ambient light in 8 bit, as `D3DRS_AMBIENT` takes it
- the material's own light (`Draw::glow`) is added to the light of a corner, which ends at white there; a texture that glows (`Draw::glow_texture`) is added after the first texture
- texture times colour, what glows, then fog; vertex colours are cut together with the triangle at the near plane
- on the Direct3D side: the material colour of an unlit draw comes in through a second texture stage, because the card ignores the material without light

`tests/test_display.cpp` asks for exact equality (no pixel off) for flat triangles and textures shown one texel to one pixel. Scenes from the game data may differ: by one level in up to 15 % of the pixels (measured: 0.7 to 10.7 %, most in flight where sky layers are blended over each other), by more than one level in up to 0.3 % (measured up to 0.24 %), by more than 12 levels in up to 0.01 % (measured up to 0.006 %, along the thin edges of small far geometry).

The highest numbers are from the flight on a GeForce GTX 1080 Ti (driver 456.71): 14.3 % off, 0.24 % by more than one level. Most of those are two added sky layers that are one level off each, the rest is on solid objects. On that card the pictures come closest when the software renderer rounds 0.04 of a level below the half (flight 6.6 % and 0.07 %, all other scenes better too). That is not done: an earlier state of the code that had passed at about 0.07 % gives 0.24 % on this card too, so the rounding seems to differ between cards or drivers (assumption).

The Metal renderer computes a pixel in its own shader with the steps above and so comes much closer ([macos.md](macos.md)). So does the OpenGL renderer, except that the card does the blending ([linux.md](linux.md)).

The software renderer computes the corners of a frame once and fills the picture in bands of 16 rows. Draws and bands are shared by up to eight threads; a pixel depends only on what was drawn at its own place before, so the number of threads does not change the picture. `[display] half_resolution` (off by default) draws the scene with half as many pixels each way, the overlay keeps every pixel. A flight at 1280x720 takes about 31 ms a frame on a PC with twelve logical processors, 150 ms on one thread and 14 ms in half resolution (`data_software_renderer_flight_time`).

Exact equality in those scenes is not reachable with the fixed function pipeline, a perspective correct picture and bilinear filtering: the card interpolates, filters and converts to 8 bit with its own arithmetic (inferred from what is left after the steps above). The five points of the playbook for exact equality, measured here:

| Point | Here |
|---|---|
| Snap corners to 1/16 pixel in both | Not used. Direct3D 9 transforms the corners itself and snaps to 1/256, so the software renderer does the same (1/16 on its side only was far worse). Snapping in both would move transform and light to the CPU. |
| Nudge u and v by 3/1024 texel | Not used, made it worse: with bilinear filtering no texel is chosen at a border. |
| Compare without the depth test first | Done per step: depth is not a source of differences. |
| Reversed depth in D24, quantised in software | Not used: quantising to 24 bit changed the counts by a few pixels at most. |
| No corners at z = 1.0 | Nothing to do: both renderers test "less" against a cleared 1.0. |

## Front end

`FrontEnd` has no window and no sound card: keys, clicks and elapsed time go in, a `Scene` with flat quads on top comes out, sound goes into the `Mixer`. `app/play.cpp` connects it to the window, a renderer and the sound card; tests drive it directly. Unattended runs open no sound card and neither read nor write `freelancer.ini`.

The performance display of anvil (Ctrl+F11, off by default) is one more flat quad that `app/display.cpp` puts over the scene on its way to the window (`render/performance_overlay`). Captured pictures, `-shot`, the story pilot and unattended runs never have it.

## Flight

| File | What it does |
|---|---|
| `game/flight` | one ship, one tick of 1/60 s: controls in, position and turn out |
| `game/sector` | one system as a place: things with docks and collision hulls, fields, kinds of rock |
| `game/field` | the rocks around a place: a field's cube repeated on a grid, the same every time |
| `game/space` | the player's ship in a sector: orders (goto, dock), trade lanes, jumps, collisions, events |
| `game/space_dock` | part of `Space`: the last leg into a dock, level into a battleship, on through a docking ring into the black |
| `game/way_round` | a way past the collision hulls of a sector, for an order to dock that has the ship standing against something and for `game/formation_way` |
| `game/formation_way` | where the player's ship flies to first when something solid lies between it and its place in a formation |
| `game/lane` | riding a trade lane, ring by ring; the same for the player and for other ships |
| `game/permits` | what a mission forbids: docking, lanes, maneuvers |
| `game/pilot` | the autopilot: a route across systems, given as the orders a player would give |
| `data/npc_ships` | every ship computer pilots fly (`npcships.ini`): arch, loadout, pilot, ranks and classes |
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
| `data/fuses` | the fuses of `DATA/FX`: which effects play and which parts break off when a ship or station blows up; `game/battle_view` plays them |
| `data/ship_effects` | which effects the engine, thruster and contrails of a ship name and where they sit, those a solar's loadout keeps running, and those of the trade lanes |
| `data/jump` | the glows of a jump gate, the times and the tunnel of a jump |
| `game/jump_tunnel` | the tube between two systems |
| `game/space_effects` | engine flames and trails, thrusters, contrails, lit rings, the lane tunnel, what stations and jump holes keep around them, the rings of a gate and the effect in the jump tunnel. A tick notes only how hard an engine works; the particles run when a picture is drawn, at most two seconds at once |
| `game/effect_library` | the effects by name, loaded once and shared by `battle_view` and `space_effects` |
| `game/gun_view` | the guns on the hulls: seat, aim and the motion of a shot |
| `game/attachment` | the equipment on the outside of the player's ship as models on their hardpoints, for rooms, films, flight and jump tunnel; in flight `game/gun_view` draws the guns |
| `game/moving` | dock doors, jump gates and the turning parts of stations, only for the picture |
| `game/cargo_bay` | throwing cargo out: the door of the bay, one crate after another, the sounds; `data/ships` finds the place of the bay in the model |
| `game/hold_list` | the hold in flight as a list with buttons to throw things out; `Voyage` (`voyage_cargo.cpp`) joins it, the bay and the loot |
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
| `data/scene_script`, `game/scene_run` | a scene script as a list of events, and playing it: where everything is, which motions run, what the camera sees, tick by tick; knows no pictures |
| `game/scene_sound` | puts what `scene_run` says is heard into the mixer: voices, effects, music; how loud the sounds of the room are to be |
| `game/space_sound` | plays the music of space: which track (danger, battle, zone, mission) and when it may change; `audio/cross_fade` moves from one to the next |
| `game/room_sound` | plays the music and the ambience of the room one stands in, across rooms and scenes |
| `game/puppet`, `game/scene_view` | one person of body, head and hands in a pose; the people and things of a running scene in the pictures of the room |
| `game/room_view`, `game/visit` | the picture of a room with its baked light, and the buttons to the other rooms |
| `game/scene_path` | the place at a share of a path's length |
| `game/room_entrance` | the scene a room plays as the player comes in, lands or launches, and what it leaves there |
| `data/market`, `game/trade` | what a base buys and sells, and the trader's list |
| `data/dealer`, `game/outfit`, `game/dealer` | equipment and ships of the game with prices and hardpoint types, the rules of buying, selling and mounting, and the two dealers' list screens; `Voyage::refit` hands the ship as fitted to flight and fight |
| `game/talk` | the guests of a bar: the tag under the cursor and what they tell |
| `data/jobs` | the tables of the random missions: offers per base, pay, difficulty, the tree of choices with its texts, solars, loot, places |
| `game/job_offer` | makes the offers of a base from a seed, with their texts filled in |
| `game/job_board` | the board in the bar, opened from its tab: list, words, accept and abort |
| `game/job` | the job in flight: waypoint, fights, reinforcements, cargo, success and failure; `Voyage` (`voyage_jobs.cpp`) pays and moves the standing. Never beside a mission of the story |
| `game/population_choice` | which zones bring ships, who comes, in which formation and on which path: pure functions of the zones, the factions and a dice ([original-population.md](original-population.md)) |
| `game/population` | the ships outside the missions: a `Fleet` that gets a wing now and then, its orders, and the clock that takes it away again. `Voyage` (`voyage_population.cpp`) keeps it out of missions and jobs; off until `FrontEnd::allow_traffic` |
| `data/save` | the player's state, read from the game's new-player file and written when one lands, takes off, trades, reaches a save point of the mission or finishes it; with the missions done, the one under way and the state of its last save point |

The autopilot calls nothing a player cannot: it selects targets and orders goto or dock. Drawing reads the space and never changes it.

### Cut scenes in a room

A mission scene that plays by itself runs as a film (`Story::film`): the story steps only the `SceneView`, the room is drawn through the camera of the scene (`RoomView::scene`), with bars above and below to keep the 1.85:1 of the script, and the people of the room whose marker the scene names stay away. The end and a skip (any key, click or cancel after half a second, our choice, so that a held key does not end it) go through the same `finish_scene`, so the mission cannot tell them apart. Films are off unless `Voyage::show_films(true)` is called, which `FrontEnd` does: tests that fly the story pass them over as before. A film is not in the saved state, read back it begins again.

`SceneRun` also keeps which sounds are heard and how loud each one is, by the clock of the scene; `SceneSound` only copies that into the mixer once a tick. So a sound that is missing or does not play never holds a scene up, and skipping stops all voices at once by destroying the `SceneSound`. The music and the ambience of the room are not the scene's: `RoomSound`, held by `Voyage`, begins them on entering a room, lets them go on into the next room with the same sound and ends them on leaving. A playing scene only hands it a level for each (`SceneSound::room_levels`); one it does not name is turned down and comes back after the scene.

The light of a film is the set's plus the scene's own lights, as `SceneRun::lighting()` has them now: the script switches and animates both. `RoomView` keeps one `LitDraw` per draw of the set, which bakes what reaches it (`LitBy`: the ambient, the lights of its `lt_grp`) and the material's own light into the vertices and does the work again only when that light changed; the props of a scene are lit the same way, the people per vertex in `Puppet::draw`.

Looks and reaches (`START_IK`) are held by `SceneRun` as joint chains with a target in the world; `SceneView` hands them to the `Puppet`, which turns the joints after the motions, from the hips outwards (`fl::aim` in `assets/motion`). Particle effects of a scene (`PSYS` entities, fades among them) run with the particle code of space, started and fed by the scene's events. The people of a room who play no scene blend from motion to motion (`Cast::running`).

A room also plays the effects of its own ambient scripts (smoke, flares and hover rings on a pad, steam on a deck): `RoomView` runs each as a `SceneView` that holds the effects only (`SceneRole::room_effects`), with one `EffectLibrary` for all rooms of a visit. `Voyage` steps them once a tick and adds their particles after everything else of the picture, also under a film. A script that is over starts again while its particles live on.

Not there yet: fog changes; in a room without a scene, the moving lights and sky layers of its ambient scripts.

## Choices

- C++17 without `std::filesystem`: whether the v141 implementation runs on Windows XP has not been checked.
- No original code, hooks or DLLs. The game folder is read, never executed or written.
