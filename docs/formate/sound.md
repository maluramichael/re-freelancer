# Ton, Filme, Stimmen

## Ton, Filme, Menü, Hardpoints (Welle 3)

| Was | Aufbau | Stand |
|---|---|---|
| Klänge (`DATA/AUDIO/*.wav`) | RIFF mit MP3 (Format `0x55`, Blöcke `fmt`, `fact`, `trim`, `data`) oder PCM 8/16 Bit. Leser: `engine/assets/wave.cpp`, MP3 über minimp3 | belegt: 1716 von 1716 dekodiert |
| `fact`, `trim` | `fact` = Länge in Samples, `trim` = Vorlauf des MP3-Kodierers, der weggeschnitten wird | vermutet, die Längen passen zu den Dateigrößen |
| Filme (`DATA/MOVIES/*.wmv`) | WMV2 und WMAv2 44,1 kHz Stereo. Gelesen mit dem Windows Media Format SDK (`wmvcore.dll`, zur Laufzeit geladen) | belegt: alle drei Vorspannfilme. Die Köpfe der zwei Logofilme nennen rund 6 s mehr, als in den Dateien steckt (ffmpeg liest dasselbe) |
| Liste der Vorspannfilme | `EXE/Freelancer.ini`, `[Startup]`, `movie_file` | belegt |
| Menütexte | Nummern in `EXE/resources.dll`: 1268 bis 1273 Hauptmenü, 1901 bis 1906 Reiter der Optionen | belegt an der deutschen Fassung |
| Klänge der Oberfläche | `AUDIO/SOUNDS/UI/ui_rollover.wav`, `ui_select_confirm.wav` | Zuordnung nach dem Namen vermutet |
| Menümusik | `music_awe_and_wonderment` | vermutet, das Original ließ sich nicht abhören |
| Hintergrund des Menüs | Szenenskripte `DATA/SCRIPTS/INTRO/*.thn`, übersetztes Lua 3.2 | offen: bis dahin kreist die Kamera im Startsystem (Welle 5) |
| Hardpoints | je Teil `Hardpoints/Fixed/<Name>` und `Revolute/<Name>` mit `Position` (3 Gleitkomma) und `Orientation` (3x3, zeilenweise) | belegt: 2612 Stück auf 62 Schiffsmodellen, alle Drehungen mit Länge 1 |

## Klänge im Flug und auf der Basis

Leser: `engine/data/sounds.cpp`, gespielt wird in `engine/game/flight_sound.cpp`.

| Was | Aufbau | Stand |
|---|---|---|
| Liste der Klänge | `EXE/Freelancer.ini`, `[Data]`, Einträge `sounds`; darin `[Sound]` mit `nickname`, `file` (relativ zu `DATA`), `attenuation`, `range`, `is_2d`, `pitch_bendable`, `crv_pitch`, `type` | belegt: die genannten Dateien lassen sich dekodieren |
| Antrieb | `[Engine]` in der Ausrüstung: `character_start_sound`, `character_loop_sound`, `rumble_sound`, `engine_kill_sound`, `cruise_start_sound`, `cruise_loop_sound`, `cruise_stop_sound` | Felder belegt, Zeitpunkt nach dem Namen vermutet |
| Lautstärke | `attenuation` und `rumble_atten_range` (Leerlauf, Vollschub) in Dezibel | vermutet, ebenso der gleichmäßige Übergang nach dem Schub |
| Waffen | `[Gun]`, `[MineDropper]`, `[CounterMeasureDropper]`: `projectile_archetype` nennt die Munition, diese `one_shot_sound`; `dry_fire_sound` an der Waffe | belegt: jede Waffe mit Munition hat so einen Klang. Der Aufruf kommt mit dem Kampf |
| Ringe und Tore | `open_sound` im Solar-Archetyp, gespielt beim Befehl zum Andocken | Feld belegt, Zeitpunkt vermutet |
| Handelsroute, Sprung | feste Nicknames `tl_enter`, `tl_wind_int`, `tl_leave_successful`, `jump_out` | vermutet |
| Ziel, Start, Landung, Nachbrenner | feste Nicknames `ui_target_change`, `engine_playership_launch`, `engine_playership_land`, `interior_thruster_sound` | vermutet |
| Basis | feste Nicknames `ui_select_confirm` (Raumwechsel), `ui_rollover` (Knopf), `ui_select_item` (Person, Ware), `ui_execute_transaction` (Kauf), `ui_receive_money` (Verkauf) | vermutet |

Offen: Tonhöhe (`character_pitch_range`, `rumble_pitch_range`, `crv_pitch`), Entfernung und Richtung (`range`, Schallkegel; alles klingt wie am eigenen Schiff), `close_sound`, Cruise-Störung und Fehlzündung, das Vorbeirauschen der Routenringe, Umgebungsklänge und Musik im All.

## Funksprüche und Stimmen

Leser: `engine/data/voices.cpp`, der Funk mit seiner Warteschlange und dem eigenen Fenster: `engine/game/comm.cpp`.

| Was | Aufbau | Stand |
|---|---|---|
| Stimmdatei (`DATA/AUDIO/<Stimme>.utf`) | UTF, unter der Wurzel je Zeile ein Knoten `0x%08X` mit einer RIFF-Datei, Mono: MP3 (Format `0x55`, 11025 oder 22050 Hz, mit `fact` und `trim`), 112 Knoten PCM mit 44100 Hz. Kein Windows-Codec nötig, `engine/assets/wave.cpp` reicht | belegt: Köpfe aller 23995 Knoten gelesen; dekodiert sind die Zeilen aus M01a |
| Name des Knotens | ID des Spiels über den Zeilennamen in Kleinbuchstaben: CRC mit Polynom `0xA001` (auf 30 Bit geschoben), Bytes vertauscht, zwei Bit nach rechts, oberstes Bit gesetzt (bei Librelancer `FLHash.CreateID`) | belegt: jede Zeile aller in `Freelancer.ini` genannten Stimmen-INIs wird gefunden |
| Stimmen-INIs | `EXE/Freelancer.ini`, `[Data]`, Einträge `voices`; `[Voice]` mit `nickname` oder `extend`, danach je Zeile `[Sound]` mit `msg`, `attenuation` (Dezibel, vermutet), teils `duration` und `priority` (nicht gelesen) | belegt |
| Wer spricht | Mission: `[NPC]` `voice` und `individual_name`, `[MsnShip]` `NPC`. `Act_SendComm` und `[Dialog]` `Line`: Absender, Empfänger, Zeile. `Act_EtherComm`: Stimme, Textnummer des Namens, Empfänger, Zeile | belegt: alle Zeilen aus M01a liegen in der Stimme des Absenders |
| Stimme des Spielers | `Player` spricht mit `trent_voice` | vermutet, alle seine Zeilen aus M01a liegen dort |
