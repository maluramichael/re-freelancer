# Random missions of the job board

Read by `data/jobs`, played by `game/job_offer` and `game/job` (FRL-5752). Addresses of the original's code are in [original.md](../original.md).

- `MISSIONS/mbases.ini`: `[MVendor] num_offers = min, max` per base; `[BaseFaction]` with `mission_type = DestroyMission, difficulty from, to, weight` offers jobs.
- `MISSIONS/RankDiff.ini`: the difficulty that suits the player, by how far the story is. The step between M06 and M07 is missing in the file, the last value (38.98) is for after the story.
- `RANDOMMISSIONS/Diff2Money.ini` (difficulty to pay, straight lines between the points) and `NpcRankToDiff.ini` (per rank the difficulty of 1, 2, 3 ... ships).
- `RANDOMMISSIONS/VignetteParams.ini`: a tree from node 2. Decision nodes: first child yes, second no. Nodes limit by `Offer_group`, `Hostile_group`, `difficulty` and `allowable_zone_types`; `implemented = false` is out. `branch` only sorts by client.
- Texts: `offer_text`, `objective_text`, `Reward_text` and `Failure_text` are `[append | replace,] [singular | plural,] ids, arguments ...`. Placeholders `%F0v4` mean: first faction, form 4. The names stand in tables, one per grammatical form: factions 328680 + 100 * form, solars 329680 + 100 * form, loot 330680 + 100 * form, zones 331680 + 200 * form.
- `KillableSolars.ini`, `SolarFormations.ini`, `VignetteCriticalLoot.ini`: stations and platforms by faction and difficulty, where they stand, and the cargo of a target.
- Places: `[zone]` with `vignette_type` (`open`, `field`, `exclusion`) in the system files, `mission_type` says whether lawful or unlawful enemies may be there.
- Leaving the fight: 2,500 m from the waypoint, from the official guide (G in [quellen.md](../quellen.md)). Its table of pay by level agrees with ours (level 2: about 2,600).
- Assumed: 60 seconds to come back, enemies appear from 5,000 m, the hostile faction and the zone, and that cargo to be destroyed may also be taken on board. The number of the map square uses 34 km per square divided by `NavMapScale`.
- The turrets of the stations and platforms fire, with a pilot that suits the difficulty ([original.md](../original.md), "Turrets of a station"). Limits: reinforcements come once, jobs lie in the system of their base, and patrons in the bar offer none.

**Between two missions** that wait for money, the save names no mission and has `worth_due` in `[Story]`, the worth the next one waits for. **After M13** the story ends: the standings stay as the `SetRep` lines of its last triggers set them, the save has no mission any more. A new game starts with the standings of the `house` lines of `EXE/NewPlayer.FL`; in a save, `house = standing, faction` in `[Player]` holds them, `job = hex` the job taken. A job goes on at its way to the waypoint after a load, or on the way back if the cargo was on board.
