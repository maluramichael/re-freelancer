# Vorhandene Arbeiten

Stand 16.12.2026. Lizenz und letzte Aktivität stammen aus den jeweiligen Repos bzw. Seiten (README und Lizenzdatei gelesen, sofern nicht "nur gesehen"). Ob die Beschreibungen und Parser richtig sind, ist damit nicht geprüft. Geprüft ist bei uns nur, was [formate.md](formate.md) als belegt führt.

## Wie wir sie nutzen

MIT, BSD, Unlicense und Apache dürfen mit Nennung in `THIRD_PARTY.md` genutzt werden. GPL, AGPL, MPL und Repos ohne Lizenz lesen wir nur, um Fakten über die Formate zu lernen; Code wird nicht übernommen. Aus fremden Klonen wird nichts ausgeführt.

**Nicht benutzen:** Dekompilate der Original-Programme. recomp.fyi führt fünf für Freelancer (`HaydnTrigg/Liberty`, `HaydnTrigg/Freelancer`, `FreelancerDecomp/Freelancer-Decomp`, `alecnunn/freelancer-decomp`, `flathack/freelancer-game-decomp`). Aus den Binärdateien zurückgewonnenen Code kann niemand neu lizenzieren, egal was im Lizenzfeld steht. Ebenso keine Repos, die umgewandelte Spieldaten oder Skripte enthalten (etwa `TheStarport/freelancer-dethorned`).

## Engines

| Projekt | Lizenz | Stand | Inhalt |
|---|---|---|---|
| [Librelancer](https://codeberg.org/librelancer/librelancer) | MIT | 12/2026 | C#, OpenGL: am weitesten. Ressourcen-DLLs, BINI, Spielstände, SUR, THN mit eigener Lua-VM, DFM, Sprache, Editor, Server. Laut README Windows und Linux, macOS ohne Betreuer, Windows-Build ab Windows 10 x64. Nimmt keine von LLMs geschriebenen Issues und PRs an. Das alte GitHub-Repo verweist nur noch auf Codeberg |
| [lancerdecode](https://codeberg.org/librelancer/lancerdecode) | MIT | 02/2026 | Audio in C (Ogg, FLAC, MP3, WAV) samt den zusätzlichen RIFF-Angaben des Spiels |
| [thorncompiler](https://codeberg.org/librelancer/thorncompiler) | keine Lizenzdatei | 01/2026 | Lua-3.2-Übersetzer für THN |
| [freelancer-webgl2](https://github.com/treewyrm/freelancer-webgl2) | MIT | 11/2026 | Szenen und Zwischensequenzen in WebGL2, mit Bildern der Verkaufsfassung verglichen |
| [openlancer-engine](https://github.com/spool1/openlancer-engine) | MIT | 12/2026 | Ableger von Librelancer |
| [openlancer](https://github.com/arikel/openlancer) | keine | 2011 | aufgegebener Versuch mit Panda3D |

Die Lücke, die dieses Projekt füllt: Windows XP und nativ macOS.

## Formatbeschreibungen und Leser

| Quelle | Lizenz | Inhalt |
|---|---|---|
| [Starport Knowledge Base](https://codeberg.org/TheStarport/KnowledgeBase), [Wiki](https://the-starport.com/wiki) | GPL-3.0 | UTF, CMP, 3DB, DFM, ANM, MAT, TXM, VMeshData, VMeshRef, VWireData, ALE, SUR, INI/BINI, `.fl`, THN (teils in Arbeit). Nichts zu Ressourcen-DLLs und Sprachpaketen gefunden |
| [treewyrm/freelancer](https://github.com/treewyrm/freelancer) | MIT | TypeScript: UTF, INI/BINI/Spielstände, THN, Ressourcen-DLL, ALE, Animation, Modelle, Materialien, Texturen, Kollision, Ton (laut Ordnernamen, Code nicht gelesen) |
| [MAXLancer](https://github.com/treewyrm/MAXLancer) | MIT | 3ds-Max-Import und -Export für 3DB, CMP, DFM, ANM, SUR, MAT, TXM |
| [treewyrm/utf](https://github.com/treewyrm/utf) | MIT | UTF-Container |
| [flint](https://github.com/biqqles/flint) | MPL-2.0 | Python: INI, BINI, Ressourcen-DLLs, UTF |
| [binitools](https://github.com/skeeto/binitools) | Unlicense | C: BINI und Text-INI wandeln |
| [Games::Freelancer::UTF](https://metacpan.org/pod/Games::Freelancer::UTF) | MIT | Perl: UTF |
| [LizeriumDataToolkit](https://github.com/Lizerium/LizeriumDataToolkit) | MIT | .NET: Daten lesen und als JSON ausgeben |

## Modding-Werkzeuge

| Werkzeug | Lizenz | Inhalt |
|---|---|---|
| [Werkzeuge von adoxa](http://adoxa.altervista.org/freelancer/tools.html) | keine genannt | THN nach Lua und zurück, Spielstände entschlüsseln, Ressourcen-DLLs bauen, SUR ansehen und bearbeiten, ID-Hashes |
| [UTFEditor](https://github.com/TheStarport/UTFEditor), [Lizerium UTF Editor](https://github.com/Lizerium/Lizerium.UTF.Editor) | keine bzw. eigene Lizenz mit Namensnennung | UTF, CMP, 3DB bearbeiten |
| [Blender-Anbindung](https://codeberg.org/TheStarport/freelancer-blender-integration), [freelancer-ships-blender](https://github.com/nagi1/freelancer-ships-blender) | keine | Modelle und Szenen nach Blender |
| [FLTextureExporter](https://github.com/brihernandez/FLTextureExporter) | MIT | Texturen ausgeben |
| [FLModStudio](https://github.com/Lazrius/FLModStudio) | GPL-3.0 | INI- und 3D-Systemeditor |

FL Explorer, FL Mod Manager, HardCMP, FLModelTool und die MilkShape-Exporter: nur in Foren gesehen, keine Lizenz gefunden.

## Server und Hooks

Für uns Nachschlagewerke zu Spielverhalten und Protokoll, weil sie am Original ansetzen: [FLHook](https://github.com/TheStarport/FLHook) (GPL-3.0, archiviert), [Freelancer Open Server](https://github.com/TheStarport/Freelancer-Open-Server) (keine Lizenz, 2020, experimentell), [FLUF](https://codeberg.org/TheStarport/FLUF) (AGPL-3.0), [FLSDK](https://codeberg.org/TheStarport/FLSDK) (keine Lizenzdatei, Header für die Originalprogramme), [flplusplus](https://github.com/TheStarport/flplusplus) (BSD-3-Clause, spielt unter anderem THN-Szenen ab).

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
