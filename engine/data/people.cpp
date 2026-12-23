#include "data/people.h"

#include <map>

#include "assets/ini.h"
#include "core/files.h"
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
            return static_cast<std::uint32_t>(number(entry.values[3]));
    }
    return 0;
}

}  // namespace

std::vector<Patron> load_patrons(const Install& install, const std::string& base) {
    std::vector<Patron> patrons;
    for (const IniSection& section : sections_of(install, base)) {
        if (!same_name(section.name, "GF_NPC") || !same_name(text_value(section, "room"), "bar")) continue;
        const IniEntry* name = find_entry(section, "individual_name");
        const Patron patron{name && !name->values.empty() ? static_cast<std::uint32_t>(number(name->values[0])) : 0,
                            first_rumor(section)};
        if (patron.name && patron.rumor) patrons.push_back(patron);
    }
    return patrons;
}

std::vector<Person> load_fixtures(const Install& install, const std::string& base, const std::string& room) {
    const std::vector<IniSection> sections = sections_of(install, base);
    std::vector<Person> people;
    if (sections.empty()) return people;
    std::map<std::string, const IniSection*> characters;
    for (const IniSection& section : sections)
        if (same_name(section.name, "GF_NPC")) characters[lower(text_value(section, "nickname"))] = &section;
    const std::map<std::string, std::string> parts = meshes(install);
    const auto file = [&](const IniSection& character, const char* part) {
        const auto found = parts.find(lower(text_value(character, part)));
        return found == parts.end() ? std::string() : found->second;
    };
    for (const IniSection& section : sections) {
        if (!same_name(section.name, "MRoom") || !same_name(text_value(section, "nickname"), room)) continue;
        // fixture = character, marker, script, kind
        for (const IniEntry& entry : section.entries) {
            if (!same_name(entry.name, "fixture") || entry.values.size() < 3) continue;
            const auto character = characters.find(lower(entry.values[0].text));
            if (character == characters.end()) continue;
            const IniSection& npc = *character->second;
            people.push_back({file(npc, "body"), file(npc, "head"), file(npc, "lefthand"), file(npc, "righthand"),
                              entry.values[1].text, resolve(install.data_dir, entry.values[2].text)});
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
