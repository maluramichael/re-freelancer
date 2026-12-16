# Index und Plan

| Datei | Inhalt |
|---|---|
| [spieldaten.md](spieldaten.md) | geprüfte Fassung, Auspacken, Bestand |
| [formate.md](formate.md) | Datenformate: belegt und offen |
| [quellen.md](quellen.md) | vorhandene Arbeiten und ihre Lizenzen |
| [architecture.md](architecture.md) | Schichten und Datenfluss (englisch) |

## Plan in Wellen

Die Wellen folgen der Reihenfolge, in der man das Spiel erlebt. Eine Welle ist fertig, wenn ihr Nachweis grün ist.

| Welle | Inhalt | Nachweis | Stand |
|---|---|---|---|
| 0 | Gerüst, UTF, BINI und Text-INI, Einstieg über `Freelancer.ini` | alle 3072 UTF- und 1255 INI-Dateien gelesen, 97 von 97 Datendateien gefunden | fertig |
| 1 | Inhalte lesen und zeigen: Netze, Materialien, Texturen, CMP-Zusammenbau, Fenster mit Direct3D 9 und GDI | alle 1852 Modelle und 115 Schiffe laden; Bild eines Schiffs in 1920x1080; Direct3D 9 und Software stimmen überein | fertig |
| 2 | Start: Namen und Texte aus den DLLs, Hardpoints, alle Texturen, Vorspannfilme (überspringbar), Hauptmenü, Musik, Einstellungen | Start ohne Argumente landet im Menü; Anzeige- und Eingabetests unsichtbar | offen |
| 3 | Weltraum: Universum und Systeme, Objekte, Flug, Kamera, HUD, Kollision (SUR), Andocken, Handelsrouten, Sprungtore | Autopilot fliegt von einer Basis zur nächsten | offen |
| 4 | Basis: Räume, Szenenskripte (Lua 3.2), Figuren und Animationen, Gespräche, Handel, Spielstände | neues Spiel bis zum ersten Start ins All | offen |
| 5 | Kampf: Waffen, KI, Effekte (ALE), Missionsablauf | erste Story-Mission mit dem Autopiloten ohne Hilfen | offen |
| 6 und weiter | restliche Kampagne in Reihenfolge, freies Spiel | Autopilot bis zum Abspann | offen |

Quer dazu, ab Welle 2: Launcher, Setup, CI, Icon, `progress/features.txt` mit Fortschrittskurve, macOS-Build über `anvil::sdl`. Mehrspieler ist nicht Teil des Plans.

## Offene Punkte

- **Original als Orakel:** Die Disc bringt einen Kopierschutztreiber mit (`SECDRV.SYS`, `DRVMGT.DLL`). Nach allgemeinem Kenntnisstand lädt Windows 10 und 11 ihn nicht mehr; hier nicht geprüft. Ein Vergleich mit dem Original braucht dann einen XP-Testrechner.
- **Schriften:** Zielordner des Original-Installers ungeprüft ([spieldaten.md](spieldaten.md)).
- **macOS:** Die CMake-Dateien haben einen Zweig dafür, gebaut wurde dort noch nicht.
- **XP:** Die Exe ist statisch geprüft (`tools/xp_check.py`), auf einem XP-Testrechner gelaufen ist sie nicht.
- **Speedrun-Werkzeuge** (Zeitraffer, Teleport, Schnappschüsse): mit der Spielschleife in Welle 3.
