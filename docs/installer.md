# Setup (re-freelancer-setup.exe)

Karte 4059. Vorgaben: re-playbook, Handbuch Abschnitte 12, 13, 14 und 18. Aufbau nach re-nfsu `setup/` (eigener Code desselben Autors).

## Was das Setup tut

Ein Win32-Programm mit einem englischen Dialog, gebaut wie die Engine (v141_xp, statische Runtime, Subsystem 5.01). Es enthält nur eigene Programme und Dokumente als `RCDATA`: `freelancer.exe`, `re-freelancer-launcher.exe`, `LICENSE`, `NOTICE` und `THIRD_PARTY.md` (als Textdateien mit CRLF). Keine Datei des Spiels.

1. Spielordner: aus `/game`, sonst der erste brauchbare aus: eigener Apps-Eintrag (letzte Installation), `HKLM\SOFTWARE\Microsoft\Microsoft Games\Freelancer\1.0`, Wert `AppPath` (als 32-Bit-Programm unter `WOW6432Node`), `%ProgramFiles%\Microsoft Games\Freelancer`. Sonst "Browse...".
2. Prüfung (`setup/game_check.cpp`): `EXE\Freelancer.ini` und der Datenordner, den sie nennt, dazu die Listen für Universum, Objekte und Schiffe.
3. Installation nach `%LOCALAPPDATA%\Programs\re-freelancer`, ohne Adminrechte: Programme, Dokumente, eine Kopie des Setups, `freelancer.ini` mit `[game] folder`, Verknüpfung "re-freelancer" auf den Launcher im Startmenü und auf Wunsch auf dem Desktop, Apps-Eintrag unter `HKCU\...\Uninstall\re-freelancer`. Der Ordner des Spiels wird nur gelesen.
4. Deinstallieren (Knopf im Setup oder Apps-Eintrag): Programme, Dokumente, Setup-Kopie, Verknüpfungen und Apps-Eintrag weg. `autosave.fl` bleibt. `freelancer.ini` bleibt nur, wenn darin mehr steht als der vom Setup geschriebene Ordner; sonst geht sie mit, und vom Programmordner bleibt nichts. Die Setup-Kopie löscht sich über ein kurz wartendes `cmd`.

## So findet das Programm die Spieldaten

Ohne `-data` nimmt `freelancer.exe` den eigenen Ordner, wenn dort das Spiel liegt, sonst `[game] folder` aus der `freelancer.ini` daneben (`app/game_folder.cpp`). Den Ordner liest es auch im Hintergrundmodus, in dem die übrigen Einstellungen nicht gelesen werden. Die Pfade sind wie überall in der Engine schmale Zeichenketten: Ordner mit Zeichen außerhalb der ANSI-Codepage gehen nicht (aus dem Code abgeleitet, nicht ausprobiert).

## Aufrufe

Still: `re-freelancer-setup.exe /S [/game <ordner>] [/desktop] [/force]` und `/S /uninstall`. Protokoll immer in `%TEMP%\re-freelancer-setup.log`; diese Datei bleibt auch nach dem Deinstallieren.

| Exitcode | Bedeutung |
|---|---|
| 0 | ok |
| 1 | Fehler (Meldung im Protokoll) |
| 3 | keine Spieldaten im Ordner |

Der Code 2 (unbekannte Fassung) kommt nicht vor: Die Engine führt nichts aus den Programmen des Spiels aus und liest nur Daten, deshalb gibt es keinen Hashvergleich. `/force` wird angenommen, damit Aufrufe wie bei den anderen re-Projekten laufen, und hat keine Wirkung.

## Bauen und veröffentlichen

| Befehl | Wirkung |
|---|---|
| `uv run --no-project python -I tools/build_setup.py --version 0.1.0 [--full]` | baut alles, Tests ohne Spieldaten (mit `--full` auch mit), probt das Setup |
| `uv run --no-project python -I tools/setup_test.py [--game <ordner>]` | nur die Probe des gebauten Setups |
| `uv run --no-project python -I tools/release.py 0.1.0 [--dry-run]` | setzt das Tag `v0.1.0` und pusht es; `.github/workflows/build.yml` baut daraus das GitHub-Release mit dem Text aus `tools/release-notes.md` |

`tools/release-notes.md` gehört vor jedem Release auf den neuen Stand.

## Testschalter

- `/testroot <ordner>`: Programm nach `<ordner>\app`, Verknüpfungen nach `<ordner>\startmenu` und `<ordner>\desktop`, der Eintrag nach `HKCU\Software\re-freelancer-test`. Nichts davon erscheint im Startmenü, auf dem Desktop oder unter den Apps des Benutzers.
- `-set -autopilot=<base>` (any switch of the program), `-play` presses Play; unattended, what the game prints goes to the launcher's output
- `-background`, `-shot <bild.bmp>`, `-quit` für das Fenster: außerhalb aller Bildschirme, ohne Aktivierung, keine MessageBox.

Aus Git Bash vorher `MSYS_NO_PATHCONV=1` setzen, sonst werden `/S`, `/game` und `/testroot` zu Dateipfaden.

## Icon

`app/freelancer.ico`, eigener Entwurf (`tools/make_icon.py`: "F" auf dunklem Petrol mit dem roten "re"-Abzeichen der re-Projekte), als Ressource 1 in Engine, Launcher und Setup.

## Checked and open

Checked on Windows 11:

- `tools/build_setup.py --version 0.1.0 --full`: setup test with `/testroot` (an empty folder is refused, install, the installed program finds the game without `-data` and reaches the main menu, with the counter-check without ini, uninstall without leftovers, save and changed ini stay) and `tools/xp_check.py` over setup, program and launcher.
- `tools/prove.py`: build, install into an empty folder, Play in the installed launcher (`-play`), the flight autopilot docks in the same system and in another one, the installed game plays the story from New Game by itself (`-story`, see [durchspielen.md](durchspielen.md)), uninstall. Log in `.local/prove.log`.

Not checked: install into the real user profile (without `/testroot`), buttons and message boxes by hand, the entry in the Windows settings, the registry value `AppPath` on an installation made by the original setup, start on Windows XP, the GitHub workflow run.
