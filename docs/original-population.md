# How the original populates space

The ships that fly through a system without a mission having placed them, and how they and the bases treat the player. Read in the private Ghidra repository like the findings in [original.md](original.md), written down in words. `content.dll` creates and steers these ships, `common.dll` lets them choose targets.

"Read from the code" means exactly that: nothing here was measured in the running original. Numbers from data files are from the tested edition ([spieldaten.md](spieldaten.md)), the lines of the zones are counted over all systems. "Tick" is the population's own beat of 3 s.

## Beat and occasions

| What | Where | Status |
|---|---|---|
| Two controllers do the work: the random population with a beat of 3 s and the space controller with a beat of 1 s, which also clears ships away. The first beat comes at a random moment | `content.dll` `0x06f5a550`, `0x06f5cd10`; `server.dll` `0x06d44030` | read from the code |
| Every tick looks at each player's ship that is not in a trade lane and creates at most one group for it | `content.dll` `0x06f5b4e0`, `0x06f5b690` | read from the code |
| Three occasions fill the surroundings at once instead: launching from a base, arriving in a system, and leaving a trade lane (around a point 1,200 m past the last ring) | `content.dll` `0x06f5c3f0`, `0x06f5ac10`, `0x06f5aee0`; `server.dll` `0x06cefb20`, `0x06cef600` | read from the code |

## 1. Where ships appear and when they vanish

| What | Where | Status |
|---|---|---|
| `zone_creation_distance` is no distance to the player: the chosen place may lie at most that far outside the zone. 0 = inside the zone, -1 = not checked, 1,500 m without the line. All 57 formations of the game that name it say 0 | `content.dll` `0x06f64800`, reader `0x06ef5ca0`, default `0x06ef5b50` | read from the code and the data |
| `arrival` lists the ways to appear. One of the allowed ones is drawn, and if it finds no place the next: `tradelane`, `object_docking_ring`, `object_jump_gate`, `object_station`, `object_capital`, `cruise`, `buzz`. `all` = all of them, `object_all` = the four `object_` ones, a minus in front takes one away | `content.dll` `0x06ef6360`, `0x06f65f10` | read from the code |
| `cruise`, on a tick: 2,500 to 2,550 m from a point ahead of the player, never closer than 2,500 m to any player. On a fill: 100 to 1,875 m away | `content.dll` `0x06f64800` | read from the code |
| `cruise` with `patrol_path`: a point on the path near the player, looked for in steps of 200 m, up to 15 in each direction; at least 2,500 m from every player on a tick, 200 m on a fill | `content.dll` `0x06f64800`, `0x06f61800` | read from the code |
| In both cases no other object may be within 200 m of the place | `content.dll` `0x06f64800` | read from the code |
| `object_...`: out of an object of that kind where the faction may dock, at least 3,500 m from the player on a tick, at most 3,500 m on a fill. `tradelane`: out of a ring at least 3,750 m away, not on a fill unless the behaviour is `patrol_path` | `content.dll` `0x06f65900`, `0x06f65d20`, `0x06f65f10` | read from the code |
| `buzz`: ahead of a flying player | `content.dll` `0x06f64fc0` | assumption: only skimmed, distances not worked out |
| There is no fixed distance at which a ship vanishes. Each has a life time in seconds that only runs out while nobody is near: it starts at 2 x `longevity` (24 without the line, 50 in two formations), so 48 s. In single player the first ship of a group made by a fill starts with 76 s. -1 = never | `content.dll` `0x06ef4780`, `0x06ef4eb0`, `0x06f73fa0` | read from the code |
| Near means: within 2,500 m of a player, or in single player within 4,000 m ahead of him (35 degrees around the direction his ship points in, not the camera). A ship in a trade lane always counts as near. For a player in a trade lane the ships near the line between his two rings (2,500 m) and near the ring (4,000 m) count. Near a player the life time goes back up to `longevity` if it is below | `content.dll` `0x06f73bf0`, `0x06f72dd0`, `0x06f672d0`, `0x06f73130`, `0x06f73210` | read from the code |
| Otherwise it loses per second 1 + 0.01 x (distance - 2,500 m), at most 15. A life time of 24 s lasts 24 s just beyond 2,500 m and 1.6 s from 3,900 m on | `content.dll` `0x06f73bf0` | read from the code |
| At 0 the ship is deleted without an explosion. A formation shares the clock of its leader and goes as a whole. In single player it stays while the player targets one of its ships, and always while a player is part of the formation | `content.dll` `0x06f73fa0`, `0x06f34670` | read from the code |
| When the last player leaves a system, everything in it is deleted | `content.dll` `0x06f72a80` | read from the code |

## 2. density, repop_time, relief_time, max_battle_size

| What | Where | Status |
|---|---|---|
| `density` is the number of ships around the player up to which the zone creates more, not a number per volume. Counted are all computer ships within 3,750 m, in multiplayer within 9,200 m. A second test for ships ahead of the player reaches 3,750 m as well and so adds nothing | `content.dll` `0x06f67440`, values `0x06fcf300`, `0x06fcf2f8`, `0x06fcf2fc` | read from the code |
| `repop_time` gives a chance per tick: (`density` - ships there) / `repop_time`, 0 to 1. With one ship missing and 20 s that is 5 % every 3 s, about a minute on average; with `density = 3`, `repop_time = 90` (the most common values) and nobody there 3.3 %, about 90 s | `content.dll` `0x06ef9940` | read from the code, the averages are calculated |
| If the draw succeeds, one `encounter` line is chosen by weight. If it can create nothing, it is taken out and the next is drawn | `content.dll` `0x06ef95d0` | read from the code |
| A fill ignores `repop_time` as a chance: it creates groups up to the highest `density` at once. The zones share them, one with a shorter `repop_time` gets more | `content.dll` `0x06f5beb0`, `0x06f5bb40`, `0x06ef9a60` | read from the code |
| `max_battle_size`: while the player is in a fight, a group only comes if fewer ships than this have joined the fight so far. Those already destroyed still count, 0 means no reinforcement at all | `content.dll` `0x06ef54e0`, `0x06f47870` | read from the code |
| `relief_time`: so many seconds after the end of the fight nothing new comes. Who has not fought does not wait | `content.dll` `0x06ef54e0`, `0x06f47840` | read from the code |
| In the fight is every computer ship within 2,500 m with an attitude of -0.6 or less towards the player. The count starts again when none is left | `content.dll` `0x06f47590` | read from the code |
| `density_restriction = n, class`: a formation with that class only comes if the ships of the class around the player and its own `ship_by_class` lines of that class are together at most n | `content.dll` `0x06ef5a20` | read from the code |
| Without the lines: `density` 0, `repop_time` 10, `relief_time` 15, `max_battle_size` 0. A `repop_time` of 0 or less becomes 1, a negative one also sets `relief_time` to 0 | `content.dll` `0x06ef8f90`, reader `0x06ef9000` | read from the code |

## 3. Overlapping zones

| What | Where | Status |
|---|---|---|
| Of the zones the player is in, all those of a path count, and of the others only the one with the smallest radius. `sort` plays no part. A trade lane zone counts as radius 0, so it wins | `content.dll` `0x06f5b000` | read from the code |
| If one of these zones has `density = 0`, nothing at all is created, also not by the others | `content.dll` `0x06f5b000` | read from the code |
| The densities are not added. The limit is the highest `density` of the zones that count, one limit for all of them, and they are tried one after the other: the paths first, the other zone at a random place in this order. The first that creates something ends the tick | `content.dll` `0x06f5b690` | read from the code |
| `population_additive` says whether a zone may already create ships while the player is still outside: when he is within 2,000 m of it, or in single player when it lies ahead of his ship (35 degrees to each side) up to 4,000 m. Without the line it is true, 129 zones of the game say false | `content.dll` `0x06f5b000`, default `0x06ef8f90` | read from the code and the data |
| Such a neighbour raises the limit only if 0.6 x its `density` is above it. A zone ahead counts with 0.33 x its `density`, and its ships are placed around a point 5,000 m ahead | `content.dll` `0x06f5b690`, values `0x06fbbb38`, `0x06fbbb3c` | read from the code |

## 4. Formation, ship and pilot

| What | Where | Status |
|---|---|---|
| `encounter = file, difficulty, weight`, and each `faction = name, weight` below it belongs to it | `content.dll` `0x06ef9000` | read from the code |
| `[Creation] permutation = list, weight[, seconds]`: the list names formations of the file by their number from 0 up, in the order in which they are tried. One permutation is drawn by weight, again after the seconds, without them every time | `content.dll` `0x06ef3ef0`, `0x06ef52d0` | read from the code |
| Of the drawn permutation the first formation that can be created comes, then it ends. `*` behind a number: created first and without the test for `density_restriction`. Without `[Creation]` all formations are one permutation | `content.dll` `0x06ef54e0`, `0x06ef3ab0` | read from the code |
| `times_to_create` limits how often a formation comes, `allow_simultaneous_creation = no` lets it come only when its last one is gone | `content.dll` `0x06ef54e0` | read from the code |
| `ship_by_class = min, max, class`: a random number between both | `content.dll` `0x06ef4780` | read from the code |
| The difficulty N is a ship class: `diffN` is added to every `ship_by_class`. `shipclasses.ini` gives `diffN` the member `dN`, and the ships in `npcships.ini` carry `dN` in `npc_class` | `content.dll` `0x06ef39a0`, `0x06f58080` | read from the code and the data |
| Ship: at random among the `npc_ship` lines of the faction (`faction_prop.ini`) that match all wanted classes. If one `ship_by_class` finds none, the whole formation is not created, no neighbouring difficulty is taken | `content.dll` `0x06f35890`, `0x06f35640`, `0x06ef54e0` | read from the code |
| Pilot rank: not chosen by itself. The pilot is the `pilot` of the drawn `[NPCShipArch]`, so the difficulty chooses both together. `pilot_job` of the formation only replaces his job | `content.dll` `0x06f348f0`, `0x06f3dfd0` | read from the code |
| `level` of the ship does not count here: the chooser can compare it, but the population passes -1 for "any" | `content.dll` `0x06f35890`, call in `0x06ef54e0` | read from the code |
| Fourth value of `ship_by_class` (-1 in some files) | `content.dll` `0x06ef5ca0` stores it | not found: searched the functions that read the formation for the field, none uses it |

## 5. Behaviour

| What | Where | Status |
|---|---|---|
| Only the leader has a `behavior`, the others fly in formation. The 57 formations of the game use `patrol_path` (24), `trade` (18) and `wander` (15) | `content.dll` `0x06f07a80`, `0x06f05f00` | read from the code and the data |
| Path: all zones of a system with the same name in `path_label = name, number[, number]`, joined from number 1 up to the first gap. Its points are the ends of the cylinders, at a joint the middle between the two nearest ends | `content.dll` `0x06f37110`, `0x06f76380` | read from the code |
| If the first and the last point are less than 5,000 m apart, the path is a loop | `content.dll` `0x06f37110` | read from the code |
| Stations, gates and the like within 5,000 m of the path belong to it | `content.dll` `0x06f378c0` | read from the code |
| `patrol_path`: starts in a random direction and flies from point to point. Its goal is a random object of the path where the faction may dock, the second goal lies at least 5,000 m from the first | `content.dll` `0x06f37ea0`, `0x06f63cc0`, `0x06f725c0`, `0x06f0bfe0` | read from the code |
| At the goal it docks, stays 20 to 30 s, launches and flies to the other goal; on a path that is no loop it turns round | `content.dll` `0x06f0af40`, wait `0x06f06a50`, docking `0x06f06920`, launch `0x06f069c0` | read from the code |
| If the docking comes to nothing, it swaps the goals and flies on | `content.dll` `0x06f0af40` | read from the code |
| A patrol whose faction has contraband on its list scans ships within 2,500 m with an attitude of at least -0.6, each group once and by the scan chance of the faction or the pilot. It flies up to the ship, scans, demands the cargo and attacks on refusal | `content.dll` `0x06f0c3f0`, `0x06f0c6b0`, `0x06f0cbc0` | read from the code; that the list is the one of contraband is an assumption |
| `trade`: goal is an object of a trade path in flight direction. Off a path it is one within 20,000 m in half of the cases, else one anywhere in the system | `content.dll` `0x06f63cc0` | read from the code |
| It takes trade lanes on the way, docks at the goal, stays 20 to 30 s, launches and flies back to where it came from | `content.dll` `0x06f06fe0`, `0x06f077b0`, `0x06f07240`, `0x06f076c0` | read from the code |
| Traders carry goods that fit their origin and their goal | `content.dll` `0x06f36050` | assumption: which ship classes are left out is not clear |
| `wander`: again and again a random one of 16 points 1,500 to 3,000 m around the ship. The point has to be in the zone and the way to it free. It counts as reached at 500 m | `content.dll` `0x06f0b410`, `0x06f61430`, `0x06f60e10` | read from the code |
| If none fits, it waits 0.5 s and halves the distances. At the lower limit (100 m) it flies towards the middle of the zone and starts over | `content.dll` `0x06f0b410`, value `0x06fb8574` | read from the code |

## 6. Story missions and jobs of the board

| What | Where | Status |
|---|---|---|
| A story mission does not stop the population by itself. The script does: `Act_RandomPop = false` stands 73 times in the mission files, `= true` 5 times. Switched off, nothing new is created, neither on a tick nor on a fill | `content.dll` `0x06ecdb50`, `0x06f5a800`, `0x06f5c3f0`, flag `0x06fce769` | read from the code and the data |
| `Act_RandomPopSphere = x, y, z, radius, off`: nothing is created around a player inside this sphere, `on` removes the sphere. About 36 lines, radius 700 to 50,000 m | `content.dll` `0x06ecdc80`, `0x06f5a840`, `0x06f5aaf0`, test `0x06f616e0` | read from the code and the data |
| `Act_RpopAttClamp = true`: attitudes between ships of the population and players or mission ships are raised to at least -0.59, in both directions, so they do not attack each other. Done when a ship is created. While it is on, one more reaction of the space controller that lowers or raises a reputation is off, which one is not worked out | `content.dll` `0x06ece7a0`, `0x06f704a0`, `0x06f5a5d0`, value `0x06fd0e4c` | read from the code |
| `Act_RpopTLAttacksEnabled`: raids in trade lanes on or off. A raid is drawn when the player passes a ring: `tradelane_attack` percent, at most one draw in 180 s per lane, none while a ring is broken | `content.dll` `0x06ece7d0`, `0x06f782e0`, value `0x06fbbf90` | read from the code; who comes is not worked out |
| `Act_HostileClamp = true`: in single player no factions that stand at -0.6 or less with the player are created. The value is turned round when it is read, the flag means "hostile ones allowed" | `content.dll` `0x06ecafc0`, `0x06ecafe0`, `0x06f5a7b0`, `0x06ef54e0` | read from the code |
| When a story mission is accepted: clamp on, raids off, population unchanged | `content.dll` `0x06eba030` | assumption: the function is read, that it is the accepting is inferred from the message it shows and the mission it gives the player |
| When a story mission ends: clamp off, raids, population and hostile factions on, all spheres gone. A save keeps the states | `content.dll` `0x06eb8070`, `0x06ebabb0`, `0x06ebae10` | read from the code |
| Job of the board: a sphere of 10,000 m around the place of the mission stays empty and goes with the job. Everywhere else the population runs | `content.dll` `0x06f8c460`, `0x06f8a820`, value `0x06fbc2ec` | read from the code |
| On the way to a job, on launch from its base and on arrival in its system, the attitudes are clamped for a time and after the launch there are no raids. After the job the clamp stays for 120 s for players within 10,000 m | `content.dll` `0x06f4be60`, `0x06f4bf30`, `0x06f8bb80`, `0x06f49030` | read from the code; the length of the first time is not worked out |

## 7. Refused docking

| What | Where | Status |
|---|---|---|
| A base refuses when its attitude towards the ship is -0.6 or less. The same value holds for computer ships | `content.dll` `0x06f6c920`, `0x06f6cb90`, value `0x06fd1c84` | read from the code |
| Who sends the hostile answer: the request reaches the space controller, which decides and has the message of the base built with the base as the speaker. A base whose voice cannot say it stays silent, but refuses all the same | `content.dll` `0x06f5d560`, `0x06f6e110`, `0x06f6d820`, `0x06ee6e60`, `0x06ed72e0` | read from the code |
| The player also gets the message `nnv_dock_denied_destination_hostile` | `content.dll` `0x06f6c920` | read from the code |
| Order of the tests: locked by the story or a mission, then the attitude, then a free port | `content.dll` `0x06f6c920`, `0x06f6cf20`, `0x06f47d10`, `0x06f6c580` | read from the code |
| Answers: 0 hostile, 1 locked, 2 no port for this size of ship, 3 wait (all fitting ports taken, or the base moves), 4 granted, 5 failed | `content.dll` `0x06f6e110`, `0x06f6c580` | read from the code, the names are ours |
| Objects of the types 0x40, 0x400 and 0x800 let everybody through, whatever the attitude | `content.dll` `0x06f6c920` | read from the code; that these are jump gate, airlock gate and jump hole is an assumption |
| A trade lane ring does not ask for the attitude either, only for a locked lane | `content.dll` `0x06f6fcb0`, `0x06f47ee0` | read from the code |

## 8. Attack on sight

| What | Where | Status |
|---|---|---|
| Confirmed: a ship takes everything as a target that is within 5,000 m and towards which its attitude is -0.6 or less. Ships of the population use the same choice as all others | `common.dll` `0x062ed780`, called from `0x062d2b10`; values `0x063a0808`, `0x063a0810` | read from the code |
| A setting of the pilot shortens the 5,000 m to two thirds or one third | `common.dll` `0x062ed780` | read from the code; which line of the pilot file sets it is not worked out |
| If anybody in range is at -1.0, only those are candidates | `common.dll` `0x062ed780`, value `0x063a0804` | read from the code |
| The target of the leader goes first. The player is only a candidate while the ship may target players | `common.dll` `0x062ed780` | read from the code |
| Not under every order: some directives keep the ship from choosing a target | `common.dll` `0x062ed780` | assumption: which ones is not worked out |
| Refused docking, attack on sight, ships in the fight and the filter for hostile factions share the one limit, -0.6 or less | the places above | read from the code |

## What the engine does of it

`engine/game/population_choice.cpp` and `population.cpp`, since FRL-7489. Beat, zones, limit, chance, formation, ship, place, life time and `wander` follow the tables above. Different or left out:

| What | In the engine |
|---|---|
| Ships | only fighters, freighters and transports, at most 16 at once. A formation with a gunboat or a cruiser does not come |
| Fights | since FRL-7491: a wing is hostile to the player at a standing of -0.6 or less and to the wings its faction hates by `initialworld.ini`, looked at once a second. A hit by the player turns the whole wing for as long as it flies; that one hit is enough is an assumption. Only fighters go for somebody, at 2,500 m, and they let go at 4,000 m (original: 5,000 m) |
| `max_battle_size` | as above, but only among the ships of the population; the count starts again when nobody hostile is left within 2,500 m |
| Life time | the clock of a wing runs by its ship nearest to the player, not by the leader: a leading freighter does not stop to fight |
| Arrival | `cruise`, and outside a base for traders, whatever `arrival` says |
| `patrol_path` | flies from point to point and turns round at the end of the path. It does not dock |
| Refused docking (section 7) | since FRL-7492, for the player only: a base whose `reputation` faction stands at -0.6 or less refuses the order to dock and ends the autopilot's route. A line on the screen, no voice. Nobody is refused during a mission of the story, so that it cannot lock the player out (not how the original decides it). Ships of the population are not asked |
| `trade` | from one base of the system to another: a wing appears outside a base within 4 km of the player (at least 2,500 m away on a beat), takes a trade lane where that is faster and vanishes into the other base. The goal lies within 20 km in half of the cases, else it is any base, and every base takes every trader. No leg leads through a planet or a sun. It does not wait there and fly back. Without two such bases a wing on a path flies it like a patrol and one without a path does not come |
| Missions and jobs | nobody comes at all, `Act_RandomPop` and its relatives are not read |
| `relief_time`, `density_restriction`, `times_to_create`, `allow_simultaneous_creation`, `zone_creation_distance` | not used, a place always lies inside the zone |
| Player in a trade lane | nobody new comes; nobody else counts as near for the line between the rings; a ship in a lane itself never ages |

Assumed, because it is not worked out: "ahead of the player" on a tick is where he is in 5 s, a wing on a path uses the cruise engine and a wandering one does not, and a new ship comes at 80 m/s.

## Open

- Nothing was compared with the running original: times between two groups, distances and turning back at the end of a path can be measured in footage.
- `buzz` in detail, the ships of a raid in a trade lane, the goods of the traders, the fourth value of `ship_by_class`.
- What happens when the goal of a patrol or a trader is a jump gate: the order is the same docking order, whether the ship is gone afterwards was not followed.
