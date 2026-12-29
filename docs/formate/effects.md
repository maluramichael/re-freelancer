# Effekte und Waffen (Welle 6)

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

The `spin_accel` and `spin_max` of `[TradeLane]` have nothing to act on: see [original.md](../original.md).

### Strahlen

Leser: `load_effect_catalogue` in `engine/data/arsenal.cpp`, Zeichnen: `engine/game/beam.cpp`. `[Effect] vis_beam` nennt einen `nickname` aus `fx/beam_effects.ini` (steht in `Freelancer.ini` unter `effects`, vor `effects.ini`).

| Was | Aufbau | Stand |
|---|---|---|
| `[BeamSpear]` | `tip_length`, `tail_length`, `head_width`, `core_width`, `tip_color`, `core_color`, `outter_color` (so geschrieben), `tail_color`, `head_brightness`, `trail_brightness`, `head_texture` (`ball`, `star`), `trail_texture` (`thin`, `wide`), `flash_size` | belegt: 51 Abschnitte, alle mit Längen, Breiten und Spurhelligkeit |
| `[BeamBolt]` | wie der Speer, dazu `core_length`, `sec_core_width`, `sec_core_color`, `sec_outter_color` | belegt: 4 Abschnitte |
| Zuordnung | 92 Geschütze haben einen Strahl als einziges sichtbares Geschoss, alle 92 finden ihren Strahl | belegt |
| `head_brightness` | bei 12 Photonenstrahlen 0 | belegt. Dass `head_brightness` den Kopf (Textur `ball`/`star`) und `trail_brightness` das Band meint, ist angenommen |

Das Bild ist eine eigene Deutung der Zahlen, nicht dem Original abgeschaut: ein Band (Außenfarbe, Breite `head_width`), eins darin (`core_color`, `core_width`), beim Bolzen ein drittes (`sec_core_*`). Es läuft von einer Spitze über `tip_length` auf volle Breite, hält sie über `core_length` (nur Bolzen) und geht über `tail_length` in `tail_color` über und aus. Es steht quer zur Blickrichtung und wird addiert. Der Kopf ist eine Raute der Größe `head_width` in `tip_color`. Annahmen: `sec_outter_color`, `flash_size` und die Texturen `head_texture`/`trail_texture` werden nicht benutzt; die Breite gilt als ganze Breite; das Geschoss steckt mit dem Kopf vorn. Hat ein `[Effect]` Teilchen und Strahl (`vis_effect` und `vis_beam`), kommt beides ins Bild.
