#include "game/flight.h"

#include <algorithm>

namespace fl {
namespace {

constexpr float kThrottlePerSecond = 1.0f;
constexpr float kCruiseRate = 1.5f;  // how fast the cruise speed is reached, per second

// Exact solution of v' = rate * (target - v), so that any length of a step stays stable.
float approach(float value, float target, float rate) {
    return target + (value - target) * std::exp(-rate * kTick);
}

Vec3 approach(Vec3 value, Vec3 target, float rate) {
    return target + (value - target) * std::exp(-rate * kTick);
}

// The columns of a rotation drift apart with every turn.
void straighten(Mat4& rotation) {
    const Vec3 x = normalize({rotation.m[0][0], rotation.m[1][0], rotation.m[2][0]});
    Vec3 y{rotation.m[0][1], rotation.m[1][1], rotation.m[2][1]};
    y = normalize(y - x * dot(x, y));
    const Vec3 z = cross(x, y);
    const Vec3 columns[3] = {x, y, z};
    for (int i = 0; i < 3; ++i) {
        rotation.m[0][i] = columns[i].x;
        rotation.m[1][i] = columns[i].y;
        rotation.m[2][i] = columns[i].z;
    }
}

float axis(float input, float torque, float drag) {
    return std::max(-1.0f, std::min(1.0f, input)) * torque / drag;
}

void turn(ShipState& ship, const Controls& controls, const FlightStats& stats) {
    const Vec3 torque = stats.torque, drag = stats.angular_drag, inertia = stats.inertia;
    // Around +Y the nose goes left and around +Z the left wing goes down, hence the signs.
    ship.spin.x = approach(ship.spin.x, axis(controls.pitch, torque.x, drag.x), drag.x / inertia.x);
    ship.spin.y = approach(ship.spin.y, -axis(controls.yaw, torque.y, drag.y), drag.y / inertia.y);
    ship.spin.z = approach(ship.spin.z, -axis(controls.roll, torque.z, drag.z), drag.z / inertia.z);
    ship.rotation = ship.rotation * rotation_x(ship.spin.x * kTick) * rotation_y(ship.spin.y * kTick) *
                    rotation_z(ship.spin.z * kTick);
    straighten(ship.rotation);
}

void switches(ShipState& ship, const Controls& controls) {
    if (controls.toggle_engine) ship.drifting = !ship.drifting;
    if (controls.toggle_cruise) {
        ship.cruise = ship.cruise < 0 ? 0.0f : -1.0f;
        ship.drifting = false;
    }
    if (controls.reverse || controls.throttle < 0) ship.cruise = -1;
    if (controls.reverse) ship.throttle = 0;
    if (controls.throttle > 0) ship.drifting = false;
    if (ship.cruise >= 0) ship.cruise += kTick;
    ship.throttle = std::max(0.0f, std::min(1.0f, ship.throttle + controls.throttle * kThrottlePerSecond * kTick));
}

void push(ShipState& ship, const Controls& controls, const FlightStats& stats) {
    if (ship.drifting) return;
    const Vec3 forward = forward_of(ship);
    if (cruising(ship, stats)) {
        ship.velocity = approach(ship.velocity, forward * kCruiseSpeed, kCruiseRate);
        return;
    }
    float ahead = ship.throttle * stats.thrust;
    if (controls.reverse) ahead = -stats.thrust * stats.reverse_share;
    if (controls.thruster) ahead += stats.boost;
    const Vec3 right = transform_direction(ship.rotation, {1, 0, 0});
    const Vec3 force = forward * ahead + right * (std::max(-1.0f, std::min(1.0f, controls.strafe)) * stats.strafe);
    ship.velocity = approach(ship.velocity, force * (1 / stats.drag), stats.drag / stats.mass);
}

}  // namespace

void fly(ShipState& ship, const Controls& controls, const FlightStats& stats) {
    switches(ship, controls);
    turn(ship, controls, stats);
    push(ship, controls, stats);
    ship.position = ship.position + ship.velocity * kTick;
}

}  // namespace fl
