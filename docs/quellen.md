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
