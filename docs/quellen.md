# Existing work

As of 16.12.2026. License and last activity come from the repos or pages themselves (README and license file read, unless it says "seen only"). Whether the descriptions and parsers are right is not checked by this. What we have checked is only what [formate.md](formate.md) lists as proven.

## How we use them

MIT, BSD, Unlicense and Apache may be used with a mention in `THIRD_PARTY.md`. GPL, AGPL, MPL and repos without a license we only read to learn facts about the formats; no code is taken over. Nothing is run from foreign clones.

**Do not use:** decompilations of the original programs. recomp.fyi lists five for Freelancer (`HaydnTrigg/Liberty`, `HaydnTrigg/Freelancer`, `FreelancerDecomp/Freelancer-Decomp`, `alecnunn/freelancer-decomp`, `flathack/freelancer-game-decomp`). Nobody can relicense code recovered from the binaries, no matter what the license field says. Likewise no repos that contain converted game data or scripts (such as `TheStarport/freelancer-dethorned`).

## Engines

| Project | License | State | Content |
|---|---|---|---|
| [Librelancer](https://codeberg.org/librelancer/librelancer) | MIT | 12/2026 | C#, OpenGL: the furthest. Resource DLLs, BINI, save games, SUR, THN with its own Lua VM, DFM, speech, editor, server. According to the README Windows and Linux, macOS without a maintainer, Windows build from Windows 10 x64. Accepts no issues and PRs written by LLMs. The old GitHub repo only points to Codeberg |
| [lancerdecode](https://codeberg.org/librelancer/lancerdecode) | MIT | 02/2026 | audio in C (Ogg, FLAC, MP3, WAV) including the additional RIFF fields of the game |
| [thorncompiler](https://codeberg.org/librelancer/thorncompiler) | no license file | 01/2026 | Lua 3.2 compiler for THN |
| [freelancer-webgl2](https://github.com/treewyrm/freelancer-webgl2) | MIT | 11/2026 | scenes and cutscenes in WebGL2, compared with pictures of the retail edition |
| [openlancer-engine](https://github.com/spool1/openlancer-engine) | MIT | 12/2026 | offshoot of Librelancer |
| [openlancer](https://github.com/arikel/openlancer) | none | 2011 | abandoned attempt with Panda3D |

The gap this project fills: Windows XP and native macOS.

## Format descriptions and readers

| Source | License | Content |
|---|---|---|
| [Starport Knowledge Base](https://codeberg.org/TheStarport/KnowledgeBase), [Wiki](https://the-starport.com/wiki) | GPL-3.0 | UTF, CMP, 3DB, DFM, ANM, MAT, TXM, VMeshData, VMeshRef, VWireData, ALE, SUR, INI/BINI, `.fl`, THN (partly in progress). Nothing found on resource DLLs and speech packs |
| [treewyrm/freelancer](https://github.com/treewyrm/freelancer) | MIT | TypeScript: UTF, INI/BINI/save games, THN, resource DLL, ALE, animation, models, materials, textures, collision, sound (according to folder names, code not read) |
| [MAXLancer](https://github.com/treewyrm/MAXLancer) | MIT | 3ds Max import and export for 3DB, CMP, DFM, ANM, SUR, MAT, TXM |
| [treewyrm/utf](https://github.com/treewyrm/utf) | MIT | UTF container |
| [flint](https://github.com/biqqles/flint) | MPL-2.0 | Python: INI, BINI, resource DLLs, UTF |
| [binitools](https://github.com/skeeto/binitools) | Unlicense | C: convert BINI and text INI |
| [Games::Freelancer::UTF](https://metacpan.org/pod/Games::Freelancer::UTF) | MIT | Perl: UTF |
| [LizeriumDataToolkit](https://github.com/Lizerium/LizeriumDataToolkit) | MIT | .NET: read data and output it as JSON |

## Modding tools

| Tool | License | Content |
|---|---|---|
| [Tools by adoxa](http://adoxa.altervista.org/freelancer/tools.html) | none named | THN to Lua and back, decrypt save games, build resource DLLs, view and edit SUR, ID hashes |
| [UTFEditor](https://github.com/TheStarport/UTFEditor), [Lizerium UTF Editor](https://github.com/Lizerium/Lizerium.UTF.Editor) | none, or own license with attribution | edit UTF, CMP, 3DB |
| [Blender integration](https://codeberg.org/TheStarport/freelancer-blender-integration), [freelancer-ships-blender](https://github.com/nagi1/freelancer-ships-blender) | none | models and scenes to Blender |
| [FLTextureExporter](https://github.com/brihernandez/FLTextureExporter) | MIT | export textures |
| [FLModStudio](https://github.com/Lazrius/FLModStudio) | GPL-3.0 | INI and 3D system editor |

FL Explorer, FL Mod Manager, HardCMP, FLModelTool and the MilkShape exporters: seen only in forums, no license found.

## Servers and hooks

For us reference works on game behaviour and protocol, because they start from the original: [FLHook](https://github.com/TheStarport/FLHook) (GPL-3.0, archived), [Freelancer Open Server](https://github.com/TheStarport/Freelancer-Open-Server) (no license, 2020, experimental), [FLUF](https://codeberg.org/TheStarport/FLUF) (AGPL-3.0), [FLSDK](https://codeberg.org/TheStarport/FLSDK) (no license file, headers for the original programs), [flplusplus](https://github.com/TheStarport/flplusplus) (BSD-3-Clause, plays THN scenes among other things).

## Walkthroughs, manual and videos

Read on 2026-12-22 for [loesungsweg.md](loesungsweg.md) (FRL-5703). Everything here is protected by copyright: we read it and write our own words, nothing of it is in this repository. The letters are the marks used there.

| Mark | Source | What it covers, how far to trust it |
|---|---|---|
| G | [Freelancer: Sybex Official Strategies & Secrets](https://archive.org/details/Freelancer_Guide), Sybex 2003, ISBN 0-7821-4187-0, 258 pages as a scan | official guide, chapters 7 and 8 hold the 13 missions with requirements and pay, chapter 9 the random missions (kinds, 2,500 m limit, pay by level). The text recognition garbles amounts, read them from the page images |
| C | cjm, version 1.0, 2004: [SWAT Portal](https://swat-portal.com/forum/cms/wiki/freelancer/walkthrough/), same text at [Christ Centered Gamer](https://www.christcenteredgamer.com/reviews/faqs/freelancer-walkthrough-and-guide-pc) | all missions, short and careful. Two addresses, one source |
| T | tommykids2000: [Cheatbook](https://www.cheatbook.de/wfiles/freelancer.htm), same text at [dogecandy](http://dogecandy.com/walkthroughs/freelancer-2) | all missions, with letters from readers, tables of ships and weapons |
| none | [CheatsCorner](https://www.cheatscorner.de/database/pc/gamefaqs/301-freelancer_komplettloesung.html), German, 2003-04-18 | all missions, evidently made from T, so not a second confirmation |
| F | Freelancer Fandom wiki, [Mission 1](https://freelancer.fandom.com/wiki/Mission_1) to [Mission 13](https://freelancer.fandom.com/wiki/Mission_13) | ship counts, names, pay, standing changes. Mission 11 is unfinished, 12 and 13 are short |
| V | [The Storyline (all missions and cutscenes)](https://www.youtube.com/watch?v=ZqrMdUpE7kM), The Playing Dutchman, 2016, 5:46:10 | plays the campaign with the original look, chapter per mission. Checked in still frames only |

**Manual:** [Freelancer manual](https://archive.org/details/freelancer-manual), Microsoft and Digital Anvil 2002, English, read as recognised text. There are also a [German](https://archive.org/details/freelancer-manual-german) and a [French](https://archive.org/details/freelancer-manual-french) one, seen only.

**More videos**, known only by title and chapter list:

- [Whole campaign, N0mad](https://www.youtube.com/watch?v=JqtNN2-J1yc) with the HD mod, chapters; its numbering is one off from mission 7 on.
- [Freelancer (Original) (Full Game)](https://www.youtube.com/watch?v=zpTCBJeaI4Q), 6:59:43, chapters up to mission 8.
- [Whole campaign without commentary, TheBaldMan](https://www.youtube.com/watch?v=Zorh5siW5Bs) with an HD mod, 7:55 hours, chapters by scene.
- [All cutscenes](https://www.youtube.com/watch?v=XfWxblbX210), 1:32:55.

**Threads about faults of the original:**

- [Mission 3 stands still, Lancers Reactor](http://lancersreactor.com/viewtopic.php_f=3_t=16073): neutral Valkyries, audio codec as the cause.
- [No mission after number 3, Starport](https://the-starport.com/forums/topic/2263/freelancer-mission-glitch): patch 1.1 in the middle of a campaign, repair in the save.
- [Juni does not call in mission 3, Starport](https://the-starport.com/forums/topic/5518/help-for-mission-03-error-freelancer-original-story/1): modded game, unsolved.
- [Shinkaku refuses to let you dock, Lancers Reactor](http://lancersreactor.com/viewtopic.php_f=3_t=30748): standing with Samura.
- [Generators of the Dyson sphere, Lancers Reactor](https://lancersreactor.com/viewtopic.php_f=16_t=9998): several players on the last mission.

**Not read**, because the sites refuse automated access: the walkthroughs on GameSpot and GameFAQs (one of them is T), threads on Neoseeker and Neowin, PCGamingWiki. The readme of the original was not found as a document.
