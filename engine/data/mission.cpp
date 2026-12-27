#include "data/mission.h"

#include <stdexcept>

#include "core/files.h"
#include "core/math.h"
#include "core/text.h"

namespace fl {
namespace {

std::string word(const IniEntry& entry, size_t at) {
    return at < entry.values.size() ? entry.values[at].text : std::string();
}

float amount(const IniEntry& entry, size_t at) {
    return at < entry.values.size() ? number(entry.values[at]) : 0.0f;
}

int whole(const IniEntry& entry, size_t at) {
    return to_int(amount(entry, at));
}

// The files write booleans as the words "true" and "false".
bool yes(const IniEntry& entry, size_t at) {
    return same_name(word(entry, at), "true") || amount(entry, at) != 0;
}

Vec3 point(const IniEntry& entry, size_t at) {
    return {amount(entry, at), amount(entry, at + 1), amount(entry, at + 2)};
}

std::vector<std::string> words(const IniEntry& entry) {
    std::vector<std::string> out;
    out.reserve(entry.values.size());
    for (const IniValue& value : entry.values) out.push_back(value.text);
    return out;
}

bool is(const IniEntry& entry, const char* name) {
    return same_name(entry.name, name);
}

// position, orientation and radius, which ships, solars and formations share.
bool read_place(const IniEntry& entry, MissionPlace& place) {
    if (is(entry, "position")) {
        place.position = point(entry, 0);
        place.placed = true;
    } else if (is(entry, "orientation")) {
        place.turn = {amount(entry, 0), amount(entry, 1), amount(entry, 2), amount(entry, 3)};
        place.turned = true;
    } else if (is(entry, "radius")) {
        place.radius = amount(entry, 0);
    } else {
        return false;
    }
    return true;
}

bool read_near(const IniEntry& entry, MissionNear& near_to) {
    if (!is(entry, "rel_pos")) return false;
    near_to = {word(entry, 1), amount(entry, 0), amount(entry, 2)};
    return true;
}

void note(Mission& mission, const IniSection& section, const IniEntry& entry) {
    mission.unknown.insert("[" + section.name + "] " + entry.name);
}

void read_header(Mission& mission, const IniSection& section) {
    for (const IniEntry& entry : section.entries) {
        if (is(entry, "mission_title"))
            mission.title_ids = whole(entry, 0);
        else if (is(entry, "mission_offer"))
            mission.offer_ids = whole(entry, 0);
        else if (is(entry, "reward"))
            mission.reward = whole(entry, 0);
        else if (is(entry, "npc_ship_file"))
            mission.ship_file = word(entry, 0);
        else
            note(mission, section, entry);
    }
}

void read_trigger(Mission& mission, const IniSection& section) {
    MissionTrigger trigger;
    for (const IniEntry& entry : section.entries) {
        const std::string prefix = lower(entry.name.substr(0, 4));
        if (prefix == "cnd_")
            trigger.conditions.push_back({entry.name.substr(4), entry.values});
        else if (prefix == "act_")
            trigger.actions.push_back({entry.name.substr(4), entry.values});
        else if (is(entry, "nickname"))
            trigger.nickname = word(entry, 0);
        else if (is(entry, "system"))
            trigger.system = word(entry, 0);
        else if (lower(entry.name.substr(0, 7)) == "system ")  // M12 writes "system St02" without an equals sign
            trigger.system = entry.name.substr(7);
        else if (is(entry, "InitState"))
            trigger.active = same_name(word(entry, 0), "ACTIVE");
        else if (is(entry, "repeatable"))
            trigger.repeatable = yes(entry, 0);
        else
            note(mission, section, entry);
    }
    mission.triggers.push_back(std::move(trigger));
}

bool read_ship_entry(const IniEntry& entry, MissionShip& ship) {
    if (is(entry, "nickname"))
        ship.nickname = word(entry, 0);
    else if (is(entry, "NPC"))
        ship.npc = word(entry, 0);
    else if (is(entry, "label"))
        ship.labels.push_back(word(entry, 0));
    else if (is(entry, "arrival_obj"))
        ship.arrival = word(entry, 0), ship.arrival_dock = whole(entry, 1);
    else if (is(entry, "jumper"))
        ship.jumper = yes(entry, 0);
    else if (is(entry, "random_name"))
        ship.random_name = yes(entry, 0);
    else if (is(entry, "init_objectives"))
        ship.orders = word(entry, 0);
    else if (is(entry, "cargo") && entry.values.size() >= 2)
        ship.cargo.push_back({word(entry, 0), {entry.values[1]}});
    else
        return is(entry, "system") || read_place(entry, ship.place) || read_near(entry, ship.near_to);
    return true;
}

void read_ship(Mission& mission, const IniSection& section) {
    MissionShip ship;
    for (const IniEntry& entry : section.entries)
        if (!read_ship_entry(entry, ship)) note(mission, section, entry);
    mission.ships.push_back(std::move(ship));
}

bool read_solar_entry(const IniEntry& entry, MissionSolar& solar) {
    struct Field {
        const char* name;
        std::string MissionSolar::* value;
    };
    static const Field fields[] = {{"nickname", &MissionSolar::nickname}, {"system", &MissionSolar::system},
                                   {"faction", &MissionSolar::faction},   {"archetype", &MissionSolar::archetype},
                                   {"loadout", &MissionSolar::loadout},   {"base", &MissionSolar::base},
                                   {"pilot", &MissionSolar::pilot},       {"voice", &MissionSolar::voice},
                                   {"visit", &MissionSolar::visit}};
    for (const Field& field : fields)
        if (is(entry, field.name)) {
            solar.*field.value = word(entry, 0);
            return true;
        }
    if (is(entry, "label"))
        solar.labels.push_back(word(entry, 0));
    else if (is(entry, "costume"))
        solar.costume = words(entry);
    else if (is(entry, "string_id"))
        solar.name_ids = whole(entry, 0);
    else
        return read_place(entry, solar.place);
    return true;
}

void read_solar(Mission& mission, const IniSection& section) {
    MissionSolar solar;
    for (const IniEntry& entry : section.entries)
        if (!read_solar_entry(entry, solar)) note(mission, section, entry);
    mission.solars.push_back(std::move(solar));
}

void read_formation(Mission& mission, const IniSection& section) {
    MissionFormation formation;
    for (const IniEntry& entry : section.entries) {
        if (is(entry, "nickname"))
            formation.nickname = word(entry, 0);
        else if (is(entry, "formation"))
            formation.shape = word(entry, 0);
        else if (is(entry, "label"))
            formation.labels.push_back(word(entry, 0));
        else if (is(entry, "ship"))
            formation.ships.push_back(word(entry, 0));
        else if (!read_place(entry, formation.place) && !read_near(entry, formation.near_to))
            note(mission, section, entry);
    }
    mission.formations.push_back(std::move(formation));
}

void read_npc(Mission& mission, const IniSection& section) {
    MissionNpc npc;
    for (const IniEntry& entry : section.entries) {
        if (is(entry, "nickname"))
            npc.nickname = word(entry, 0);
        else if (is(entry, "affiliation"))
            npc.affiliation = word(entry, 0);
        else if (is(entry, "npc_ship_arch"))
            npc.arch = word(entry, 0);
        else if (is(entry, "individual_name"))
            npc.name_ids = whole(entry, 0);
        else if (is(entry, "voice"))
            npc.voice = word(entry, 0);
        else if (is(entry, "space_costume"))
            npc.costume = words(entry);
        else
            note(mission, section, entry);
    }
    mission.npcs.push_back(std::move(npc));
}

void read_goto(const IniEntry& entry, MissionOrder& order) {
    order.travel = word(entry, 0);
    if (order.kind == MissionOrderKind::GotoShip) {
        order.target = word(entry, 1);
        order.range = amount(entry, 2);
        return;
    }
    const size_t count = order.kind == MissionOrderKind::GotoSpline ? 4 : 1;
    order.points.reserve(count);
    for (size_t i = 0; i < count; ++i) order.points.push_back(point(entry, 1 + i * 3));
    order.range = amount(entry, 1 + count * 3);
}

// "StayInRange = ship, range" or "x, y, z, range".
void read_stay(const IniEntry& entry, MissionOrder& order) {
    if (!entry.values.empty() && entry.values[0].type == IniValue::Type::String &&
        word(entry, 0).find_first_not_of("-.0123456789") != std::string::npos) {
        order.target = word(entry, 0);
        order.range = amount(entry, 1);
        return;
    }
    order.points.push_back(point(entry, 0));
    order.range = amount(entry, 3);
}

void read_order_fields(const IniEntry& entry, MissionOrder& order) {
    switch (order.kind) {
        case MissionOrderKind::GotoPoint:
        case MissionOrderKind::GotoShip:
        case MissionOrderKind::GotoSpline:
            read_goto(entry, order);
            break;
        case MissionOrderKind::StayInRange:
            read_stay(entry, order);
            break;
        case MissionOrderKind::Dock:
        case MissionOrderKind::MakeFormation:
        case MissionOrderKind::FollowPlayer:
            order.target = word(entry, 0);
            for (size_t i = 1; i < entry.values.size(); ++i) order.names.push_back(word(entry, i));
            break;
        case MissionOrderKind::Follow:
            order.target = word(entry, 0);
            order.range = amount(entry, 1);
            order.offset = point(entry, 2);
            break;
        case MissionOrderKind::Delay:
        case MissionOrderKind::Lifetime:
            order.seconds = amount(entry, 0);
            break;
        case MissionOrderKind::Avoidance:
            order.on = yes(entry, 0);
            break;
        case MissionOrderKind::Priority:
            order.target = word(entry, 0);
            break;
        case MissionOrderKind::StayOutOfRange:  // ship, range, flag: only kept
        case MissionOrderKind::BreakFormation:
        case MissionOrderKind::Idle:
            break;
    }
}

bool read_order(const IniEntry& entry, MissionOrderList& list) {
    struct Kind {
        const char* name;
        MissionOrderKind kind;
    };
    static const Kind kinds[] = {
        {"GotoVec", MissionOrderKind::GotoPoint},
        {"GotoShip", MissionOrderKind::GotoShip},
        {"GotoSpline", MissionOrderKind::GotoSpline},
        {"Dock", MissionOrderKind::Dock},
        {"Follow", MissionOrderKind::Follow},
        {"StayInRange", MissionOrderKind::StayInRange},
        {"FollowPlayer", MissionOrderKind::FollowPlayer},
        {"StayOutOfRange", MissionOrderKind::StayOutOfRange},
        {"MakeNewFormation", MissionOrderKind::MakeFormation},
        {"BreakFormation", MissionOrderKind::BreakFormation},
        {"Delay", MissionOrderKind::Delay},
        {"Avoidance", MissionOrderKind::Avoidance},
        {"SetPriority", MissionOrderKind::Priority},
        {"SetLifetime", MissionOrderKind::Lifetime},
        {"Idle", MissionOrderKind::Idle},
    };
    for (const Kind& kind : kinds) {
        if (!is(entry, kind.name)) continue;
        MissionOrder order;
        order.kind = kind.kind;
        order.args = entry.values;
        read_order_fields(entry, order);
        list.orders.push_back(std::move(order));
        return true;
    }
    return false;
}

void read_order_list(Mission& mission, const IniSection& section) {
    MissionOrderList list;
    for (const IniEntry& entry : section.entries) {
        if (is(entry, "nickname"))
            list.nickname = word(entry, 0);
        else if (!is(entry, "system") && !read_order(entry, list))
            mission.unknown.insert("order " + entry.name);
    }
    mission.order_lists.push_back(std::move(list));
}

void read_dialog(Mission& mission, const IniSection& section) {
    MissionDialog dialog;
    for (const IniEntry& entry : section.entries) {
        if (is(entry, "nickname"))
            dialog.nickname = word(entry, 0);
        else if (is(entry, "system"))
            dialog.system = word(entry, 0);
        else if (is(entry, "line"))
            dialog.lines.push_back({word(entry, 0), word(entry, 1), word(entry, 2), amount(entry, 3)});
        else
            note(mission, section, entry);
    }
    mission.dialogs.push_back(std::move(dialog));
}

// "type = ids, n" or "type = navmarker|rep_inst, system, n, m, x, y, z[, object]".
void read_objective_type(const IniEntry& entry, MissionObjective& objective) {
    objective.kind = word(entry, 0);
    if (same_name(objective.kind, "ids")) {
        objective.ids = whole(entry, 1);
        return;
    }
    objective.system = word(entry, 1);
    objective.ids = whole(entry, 2);
    objective.ids_more = whole(entry, 3);
    objective.position = point(entry, 4);
    objective.target = word(entry, 7);
}

void read_objective(Mission& mission, const IniSection& section) {
    MissionObjective objective;
    for (const IniEntry& entry : section.entries) {
        if (is(entry, "nickname"))
            objective.nickname = word(entry, 0);
        else if (is(entry, "type"))
            read_objective_type(entry, objective);
        else if (!is(entry, "state"))  // HIDDEN everywhere
            note(mission, section, entry);
    }
    mission.objectives.push_back(std::move(objective));
}

void read_loot(Mission& mission, const IniSection& section) {
    MissionLoot loot;
    for (const IniEntry& entry : section.entries) {
        if (is(entry, "nickname"))
            loot.nickname = word(entry, 0);
        else if (is(entry, "archetype"))
            loot.archetype = word(entry, 0);
        else if (is(entry, "rel_pos_obj"))
            loot.near_to = word(entry, 0);
        else if (is(entry, "rel_pos_offset"))
            loot.offset = point(entry, 0);
        else if (is(entry, "position")) {
            loot.position = point(entry, 0);
            loot.placed = true;
        } else if (is(entry, "equip_amount"))
            loot.amount = whole(entry, 0);
        else if (!is(entry, "string_id") && !is(entry, "velocity") && !is(entry, "health") &&
                 !is(entry, "Can_Jettison"))
            note(mission, section, entry);
    }
    mission.loot.push_back(std::move(loot));
}

void read_section(Mission& mission, const IniSection& section) {
    struct Reader {
        const char* name;
        void (*read)(Mission&, const IniSection&);
    };
    static const Reader readers[] = {{"Mission", read_header},         {"Trigger", read_trigger},
                                     {"MsnShip", read_ship},           {"MsnSolar", read_solar},
                                     {"MsnFormation", read_formation}, {"NPC", read_npc},
                                     {"ObjList", read_order_list},     {"Dialog", read_dialog},
                                     {"NNObjective", read_objective},  {"MsnLoot", read_loot}};
    for (const Reader& reader : readers)
        if (same_name(section.name, reader.name)) {
            reader.read(mission, section);
            return;
        }
    if (same_name(section.name, "MsnRandEnc"))
        mission.encounters.push_back(section);
    else if (same_name(section.name, "MetaBehavior"))  // ponytail: only the name is read (GiveMB needs to know it)
        mission.behaviors.push_back(text_value(section, "nickname"));
    else if (!same_name(section.name, "Constants"))  // ponytail: M04's [Constants] has no entries
        mission.unknown.insert("[" + section.name + "]");
}

// Fills the ship and loadout of the NPCs that name an arch of this npcships file and have none yet.
void read_ship_archs(Mission& mission, const std::string& path) {
    if (path.empty()) return;
    for (const IniSection& section : parse_ini(read_file(path))) {
        const std::string arch = text_value(section, "nickname");
        for (MissionNpc& npc : mission.npcs)
            if (npc.ship.empty() && same_name(npc.arch, arch)) {
                npc.ship = text_value(section, "ship_archetype");
                npc.loadout = text_value(section, "loadout");
                npc.pilot = text_value(section, "pilot");
                npc.fighter = same_name(text_value(section, "state_graph"), "FIGHTER");
            }
    }
}

}  // namespace

FormationShapes load_formation_shapes(const Install& install) {
    FormationShapes shapes;
    const std::string path = resolve(install.data_dir, "MISSIONS/formations.ini");
    if (path.empty()) return shapes;
    for (const IniSection& section : parse_ini(read_file(path))) {
        std::vector<Vec3>& slots = shapes[lower(text_value(section, "nickname"))];
        for (const IniEntry& entry : section.entries)
            if (is(entry, "pos")) slots.push_back(point(entry, 0));
    }
    return shapes;
}

template <class Named>
const Named* find_named(const std::vector<Named>& list, const std::string& name) {
    for (const Named& item : list)
        if (same_name(item.nickname, name)) return &item;
    return nullptr;
}

template const MissionTrigger* find_named(const std::vector<MissionTrigger>&, const std::string&);
template const MissionShip* find_named(const std::vector<MissionShip>&, const std::string&);
template const MissionSolar* find_named(const std::vector<MissionSolar>&, const std::string&);
template const MissionFormation* find_named(const std::vector<MissionFormation>&, const std::string&);
template const MissionNpc* find_named(const std::vector<MissionNpc>&, const std::string&);
template const MissionOrderList* find_named(const std::vector<MissionOrderList>&, const std::string&);
template const MissionDialog* find_named(const std::vector<MissionDialog>&, const std::string&);
template const MissionObjective* find_named(const std::vector<MissionObjective>&, const std::string&);
template const MissionLoot* find_named(const std::vector<MissionLoot>&, const std::string&);

Mission parse_mission(const std::vector<IniSection>& sections) {
    Mission mission;
    for (const IniSection& section : sections) read_section(mission, section);
    return mission;
}

namespace {

// The one story scene no mission file names, King on the landing pad of Pittsburgh: the original's code adds it in M01b
// when the player is first on that base (content.dll 0x06ea21c0). Here it goes with the trigger that waits for that.
void add_scene_of_the_code(Mission& mission) {
    for (MissionTrigger& trigger : mission.triggers) {
        if (!same_name(mission.name, "M01b") || !same_name(trigger.nickname, "bse_philwsave")) continue;
        IniValue file;
        file.text = "missions\\m01a\\M001a_s006x_Li01_02_nrml.ini";
        trigger.actions.push_back({"AddRTC", {file}});
    }
}

}  // namespace

Mission load_mission(const Install& install, const std::string& name) {
    const std::string path = resolve(install.data_dir, "MISSIONS/" + name + "/" + name + ".ini");
    if (path.empty()) throw std::runtime_error("no mission " + name);
    Mission mission = parse_mission(parse_ini(read_file(path)));
    mission.name = name;
    add_scene_of_the_code(mission);
    if (!mission.ship_file.empty()) read_ship_archs(mission, resolve(install.data_dir, mission.ship_file));
    read_ship_archs(mission, resolve(install.data_dir, "MISSIONS/npcships.ini"));
    return mission;
}

}  // namespace fl
