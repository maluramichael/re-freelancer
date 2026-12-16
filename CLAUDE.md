# re-freelancer

Eigene Engine für Freelancer (Digital Anvil / Microsoft, 2003) in C++, für Windows XP und nativ für macOS (Apple Silicon, nie Wine). Sie liest die Original-Spieldaten und baut das Spiel nach: kein Code aus der Original-Exe, keine Hooks, keine Original-DLLs. Angaben, die nur für die eigenen Rechner gelten, stehen in `CLAUDE.local.md` (nicht eingecheckt).

Stand: frisch angelegt, noch kein Code. Aufbau, Werkzeuge und Regeln nach dem Playbook (`re-playbook/HANDBUCH.md`, Vorlagen in `re-playbook/templates/`), Muster: re-gruntz.

## Regeln

- Basisbranch `master`, direkt darauf arbeiten, nur eigene Dateien per Pfad committen (`git add <pfade>`). Keine Merge-Commits, kein Force-Push.
- Alles Eingecheckte wird öffentlich, auch diese Datei: nie Zugangsdaten, Tokens oder Seriennummern, keine Rechnernamen, internen Adressen oder Benutzerpfade. Was nicht raus soll, liegt unter `.local/` oder in `CLAUDE.local.md` (beide gitignored).
- Nie einchecken: Spieldateien, Exes, DLLs, Speicherabbilder.
- Docs in `docs/` auf Deutsch, echte Umlaute, keine Em-Dashes. README, LICENSE und THIRD_PARTY.md englisch.
- Python nur über `uv run --no-project python -I`.
