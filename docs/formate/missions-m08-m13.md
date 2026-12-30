# Missions M08 to M13 in the game

### M08 to M10 in the game

`tests/test_story_m08.cpp` starts M08, M09 and M10 each directly with `Voyage::begin_mission` (without the one before) and lets the test's autopilot fly: only keys, mouse and the orders a player has; the test reads objective and ships and sets nothing during the flight. All three have been flown in the game to `SUCCEED` (proven). The runner knows all three files (`mission_unhandled` is empty, proven).

**M08 (Ku01, Ku04, Ku06): flown from the bar to success.** `data_story_m08_flown` (proven). Some 930 s of game time, 4 to 8 s of computing time.

- Start on the base `Ku01_05_Base`, offer in the bar (room script with offer dialog, like M02). Way out of the game: the objective `path` leads over jump gate and trade ring; the autopilot flies to the objective and gives the order F3 there.
- The player stays out of the fights (`run_away`: away from the nearest enemy, as long as there are allies that cannot go down) and flies with the transport. That is a tactic of the test, not an intervention.
- `not_done` at the end (read, not done): `AdjHealth`, `NNIds`, `NagDist*`, `NagOff`, `PlayMusic`, `RandomPop`, `SetLifetime`, `SetOffer`, `SetTitle`. `unknown` is empty.

**The ship for M08 to M10.** The starting ship (1100 hull) wins neither M09 nor M10. Both are flown with the **Hawk** (`bhe_package`) with `ku_gun01_mark01` on all six weapon hardpoints and the thruster `ge_s_thruster_03`, all of it sold on Kyushu (`Ku03_01_base`), about 121,000 credits. The markets sell the ship from level 13, the gun from 10 and the thruster from 2; the player is at 14 in M08 and at 16 in M09.

Measured 2026-12-23 on macOS with `FREELANCER_HESITATE=<n>` (no new order for n tenths of a second at each new objective):

| Mission | Ship | Won | Game time | Ships lost per flight |
|---|---|---|---|---|
| M09 | Hawk with thruster | 12 of 12 (n = 0 to 11) | 780 to 3201 s | 0 to 9, none in two flights |
| M09 | Hawk without thruster | 0 of 6 (n = 0 to 5) | not won within 6000 s | not counted |
| M10, enemies shooting by their data (FRL-5840) | Hawk with thruster | 12 of 12 (n = 0 to 11) | 1814 to 2648 s | not counted |

**With the armour of the solars (FRL-6071, 2026-12-24).** The `[Armor]` of a loadout multiplies the hull of a solar. Three flights had to change with it:

- M08: the platforms have 23,082 hull instead of 1603 and the friends alone do not destroy them in time. `data_story_m08_flown` now flies the Hawk, as the whole story does.
- M10: the battleships of Bw05 and Rh04 are left behind instead of fought (objective `NNObj_23833`, `NNObj_23915` and the way `B_*` to the jump hole). Won 6 of 6 with `FREELANCER_HESITATE` 0 to 5, 1318 to 1338 s.
- M11: who follows the player (`Follow Player`) no longer stays behind at a solar (platform, station) once the player is more than 4000 m away (assumed). Juni hammered at an armoured platform for ever and never came to the rendezvous.
- M11 in the whole run: the mission waits for every ship around the satellite (`mlog_10`, no marker), so the pilot flies to the ones that are left.
- M12: the flights now differ, and the pilot met its old weak spot more often: at the second shield generator it drew back only when the shield was gone, and was shot down in the crowd. It now draws back at half a shield once ten batteries are left. M12 flown alone won 7 of 8 (`FREELANCER_HESITATE` 0 to 7), 3 of 8 before.

`FREELANCER_LATE` says nothing about M09 flown alone: with 0 to 11 all twelve flights were the same one, each leg equally long, only shifted by the delay. The run of the whole story does vary with it.

**M09 (Ku06, Ku07): flown to success.** `data_story_m09_flown` (proven). Some 670 s of game time, a few seconds of computing time. The autopilot circles Ozu, flies at the four generators with weapons free and dodging sideways, docks at the arch, goes into bar and deck there, flies back to Ku06 and at the end leaves the `Cityscape` of the dragon base. It takes repair kits early (below 85 % hull): once the shield and a third of the kits are used up, it gets away on the cruise engine and comes back charged (`draws_back`).

**M10 (Ku06, Bw05, Rh01, Rh02, Rh04): flown to success.** `data_story_m10_flown` (verified on macOS and on Windows, there with `FREELANCER_HESITATE` 0 to 5 at 9875165 and 6819b7d). About 1780 to 2840 s of game time. The yards in Rh04 take about 80 s of it: one of the experimental ships has to be shot down to a tenth of its hull, and its floor under `Invulnerable(..., 0.99)` is a hundredth. Before the floor replaced the damage factor (see `Invulnerable` in [missions-m03-m07.md](missions-m03-m07.md)) this part alone took about 3200 s.

**Why the flight of M10 ran out of time (FRL-5866).** On 2026-12-22 it failed at the limit of 6000 s on a Windows machine and passed on the Mac, from the same commit. It was flown with the Anubis, which has no thruster. The same commit flown in 16 variants on the Mac (`FREELANCER_LATE` 0 to 15) shows that it was a matter of luck:

- **The yards in Rh04:** the ship died there in 8 of 14 flights that got so far, up to four times in one flight. Each loss goes back to the save point behind Bruchsal and costs 400 to 600 s; the slowest win took 4470 s. That the Windows flight failed here is assumed from its log, which ends after Bruchsal.
- **Kyoto:** 2 of 16 flights lost the ship in the first battle and then docked and launched for ever. The pilot remembered the bar as visited, the story waited for it again. Fixed in d611d5a.

Two more dead ends of the pilot came up on later commits, both rare: circling one fighter in the battle at the start (fixed in FRL-5840), and docking for ever on New Berlin. There a scene moves the player into the bar; if that falls into the last tick before the pilot's next order, he launched before the story had seen him there (`room_m10`). The engine was not at fault.

What the game reads in the files and does not do (`not_done`), for M08 to M10 together: `AdjHealth`, `LightFuse`, `NNIds`, `NagDist*`, `NagOff`, `PlayMusic`, `RandomPop`, `RpopAttClamp`, `SetLifetime`, `SetNNState`, `SetOffer`, `SetPriority`, `SetTitle`.

Fixed for the two flights in the game (proven by the runs):

- `LockManeuvers(true)` without a release (M09 at the arch) now ends with docking. Before, the ship never took an order again afterwards (`data_a_locked_dock_order_ends_with_the_dock`).
- Allies that a trigger only waits for two steps after the arrival (M10: `Hakkera` in Bw05, through a `Cnd_True`) come along through the jump gate.
- `PlayerCanTradelane(false, Ring_8, Ring_29)` in M10 names a ring that does not exist in Rh04. The ride from ring 8 is now allowed (assumed, that is how the file means it); before it stayed shut.
- `GiveObjList(Player, Follow ...)` (M10, escort by Von Claussen) keeps the ship of the player at the named ship as in a formation. Distance and offset from the order list are not heeded.

Built earlier already, so that M08 and M09 run:

- Start not inside the planet: the mission begins in the system of the first active `NNPath` (`Story::start_system`, before the first `SpaceEnter` with a system, which gave Ku07 in M09). If the player stands there at the origin inside a celestial body that one can dock at (M09: `Ku06_01`), they fly off from its docking place (`Voyage::begin_mission`); inside a sun (M08) they stay where they are.
- `GiveObjList(Player, ...)`: a `FollowPlayer` in it lets the named ships fly behind the player (`Fleet::give_to_player`); the rest stays what the player does. Whoever follows like that counts as under orders and fights by themselves (`ordered`), instead of waiting until they are hit. The same holds for ships that a protected leader (`Invulnerable`) releases from the formation (M08: Ozu); if other leaders release them, the ships keep waiting until they are hit (assumed; otherwise the friends in M07 fight the battleships of the barrier and the runs take hours).
- Hostility by faction (assumed): two ships whose factions have the value -0.5 or worse in `initialworld.ini` are enemies of each other, as long as the mission sets nothing else (`Fleet::feel_by_group`). Before, all ships of the mission were neutral and only attacked on an explicit `SetVibe`.
- `REP_NEUTRAL_HOSTILE` is -0.3 (assumed, the mirror image of `REP_NEUTRAL_FRIENDLY`).
- `PlayerCanDock(false)` shuts docking at jump gates until the story allows it near the gate (M09: below 1000 m from the gate). So the autopilot flies up to some 800 m and only then gives F3.
- The stand-in player (`tests/mission_player`) jumps through jump gates (`SystemEnter`, `NPCSystemEnter`, `JumpInComplete`), lands at the base on `LocEnter` and fires `LocExit`. The objective `objective mlog_dock_with_base` in M09 is not defined in the file (proven); the test lets exactly this word through in `unknown`.

Assumptions, not proven: the value -0.5 as the threshold of faction hostility, `REP_NEUTRAL_HOSTILE = -0,3`, that a ship without an order list with a leader (after `FollowPlayer`) fights by itself.

**Stand-in player.** `data_mission_m08_runs_to_its_end` to `data_mission_m10_runs_to_its_end` (proven) run through each mission up to `ChangeState(SUCCEED)`, without a failure and without `unknown`.

What the stand-in player learnt for this (all in the test, nothing in the game): `Destroyed(..., ALL)` also hits ships that another ship hunts (not only that of the player). An escort (`FollowPlayer`) and the ships that an `NPCSystemEnter` expects fly with the player. Whoever flies a course takes the nearer waypoint (`DistVec`) first and jumps through a gate last. It calls repeated triggers (`REPEAT`) only once, so that they do not fetch it back to the base again and again. The stand-in only plays the order it needs for the file: that the story runs like this in the game is not shown by that.

### M11 to M13 in the game

All three run through the stand-in (`tests/mission_player.h`) and in the game to success. Proven by `tests/test_story_m11.cpp`.

Proven, stand-in: `data_mission_m11_runs_to_its_end`, `data_mission_m12_runs_to_its_end` and `data_mission_m13_runs_to_its_end` end with `Succeeded`; `mission_unhandled`, `unknown` and `not_done` are empty.

Proven, flown (autopilot, `Voyage::begin_mission(name, nullptr)` without the chain, only keys, mouse and the orders of a player):

- **M11** (`data_story_m11_flown`, some 1400 to 1900 s of game time): offer in Li04, jump hole to Li01, satellite fight, escort of the Walker ships to the gate, jump to Li05, prison base, flight back to success.
- **M12** (`data_story_m12_flown`, some 600 s): offer in Li01_15, lair of the Nomads (St02, St02c), power cell with the tractor beam, airlock, three shield generators, jump hole out.
- **M13** (`data_story_m13_flown`, some 2400 s): defence of the base, the two big Nomad ships, escort to the Osiris, jump hole to St03, four generators of the sphere, St03b, two generators of the city, landing on Manhattan. No mission comes after that.

**The ship: the Anubis**, as for M10. Guides recommend exactly this ship after M10 ([loesungsweg.md](../loesungsweg.md)). The test hands it over with full stocks before the mission begins and uses repair kits below 85 % hull. With the starting ship one dies in all three missions: the nomads have 4000 hull each and hit for 232.

Flights won with it (2026-12-22, Mac, the first order in space delayed by 0 to 0.5 s with `FREELANCER_LATE`, so that the fights differ; some variants still ended alike): M10 6 of 6, M11 6 of 6, M12 6 of 6, M13 6 of 6. Repeated on 2026-12-23 with `FREELANCER_HESITATE` 0 to 5: M11, M12 and M13 6 of 6 each. All of this was before the pilot data counted. With it, full repairs per key press and no limit on who fires (FRL-5840, 2026-12-23, same switch): M09 6 of 6, M10 12 of 12 (0 to 11), M11, M12 and M13 6 of 6 each.

What kept M12 and M13 from being won before, and where the fault was:

- M12, route: the pilot parked at the marker while the last shield generator was 3.4 km away. It now flies at the generators.
- M12, route: it fought for half a minute while the generators could not be hurt yet and had no batteries left afterwards. It now waits out of reach (`too_early`).
- M12, route: whether the flight was won hung on details as small as the number a ship has in the fight (won with 1 of 8 numbers). At the generators ten and more nomads shot at a ship that stood almost still, and a generator takes a whole charge of the guns. The pilot now waits out of reach for two to three and a half minutes, while the wing thins out the nomads (their reserves are finite), flies over the roof from one generator to the next and leaves to recharge in time (`Siege`): 72 of 72 flights over 18 numbers and 4 starting times (2026-12-23).
- M12, the lair again (FRL-6222): from some kept states the ship was lost 3 to 5 times at the shield generator on the far side from the waiting place. Its nomads stay around it while the ship waits out of reach (4 to 7 the whole time), and the ship dived into them when the waiting time ran out. The pilot now takes the generator with the fewest nomads around first. M12 flown from six kept states with `FREELANCER_HESITATE` 0 to 11 (Windows, 2026-12-26): 72 of 72 won, 6 ships lost, 1588 s at most; before, three of these states lost 45 ships in 36 flights, 4381 s at most.
- M12 flown alone, in time (FRL-6252): the countdown decides by seconds, on Windows and on Linux alike. With `FREELANCER_HESITATE` 0 to 11 the shield took 357 to 466 s in the flights that were won and 402 to 1193 s in those that ran out of time (4 of 12 on Windows, 5 of 12 on Linux), and another waiting time out of reach (50 to 90 s instead of 110) did not change that beyond the noise. `data_story_m12_flown` now loads the save of the launch as the whole run does: 12 of 12 on both (2026-12-26).
- M12, the lair in time (FRL-6339): waiting out of reach does not empty a generator, its guard stays until the player comes. The pilot now draws it away in passes on the cruise engine (`pilot/siege_m12.cpp`); numbers in [durchspielen.md](../durchspielen.md).
- M12, countdown: ten minutes after the launch the lair collapses, and the way out from the save point at the core takes a minute and a half. Loading a save point stops the mission's countdowns (`MissionRunner::reset_countdowns`), as in the original ([original.md](../original.md)), so a late save can still be won. The other armed triggers are restored with the rest of the state, which the original does not do. Before the core there is no save: there the pilot of the whole run loads the save from the start of the mission once the time cannot be enough.
- M11, route: the last stand in Li05 lasts 126 s whatever one does, and the nomads that hunt the player are replaced without end. Fighting on cost up to 30 ships, drawing back to recharge none in ten flights.
- M12, route: the order to dock slows the ship to 80 m/s 900 m before the hole, among sixteen nomads. It now goes in on the cruise engine and gives the order when it is there (`rush`).
- M13, engine: the cloak was missing, see "Cloaked ships" in [missions-m03-m07.md](missions-m03-m07.md).
- M13, route: on Manhattan the story ends on leaving the bar, the pilot stayed in it. And it could hang on the sphere on the way to a generator.
- M10, route: two ships circling each other never hit. After a minute without effect the pilot breaks off (`break_the_circle`), since FRL-5840 also in the battle at the start.

All 13 missions in a row, in one game from "New game" on: [durchspielen.md](../durchspielen.md).

**What the test pilot has to know itself** (all in the test, nothing in the game): where the mission sets no marker (meeting with the `Orillion`, way to the sphere), it flies to the named ship or to the middle of the system. In the caves of M12 it has fixed waypoints, because it does not avoid walls, and it backs up when it is stuck. With the big ships and generators it attacks only those, the fighters grow back.

Fixed for the flights in the game (proven by the runs):

- `[CollisionGroup]` fuses with `death_fuse = false` no longer destroy a ship. Before, every named fuse counted, and the generators of M12 were lost too early.
- A ship does not come out of an airlock (`AIRLOCK_GATE`) into a wall: if something stands in front of the opening, it comes out on the other side (assumed; the airlock in the core of the lair).
- The loss of the ship leads back into the system of the save point, even if one died in another one. Before, one stayed in the wrong system on the way out of the lair and the mission stood still.
- The tractor beam fetches mission loot too.
- A log entry does not delete the objective of the same trigger (`mission_log_entry_leaves_the_objective_of_its_trigger`).

New in the runner (proven by stand-in and flights):

- Start in a base: `Story::start_base` reads where the mission waits for the player (`BaseEnter`, `LocEnter(room, base)`), first along the triggers that fire at once (`True`), else along the active ones. `SpaceEnter`, `PlayerLaunch` and `LaunchComplete` mean start in space. M01a waits for a base from the start, but begins in space; that is why the order is like this.
- `relocate_player = room [base]`: the second value is another base (assumed, for all scripts).
- A launch from a base reports `BaseExit`, `PlayerLaunched` (condition `PlayerLaunch`), `SpaceEnter` and after that `LaunchDone` (`LaunchComplete`; a `Player`, b base, c the docking object of the base, M11 names this one). The order is read from the files: in M12 `PlayerLaunch` hangs up the arrival (`SpaceEnter`), in M05 `SpaceEnter` hangs up the waiting for `LaunchComplete`. `LaunchComplete(Player, place)` matches base or docking object. Loading a save point that was set on a base acts like a launch (`Story::lost`, `Voyage::resume_mission` launches from the initial base of the mission): both events before `SpaceEnter`.
- Ships that are taken along through a gate report `SystemEnter` after the player; `leave_system` also takes along the ships that a trigger waits for which a waiting `SystemEnter` only arms.
- `DockRequest(object)`: the ship docks (selection and order). Mission solars with `base` can be docked at, without a model and without a solid wall (`Story::open_dock`).
- `[Trigger] system = ` (in M12 written `system St02`), `[MsnLoot] position` and `EncLaunched` are read; `EncLaunched` never becomes true (there are no random encounters).
- `SetNNObj(0)` means: no objective (assumed). `REP_NEUTRAL_HOSTILE` is -0.3 (assumed). Order lists and ships that the mission names and that do not exist (M13 `dock_with_St01`, M11 `chaser3` and `chaser4`) report `dangling`.
- Read, not done: `EnableEnc`, `DisableEnc`, `StayOutOfRange`.

Deviations and help: no teleport, no set states. The only help is the bought ship (see above).
