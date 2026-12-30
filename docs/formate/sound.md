# Sound, films, voices

## Sound, films, menu, hardpoints

| What | Layout | State |
|---|---|---|
| Sounds (`DATA/AUDIO/*.wav`) | RIFF with MP3 (format `0x55`, chunks `fmt`, `fact`, `trim`, `data`) or PCM 8/16 bit. Reader: `engine/assets/wave.cpp`, MP3 through anvil's `re/mp3.h` (dr_mp3) | proven: 1716 of 1716 decoded |
| `fact`, `trim` | `fact` = length in samples, `trim` = lead-in of the MP3 encoder, which is cut off | guessed, the lengths fit the file sizes |
| Films (`DATA/MOVIES/*.wmv`) | WMV2 and WMAv2 44.1 kHz stereo. Read with the Windows Media Format SDK (`wmvcore.dll`, loaded at run time) | proven: all three intro films. The headers of the two logo films name about 6 s more than the files hold (ffmpeg reads the same) |
| List of the intro films | `EXE/Freelancer.ini`, `[Startup]`, `movie_file` | proven |
| Menu texts | numbers in `EXE/resources.dll`: 1268 to 1273 main menu, 1901 to 1906 tabs of the options | proven on the German edition |
| Sounds of the interface | `AUDIO/SOUNDS/UI/ui_rollover.wav`, `ui_select_confirm.wav` | assignment guessed from the name |
| Menu music | `music_awe_and_wonderment` | guessed, it was not possible to listen to the original |
| Background of the menu | scene scripts `DATA/SCRIPTS/INTRO/*.thn`, compiled Lua 3.2 | open: until then the camera circles in the starting system (wave 5) |
| Hardpoints | per part `Hardpoints/Fixed/<Name>` and `Revolute/<Name>` with `Position` (3 floats) and `Orientation` (3x3, by rows) | proven: 2612 of them on 62 ship models, all rotations with length 1 |

## Sounds in flight and on bases

Reader: `engine/data/sounds.cpp`, played in `engine/game/flight_sound.cpp` and `engine/game/space_sound.cpp`.

| What | Layout | State |
|---|---|---|
| List of the sounds | `EXE/Freelancer.ini`, `[Data]`, entries `sounds`; in them `[Sound]` with `nickname`, `file` (relative to `DATA`), `attenuation`, `range`, `is_2d`, `pitch_bendable`, `crv_pitch`, `type` | proven: the named files can be decoded |
| Engine | `[Engine]` in the equipment: `character_start_sound`, `character_loop_sound`, `rumble_sound`, `engine_kill_sound`, `cruise_start_sound`, `cruise_loop_sound`, `cruise_stop_sound` | fields proven, the moment guessed from the name |
| Volume | `attenuation` and `rumble_atten_range` (idle, full thrust) in decibels | guessed, as is the even transition with the thrust |
| Weapons | `[Gun]`, `[MineDropper]`, `[CounterMeasureDropper]`: `projectile_archetype` names the ammunition, which names `one_shot_sound`; `dry_fire_sound` on the weapon | proven: every weapon with ammunition has such a sound. The call comes with combat |
| Rings and gates | `open_sound` in the solar archetype, played on the order to dock | field proven, the moment guessed |
| Trade lane, jump | fixed nicknames `tl_enter`, `tl_wind_int`, `tl_leave_successful`, `jump_out` | guessed |
| Target, launch, landing, afterburner | fixed nicknames `ui_target_change`, `engine_playership_launch`, `engine_playership_land`, `interior_thruster_sound` | guessed |
| Music of space | `[Music]` in the system file: `space`, `danger`, `battle`, each the nickname of a sound with `type = music` | proven: all 53 systems name all three, the sounds exist. Which of them plays, and when it may change, is in [original.md](../original.md); all looped, silent on a base and during a film (assumed). A `[Zone]` can name a `music` of its own, a mission can put its own in their place (`Act_PlayMusic`, [missions.md](missions.md)) |
| Base | fixed nicknames `ui_select_confirm` (change of room), `ui_rollover` (button), `ui_select_item` (person, goods), `ui_execute_transaction` (purchase), `ui_receive_money` (sale) | guessed |

Open: pitch (`character_pitch_range`, `rumble_pitch_range`, `crv_pitch`), distance and direction (`range`, sound cones; everything sounds as on your own ship), `close_sound`, cruise disruption and misfire, the whoosh of the lane rings passing, ambient sounds in space, the `danger` and `battle` music, the music of zones and the cross-fade between tracks.

## Radio and voices

Reader: `engine/data/voices.cpp`, the radio with its queue and its own window: `engine/game/comm.cpp`.

| What | Layout | State |
|---|---|---|
| Voice file (`DATA/AUDIO/<Stimme>.utf`) | UTF, under the root one node `0x%08X` per line with a RIFF file, mono: MP3 (format `0x55`, 11025 or 22050 Hz, with `fact` and `trim`), 112 nodes PCM at 44100 Hz. No Windows codec needed, `engine/assets/wave.cpp` is enough | proven: headers of all 23995 nodes read; the lines from M01a are decoded |
| Name of the node | the game's ID of the line name in lower case: CRC with polynomial `0xA001` (shifted to 30 bits), bytes swapped, two bits to the right, highest bit set (in Librelancer `FLHash.CreateID`) | proven: every line of all voice INIs named in `Freelancer.ini` is found |
| Voice INIs | `EXE/Freelancer.ini`, `[Data]`, entries `voices`; `[Voice]` with `nickname` or `extend`, then per line `[Sound]` with `msg`, `attenuation` (decibels, guessed), partly `duration` and `priority` (not read) | proven |
| Who speaks | mission: `[NPC]` `voice` and `individual_name`, `[MsnShip]` `NPC`. `Act_SendComm` and `[Dialog]` `Line`: sender, receiver, line. `Act_EtherComm`: voice, text number of the name, receiver, line | proven: all lines from M01a are in the voice of the sender |
| Voice of the player | `Player` speaks with `trent_voice` | guessed, all their lines from M01a are there |
