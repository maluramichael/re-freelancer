# Missionen M08 bis M13 im Spiel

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

**M10 (Ku06, Bw05, Rh01, Rh02, Rh04): flown to success.** `data_story_m10_flown` (verified on macOS and on Windows, there with `FREELANCER_HESITATE` 0 to 5 at 9875165 and 6819b7d). About 1780 to 2840 s of game time. The yards in Rh04 take about 80 s of it: one of the experimental ships has to be shot down to a tenth of its hull, and its floor under `Invulnerable(..., 0.99)` is a hundredth. Before the floor replaced the damage factor (see `Invulnerable` in [missions-m03-m07.md](missions-m03-m07.md)) this part alone took about 3200 s.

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

**The ship: the Anubis**, as for M10. Guides recommend exactly this ship after M10 ([loesungsweg.md](../loesungsweg.md)). The test hands it over with full stocks before the mission begins and uses repair kits below 85 % hull. With the starting ship one dies in all three missions: the nomads have 4000 hull each and hit for 232.

Flights won with it (2026-12-22, Mac, the first order in space delayed by 0 to 0.5 s with `FREELANCER_LATE`, so that the fights differ; some variants still ended alike): M10 6 of 6, M11 6 of 6, M12 6 of 6, M13 6 of 6. Repeated on 2026-12-23 with `FREELANCER_HESITATE` 0 to 5: M11, M12 and M13 6 of 6 each. All of this was before the pilot data counted. With it, full repairs per key press and no limit on who fires (FRL-5840, 2026-12-23, same switch): M09 6 of 6, M10 12 of 12 (0 to 11), M11, M12 and M13 6 of 6 each.

What kept M12 and M13 from being won before, and where the fault was:

- M12, route: the pilot parked at the marker while the last shield generator was 3.4 km away. It now flies at the generators.
- M12, route: it fought for half a minute while the generators could not be hurt yet and had no batteries left afterwards. It now waits out of reach (`too_early`).
- M12, route: whether the flight was won hung on details as small as the number a ship has in the fight (won with 1 of 8 numbers). At the generators ten and more nomads shot at a ship that stood almost still, and a generator takes a whole charge of the guns. The pilot now waits out of reach for two to three and a half minutes, while the wing thins out the nomads (their reserves are finite), flies over the roof from one generator to the next and leaves to recharge in time (`Siege`): 72 of 72 flights over 18 numbers and 4 starting times (2026-12-23).
- M12, the lair again (FRL-6222): from some kept states the ship was lost 3 to 5 times at the shield generator on the far side from the waiting place. Its nomads stay around it while the ship waits out of reach (4 to 7 the whole time), and the ship dived into them when the waiting time ran out. The pilot now takes the generator with the fewest nomads around first. M12 flown from six kept states with `FREELANCER_HESITATE` 0 to 11 (Windows, 2026-12-26): 72 of 72 won, 6 ships lost, 1588 s at most; before, three of these states lost 45 ships in 36 flights, 4381 s at most.
- M12 flown alone, in time (FRL-6252): the countdown decides by seconds, on Windows and on Linux alike. With `FREELANCER_HESITATE` 0 to 11 the shield took 357 to 466 s in the flights that were won and 402 to 1193 s in those that ran out of time (4 of 12 on Windows, 5 of 12 on Linux), and another waiting time out of reach (50 to 90 s instead of 110) did not change that beyond the noise. `data_story_m12_flown` now loads the save of the launch as the whole run does: 12 of 12 on both (2026-12-26).
- M12, the lair in time (FRL-6339): waiting out of reach does not empty a generator, its guard stays until the player comes. The pilot now draws it away in passes on the cruise engine (`pilot/siege_m12.cpp`); numbers in [durchspielen.md](../durchspielen.md).
- M12, countdown: ten minutes after the launch the lair collapses, and the way out from the save point at the core takes a minute and a half. Loading a save point stops the mission's countdowns (`MissionRunner::reset_countdowns`), as in the original ([original.md](../original.md)), so a late save can still be won. The other armed triggers are restored with the rest of the state, which the original does not do. Before the core there is no save: there the pilot of the whole run loads the save from the start of the mission once the time cannot be enough.
- M11, route: the last stand in Li05 lasts 126 s whatever one does, and the nomads that hunt the player are replaced without end. Fighting on cost up to 30 ships, drawing back to recharge none in ten flights.
- M12, route: the order to dock slows the ship to 80 m/s 900 m before the hole, among sixteen nomads. It now goes in on the cruise engine and gives the order when it is there (`rush`).
- M13, engine: the cloak was missing, see "Cloaked ships" in [missions-m03-m07.md](missions-m03-m07.md).
- M13, route: on Manhattan the story ends on leaving the bar, the pilot stayed in it. And it could hang on the sphere on the way to a generator.
- M10, route: two ships circling each other never hit. After a minute without effect the pilot breaks off (`break_the_circle`), since FRL-5840 also in the battle at the start.

All 13 missions in a row, in one game from "New game" on: [durchspielen.md](../durchspielen.md).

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
