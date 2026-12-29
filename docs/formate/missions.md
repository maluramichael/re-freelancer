# Missionen (Welle 6)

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
- Formationen nach `DATA/MISSIONS/formations.ini`; der Spieler fliegt an einem festen Platz neben dem Führer. Further than 200 m from that place the ship looks once a second whether the straight way (3000 m ahead) is free of collision hulls; if not, it flies a way round them (`game/formation_way`, FRL-6721), rocks of a field not included. The original flies an order to go to the leader first, see [original.md](../original.md); that ours does so for a moving leader too is our own rule.
- Die Ausrichtung eines Schiffs steht als Quaternion in der Reihenfolge w, x, y, z.
- Raumskripte (`AddRTC`) gelten ohne Zuschauer sofort als gespielt. Die Kamerafahrten im All (`CallThorn`, `StaticCam`, `RevertCam`) laufen immer mit, auch ohne Zuschauer.

Es fehlt: von der Mission gesetzte Stationen und Wracks werden nicht gezeichnet; Musik, Klänge, Ermahnungen (`Nag*`) und Zufallsverkehr; der Spielstand merkt nur den letzten Haltepunkt, nicht den ganzen Zustand der Mission.

### Eigenheiten der Dateien

- M01a nennt fünf Trigger, die es nicht gibt, M01b einen (belegt). Der Ablauf übergeht sie und führt sie in `dangling()`.
- M01a definiert drei Schiffe und eine Formation zweimal (belegt). Dass die erste Definition gilt, ist angenommen.
- Die Zahlen zu `REP_FRIEND_MAXIMUM` bis `REP_HOSTILE_MAXIMUM` (1 bis -1) stammen aus `content.dll` `0x06ec9530` ([original.md](../original.md)).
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
