# The whole story in one run

The test case `data_playthrough` (`tests/test_playthrough.cpp`) starts a new game and flies all 13 missions of the campaign in it, to the success of the last one. One game, one ship at a time, one purse. The way through each mission is in [loesungsweg.md](loesungsweg.md), what the engine does with the mission files in [formate.md](formate.md).

## What counts as proof

- Only a run from the new game to the end counts. Runs over a part (see "Running it") are for working on that part.
- **Helps: 0.** The pilot sets no state, no money, no hull and no place, and skips nothing. It flies, shoots, docks, talks, trades and buys through the same orders and keys a player has. The game is stepped without a window and faster than real time, with the same simulation.
- **What it knows:** it reads positions, hull and the name of the current objective from the game instead of from the picture. The plans in `tests/test_story_m*.cpp` hold what a player learns from a guide: which target first, when to draw back, the way through the caves of mission 12.
- **Saved games:** a failed mission, or one that cannot be won any more, is answered as a player would, by loading the last save. The pilot does it through `Voyage::load` with the text of the save file, not through the menu. Loads are counted below.

## Results

Six variants, flown on 2026-12-23 on macOS with one build, all six from the new game to the success of mission 13. Seconds of game time, in brackets the ships lost:

| `FREELANCER_LATE` | 0 | 1 | 2 | 3 | 4 | 5 |
|---|---|---|---|---|---|---|
| M01a | 626 | 626 | 626 | 626 | 626 | 626 |
| M01b | 1057 | 1031 | 997 | 1035 | 1030 | 1228 |
| M02 | 1828 | 2392 | 1813 | 1792 | 1783 | 1783 |
| M03 | 2350 (1) | 2134 | 2122 | 2176 | 2288 (1) | 2173 |
| M04 | 1797 | 1842 | 1843 | 1835 | 1851 | 1848 |
| M05 | 1983 | 1970 | 2020 | 1996 | 1989 | 1967 |
| M06 | 1753 | 1757 | 1772 | 1775 | 1805 | 1753 |
| M07 | 2101 | 2042 | 2055 | 2089 | 2048 | 2074 |
| trade before M08 | 9324 | 9324 | 9324 | 9324 | 9324 | 9324 |
| M08 | 1301 | 1431 | 1284 | 1343 | 1384 | 1421 |
| M09 | 950 (1) | 1790 (4) | 1251 (2) | 3568 (11) | 3980 (12) | 2686 (6) |
| M10 | 1837 | 1869 | 1851 | 1827 | 1826 | 1881 |
| M11 | 1637 | 1556 | 1641 | 1573 | 1574 | 1617 |
| M12 | 626 | 576 | 950 (1) | 573 | 604 | 604 |
| M13 | 1207 | 1296 | 1369 | 1183 | 1329 | 1191 |
| **whole way** | 30378 | 31637 | 30917 | 32715 | 33440 | 32176 |
| ships lost | 2 | 4 | 3 | 11 | 13 | 6 |
| saves loaded | 0 | 1 | 0 | 0 | 0 | 0 |
| helps | 0 | 0 | 0 | 0 | 0 | 0 |

Mission 9 costs the most ships, up to twelve. The load in variant 1 is a failed mission 2.

A ship lost means that the engine put the player back to the last save point of the mission by itself. `FREELANCER_LATE` delays the first order in space of each mission by that many tenths of a second. All later fights then go differently, which is what makes several variants worth flying.

## Ships and money

| Before | Where | Ship and guns | Paid with |
|---|---|---|---|
| M01a | | the starting ship | |
| M03 | Battleship Missouri (`Li01_03_base`) | Defender (`le_package`), `li_gun02_mark03` as far as the money goes: two places stay empty | pay of M01a to M02, 11,000 credits |
| M08 | Kyushu (`Ku03_01_base`) | Hawk (`bhe_package`), six `ku_gun01_mark01`, thruster `ge_s_thruster_03` | pay up to M07 and six trips with sidearms |
| M11 | Osiris (`Li04_06_base`) | Anubis (`oe_package`), `fc_or_gun02_mark02` | the old ship |

**The trade before mission 8:** sidearms from New Tokyo (`Ku01_01_base`, 630 credits) to the Battleship Matsumoto (`Ku05_01_base`, 1,120 credits). One trip pays for the ship, which has the larger hold, five more for its guns: about 9,300 s of game time. The original asks for money at this point as well: it offers the next mission only to a player who is worth enough ([original.md](original.md)).

**The thruster matters:** the Hawk without it lost mission 9 in six of six flights, with it won six of six.

## Where it is simpler than the original

These are gaps of the engine, not helps of the pilot. They make the way easier than it was in 2003:

- The next mission is offered at once. The original waits until the player is worth enough.
- Dealers take the old ship at its full value.
- Nanobots and shield batteries are filled up for free at every base and after a loss, up to the number the player bought.
- There is one save file, written at the save points of the missions. A save in mission 12 made late can be a dead end, because the countdown of the jump hole goes on after loading.
- After the last mission free play begins without the credits.

## What stood in the way

Found by flying the missions one after another. Most of it stays hidden when each mission is flown by itself:

- **Counters without a room:** on many bases the dealer stands on the deck or in the bar. They could not be reached (`Visit::place`).
- **The rank** stayed at 0, so no dealer sold a better ship. The story now raises it as the original does.
- **Loading** a save made on a base that is not where the mission starts, or in another system.
- **Hulls:** shots hit a ball around a cruiser or a station instead of its hull.
- **Mission 7:** the pilot fought two gunboats at the broken lane that it did not have to kill, in one variant for twenty minutes. It now follows its friends, as the guides say.
- **Mission 10 to 11:** the offer of mission 11 is made in the room behind the dock of the Osiris, and no door leads back to it. Who left within the first tenth of a second never got it.
- **Missions 11 and 12:** see "Flights won with it" in [formate.md](formate.md).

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
| `FREELANCER_PLAY_FROM=M07`, `FREELANCER_PLAY_TO=M09` | flies only this part, from a kept state |
| `FREELANCER_TRACE=<n>` | writes all ships every n tenths of a second |

A state loaded at the start of a mission does not fly exactly like the whole run, because the ships are numbered anew. A fault found in the whole run is therefore repeated in the whole run.

All variants were flown on macOS. On Windows the run has not been made.
