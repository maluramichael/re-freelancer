# Missions M03 to M07 in the game

### M03 to M13

All eleven are read. What the runner does not know yet, `mission_unhandled` reports; an unknown condition never becomes true. Built together (wave 8):

- `SystemEnter` (new system[, old system]) and `JumpInComplete`: the player has come through a jump gate, after the escorts. `PlayerLaunch` (`no_params`): launch from a base.
- `HasMsn`: the player never has a job beside the story, because there is no job board: `HasMsn(no)` is true, `HasMsn(yes)` never (assumed).
- `SetPriority` (`ALWAYS_EXECUTE`: does not stop to fight, `NORMAL`: does). `Jumper`, `DisableFriendlyFire`, `DisableEnc` and `RpopTLAttacksEnabled` have no effect: the ships of the mission never jump by themselves, do not shoot by friend and foe, and there are no random encounters.
- Order `FollowPlayer = shape, ship, ship, ...`: the ships fly in the shape behind the player (the player leads, the first ship takes place 1). `StayOutOfRange` is read and does nothing.

Still open (`mission_unhandled`): nothing, for all eleven.

- Read, but not done by the game (`not_done`): random traffic (`RandomPop*`, `EnableEnc`).

### M05 to M07 in the game

All three run from `Voyage::begin_mission` to `SUCCEED`, first with the placeholder player (`tests/mission_player`), then flown by the autopilot (`tests/test_story_m05.cpp`, `data_story_m05_flown`, `data_story_m06_flown`, `data_story_m07_flown`). The only intervention of the test is the placing: after `begin_mission` it lands with `Voyage::land("Br04_01_Base")` on the base where the mission before ends (`begin_mission` otherwise puts M05 into the space of Bw01). Otherwise only keys and mouse; nothing is set or given, there is no shortcut.

Proven (from the files or measured):

- `DistCircle` (M06, ring race): the course is a list of `Br05_track_ring_*`, the order follows from the mission, not from the numbers. The ring counts as reached at 110 m from its centre; as measured, a flight through the ring comes as close as 108.7 m. The value 110 is assumed, the measurement supports it.
- `WatchVibe` only knows `eq`; the mood comes from `SetVibe*`.
- `GiveMB` (and the name `mb_to_Leeds`): the behaviour is not defined in the file. The call is reported as `dangling` and does nothing. The same for order lists and objectives that have no section (`ol_stay_put`, `stay_in_range_of_stokes`, `mlog_1a`).
- `[MetaBehavior]` is read now (`Mission::behaviors`, nicknames), it is not carried out.

Assumed:

- `InZone`: there is no zone as an object in space (`OBJECT_ZONE`) that the runner knows. Nobody is in it, so the condition stays false for `true` and true for `false`. M05 gets along without it.
- `REP_NEUTRAL_HOSTILE` is -0.3 (between `REP_NEUTRAL` and `REP_HOSTILE_THRESHOLD`).
- Platforms and docking rings that a mission sets up with `base` (M05: ring and depot in Bw01, M06: the mining station) can now be approached and docked at (`Space::add_dock`, `Story::place_docks`). They have no model and no collision, only a ring of 150 m; they can be selected with `T` (`Thing::added`). How the original shows them is not known.
- Whoever is in a `GiveObjList(Player, FollowPlayer ...)` flies along behind the player (`Story::give_orders`). With that the companions in M05 ride through the trade lanes with the player, and `TLExited(juni, ...)` becomes true before `LockManeuvers(false)` comes.

Not done (`not_done`, without effect): `NNIds`, `NagDistLeaving`, `NagDistTowards`, `NagOff`, `PlayMusic`, `PlaySoundEffect`, `RandomPop`, `SetLifetime`, `SetOffer`, `SetTitle`. `Cloak` is done, see "Cloaked ships" below. `PlayerEnemyClamp` steers how many enemies attack the player (see below). Still, the heavy fighters (5800 and 10500 hull) stay strong against the starting ship (1100 hull); the autopilot leaves the fights to the companions, who cannot be destroyed (`Invulnerable`), and stays near them.

How the autopilot flies (assumptions of the test, not of the game):

- M06, race: it only begins once the mission counts (the countdown), flies through the ring along its axis (first in front of the ring, then through it) and stays on the way behind it until the next objective (the ring counts before the passage). The first race may be lost; the mission runs a second one.
- M06, ambush: enemies go for whoever is nearest when they first attack and do not let go (`Fleet::engage`, `Battle::fight`). To protect Quintaine the pilot flies 1500 m ahead of the convoy and is the nearest. As soon as the ambush drops its cloak it turns round behind `q_escort3`, who cannot be killed, and stays there (`behind_the_escort`). Flying on to the gunboat costs the ship within twenty seconds.
- M06, jump hole to Br04: the enemies there do nothing until someone comes close (`Fleet::waits`); the autopilot leads the companions up to 2000 m.
- M07: the offer lies in the room `Equipment` of Br04_01 (script with `offer` and `autoplay`). In Bw08 the player first has to go to the bar, then to the deck; in Ku03 into the bar and out again (`LocExit(Bar, Ku03_01_Base)` ends the mission).

Times (real, one run of the autopilot, invisible in the background): M05 about 105 s (some 1950 seconds of game time), M06 about 148 s (1479 seconds of game time), M07 about 24 s (2022 seconds of game time). The goal "no shortcut" is reached: nothing is set or given.

### Cloaked ships

A ship or a solar whose loadout has a `[CloakingDevice]` starts cloaked, as in the original ([original.md](../original.md)), and `Act_Cloak(label, false)` lets it appear (`Battle::set_cloaked`). Of the ships with a device in the 14 mission files nearly all are uncloaked by a trigger; the few that never are (M12: `nomad_i_*`, M06: `TL_hostile4`, M07: `Rh_chase_wing2_*`, M11: `hacker1`) are not spawned in the flights or stay hidden (not checked one by one).

While cloaked a ship is nobody's enemy, has none, is not drawn and cannot be hit. That shots pass through it is assumed, the rest is the original's.

The change takes the 4 to 10 seconds of the device (`CloakStats`, `Battle::fade`). Half cloaked a ship fights and is hit like any other, `BattleView` draws it after the solid ones with `Draw::opacity`. `cloakin_fx` or `cloakout_fx` plays within the distance its `[EffectType]` allows, and so does its sound (`snd_effect`, for example `cloak_rh_fighter`): the ship is heard if it is within that distance of the player's ship. All other effects obey their `[EffectType]` as well: they are drawn only within `pbubble` (near value) and bursts end after `run_time`.

Why it matters: in M13 the battleship `NomadCap3` waits at the hole to St03. Its trigger `check_cap` is switched on when the player comes within 2500 m, and only what is destroyed after that counts. Without the cloak the allies shot the ship down seconds earlier in some flights, and the mission stood still for good, for a player too.

### M03 and M04 flown in the game

The runner reads both missions without an unknown condition (`data_story_m03_and_m04_are_known_to_the_runner`). Both fly from `Voyage::begin_mission` to `SUCCEED` with the starting ship (`data_story_m03_flown`, `data_story_m04_flown_from_the_start`, `tests/test_story_m03.cpp`). Nothing is set or given, the player has no invulnerability. When the ship is lost the mission goes back to its save point, as for a player (M03 once in about 1950 s of game time; M04 twenty times in 2409 s, measured 2026-12-22 on the Mac). When this was measured the engine still handed back full kits and batteries with the ship; since FRL-5965 a loss has what the save point had.

Added to the runner, each as small as possible:

- `InTradelane(yes|no, ship)`: the runner keeps the set of ships on a trade lane (`LaneEntered` adds, `LaneLeft` and `Destroyed` remove). A ship that never entered one is not on it, so `InTradelane(no, ...)` holds at once (assumed).
- `TetherBroke(ship, player, distance, seconds, ...)`: true when the ship has been farther than the distance from the player for longer than the seconds. The third number is read and ignored (assumed, its meaning is not proven).
- `WatchVibe(from, to, level)`: the game has no feelings between ships of its own, the runner only remembers what `SetVibe` and its relatives set. Without a fourth value a negative level holds at or below it, a positive one at or above, and only after a set (M04); with `eq` as fourth value it holds on equality (M06).
- `[Constants]` in M04 has no entries, the section is read and skipped.
- `REP_NEUTRAL_HOSTILE` is `-0.3` (assumed, see M05 to M07). The name used to be unknown and was ignored; `-0.5` made the fleet in M02 shoot.
- The objective `History` still clears the current objective (assumed), unless the same trigger set an objective just before: then it is only a log entry (assumed). M04 sets one and files an empty one right after: the player sees no objective text then, the autopilot knows the section by the waiting triggers.
- Save points: after `Voyage::resume_mission` `LaunchDone` is reported before `SpaceEnter`, because the save points of the story (`launch_key_save_*`) wait for the launch.
- Losing the ship goes back to the whole mission as it was at the end of the tick of the last `Act_Save`: triggers, ships and their orders, the fight, loot, radio, the player's money and hold. The player's own ship is repaired (assumed), its repair kits and batteries are those of the save point. This copy lives in memory only. After a load the save still has just the trigger's name, and a loss before the next `Act_Save` goes back to that trigger as before (`data_story_m12_lost_after_its_save_point`).
- A replay from the save is the same fight to the tick, so the test autopilot plays differently after a loss: it first flies off to one side, in M03 it no longer flies ahead into the ambush, and in M11 it does not stop to fight on the way out of Li05. Before, these flights passed only because the old restore removed the ships.
- An order list given to a ship that follows another: a `Delay` at its head runs out as it does for a ship on its own. It used to stay for good, so Juni held fire in the ambush of M03.
- `PlayerEnemyClamp = a, b`: while more than `b` computer pilots go for the player, the others turn to another enemy in reach, looked at once a second; without one they stay, and all of them fire (`Battle::choose_again`). `b` is 2 until a mission sets it. As in the original ([original.md](../original.md)), except for two parts:
  - `a` (with fewer than `a` pilots after the player they turn to the player) is not used, nor is the order of ship kinds in the pilot's list: with them the story cannot be flown, see [Target choice, measured](#target-choice-measured).
  - Warships, bases and transports are not chosen as the other enemy (assumed).

#### Target choice, measured

Both missing parts were built and flown on 2026-12-24 (FRL-6004, Windows, `FREELANCER_HESITATE` 0 to 5, one mission at a time), then taken out again. M05 to M07 were flown with the Defender and M08 with the Hawk, the ships of [the whole run](../durchspielen.md). Flights won of 6:

| Mission | First number only | First number and ship kinds |
|---|---|---|
| M03, M04, M07, M08, M10, M11 | 6 | 6 |
| M05 | 0 | 0 |
| M06 | 3 | 3 |
| M09 | 5 | 5 |
| M12 | 0 | 6 |
| M13 | 3 | 6 |

- With the starting ship and both parts M05 to M08 are lost in every flight.
- A dearer ship does not settle it. Before M05 the whole run has 59,390 credits (71,214 before M06), enough for any ship the dealers sell at that rank with four level 6 guns. With both parts and `li_gun02_mark04`: `bf_package` won M05 3 times and M06 4 times, `be_package` M05 once and M06 3 times.
- With the ship kinds, `data_playthrough` hangs in M01a in all of `FREELANCER_LATE` 0 to 5. The mission goes on when one of the five attackers hits the Rheinland cruiser (`Cnd_ProjHit = r_cruiser`). Their list ranks fighters above capital ships, so they never aim at it, and in our flights they die before a stray shot hits it. The original chooses its candidates with further filters that are not read in full ([original.md](../original.md)).
- The first number alone does not hang M01a.

#### Target choice with the hatred filter, measured

The mission files set `REP_HOSTILE_MAXIMUM` where ships are to go for each other: M01a sets it for the attackers against the cruiser. With the filter of the original (only those hated at -1 while one is in reach, [original.md](../original.md)) M01a no longer hangs. Built and flown on 2026-12-25 (FRL-6171, Windows, `FREELANCER_HESITATE` 0 to 5, every flown case of M01a to M13), then taken out again. Missions lost in any of the six flights:

| Build | Lost |
|---|---|
| Engine as it is | M07 twice, M09 once |
| Whole choice: hatred, 5000 m, kind lists, keep or any, both numbers | M05, M06, M07 in all six |
| The same without the first number | M02, M06, M07 once each, M12 three times |
| The same, the nearest instead of any | M05 three times, M13 five times |
| The same, a new choice only when the target is gone | M02 three times, M06 once, M12 twice, M13 once |
| Engine as it is plus the hatred filter | M03 in all six |

- What loses M05 and M07 is the first number: with it off both are won. It was not measured again with a dearer ship.
- With the gunnery of the pilot files among computer ships too (burst, pause, cone, and the cone times a random number to the power `gun_fire_accuracy_power_npc`, mostly 3 or 6, as `0x062ea960` does) M03, M05 and M06 are lost in nearly every flight. The friends die, not only the enemies.
- Not tried: the leader's range, `field_targeting` and the flight from a stronger scene.

What kept M04 from being flown was in the engine:

- **Turrets**: gunboats, cruisers and battleships never fired. They now fire to every side at other warships and at bases, the kind their pilot's list names first (M04: the station), else the nearest. They do not fire at fighters, freighters or the player: when they did, M06, M09, M10 and M12 could not be flown. That is a limit of this engine, not what the original does.
- **Pilot files** (`MISSIONS/pilots_population.ini`, `pilots_story.ini`: `job_id`, `inherit`, `attack_preference` of the `[JobBlock]`), only partly read: a fighter goes for the nearest enemy, but leaves a transport alone while there is something its list ranks higher. Following the whole list got Juni killed in M05 and kept M07 from ending.
- **Armour** (`[Armor] hit_pts_scale`) multiplies the hull.
- **`SpawnFormation` with the name of one ship** spawns that ship; without it M04's battleship and cruisers never appeared.
- **`Invulnerable(ship, on, player_passes, share)`** is a floor, not a damage reduction: the hull does not fall below `1 - share` of its full value (0.9: a tenth is left); shields take full damage. With the second argument true the player's shots go through (M02: Ashcroft). Both readings are assumed. For the second argument the mission files fit without proving it: M02 sets it for Ashcroft, whom the player has to damage, and M10 sets it on the experimental ships at the yards (`blow_up_ex`) and takes it back later (`navpoint_16`, `secure_other_stations_*`). It is also set on some friendly ships (M01a `defender1`, M10 `Blood_Dragon_Assault_*`). No public source found that defines it (2026-12-19: the trigger reference of the lizup.ru wiki lists the types only). [Librelancer](https://codeberg.org/librelancer/librelancer) (MIT, read at a2f9c9fd: `ScriptedAction.cs`, `SHealthComponent.cs`, `DestructibleModel.cs`) keeps a hull floor too, a fixed 9%, and does not use the third argument. Before, `0.99` meant a hundredth of the damage, and an empty field read as 0.
- **Distances**: `DistShip` ignored its seconds when the line had five arguments (M04's leashes failed at once). "Outside" of a point counts only in the system of its trigger (M04 failed right after the jump).
- **Jumps**: a ship that a trigger of the new system wants near the player comes through the gate with them (Juni in Iw03).

Played with the autopilot (the plans are in the test file, only keys, mouse and what the screen offers). Besides the two full flights: M03 from the last save point before the battle at the station (`data_story_m03_goes_on_from_the_last_save`), M04 up to the chase (`data_story_m04_flown_to_the_chase`) and from the save point before the attack on the station (`data_story_m04_flown_from_the_save_to_the_station_attack`).

How the autopilot gets through, all of it things a player can do:

- Ambush of M03: the starting ship has 1100 hull, 600 shield and 272 damage per second, a pirate 1800 hull, 821 shield and about 1500 damage per second. The player flies ahead of the convoy to where the pirates come from and then back east, so the pirates follow the player and the escort shoots them down. A player who stays with the convoy loses `transport1` about 12 s after the ambush begins.
- Battle at the station in M03: the player watches from 3500 m. Flying among the big ships, the autopilot was shot down on every attempt.
- Docks the story keeps shut: the player stays with the convoy until Willard opens, and flies to California Minor until Juni has asked for the dock there.
- While M04 only wants survival the autopilot keeps away from the warships and near the friends; at West Point it waits in front of the lane entrance, so that the dock order takes it straight in.
- The jump gate of M04 lets nobody in until Juni is there: the autopilot flies to it instead of ordering the dock.
- One press of the repair kit or battery key fills up, with as many as that takes ([original.md](../original.md)). The autopilot waits three seconds between two presses (`kMendPause`).

Money at the start of M03 in a campaign, from the game files: 500 (`NewPlayer.fl`) plus 2000 (M01a, `reward`), 3500 (M01b) and 5000 (M02) is 11000, or 11750 with the bonus of 750 that M01a pays to a player who shoots down most of the second pirate wave before Pittsburgh (`dst_Pitts_bounty`). `begin_mission` starts with 500 and `msn_playerloadout`. `reward` in `[Mission]` is paid once when the mission succeeds, as in the original (addresses in [original.md](../original.md)). Of the 14 mission files only M01a names one, all others pay with `Act_AdjAcct`; no trigger pays the 2000 of M01a a second time. The flown test accepts exactly these two sums. The dealers of Li01 sell a light fighter package for 7600. The autopilot does not buy it: the starting ship gets through, and a flight with a bought ship was not tried.

Open:

- **`[GunBlock]` of the pilot files** (`gun_id`: burst, pause, shot interval, `gun_fire_accuracy_cone_angle`): applied to shots at the player (`Battle::open_fire`, `Battle::spread`). Among themselves computer ships shoot as before (burst and pause of 1.2 s), else the friends of M05, M06 and M08 lose their part (FRL-5267). `gun_fire_accuracy_power(_npc)` and `*_variance_percent` have no known meaning or were not tried.
- **Platforms and stations** (FRL-5957): every solar in a fight fires the guns of its `loadout` at enemies in range, each turret at the nearest one it can turn to, as in the original ([original.md](../original.md), "Turrets of a station"). `HpTurret` hardpoints limit the turn, the joint of the gun model limits how far the barrel goes down. Simplified: a target is chosen at every shot and not once a second, the variances are left out, nothing checks for ships in between. Missile turrets launch too and wait the missile interval of the pilot, and the `[Armor]` of the loadout multiplies the hull of the solar.
- The turrets of transports do not fire. Letting the turrets of every ship that does not turn to fight fire at will was tried and dropped: it made M03 fail in the battle at the station.

Not done (`not_done`, never faked): scene cuts and cameras. A run of the stand-in player (`tests/mission_player`) across several systems is missing, it only knows Li01. No cheating in the test: nothing is set, only keys are pressed.
