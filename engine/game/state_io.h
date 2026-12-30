// The members of the plain data a running mission is made of (core/archive.h); the classes that hide theirs have an
// io() of their own. Every change here or in one of those lists needs a new kStateVersion (game/story.cpp).
#pragma once
#include "core/archive.h"
#include "data/combat_data.h"
#include "data/save.h"
#include "game/battle.h"
#include "game/comm.h"
#include "game/lane.h"
#include "game/loot.h"
#include "game/permits.h"
#include "game/story.h"

namespace fl {

inline void io(Archive& a, ShipState& v) {
    a.raw(v);
}
inline void io(Archive& a, FlightStats& v) {
    a.raw(v);
}
inline void io(Archive& a, LaneRide& v) {
    a.raw(v);
}
inline void io(Archive& a, Trigger& v) {
    a.raw(v);
}
inline void io(Archive& a, Helm& v) {
    a.raw(v);
}
inline void io(Archive& a, Orders& v) {
    a.raw(v);
}
inline void io(Archive& a, MissionPlace& v) {
    a.raw(v);
}
inline void io(Archive& a, IniValue& v) {
    a(v.type, v.integer, v.real, v.text);
}
inline void io(Archive& a, MissionOrder& v) {
    a(v.kind, v.travel, v.target, v.names, v.points, v.offset, v.range, v.seconds, v.on, v.args);
}
inline void io(Archive& a, MissionEvent& v) {
    a(v.type, v.a, v.b, v.c);
}
inline void io(Archive& a, MissionObjective& v) {
    a(v.nickname, v.kind, v.system, v.ids, v.ids_more, v.position, v.target);
}
inline void io(Archive& a, StoryPopup& v) {
    a(v.title, v.body);
}
inline void io(Archive& a, MissionMusic& v) {
    a(v.tracks.space, v.tracks.danger, v.tracks.battle, v.motif, v.once, v.fade);
}
inline void io(Archive& a, CommLine& v) {
    a(v.voice, v.line, v.speaker);
}
inline void io(Archive& a, Permits& v) {
    a(v.dock, v.dock_except, v.lane, v.lane_except, v.locked, v.dock_maneuver, v.formation_maneuver,
      v.maneuvers_locked);
}
inline void io(Archive& a, ShieldStats& v) {
    a(v.capacity, v.regeneration, v.offline_threshold, v.rebuild_delay, v.constant_draw, v.rebuild_draw, v.type);
}
inline void io(Archive& a, PowerStats& v) {
    a(v.capacity, v.recharge);
}
inline void io(Archive& a, GunArch& v) {
    a(v.muzzle_velocity, v.refire_delay, v.power_usage, v.lifetime, v.hull_damage, v.energy_damage, v.blast_radius,
      v.motor_accel, v.motor_delay, v.motor_lifetime, v.seeks, v.needs_ammo, v.kind, v.ammo);
    a(v.seek_range, v.seek_cone, v.turn_rate, v.fuse, v.mine_seek, v.mine_speed, v.mine_accel, v.drag, v.safe_time,
      v.diversion, v.decoy_range, v.weapon_type, v.flash_effect, v.projectile_effect, v.hit_effect);
}
inline void io(Archive& a, GunMount& v) {
    a(v.weapon, v.gun, v.muzzle, v.seat, v.turn_low, v.turn_high, v.lift_low);
}
inline void io(Archive& a, Mounted& v) {
    a(v.item, v.hardpoint);
}
inline void io(Archive& a, CloakStats& v) {
    a(v.fitted, v.appear_time, v.vanish_time, v.appear_effect, v.vanish_effect);
}
// Without the hulls (solids): Skirmish::io has the armory give them back.
inline void io(Archive& a, ShipSpec& v) {
    a(v.arch, v.type, v.flight, v.hull, v.radius, v.shield, v.power, v.guns, v.explosion_effect);
    a(v.repairs, v.batteries, v.repair_hull, v.battery_shield, v.ammo, v.fitted, v.cargo, v.level, v.tractor_range);
    a(v.cloak);
}
inline void io(Archive& a, Gunnery& v) {
    a(v.burst, v.pause, v.interval, v.cone, v.turret_burst, v.turret_pause, v.turret_interval, v.missile_interval,
      v.missile_variance, v.reach, v.spread, v.npc_spread);
}
inline void io(Archive& a, Fighter& v) {
    a(v.spec, v.side, v.ship, v.hull, v.shield, v.energy, v.shield_down, v.alive, v.floor, v.player_passes);
    a(v.cloaking, v.cloak);
    a(v.repairs, v.batteries, v.ammo, v.external, v.orders, v.prefers, v.helm, v.breaking, v.ready, v.player,
      v.gunnery);
}
inline void io(Archive& a, Shot& v) {
    a(v.id, v.owner, v.mount, v.kind, v.gun, v.target, v.decoy, v.position, v.velocity, v.age, v.lifetime);
    a(v.hull_damage, v.energy_damage, v.weapon_type, v.projectile_effect, v.hit_effect);
}
inline void io(Archive& a, BattleEvent& v) {
    a(v.type, v.ship, v.by, v.position, v.weapon, v.effect, v.shielded);
}
inline void io(Archive& a, Crate& v) {
    a(v.id, v.item, v.count, v.position, v.velocity, v.age, v.pulled);
}
inline void io(Archive& a, Pickup& v) {
    a(v.item, v.count);
}
inline void io(Archive& a, Reputation& v) {
    a(v.standing);
}
// The player as they are; the mission and its own state are the save's business, not part of themselves.
// Reputation and job are not here: they live in the fight and the voyage and only the save file has them.
inline void io(Archive& a, PlayerState& v) {
    a(v.money, v.ship, v.base, v.cargo, v.rank, v.equipment, v.done);
}

}  // namespace fl
