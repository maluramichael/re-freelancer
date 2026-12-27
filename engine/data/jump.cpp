#include "data/jump.h"

#include <algorithm>

#include "assets/ini.h"
#include "core/files.h"
#include "core/math.h"
#include "core/text.h"

namespace fl {
namespace {

float value(const IniSection& section, const char* name, float fallback, size_t at = 0) {
    const IniEntry* entry = find_entry(section, name);
    return entry && entry->values.size() > at ? number(entry->values[at]) : fallback;
}

std::string word(const IniSection& section, const char* name, size_t at) {
    const IniEntry* entry = find_entry(section, name);
    return entry && entry->values.size() > at ? entry->values[at].text : std::string();
}

Vec3 color(const IniSection& section, const char* name) {
    return Vec3{value(section, name, 0, 0), value(section, name, 0, 1), value(section, name, 0, 2)} * (1.0f / 255);
}

JumpEffect jump_effect(const IniSection& section) {
    JumpEffect effect;
    for (size_t i = 0; !word(section, "glow_ring_effect", i).empty(); ++i)
        effect.glows.push_back({word(section, "glow_ring_effect", i), word(section, "glow_ring_hp", i),
                                value(section, "glow_create_time", 0, i)});
    effect.out_tunnel = value(section, "jump_out_tunnel_time", 0);
    effect.in_tunnel = value(section, "jump_in_tunnel_time", 0);
    effect.tunnel_effect = word(section, "jump_tunnel_effect", 0);
    return effect;
}

GateTunnel gate_tunnel(const IniSection& section) {
    GateTunnel tunnel;
    tunnel.length = value(section, "z_range", tunnel.length);
    tunnel.min_radius = value(section, "min_radius", tunnel.min_radius);
    tunnel.max_radius = value(section, "max_radius", tunnel.max_radius);
    tunnel.rings = to_int(value(section, "num_t_steps", static_cast<float>(tunnel.rings)));
    tunnel.sides = to_int(value(section, "num_s_steps", static_cast<float>(tunnel.sides)));
    tunnel.min_rgb = color(section, "min_rgb");
    tunnel.max_rgb = color(section, "max_rgb");
    tunnel.max_speed = value(section, "max_speed", tunnel.max_speed);
    tunnel.speed_up = value(section, "time_to_max_speed", tunnel.speed_up);
    tunnel.turn = value(section, "min_rotation", tunnel.turn);
    return tunnel;
}

}  // namespace

JumpData load_jump_data(const Install& install) {
    JumpData data;
    for (const DataFile& file : install.data_files) {
        if (file.path.empty() || (file.key != "jump_effect" && file.key != "gate_tunnels")) continue;
        for (const IniSection& section : parse_ini(read_file(file.path))) {
            const std::string nickname = lower(text_value(section, "nickname"));
            if (same_name(section.name, "JumpGateEffect")) data.effects[nickname] = jump_effect(section);
            if (same_name(section.name, "gate_tunnel")) data.tunnels[nickname] = gate_tunnel(section);
            if (same_name(section.name, "JumpShipEffect")) data.arrival = text_value(section, "jump_in_effect");
        }
    }
    return data;
}

}  // namespace fl
