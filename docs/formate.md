# Datenformate

Alle Werte sind little-endian. "Belegt" heißt: unser Leser liest damit alle Dateien der Spieldaten (`tests/test_data.cpp`). Herkunft des Aufbaus: [quellen.md](quellen.md).

## UTF (belegt)

Baum aus Ordnern und Dateien. Benutzt von `.utf`, `.cmp`, `.3db`, `.dfm`, `.mat`, `.txm`, `.ale`, `.sph`, `.anm`. Leser: `engine/assets/utf.cpp`.

Kopf (56 Byte): Kennung `UTF `, Version `0x101`, dann Offset und Größe des Knotenblocks, ein ungenutztes Feld, Größe eines Knoteneintrags (44), Offset, reservierte und benutzte Größe des Namensblocks, Offset des Datenblocks, zwei ungenutzte Felder und ein Zeitstempel.

Knoteneintrag, die ersten 28 Byte: Offset des nächsten Geschwisters (0 = keins), Offset des Namens, Flags (`0x10` Ordner, `0x80` Datei), ungenutzt, Offset des ersten Kinds (Ordner) bzw. der Daten (Datei), reservierte Größe, benutzte Größe. Alle Offsets sind relativ zum jeweiligen Block. Namen werden ohne Beachtung der Groß- und Kleinschreibung verglichen.

## BINI und Text-INI (belegt)

Leser: `engine/assets/ini.cpp`. Beide Formen ergeben Abschnitte mit Einträgen und Werten; Reihenfolge und doppelte Namen bleiben erhalten.

BINI: Kennung `BINI`, Version 1, Offset des Stringblocks. Danach bis zum Stringblock Abschnitte: Name (u16, Offset im Stringblock), Anzahl Einträge (u16). Je Eintrag: Name (u16), Anzahl Werte (u8). Je Wert: Typ (u8) und Inhalt: 0 Bool (1 Byte), 1 Ganzzahl (4 Byte), 2 Gleitkomma (4 Byte), 3 String (4 Byte Offset).

Text-INI: `;` leitet einen Kommentar ein, `[;Name]` schaltet einen ganzen Abschnitt ab, Werte sind durch Kommas getrennt.

## Einstieg in die Daten (belegt)

`EXE/Freelancer.ini` nennt im Abschnitt `[Freelancer]` den Datenordner (`data path`, relativ zu `EXE`), in `[Data]` alle Datendateien (relativ zum Datenordner, mit `\` und beliebiger Schreibweise) und in `[Resources]` sechs DLLs mit Namen und Texten. Leser: `engine/data/install.cpp`.

## Noch nicht gelesen

| Format | Stand | Welle |
|---|---|---|
| Längere Beschreibungen (XML) | als Text gelesen, Auszeichnung nicht ausgewertet | 5 |
| THN (Lua 3.2) | nur an der Kennung unterschieden | 5 |
| Spielstand `.fl` | nicht untersucht | 5 |

## Modelle, Materialien, Texturen (Welle 1)

Feldnamen und Aufbau stammen aus Librelancer (MIT), siehe `quellen.md`. "Belegt" heißt: an den Spieldaten gemessen.

| Was | Aufbau | Stand |
|---|---|---|
| Netz (`VMeshData`) | 16 Byte Kopf (Anzahl Gruppen, Indizes, Vertexformat, Vertices), 12 Byte je Gruppe, 16-Bit-Indizes, Vertices nach dem Format | belegt: alle 1852 Modelle laden, kein Dreieck zeigt aus seinem Netz hinaus |
| Basisvertex | Start des `VMeshRef` plus Start der Gruppe | belegt am Jäger `li_fighter`: nur so passen Dreiecke und Normalen zusammen |
| Netzname | CRC-32 über den kleingeschriebenen Namen, Tabelle mit vorzeichenerhaltendem Schieben | belegt: alle Verweise des Jägers finden ihr Netz |
| Dreiecke | von vorn gegen den Uhrzeigersinn, +Y oben, Schiffsnase entlang -Z | belegt am Jäger |
| Gelenke (`Cmpnd/Cons`) | `Fix`, `Rev`, `Pris`, `Sphere`, `Loose` mit Namen, Ursprung, Versatz, 3x3-Drehung zeilenweise | Aufbau belegt, Drehsinn am Bild geprüft; bei `Rev` und `Pris` dahinter Achse (im Raum des Elternteils), kleinster und größter Wert: belegt, die Bewegungen bleiben in diesen Grenzen |
| Bewegungen (`Animation/Script/<Name>`) | wie in `.anm` (unten), je Gelenk ein `Joint map`; Art 1 ist der Weg ab der Ruhelage in Radiant oder Metern, Art 4 die Drehung ab der Ruhelage | belegt an 181 Modellen; Räder springen von +π auf -π |
| Wer sie auslöst | vierter Wert von `docking_sphere`, `open_anim`, `bay_door_anim`, `use_animation` in `[Gun]` und `[InternalFX]`, `animation` in `[Room_Info]` | belegt |
| Material | `Type`, `Dt_name`, `Dc`, `Ec` (the light it gives itself, added to what reaches it, before the texture; used in rooms and scenes, not in flight yet); "Two" im Typ: beidseitig | vermutet für die Beidseitigkeit; `Ec`: named "Emissive Color" in `flmaterials.dll`, and measured on the set of the bar of Manhattan (median error of the light 0.09 with it, 0.32 without) |
| Texturen | DDS (DXT1, DXT3, DXT5, unkomprimiert) und TGA (Palette, 16, 24, 32 Bit), keine Lauflängen | belegt: 6847 von 6847 aus allen Texturbibliotheken dekodiert. In Modellen, Figuren und Effekten gelten die Zeilen einer TGA so, wie sie in der Datei liegen, das Kennzeichen für die Richtung im Kopf zählt nicht (`TgaRows::AsStored`): belegt an Gesichtern und Kleidung und an 300 von 334 TGA-Texturen der Raumszenen und an den Kanten der Himmel (Farbsprung zwischen zwei Texturen 12,5 statt 34,4) |

Schiffe stehen in `DATA/SHIPS/shiparch.ini`: `DA_archetype` ist das Modell, `material_library` die Materialdateien.

## Texte, Sternsysteme, Planeten (Welle 2)

| Was | Aufbau | Stand |
|---|---|---|
| Text-DLLs | PE-Datei, Abschnitt `.rsrc`: Verzeichnis Typ, Name, Sprache. Typ 6 Stringtabelle (Blöcke zu 16 Texten, UTF-16), Typ 23 HTML mit XML. Leser: `engine/assets/dll.cpp`, die DLL wird nie geladen | belegt |
| Textnummer (`ids_name`, `strid_name`) | (Stelle der DLL << 16) oder Nummer in der DLL. Stelle 0 ist `EXE/resources.dll`, die DLLs aus `[Resources]` folgen ab 1 | belegt: alle 2804 Namen der Systeme und ihrer Objekte werden gefunden |
| `universe.ini` | `[system]` mit `nickname`, `file` (relativ zum Ordner der Datei), `strid_name` | belegt: 53 Systeme laden |
| Systemdatei | `[Object]` mit `nickname`, `archetype`, `pos`, `rotate` (Grad). Schlüssel und Namen in beliebiger Schreibweise | belegt; Reihenfolge der Drehungen (Z, X, Y) aus Librelancer, nicht geprüft |
| `solararch.ini` | `[Solar]` mit `type`, `DA_archetype` (`.cmp`, `.3db`, `.sph`), mehrfach `material_library` | belegt |
| Planet (`.sph`) | Ordner `Sphere`: `Radius`, `M0` bis `M5` Materialnamen der sechs Würfelseiten (+Z, +X, -Z, -X, +Y, -Y), `M6` Atmosphäre | Aufbau belegt; Ausrichtung der Seiten am Bild ohne sichtbare Naht, nicht mit dem Original verglichen. Atmosphäre wird noch nicht gezeichnet |
| Sonnen | `type = SUN`, im Spiel Effekte | noch nicht gezeichnet, nur als Lichtquelle im Ursprung angenommen (vermutet) |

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

## Basen (Welle 5)

| Was | Aufbau | Stand |
|---|---|---|
| Szenenskripte `.thn` | setzen `duration`, `entities`, `events`. Meist übersetztes Lua 3.2 (Kopf `ESC Lua 32`, Zahlen als Text), davon nur 16 Befehle; 10 Dateien liegen als Lua-Text vor. Leser: `engine/data/script.cpp` | belegt: alle 1433 Dateien laden, 42234 Objekte |
| Konstanten darin | `CAMERA`, `SCENE`, `LIT_DYNAMIC` usw. sind Namen ohne Wert in den Daten; addierte Schalter bleiben als `A+B` erhalten | eigene Lösung |
| Ereignisse | `{ Zeit, Art, { Objekte }, { Werte } }`. Die Art steht als Name oder als Zahl da: 2 `SET_CAMERA`, 3 `START_SOUND`, 4 `START_LIGHT_PROP_ANIM`, 7 `START_SPATIAL_PROP_ANIM`, 8 `ATTACH_ENTITY`, 10 `START_MOTION`, 11 `START_IK`, 13 `START_PSYS`, 14 `START_PSYS_PROP_ANIM`, 15 `START_AUDIO_PROP_ANIM`. Leser als Zeitleiste: `engine/data/scene_script.cpp`, abgespielt von `engine/game/scene_run.cpp` | Zahlen aus Werten und Zielobjekten erschlossen; 215 Skripte unter `missions` und `scripts/story`, bei jedem Kameraschnitt wird eine Kamera gefunden |
| `START_SPATIAL_PROP_ANIM` | moves the first entity to `spatialprops`, or towards the second entity as that moves itself; `axisrot` = degrees and axis. `q_orient` is no quaternion: it holds the first four numbers of the 3x3 turn, so only the second entity counts | belegt, [original.md](original.md) |
| `param_curve` | `points = { time 0..1, value, slope in, slope out }`, cubic between two points; `pcurve_period` in ms repeats it, 0 or less stretches it over the duration | belegt |
| `ATTACH_ENTITY` | `flags`: 1 loop, 2 place, 4 turn, 8 look at, 0x20 offset in the space of the target, 0x40 child of the target, 0x80 keep the turn relative to it; `target_part` = hardpoint or bone | belegt |
| `START_MOTION` | `animation`, `start_time`, `trans_time` (blend in), `time_scale`, `weight`, `event_flags` 2 = loop. The way of the root bone moves the person for good; they stand at `floor_height` plus the `Root height` of the motion | belegt |
| `START_PATH_ANIMATION` | first entity along the `MOTION_PATH` in the second one, `start_percent` to `stop_percent` | Punkte belegt; that the path between them is a uniform Catmull-Rom curve is assumed |
| `START_SOUND` | plays the `SOUND` entity of that name, whose `template_name` is a nickname of the lists of sounds (spoken lines too: `story_sounds.ini`); `duration`, `start_time` in ms, `flags` 8 = `LOOP` | belegt, [original.md](original.md) |
| `START_AUDIO_PROP_ANIM` | `audioprops`: `attenuation` in decibels, `pan` in decibels off the other side | belegt |
| `LIGHT` entities | `lightprops`: `on` (`Y`/`N` or 1/0), `diffuse`, `ambient` (0..1, the ambient part reaches a surface whichever way it faces), `type` (`L_POINT`/1, `L_SPOT`/2, `L_DIRECT`/3), `direction` in the entity's own space, `range`, `atten` (constant, linear, quadratic), `cutoff` and `theta` (full outer and inner angle of a spot in degrees). `color` and `specular` are not used by us | belegt: 1965 lights in the scripts; spot cone and falloff as D3D takes them is assumed |
| `lt_grp` | every entity has one; a light lights only what has the same number (the names say so: `ambi_LtG00_char_*`, `ambi_LtG09_set_*`). People are mostly 0, parts of the sets 3, 9, 10, 23 and others | read from the data and the code, [original.md](original.md) |
| `flags` of a `COMPOUND` or `DEFORMABLE` | `LIT_AMBIENT` (2): the ambient reaches it; `LIT_DYNAMIC` (4): the lights of its group do; `HIDDEN` (16). About one in four writes the number. Nearly all have only `LIT_DYNAMIC`, the guests and dealers of the rooms without exception | belegt, [original.md](original.md) |
| `ambient` of a `SCENE` entity | three numbers 0..255. A room adds up those of its scripts (at most one is lit per base script). What a cut scene brings along takes the scene's instead, black too; the room's set keeps the room's. Story scenes hold black (95 of 133) or a grey of 128 to 163 | belegt, [original.md](original.md); that a room adds up is assumed |
| Cut-scene light against the original | `s062x` (planet `pl_06`) agrees within a few levels of 255; in `s003x` the mean colour of eight pictures is 0 to 6 levels above that of the video, close-ups of people among them (48, 42, 40 there, 54, 46, 44 here; 79, 74, 71 before the flags and `Ec` counted) | compared with a recording of the original |
| Lights marked `REFERENCE` in a scene | name a light of the room's set, which the scene then switches (112 of 116 are found in the set scripts); every other light of a scene is its own and goes with its entity | read from the data |
| `START_LIGHT_PROP_ANIM` | `lightprops` names what changes, over `duration` by `param_curve`; with a second entity the goal is what that light is like. `on` and `type` change when the way is done | belegt, [original.md](original.md) |
| `template_name` of a `COMPOUND` entity | a model of `PetalDB.ini`, or a dealer's ship or piece of goods of `Ships/rtc_shiparch.ini` and `Equipment/prop_equip.ini` (`rtcprop_*`, `stack*` and others), which bring their material libraries. `PlayerShip` there stands for the ship the player flies, with its hardpoint `HpMount` on the place of the entity; it is drawn although some scripts mark it `HIDDEN` | read from the data, the ship from the code ([original.md](original.md)) |
| `scene = all, ambient, <script>, TRAFFIC_PRIORITY` of `[Room_Info]` | the ships that fly past a city or a pad. They are not played; the script's light, camera and markers count, its models are left out, they would hang still | read from the data (32 lines) |
| `goodscart_script` of `[Room_Info]` | the scene an equipment dealer plays as one comes in: ship, carts and goods, which stay ([original.md](original.md)) | read from the data (19 rooms) and the code |
| `[Room_Sound]` of a room | `music`, `ambient`: the sounds that play while one is in the room, `<name>, oneshot` once; in a scene what the templates `backgroundmusic` and `backgroundambient` stand for | belegt |
| Two monitors | a story scene cuts twice: `userprops.Priority = Monitor_Moving_1` is the film, `Monitor_Static_1` the same with cameras that stand still, for slow computers | belegt |

### Handel und Spielstand

- Belegt: `EXE/NewPlayer.FL` ist die Vorlage eines neuen Spiels (500 Credits, Schiff `ge_fighter`). Die Datei beginnt mit `FLS1`, danach steht jedes Byte XOR `(("Gene"[i % 4] + i) % 256) | 0x80`; entschlüsselt ist sie eine INI.
- Belegt: `market_commodities.ini` listet je Basis `MarketGood = Ware, Rang, Ruf, Bestand von, Bestand bis, Art, Preisfaktor`. Art 0 kommt nur mit Bestand vor (die Basis verkauft), Art 1 nur ohne (die Basis kauft nur). Der Grundpreis steht in `goods.ini`, der Laderaum in `shiparch.ini` (`hold_size`).
- Vermutet: Preis = Grundpreis mal Faktor, gerundet; An- und Verkauf kosten an einer Basis gleich viel.
- Unser Spielstand ist dieselbe INI im Klartext (`autosave.fl` neben dem Programm), mit `money`, `base`, `ship_archetype`, `cargo` und, bei beschädigtem Schiff, `base_hull_status` (Anteil der Hülle, wie im Original). Dazu ein eigener Abschnitt `[Story]` (das Original liest ihn nicht): `done` (je beendete Story-Mission eine Zeile, in der Reihenfolge), `mission` (die laufende) `resume` (der Auslöser ihres letzten `Act_Save`) und `state` (mehrere Zeilen Hex: der ganze Stand der Mission an diesem Speicherpunkt, siehe unten). Geschrieben wird beim Landen, beim Start, beim Handel, bei jedem `Act_Save` und wenn eine Mission gelingt.
- Laden: mit `state` steht die ganze Mission wieder da wie am Speicherpunkt: Auslöser und Timer, Schiffe und ihre Befehle, Kampf, Beute, Funk, Fenster, Raumskripte, System und Spieler (Geld und Fracht wie damals, auch wenn danach noch gehandelt wurde). Derselbe Stand, den der Verlust des Schiffs zurückholt (`Story::io`, `core/archive.h`): ein eigenes Binärformat mit Versionsnummer (`kStateVersion`) und Prüfsumme, Funksprüche beginnen beim Laden von vorn. Ohne `state` (älterer Spielstand), bei anderer Version oder beschädigten Zeilen gilt der alte Weg: die Mission beginnt neu, nur der Auslöser aus `resume` wartet (`MissionRunner::resume`), Schiffe und Raumskripte fehlen. Ohne `resume` steht man auf der Basis, eine Mission läuft dann nicht weiter. Geprüft: `data_story_goes_on_from_a_save_point` (M01a) und `data_story_m12_lost_after_its_save_point` (M12).

### Händler für Ausrüstung und Schiffe

- Belegt: `market_misc.ini` (Ausrüstung) und `market_ships.ini` (Schiffe) haben je Basis dieselben `MarketGood`-Zeilen wie die Waren (Art 0: die Basis verkauft, Art 1: sie kauft nur; Ruf und Preisfaktor wie dort). Ein Schiffspaket (`category = ship` in `goods.ini`) nennt `hull = ...` und `addon = Ausrüstung, Hardpoint oder internal, Anzahl`; die Hülle (`category = shiphull`) hat Preis und Namen, `ship` führt zum Eintrag in `shiparch.ini`.
- Belegt: Ausrüstung kommt aus den `equipment`-Dateien, ihr Preis aus den `goods`-Dateien (`price`); ein Werfer bringt Raketen mit (`free_ammo = Munition, Anzahl`).
- Belegt: Ein Schiff nennt seine Aufhängepunkte mit `hp_type = Typ, Punkt, Punkt ...` (mehrfach). Eine Waffe trägt ihren Typ in `hp_gun_type`, ein Schild in `hp_type`; Nachbrenner, Minen- und Köderwerfer haben keinen eigenen Eintrag (`hp_thruster`, `hp_mine_dropper`, `hp_countermeasure_dropper`, so in den Schiffen). Triebwerk, Kraftwerk, Scanner und Traktorstrahl sitzen ohne Aufhängepunkt (`internal`). Die Schildklassen (`hp_fighter_...`, `hp_elite_...`, `hp_freighter_...`) tragen die Schiffsklasse im Namen; eine eigene Klassenprüfung gibt es nicht.
- Belegt: `hold_size`, `nanobot_limit` (Reparaturkits) und `shield_battery_limit` (Schildbatterien) im Schiff begrenzen, was es mitnimmt.
- Vermutet: Der Preis eines Pakets ist Hülle plus Ausrüstung. Die Rangzahl in der Liste meint die Stufe des Spielers, also `rank` im Spielstand: Die Lösungshefte nennen für M02, M03, M04, M05, M06, M08 und M09 die Stufen 3, 5, 7, 9, 11, 14 und 16, das sind genau die Werte, die `rank` im Original dann hat ([original.md](original.md)). Ein neues Spiel beginnt mit 0; was die Listen mit 1 kennzeichnen, gibt es ab M01b. Das Schiff wird zum Preis angerechnet, zu dem es verkauft wird (Hülle plus eingebaute Ausrüstung, ohne Abschlag), Ausrüstung ebenso beim Verkauf.
- **Rank of the story:** each mission raises `rank` to the value the original has while it runs (`rank_in_mission`, [original.md](original.md)): M01a 0, M01b 1, M02 3, M03 5, M04 7, M05 9, M06 11, M07 12, M08 14, M09 16, M10 to M13 17, free play from 18, rising with the worth (`PTough.ini`). Before M02 to M06, M08 and M09 the story waits until the player has gained enough worth ([original.md](original.md)); meanwhile the player flies free, takes jobs from the board, and has the rank of the next mission less one.
- **Counters without a room (virtual rooms), from the data:** 325 hotspots have `behavior = VirtualRoom` and `room_switch = Trader`, `Equipment` or `ShipDealer`: the dealer stands on the deck or in the bar. About 350 `ExitDoor` hotspots lead to such a counter of another room with `set_virtual_room`. `Visit::place()` names the counter one stands at, or the room (`data_a_deck_leads_to_its_counters`).
- Offen: Der Ruf (dritte Zahl der Zeile) wird nicht geprüft, weil der Spielstand die Gruppe der Basis nicht kennt. Ausrüstung des alten Schiffs geht nicht auf das neue über, sie wird mit angerechnet. Ein Ausbau wählt den Aufhängepunkt selbst (erster freier, der den Typ nimmt).
- Spielstand: `equip = Ausrüstung, Punkt` (ohne Punkt: innen) und `rank` stehen wie im Original; ohne `equip` fliegt das Schiff der ersten Mission.

### Figuren und Bewegungen

Felder nach Librelancer (MIT), die Richtungen der Matrizen an den Daten geprüft.

- `mbases.ini`: je Basis `[GF_NPC]` (Körper, Kopf, Hände) und `[MRoom]` mit `fixture = Figur, Marke, Skript, Art`. Die Marke ist ein `MARKER` der Raumszene, das Skript (`scripts/vendors/*_fidget.thn`) listet `START_MOTION`-Ereignisse.
- `.dfm` (UTF): `Cmpnd` nennt je Knochen Name, Datei und Nummer (Nummern haben Lücken), `Cons` die Eltern und den Gelenkursprung. `MultiLevel/Mesh0` enthält Ecken (`Point_indices`, `UV0_indices`), Punkte mit Gewichten (`Point_bone_first`, `Point_bone_count`, `Bone_id_chain`, `Bone_weight_chain`) und Dreiecksstreifen je Material.
- Belegt: `Bone to root` (9 + 3 Gleitkommazahlen) führt vom Modell in den Knochen; der Gelenkursprung liegt im Raum des Elternknochens (Abweichung 0 an zwei Körpern).
- Belegt: the joints in `Cons` also hold a turn at rest (3x3 at byte 140 for `Fix` and `Loose`, 152 for `Rev`, `Pris` and `Sphere`), and the turn of a motion comes on top. Bodies have none, all joints of heads and hands do; it equals the pose the mesh was made in (`data_joints_of_heads_and_hands_rest_as_made`).
- A `Sphere` joint ends in six floats after its turn: lower and upper limit for x, y and z, radians against the turn at rest. Only the eyes name limits (15 and 30 degrees), one body head besides; the other joints hold zeros.
- Heads: the body has `hp_neck` on the chest (`spine3`) and `hp_head` on `body_head`. A head is put where `hp_neck` has it as made and turns with `body_head`, so that nods and turns of the body motions and looks carry it (assumption from the data: 1005 body motions turn neck and head).
- Scene scripts, entity kinds by number: 11 `MOTION_PATH`, 13 `PSYS`. The `template_name` of a `PSYS` is a name of the effect tables, `[Effect]` or `[VisEffect]`: all 1551 under `scripts` resolve (`data_scene_effects_of_the_game_run`). `psysprops.sparam` is the value the effect is fed.
- Belegt: Der Halspunkt `hp_neck` eines Kopfes steht in einer Knochendatei, die `Cmpnd` nicht nennt. Kopf an `hp_neck`, Hände an `hp_left b` und `hp_right b` des Körpers.
- `.anm` (UTF): `Animation/Script/<Name>` mit `Root height` und je Gelenk `Channel`: `Header` = Anzahl, Abstand (negativ: jeder Schlüssel trägt seine Zeit), Art (1 Winkel, 2 Verschiebung, 4 Quaternion, 0x40 und 0x80 gepackt in 3 mal `int16`).
- Gespräche in der Bar: `[GF_NPC]` mit `room = bar`, `individual_name` (Textnummer) und `rumor = ab Stand, bis Stand, Gewicht, Textnummer`. Die Gerüchte sind Infokarten (XML in den DLLs), gezeigt wird der Inhalt der `<TEXT>`-Elemente. Bisher nur die Gerüchte ab `base_0_rank`, weil der Missionsstand noch nicht läuft. Belegt: in binären INI-Dateien sind die Nummern Zahlen, keine Texte. Who stands in the room: `[BaseFaction] npc` of the base, placed on the `Zg/NPC/m*/nn/A/*` markers of the set up to the room's `character_density` ([original.md](original.md)); the tag shows under the cursor or for the guest chosen with up and down.
- Offen: Übergänge zwischen zwei Bewegungen werden nur in Szenen gemischt, noch nicht bei den Leuten im Raum. Figures, sets and the props of a scene are lit per vertex.

## Effekte und Waffen (Welle 6)

Aufbau und Regeln stammen aus Librelancer (MIT), siehe `quellen.md`. "Belegt" heißt: an den Spieldaten gemessen. Leser: `engine/assets/effect.cpp` (ALE, Bildfolgen), `engine/data/arsenal.cpp` (INI), Simulation und Zeichnen: `engine/game/particles.cpp`.

| Was | Aufbau | Stand |
|---|---|---|
| ALE | UTF mit den Blättern `ALEffectLib/ALEffectLib` und `AlchemyNodeLibrary/AlchemyNodeLibrary` | belegt: 596 von 596 Dateien, 1213 Effekte |
| Knotenbibliothek | Version 1.1, Anzahl, je Knoten Klassenname (`uint16` Länge, auf gerade Länge gefüllt), dann Eigenschaften (`uint16` Art, `uint32` Kennung) bis Art 0. Arten: 1 Wahrheitswert (im Bit `0x8000` der Art), 2 `uint32`, 3 Gleitkomma, 0x103 Text, 0x104 zwei Mischfaktoren von Direct3D, 0x105 Transformation aus neun Kurven (Verschiebung, Drehung in Grad, Streckung), 0x200 Werte, 0x201 Farben, 0x202 Kurven mit Steigungen | belegt: alle Dateien gehen ohne Rest auf |
| Kennung | CRC-32 wie beim Netznamen, aber über den Namen in seiner Schreibweise; gilt für Eigenschaften, Knoten und Effekte | belegt: 5505 von 5505 Verweisen finden ihren Knoten |
| Effektbibliothek | Version 1.0 oder 1.1, je Effekt Name, bei 1.1 vier ungenutzte Zahlen, Teile (Kennzeichen, Knoten, Eltern, Nummer), Paare (Quelle, Ziel): Emitter zu Erscheinung, Erscheinung zu Feld. Kennzeichen 1 ist die Wurzel, an der das Spiel den Effekt befestigt. Manche Dateien nennen mehr Paare, als sie enthalten | belegt |
| INI zu den Effekten | `Freelancer.ini`, `[Data]` `effects` und `effect_shapes`: `[VisEffect]` (`alchemy`, `effect_crc`, `textures`), `[Effect]` (`vis_effect`, `vis_beam`), `[Texture] file` mit Texturen für alle | belegt: 1210 von 1218 `[VisEffect]` finden ihren Effekt |
| Texturen | `BasicApp_TexName` nennt eine Textur der Bibliotheken des `[VisEffect]` oder der gemeinsamen | belegt: 2522 von 2587 gefunden. Dass ein Name mit Endung (`.tga`) die Textur ohne sie meint, ist eine Annahme. Fehlt eine Textur, bleibt das Teilchen unsichtbar |
| Bildfolgen (`.txm`) | Knoten mit `FPS` und `Frame rects` (Textur, u1, v1, u2, v2); Textur n heißt `Name_n` | Aufbau belegt; v zählt von unten: belegt an `xp_herm` und `impact`, deren Explosion nur so mit dem Blitz beginnt und mit Rauch endet. Ob die Richtung bei einzelnen Teilchenbildern stimmt, ist nicht geprüft |
| Zweiter Parameter | Das Spiel gibt jedem Effekt einen Wert 0 bis 1 mit. Die Kurven des Triebwerks `gf_li_smallengine01` lesen sich so: bis 0,9 Schub, 0,9 bis 1 Aufladen des Reiseantriebs, 1 Reiseantrieb | belegt am Original, siehe `original.md` |
| Geschütze | `equipment/weapon_equip.ini`: `[Gun]` (`muzzle_velocity`, `refire_delay`, `power_usage`, `projectile_archetype`, `flash_particle_name`), `[Munition]` (`lifetime`, `hull_damage`, `energy_damage`, `const_effect`, `munition_hit_effect`, `motor`, `seeker`, `explosion_arch`), `[Motor]`, `[Explosion]` | belegt: 513 Geschütze mit Geschwindigkeit, Feuerpause und Schaden; 442 mit Mündungsblitz, 510 mit sichtbarem Geschoss, davon 92 nur als Strahl |
| Reichweite | Geschwindigkeit mal Lebensdauer, bei Raketen dazu der Weg durch den Motor | vermutet |

Regeln der Simulation, nach Librelancer und nicht am Original gemessen:

- Kurven und Werte über Zeit werden zwischen den Schlüsseln und zwischen den Sätzen des zweiten Parameters gemischt (Stufe, linear, anlaufend, auslaufend, beides).
- Emitter: `Frequency` Teilchen je Sekunde mit `InitLifeSpan` und `Pressure`, als Kegel um +Y, Kugel oder Quader. `InitialParticles` kommen zu Beginn dazu (Annahme, Librelancer lässt sie weg).
- Knoten ohne Eltern bleiben in der Welt stehen, wenn der Effekt eine Wurzel hat: so entstehen Spuren.
- Erscheinungen: Rechteck zur Kamera (`Basic`), längs der Flugrichtung (`Rect`), quer dazu (`Perp`), zwei gekreuzte Bänder durch die Teilchen (`FLBeam`). `MotionBlur` zieht einen Schweif von 0,03 m je m/s (in Librelancer nach Augenmaß gewählt).
- Mischfaktoren mit Ziel `ONE` oder `INVSRCCOLOR` werden addiert, alle anderen nach Alpha gemischt. Fern vor nah wird nur innerhalb einer Erscheinung sortiert.

Offen: von den Feldern wirken Schwerkraft und Luft (Annahme: sie weht längs +Y des Feldes; Radial, Turbulenz, Kollision und Staub fehlen), Netze (`FxMeshAppearance`) werden nicht gezeichnet, Untereffekte (`FxParticleAppearance`) siehe unten, `EmitCount`, `VelocityApproach`, `HToVAspect` und `ViewingAngleFade` werden nicht ausgewertet. Im Flug zeichnet `engine/game/battle_view.cpp` Mündungsblitz, Geschoss, Einschlag und Explosion; Strahlen siehe unten.

### Effects of ships, solars, trade lanes and jumps

Readers: `engine/data/ship_effects.cpp`, `engine/data/jump.cpp`, playing: `engine/game/space_effects.cpp`, the tunnel `engine/game/jump_tunnel.cpp`.

| What | Layout | Status |
|---|---|---|
| Engine | `[Engine]` `flame_effect`, `trail_effect`, `trail_effect_player`, at the hardpoints `HpEngine01` to `num_exhaust_nozzles` of the `[Ship]` | proven in the original |
| Thruster | `[Thruster]` `particles` at `hp_particles` of the thruster's own model, which hangs with `HP_child` at the hardpoint of the ship | proven in the data |
| Contrails | `[AttachedFX]` `particles` at the hardpoint of the loadout; with `use_throttle` the second parameter is the throttle | proven in the data, that it is the smoothed one is assumed |
| Trade lane | `[TradeLane]` `tl_ring_active` (lit ring), `tl_player_travel` (tunnel around the player), `tl_ship_travel`, `tl_ship_exit` (other ships), `activation_start` 750 m | keys proven; that a ring stays lit for two seconds after its last user is assumed |

| Stations, jump holes, satellites | `[AttachedFX]` of the `[Loadout]` of the object, else of its archetype, at the hardpoint of the solar model; drawn within the distance of the `[EffectType]`, measured from the effect | layout proven in the data. Effects on a turning part stand still |
| Jump gate | `[JumpGateEffect]` of the object's `jump_effect` (`fx/jumpeffect.ini`): `glow_ring_effect` i at `glow_ring_hp` i of the gate, `glow_create_time` i seconds after the start | keys proven; that the times count from the approach (900 m here) is assumed |
| Arrival | `[JumpShipEffect]` `jump_in_effect` at the player's ship and those that came through with it; `jump_done_effect_player` is not set | read from the code (`freelancer.exe` `0x005437d0`, `0x00504470`) |
| Sub-effects | a `FxParticleAppearance` draws nothing itself: each of its particles plays the effect `ParticleApp_LifeName` of the same file. The ring bursts of the tunnel are one (`tradelaneship01donut`, shot every 1.33 s), so trade lanes show them too | layout proven in the data. Assumed: the sub-effect is turned as the appearance is and ends with its particle; `ParticleApp_DeathName` and sub-effects of sub-effects are not played |
| Tunnel | `jump_out_tunnel_time` plus `jump_in_tunnel_time` seconds, `jump_tunnel_effect` around the ship, sizes and colours of the `[gate_tunnel]` named by the third value of `goto` | keys proven. The tube (bulges, streaks) is our own drawing; only the player's window waits, a flight without one jumps at once |

The `spin_accel` and `spin_max` of `[TradeLane]` have nothing to act on: see [original.md](original.md).

### Strahlen

Leser: `load_effect_catalogue` in `engine/data/arsenal.cpp`, Zeichnen: `engine/game/beam.cpp`. `[Effect] vis_beam` nennt einen `nickname` aus `fx/beam_effects.ini` (steht in `Freelancer.ini` unter `effects`, vor `effects.ini`).

| Was | Aufbau | Stand |
|---|---|---|
| `[BeamSpear]` | `tip_length`, `tail_length`, `head_width`, `core_width`, `tip_color`, `core_color`, `outter_color` (so geschrieben), `tail_color`, `head_brightness`, `trail_brightness`, `head_texture` (`ball`, `star`), `trail_texture` (`thin`, `wide`), `flash_size` | belegt: 51 Abschnitte, alle mit Längen, Breiten und Spurhelligkeit |
| `[BeamBolt]` | wie der Speer, dazu `core_length`, `sec_core_width`, `sec_core_color`, `sec_outter_color` | belegt: 4 Abschnitte |
| Zuordnung | 92 Geschütze haben einen Strahl als einziges sichtbares Geschoss, alle 92 finden ihren Strahl | belegt |
| `head_brightness` | bei 12 Photonenstrahlen 0 | belegt. Dass `head_brightness` den Kopf (Textur `ball`/`star`) und `trail_brightness` das Band meint, ist angenommen |

Das Bild ist eine eigene Deutung der Zahlen, nicht dem Original abgeschaut: ein Band (Außenfarbe, Breite `head_width`), eins darin (`core_color`, `core_width`), beim Bolzen ein drittes (`sec_core_*`). Es läuft von einer Spitze über `tip_length` auf volle Breite, hält sie über `core_length` (nur Bolzen) und geht über `tail_length` in `tail_color` über und aus. Es steht quer zur Blickrichtung und wird addiert. Der Kopf ist eine Raute der Größe `head_width` in `tip_color`. Annahmen: `sec_outter_color`, `flash_size` und die Texturen `head_texture`/`trail_texture` werden nicht benutzt; die Breite gilt als ganze Breite; das Geschoss steckt mit dem Kopf vorn. Hat ein `[Effect]` Teilchen und Strahl (`vis_effect` und `vis_beam`), kommt beides ins Bild.

## Kampf (Welle 6)

Leser: `engine/data/combat_data.cpp`, Kampfmodell: `engine/game/battle.cpp`, Computerpiloten: `engine/game/combat_pilot.cpp`, Einbau in den Flug: `engine/game/skirmish.cpp`.

| Was | Aufbau | Stand |
|---|---|---|
| Rumpf und Explosion | `shiparch.ini`: `hit_pts`, `explosion_arch`; `fx/explosions.ini`: `[explosion] effect` | belegt |
| Schild | `equipment/st_equip.ini`, `[ShieldGenerator]`: `max_capacity`, `regeneration_rate`, `offline_rebuild_time`, `offline_threshold`, `constant_power_draw`, `rebuild_power_draw`, `shield_type` | Aufbau belegt. Dass der Schild bei 0 ausfällt und mit dem Anteil `offline_threshold` wiederkommt, ist angenommen |
| Energie | `equipment/misc_equip.ini`, `[Power]`: `capacity`, `charge_rate`; je Schuss `power_usage` des Geschützes | belegt; der Verbrauch des Nachbrenners fehlt noch |
| Ausstattung | alle `loadouts`-Dateien aus `Freelancer.ini`: `equip = Ausrüstung, Hardpoint`; die Geschütze sitzen am Hardpoint des Schiffsmodells | belegt |
| Waffe gegen Schild | `equipment/WeaponModDB.ini`: `[WeaponType] nickname, shield_mod = Schildart, Faktor`; die Munition nennt `weapon_type` | Aufbau belegt |
| Regeln | `constants.ini`: `MUZZLE_CONE_ANGLE` (40), `[ShieldEquipConsts] HULL_DAMAGE_FACTOR` (0,5) | Werte belegt. Die Deutung als Winkel zwischen Nase und Schuss und als Anteil des Rumpfschadens, den der Schild von einem Geschütz ohne Energieschaden nimmt, ist angenommen |
| Reparaturkits und Schildbatterien | `cargo = Ausrüstung, Anzahl` im Loadout; `[RepairKit]` und `[ShieldBattery]` mit `hit_pts`; Tasten `G` und `F` (`USER_REPAIR_HEALTH`, `USER_REPAIR_SHIELD`) | belegt. Ein Druck füllt ganz auf, `hit_pts` ist die Menge je Stück, eine Batterie bringt auch den ausgefallenen Schild zurück ([original.md](original.md)). Verbrauchte Stücke sind weg, Nachschub gibt es beim Ausrüstungshändler |
| Feuern | rechte Maustaste (`USER_FIRE_WEAPONS`, `key = -2` in `KeyMap.ini`) und die Taste 222 (`USER_FIRE_FORWARD`); `R` wählt den nächsten Gegner (`USER_CLOSEST_ENEMY`) | belegt, dass die Datei sie nennt; dass -2 die rechte Taste meint, ist angenommen |
| Geschossflug | Geschwindigkeit des Geschützes plus die des Schiffs | angenommen |
| Raketen und Torpedos | `[Gun]`, dessen `[Munition]` einen `[Motor]` (`accel`, `delay`, `lifetime`) hat: 76 Stück, davon 4 mit `hp_gun_type = hp_torpedo_special_*`. Die Munition nennt `seeker` (`LOCK` bei 71, `DUMB` bei 5), `seeker_range`, `seeker_fov_deg`, `max_angular_velocity`, `detonation_dist`, `explosion_arch` (Schaden und `radius`) | belegt. Angenommen: `seeker_fov_deg` ist die ganze Öffnung (halber Winkel je Seite), `max_angular_velocity` ist rad/s, Munition aus dem Laderaum brauchen nur die 19 mit `requires_ammo = true`, die 57 Türme (`false`) nicht, die Rakete verliert die Zielverfolgung jenseits von `seeker_range`, ein gewähltes Ziel in Reichweite wird auch außerhalb des Kegels aufgeschaltet, der Sprengradius trifft alle Schiffe darin mit vollem Schaden (nur den Eigner nicht) |
| Munition im Laderaum | `cargo = Munition, Anzahl` im Loadout, die Munition heißt wie `projectile_archetype` des Geschützes | belegt (Loadout einer Kampagnenmission: 20 Raketen, 20 Täuschkörper) |
| Minen | `[MineDropper]` (`projectile_archetype`, `muzzle_velocity`, `refire_delay`), `[Mine]`: `lifetime`, `seek_dist`, `top_speed`, `acceleration`, `linear_drag`, `owner_safe_time`, `detonation_dist`, `explosion_arch` | belegt: 10 Abwerfer. Angenommen: die Mine wird nach hinten abgeworfen, bremst mit `exp(-linear_drag t)`, treibt auf das nächste feindliche Schiff in `seek_dist` zu (höchstens `top_speed`), zündet im Abstand `detonation_dist` von der Hülle, schont den Eigner `owner_safe_time` lang und verglüht nach `lifetime` ohne Knall |
| Täuschkörper | `[CounterMeasureDropper]` in `misc_equip.ini`, `[CounterMeasure]`: `lifetime`, `range`, `diversion_pctg`, `linear_drag` | belegt: 3 Abwerfer. Angenommen: der Körper wird nach hinten abgeworfen und zieht eine Rakete, die das abwerfende Schiff verfolgt und näher als `range` ist, mit der Wahrscheinlichkeit `diversion_pctg` auf sich (festgelegt aus den Nummern von Rakete und Körper, nicht zufällig); ist er verglüht, ist das Ziel verloren |
| Tasten | `USER_LAUNCH_MISSILES` Q, `USER_LAUNCH_TORPEDOS` Umschalt+Q, `USER_LAUNCH_MINES` E, `USER_LAUNCH_COUNTERMEASURES` C | belegt, dass die Datei sie nennt. Ein Druck startet einmal (Wiederholen bei gehaltener Taste fehlt) |
| Beute | `DATA/MISSIONS/LootProps.ini`: 434 `[mLootProps]` (`nickname`, `drop_properties = Prozent, a, b, c, größte, kleinste Anzahl`) und 124 `[PhantomLoot]` (`nickname`, `toughness_range = von, bis`, `percent_chance`, `num_to_drop = kleinste, größte`); `misc_equip.ini`/`select_equip.ini`: 29 `[LootCrate]` (`da_archetype` ist das Kistenmodell), Gegenstände mit `loot_appearance`, `lootable`, `volume`; `npcships.ini`: `level = dN` je Loadout (404 Schiffe, 115 mit Loadout) | Aufbau und Zahlen belegt: 432 von 434 Regeln nennen einen Gegenstand der Ausrüstungsdateien, 364 davon sind `lootable`, 70 haben über `loot_appearance` eine Kiste. Angenommen: das erste Feld ist die Chance in Prozent je Gegenstand, die beiden letzten sind größte und kleinste Anzahl, `a`, `b` und `c` (Schwellen der Spielerstärke aus `PTough.ini` und eine 0 oder 1) werden nicht ausgewertet; ein zerstörtes Schiff würfelt für jedes eingebaute Teil und jede Ladung (höchstens so viele, wie es hatte), die lootbar sind und eine Regel haben; das `[PhantomLoot]` gilt, wenn die Stufe `dN` des Piloten in `toughness_range` liegt (angenommen: gleiche Skala wie die Stufe). Der Würfel ist aus Schiffsnummer und Zeit festgelegt, nicht zufällig |
| Kisten im Raum | Kistenmodell aus `da_archetype`, Beute treibt mit 0,3 der Fahrt des Wracks davon und kommt zur Ruhe, verschwindet nach 600 s | eigene Werte (kein Wert in den Dateien) |
| Traktorstrahl | `[Tractor] ge_s_tractor_01`: `max_length` 1500, `reach_speed` 2000; im Loadout des Spielers | belegt. Taste `B` (`USER_COLLECT_LOOT`): der Strahl packt jede Kiste in `max_length`, Umschalt+B (`USER_TRACTOR_BEAM`) die nächste; Zugfahrt 150 m/s, Aufnahme bei 25 m, außerhalb der Reichweite lässt er los (alles eigene Werte, `reach_speed` wird nicht genutzt). Eine Kiste kommt nur mit, wenn ihr Volumen (`volume` mal Anzahl) in den Laderaum (`hold_size`) passt; was 0 sagt, braucht keinen Platz. Die Beute landet in `PlayerState.cargo`, auch Ausrüstung, die der Händler (noch) nicht zeigt |
| Throwing cargo out | `shiparch.ini`: `bay_door_anim`, `bay_doors_open_snd`, `bay_doors_close_snd`, `HP_bay_surface`, `HP_bay_external`; `USER_INVENTORY` (118, F7) in `KeyMap.ini` | proven, the course of it is in [original.md](original.md). The starting ship names no bay: it throws out at once and keeps its shield. The list is our own drawing. Our own rules: not on a trade lane; what has not left the bay when one docks, jumps, dies or saves stays aboard. Repair kits, shield batteries and ammunition cannot be thrown out yet |
| Ansehen | `DATA/MISSIONS/faction_prop.ini`: 55 `[FactionProps]` (`affiliation` = Gruppe, `legality`, `npc_ship`: etwa 400 NPC-Schiffe je Gruppe); `empathy.ini`: 55 `[RepChangeEffects]` (`group`, vier `event`: `object_destruction`, `random_mission_success`, `_failure`, `_abortion`, und 54 `empathy_rate = Gruppe, Anteil`, von -0,45 bis 1); `initialworld.ini`: 55 `[Group]` mit je 55 `rep = Wert, Gruppe` (die Gefühle der Gruppen untereinander, Werte wie -0,65, 0, 0,65, 0,91); `factionSets.ini` ist leer (12 Byte, keine Abschnitte) | Aufbau und Zahlen belegt (55 Gruppen, 25 unlawful und 30 lawful, jeder Abschlag für einen Abschuss ist negativ). Angenommen: ein Abschuss, den der Spieler macht, ändert das Ansehen bei der Gruppe des Opfers um dessen `object_destruction` und bei jeder anderen Gruppe um diesen Wert mal ihrem `empathy_rate` in der Zeile des Opfers, begrenzt auf -1 bis 1 (Missionsereignisse sinngemäß, noch nirgends angeschlossen). Feind ab -0,6, Freund ab 0,6 (die Dateien benutzen -0,65 und 0,65). Das Ansehen beim Neuen Spiel sind die `house`-Zeilen von `NewPlayer.FL` (55 Gruppen). Die Gruppe eines Schiffes kommt aus seinem Loadout über `npcships.ini` und `npc_ship` (147 Loadouts, bei 15 mit mehreren Gruppen die alphabetisch erste); bei Missionsschiffen und -solaren gilt die Angabe der Mission (`affiliation` im `[NPC]`, `faction` im `[MsnSolar]`). Nach einem Abschuss greifen lebende Schiffe der nun feindlichen Gruppen den Spieler an (nur in diese Richtung, Freunde werden nicht beruhigt). Schiffe und Solare einer Mission sind ausgenommen: bei ihnen gilt nur, was das Skript über den Spieler sagt (Annahme; mit dem Ansehen am Ende der Kampagne würde sonst in M13 Juni auf den Spieler schießen). Der Spielstand hält das Ansehen in `house`-Zeilen |
| Reiseantrieb | dabei schießt nichts, in der Handelsroute auch nicht | angenommen |

Rechnerpiloten starten eine Rakete alle 8 s, wenn der Gegner im Kegel des Suchkopfes steht (zwischen 100 m und neun Zehnteln der Reichweite), und werfen einen Täuschkörper, wenn eine Rakete sie in 800 m verfolgt; beides sind eigene Regeln. Marschstörer (`cruise_disruptor`, im Original Umschalt+E) sind hier Torpedos (Umschalt+Q) oder Raketen und richten nur Schaden an, ihre Wirkung auf den Reiseantrieb fehlt. Raketen treffen sich nicht gegenseitig und können nicht abgeschossen werden.

Eigene Vereinfachungen: kleine Schiffe trifft man in einer Kugel um das Schiff (0,7 mal die Kugel um den Modellkasten), Kanonenboote, Kreuzer, Schlachtschiffe und Stationen an ihrer `.sur`-Hülle (`engine/assets/solid.cpp`; flache Hüllen aus einem Dreieck enden an ihrem Radius). Schüsse gehen durch Stationen, Planeten und Felsen, Computerschiffe stoßen nirgends an. `[MsnLoot]` der Missionen (`Act_SpawnLoot`) ist nicht angeschlossen, `LootField::spawn` wartet darauf. Die Computerpiloten sind eigene Regeln (Feuerstöße, Zielfehler); von den Pilotendateien unter `DATA/MISSIONS` werden nur die Stufe (`level`) aus `npcships.ini` und die Gruppen gelesen. Wird das eigene Schiff zerstört, steht es auf der letzten Basis, wie es beim letzten Start von dort war; das Original lädt den Spielstand. In einer Mission geht es zu deren letztem `Act_Save` zurück.

## Weltraum (Welle 4)

| Was | Aufbau | Stand |
|---|---|---|
| SUR | `vers` und Gleitkommazahl 2.0; je Teil: CRC-32 des Teilnamens (0 = ganzes Modell), Blöcke `!fxd`, `exts`, `surf` (kompakte IVP-Oberfläche), `hpid`. Darin ein Baum aus Knoten (28 Byte), Hüllen (16 Byte Kopf), Dreiecke (16 Byte), Punkte (16 Byte). Aufbau nach treewyrm/freelancer (MIT), Leser: `engine/assets/sur.cpp` | belegt: alle Dateien mit Kopf laden (798 Dateien, 1365 Teile, 9111 Hüllen), 749 von 760 Teilen passen zu Modellteilen. 17 Dateien ohne Kopf sind Reste und werden übergangen |
| Kollision | die Hüllen als Ebenen, Schiff als Kugel; Planeten und Sonnen als Kugel | eigene Vereinfachung, an Kanten etwas zu weit |
| Flugwerte | Masse, Widerstand, Schub, Drehmoment, Trägheit und Kamera aus `shiparch.ini`, `engine_equip.ini`, `st_equip.ini`, `cameras.ini`, Ausstattung `msn_playerloadout` | belegt: 80 m/s Grundschub, 200 m/s mit Nachbrenner ergeben sich aus den Werten |
| Reisegeschwindigkeit | 300 m/s | belegt, Vorgabe des Originals (`original.md`) |
| Handelsroute | 2500 m/s | Annahme, in den INI-Dateien nicht gefunden |
| Tasten | `DATA/INTERFACE/KeyMap.ini` (BINI, je `[KeyCmd]` ein `nickname`, `key` mit Tastencode oder Buchstabe und Umschalter wie `SHIFT`, `control`, `ALT`) | belegt (Karte F6, Cockpit Strg+V). F5 und F9 (Schnappschuss) sind eigene Zutaten |
| Tasten umbelegen | `[controls]` in `freelancer.ini`, je Taste ein Name (`W`, `Shift+W`, `F2`, `RightMouse`, `none`; sonst `Key<Nummer>`); `mouse_sensitivity` 10 bis 100, Vorgabe 50 | Vorgaben wie bisher im Flug. Die Namen der Aktionen folgen `KeyMap.ini`, die Tabelle steht in `engine/config/keys.cpp`. Die Mausempfindlichkeit ist der Regler aus `optlist.ini` (Vorgabe 50, Gruppe Steuerung); wie das Original sie umrechnet, ist nicht bekannt, hier: halbe Empfindlichkeit, doppelter Weg bis zum vollen Ausschlag. Ein Joystick fehlt |
| Cockpit | `cockpit = ...ini` je Schiff in `shiparch.ini`; darin `[Cockpit] mesh, int_brightness, head_turn`. Das Modell (`.cmp`) hat einen Kameraknoten als Teil ohne Fläche (`cockpit cam` oder `cockpit camera`, mit `Fovx, Fovy, Znear, Zfar`), er ist das Auge. Am Schiff sitzt das Cockpit am Hardpoint `HpCockpit` | belegt: alle 40 Einträge mit Cockpit laden samt Kamera. Sichtwinkel aus `Cameras.ini` (`[CockpitCamera] fovx = 70`); dabei zeigt das Cockpit des Startschiffs nur einen Rand unten, ob das Original genauso aussieht, ist nicht geprüft. `int_brightness` und `head_turn` werden nicht genutzt |
| Andocken | `docking_sphere` in `solararch.ini` und der genannte Hardpoint | Aufbau belegt, Anflugseite eigene Regel (Ringe weg vom nächsten Planeten, `berth` weg von der Station). Own rules for the order to dock (FRL-6286), how the original gets past these is not traced: on the last leg the objects with `parent = <dock>` in the system file let the ship in with their station; after 20 s against something, or 60 s of sliding to and fro within 100 m, the ship steps aside and from then on starts no last leg from behind a station. If it stands again, it searches a way through the collision hulls to the start of the last leg (`game/way_round`, FRL-6379) and flies it; at an airlock also to the side behind it. Where there is no way, and against rocks of a field, it steps aside to the other sides and approaches from 1500 m out on the dock axis. The rock under a station (`Ku07_02_Asteroid`: the base of its `parent`, no `docking_sphere`) hands the order on to the station; that is our reading, not traced. Probed at all 479 docks from up to 14 sides 3000 m out: every one is reached from everywhere a ship can be. Not counted are places inside closed hulls (the hollow rock of `Ku07_02`, the shell of the lair) and the outside of the lair's core (`St02c`): the core is a closed hall, both ways into it end inside, and from there both airlocks are reached |
| Sprungtore | `goto = System, Ziel, Effekt` | belegt |
| Handelsrouten | `prev_ring` und `next_ring` je Ring | belegt |
| Asteroidenfelder | `[Asteroids] file, zone` in der Systemdatei; Feld-Datei mit `[Field] cube_size, fill_dist, empty_cube_frequency`, `[Cube] asteroid = Name, x, y, z, Drehung` und `[Exclusion Zones]`; Brocken aus `solar/asteroidarch.ini` | Aufbau belegt. Lage in halben Würfelkanten und Auswahl der leeren Würfel sind Annahmen; Würfel werden nicht je Ort gedreht, Billboards, Bänder und bewegliche Brocken fehlen |
| Nebel | `[Nebula] file, zone`; Datei mit `[Fog] near, distance, color` | Aufbau belegt, Einblenden am Rand eigene Regel. Wolkenschwaden, Außenhülle und Blitze fehlen |
| Zonenformen | `SPHERE`, `ELLIPSOID`, `BOX`, `CYLINDER`, `RING` | Quader als volle Seitenlängen, Zylinder entlang Y: Annahme |
| Himmel | `[Background] basic_stars, nebulae`; Materialtyp `Nebula` wird addiert, Typen mit `Oc`/`Ot` nach Alpha gemischt, Farben je Eckpunkt | am Bild geprüft |


## Missionen (Welle 6)

Je Story-Mission eine BINI-Datei `DATA/MISSIONS/<Name>/<Name>.ini`, 14 Stück (M01a, M01b, M02 bis M13). Zahlen stehen als Zahlen darin, nicht als Text. Leser: `engine/data/mission.cpp`, Ablauf: `engine/game/mission.cpp` und `mission_actions.cpp`, Schnittstelle zum Spiel: `engine/game/mission_world.h`.

"Belegt" heißt hier: alle 14 Dateien werden gelesen, und M01a und M01b laufen mit einem Stellvertreter für Spiel und Spieler bis zum Erfolg (`tests/test_mission_data.cpp`; 167 von 254 und 119 von 183 Triggern lösen dabei aus). Das belegt den Aufbau und die Verkettung. Was ein Argument bedeutet, ist aus Namen und Werten geschlossen und **nicht** am Original gemessen.

| Abschnitt | Inhalt |
|---|---|
| `[Mission]` | Titel und Angebot (Textnummern), Belohnung, `npc_ship_file` |
| `[Trigger]` | `nickname`, `InitState = ACTIVE` (wartet von Anfang an), `repeatable`, `Cnd_*` Bedingungen, `Act_*` Aktionen |
| `[MsnShip]` | Schiff: `NPC`, `label` (mehrfach), `position`, `orientation`, `rel_pos = Abstand min, Objekt, Abstand max`, `arrival_obj`, `jumper`, `random_name`, `init_objectives` (Befehlsliste) |
| `[NPC]` | Pilot: `affiliation`, `npc_ship_arch`, Stimme, Name, Kostüm. Schiff und Ausrüstung zum `npc_ship_arch` stehen in `npc_ship_file` oder `MISSIONS/npcships.ini` (`ship_archetype`, `loadout`) |
| `[MsnFormation]` | Form, Ort, `ship` je Mitglied (das erste führt), `label` |
| `[MsnSolar]` | Station, Wrack, Kiste: `archetype`, `loadout`, `faction`, Ort |
| `[ObjList]` | Befehlsliste eines Schiffs, der Reihe nach |
| `[Dialog]` | `line = Sprecher, Hörer, Sprachzeile[, Pause]`, eine nach der anderen |
| `[NNObjective]` | Missionsziel: `type = ids, Textnummer` oder `navmarker\|rep_inst, System, Textnummer, Textnummer, x, y, z[, Objekt]` |
| `[MsnLoot]` | Beute |
| `[MsnRandEnc]` | Zufallsbegegnungen der Mission; nur aufbewahrt, noch nicht ausgewertet |

### Ablauf

Ein Trigger ist aus, wartet oder hat ausgelöst. `Act_ActTrig` lässt ihn warten, `Act_DeactTrig` nimmt ihn zurück. Sind alle Bedingungen erfüllt, laufen die Aktionen der Reihe nach; mit `repeatable` wartet er danach wieder. Ereignisse (Abschuss, Treffer, Sprachzeile zu Ende, Landung) zählen nur, solange der Trigger wartet. `Act_ChangeState = SUCCEED` oder `FAIL, Textnummer` beendet die Mission. Annahme: ein Trigger löst je Schritt höchstens einmal aus.

Ein Name in Bedingungen und Aktionen ist ein Schiff, eine Station, ein `label`, eine Formation, `Player` oder ein Objekt des Systems. Die Groß- und Kleinschreibung zählt nicht.

### Bedingungen

| `Cnd_` | Argumente (Bedeutung meist vermutet) |
|---|---|
| `True` | keine |
| `Timer` | Sekunden seit Beginn des Wartens, auch auf einer Basis |
| `WatchTrigger` | Trigger, `ON`/`ACTIVE` (wartet), `OFF` (wartet nicht), `COMPLETE` (hat ausgelöst) |
| `Destroyed` | Ziel, Anzahl (-1 oder keine: dieser Verlust lässt keines übrig), Art, Täter. Art: `EXPLODE`, `SILENT` (angedockt, Lebenszeit um, weggenommen), `ALL` oder `ALL_IGNORE_LANDING` (beides, aber nur solange der Spieler im All ist; gilt auch ohne Angabe) |
| `DistShip` | `inside`/`outside`, a, b, Abstand[, Sekunden am Stück, `TICK_AWAY`] |
| `DistVec` | `inside`/`outside`, Name, x, y, z, Abstand[, Sekunden, `TICK_AWAY`] |
| `DistVecLbl` | `inside`, `any`, Label, x, y, z, Abstand |
| `HealthDec` | Schiff, Anteil, auf den die Hülle gefallen ist |
| `ProjHit`, `ProjHitShipToLbl` | Ziel, Treffer[, Schütze] |
| `CommComplete` | Sprachzeile |
| `SpaceEnter`, `SpaceExit`, `BaseEnter`, `BaseExit`, `LaunchComplete` | Start, Landung; Basis bzw. Schiff |
| `LocEnter`, `CharSelect` | Raum und Basis; Figur, Raum, Basis |
| `TLEntered`, `TLExited` | Schiff, Ring, nächster Ring; Schiff, Ausstieg[, Einstieg] (Reihenfolge angenommen: `TLExited(transport1, ANY, Ring_30)` in M01a geht nur so, Ring 30 ist der Anfang der Route) |
| `PlayerManeuver` | `Dock` mit Ziel oder `formation` (`inverse`: verlassen) |
| `NPCSystemEnter` | System, Schiffe |
| `RTCDone`, `MsnResponse`, `PopUpDialog` | Raumskript zu Ende, Angebot angenommen oder abgelehnt, Fenster geschlossen |

### Aktionen und Befehle

Vom Ablauf selbst oder über einen eigenen Aufruf der Schnittstelle: `ActTrig`, `DeactTrig`, `ChangeState`, `StartDialog`, `SendComm`, `EtherComm` (Funkspruch mit Gesicht), `SpawnShip`, `SpawnFormation`, `SpawnSolar`, `Destroy` (`SILENT` zählt nicht als Abschuss), `GiveObjList`, `RelocateShip`, `MovePlayer`, `SetInitialPlayerPos`, `SetVibe*` (wer wen wie sieht), `SetNNObj`, `PlayerCanDock`, `PlayerCanTradelane`.

Alle anderen Aktionen von M01a und M01b gehen mit ihren Argumenten an `MissionWorld::act` (`MissionActKind`); meldet das Spiel "nicht getan", merkt sich der Ablauf den Namen.

`[ObjList]`: `GotoVec`, `GotoShip`, `GotoSpline` (Flugart zuerst), `Dock`, `Follow`, `StayInRange` (Schiff oder Punkt, Abstand), `MakeNewFormation`, `BreakFormation`, `Delay`, `Avoidance`, `SetPriority`, `SetLifetime`.

`GotoSpline` has four points. The way goes from the second to the third, the first and the last only bend it: in M01a, M06 and M10 all 24 pairs of orders that follow each other join the third point of one to the second of the next. The curve itself is assumed (Catmull-Rom, `Fleet::follow_spline`). Flying all four points one after another made the rival of M06 zigzag and far too slow (FRL-5957).

### Anschluss an das Spiel

Code: `engine/game/story*.cpp` (Ablauf, Welt, Basis, Anzeige) und `engine/game/fleet*.cpp` (Schiffe der Mission). M01a läuft damit im Spiel vom Start bis zum Erfolg (`tests/test_story.cpp`). Belegt ist, was aus den Dateien kommt; die Deutungen hier sind **angenommen**:

- "Neues Spiel" beginnt M01a dort, wo der erste Trigger mit `SpaceEnter` es sagt: im Raum im System FP7 (belegt: so steht es in der Datei).
- Funk von `Player` spricht `trent_voice` mit Namensnummer 0.
- Ab einer Haltung von -0,5 wird geschossen. Kämpfer (`state_graph = FIGHTER`) greifen Feinde auf 2500 m an und lassen ab 4000 m ab.
- Befehle ohne Dauer (`MakeNewFormation`, `BreakFormation`, `Follow`, `StayInRange`, `SetPriority`) wirken sofort bei `GiveObjList`, auch wenn gleich eine neue Liste kommt. Eine neue Liste hebt `StayInRange` auf.
- `Dock` auf einen Ring: der zweite Name gibt nur die Richtung an.
- Wer einem Schiff folgt, steigt im selben Augenblick wie dieses in die Handelsroute, egal wie weit er weg ist.
- Formationen nach `DATA/MISSIONS/formations.ini`; der Spieler fliegt an einem festen Platz neben dem Führer. Further than 200 m from that place the ship looks once a second whether the straight way (3000 m ahead) is free of collision hulls; if not, it flies a way round them (`game/formation_way`, FRL-6721), rocks of a field not included. The original flies an order to go to the leader first, see [original.md](original.md); that ours does so for a moving leader too is our own rule.
- Die Ausrichtung eines Schiffs steht als Quaternion in der Reihenfolge w, x, y, z.
- Raumskripte (`AddRTC`) gelten ohne Zuschauer sofort als gespielt. Die Kamerafahrten im All (`CallThorn`, `StaticCam`, `RevertCam`) laufen immer mit, auch ohne Zuschauer.

Es fehlt: von der Mission gesetzte Stationen und Wracks werden nicht gezeichnet; Musik, Klänge, Ermahnungen (`Nag*`) und Zufallsverkehr; der Spielstand merkt nur den letzten Haltepunkt, nicht den ganzen Zustand der Mission.

### Eigenheiten der Dateien

- M01a nennt fünf Trigger, die es nicht gibt, M01b einen (belegt). Der Ablauf übergeht sie und führt sie in `dangling()`.
- M01a definiert drei Schiffe und eine Formation zweimal (belegt). Dass die erste Definition gilt, ist angenommen.
- Die Zahlen zu `REP_FRIEND_MAXIMUM` bis `REP_HOSTILE_MAXIMUM` (1 bis -1) stammen aus `content.dll` `0x06ec9530` ([original.md](original.md)).
- Pfade stehen mit einem oder zwei Backslashes darin (belegt).

### M01b und M02 im Spiel

`data_story_second_and_third_mission_flown` (`tests/test_story.cpp`) spielt M01a, M01b und M02 hintereinander mit dem Autopiloten des Tests, der nur Tasten, Maus und Befehle des Spielers benutzt (`MissionOutcome::Succeeded` ist belegt). Der Anschluss: `Voyage::follow_on()` startet nach dem Erfolg die Mission, die `[Mission]` als nächste nennt. Angenommen:

- M01b beginnt sofort auf der Basis, an der M01a endet (die Datei setzt den Start-Zustand auf aktiv). Die Anschlussmission wird nirgends angeboten.
- M02 wird in der Bar von Li01_01 angeboten: ein Raumskript ohne `autoplay`, das einen Angebotsdialog hat. Es beginnt, wenn der Spieler eine der Personen des Skripts anspricht (`[Char] npc`). Der Auslöser in der Datei ist `CharacterSelected`.
- `SetVibeOfferBaseHack` tut nichts: das Angebot bleibt offen, solange das Skript da ist.
- Wer in einer Datei kein Befehlsfeld bekam oder in `Delay` steht, schießt erst, wenn er getroffen wurde (`Fleet::waits`). Ohne das erschießen die Piraten das Gefängnisschiff in M01b sofort.
- Plattformen und Basen der Mission (`MsnSolar` mit Trefferpunkten) sind Ziele ohne Flug (`Armory::solar_spec`, `Skirmish::add_solar`); mit einem `loadout` feuern ihre Türme (`Battle::shoot_turrets`). `NNObjective ... History` löscht das aktuelle Ziel.
- `PlayerCanTradelane(false, A, B)`: Einsteigen ist nur bei A erlaubt, und die Fahrt muss an B enden, dem folgenden Ring oder dem Ende der Strecke (`Space::ride_ends_at`).
- Beim Sprung in ein anderes System bleiben die Schiffe, die ein wartender `NPCSystemEnter` nennt, beim Spieler und kommen neben ihm heraus (`Story::leave_system`, `Skirmish::carry`); alle anderen Schiffe der Mission bleiben zurück. Das Original macht es vermutlich anders.
- `SetOrient`: Quaternion w, x, y, z. `NNPath` zeigt ein Ziel an einem Punkt (`rep_inst`). `SetRep` setzt sofort, wie die Gruppe zum Spieler steht, als Zahl oder als Wort (`REP_...`); der Wert bleibt über das Ende der Mission hinaus. Für andere Schiffe (Juni, von Claussen) tut es nichts.
- Beute (`MsnLoot`, `SpawnLoot`) liegt als Punkt im Raum und wird aufgenommen, wenn der Spieler auf 150 m herankommt oder sie mit dem Traktorstrahl auf dessen Reichweite holt (`LootAcquired`, angenommen). Wo sie liegt: am Ort, an dem das genannte Schiff zerstört wurde. Einen Laderaum gibt es nicht, `RemoveCargo` nimmt sie nur aus dem Merker.
- Raumskript mit `start_room`, das sich nicht betreten lässt (Filmorte): läuft sofort und endet im Raum von `relocate_player` (M02: `s011x` in Li01_03).
- Befehl `Idle` hält ein Schiff an; für `Player` hält er das Schiff des Spielers an.
- `[MetaBehavior]` wird gelesen und nicht ausgeführt; kein Trigger nennt es.

Übergangen als erledigt: die `AddRTC`-Raumskripte (`M01_space_enter.thn`, `m01b_king_01.thn`, `m01b_11.thn`, die `.thn` von M02).

Nicht getan, aber nie vorgetäuscht: `CargoScanned` kommt im Spiel nicht vor, weil es keinen Frachtscan gibt. M02 hat dafür einen Zeitgeber (`convoy_timer`, 40 s), auf den der Lauf wartet. Darstellung ohne Wirkung: `SetTitle`, `SetOffer`, `NagDist*`, Musik.

### M03 bis M13

Alle elf werden gelesen. Was der Ablauf noch nicht kennt, meldet `mission_unhandled`; eine unbekannte Bedingung wird nie wahr. Gemeinsam gebaut (Welle 8):

- `SystemEnter` (neues System[, altes System]) und `JumpInComplete`: der Spieler ist durch ein Sprungtor gekommen, nach den Begleitschiffen. `PlayerLaunch` (`no_params`): Start von einer Basis.
- `HasMsn`: Der Spieler hat nie einen Auftrag neben der Geschichte, weil es keine Auftragstafel gibt: `HasMsn(no)` ist wahr, `HasMsn(yes)` nie (angenommen).
- `SetPriority` (`ALWAYS_EXECUTE`: hält nicht zum Kämpfen an, `NORMAL`: tut es). `Jumper`, `DisableFriendlyFire`, `DisableEnc` und `RpopTLAttacksEnabled` sind ohne Wirkung: Die Schiffe der Mission springen nie von selbst, schießen nicht nach Freund und Feind aus, und es gibt keine Zufallsbegegnungen.
- Befehl `FollowPlayer = Form, Schiff, Schiff, ...`: die Schiffe fliegen in der Form hinter dem Spieler (der Spieler führt, das erste Schiff nimmt Platz 1). `StayOutOfRange` wird gelesen und tut nichts.

Noch offen (`mission_unhandled`): nichts, für alle elf.

- Gelesen, aber vom Spiel nicht getan (`not_done`): Zufallsverkehr (`RandomPop*`, `EnableEnc`).

### M05 bis M07 im Spiel

Alle drei laufen von `Voyage::begin_mission` bis `SUCCEED`, zuerst mit dem Platzhalter-Spieler (`tests/mission_player`), dann vom Autopiloten geflogen (`tests/test_story_m05.cpp`, `data_story_m05_flown`, `data_story_m06_flown`, `data_story_m07_flown`). Der einzige Eingriff des Tests ist die Platzierung: nach `begin_mission` landet er mit `Voyage::land("Br04_01_Base")` auf der Basis, an der die Mission davor endet (`begin_mission` setzt M05 sonst in den Raum von Bw01). Sonst nur Tasten und Maus; nichts wird gesetzt oder geschenkt, es gibt keine Abkürzung.

Belegt (aus den Dateien oder gemessen):

- `DistCircle` (M06, Ringrennen): die Strecke ist eine Liste von `Br05_track_ring_*`, die Reihenfolge ergibt sich aus der Mission, nicht aus den Nummern. Der Ring zählt als erreicht auf 110 m an der Mitte; gemessen reicht ein Flug durch den Ring bis auf 108,7 m heran. Der Wert 110 ist angenommen, die Messung stützt ihn.
- `WatchVibe` kennt nur `eq`; die Stimmung kommt aus `SetVibe*`.
- `GiveMB` (und der Name `mb_to_Leeds`): das Verhalten ist in der Datei nicht definiert. Der Aufruf wird als `dangling` gemeldet und tut nichts. Dasselbe für Befehlslisten und Ziele, die kein Abschnitt hat (`ol_stay_put`, `stay_in_range_of_stokes`, `mlog_1a`).
- `[MetaBehavior]` wird jetzt gelesen (`Mission::behaviors`, Spitznamen), ausgeführt wird es nicht.

Angenommen:

- `InZone`: Es gibt keine Zone als Raumobjekt (`OBJECT_ZONE`), die der Ablauf kennt. Niemand ist darin, die Bedingung bleibt also falsch für `true` und wahr für `false`. M05 kommt ohne sie aus.
- `REP_NEUTRAL_HOSTILE` ist -0,3 (zwischen `REP_NEUTRAL` und `REP_HOSTILE_THRESHOLD`).
- Plattformen und Andockringe, die eine Mission mit `base` aufstellt (M05: Ring und Depot in Bw01, M06: die Bergbaustation), sind jetzt anfliegbar und andockbar (`Space::add_dock`, `Story::place_docks`). Sie haben kein Modell und keine Kollision, nur einen Ring von 150 m; sie lassen sich mit `T` anwählen (`Thing::added`). Wie das Original sie anzeigt, ist nicht bekannt.
- Wer in einer `GiveObjList(Player, FollowPlayer ...)` steht, fliegt hinter dem Spieler her (`Story::give_orders`). Damit fahren die Begleiter in M05 mit dem Spieler durch die Handelsrouten, und `TLExited(juni, ...)` wird wahr, bevor `LockManeuvers(false)` kommt.

Nicht getan (`not_done`, ohne Wirkung): `NNIds`, `NagDistLeaving`, `NagDistTowards`, `NagOff`, `PlayMusic`, `PlaySoundEffect`, `RandomPop`, `SetLifetime`, `SetOffer`, `SetTitle`. `Cloak` is done, see "Cloaked ships" below. `PlayerEnemyClamp` lenkt, wie viele Feinde den Spieler angreifen (siehe unten). Trotzdem bleiben die schweren Jäger (5800 und 10500 Hülle) gegen das Startschiff (1100 Hülle) stark; der Autopilot überlässt die Kämpfe den Begleitern, die nicht zerstört werden können (`Invulnerable`), und bleibt in ihrer Nähe.

Wie der Autopilot fliegt (Annahmen des Tests, nicht des Spiels):

- M06, Rennen: Er beginnt erst, wenn die Mission zählt (der Countdown), fliegt durch den Ring entlang seiner Achse (zuerst vor den Ring, dann hindurch) und bleibt bis zum nächsten Ziel auf dem Weg dahinter (der Ring zählt vor dem Durchflug). Das erste Rennen darf verloren gehen; die Mission läuft ein zweites.
- M06, ambush: enemies go for whoever is nearest when they first attack and do not let go (`Fleet::engage`, `Battle::fight`). To protect Quintaine the pilot flies 1500 m ahead of the convoy and is the nearest. As soon as the ambush drops its cloak it turns round behind `q_escort3`, who cannot be killed, and stays there (`behind_the_escort`). Flying on to the gunboat costs the ship within twenty seconds.
- M06, Sprungloch nach Br04: Die Gegner dort tun nichts, bis jemand nahe kommt (`Fleet::waits`); der Autopilot führt die Begleiter bis auf 2000 m heran.
- M07: Das Angebot liegt im Raum `Equipment` von Br04_01 (Skript mit `offer` und `autoplay`). In Bw08 muss der Spieler erst in die Bar, dann auf das Deck; in Ku03 in die Bar und wieder hinaus (`LocExit(Bar, Ku03_01_Base)` beendet die Mission).

Zeiten (echt, ein Lauf des Autopiloten, unsichtbar im Hintergrund): M05 etwa 105 s (rund 1950 Spielsekunden), M06 etwa 148 s (1479 Spielsekunden), M07 etwa 24 s (2022 Spielsekunden). Das Ziel „keine Abkürzung" ist erreicht: gesetzt oder geschenkt wird nichts.

### Cloaked ships

A ship or a solar whose loadout has a `[CloakingDevice]` starts cloaked, as in the original ([original.md](original.md)), and `Act_Cloak(label, false)` lets it appear (`Battle::set_cloaked`). Of the ships with a device in the 14 mission files nearly all are uncloaked by a trigger; the few that never are (M12: `nomad_i_*`, M06: `TL_hostile4`, M07: `Rh_chase_wing2_*`, M11: `hacker1`) are not spawned in the flights or stay hidden (not checked one by one).

While cloaked a ship is nobody's enemy, has none, is not drawn and cannot be hit. That shots pass through it is assumed, the rest is the original's.

The change takes the 4 to 10 seconds of the device (`CloakStats`, `Battle::fade`). Half cloaked a ship fights and is hit like any other, `BattleView` draws it after the solid ones with `Draw::opacity`. `cloakin_fx` or `cloakout_fx` plays within the distance its `[EffectType]` allows, and so does its sound (`snd_effect`, for example `cloak_rh_fighter`): the ship is heard if it is within that distance of the player's ship. All other effects obey their `[EffectType]` as well: they are drawn only within `pbubble` (near value) and bursts end after `run_time`.

Why it matters: in M13 the battleship `NomadCap3` waits at the hole to St03. Its trigger `check_cap` is switched on when the player comes within 2500 m, and only what is destroyed after that counts. Without the cloak the allies shot the ship down seconds earlier in some flights, and the mission stood still for good, for a player too.

### M03 and M04 flown in the game

The runner reads both missions without an unknown condition (`data_story_m03_and_m04_are_known_to_the_runner`). Both fly from `Voyage::begin_mission` to `SUCCEED` with the starting ship (`data_story_m03_flown`, `data_story_m04_flown_from_the_start`, `tests/test_story_m03.cpp`). Nothing is set or given, the player has no invulnerability. When the ship is lost the mission goes back to its save point, as for a player (M03 once in about 1950 s of game time; M04 twenty times in 2409 s, measured 2026-12-22 on the Mac). When this was measured the engine still handed back full kits and batteries with the ship; since FRL-5965 a loss has what the save point had.

Added to the runner, each as small as possible:

- `InTradelane(yes|no, ship)`: the runner keeps the set of ships on a trade lane (`LaneEntered` adds, `LaneLeft` and `Destroyed` remove). A ship that never entered one is not on it, so `InTradelane(no, ...)` holds at once (assumed).
- `TetherBroke(ship, player, distance, seconds, ...)`: true when the ship has been farther than the distance from the player for longer than the seconds. The third number is read and ignored (assumed, its meaning is not proven).
- `WatchVibe(from, to, level)`: the game has no feelings between ships of its own, the runner only remembers what `SetVibe` and its relatives set. Without a fourth value a negative level holds at or below it, a positive one at or above, and only after a set (M04); with `eq` as fourth value it holds on equality (M06).
- `[Constants]` in M04 has no entries, the section is read and skipped.
- `REP_NEUTRAL_HOSTILE` is `-0.3` (assumed, see M05 to M07). The name used to be unknown and was ignored; `-0.5` made the fleet in M02 shoot.
- The objective `History` still clears the current objective (assumed), unless the same trigger set an objective just before: then it is only a log entry (assumed). M04 sets one and files an empty one right after: the player sees no objective text then, the autopilot knows the section by the waiting triggers.
- Save points: after `Voyage::resume_mission` `LaunchDone` is reported before `SpaceEnter`, because the save points of the story (`launch_key_save_*`) wait for the launch.
- Losing the ship goes back to the whole mission as it was at the end of the tick of the last `Act_Save`: triggers, ships and their orders, the fight, loot, radio, the player's money and hold. The player's own ship is repaired (assumed), its repair kits and batteries are those of the save point. This copy lives in memory only. After a load the save still has just the trigger's name, and a loss before the next `Act_Save` goes back to that trigger as before (`data_story_m12_lost_after_its_save_point`).
- A replay from the save is the same fight to the tick, so the test autopilot plays differently after a loss: it first flies off to one side, in M03 it no longer flies ahead into the ambush, and in M11 it does not stop to fight on the way out of Li05. Before, these flights passed only because the old restore removed the ships.
- An order list given to a ship that follows another: a `Delay` at its head runs out as it does for a ship on its own. It used to stay for good, so Juni held fire in the ambush of M03.
- `PlayerEnemyClamp = a, b`: while more than `b` computer pilots go for the player, the others turn to another enemy in reach, looked at once a second; without one they stay, and all of them fire (`Battle::choose_again`). `b` is 2 until a mission sets it. As in the original ([original.md](original.md)), except for two parts:
  - `a` (with fewer than `a` pilots after the player they turn to the player) is not used, nor is the order of ship kinds in the pilot's list: with them the story cannot be flown, see [Target choice, measured](#target-choice-measured).
  - Warships, bases and transports are not chosen as the other enemy (assumed).

#### Target choice, measured

Both missing parts were built and flown on 2026-12-24 (FRL-6004, Windows, `FREELANCER_HESITATE` 0 to 5, one mission at a time), then taken out again. M05 to M07 were flown with the Defender and M08 with the Hawk, the ships of [the whole run](durchspielen.md). Flights won of 6:

| Mission | First number only | First number and ship kinds |
|---|---|---|
| M03, M04, M07, M08, M10, M11 | 6 | 6 |
| M05 | 0 | 0 |
| M06 | 3 | 3 |
| M09 | 5 | 5 |
| M12 | 0 | 6 |
| M13 | 3 | 6 |

- With the starting ship and both parts M05 to M08 are lost in every flight.
- A dearer ship does not settle it. Before M05 the whole run has 59,390 credits (71,214 before M06), enough for any ship the dealers sell at that rank with four level 6 guns. With both parts and `li_gun02_mark04`: `bf_package` won M05 3 times and M06 4 times, `be_package` M05 once and M06 3 times.
- With the ship kinds, `data_playthrough` hangs in M01a in all of `FREELANCER_LATE` 0 to 5. The mission goes on when one of the five attackers hits the Rheinland cruiser (`Cnd_ProjHit = r_cruiser`). Their list ranks fighters above capital ships, so they never aim at it, and in our flights they die before a stray shot hits it. The original chooses its candidates with further filters that are not read in full ([original.md](original.md)).
- The first number alone does not hang M01a.

#### Target choice with the hatred filter, measured

The mission files set `REP_HOSTILE_MAXIMUM` where ships are to go for each other: M01a sets it for the attackers against the cruiser. With the filter of the original (only those hated at -1 while one is in reach, [original.md](original.md)) M01a no longer hangs. Built and flown on 2026-12-25 (FRL-6171, Windows, `FREELANCER_HESITATE` 0 to 5, every flown case of M01a to M13), then taken out again. Missions lost in any of the six flights:

| Build | Lost |
|---|---|
| Engine as it is | M07 twice, M09 once |
| Whole choice: hatred, 5000 m, kind lists, keep or any, both numbers | M05, M06, M07 in all six |
| The same without the first number | M02, M06, M07 once each, M12 three times |
| The same, the nearest instead of any | M05 three times, M13 five times |
| The same, a new choice only when the target is gone | M02 three times, M06 once, M12 twice, M13 once |
| Engine as it is plus the hatred filter | M03 in all six |

- What loses M05 and M07 is the first number: with it off both are won. It was not measured again with a dearer ship.
- With the gunnery of the pilot files among computer ships too (burst, pause, cone, and the cone times a random number to the power `gun_fire_accuracy_power_npc`, mostly 3 or 6, as `0x062ea960` does) M03, M05 and M06 are lost in nearly every flight. The friends die, not only the enemies.
- Not tried: the leader's range, `field_targeting` and the flight from a stronger scene.

What kept M04 from being flown was in the engine:

- **Turrets**: gunboats, cruisers and battleships never fired. They now fire to every side at other warships and at bases, the kind their pilot's list names first (M04: the station), else the nearest. They do not fire at fighters, freighters or the player: when they did, M06, M09, M10 and M12 could not be flown. That is a limit of this engine, not what the original does.
- **Pilot files** (`MISSIONS/pilots_population.ini`, `pilots_story.ini`: `job_id`, `inherit`, `attack_preference` of the `[JobBlock]`), only partly read: a fighter goes for the nearest enemy, but leaves a transport alone while there is something its list ranks higher. Following the whole list got Juni killed in M05 and kept M07 from ending.
- **Armour** (`[Armor] hit_pts_scale`) multiplies the hull.
- **`SpawnFormation` with the name of one ship** spawns that ship; without it M04's battleship and cruisers never appeared.
- **`Invulnerable(ship, on, player_passes, share)`** is a floor, not a damage reduction: the hull does not fall below `1 - share` of its full value (0.9: a tenth is left); shields take full damage. With the second argument true the player's shots go through (M02: Ashcroft). Both readings are assumed. For the second argument the mission files fit without proving it: M02 sets it for Ashcroft, whom the player has to damage, and M10 sets it on the experimental ships at the yards (`blow_up_ex`) and takes it back later (`navpoint_16`, `secure_other_stations_*`). It is also set on some friendly ships (M01a `defender1`, M10 `Blood_Dragon_Assault_*`). No public source found that defines it (2026-12-19: the trigger reference of the lizup.ru wiki lists the types only). [Librelancer](https://codeberg.org/librelancer/librelancer) (MIT, read at a2f9c9fd: `ScriptedAction.cs`, `SHealthComponent.cs`, `DestructibleModel.cs`) keeps a hull floor too, a fixed 9%, and does not use the third argument. Before, `0.99` meant a hundredth of the damage, and an empty field read as 0.
- **Distances**: `DistShip` ignored its seconds when the line had five arguments (M04's leashes failed at once). "Outside" of a point counts only in the system of its trigger (M04 failed right after the jump).
- **Jumps**: a ship that a trigger of the new system wants near the player comes through the gate with them (Juni in Iw03).

Played with the autopilot (the plans are in the test file, only keys, mouse and what the screen offers). Besides the two full flights: M03 from the last save point before the battle at the station (`data_story_m03_goes_on_from_the_last_save`), M04 up to the chase (`data_story_m04_flown_to_the_chase`) and from the save point before the attack on the station (`data_story_m04_flown_from_the_save_to_the_station_attack`).

How the autopilot gets through, all of it things a player can do:

- Ambush of M03: the starting ship has 1100 hull, 600 shield and 272 damage per second, a pirate 1800 hull, 821 shield and about 1500 damage per second. The player flies ahead of the convoy to where the pirates come from and then back east, so the pirates follow the player and the escort shoots them down. A player who stays with the convoy loses `transport1` about 12 s after the ambush begins.
- Battle at the station in M03: the player watches from 3500 m. Flying among the big ships, the autopilot was shot down on every attempt.
- Docks the story keeps shut: the player stays with the convoy until Willard opens, and flies to California Minor until Juni has asked for the dock there.
- While M04 only wants survival the autopilot keeps away from the warships and near the friends; at West Point it waits in front of the lane entrance, so that the dock order takes it straight in.
- The jump gate of M04 lets nobody in until Juni is there: the autopilot flies to it instead of ordering the dock.
- One press of the repair kit or battery key fills up, with as many as that takes ([original.md](original.md)). The autopilot waits three seconds between two presses (`kMendPause`).

Money at the start of M03 in a campaign, from the game files: 500 (`NewPlayer.fl`) plus 2000 (M01a, `reward`), 3500 (M01b) and 5000 (M02) is 11000, or 11750 with the bonus of 750 that M01a pays to a player who shoots down most of the second pirate wave before Pittsburgh (`dst_Pitts_bounty`). `begin_mission` starts with 500 and `msn_playerloadout`. `reward` in `[Mission]` is paid once when the mission succeeds, as in the original (addresses in [original.md](original.md)). Of the 14 mission files only M01a names one, all others pay with `Act_AdjAcct`; no trigger pays the 2000 of M01a a second time. The flown test accepts exactly these two sums. The dealers of Li01 sell a light fighter package for 7600. The autopilot does not buy it: the starting ship gets through, and a flight with a bought ship was not tried.

Open:

- **`[GunBlock]` of the pilot files** (`gun_id`: burst, pause, shot interval, `gun_fire_accuracy_cone_angle`): applied to shots at the player (`Battle::open_fire`, `Battle::spread`). Among themselves computer ships shoot as before (burst and pause of 1.2 s), else the friends of M05, M06 and M08 lose their part (FRL-5267). `gun_fire_accuracy_power(_npc)` and `*_variance_percent` have no known meaning or were not tried.
- **Platforms and stations** (FRL-5957): every solar in a fight fires the guns of its `loadout` at enemies in range, each turret at the nearest one it can turn to, as in the original ([original.md](original.md), "Turrets of a station"). `HpTurret` hardpoints limit the turn, the joint of the gun model limits how far the barrel goes down. Simplified: a target is chosen at every shot and not once a second, the variances are left out, nothing checks for ships in between. Missile turrets launch too and wait the missile interval of the pilot, and the `[Armor]` of the loadout multiplies the hull of the solar.
- The turrets of transports do not fire. Letting the turrets of every ship that does not turn to fight fire at will was tried and dropped: it made M03 fail in the battle at the station.

Not done (`not_done`, never faked): scene cuts and cameras. A run of the stand-in player (`tests/mission_player`) across several systems is missing, it only knows Li01. No cheating in the test: nothing is set, only keys are pressed.

### M08 bis M10 im Spiel

`tests/test_story_m08.cpp` startet M08, M09 und M10 jeweils unmittelbar mit `Voyage::begin_mission` (ohne Vorgänger) und lässt den Autopiloten des Tests fliegen: nur Tasten, Maus und die Befehle, die ein Spieler hat; der Test liest Ziel und Schiffe und setzt während des Flugs nichts. Alle drei sind im Spiel bis `SUCCEED` geflogen (belegt). Der Läufer kennt alle drei Dateien (`mission_unhandled` ist leer, belegt).

**M08 (Ku01, Ku04, Ku06): von der Bar bis zum Erfolg geflogen.** `data_story_m08_flown` (belegt). Rund 930 s Spielzeit, 4 bis 8 s Rechenzeit.

- Beginn auf der Basis `Ku01_05_Base`, Angebot in der Bar (Raumskript mit Angebotsdialog, wie M02). Ausgang des Spiels: das Ziel `path` führt über Sprungtor und Handelsring; der Autopilot fliegt das Ziel an und gibt dort den Befehl F3.
- Der Spieler hält sich aus den Kämpfen heraus (`run_away`: vom nächsten Feind weg, solange Verbündete da sind, die nicht sinken können) und fliegt mit dem Transporter. Das ist eine Taktik des Tests, kein Eingriff.
- `not_done` am Ende (gelesen, nicht getan): `AdjHealth`, `NNIds`, `NagDist*`, `NagOff`, `PlayMusic`, `RandomPop`, `SetLifetime`, `SetOffer`, `SetTitle`. `unknown` ist leer.

**The ship for M08 to M10.** The starting ship (1100 hull) wins neither M09 nor M10. Both are flown with the **Hawk** (`bhe_package`) with `ku_gun01_mark01` on all six weapon hardpoints and the thruster `ge_s_thruster_03`, all of it sold on Kyushu (`Ku03_01_base`), about 121,000 credits. The markets sell the ship from level 13, the gun from 10 and the thruster from 2; the player is at 14 in M08 and at 16 in M09.

Measured 2026-12-23 on macOS with `FREELANCER_HESITATE=<n>` (no new order for n tenths of a second at each new objective):

| Mission | Ship | Won | Game time | Ships lost per flight |
|---|---|---|---|---|
| M09 | Hawk with thruster | 12 of 12 (n = 0 to 11) | 780 to 3201 s | 0 to 9, none in two flights |
| M09 | Hawk without thruster | 0 of 6 (n = 0 to 5) | not won within 6000 s | not counted |
| M10, enemies shooting by their data (FRL-5840) | Hawk with thruster | 12 of 12 (n = 0 to 11) | 1814 to 2648 s | not counted |

**With the armour of the solars (FRL-6071, 2026-12-24).** The `[Armor]` of a loadout multiplies the hull of a solar. Three flights had to change with it:

- M08: the platforms have 23,082 hull instead of 1603 and the friends alone do not destroy them in time. `data_story_m08_flown` now flies the Hawk, as the whole story does.
- M10: the battleships of Bw05 and Rh04 are left behind instead of fought (objective `NNObj_23833`, `NNObj_23915` and the way `B_*` to the jump hole). Won 6 of 6 with `FREELANCER_HESITATE` 0 to 5, 1318 to 1338 s.
- M11: who follows the player (`Follow Player`) no longer stays behind at a solar (platform, station) once the player is more than 4000 m away (assumed). Juni hammered at an armoured platform for ever and never came to the rendezvous.
- M11 in the whole run: the mission waits for every ship around the satellite (`mlog_10`, no marker), so the pilot flies to the ones that are left.
- M12: the flights now differ, and the pilot met its old weak spot more often: at the second shield generator it drew back only when the shield was gone, and was shot down in the crowd. It now draws back at half a shield once ten batteries are left. M12 flown alone won 7 of 8 (`FREELANCER_HESITATE` 0 to 7), 3 of 8 before.

`FREELANCER_LATE` says nothing about M09 flown alone: with 0 to 11 all twelve flights were the same one, each leg equally long, only shifted by the delay. The run of the whole story does vary with it.

**M09 (Ku06, Ku07): bis zum Erfolg geflogen.** `data_story_m09_flown` (belegt). Rund 670 s Spielzeit, wenige Sekunden Rechenzeit. Der Autopilot umkreist Ozu, fliegt die vier Generatoren mit offenen Waffen und seitlichem Ausweichen an, dockt am Bogen an, geht dort in Bar und Deck, fliegt nach Ku06 zurück und verlässt am Ende die `Cityscape` der Drachenbasis. Reparatursätze nimmt er früh (ab 85 % Hülle): Sind Schild und ein Drittel der Sätze verbraucht, setzt er sich mit dem Reiseantrieb ab und kommt aufgeladen zurück (`draws_back`).

**M10 (Ku06, Bw05, Rh01, Rh02, Rh04): flown to success.** `data_story_m10_flown` (verified on macOS and on Windows, there with `FREELANCER_HESITATE` 0 to 5 at 9875165 and 6819b7d). About 1780 to 2840 s of game time. The yards in Rh04 take about 80 s of it: one of the experimental ships has to be shot down to a tenth of its hull, and its floor under `Invulnerable(..., 0.99)` is a hundredth. Before the floor replaced the damage factor (see `Invulnerable` above) this part alone took about 3200 s.

**Why the flight of M10 ran out of time (FRL-5866).** On 2026-12-22 it failed at the limit of 6000 s on a Windows machine and passed on the Mac, from the same commit. It was flown with the Anubis, which has no thruster. The same commit flown in 16 variants on the Mac (`FREELANCER_LATE` 0 to 15) shows that it was a matter of luck:

- **The yards in Rh04:** the ship died there in 8 of 14 flights that got so far, up to four times in one flight. Each loss goes back to the save point behind Bruchsal and costs 400 to 600 s; the slowest win took 4470 s. That the Windows flight failed here is assumed from its log, which ends after Bruchsal.
- **Kyoto:** 2 of 16 flights lost the ship in the first battle and then docked and launched for ever. The pilot remembered the bar as visited, the story waited for it again. Fixed in d611d5a.

Two more dead ends of the pilot came up on later commits, both rare: circling one fighter in the battle at the start (fixed in FRL-5840), and docking for ever on New Berlin. There a scene moves the player into the bar; if that falls into the last tick before the pilot's next order, he launched before the story had seen him there (`room_m10`). The engine was not at fault.

Was das Spiel dabei in den Dateien liest und nicht tut (`not_done`), in M08 bis M10 zusammen: `AdjHealth`, `LightFuse`, `NNIds`, `NagDist*`, `NagOff`, `PlayMusic`, `RandomPop`, `RpopAttClamp`, `SetLifetime`, `SetNNState`, `SetOffer`, `SetPriority`, `SetTitle`.

Für die beiden Flüge im Spiel behoben (belegt durch die Läufe):

- `LockManeuvers(true)` ohne Freigabe (M09 am Bogen) endet jetzt mit dem Andocken. Vorher nahm das Schiff danach nie wieder einen Befehl an (`data_a_locked_dock_order_ends_with_the_dock`).
- Verbündete, auf die erst ein Trigger zwei Schritte nach der Ankunft wartet (M10: `Hakkera` in Bw05, über einen `Cnd_True`), kommen mit durch das Sprungtor.
- `PlayerCanTradelane(false, Ring_8, Ring_29)` in M10 nennt einen Ring, den es in Rh04 nicht gibt. Die Fahrt ab Ring 8 ist jetzt erlaubt (angenommen, so meint es die Datei); vorher blieb sie gesperrt.
- `GiveObjList(Player, Follow ...)` (M10, Geleit durch Von Claussen) hält das Schiff des Spielers wie in einer Formation beim genannten Schiff. Abstand und Versatz aus der Befehlsliste werden nicht beachtet.

Schon früher gebaut, damit M08 und M09 laufen:

- Beginn nicht im Planeten: Die Mission beginnt im System des ersten aktiven `NNPath` (`Story::start_system`, vorher das erste `SpaceEnter` mit System, das in M09 Ku07 ergab). Steht der Spieler dort am Ursprung in einem Himmelskörper, an dem man andocken kann (M09: `Ku06_01`), fliegt er von dessen Andockstelle aus los (`Voyage::begin_mission`); in einer Sonne (M08) bleibt er, wo er ist.
- `GiveObjList(Player, ...)`: Ein `FollowPlayer` darin lässt die genannten Schiffe hinter dem Spieler fliegen (`Fleet::give_to_player`); der Rest bleibt, was der Spieler tut. Wer so folgt, gilt als befehligt und kämpft von selbst (`ordered`), statt zu warten, bis er getroffen wird. Dasselbe gilt für Schiffe, die ein geschützter Anführer (`Invulnerable`) aus der Formation entlässt (M08: Ozu); entlassen andere Anführer, warten die Schiffe weiter, bis sie getroffen werden (angenommen; sonst kämpfen die Freunde in M07 gegen die Schlachtschiffe der Sperre und die Läufe dauern Stunden).
- Feindschaft nach Gruppe (angenommen): Zwei Schiffe, deren Gruppen in `initialworld.ini` den Wert -0,5 oder schlechter haben, sind einander feind, solange die Mission nichts anderes setzt (`Fleet::feel_by_group`). Vorher waren alle Schiffe der Mission neutral und griffen nur auf ausdrückliches `SetVibe` an.
- `REP_NEUTRAL_HOSTILE` ist -0,3 (angenommen, das Spiegelbild von `REP_NEUTRAL_FRIENDLY`).
- `PlayerCanDock(false)` sperrt das Andocken an Sprungtoren, bis die Geschichte es nahe dem Tor erlaubt (M09: unter 1000 m vom Tor). Der Autopilot fliegt darum bis auf rund 800 m heran und gibt erst dann F3.
- Der Ersatzspieler (`tests/mission_player`) springt durch Sprungtore (`SystemEnter`, `NPCSystemEnter`, `JumpInComplete`), landet bei `LocEnter` an der Basis und löst `LocExit` aus. Das Ziel `objective mlog_dock_with_base` in M09 ist in der Datei nicht definiert (belegt); der Test lässt genau dieses Wort bei `unknown` durch.

Annahmen, nicht belegt: der Wert -0,5 als Schwelle der Gruppenfeindschaft, `REP_NEUTRAL_HOSTILE = -0,3`, dass ein Schiff ohne Befehlsliste mit Anführer (nach `FollowPlayer`) von selbst kämpft.

**Ersatzspieler.** `data_mission_m08_runs_to_its_end` bis `data_mission_m10_runs_to_its_end` (belegt) durchlaufen jede Mission bis `ChangeState(SUCCEED)`, ohne Fehlschlag und ohne `unknown`.

Was der Ersatzspieler dafür lernte (alles im Test, nichts im Spiel): `Destroyed(..., ALL)` trifft auch Schiffe, die ein anderes Schiff jagt (nicht nur die des Spielers). Eine Begleitung (`FollowPlayer`) und die Schiffe, die ein `NPCSystemEnter` erwartet, fliegen mit dem Spieler. Wer eine Strecke fliegt, nimmt zuerst den näheren Wegpunkt (`DistVec`) und springt zuletzt durch ein Tor. Wiederholte Trigger (`REPEAT`) ruft er nur einmal an, damit sie ihn nicht wieder auf die Basis holen. Der Stand-in spielt nur die Reihenfolge, die er für die Datei braucht: Dass die Geschichte so im Spiel läuft, ist damit nicht gezeigt.

### M11 bis M13 im Spiel

Alle drei laufen durch den Stand-in (`tests/mission_player.h`) und im Spiel bis zum Erfolg. Belegt durch `tests/test_story_m11.cpp`.

Belegt, Stand-in: `data_mission_m11_runs_to_its_end`, `data_mission_m12_runs_to_its_end` und `data_mission_m13_runs_to_its_end` enden mit `Succeeded`; `mission_unhandled`, `unknown` und `not_done` sind leer.

Belegt, geflogen (Autopilot, `Voyage::begin_mission(name, nullptr)` ohne Kette, nur Tasten, Maus und die Befehle eines Spielers):

- **M11** (`data_story_m11_flown`, rund 1400 bis 1900 s Spielzeit): Angebot in Li04, Sprungloch nach Li01, Satellitenkampf, Geleit der Walker-Schiffe zum Tor, Sprung nach Li05, Gefängnisbasis, Flucht zurück bis zum Erfolg.
- **M12** (`data_story_m12_flown`, rund 600 s): Angebot in Li01_15, Versteck der Nomaden (St02, St02c), Kraftzelle mit dem Traktorstrahl, Schleuse, drei Schildgeneratoren, Sprungloch hinaus.
- **M13** (`data_story_m13_flown`, rund 2400 s): Verteidigung der Basis, die zwei großen Nomadenschiffe, Geleit zur Osiris, Sprungloch nach St03, vier Generatoren der Sphäre, St03b, zwei Generatoren der Stadt, Landung auf Manhattan. Danach kommt keine Mission mehr.

**The ship: the Anubis**, as for M10. Guides recommend exactly this ship after M10 ([loesungsweg.md](loesungsweg.md)). The test hands it over with full stocks before the mission begins and uses repair kits below 85 % hull. With the starting ship one dies in all three missions: the nomads have 4000 hull each and hit for 232.

Flights won with it (2026-12-22, Mac, the first order in space delayed by 0 to 0.5 s with `FREELANCER_LATE`, so that the fights differ; some variants still ended alike): M10 6 of 6, M11 6 of 6, M12 6 of 6, M13 6 of 6. Repeated on 2026-12-23 with `FREELANCER_HESITATE` 0 to 5: M11, M12 and M13 6 of 6 each. All of this was before the pilot data counted. With it, full repairs per key press and no limit on who fires (FRL-5840, 2026-12-23, same switch): M09 6 of 6, M10 12 of 12 (0 to 11), M11, M12 and M13 6 of 6 each.

What kept M12 and M13 from being won before, and where the fault was:

- M12, route: the pilot parked at the marker while the last shield generator was 3.4 km away. It now flies at the generators.
- M12, route: it fought for half a minute while the generators could not be hurt yet and had no batteries left afterwards. It now waits out of reach (`too_early`).
- M12, route: whether the flight was won hung on details as small as the number a ship has in the fight (won with 1 of 8 numbers). At the generators ten and more nomads shot at a ship that stood almost still, and a generator takes a whole charge of the guns. The pilot now waits out of reach for two to three and a half minutes, while the wing thins out the nomads (their reserves are finite), flies over the roof from one generator to the next and leaves to recharge in time (`Siege`): 72 of 72 flights over 18 numbers and 4 starting times (2026-12-23).
- M12, the lair again (FRL-6222): from some kept states the ship was lost 3 to 5 times at the shield generator on the far side from the waiting place. Its nomads stay around it while the ship waits out of reach (4 to 7 the whole time), and the ship dived into them when the waiting time ran out. The pilot now takes the generator with the fewest nomads around first. M12 flown from six kept states with `FREELANCER_HESITATE` 0 to 11 (Windows, 2026-12-26): 72 of 72 won, 6 ships lost, 1588 s at most; before, three of these states lost 45 ships in 36 flights, 4381 s at most.
- M12 flown alone, in time (FRL-6252): the countdown decides by seconds, on Windows and on Linux alike. With `FREELANCER_HESITATE` 0 to 11 the shield took 357 to 466 s in the flights that were won and 402 to 1193 s in those that ran out of time (4 of 12 on Windows, 5 of 12 on Linux), and another waiting time out of reach (50 to 90 s instead of 110) did not change that beyond the noise. `data_story_m12_flown` now loads the save of the launch as the whole run does: 12 of 12 on both (2026-12-26).
- M12, the lair in time (FRL-6339): waiting out of reach does not empty a generator, its guard stays until the player comes. The pilot now draws it away in passes on the cruise engine (`pilot/siege_m12.cpp`); numbers in [durchspielen.md](durchspielen.md).
- M12, countdown: ten minutes after the launch the lair collapses, and the way out from the save point at the core takes a minute and a half. Loading a save point stops the mission's countdowns (`MissionRunner::reset_countdowns`), as in the original ([original.md](original.md)), so a late save can still be won. The other armed triggers are restored with the rest of the state, which the original does not do. Before the core there is no save: there the pilot of the whole run loads the save from the start of the mission once the time cannot be enough.
- M11, route: the last stand in Li05 lasts 126 s whatever one does, and the nomads that hunt the player are replaced without end. Fighting on cost up to 30 ships, drawing back to recharge none in ten flights.
- M12, route: the order to dock slows the ship to 80 m/s 900 m before the hole, among sixteen nomads. It now goes in on the cruise engine and gives the order when it is there (`rush`).
- M13, engine: the cloak was missing, see "Cloaked ships".
- M13, route: on Manhattan the story ends on leaving the bar, the pilot stayed in it. And it could hang on the sphere on the way to a generator.
- M10, route: two ships circling each other never hit. After a minute without effect the pilot breaks off (`break_the_circle`), since FRL-5840 also in the battle at the start.

All 13 missions in a row, in one game from "New game" on: [durchspielen.md](durchspielen.md).

**Was der Testpilot selbst wissen muss** (alles im Test, nichts im Spiel): Wo die Mission keinen Marker setzt (Treffen mit der `Orillion`, Weg zur Sphäre), fliegt er zum genannten Schiff oder zur Systemmitte. In den Höhlen von M12 hat er feste Wegpunkte, weil er Wänden nicht ausweicht, und er setzt zurück, wenn er hängt. Bei den großen Schiffen und Generatoren greift er nur diese an, die Jäger wachsen nach.

Für die Flüge im Spiel behoben (belegt durch die Läufe):

- `[CollisionGroup]`-Zünder mit `death_fuse = false` zerstören ein Schiff nicht mehr. Vorher zählte jeder genannte Zünder, und die Generatoren von M12 gingen zu früh verloren.
- Aus einer Schleuse (`AIRLOCK_GATE`) kommt ein Schiff nicht in eine Wand: Steht vor der Öffnung etwas, kommt es auf der anderen Seite heraus (angenommen; die Schleuse im Kern des Verstecks).
- Der Verlust des Schiffs führt in das System des Speicherpunkts zurück, auch wenn man in einem anderen gestorben ist. Vorher blieb man auf dem Weg aus dem Versteck im falschen System und die Mission stand.
- Missionsbeute holt auch der Traktorstrahl.
- Ein Logbuch-Eintrag löscht das Ziel desselben Triggers nicht (`mission_log_entry_leaves_the_objective_of_its_trigger`).

Neu im Ablauf (belegt durch Stand-in und Flüge):

- Start in einer Basis: `Story::start_base` liest, wo die Mission auf den Spieler wartet (`BaseEnter`, `LocEnter(Raum, Basis)`), zuerst entlang der Trigger, die sofort feuern (`True`), sonst entlang der aktiven. `SpaceEnter`, `PlayerLaunch` und `LaunchComplete` heißen Start im Raum. M01a wartet von Anfang an auf eine Basis, beginnt aber im Raum; die Reihenfolge ist deshalb so.
- `relocate_player = Raum [Basis]`: der zweite Wert ist eine andere Basis (angenommen, für alle Skripte).
- Start von einer Basis meldet `BaseExit`, `PlayerLaunched` (Bedingung `PlayerLaunch`), `SpaceEnter` und danach `LaunchDone` (`LaunchComplete`; a `Player`, b Basis, c das Andockobjekt der Basis, M11 nennt dieses). Die Reihenfolge ist aus den Dateien abgelesen: In M12 hängt `PlayerLaunch` die Ankunft (`SpaceEnter`) auf, in M05 hängt `SpaceEnter` das Warten auf `LaunchComplete` auf. `LaunchComplete(Player, Ort)` trifft Basis oder Andockobjekt. Das Laden eines Speicherpunkts, der auf einer Basis gesetzt wurde, wirkt wie ein Start (`Story::lost`, `Voyage::resume_mission` startet von der Anfangsbasis der Mission): beide Ereignisse vor `SpaceEnter`.
- Schiffe, die durch ein Tor mitgenommen werden, melden nach dem Spieler `SystemEnter`; `leave_system` nimmt auch die Schiffe mit, auf die ein Trigger wartet, den ein wartender `SystemEnter` erst scharf macht.
- `DockRequest(Objekt)`: das Schiff dockt an (Auswahl und Befehl). Missions-Solare mit `base` sind andockbar, ohne Modell und ohne feste Wand (`Story::open_dock`).
- `[Trigger] system = ` (in M12 geschrieben `system St02`), `[MsnLoot] position` und `EncLaunched` werden gelesen; `EncLaunched` wird nie wahr (es gibt keine Zufallsbegegnungen).
- `SetNNObj(0)` heißt: kein Ziel (angenommen). `REP_NEUTRAL_HOSTILE` ist -0,3 (angenommen). Befehlslisten und Schiffe, die die Mission nennt und die es nicht gibt (M13 `dock_with_St01`, M11 `chaser3` und `chaser4`), melden `dangling`.
- Gelesen, nicht getan: `EnableEnc`, `DisableEnc`, `StayOutOfRange`.

Abweichungen und Hilfen: kein Teleport, keine gesetzten Zustände. Die einzige Hilfe ist das gekaufte Schiff (siehe oben).

## Random missions of the job board

Read by `data/jobs`, played by `game/job_offer` and `game/job` (FRL-5752). Addresses of the original's code are in [original.md](original.md).

- `MISSIONS/mbases.ini`: `[MVendor] num_offers = min, max` per base; `[BaseFaction]` with `mission_type = DestroyMission, difficulty from, to, weight` offers jobs.
- `MISSIONS/RankDiff.ini`: the difficulty that suits the player, by how far the story is. The step between M06 and M07 is missing in the file, the last value (38.98) is for after the story.
- `RANDOMMISSIONS/Diff2Money.ini` (difficulty to pay, straight lines between the points) and `NpcRankToDiff.ini` (per rank the difficulty of 1, 2, 3 ... ships).
- `RANDOMMISSIONS/VignetteParams.ini`: a tree from node 2. Decision nodes: first child yes, second no. Nodes limit by `Offer_group`, `Hostile_group`, `difficulty` and `allowable_zone_types`; `implemented = false` is out. `branch` only sorts by client.
- Texts: `offer_text`, `objective_text`, `Reward_text` and `Failure_text` are `[append | replace,] [singular | plural,] ids, arguments ...`. Placeholders `%F0v4` mean: first faction, form 4. The names stand in tables, one per grammatical form: factions 328680 + 100 * form, solars 329680 + 100 * form, loot 330680 + 100 * form, zones 331680 + 200 * form.
- `KillableSolars.ini`, `SolarFormations.ini`, `VignetteCriticalLoot.ini`: stations and platforms by faction and difficulty, where they stand, and the cargo of a target.
- Places: `[zone]` with `vignette_type` (`open`, `field`, `exclusion`) in the system files, `mission_type` says whether lawful or unlawful enemies may be there.
- Leaving the fight: 2,500 m from the waypoint, from the official guide (G in [quellen.md](quellen.md)). Its table of pay by level agrees with ours (level 2: about 2,600).
- Assumed: 60 seconds to come back, enemies appear from 5,000 m, the hostile faction and the zone, and that cargo to be destroyed may also be taken on board. The number of the map square uses 34 km per square divided by `NavMapScale`.
- The turrets of the stations and platforms fire, with a pilot that suits the difficulty ([original.md](original.md), "Turrets of a station"). Limits: reinforcements come once, jobs lie in the system of their base, and patrons in the bar offer none.

**Between two missions** that wait for money, the save names no mission and has `worth_due` in `[Story]`, the worth the next one waits for. **After M13** the story ends: the standings stay as the `SetRep` lines of its last triggers set them, the save has no mission any more. A new game starts with the standings of the `house` lines of `EXE/NewPlayer.FL`; in a save, `house = standing, faction` in `[Player]` holds them, `job = hex` the job taken. A job goes on at its way to the waypoint after a load, or on the way back if the cargo was on board.

## Levels of detail

`MultiLevel` of a part holds `Level0`, `Level1` ... (each its own `VMeshRef`, the finest first) and `Switch2`, one float more than there are levels: where each level starts and ends. The exporter's defaults are 0, 100, 1000 ... 1000000; the real distances are `LODranges` in `shiparch.ini`, `solararch.ini` and the equipment files.
