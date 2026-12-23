// What the INI files say about a jump: the effects a gate plays, the tunnel between two systems (docs/formate.md).
#pragma once
#include <map>
#include <string>
#include <vector>

#include "core/math.h"
#include "data/install.h"

namespace fl {

// One glow_ring_effect of a [JumpGateEffect] at its hardpoint of the gate, so many seconds after the jump began.
struct GateGlow {
    std::string effect, hardpoint;
    float at = 0;
};

struct JumpEffect {
    std::vector<GateGlow> glows;
    float out_tunnel = 0, in_tunnel = 0;  // seconds in the tunnel before and after the change of system
    std::string tunnel_effect;            // around the ship in the tunnel
};

// [gate_tunnel] of gate_tunnel.ini, as far as the engine draws it.
struct GateTunnel {
    float length = 20000, min_radius = 50, max_radius = 100;
    int rings = 200, sides = 12;            // num_t_steps, num_s_steps
    Vec3 min_rgb, max_rgb;                  // 0..1
    float max_speed = 0.08f, speed_up = 5;  // lengths per second, and the seconds until then
    float turn = 3;                         // degrees per second
};

struct JumpData {
    std::map<std::string, JumpEffect> effects;  // by nickname, lower case
    std::map<std::string, GateTunnel> tunnels;  // by nickname, lower case
    std::string arrival;                        // [JumpShipEffect] jump_in_effect: at a ship that comes out
};

// Throws std::runtime_error if a file is damaged.
JumpData load_jump_data(const Install& install);

}  // namespace fl
