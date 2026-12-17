#include "game/combat_pilot.h"

#include <algorithm>

namespace fl {
namespace {

constexpr float kTooClose = 120;  // turn away here
constexpr float kRejoin = 420;    // and come back from here
constexpr float kAligned = 0.2f;  // radians off the nose: good enough to open the throttle
constexpr float kOnTarget = 0.12f;
constexpr float kCruiseFrom = 2500, kCruiseUntil = 900;
constexpr float kStationReach = 150;  // closer than this a wingman matches the leader instead of chasing

float unit(float value) {
    return std::max(-1.0f, std::min(1.0f, value));
}

float angle_off(const ShipState& ship, Vec3 point) {
    const Vec3 way = normalize(point - ship.position);
    return std::acos(unit(dot(way, forward_of(ship))));
}

// Moves the throttle towards `wanted`, 0..1.
float throttle_to(const ShipState& ship, float wanted) {
    return unit((std::max(0.0f, std::min(1.0f, wanted)) - ship.throttle) * 10);
}

void set_cruise(Controls& controls, const ShipState& ship, bool wanted) {
    controls.toggle_cruise = wanted != (ship.cruise >= 0);
}

}  // namespace

Vec3 lead_point(const ShipState& shooter, const ShipState& target, float shot_speed) {
    const Vec3 way = target.position - shooter.position;
    const Vec3 drift = target.velocity - shooter.velocity;
    // |way + drift * t| = shot_speed * t
    const float a = dot(drift, drift) - shot_speed * shot_speed;
    const float b = 2 * dot(way, drift), c = dot(way, way);
    float meet = -1;
    if (std::fabs(a) < 1e-3f) {
        if (b < 0) meet = -c / b;
    } else if (b * b - 4 * a * c >= 0) {
        const float root = std::sqrt(b * b - 4 * a * c);
        const float first = (-b - root) / (2 * a), second = (-b + root) / (2 * a);
        meet = std::min(first, second) > 0 ? std::min(first, second) : std::max(first, second);
    }
    return meet > 0 ? target.position + drift * meet : target.position;
}

Controls turn_towards(const ShipState& ship, Vec3 point) {
    const Vec3 way = point - ship.position;
    const Vec3 nose = forward_of(ship);
    const Vec3 right = transform_direction(ship.rotation, {1, 0, 0}),
               top = transform_direction(ship.rotation, {0, 1, 0});
    const float side = dot(way, right), ahead = dot(way, nose);
    const float yaw = std::atan2(side, ahead);
    const float pitch = std::atan2(dot(way, top), std::sqrt(side * side + ahead * ahead));
    Controls controls;
    // The turn already under way is taken off, so that the nose does not swing past.
    controls.yaw = unit(yaw * 3 + ship.spin.y * 0.5f);
    controls.pitch = unit(pitch * 3 - ship.spin.x * 0.5f);
    return controls;
}

Controls fly_towards(const ShipState& ship, const FlightStats& stats, Vec3 point, float arrive) {
    const float distance = length(point - ship.position);
    if (distance <= arrive) {
        Controls stop;
        stop.throttle = -1;  // also ends the cruise engine
        return stop;
    }
    Controls controls = turn_towards(ship, point);
    const bool aligned = angle_off(ship, point) < kAligned;
    const bool cruise = ship.cruise < 0 ? aligned && distance > kCruiseFrom : distance > kCruiseUntil;
    set_cruise(controls, ship, cruise);
    if (!cruise) {
        controls.throttle = throttle_to(ship, aligned ? std::max(0.15f, (distance - arrive) / 300) : 0.0f);
        controls.thruster = aligned && stats.boost > 0 && distance > 800;
    }
    return controls;
}

Controls keep_station(const ShipState& ship, const FlightStats& stats, const ShipState& leader, Vec3 offset) {
    const Vec3 place = leader.position + transform_direction(leader.rotation, offset);
    const Vec3 way = place - ship.position;
    const float distance = length(way);
    const Vec3 nose = forward_of(leader);
    const bool leader_cruises = leader.cruise >= 0;
    Controls controls;
    if (distance > kStationReach) {
        const Vec3 ahead = place + leader.velocity;  // where the place will be in a second
        controls = turn_towards(ship, ahead);
        const bool aligned = angle_off(ship, ahead) < kAligned;
        const bool cruise = leader_cruises || (distance > kCruiseFrom && aligned);
        set_cruise(controls, ship, cruise);
        if (!cruise) controls.throttle = throttle_to(ship, aligned ? 1.0f : 0.3f);
        controls.thruster = !cruise && aligned && stats.boost > 0;
        return controls;
    }
    controls = turn_towards(ship, place + nose * 300);
    set_cruise(controls, ship, leader_cruises);
    const float top = stats.thrust / std::max(1.0f, stats.drag);
    const float wanted = length(leader.velocity) + dot(way, nose) * 0.5f;
    if (!leader_cruises) controls.throttle = throttle_to(ship, wanted / std::max(1.0f, top));
    controls.thruster = !leader_cruises && stats.boost > 0 && wanted > top * 1.1f && length(ship.velocity) < wanted;
    controls.strafe = unit(dot(way, transform_direction(ship.rotation, {1, 0, 0})) / 30);
    return controls;
}

AttackRun attack_run(const Engagement& engagement) {
    const ShipState& own = engagement.own;
    const Vec3 way = engagement.target.position - own.position;
    const float distance = length(way);
    AttackRun run;
    run.breaking = distance < (engagement.breaking ? kRejoin : kTooClose);
    const Vec3 aim = lead_point(own, engagement.target, engagement.shot_speed);
    run.helm.trigger.aim = aim;
    if (run.breaking) {
        // Away and to the side, at full speed.
        const Vec3 aside = transform_direction(own.rotation, {1, 0.5f, 0});
        run.helm.controls = turn_towards(own, own.position - normalize(way) * 300 + aside * 200);
        run.helm.controls.toggle_cruise = own.cruise >= 0;  // off
        run.helm.controls.throttle = throttle_to(own, 1);
        return run;
    }
    Controls& controls = run.helm.controls;
    controls = turn_towards(own, aim);
    const bool cruise =
        own.cruise < 0 ? distance > 2 * kCruiseFrom && angle_off(own, aim) < kAligned : distance > kCruiseFrom;
    set_cruise(controls, own, cruise);
    if (!cruise) {
        controls.throttle = throttle_to(own, distance > engagement.range * 0.6f ? 1.0f : 0.5f);
        controls.thruster = engagement.flight.boost > 0 && distance > engagement.range * 1.5f;
    }
    const float on = std::max(kOnTarget, std::atan2(engagement.target_radius, std::max(1.0f, distance)));
    run.helm.trigger.fire = distance < engagement.range * 0.95f && angle_off(own, aim) < on;
    return run;
}

}  // namespace fl
