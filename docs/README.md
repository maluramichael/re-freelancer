# Index und Plan

| Datei | Inhalt |
|---|---|
| [spieldaten.md](spieldaten.md) | geprüfte Fassung, Auspacken, Bestand |
| [formate.md](formate.md) | Datenformate: belegt und offen |
| [quellen.md](quellen.md) | vorhandene Arbeiten und ihre Lizenzen |
| [original.md](original.md) | the original program: private Ghidra repository and findings (English) |
| [loesungsweg.md](loesungsweg.md) | the way through all 13 story missions: goals, order, traps, known faults of the original, with evidence (English) |
| [durchspielen.md](durchspielen.md) | the whole story flown in one run by the test pilot: route, ships, money, variants, what is simpler than in the original (English) |
| [architecture.md](architecture.md) | Schichten und Datenfluss (englisch) |
| [macos.md](macos.md) | native macOS build: build, run, test, known gaps (English) |
| [linux.md](linux.md) | native Linux build: build, start, what is tested (English) |
| [installer.md](installer.md) | Setup: Ablauf, Spielordner, Testschalter, Release |
| [manual.md](manual.md) | setup, launcher, keys, command line (English) |
| [testing.md](testing.md) | how to help without writing code (English) |
| [building.md](building.md) | tools, tests, folders (English) |
| [progress.md](progress.md) | how far the engine is, feature by feature (English) |

## Plan in Wellen

Die Wellen folgen der Reihenfolge, in der man das Spiel erlebt. Eine Welle ist fertig, wenn ihr Nachweis grün ist.

| Welle | Inhalt | Nachweis | Stand |
|---|---|---|---|
| 0 | Gerüst, UTF, BINI und Text-INI, Einstieg über `Freelancer.ini` | alle 3072 UTF- und 1255 INI-Dateien gelesen, 97 von 97 Datendateien gefunden | fertig |
| 1 | Inhalte lesen und zeigen: Netze, Materialien, Texturen, CMP-Zusammenbau, Fenster mit Direct3D 9 und GDI | alle 1852 Modelle und 115 Schiffe laden; Bild eines Schiffs in 1920x1080; Direct3D 9 und Software stimmen überein | fertig |
| 2 | Sternsystem im Bild: Namen und Texte aus den DLLs, alle Texturen, Universum, Systeme, Planeten und Stationen | 6847 von 6847 Texturen, 2804 von 2804 Namen, 53 von 53 Systemen; Bild des Startsystems; Direct3D 9 und Software stimmen überein | fertig |
| 3 | Start: Vorspannfilme (überspringbar), Hauptmenü, Musik, Einstellungen, Hardpoints, Launcher | Start ohne Argumente landet im Menü; Anzeige- und Eingabetests unsichtbar | fertig |
| 4 | Weltraum: Flug, Kamera, HUD, Kollision (SUR), Andocken, Handelsrouten, Sprungtore, Sonnen, Nebel, Asteroiden | Autopilot fliegt von einer Basis zur nächsten | fertig |
| 5 | Basis: Räume, Szenenskripte (Lua 3.2), Figuren und Animationen, Gespräche, Handel, Spielstände | neues Spiel bis zum ersten Start ins All | offen |
| 6 | Kampf: Waffen, KI, Effekte (ALE), Missionsablauf | erste Story-Mission mit dem Autopiloten ohne Hilfen | offen |
| 7 und weiter | restliche Kampagne in Reihenfolge, freies Spiel | Autopilot bis zum Ende der letzten Mission in einem Lauf ([durchspielen.md](durchspielen.md)) | Kampagne, Abspann und freies Spiel fertig |

Quer dazu, ab Welle 2: Setup, CI, Icon, `progress/features.txt` mit Fortschrittskurve, macOS-Build über `anvil::sdl`. Mehrspieler ist nicht Teil des Plans.

## Offene Punkte

- **Original als Orakel:** Die Disc bringt einen Kopierschutztreiber mit (`SECDRV.SYS`, `DRVMGT.DLL`). Nach allgemeinem Kenntnisstand lädt Windows 10 und 11 ihn nicht mehr; hier nicht geprüft. Ein Vergleich mit dem Original braucht dann einen XP-Testrechner.
- **Schriften:** Zielordner des Original-Installers ungeprüft ([spieldaten.md](spieldaten.md)).
- **macOS:** Baut und testet nativ. Zeichnet mit Metal, spielt die Filme über die FFmpeg-Bibliotheken des Systems ([macos.md](macos.md)).
- **XP:** Die Exe ist statisch geprüft (`tools/xp_check.py`), auf einem XP-Testrechner gelaufen ist sie nicht.
- **Flug:** Reise- und Routengeschwindigkeit sind Annahmen. Wolken der Nebel und Asteroiden-Billboards fehlen. In der Cockpitsicht kann man sich nicht umsehen, die Karte kennt nur das System, in dem man ist ([formate.md](formate.md)).
