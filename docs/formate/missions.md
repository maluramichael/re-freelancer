# Missions

One BINI file `DATA/MISSIONS/<Name>/<Name>.ini` per story mission, 14 of them (M01a, M01b, M02 to M13). Numbers stand in them as numbers, not as text. Reader: `engine/data/mission.cpp`, runner: `engine/game/mission.cpp` and `mission_actions.cpp`, interface to the game: `engine/game/mission_world.h`.

"Proven" means here: all 14 files are read, and M01a and M01b run to success with a stand-in for game and player (`tests/test_mission_data.cpp`; 167 of 254 and 119 of 183 triggers fire on the way). That proves the layout and the chaining. What an argument means is inferred from names and values and **not** measured on the original.

| Section | Contents |
|---|---|
| `[Mission]` | title and offer (text numbers), reward, `npc_ship_file` |
| `[Trigger]` | `nickname`, `InitState = ACTIVE` (waits from the start), `repeatable`, `Cnd_*` conditions, `Act_*` actions |
| `[MsnShip]` | ship: `NPC`, `label` (several times), `position`, `orientation`, `rel_pos = distance min, object, distance max`, `arrival_obj`, `jumper`, `random_name`, `init_objectives` (order list) |
| `[NPC]` | pilot: `affiliation`, `npc_ship_arch`, voice, name, costume. Ship and equipment of the `npc_ship_arch` stand in `npc_ship_file` or `MISSIONS/npcships.ini` (`ship_archetype`, `loadout`) |
| `[MsnFormation]` | shape, place, `ship` per member (the first one leads), `label` |
| `[MsnSolar]` | station, wreck, crate: `archetype`, `loadout`, `faction`, place |
| `[ObjList]` | order list of a ship, one after the other |
| `[Dialog]` | `line = speaker, listener, voice line[, pause]`, one after another |
| `[NNObjective]` | mission objective: `type = ids, text number` or `navmarker\|rep_inst, system, text number, text number, x, y, z[, object]` |
| `[MsnLoot]` | loot |
| `[MsnRandEnc]` | random encounters of the mission; only kept, not evaluated yet |

### Flow

A trigger is off, waiting or has fired. `Act_ActTrig` makes it wait, `Act_DeactTrig` takes it back. If all conditions are met, the actions run one after the other; with `repeatable` it waits again afterwards. Events (kill, hit, end of a voice line, landing) count only while the trigger waits. `Act_ChangeState = SUCCEED` or `FAIL, text number` ends the mission. Assumption: a trigger fires at most once per step.

A name in conditions and actions is a ship, a station, a `label`, a formation, `Player` or an object of the system. Upper and lower case do not count.

### Conditions

| `Cnd_` | Arguments (meaning mostly guessed) |
|---|---|
| `True` | none |
| `Timer` | seconds since the waiting began, on a base too |
| `WatchTrigger` | trigger, `ON`/`ACTIVE` (waits), `OFF` (does not wait), `COMPLETE` (has fired) |
| `Destroyed` | target, count (-1 or none: this loss leaves none), kind, culprit. Kind: `EXPLODE`, `SILENT` (docked, lifetime over, taken away), `ALL` or `ALL_IGNORE_LANDING` (both, but only while the player is in space; holds without a value too) |
| `DistShip` | `inside`/`outside`, a, b, distance[, seconds in a row, `TICK_AWAY`] |
| `DistVec` | `inside`/`outside`, name, x, y, z, distance[, seconds, `TICK_AWAY`] |
| `DistVecLbl` | `inside`, `any`, label, x, y, z, distance |
| `HealthDec` | ship, share the hull has fallen to |
| `ProjHit`, `ProjHitShipToLbl` | target, hits[, shooter] |
| `CommComplete` | voice line |
| `SpaceEnter`, `SpaceExit`, `BaseEnter`, `BaseExit`, `LaunchComplete` | launch, landing; base or ship |
| `LocEnter`, `CharSelect` | room and base; figure, room, base |
| `TLEntered`, `TLExited` | ship, ring, next ring; ship, exit[, entry] (order assumed: `TLExited(transport1, ANY, Ring_30)` in M01a only works this way, ring 30 is the start of the lane) |
| `PlayerManeuver` | `Dock` with target or `formation` (`inverse`: left) |
| `NPCSystemEnter` | system, ships |
| `RTCDone`, `MsnResponse`, `PopUpDialog` | room script over, offer accepted or refused, window closed |

### Actions and orders

Done by the runner itself or through a call of its own on the interface: `ActTrig`, `DeactTrig`, `ChangeState`, `StartDialog`, `SendComm`, `EtherComm` (radio message with a face), `SpawnShip`, `SpawnFormation`, `SpawnSolar`, `Destroy` (`SILENT` does not count as a kill), `GiveObjList`, `RelocateShip`, `MovePlayer`, `SetInitialPlayerPos`, `SetVibe*` (who sees whom how), `SetNNObj`, `PlayerCanDock`, `PlayerCanTradelane`.

`PlayMusic = space, danger, battle, motif, seconds, once` sets the music of space (proven, [original.md](../original.md)): `none` leaves a track to the system, `no_params` gives all back, the motif goes before the three. All 263 lines of the story name sounds that exist; most give only a motif, with `music_null` as silence.

All other actions of M01a and M01b go with their arguments to `MissionWorld::act` (`MissionActKind`); if the game reports "not done", the runner remembers the name.

`[ObjList]`: `GotoVec`, `GotoShip`, `GotoSpline` (kind of flight first), `Dock`, `Follow`, `StayInRange` (ship or point, distance), `MakeNewFormation`, `BreakFormation`, `Delay`, `Avoidance`, `SetPriority`, `SetLifetime`.

`GotoSpline` has four points. The way goes from the second to the third, the first and the last only bend it: in M01a, M06 and M10 all 24 pairs of orders that follow each other join the third point of one to the second of the next. The curve itself is assumed (Catmull-Rom, `Fleet::follow_spline`). Flying all four points one after another made the rival of M06 zigzag and far too slow (FRL-5957).

### Link to the game

Code: `engine/game/story*.cpp` (runner, world, base, display) and `engine/game/fleet*.cpp` (ships of the mission). With it M01a runs in the game from the start to success (`tests/test_story.cpp`). Proven is what comes from the files; the readings here are **assumed**:

- "New game" begins M01a where the first trigger with `SpaceEnter` says: in space in the system FP7 (proven: it stands like that in the file).
- Radio from `Player` is spoken by `trent_voice` with name number 0.
- From an attitude of -0.5 on there is shooting. Fighters (`state_graph = FIGHTER`) attack enemies at 2500 m and let go from 4000 m.
- Orders without a duration (`MakeNewFormation`, `BreakFormation`, `Follow`, `StayInRange`, `SetPriority`) act at once on `GiveObjList`, even if a new list comes right after. A new list lifts `StayInRange`.
- `Dock` on a ring: the second name only gives the direction.
- Whoever follows a ship enters the trade lane at the same moment as that ship, however far away they are.
- Formations after `DATA/MISSIONS/formations.ini`; the player flies at a fixed place beside the leader. Further than 200 m from that place the ship looks once a second whether the straight way (3000 m ahead) is free of collision hulls; if not, it flies a way round them (`game/formation_way`, FRL-6721), rocks of a field not included. The original flies an order to go to the leader first, see [original.md](../original.md); that ours does so for a moving leader too is our own rule.
- The orientation of a ship stands as a quaternion in the order w, x, y, z.
- Room scripts (`AddRTC`) count as played at once without a viewer. The camera flights in space (`CallThorn`, `StaticCam`, `RevertCam`) always run along, without a viewer too.

Missing: stations and wrecks set by the mission are not drawn; the music for danger and battle and its cross-fade, sounds, admonitions (`Nag*`) and random traffic; the save game only remembers the last stopping point, not the whole state of the mission.

### Peculiarities of the files

- M01a names five triggers that do not exist, M01b one (proven). The runner passes over them and lists them in `dangling()`.
- M01a defines three ships and one formation twice (proven). That the first definition counts is assumed.
- The numbers for `REP_FRIEND_MAXIMUM` to `REP_HOSTILE_MAXIMUM` (1 to -1) come from `content.dll` `0x06ec9530` ([original.md](../original.md)).
- Paths stand in them with one or two backslashes (proven).

### M01b and M02 in the game

`data_story_second_and_third_mission_flown` (`tests/test_story.cpp`) plays M01a, M01b and M02 in a row with the test's autopilot, which uses only keys, mouse and the orders of the player (`MissionOutcome::Succeeded` is proven). The link: after success `Voyage::follow_on()` starts the mission that `[Mission]` names as the next one. Assumed:

- M01b begins at once on the base where M01a ends (the file sets the start state to active). The follow-on mission is not offered anywhere.
- M02 is offered in the bar of Li01_01: a room script without `autoplay` that has an offer dialog. It begins when the player talks to one of the persons of the script (`[Char] npc`). The trigger in the file is `CharacterSelected`.
- `SetVibeOfferBaseHack` does nothing: the offer stays open as long as the script is there.
- Whoever got no order field in a file or is in `Delay` only shoots once they have been hit (`Fleet::waits`). Without that the pirates shoot the prison ship in M01b at once.
- Platforms and bases of the mission (`MsnSolar` with hit points) are targets without flight (`Armory::solar_spec`, `Skirmish::add_solar`); with a `loadout` their turrets fire (`Battle::shoot_turrets`). `NNObjective ... History` deletes the current objective.
- `PlayerCanTradelane(false, A, B)`: entering is only allowed at A, and the ride has to end at B, the following ring or the end of the lane (`Space::ride_ends_at`).
- On a jump into another system the ships that a waiting `NPCSystemEnter` names stay with the player and come out beside them (`Story::leave_system`, `Skirmish::carry`); all other ships of the mission stay behind. The original probably does it differently.
- `SetOrient`: quaternion w, x, y, z. `NNPath` shows an objective at a point (`rep_inst`). `SetRep` sets at once how the faction stands towards the player, as a number or as a word (`REP_...`); the value stays beyond the end of the mission. For other ships (Juni, von Claussen) it does nothing.
- Loot (`MsnLoot`, `SpawnLoot`) lies as a point in space and is picked up when the player comes within 150 m or fetches it with the tractor beam at its range (`LootAcquired`, assumed). Where it lies: at the place where the named ship was destroyed. There is no cargo hold, `RemoveCargo` only takes it out of the memory.
- A room script with `start_room` that cannot be entered (film sets): runs at once and ends in the room of `relocate_player` (M02: `s011x` in Li01_03).
- The order `Idle` stops a ship; for `Player` it stops the ship of the player.
- `[MetaBehavior]` is read and not carried out; no trigger names it.

Passed over as done: the `AddRTC` room scripts (`M01_space_enter.thn`, `m01b_king_01.thn`, `m01b_11.thn`, the `.thn` of M02).

Not done, but never faked: `CargoScanned` does not occur in the game, because there is no cargo scan. M02 has a timer for that (`convoy_timer`, 40 s), which the run waits for. Presentation without effect: `SetTitle`, `SetOffer`, `NagDist*`, music.
