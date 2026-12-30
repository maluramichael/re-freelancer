# The whole story in one run

The test case `data_playthrough` (`tests/test_playthrough.cpp`) starts a new game and flies all 13 missions of the campaign in it, to the success of the last one. One game, one ship at a time, one purse. The way through each mission is in [loesungsweg.md](loesungsweg.md), what the engine does with the mission files in [formate.md](formate.md).

## What counts as proof

- Only a run from the new game to the end counts. Runs over a part (see "Running it") are for working on that part.
- **Helps: 0.** The pilot sets no state, no money, no hull and no place, and skips nothing. It flies, shoots, docks, talks, trades and buys through the same orders and keys a player has. The game is stepped without a window and faster than real time, with the same simulation.
- **What it knows:** it reads positions, hull and the name of the current objective from the game instead of from the picture. The plans in `pilot/plan_m*.cpp` hold what a player learns from a guide: which target first, when to draw back, the way through the caves of mission 12.
- **Saved games:** a failed mission, or one that cannot be won any more, is answered as a player would, by loading the last save. The pilot does it through `Voyage::load` with the text of the save file, not through the menu. Loads are counted below.

## Results

Six variants, flown on 2026-12-23 on macOS with one build, before the story waited for money between missions, all six from the new game to the success of mission 13. Seconds of game time, in brackets the ships lost:

| `FREELANCER_LATE` | 0 | 1 | 2 | 3 | 4 | 5 |
|---|---|---|---|---|---|---|
| M01a | 626 | 626 | 626 | 626 | 626 | 626 |
| M01b | 1057 | 1035 | 997 | 1448 | 1030 | 1228 |
| M02 | 1829 | 1812 | 1998 | 2001 | 1982 | 1781 |
| M03 | 2181 | 2154 | 2089 | 2075 | 2140 | 2171 |
| M04 | 1791 | 1848 | 1839 | 1825 | 1846 | 1850 |
| M05 | 1972 | 1973 | 2007 | 1985 | 2003 | 1984 |
| M06 | 1755 | 1815 | 1839 | 2064 | 2057 | 1783 |
| M07 | 2367 (1) | 2190 | 2196 | 2203 | 2137 | 2112 |
| trade before M08 | 9324 | 9324 | 9324 | 9324 | 9324 | 9324 |
| M08 | 1285 | 1306 | 1307 | 1302 | 1277 | 1482 |
| M09 | 2812 (8) | 1632 (3) | 1102 (1) | 1516 (3) | 880 | 3112 (10) |
| M10 | 2469 | 1862 | 1800 | 1814 | 1840 | 1820 |
| M11 | 1536 | 1612 | 1519 | 1579 | 1611 | 1567 |
| M12 | 546 | 664 (1) | 556 | 1110 (2) | 603 | 699 (1) |
| M13 | 1531 | 1426 | 1183 | 1305 | 1207 | 1539 |
| **whole way** | 33080 | 31280 | 30382 | 32178 | 30561 | 33079 |
| ships lost | 9 | 4 | 1 | 5 | 0 | 11 |
| saves loaded | 0 | 0 | 0 | 0 | 0 | 0 |
| helps | 0 | 0 | 0 | 0 | 0 | 0 |

Mission 9 costs the most ships, up to ten. No saved game had to be loaded. The enemy pilots shoot with the values of their data files here (FRL-5840).

A ship lost means that the engine put the player back to the last save point of the mission by itself. `FREELANCER_LATE` delays the first order in space of each mission by that many tenths of a second. All later fights then go differently, which is what makes several variants worth flying.

## Money between the missions

Before missions 2 to 6, 8 and 9 the story waits until the player has gained enough worth ([original.md](original.md)). The pilot earns it as a player does: it takes the easiest job of the board in the bar, flies it, and docks again (`pilot/story_jobs.cpp`). Repair kits and shield batteries that are used are gone, so before it takes off it buys new ones at the equipment dealer. Damage to the hull stays too, and the pilot pays for the repair in a room that offers it; between two missions only a few repair kits, because a full load costs more than a side job pays.

## Ships and money

| Before | Where | Ship and guns | Paid with |
|---|---|---|---|
| M01a | | the starting ship | |
| M03 | Battleship Missouri (`Li01_03_base`) | Defender (`le_package`), `li_gun02_mark03` as far as the money goes: two places stay empty | pay of M01a to M02, 11,000 credits |
| M08 | Kyushu (`Ku03_01_base`) | Hawk (`bhe_package`), six `ku_gun01_mark01`, thruster `ge_s_thruster_03` | pay up to M07 and six trips with sidearms |
| M11 | Osiris (`Li04_06_base`) | Anubis (`oe_package`), `fc_or_gun02_mark02` | the old ship |

**The trade before mission 8:** sidearms from New Tokyo (`Ku01_01_base`, 630 credits) to the Battleship Matsumoto (`Ku05_01_base`, 1,120 credits). One trip pays for the ship, which has the larger hold, five more for its guns: about 9,300 s of game time. Before that the pilot has already earned what the story asks for at this point, with jobs (see below).

**The thruster matters:** the Hawk without it lost mission 9 in six of six flights, with it won six of six.

## Where it is simpler than the original

These are gaps of the engine, not helps of the pilot. They make the way easier than it was in 2003:

- While the story waits for money, jobs come from the board only; the original also offers patrols and traffic in space that pay.
- Since FRL-5965 nanobots and shield batteries are used up for good and bought at the equipment dealer, and a dealer pays what the original pays ([original.md](original.md)). The tables above were flown before that.
- There is one save file, written at the save points of the missions.
- The backdrop of the credits is the planet of our menu; which picture the original shows behind them is not identified.

## What stood in the way

Found by flying the missions one after another. Most of it stays hidden when each mission is flown by itself:

- **Counters without a room:** on many bases the dealer stands on the deck or in the bar. They could not be reached (`Visit::place`).
- **The entrance scene of an equipment dealer** takes every key while it plays, and it plays only in the window: there the pilot bought neither kits nor guns, while the test without a window went well. It skips the scene now, and buys and repairs only when no film of the story plays either.
- **The rank** stayed at 0, so no dealer sold a better ship. The story now raises it as the original does.
- **Loading** a save made on a base that is not where the mission starts, or in another system.
- **Hulls:** shots hit a ball around a cruiser or a station instead of its hull.
- **Mission 7:** the pilot fought two gunboats at the broken lane that it did not have to kill, in one variant for twenty minutes. It now follows its friends, as the guides say.
- **Mission 10 to 11:** the offer of mission 11 is made in the room behind the dock of the Osiris, and no door leads back to it. Who left within the first tenth of a second never got it.
- **Missions 11 and 12:** see "Flights won with it" in [formate/missions-m08-m13.md](formate/missions-m08-m13.md).

## In the game

`freelancer -story <mission>` starts a new game and lets the same pilot (`pilot/`) play it in the window, to the success of that mission (`M13` for the whole story; a name that is no mission is refused with the list of them). It prints a line `mission <name>: success` or `FAILED` for each, `story: success` or `story: FAILED` at the end, and exits (code 0 or 1). `-timefactor <n>` is the most it may run faster than real time. In the window nothing typed or clicked is heard, closing it ends the run, and the player's save and ini are left alone. The launcher has it as "Story plays itself up to" (page Workshop); `tools/prove.py` runs it in the installed game.

## As a video

`freelancer -data <game folder> -showcase-record <file.mp4> [-showcase-speed <n>] [-showcase-nomusic]` films `-story` (without it the whole story, to `M13`). The window stays hidden and no sound device is opened: the engine draws 1920x1080 and mixes the sound of each of the 60 pictures a second itself; `ffmpeg` in `PATH` writes H.264 and AAC, tagged BT.709. The current mission and objective stand at the top right. The pictures follow the game time the voyage reports after every tick (`Voyage::on_time`), so the flight is the one `-story` flies without a video, line for line in its log.

`-showcase-speed <n>` puts n game seconds into a second of video. The whole story takes 37,700 to 46,710 s of game time, so under an hour of video needs about 13. Above 1 the sound cannot keep up: a radio line or a line of a cut scene is heard to its end and those that come meanwhile are left out, and a sound that is already playing does not start a second time (`Mixer::run_ahead`). `-showcase-nomusic` sets the music volume to 0; in the game's data every piece of music is of `type = music`. The launcher has the three on the page Workshop.

On macOS and Linux Ctrl+C or `kill` (SIGINT, SIGTERM) ends a recording early: the program closes the video, which then holds everything up to that moment, and exits with code 130 or 143. `-story` in the window and the game itself end on them in the same way.

## Running it

It needs the game data, no window, no sound and about six minutes (six variants side by side on a Mac with 18 cores).

```sh
sh tools/build-mac.sh
FREELANCER_LATE=0 FREELANCER_BACKGROUND=1 SDL_AUDIODRIVER=dummy .local/bin-mac/freelancer_test <game folder> data_playthrough
```

| Variable | Effect |
|---|---|
| `FREELANCER_LATE=<n>` | another variant, see above |
| `FREELANCER_HESITATE=<n>` | no new order for n tenths of a second at each new objective in space; for flights of a single mission, where `FREELANCER_LATE` can give the same flight again |
| `FREELANCER_PLAY_FOLDER=<folder>` | keeps the state at the start of each mission there |
| `FREELANCER_PLAY_FROM=M07`, `FREELANCER_PLAY_TO=M09` | flies only this part, from a kept state; without `FREELANCER_PLAY_FOLDER` from the ship and money of `-mission` |
| `FREELANCER_TRACE=<n>` | writes the player's ship (kits, speed, throttle) and all others every n tenths of a second |

### Testing a change of the pilot

A flight that passes says little: a lost ship or a mission that ran out of time loads the save and flies again. What counts is how often the first try succeeds, over several variants. `tools/variants.py` measures that, with four flights at a time at low priority:

```sh
uv run --no-project python -I tools/variants.py data_story_m12_flown --first-try
```

From small to large, and only go on when the step before is good:

1. The mission alone with `--first-try`, 8 variants. Such a flight ends as soon as its first try is decided.
2. If it is worse, read one trace of a lost flight (`--variants 6 --env FREELANCER_TRACE=10`) before changing another number.
3. The mission from a kept state of a whole run (`FREELANCER_PLAY_FROM`, `FREELANCER_PLAY_TO`), in full. Kept states of different variants can give the same flights; one of each kind is enough.
4. The whole story with `FREELANCER_LATE` 0 to 5, once, at the end.

A state loaded at the start of a mission does not fly exactly like the whole run, because the ships are numbered anew. A fault found in the whole run is therefore repeated in the whole run.

The table above is from macOS. On Windows (build for XP, v141_xp) the variants 0 to 5 were flown on 2026-12-23 with the code of 8f9f41a: all six reached the success of mission 13, losing 3 to 15 ships each. The flights differ from the ones on macOS.

With the jobs between the missions (FRL-5958), variants 0 to 5 were flown on Windows on 2026-12-23: all six reached the success of mission 13 in 31,405 to 36,984 s of game time, with 18 to 25 jobs, 2 to 12 ships lost and 1 or 2 saved games loaded each.

M05 and M08 flown alone (`data_story_m05_flown`, `data_story_m08_flown`) start in the ship of a new game, which is weaker than the one the whole run has there. Two things keep them from depending on luck (FRL-6072, flown on Windows on 2026-12-24 with `FREELANCER_HESITATE` 0 to 11, all passed): at Baxter Station (M05) the gunboat is sunk first, and at the Yukawa yard (M08) the ship takes the platforms on once at most three fighters are left, because the allies may never fire at them.

Since the armour of the solars counts (FRL-6071, 2026-12-24) a platform of the Yukawa yard has 23,082 hull instead of 1603, and the first ship does not win M08 any more: 12 of 12 flights lost, also when it took the platforms on at once. `data_story_m08_flown` now flies the Hawk, as the whole run does.

M07 and M09 flown alone lost some variants on 2026-12-25 (FRL-6321: `FREELANCER_HESITATE` 2 and 4, and 3), the same before and after the paid hull repair. Two habits of the pilot were the cause. In M07 it took on the fighters at the Tau-23 lane without a single shield battery left, and every load of the save ended the same way. In M09 it drew back to recharge while it was at the generators, although the reinforcements come again and again and follow. After the fix both win with `FREELANCER_HESITATE` 0 to 11, and `data_playthrough` with `FREELANCER_LATE` 0 to 5 reaches the end in all six, losing 6 to 20 ships (6 to 21 before, Windows, 2026-12-27).

M12 passed in all variants only because the pilot loaded the save when the lair ran out of time (FRL-6339): 6 of 12 flights of `data_story_m12_flown` got through at the first try. The nomads around a generator are a guard that stays until the player comes, so waiting for the wing to thin them out did not help. The pilot now draws them away in passes on the cruise engine, on which nobody hits it (`pilot/siege_m12.cpp`), and no longer turns round to fight in front of the airlock. On macOS on 2026-12-28, M12 from two kept states with `FREELANCER_HESITATE` 0 to 11 took 635 s on average and lost one ship in 24 flights; before, from four kept states, 1306 s and 20 ships in 24 flights. `data_playthrough` with `FREELANCER_LATE` 0 to 5 reaches the end in all six, M12 in 642 s on average (833 s before).

M09 could be lost again and again at the generators (FRL-7028): with `FREELANCER_HESITATE=1`, `freelancer -story M13` lost 17 ships there and ran out of time. The trace showed full throttle, the nose on the way and a speed that fell to nothing: on the way out from the first generator the ship pressed against the hull of the arch, and the reinforcements shot 26 kits out of it. The pilot now flies round such walls (`Autopilot::round_the_walls`), opens fire from 1000 m instead of 800 m, and no longer closes the throttle to turn while it draws back or flies to the arch. M09 alone from the kit of `-mission`, `FREELANCER_HESITATE` 0 to 7 on macOS on 2026-12-29: 29 ships lost before, 2 in eight flights after (0 to 5, 7 and 10). `-story M13` with 0 to 5 and `data_playthrough` reach the end, losing 0 to 6 ships in M09. Three things made it worse: flying in without the thruster, shooting down the reinforcements (the fight leads into the cruisers), and holding the throttle open whenever the cruise engine charges (M05 was lost).

With kits and batteries that run out (FRL-5965), variants 0 to 5 were flown on Windows on 2026-12-24: all six reached the success of mission 13 in 37,700 to 46,710 s of game time, with 34 to 48 jobs, 10 to 39 ships lost and 1 or 2 saved games loaded each. `freelancer -story M13` got through as well. The way is longer mostly because a side job now costs kits, so about twice as many are needed. The pilot had to learn three things: to back off when an ordered flight stands against a hull, to draw back and recharge during the escort of mission 13, and to spend little on side jobs.

M13 could be lost at the nomad battleship over Toledo for ever (FRL-6732): with the code of 7b8d746 and `FREELANCER_LATE=4`, `data_playthrough` lost 82 ships there in a row. The trace showed the pilot leaving the cruise engine 900 m before the hollow under the battleship and creeping in at 80 m/s for eleven seconds, under the fire of every turret. With the batteries used up in the fight before, all 29 repair kits were gone in four seconds. It now stays on the cruise engine until 200 m before the hollow. That run with only this change loses no ship in M13. On macOS on 2026-12-29, M13 from a kept state with `FREELANCER_HESITATE` 0 to 7 leaves the battleship with 22 to 29 kits (0 to 20 before) and 0 to 11 lose no ship; before, variant 0 lost two. `data_playthrough` with `FREELANCER_LATE` 0 to 5 reaches the end in all six without a ship lost in M13. Coming in from below was tried and is worse: 82 ships lost in eight flights.
