# re-freelancer

Eigene Engine für Freelancer (Digital Anvil / Microsoft, 2003) in C++, für Windows XP und nativ für macOS (Apple Silicon, nie Wine). Sie liest die Original-Spieldaten und baut das Spiel nach: kein Code aus der Original-Exe, keine Hooks, keine Original-DLLs. Angaben, die nur für die eigenen Rechner gelten, stehen in `CLAUDE.local.md` (nicht eingecheckt).

Aufbau, Werkzeuge und Regeln nach dem Playbook im Nachbarordner `../re-playbook` (`HANDBUCH.md`, Vorlagen in `templates/`), Muster: re-gruntz.

## Regeln

- Basisbranch `master`, direkt darauf arbeiten, nur eigene Dateien per Pfad committen (`git add <pfade>`). Keine Merge-Commits, kein Force-Push.
- Alles Eingecheckte wird öffentlich, auch diese Datei: nie Zugangsdaten, Tokens oder Seriennummern, keine Rechnernamen, internen Adressen oder Benutzerpfade. Was nicht raus soll, liegt unter `.local/` oder in `CLAUDE.local.md` (beide gitignored).
- Nie einchecken: Spieldateien, Exes, DLLs, Speicherabbilder.
- Docs in `docs/` auf Englisch, keine Em-Dashes. README, LICENSE und THIRD_PARTY.md englisch.
- Python nur über `uv run --no-project python -I`.
- Fremde Quellen (`docs/quellen.md`) lesen und eigenen Code schreiben, Herkunft nennen. Nichts aus fremden Klonen ausführen.
- Belegt und vermutet trennen.

## Original: the Ghidra repository

The analysis of the original lives in its own private repository `re-freelancer-ghidra`, cloned next to this one. Findings are summed up in `docs/original.md`.

- Before guessing how the original behaves, look it up there: `uv run tools/ghidra.py find <0xaddress|name>`.
- Write what you find out back at once (`tools/ghidra.py name` / `comment`, structs in `types/`, mark guesses with `assumption:`), then add a summary with the address to `docs/original.md`.
- Read facts and behaviour there, write our own code. Never in this repository: Ghidra projects or archives (`*.gpr`, `*.rep`, `*.gar`), decompiled code, original game files.

## Pfade

| | |
|---|---|
| Plan, Quellen, Formate, Stand | Index `docs/README.md` |
| Weg durch die Kampagne | `docs/loesungsweg.md`: je Mission Ziele, Reihenfolge, Fallen, bekannte Fehler des Originals |
| Engine | `engine/`, `app/` (freelancer.exe), `pilot/` (Story-Autopilot, `freelancer -story`), `launcher/` (re-freelancer-launcher.exe), `tests/` (freelancer_test.exe), Schichten in `docs/architecture.md` |
| Gemeinsamer Code | anvil, per FetchContent auf festem Tag in `CMakeLists.txt`, nie auf master (`tools/anvil_bump.py`) |
| Bauen und testen | `pwsh -File tools/build.ps1` (VS 2022, `-A Win32 -T v141_xp`) → `.local/bin/`, Tests gegen `.local/game` |
| Mac | `sh tools/build-mac.sh -t` → `.local/bin-mac/`, Prüfung `sh tools/check.sh`, Aufbau und Lücken in `docs/macos.md` |
| Prüfen | `pwsh -File tools/check.ps1 -Full` (Format, Lint, ASan, Lecks), `uv run --no-project python -I tools/sauber.py` |
| Fortschritt | `progress/features.txt`, nach einer Welle `uv run --no-project python -I tools/progress.py --run` |
| Galerie im README | Liste `docs/images/shots.txt`, nach einer sichtbaren Welle `pwsh -File tools/shots.ps1` (braucht Spieldaten) |
| Öffentlich | github.com/maluramichael/re-freelancer; `origin` hat zwei Push-Adressen, ganze Wellen erst nach Freigabe pushen |
| Spieldaten lokal | `.local/game/` (`DATA`, `EXE`, `DLLS`), Herkunft und Aufbau in `docs/spieldaten.md` |
