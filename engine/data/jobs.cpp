#include "data/jobs.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <stdexcept>

#include "assets/ini.h"
#include "core/files.h"
#include "core/math.h"
#include "core/text.h"
#include "data/fields.h"
#include "data/universe.h"

namespace fl {
namespace {

constexpr std::uint32_t kFirstGroupName = 196846;  // ids_name of the first [Group]
constexpr std::uint32_t kZoneNames = 331680;       // the bare names of the areas
constexpr std::uint32_t kZoneCount = 142;
// Far above the files (ranks and offers of one bar): more comes from a damaged file and would fill the memory.
constexpr size_t kMostRanks = 1000;
constexpr int kMostOffers = 100;
constexpr float kCountWeights[] = {0, 3, 9, 6, 2, 1, 1, 1};  // by the number of ships (content.dll 0x06f98780)

std::vector<IniSection> sections(const Install& install, const char* name) {
    const std::string path = resolve(install.data_dir, name);
    return path.empty() ? std::vector<IniSection>() : parse_ini(read_file(path));
}

std::string word_at(const IniEntry& entry, size_t i) {
    return i < entry.values.size() ? lower(entry.values[i].text) : std::string();
}

float number_at(const IniEntry& entry, size_t i) {
    return i < entry.values.size() ? number(entry.values[i]) : 0.0f;
}

std::uint32_t ids_at(const IniEntry& entry, size_t i) {
    return static_cast<std::uint32_t>(to_int(number_at(entry, i)));
}

// "all" stands for no limit: an empty set.
std::set<std::string> names_of(const IniEntry& entry) {
    std::set<std::string> names;
    for (size_t i = 0; i < entry.values.size(); ++i) names.insert(word_at(entry, i));
    if (names.count("all")) names.clear();
    return names;
}

bool is_number(const IniValue& value) {
    return value.type == IniValue::Type::Int || value.type == IniValue::Type::Float ||
           (!value.text.empty() && value.text.find_first_not_of("0123456789") == std::string::npos);
}

// [append,] [singular | plural,] ids, argument, argument, [singular | plural,] ids ...
JobText phrases(const IniEntry& entry, size_t from) {
    JobText text;
    JobPhrase::When when = JobPhrase::When::Always;
    for (size_t i = from; i < entry.values.size(); ++i) {
        const std::string word = word_at(entry, i);
        if (word == "append" || word == "replace") continue;
        if (word == "singular" || word == "plural") {
            when = word == "plural" ? JobPhrase::When::Plural : JobPhrase::When::Singular;
        } else if (is_number(entry.values[i])) {
            text.push_back({when, ids_at(entry, i), {}});
            when = JobPhrase::When::Always;
        } else if (!text.empty()) {
            text.back().args.push_back(word);
        }
    }
    return text;
}

// Written as a word or, in a binary file, as a value of its own type.
bool is_false(const IniEntry& entry) {
    if (word_at(entry, 0) == "false") return true;
    return !entry.values.empty() && entry.values[0].type == IniValue::Type::Bool && !entry.values[0].integer;
}

void read_node_entry(const IniEntry& entry, JobNode& node) {
    const std::string name = lower(entry.name);
    if (name == "child_node") node.children.push_back(to_int(number_at(entry, 0)));
    if (name == "nickname") node.decision = word_at(entry, 0);
    if (name == "documentation") node.flag = word_at(entry, 0);
    if (name == "implemented") node.implemented = !is_false(entry);
    if (name == "offer_group") node.offers = names_of(entry);
    if (name == "hostile_group") node.hostiles = names_of(entry);
    if (name == "allowable_zone_types") node.zones = names_of(entry);
    if (name == "weight") node.weight = number_at(entry, 0);
    if (name == "offer_text") node.texts.push_back(phrases(entry, 0));
    if (name == "objective_text") node.objectives[word_at(entry, 0)] = phrases(entry, 1);
    if (name == "reward_text") node.reward = phrases(entry, 0);
    if (name == "failure_text") node.failure = phrases(entry, 0);
    if (name != "difficulty") return;
    node.low = number_at(entry, 0);
    node.high = number_at(entry, 1);
}

void read_tree(const Install& install, JobBook& book) {
    for (const IniSection& section : sections(install, "RANDOMMISSIONS/VignetteParams.ini")) {
        const IniEntry* id = find_entry(section, "node_id");
        if (!id) continue;
        JobNode& node = book.nodes[to_int(number_at(*id, 0))];
        for (const IniEntry& entry : section.entries) read_node_entry(entry, node);
    }
}

void read_formation_cost(const Install& install, JobBook& book) {
    for (const IniSection& section : sections(install, "RANDOMMISSIONS/NpcRankToDiff.ini"))
        for (const IniEntry& entry : section.entries) {
            if (!same_name(entry.name, "NpcRank")) continue;
            const auto rank = static_cast<size_t>(std::max(1, to_int(number_at(entry, 0))));
            if (rank > kMostRanks) throw std::runtime_error("NpcRankToDiff.ini: rank out of range");
            if (book.formation_cost.size() < rank) book.formation_cost.resize(rank);
            for (size_t i = 1; i < entry.values.size(); ++i)
                book.formation_cost[rank - 1].push_back(number_at(entry, i));
        }
}

void read_tables(const Install& install, JobBook& book) {
    for (const IniSection& section : sections(install, "RANDOMMISSIONS/Diff2Money.ini"))
        for (const IniEntry& entry : section.entries)
            if (same_name(entry.name, "Diff2Money")) book.pay.emplace_back(number_at(entry, 0), number_at(entry, 1));
    read_formation_cost(install, book);
    for (const IniSection& section : sections(install, "MISSIONS/RankDiff.ini"))
        for (const IniEntry& entry : section.entries)
            if (same_name(entry.name, "rank_diff")) book.story.push_back(number_at(entry, 1));
}

void read_solars(const Install& install, JobBook& book) {
    for (const IniSection& section : sections(install, "RANDOMMISSIONS/KillableSolars.ini")) {
        if (!same_name(section.name, "KillableSolar")) continue;
        JobSolar solar;
        solar.nickname = lower(text_value(section, "nickname"));
        solar.archetype = lower(text_value(section, "archetype"));
        solar.loadout = lower(text_value(section, "loadout"));
        solar.big = same_name(text_value(section, "solar_type"), "Big_Solar");
        solar.only_in = lower(text_value(section, "only_allowed_in_zone_type"));
        if (const IniEntry* groups = find_entry(section, "faction")) solar.groups = names_of(*groups);
        if (const IniEntry* name = find_entry(section, "string_id")) solar.name = ids_at(*name, 0);
        if (const IniEntry* hull = find_entry(section, "hitpoints")) {
            solar.hull = number_at(*hull, 0);
            solar.hull_most = number_at(*hull, 1);
        }
        if (const IniEntry* band = find_entry(section, "difficulty")) {
            solar.low = number_at(*band, 0);
            solar.high = number_at(*band, 1);
        }
        if (const IniEntry* pilots = find_entry(section, "pilot_choices")) solar.pilots = to_int(number_at(*pilots, 0));
        book.solars.push_back(std::move(solar));
    }
}

void read_formations(const Install& install, JobBook& book) {
    for (const IniSection& section : sections(install, "RANDOMMISSIONS/SolarFormations.ini")) {
        if (!same_name(section.name, "SolarFormation")) continue;
        JobFormation formation;
        for (const IniEntry& entry : section.entries)  // pos = mandatory | optional, kind, x, y, z, a turn
            if (same_name(entry.name, "pos"))
                (word_at(entry, 1) == "big_solar" ? formation.big : formation.defensive)
                    .push_back({number_at(entry, 2), number_at(entry, 3), number_at(entry, 4)});
        book.formations.push_back(std::move(formation));
    }
}

void read_critical_loot(const Install& install, JobBook& book) {
    for (const IniSection& section : sections(install, "RANDOMMISSIONS/VignetteCriticalLoot.ini")) {
        if (!same_name(section.name, "critical_loot")) continue;
        JobLoot loot;
        loot.item = lower(text_value(section, "archetype"));
        loot.kind = lower(text_value(section, "type"));
        if (const IniEntry* groups = find_entry(section, "faction")) loot.groups = names_of(*groups);
        if (const IniEntry* name = find_entry(section, "name")) loot.name = ids_at(*name, 0);
        book.loot.push_back(std::move(loot));
    }
}

// The fighters of npcships.ini by nickname: npc_class = lawful | unlawful, class_fighter, d4, d5 ...
std::map<std::string, JobShip> read_fighters(const Install& install) {
    std::map<std::string, JobShip> fighters;
    for (const IniSection& section : sections(install, "MISSIONS/npcships.ini")) {
        const IniEntry* kinds = find_entry(section, "npc_class");
        if (!kinds || !same_name(section.name, "NPCShipArch")) continue;
        JobShip ship{lower(text_value(section, "ship_archetype")),
                     lower(text_value(section, "loadout")),
                     lower(text_value(section, "pilot")),
                     {}};
        bool fighter = false;
        for (const IniValue& value : kinds->values) {
            const std::string kind = lower(value.text);
            fighter = fighter || kind == "class_fighter";
            if (kind.size() > 1 && kind[0] == 'd' && kind.find_first_not_of("0123456789", 1) == std::string::npos)
                ship.ranks.insert(std::atoi(kind.c_str() + 1));
        }
        if (fighter) fighters[lower(text_value(section, "nickname"))] = std::move(ship);
    }
    return fighters;
}

void read_groups(const Install& install, JobBook& book) {
    const std::map<std::string, JobShip> fighters = read_fighters(install);
    for (const IniSection& section : sections(install, "MISSIONS/faction_prop.ini")) {
        const std::string name = lower(text_value(section, "affiliation"));
        if (name.empty() || !same_name(section.name, "FactionProps")) continue;
        JobGroup& group = book.groups[name];
        group.lawful = !same_name(text_value(section, "legality"), "unlawful");
        group.plural = same_name(text_value(section, "nickname_plurality"), "plural");
        for (const IniEntry& entry : section.entries) {
            if (same_name(entry.name, "firstname_male")) group.first_names = {ids_at(entry, 0), ids_at(entry, 1)};
            if (same_name(entry.name, "lastname")) group.last_names = {ids_at(entry, 0), ids_at(entry, 1)};
            const auto ship = fighters.find(word_at(entry, 0));
            if (same_name(entry.name, "npc_ship") && ship != fighters.end()) group.fighters.push_back(ship->second);
        }
    }
    for (const IniSection& section : sections(install, "initialworld.ini")) {
        const auto group = book.groups.find(lower(text_value(section, "nickname")));
        const IniEntry* ids = find_entry(section, "ids_name");
        if (!ids || group == book.groups.end() || !same_name(section.name, "Group")) continue;
        group->second.name_ids = ids_at(*ids, 0);
        group->second.name = group->second.name_ids - kFirstGroupName;
    }
}

bool flies(const JobGroup& group, int rank) {
    return std::any_of(group.fighters.begin(), group.fighters.end(),
                       [rank](const JobShip& ship) { return ship.ranks.count(rank) > 0; });
}

Zone shape_of(const IniSection& section) {
    Zone zone;
    if (const IniEntry* at = find_entry(section, "pos"))
        zone.position = {number_at(*at, 0), number_at(*at, 1), number_at(*at, 2)};
    Vec3 degrees;
    if (const IniEntry* turn = find_entry(section, "rotate"))
        degrees = {number_at(*turn, 0), number_at(*turn, 1), number_at(*turn, 2)};
    zone.turn = turned(degrees);
    if (const IniEntry* size = find_entry(section, "size")) {
        zone.size = {number_at(*size, 0), number_at(*size, 1), number_at(*size, 2)};
        if (size->values.size() == 1) zone.size = {zone.size.x, zone.size.x, zone.size.x};
    }
    const std::string shape = lower(text_value(section, "shape"));
    if (shape == "ellipsoid") zone.shape = Zone::Shape::Ellipsoid;
    if (shape == "box") zone.shape = Zone::Shape::Box;
    if (shape == "cylinder") zone.shape = Zone::Shape::Cylinder;
    return zone;
}

// How wide a square of the original's map is: 34 km over the scale the universe file gives the system (known from the
// modding community, not checked in the program).
float map_side(const Install& install, const std::string& system) {
    for (const IniSection& section : sections(install, "UNIVERSE/universe.ini")) {
        const IniEntry* scale = find_entry(section, "NavMapScale");
        if (scale && same_name(section.name, "system") && same_name(text_value(section, "nickname"), system))
            return 34000 / std::max(0.1f, number_at(*scale, 0));
    }
    return 34000;
}

// Columns A to H from the west, rows 1 to 8 from the north.
std::string sector_of(Vec3 at, float side) {
    const auto step = [side](float value) {
        return static_cast<char>(std::max(0, std::min(7, static_cast<int>(std::floor(value / side)) + 4)));
    };
    return {static_cast<char>('A' + step(at.x)), '-', static_cast<char>('1' + step(at.z))};
}

}  // namespace

float on_curve(const JobCurve& curve, float x) {
    if (curve.empty()) return 0;
    if (x <= curve.front().first) return curve.front().second;
    for (size_t i = 1; i < curve.size(); ++i) {
        const auto &from = curve[i - 1], &to = curve[i];
        if (x <= to.first) return from.second + (to.second - from.second) * (x - from.first) / (to.first - from.first);
    }
    return curve.back().second;
}

const JobGroup* JobBook::group(const std::string& name) const {
    const auto found = groups.find(lower(name));
    return found == groups.end() ? nullptr : &found->second;
}

JobBook load_job_book(const Install& install) {
    JobBook book;
    read_tables(install, book);
    read_tree(install, book);
    read_solars(install, book);
    read_formations(install, book);
    read_critical_loot(install, book);
    read_groups(install, book);
    return book;
}

JobBoardData load_job_board(const Install& install, const std::string& base) {
    JobBoardData board;
    bool inside = false;
    for (const IniSection& section : sections(install, "MISSIONS/mbases.ini")) {
        if (same_name(section.name, "MBase")) inside = same_name(text_value(section, "nickname"), base);
        if (!inside) continue;
        const IniEntry* count = find_entry(section, "num_offers");
        if (count && same_name(section.name, "MVendor")) {
            board.fewest = std::min(to_int(number_at(*count, 0)), kMostOffers);
            board.most = std::min(to_int(number_at(*count, 1)), kMostOffers);
        }
        // mission_type = DestroyMission, difficulty from, to, weight: the one kind the files know
        const IniEntry* kind = find_entry(section, "mission_type");
        if (!kind || !same_name(section.name, "BaseFaction")) continue;
        const IniEntry* weight = find_entry(section, "weight");
        board.clients.push_back({lower(text_value(section, "faction")), weight ? number_at(*weight, 0) : 0,
                                 number_at(*kind, 1), number_at(*kind, 2)});
    }
    return board;
}

JobPlaces load_job_places(const Install& install, const Texts& texts, const std::string& system) {
    std::map<std::string, std::uint32_t> areas;  // the name of a zone to its place in the tables of names
    for (std::uint32_t i = 1; i < kZoneCount; ++i) areas.emplace(texts.name(kZoneNames + i), i);
    areas.erase("");
    std::vector<std::pair<Zone, std::uint32_t>> named;
    const float side = map_side(install, system);
    JobPlaces places;
    for (const IniSection& section : read_system(install, system)) {
        if (!same_name(section.name, "zone")) continue;
        for (const IniEntry& entry : section.entries)
            if (same_name(entry.name, "faction")) places.groups.insert(word_at(entry, 0));
        if (const IniEntry* ids = find_entry(section, "ids_name")) {
            const auto area = areas.find(texts.name(ids_at(*ids, 0)));
            if (area != areas.end()) named.emplace_back(shape_of(section), area->second);
        }
        const std::string kind = lower(text_value(section, "vignette_type"));
        if (kind.empty()) continue;
        const Zone shape = shape_of(section);
        JobZone zone{lower(text_value(section, "nickname")), kind, shape.position, shape.size.x, true, true, 0,
                     sector_of(shape.position, side)};
        if (const IniEntry* who = find_entry(section, "mission_type")) {
            const std::set<std::string> allowed = names_of(*who);
            zone.lawful = allowed.count("lawful") > 0;
            zone.unlawful = allowed.count("unlawful") > 0;
        }
        places.zones.push_back(std::move(zone));
    }
    for (JobZone& zone : places.zones)
        for (const auto& area : named)
            if (!zone.area && area.first.depth(zone.middle) < 1) zone.area = area.second;
    return places;
}

// The steps of the file are named after the time between two missions: before M02, before M03 and so on.
// ponytail: the file leaves out the time between M06 and M07 and knows none from M09 to the end: the last one holds.
float story_difficulty(const JobBook& book, const std::vector<std::string>& done) {
    static const char* const steps[] = {"M01b", "M02", "M03", "M04", "M05", "M07", "M08", "M13"};
    size_t reached = 0;
    for (const std::string& mission : done)
        for (size_t i = 0; i < sizeof(steps) / sizeof(steps[0]); ++i)
            if (same_name(mission, steps[i])) reached = std::max(reached, i + 1);
    return book.story.empty() ? 0 : book.story[std::min(reached, book.story.size() - 1)];
}

// content.dll 0x06f98780: every rank the group flies takes the number of ships whose cost is nearest to the wanted
// difficulty; a rank whose smallest formation is too much or whose largest is too little is out.
JobWave roll_wave(const JobBook& book, const std::string& group, float difficulty, Dice& dice) {
    const JobGroup* who = book.group(group);
    std::vector<std::pair<JobWave, float>> choices;
    float sum = 0;
    for (size_t i = 0; who && i < book.formation_cost.size(); ++i) {
        const std::vector<float>& cost = book.formation_cost[i];
        const int rank = static_cast<int>(i) + 1;
        if (cost.empty() || difficulty < cost.front() || difficulty > cost.back() || !flies(*who, rank)) continue;
        size_t best = 0;
        for (size_t n = 1; n < cost.size(); ++n)
            if (std::fabs(cost[n] - difficulty) < std::fabs(cost[best] - difficulty)) best = n;
        const float weight = best < 8 ? kCountWeights[best] : 1.0f;
        if (weight <= 0) continue;
        choices.push_back({{rank, static_cast<int>(best) + 1}, weight});
        sum += weight;
    }
    float left = dice.next() * sum;
    for (const auto& choice : choices) {
        left -= choice.second;
        if (left < 0) return choice.first;
    }
    return choices.empty() ? JobWave() : choices.back().first;
}

}  // namespace fl
