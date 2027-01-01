<div align="center">

<img src="docs/images/banner.jpg" alt="Freelancer, unofficial fan-made engine written in C++" width="100%">

# re-freelancer

<!-- links:start -->
[![Support me on Ko-fi](https://malura.de/assets/badge/kofi.svg)](https://malura.de/go/kofi?ref=re-freelancer) [![Check out my page](https://malura.de/assets/badge/malura.svg)](https://malura.de/go/site?ref=re-freelancer) [![Join the Discord](https://malura.de/assets/badge/discord.svg)](https://malura.de/go/discord?ref=re-freelancer)
<!-- links:end -->
[![License: Apache-2.0](https://img.shields.io/badge/license-Apache--2.0-blue.svg)](LICENSE)

**An unofficial fan-made engine for Freelancer (2003), open source and written from scratch in C++.**

Built by fans of the game, with no connection to the original developers or publishers.

Trade, fight and fly the story of Edison Trent through the Sirius sector.<br>
Bring your own copy of the game, the engine does the rest.

**[Download](https://github.com/maluramichael/re-freelancer/releases/latest)** · [Manual](docs/manual.md) · [Help test](docs/testing.md) · [Build it](docs/building.md) · [Progress](docs/progress.md) · [Roadmap](https://github.com/maluramichael/re-games) · [All our games](https://games.devnetik.de)

</div>

> [!NOTE]
> **This is an unofficial fan project.** It is not affiliated with or endorsed by the original developers or publishers. All game names and trademarks belong to their owners.
>
> The engine is new C++ code, written from scratch. This repository contains no game files: the engine reads your own copy of the game.

> [!WARNING]
> **Brand new and barely tested.** We are pushing hard to get this playable, so expect bugs, crashes and things that feel wrong.
>
> **How far can you play?** Probably the whole story, missions 1 to 13. Our test pilot gets through all of them, but missions 3, 4 and 8 to 13 are still really hard for a human. Multiplayer is planned, but not in yet.
>
> **Testers and helpers wanted.** Do you remember how Freelancer felt? Play a mission next to the original and tell us what is off: the handling of the ship, speeds, shields and damage, enemies, prices, or the texts and speech in your language. You need your copy of the game, no code. [How to help with testing](docs/testing.md), or come and say hi on [Discord](https://malura.de/go/discord?ref=re-freelancer).

## What you get

- **The story, missions 1 to 13**, with its radio talk, cut scenes and credits, and free play afterwards.
- **Flight and combat**: mouse and keyboard, chase camera or cockpit, guns, beams, missiles, mines, computer pilots, loot and a tractor beam, standing with the factions.
- **Life in space**: patrols, and traders in the trade lanes. Factions fight on sight, and hostile bases refuse you.
- **All star systems**: planets and stations, docking, trade lanes, jump gates and jump holes, asteroid fields, nebulae and a system map.
- **Bases**: rooms with their people, rumors in the bar, the job board, commodity trade, dealers for equipment and ships.
- **Modern screens**: high resolutions, widescreen, windowed or fullscreen.
- **A launcher** with a control for every setting, on Windows, macOS and Linux. No admin rights needed.

## Status

<!-- status:start -->
**103 of 105 known features tested.** As of 31 Dec 2026, details in [docs/progress.md](docs/progress.md).

<p align="center">
<picture>
<source media="(prefers-color-scheme: dark)" srcset="docs/progress-dark.svg">
<img src="docs/progress.svg" alt="103 of 105 known features tested" width="100%">
</picture>
</p>
<!-- status:end -->

Take these numbers with a grain of salt. "Known" is our own list of what the game can do, and we have surely missed things. "Tested" means an automated test passes, not that it feels like the original. Found something that is not on the list? Tell us.

Still missing: multiplayer and joystick support. Trade lane and cruise speeds are estimates. The test pilot only gives the orders a player has ([how it flies the campaign](docs/durchspielen.md)).

## Your ideas wanted

This is our own engine, so we can build whatever we want. Tell us what you would love to see, on [Discord](https://malura.de/go/discord?ref=re-freelancer) or as an [issue](https://github.com/maluramichael/re-freelancer/issues/new/choose). No idea is too weird.

The goal: as close to the original as we can get, with cool extras you can switch on if you like, and everything open to extend. What we are aiming for:

- **Mods**: change and extend the game without touching the engine.
- **Modern systems**: today's screens, controls and hardware.
- **Quality of life**: the small things you always missed back then.
- **Runs everywhere**: from Windows XP up to current Windows, plus Linux and macOS.

## Screenshots

<!-- gallery:start -->
<table>
<tr>
<td width="50%"><img src="docs/images/convoy.jpg" alt="Story mission 1: pirates attack the convoy"><br>Story mission 1: pirates attack the convoy</td>
<td width="50%"><img src="docs/images/fight.jpg" alt="Guns against a pirate fighter between wrecks"><br>Guns against a pirate fighter between wrecks</td>
</tr>
<tr>
<td width="50%"><img src="docs/images/trader.jpg" alt="Commodity trade on a base"><br>Commodity trade on a base</td>
<td width="50%"><img src="docs/images/bar.jpg" alt="A bar with its guests"><br>A bar with its guests</td>
</tr>
<tr>
<td width="50%"><img src="docs/images/map.jpg" alt="The map of a system, a target chosen on it"><br>The map of a system, a target chosen on it</td>
<td width="50%"><img src="docs/images/trade-lane.jpg" alt="The autopilot in a trade lane"><br>The autopilot in a trade lane</td>
</tr>
</table>
<!-- gallery:end -->

The pictures are drawn by this engine from the original game data.

## Get started

1. Download `re-freelancer-setup.exe` from the [latest release](https://github.com/maluramichael/re-freelancer/releases/latest).
2. Point it to your installed copy of Freelancer.
3. Start the launcher and press Play.

Without an installer: unpack `re-freelancer-<version>-portable.zip` anywhere, start `re-freelancer-launcher.exe`, choose the game folder and press Play. To remove it, delete the folder. The zip is in releases made from now on.

On Linux and the Steam Deck, without Proton: unpack `re-freelancer-linux-x86_64.tar.gz` to a folder you may write to, start `./re-freelancer-launcher`, choose the folder of your copy of the game (it may lie anywhere, for example the one Proton installed) and press Play. In Steam, add the launcher with "Add a Non-Steam Game". The archive is in releases made from now on, what it needs from the system is in [docs/linux.md](docs/linux.md). It has not been tried on a visible desktop.

For macOS there is no download yet, you build it yourself ([macOS](docs/macos.md)).

The download is made for Windows XP and later and works on 64 bit Windows 10 and Windows 11; an XP machine has not been tried yet. Only the German version 1.0 of the game has been tested. The source is often ahead of the latest release.

Your saved games (folder `saves`, the automatic one is `autosave.fl`) and settings (`freelancer.ini`) lie beside the program, for an installed game in `%LOCALAPPDATA%\Programs\re-freelancer`. If that folder cannot be written, they go to `%APPDATA%\re-freelancer`.

Something wrong? Report it with the [issue forms](https://github.com/maluramichael/re-freelancer/issues/new/choose), [how to help with testing](docs/testing.md) says what we need. Everything else is in the [manual](docs/manual.md).

## Documentation

| Document | What is in it |
|---|---|
| [Manual](docs/manual.md) | setup, launcher, keys, command line |
| [Testing](docs/testing.md) | how to help without writing code |
| [Building](docs/building.md) | tools, tests, folders |
| [Architecture](docs/architecture.md), [macOS](docs/macos.md), [Linux](docs/linux.md) | how the engine is built, the Mac and the Linux build |
| [Campaign](docs/loesungsweg.md), [The original](docs/original.md) | the way through the story, what was read from the original programs |
| [Formats](docs/formate.md), [Game data](docs/spieldaten.md) | file formats, unpacking |
| [Sources](docs/quellen.md) | other projects and their licenses |
| [Index](docs/README.md) | every document, one line each |

## Contributors

Playing a mission and writing down what is off counts as much as code. Everyone who helps gets a place here.

AI tools are welcome, for code, texts and research. The same rules hold as without them: you have run it, you can explain it, and the code is written for this engine, not pasted from a decompiler.

<!-- contributors: one <td> per person, GitHub login and what they did (code, testing, translation, research). Ask first. -->
<table>
<tr>
<td align="center"><a href="https://github.com/maluramichael"><img src="https://github.com/maluramichael.png?size=96" width="72" height="72" alt="maluramichael"><br><sub><b>maluramichael</b></sub></a><br><sub>code</sub></td>
<td align="center"><a href="docs/testing.md"><b>You?</b></a><br><sub>testing, code,<br>translation</sub></td>
</tr>
</table>

## More games

Freelancer is one of the classics we write fan engines for. You can find all of them on [games.devnetik.de](https://games.devnetik.de). The [roadmap](https://github.com/maluramichael/re-games) shows what works in which game and what is planned.

## Legal

This repository contains no code from the original programs and no game files; the banner, the launcher pictures and the screenshots show artwork of the original game, which belongs to its rights holders. Freelancer is a trademark of its rights holders. This project is not affiliated with or endorsed by them.

Format knowledge comes from the community, above all from Librelancer, see [THIRD_PARTY.md](THIRD_PARTY.md) and [docs/quellen.md](docs/quellen.md). Licensed under Apache-2.0, see [LICENSE](LICENSE) and [NOTICE](NOTICE). Built on [anvil](https://github.com/maluramichael/anvil).
