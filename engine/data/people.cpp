#include "data/people.h"

#include <algorithm>
#include <map>
#include <set>

#include "assets/ini.h"
#include "core/files.h"
#include "core/math.h"
#include "core/text.h"

namespace fl {
namespace {

std::vector<IniSection> data_sections(const Install& install, const char* key) {
    std::vector<IniSection> sections;
    for (const DataFile& file : install.data_files) {
        if (file.key != key || file.path.empty()) continue;
        for (IniSection& section : parse_ini(read_file(file.path))) sections.push_back(std::move(section));
    }
    return sections;
}

// Mesh files by the lower-case nickname of the part.
std::map<std::string, std::string> meshes(const Install& install) {
    std::map<std::string, std::string> result;
    for (const IniSection& section : data_sections(install, "bodyparts")) {
        const std::string mesh = text_value(section, "mesh");
        if (!mesh.empty()) result[lower(text_value(section, "nickname"))] = resolve(install.data_dir, mesh);
    }
    return result;
}

// The sections of one base: from its [MBase] to the next.
std::vector<IniSection> sections_of(const Install& install, const std::string& base) {
    const std::string path = resolve(install.data_dir, "missions/mbases.ini");
    std::vector<IniSection> found;
    if (path.empty()) return found;
    bool inside = false;
    for (IniSection& section : parse_ini(read_file(path))) {
        if (same_name(section.name, "MBase")) inside = same_name(text_value(section, "nickname"), base);
        if (inside) found.push_back(std::move(section));
    }
    return found;
}

// rumor = from where in the story, to where, weight, text
std::uint32_t first_rumor(const IniSection& character) {
    for (const IniEntry& entry : character.entries) {
        // ponytail: the story does not move yet, so only what is told from its first state on.
        if (same_name(entry.name, "rumor") && entry.values.size() >= 4 &&
            same_name(entry.values[0].text, "base_0_rank"))
            return static_cast<std::uint32_t>(to_int(number(entry.values[3])));
    }
    return 0;
}

Person person_of(const IniSection& npc, const std::map<std::string, std::string>& parts) {
    const auto file = [&](const char* part) {
        const auto found = parts.find(lower(text_value(npc, part)));
        return found == parts.end() ? std::string() : found->second;
    };
    return {file("body"), file("head"), file("lefthand"), file("righthand"), "", ""};
}

// The bodies that are a woman's: bodyparts.ini puts the parts of a sex behind a [Skeleton] that names it.
std::set<std::string> female_bodies(const Install& install) {
    std::set<std::string> bodies;
    bool female = false;
    for (const IniSection& section : data_sections(install, "bodyparts")) {
        if (same_name(section.name, "Skeleton")) female = same_name(text_value(section, "sex"), "female");
        if (female && same_name(section.name, "Body")) bodies.insert(lower(text_value(section, "nickname")));
    }
    return bodies;
}

// The first value of every entry of that name, in lower case.
std::vector<std::string> entries_of(const IniSection& section, const char* name) {
    std::vector<std::string> values;
    for (const IniEntry& entry : section.entries)
        if (same_name(entry.name, name) && !entry.values.empty()) values.push_back(lower(entry.values[0].text));
    return values;
}

// "character_density" of the room less the fixtures, who are there already.
int free_seats(const std::vector<IniSection>& sections, const std::string& room) {
    int seats = 0;
    for (const IniSection& section : sections) {
        if (!same_name(section.name, "MRoom") || !same_name(text_value(section, "nickname"), room)) continue;
        const IniEntry* density = find_entry(section, "character_density");
        if (density && !density->values.empty()) seats = to_int(number(density->values[0]));
        for (const IniEntry& entry : section.entries)
            if (same_name(entry.name, "fixture")) --seats;
    }
    return seats;
}

// Without a "room" of their own somebody may be anywhere.
bool allowed(const IniSection& npc, const std::string& room) {
    bool named = false;
    for (const IniEntry& entry : npc.entries) {
        if (!same_name(entry.name, "room") || entry.values.empty()) continue;
        if (same_name(entry.values[0].text, room)) return true;
        named = true;
    }
    return !named;
}

Guest guest_of(const IniSection& npc, const std::map<std::string, std::string>& parts,
               const std::set<std::string>& female) {
    const IniEntry* name = find_entry(npc, "individual_name");
    return {person_of(npc, parts),
            {name && !name->values.empty() ? static_cast<std::uint32_t>(to_int(number(name->values[0]))) : 0,
             first_rumor(npc)},
            female.count(lower(text_value(npc, "body"))) > 0};
}

// genericScripts.ini is one long list: set_segment, set_gender and set_posture hold for the scripts that follow.
std::map<std::pair<bool, std::string>, std::vector<std::string>> idle_scripts(const Install& install) {
    std::map<std::pair<bool, std::string>, std::vector<std::string>> scripts;
    const std::string path = resolve(install.data_dir, "scripts/gcs/genericScripts.ini");
    if (path.empty()) return scripts;
    bool waiting = false, female = false;
    std::string posture;
    for (const IniSection& section : parse_ini(read_file(path))) {
        for (const IniEntry& entry : section.entries) {
            if (entry.values.empty()) continue;
            const std::string& value = entry.values[0].text;
            if (same_name(entry.name, "set_segment")) waiting = same_name(value, "fidget");
            if (same_name(entry.name, "set_gender")) female = same_name(value, "female");
            if (same_name(entry.name, "set_posture")) posture = lower(value);
            if (!waiting || !same_name(entry.name, "script")) continue;
            const std::string file = resolve(install.data_dir, value);
            if (!file.empty()) scripts[{female, posture}].push_back(file);
        }
    }
    return scripts;
}

// The posture of a place for a guest, "" for any other marker (names in lower case).
std::string guest_posture(const std::string& marker) {
    std::vector<std::string> parts;
    for (size_t from = 0; from <= marker.size();) {
        const size_t to = std::min(marker.find('/', from), marker.size());
        parts.push_back(marker.substr(from, to - from));
        from = to + 1;
    }
    const bool guests = parts.size() == 6 && parts[0] == "zg" && parts[1] == "npc" && !parts[2].empty() &&
                        parts[2][0] == 'm' && parts[4] == "a";
    return guests ? parts[5] : "";
}

}  // namespace

Crowd load_crowd(const Install& install, const std::string& base, const std::string& room) {
    const std::vector<IniSection> sections = sections_of(install, base);
    Crowd crowd;
    crowd.seats = free_seats(sections, room);
    if (crowd.seats <= 0) return crowd;
    std::map<std::string, const IniSection*> characters;
    for (const IniSection& section : sections)
        if (same_name(section.name, "GF_NPC")) characters[lower(text_value(section, "nickname"))] = &section;
    const std::map<std::string, std::string> parts = meshes(install);
    const std::set<std::string> female = female_bodies(install);
    for (const IniSection& section : sections) {
        if (!same_name(section.name, "BaseFaction")) continue;
        const IniEntry* weight = find_entry(section, "weight");
        std::pair<float, std::vector<Guest>> faction{weight && !weight->values.empty() ? number(weight->values[0]) : 0,
                                                     {}};
        for (const std::string& nickname : entries_of(section, "npc")) {
            const auto found = characters.find(nickname);
            if (found == characters.end() || !allowed(*found->second, room)) continue;
            Guest guest = guest_of(*found->second, parts, female);
            if (guest.patron.name && !guest.person.body.empty()) faction.second.push_back(std::move(guest));
        }
        if (faction.first > 0 && !faction.second.empty()) crowd.factions.push_back(std::move(faction));
    }
    crowd.idles = idle_scripts(install);
    return crowd;
}

std::vector<Guest> seat_guests(Crowd crowd, const std::map<std::string, Mat4>& markers, std::mt19937& random) {
    std::vector<std::pair<std::string, std::string>> places;  // marker, posture
    for (const auto& marker : markers) {
        const std::string posture = guest_posture(marker.first);
        if (!posture.empty()) places.emplace_back(marker.first, posture);
    }
    const auto any = [&](size_t count) { return static_cast<size_t>(random() % count); };
    std::vector<Guest> guests;
    while (static_cast<int>(guests.size()) < crowd.seats && !places.empty() && !crowd.factions.empty()) {
        float all = 0;
        for (const auto& faction : crowd.factions) all += faction.first;
        float left = all * static_cast<float>(random() % 32768) / 32768.0f;
        size_t chosen = 0;
        while (chosen + 1 < crowd.factions.size() && left >= crowd.factions[chosen].first)
            left -= crowd.factions[chosen++].first;
        std::vector<Guest>& people = crowd.factions[chosen].second;
        const size_t who = any(people.size()), where = any(places.size());
        const auto scripts = crowd.idles.find({people[who].female, places[where].second});
        if (scripts == crowd.idles.end()) {  // nobody of that sex can wait like that
            places.erase(places.begin() + static_cast<std::ptrdiff_t>(where));
            continue;
        }
        Guest guest = people[who];
        guest.person.marker = places[where].first;
        guest.person.script = scripts->second[any(scripts->second.size())];
        guests.push_back(std::move(guest));
        places.erase(places.begin() + static_cast<std::ptrdiff_t>(where));
        people.erase(people.begin() + static_cast<std::ptrdiff_t>(who));
        if (people.empty()) crowd.factions.erase(crowd.factions.begin() + static_cast<std::ptrdiff_t>(chosen));
    }
    return guests;
}

std::vector<Person> load_fixtures(const Install& install, const std::string& base, const std::string& room) {
    const std::vector<IniSection> sections = sections_of(install, base);
    std::vector<Person> people;
    if (sections.empty()) return people;
    std::map<std::string, const IniSection*> characters;
    for (const IniSection& section : sections)
        if (same_name(section.name, "GF_NPC")) characters[lower(text_value(section, "nickname"))] = &section;
    const std::map<std::string, std::string> parts = meshes(install);
    for (const IniSection& section : sections) {
        if (!same_name(section.name, "MRoom") || !same_name(text_value(section, "nickname"), room)) continue;
        // fixture = character, marker, script, kind
        for (const IniEntry& entry : section.entries) {
            if (!same_name(entry.name, "fixture") || entry.values.size() < 3) continue;
            const auto character = characters.find(lower(entry.values[0].text));
            if (character == characters.end()) continue;
            Person person = person_of(*character->second, parts);
            person.marker = entry.values[1].text;
            person.script = resolve(install.data_dir, entry.values[2].text);
            people.push_back(std::move(person));
        }
    }
    return people;
}

Person load_costume(const Install& install, const std::string& name) {
    Person person;
    const std::map<std::string, std::string> parts = meshes(install);
    for (const IniSection& section : data_sections(install, "costumes")) {
        if (!same_name(section.name, "Costume") || !same_name(text_value(section, "nickname"), name)) continue;
        const auto file = [&](const char* part) {
            const auto found = parts.find(lower(text_value(section, part)));
            return found == parts.end() ? std::string() : found->second;
        };
        person.body = file("body");
        person.head = file("head");
        person.left = file("lefthand");
        person.right = file("righthand");
    }
    return person;
}

std::vector<std::string> motion_files(const Install& install) {
    std::vector<std::string> files;
    for (const IniSection& section : data_sections(install, "bodyparts")) {
        if (!same_name(section.name, "Animations")) continue;
        for (const IniEntry& entry : section.entries) {
            if (!same_name(entry.name, "anim") || entry.values.empty()) continue;
            const std::string path = resolve(install.data_dir, entry.values[0].text);
            if (!path.empty()) files.push_back(path);
        }
    }
    return files;
}

}  // namespace fl
