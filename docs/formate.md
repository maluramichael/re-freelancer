# Data formats

What the files of the game hold, what is proven and what is assumed, one topic per file (parts in German and English).
All values are little-endian. "Belegt" (proven) means: our reader reads all files of the game data with it (`tests/test_data.cpp`).
Origin of the layouts: [quellen.md](quellen.md).

| File | Contents |
|---|---|
| [files.md](formate/files.md) | UTF, BINI and text INI, the way into the data, models, materials, textures, texts, star systems, planets, levels of detail |
| [sound.md](formate/sound.md) | sounds, films, menu, hardpoints, sounds in flight and on bases, radio and voices |
| [bases.md](formate/bases.md) | scene scripts (`.thn`), trade and save game, dealers, figures and motions |
| [effects.md](formate/effects.md) | effects and weapons (ALE), effects of ships, lanes and jumps, beams |
| [combat.md](formate/combat.md) | hull, shield, missiles, mines, loot, reputation |
| [space.md](formate/space.md) | collision (SUR), flight values, keys, cockpit, docking, lanes, fields, nebulae, sky |
| [missions.md](formate/missions.md) | story mission files, triggers, conditions, actions, the link to the game, M01b and M02 |
| [missions-m03-m07.md](formate/missions-m03-m07.md) | M03 to M07 in the game, cloaked ships, target choice measured |
| [missions-m08-m13.md](formate/missions-m08-m13.md) | M08 to M13 in the game |
| [jobs.md](formate/jobs.md) | random missions of the job board |

## Noch nicht gelesen

| Format | Stand | Welle |
|---|---|---|
| Längere Beschreibungen (XML) | als Text gelesen, Auszeichnung nicht ausgewertet | 5 |
| THN (Lua 3.2) | nur an der Kennung unterschieden | 5 |
| Spielstand `.fl` | nicht untersucht | 5 |
