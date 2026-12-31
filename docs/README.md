# Index

The documentation of re-freelancer, an unofficial fan-made engine for Freelancer.

| File | What it is for |
|---|---|
| [spieldaten.md](spieldaten.md) | game data: tested edition, unpacking, inventory |
| [formate.md](formate.md) | data formats: proven and open. Parts: [files](formate/files.md), [sound](formate/sound.md), [bases](formate/bases.md), [effects](formate/effects.md), [combat](formate/combat.md), [space](formate/space.md), [missions](formate/missions.md), [M03 to M07](formate/missions-m03-m07.md), [M08 to M13](formate/missions-m08-m13.md), [jobs](formate/jobs.md) |
| [quellen.md](quellen.md) | existing work by others and its licenses |
| [original.md](original.md) | the original program: private Ghidra repository and findings |
| [original-population.md](original-population.md) | how the original populates space: creation, zones, patrols, refused docking, attack on sight, with addresses |
| [loesungsweg.md](loesungsweg.md) | the way through all 13 story missions: goals, order, traps, known faults of the original, with evidence |
| [durchspielen.md](durchspielen.md) | the whole story flown in one run by the test pilot: route, ships, money, variants, what is simpler than in the original |
| [architecture.md](architecture.md) | layers and data flow |
| [macos.md](macos.md) | native macOS build: build, run, test, known gaps |
| [benchmark.md](benchmark.md) | Windows XP frame and load benchmark |
| [linux.md](linux.md) | native Linux build: build, start, what is tested |
| [web.md](web.md) | exploration of a web build: what ran in a browser, what is missing, recommended steps |
| [installer.md](installer.md) | setup: procedure, game folder, test switches, release |
| [manual.md](manual.md) | setup, launcher, keys, command line |
| [testing.md](testing.md) | how to help without writing code |
| [building.md](building.md) | tools, tests, folders |
| [progress.md](progress.md) | how far the engine is, feature by feature |

Besides the game itself, the project covers setup, CI, icon, `progress/features.txt` with a progress curve, and a macOS build through `anvil::sdl`. Multiplayer is planned (FRL-8873): free flight together, found through the same lobby server as our other games. Nothing of it is built yet.

## Open points

- **The original as oracle:** the disc ships a copy protection driver (`SECDRV.SYS`, `DRVMGT.DLL`). As far as is generally known, Windows 10 and 11 no longer load it; not checked here. A comparison with the original then needs an XP test computer.
- **Fonts:** the target folder of the original installer is unchecked ([spieldaten.md](spieldaten.md)).
- **macOS:** builds and tests natively. Draws with Metal, plays the films through the FFmpeg libraries of the system ([macos.md](macos.md)).
- **XP:** the exe is checked statically (`tools/xp_check.py`), it has not run on an XP test computer.
- **Flight:** cruise and trade lane speed are assumptions. Clouds of the nebulae and asteroid billboards are missing. You cannot look around in the cockpit view, the map only knows the system you are in ([formate.md](formate.md)).
