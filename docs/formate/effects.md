# Effects and weapons

Layout and rules come from Librelancer (MIT), see `quellen.md`. "Proven" means: measured on the game data. Reader: `engine/assets/effect.cpp` (ALE, frame sequences), `engine/data/arsenal.cpp` (INI), simulation and drawing: `engine/game/particles.cpp`.

| What | Layout | State |
|---|---|---|
| ALE | UTF with the leaves `ALEffectLib/ALEffectLib` and `AlchemyNodeLibrary/AlchemyNodeLibrary` | proven: 596 of 596 files, 1213 effects |
| Node library | version 1.1, count, per node the class name (`uint16` length, padded to an even length), then properties (`uint16` kind, `uint32` ID) up to kind 0. Kinds: 1 boolean (in the bit `0x8000` of the kind), 2 `uint32`, 3 float, 0x103 text, 0x104 two blend factors of Direct3D, 0x105 transformation of nine curves (translation, rotation in degrees, scale), 0x200 values, 0x201 colours, 0x202 curves with slopes | proven: all files come out without a rest |
| ID | CRC-32 as for the mesh name, but over the name as it is written; holds for properties, nodes and effects | proven: 5505 of 5505 references find their node |
| Effect library | version 1.0 or 1.1, per effect the name, with 1.1 four unused numbers, parts (mark, node, parent, number), pairs (source, target): emitter to appearance, appearance to field. Mark 1 is the root the game fastens the effect by. Some files name more pairs than they hold | proven |
| INI for the effects | `Freelancer.ini`, `[Data]` `effects` and `effect_shapes`: `[VisEffect]` (`alchemy`, `effect_crc`, `textures`), `[Effect]` (`vis_effect`, `vis_beam`), `[Texture] file` with textures for all | proven: 1210 of 1218 `[VisEffect]` find their effect |
| Textures | `BasicApp_TexName` names a texture of the libraries of the `[VisEffect]` or of the shared ones | proven: 2522 of 2587 found. That a name with an extension (`.tga`) means the texture without it is an assumption. If a texture is missing, the particle stays invisible |
| Frame sequences (`.txm`) | node with `FPS` and `Frame rects` (texture, u1, v1, u2, v2); texture n is called `Name_n` | layout proven; v counts from the bottom: proven on `xp_herm` and `impact`, whose explosion only starts with the flash and ends with smoke that way. Whether the direction is right for single particle pictures is not checked |
| Second parameter | the game gives every effect a value 0 to 1. The curves of the engine `gf_li_smallengine01` read like this: up to 0.9 thrust, 0.9 to 1 charging of the cruise engine, 1 cruise engine | proven on the original, see `original.md` |
| Guns | `equipment/weapon_equip.ini`: `[Gun]` (`muzzle_velocity`, `refire_delay`, `power_usage`, `projectile_archetype`, `flash_particle_name`), `[Munition]` (`lifetime`, `hull_damage`, `energy_damage`, `const_effect`, `munition_hit_effect`, `motor`, `seeker`, `explosion_arch`), `[Motor]`, `[Explosion]` | proven: 513 guns with speed, pause between shots and damage; 442 with a muzzle flash, 510 with a visible projectile, 92 of those as a beam only |
| Range | speed times lifetime, for missiles plus the way by the motor | guessed |

Rules of the simulation, after Librelancer and not measured on the original:

- Curves and values over time are blended between the keys and between the sets of the second parameter (step, linear, ease in, ease out, both).
- Emitter: `Frequency` particles per second with `InitLifeSpan` and `Pressure`, as a cone around +Y, a sphere or a box. `InitialParticles` come on top at the start (assumption, Librelancer leaves them out).
- Nodes without a parent stay standing in the world if the effect has a root: that is how trails come about.
- Appearances: rectangle towards the camera (`Basic`), along the direction of flight (`Rect`), across it (`Perp`), two crossed bands through the particles (`FLBeam`). `MotionBlur` draws a tail of 0.03 m per m/s (chosen by eye in Librelancer).
- `DESTCOLOR` / `SRCCOLOR` multiplies each framebuffer channel by twice the corresponding tinted texture channel, clamped to 1. The `TV_Lines` effect in the opening Cityscape scene uses this pair (9, 3) with full alpha. The target factors `ONE` and `INVSRCCOLOR` use the existing additive approximation. Remaining pairs use alpha blending. Sorting from far to near happens only within one appearance.

Open: of the fields, gravity and air work (assumption: it blows along +Y of the field; radial, turbulence, collision and dust are missing), meshes (`FxMeshAppearance`) are not drawn, sub-effects (`FxParticleAppearance`) see below, `EmitCount`, `VelocityApproach`, `HToVAspect` and `ViewingAngleFade` are not evaluated. In flight `engine/game/battle_view.cpp` draws muzzle flash, projectile, impact and explosion; for beams see below.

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

### Beams

Reader: `load_effect_catalogue` in `engine/data/arsenal.cpp`, drawing: `engine/game/beam.cpp`. `[Effect] vis_beam` names a `nickname` from `fx/beam_effects.ini` (listed in `Freelancer.ini` under `effects`, before `effects.ini`).

| What | Layout | State |
|---|---|---|
| `[BeamSpear]` | `tip_length`, `tail_length`, `head_width`, `core_width`, `tip_color`, `core_color`, `outter_color` (spelled like this), `tail_color`, `head_brightness`, `trail_brightness`, `head_texture` (`ball`, `star`), `trail_texture` (`thin`, `wide`), `flash_size` | proven: 51 sections, all with lengths, widths and trail brightness |
| `[BeamBolt]` | like the spear, plus `core_length`, `sec_core_width`, `sec_core_color`, `sec_outter_color` | proven: 4 sections |
| Assignment | 92 guns have a beam as their only visible projectile, all 92 find their beam | proven |
| `head_brightness` | 0 for 12 photon beams | proven. That `head_brightness` means the head (texture `ball`/`star`) and `trail_brightness` the band is assumed |

The picture is our own reading of the numbers, not copied from the original: a band (outer colour, width `head_width`), one inside it (`core_color`, `core_width`), for the bolt a third (`sec_core_*`). It runs from a tip over `tip_length` to full width, holds it over `core_length` (bolt only) and passes over `tail_length` into `tail_color` and ends. It stands across the direction of view and is added. The head is a diamond of the size `head_width` in `tip_color`. Assumptions: `sec_outter_color`, `flash_size` and the textures `head_texture`/`trail_texture` are not used; the width counts as the whole width; the projectile sits with its head in front. If an `[Effect]` has particles and a beam (`vis_effect` and `vis_beam`), both get into the picture.
