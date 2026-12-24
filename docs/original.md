# The original program

How the original does something is looked up in a private Ghidra repository, `re-freelancer-ghidra`, which holds the original programs and is not public. Its README has the commands. The engine takes facts from it (formats, rules, numbers), never code.

## What is in it

- 27 programs: `freelancer.exe` and every DLL with game code. `common.dll`, `content.dll`, `server.dll`, `remoteclient.dll`, `dalib.dll` and `flserver.exe` are from patch 1.1, the rest from the 1.0 disc (the patch does not change them).
- 51399 functions, 15352 of them with a name: 14340 from exports, class information and first findings, 1012 added from strings, calls and vtables in `common.dll`, `content.dll`, `server.dll` and `freelancer.exe`. Each of those carries its evidence as a comment.
- `freelancer.exe` is not copy protected and analyses like the DLLs.

## Findings

| What | Where | Status |
|---|---|---|
| Name CRC of meshes and materials: lower-case, sign-extending table (`name_crc` in the engine) | `dacom.dll` `0x065b60f0` `NameCrc32`, export `DACOM_CRC::GetCRC32` | read from the code |
| Game id of a nickname (voice line nodes) | `common.dll` `0x0630d1f0` `CFLIDMaker::CreateStaticID`, export `CreateID` | read from the code |
| Savegame cipher (`FLS1`), the same call encrypts and decrypts | `server.dll` `0x06d48b60` `FlsCipher` | read from the code |
| Character file: load, create, save | `server.dll` `0x06d4a5d0`, `0x06d4b790`, `0x06d4ccd0` | assumption, from callers |
| Mission scripts: one class per `Cnd_*` and `Act_*` key, created in one factory | `content.dll` `0x06ebb850` `ReadMissionTrigger` | read from the code |
| Activating a trigger: reset, check the condition once without an event, run the actions at once if it already holds; a repeating trigger is armed again after its actions | `content.dll` `0x06eb82c0` `ActivateMissionTrigger` | read from the code |
| Triggers switched on while an event is handed out wait until it has reached all others, they do not see that event | `content.dll` `0x06eb9af0` | read from the code |
| `Cnd_Timer = a[, b[, RUN_ON_BASE or RUN_IN_SPACE_ONLY]]`: with `b` a random time between both | `content.dll` `0x06ec1590` | read from the code |
| The timer also runs while the player is on a base; only `RUN_IN_SPACE_ONLY` stops it there. All 401 lines of the story missions have one value, so the engine does not read the other two | `content.dll` `0x06ec1560`, `0x06ec1590`, `0x06ec1660` | read from the code |
| Third value of `Cnd_Destroyed`: `EXPLODE` (blown up), `SILENT` (vanished), `ALL` (both), `ALL_IGNORE_LANDING` (both, only while the player is in space). Without it `ALL_IGNORE_LANDING` counts. Of the 310 story lines 131 say `EXPLODE`, 33 `ALL`, 23 `ALL_IGNORE_LANDING`, 3 `SILENT`, 120 nothing | `content.dll` `0x06ebb850`, `0x06ec0b90`, `0x06ec0cf0` | read from the code |
| `Cnd_Destroyed` with count -1 holds when a loss of its kind leaves no other ship of the label | `content.dll` `0x06ec0cf0` | read from the code |
| A ship that docks or whose lifetime ends is a `SILENT` loss | | assumption: M04 waits that way for Juni to dock, M11 for her to land |
| `Cnd_Destroyed` counts only what is destroyed after its trigger was switched on | `content.dll` `0x06ec0cc0`, `0x06ec0cf0` | read from the code |
| A ship with a cloaking device starts cloaked: the constructor of the device switches it on. `Act_Cloak = label, false` lets all ships of the label appear; a ship without a device is left as it is | `common.dll` `0x06294460`, `0x06294770`; `content.dll` `0x06ec5700` | read from the code |
| "in" and "out" mean the ship, not the cloak: appearing takes `cloakin_time`, vanishing `cloakout_time`. The share runs linearly from 0 to 1 and turns round where it is. In all devices of the game both times are equal | `common.dll` `0x062f56b0`, `0x06294660`, `0x06294770` | read from the code |
| The ship is drawn with the opacity 1 - share, and not at all at share 1; its engine flames stay whole until then | `freelancer.exe` `0x00533780`, `0x00533710`, `0x004f86c0` | read from the code, seen in footage of M06 (gunboats at Station Glorious) |
| Whether a half cloaked ship leaves depth | | assumption: it does |
| Appearing plays `cloakin_fx` at the place of the ship, and it flies on freely with the ship's velocity; vanishing plays `cloakout_fx` fixed to the ship | `freelancer.exe` `0x00532010` | read from the code |
| A half cloaked ship can be targeted, shot at and shoots, only at share 1 not; the contact list drops it at share 1 too | `common.dll` `0x06287240` `is_targetable`, `0x06299f80` `CanFire`; `freelancer.exe` `0x0051cc00` | read from the code, contacts seen in footage of M06 |
| The HUD puts a small cross of two lines on each object of its on screen list that is a ship, solar or the like, larger on one of them (which one is assumed: the one under the cursor or the target) | `freelancer.exe` `0x004f2070` | read from the code |
| The reach of the contacts and of the target mouse cursor is the range of the fitted scanner, without a scanner there is no limit; `ge_s_scanner_01` 2500 m, `_02` 5000 m | `freelancer.exe` `0x004ec450`, `DATA/EQUIPMENT/misc_equip.ini` | read from the code and the data |
| The contact list has filter buttons (important, ships, solars, loot, all), a scroll bar and per row an icon, a name and a range | `freelancer.exe` `0x004cf6a0` | read from the code |
| An effect runs at most `run_time` seconds of its `[EffectType]` and is drawn only within a distance: `pbubble = near, far` gives near + (1 - q) * (far - near), with q starting at 1, so near counts. Cloaks: 1000 m and 10 s (`EFT_EQUIP_CLOAK`), 1500 m and 15 s (`EFT_EQUIP_LARGE_CLOAK`) | `freelancer.exe` `0x004f8a20`, `0x004f86c0`, q at `0x006129c8` | read from the code; that q stays 1 is an assumption, footage of M06 shows no effect at 2.4 km. The engine does this for every effect (muzzle flashes, impacts, explosions, shots, flames and trails, solars, lane rings, gate glows; `BattleView`, `SpaceEffects`). The run time ends bursts only: shots, flames and trails run until their owner ends them |
| `snd_effect` of an `[Effect]` is the sound that goes with it; only the cloak effects `no_cloakeffect*` carry one. The cloak calls the general effect player (`FUN_00503f40`, `FUN_00503070`) | `freelancer.exe` `0x00532010`, `effects.ini` | the sound itself is assumed: it is heard at the place of the ship at full volume when that is within the distance of the effect's type, and not otherwise (`Skirmish::hear`) |
| A mission save lists the ships that have been uncloaked (`Decloaked`), so cloaked is the normal state | `content.dll` `0x06f0ff90` | read from the code |
| Shots pass through a fully cloaked ship | | assumption: M13 can only go on that way, its script waits for a battleship that allies would otherwise destroy too early |
| `reward` of `[Mission]` goes to field +0x10 of the mission | `content.dll` `0x06f172f0`, key at `0x06f18899` | read from the code |
| `Act_ChangeState` only notes the new state. The next update sees the change once and calls the success or the failure handler | `content.dll` `0x06ec5640`, `0x06eb9730`, `0x06eb9aa0` | read from the code |
| A save by `Act_Save` writes only the trigger the act names, which alone is armed on loading. The armed triggers and their state (timers included) go only into the other saves, so no countdown is left after loading at a save point | `content.dll` `0x06ec4820`, `0x06ebabb0` | read from the code |
| Success pays `reward` divided by the size of the player's group, failure pays nothing | `content.dll` `0x06eb9760`, `0x06f0fda0`, failure `0x06f0fea0`; `server.dll` `0x06d563a0` `pub::Player::RewardGroup` | read from the code |
| Rank of the story: `SetStoryState` adds one at the states 3, 5, 7, 9, 10, 12, 13, 15, 16, 18, 19, 22, 24, 25, 27, 28, 31 and 42. While a mission runs that gives M01a 0, M01b 1, M02 3, M03 5, M04 7, M05 9, M06 11, M07 12, M08 14, M09 16, M10 to M13 17, afterwards 18 | `content.dll` `0x06f47a30` | read from the code |
| The next mission is offered when the player's worth has reached a target: worth at the end of the last mission, its pay included, plus the value of the story state. The controller checks every 5 s and when a mission ends, and only while the player has no mission. After the story the rank follows the worth alone (next row) | `content.dll` `0x06ea6280`, `0x06ea6c70`, `0x06ea5f90`, `0x06f48070`, `0x06f49440`, table `0x06f49c50` | read from the code |
| In free play after the story (state 42) the rank is that of the last step of `DATA/MISSIONS/PTough.ini` (`[PlayerToughnessScale] ptough_graph_pt` = worth, rank) the worth has reached, and it only rises: 125,225 is rank 16, 149,154 rank 18, 177,493 rank 19, the last step 2,409,599 rank 38. The money still missing for the next rank is told to the game (`SetMoneyNeededToNextRank`); only multiplayer extends the table. The engine reads the table from the game data and does not show the missing money | `content.dll` `0x06f49440`, `0x06f49c50` | read from the code |
| Worth to gain before each mission: M02 3,500, M03 5,200, M04 7,000, M05 10,000, M06 16,000, M07 none, M08 36,000, M09 30,000, M10 to M13 none. Guide G gives the same amounts except 50,000 for M09 | `content.dll` `0x06ea5e10`, table `0x06fced28` | read from the code |
| Worth of a player: the money, 0.8 of the price of the ship's hull, 0.3 of the price of each piece of equipment (mounted or not) and the full price of goods with a flag at `+0x70` | `server.dll` `0x06d552d0` `pub::Player::GetAssetValue`, factors at `0x06d6ae78`, `0x06d6ae7c` | read from the code; that the flag is `combinable` of the goods (wares, ammunition, kits) is an assumption |
| Pilot blocks (gun, missile, evade, buzz, strafe, trail, formation): keys and their fields | `content.dll` `0x06f3a2d0` to `0x06f3bbd0` | read from the code |
| Engine effects: the shown throttle follows the real one (0 with the engine off, 1 in cruise) by at most `MAX_DELTA_FX_THROTTLE` (0.25) per second. The second parameter of flame and trail is that times `MAX_ENGINE_FX_THROTTLE` (0.9); in cruise 0.1 times the share of the charge comes on top | `freelancer.exe` `0x00528020` | read from the code |
| Every nozzle `HpEngine01` to `num_exhaust_nozzles` gets a `flame_effect` and a trail: `trail_effect_player` for the player, `trail_effect` for all others | `freelancer.exe` `0x00528980` | read from the code |
| A trade lane ring counts the ships that use it, is lit while there are any, and shows `tl_ring_active` at `HpRightLane` and `HpLeftLane` | `freelancer.exe` `0x00516910`; places `0x00516d10` | read from the code; that only the mouth in use shines is our reading of gameplay video |
| A lane ring turns its parts `TLR_Right` and `TLR_Left` at up to `spin_max` degrees per second while nobody uses it and brakes by `spin_accel` while somebody does. No model in the data has parts of these names, so nothing turns | `freelancer.exe` `0x00516ea0`, `0x00516af0`, `0x00516cd0` | read from the code; the missing names checked in all files under DATA |
| `jumpeffect.ini`: `[JumpGateEffect]` holds up to five glows with hardpoint and create time; `[JumpShipEffect]` knows `jump_out_effect`, `jump_in_effect`, `jump_done_effect_player` and `jump_done_effect_nonplayer`, of which the data sets the first two | `freelancer.exe` `0x005020a0`, `0x00504210`, `0x00504640` | read from the code; when the glows start was not read |
| Defaults of the cruise engine: 300 m/s, 5 s to get there | `common.dll`, `CRUISING_SPEED`, `CRUISE_ACCEL_TIME` | read from the code |
| The axis of a turning or sliding joint of a `.cmp` lies in the space of the parent, the turn comes before the rest rotation of the part | | measured: of 77 parts that turn all the way round, 65 are flat along the axis of the parent and turn around their own middle only that way |
| Each docking point has a flag for its door: set, the motion of `docking_sphere` runs forward once, taken back it runs backwards, from where it is | `common.dll` `0x062aab50`, `0x062ab130`, `0x062aadc0` | read from the code; when the server sets the flag was not looked up |
| The arms of a jump gate start to open for a docking player about 900 m away and are open at about 450 m | | measured in a video of the original (see `quellen.md`); that stations open as far away is an assumption |
| A jump gate opens with `open_anim` and closes 5 seconds after it was let go | `common.dll` `0x062b7ab0` | read from the code |
| `use_animation` of an `[InternalFX]` starts at once and runs for ever | `common.dll` `0x0629fcc0`, `0x062b7d90` | read from the code |
| The bay of a ship counts who opened it; it opens when cargo is thrown out and closes after the motion and `JETTISON_CLEARANCE_TIME` | `common.dll` `0x062b2aa0`, `0x062b2c10`; `freelancer.exe` `0x005467e0`, `0x00545050`; `server.dll` `0x06d020d0` | read from the code |
| Thrown out cargo waits in a queue. A crate leaves only when the bay is fully open and `JETTISON_CLEARANCE_TIME` (4 s) since the last one is over; with the queue empty the bay closes 4 s after the last crate. A ship without `bay_door_anim` counts as open at once | `server.dll` `0x06d01550`; `common.dll` `0x0639e574` | read from the code |
| The crate starts at `HP_bay_surface` and flies towards `HP_bay_external`, without them from the middle of the ship downwards, with the velocity of the ship plus `JETTISONED_CARGO_VELOCITY` (10 m/s) times a random 0.75 to 1.25 | `server.dll` `0x06d01860`; `common.dll` `0x063ed194` | read from the code |
| While the bay is open the shield of the ship (`CEShield`, equipment class 0x100) is switched off; it is switched on again when the bay begins to close. Only ships with a `bay_door_anim` do that | `common.dll` `0x062b2aa0`, `0x062b2c10` | read from the code; that the shield keeps its strength meanwhile is an assumption |
| A crate thrown out plays `cargo_jettison` at `HP_bay_surface` | `freelancer.exe` `0x00543f50`; `common.dll`, `SND_CARGO_JETTISONED` | read from the code |
| A gun turns around the y axis of its hardpoint and lifts its barrel with its own joint, towards the point its ship aims at | `common.dll` `0x06297120` | read from the code |
| Offers of a job board are made on landing: a random number between both values of `num_offers`, at most `max(20, 2 * number)` tries, faction by weight | `content.dll` `0x06f047e0`, `0x06f042d0`, `0x06f04450` | read from the code |
| An NPC of a mission gets a reputation record with the `affiliation` of its `[NPC]` section, not one of its loadout | `content.dll` `0x06f31470`, `0x06f31910` | assumed from the calls (`Reputation::Alloc`, `SetAffiliation`) |
| A faction offers jobs only if the player's standing with it is above -0.2 | `content.dll` `0x06f35140` | read from the code |
| Difficulty of an offer: the value of `RankDiff.ini` for the state of the story, divided and multiplied by 1.3689 cubed, cut to the band of the base; a cosine makes the easier part likelier | `content.dll` `0x06f4ad60` | read from the code |
| One mission at a time, refused with text 1840 | `content.dll` `0x06eb4ba0`, `0x06f487d0` | read from the code |
| The leaf of the vignette tree is chosen by weight, then one of the ways to it, then one wording per node | `content.dll` `0x06f9cb00`, `0x06f9d2b0`, `0x06f9e1f0`, `0x06f9e9b0` | read from the code |
| A wave: for every rank the formation size whose cost is nearest to the difficulty, then one rank by a weight for the size | `content.dll` `0x06f98780` | read from the code |
| Share of the difficulty per wave, for ships and for solars | `content.dll` `0x06f9b790`, `0x06f9a700` | read from the code |
| Which hostile faction and which zone an offer takes | | not read: our engine takes an enemy of the client that flies in the system and any fitting zone |
| `LODranges` of a ship, solar or piece of equipment replaces the switch distances of the model, level by level; `[lod]` sections after a gun name single parts | `freelancer.exe` `0x00402310`, `0x004023f0`, `0x00401ed0` | read from the code |
| A level is drawn up to its distance, in view depth times the tangent of half the horizontal field of view; past the last one the part is not drawn | `rendcomp.dll` `0x06c32a80`, `0x06c32040`; `freelancer.exe` `0x00401ed0` (factor tan 35 degrees) | read from the code |
| The depth is taken at the middle of the part's surface; a zoom keeps the finer levels longer, a wider picture changes nothing | | assumption |
| One press of the repair key fills the hull: the client asks for the whole stack, the server uses `missing hull / hull of one kit`, one more if the rest is above 0.05 of a kit, at most what is there | `freelancer.exe` `0x004dc775`; `server.dll` `0x06ce7210`, `0x06ce7350` | read from the code |
| The battery key does the same for the shield, and a fallen shield is back at once (its rebuild time is cleared) | `freelancer.exe` `0x004dc7e4`; `server.dll` `0x06ce7630`; `common.dll` `0x0629caa0` | read from the code |
| Who attacks the player: a pilot chooses its target anew every second (`0x063a0348`), among the enemies of the first kind on its list that has any in reach; the player counts as fighter and freighter | `common.dll` `0x062d2b10`, `0x062ed780`, `0x062ee600` | read from the code |
| `Act_PlayerEnemyClamp = a, b`: with fewer than `a` pilots after the player the choice falls on the player, with more than `b` on somebody else if there is anybody; both are 2 until a mission sets them. Nobody holds fire because of it | `common.dll` `0x062ee5e0`, `0x062ee600`, values at `0x063ec754`, `0x063ec758` | read from the code |
| Before that choice the pilot narrows its candidates further: by distance, by its current behaviour and by the list rank of the target it has | `common.dll` `0x062ed780` | read from the code in part, the conditions are not worked out |
| Scene scripts: every event kind is a class, created in one factory; most have a start, a run per frame and a stop | `thorn.dll` `0x06f25340` | read from the code |
| `START_SPATIAL_PROP_ANIM` goes each frame the share `(c - before) / (1 - before)` of what is left towards where the target is now, so it also meets a target that moves | `thorn.dll` `0x06f46430`, start `0x06f46910`, run `0x06f46a40` | read from the code |
| Curves over an event: elapsed time over the duration, or over `pcurve_period` ms again and again; between two points a cubic with a slope at each end, a point without a slope out holds its value | `thorn.dll` `0x06f2f810`, `0x06f30520`, `0x06f30480` | read from the code |
| `ATTACH_ENTITY` and its flags | `thorn.dll` `0x06f47660`, start `0x06f478f0`, run `0x06f47c30` | read from the code |
| `START_MOTION` | `thorn.dll` `0x06f439b0`, start `0x06f43cd0`; `freelancer.exe` start `0x00452240`, stop `0x004523a0` | read from the code |
| `Act_CallThorn = script[, object]` or `script, x, y, z`: the server sends the script to the client with the object (the player if none is named) or the place; `Act_StaticCam = x, y, z, qw, qx, qy, qz[, a, b]` sets a standing camera, `Act_RevertCam` gives the flight view back | `content.dll` `0x06ec52e0`, `0x06ec54b0`, `0x06ece750`, `0x06ece9b0`, `0x06eceae0` | read from the code; what `a` and `b` are is not read |
| While a mission camera is on, the player ship is invincible; reverting ends that | `content.dll` `0x06ec54b0`, `0x06eceae0`, `0x06eb8d10` | read from the code |
| In space the client puts the object in place of the script entity whose `userprops` have `main_object`, and its own camera in place of the monitor; a script without one is in the coordinates of the system | `freelancer.exe` `0x0051e4c0` | read from the code; that the models of these scripts are not drawn, and that Enter and Escape may end such a camera, are assumptions |
| A room script names one scene per occasion: `action`, `walkup`, `greet`, `offer`, `decision`, `accept`, `decline` or `reject`; all of them go to the character the script is about | `content.dll` `0x06ed44a0`, `0x06ea9640` | read from the code; that a script without `autoplay` waits for a talk, and that the mission window opens after `offer` and stays over `decision` until the answer's scene, are assumptions from the data and one recording of the first offer |
| The name string of a guest of a bar holds two lines (who they work for, who they are). The original shows no name until the cursor is over a guest, then one tag at that guest: an icon and the two lines | `missions/mbases.ini`, resource DLLs | string read from the data; the tag seen in one player recording (youtube.com/watch?v=IIVDboFPJDY at 0:27), not looked up in the code |
| One room script is named by the code, not by a mission file: M01b adds `missions\\m01a\\M001a_s006x_Li01_02_nrml.ini` (King on the landing pad) once, when the player is first on `Li01_02_base`. It also names `missions\\m01a\\rtc_success.ini` when a save of M01b is loaded, a file the game does not ship | `content.dll` `0x06ea21c0`, `0x06ea2410` | read from the code; that event 1 of the mission is the player being on a base is an assumption |
| `START_PATH_ANIMATION` | `thorn.dll` `0x06f48050`, start `0x06f48320` | read from the code; the curve between the points of a path is an assumption (uniform Catmull-Rom) |
| `START_SOUND` starts its sound at `start_time` ms and stops it when its duration is over; `LOOP` (8) repeats the file until then. A sound entity marked `REFERENCE` (1) is not played | `thorn.dll` `0x06f44910`, start `0x06f44a20`, stop `0x06f44ad0`; `freelancer.exe` start `0x004574d0`, stop `0x004575e0`, `0x0044f270` | read from the code; that `REFERENCE` also silences sounds with a place is an assumption |
| `START_AUDIO_PROP_ANIM` goes from the level at its start to the new one by its curve, for each value it names; the end value stays | `thorn.dll` `0x06f471a0`, start `0x06f47320`, run `0x06f473a0` | read from the code |
| The attenuation of a scene and that of the sound itself add up in decibels; `pan` times 100 goes to DirectSound, so it is the decibels taken off the other side | `freelancer.exe` `0x00457630`, `0x00429450`, `0x0042a620` | read from the code |
| A sound marked `SPATIAL` (2) is heard from its place: full up to `dmin`, then `dmin / distance`, no quieter beyond `dmax` | | the law of DirectSound3D; how much the far ear loses is an assumption |
| `BackgroundMusic` and `BackgroundAmbient` are the sounds of the room that are playing already; a scene sets their level and never stops them. One that does not name the ambience fades it out | `freelancer.exe` `0x00456ff0`, `0x00428ba0`, `0x00428bc0`, `0x00455290` | read from the code; the first scene in the bar of Manhattan against a recording of the original: effects at the same time within 0.01 s, music, steps and effects in the same proportion within about 0.5 dB |
| `START_IK` (a head or hand reaches for something), not built yet | `freelancer.exe` `0x00452460` | found, not read to the end |

### Turrets of a station

A solar with a loadout runs the same pilot code as a ship, once per frame (`common.dll` `0x062d2b10`). It does not fly, so only its automatic turrets act.

| What | Where | Status |
|---|---|---|
| Every turret chooses for itself, once a second at a random moment: the nearest object of a kind on the pilot's attack list with an attitude of -0.6 or less, within 1.2 times the firing range, that it can turn to | `common.dll` `0x062e9c50`, kinds `0x062ee530` with the table `0x063a0848`, values `0x063a07a4`, `0x063a0790`, `0x0639fa60` | read from the code |
| A solar without a pilot attacks everything up to 5000 m: the default list has the one entry "anything". Its bursts are then 1 s without a pause, its cone is 0 | `common.dll` `0x062da980`, `0x062daa30` | read from the code |
| It fires when the target is in firing range, nothing else is in the way and the barrel is within 0.0523 rad of the aim | `common.dll` `0x062ea050`, `0x062ea770`, `0x062ea450` | read from the code |
| Firing range: the longest range of its guns times `gun_range_threshold`, give or take the variance | `common.dll` `0x062eb6c0`, `0x062eb5a0` | read from the code |
| Bursts: `auto_turret_burst_interval_time` on, `auto_turret_no_burst_interval_time` off, a shot every `auto_turret_interval_time` times 0.75 to 1.25, every gun at its own phase | `common.dll` `0x062e9500`, `0x062ea220` | read from the code |
| A shot misses the aim by the cone times a random number to the power of `gun_fire_accuracy_power` (at the player) or `_power_npc`. The lead is exact | `common.dll` `0x062ea960`, lead `0x062c0050`, `0x06298b10` | read from the code; which power is for whom is taken from the names |
| A solar of a mission gets the pilot its `[MsnSolar]` names, or none | `content.dll` `0x06f169a0` | read from the code |
| A station of a job gets one of `pilot_rm_solar_easiest`, `_easy`, `_hard`, `_hardest`: `pilot_choices` times the share of the difficulty in its band | `content.dll` `0x06f9af40`, table `0x06fbcbf8` | read from the code |

The formats behind these are described in [formate.md](formate.md).

### End credits

After the last mission the closing scenes are followed by the credits, then by free play.

- **Text:** `freelancer.exe` 0x004a9790 (the options window) puts the infocards 0x6003F to 0x60048, cards 63 to 72 of the seventh resource library (`MiscTextInfo2.dll`), into its text window `CreditsMessageText`. Argument 0 of that function opens the window with the credits showing. No other place in the programs names these numbers, so the credits at the end are taken to be this window (assumption).
- **Markup:** each card is RDL. `<TRA data mask>` sets bold (bit 0) and, on the title only, bit 3 (assumed: its own font); `<JUST loc>` is `center` or `left`; `<PARA/>` ends a line.
- **Look, measured on a recording at 480x360:** left edge at 29 pixels, 18 pixels from line to line, scrolling up at 16.5 pixels a second, over a still picture of space.
- **Music:** `audio/music/music_omicron_space.wav`, from the start of the credits (matched against the recording).
- Not identified: the picture behind the text.

Our own: `engine/game/credits.cpp`, the lines in `card_lines` (`engine/data/texts.cpp`).
