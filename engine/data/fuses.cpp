#include "data/fuses.h"

#include <algorithm>
#include <set>

#include "core/files.h"
#include "core/text.h"
#include "data/fields.h"
#include "data/universe.h"

namespace fl {
namespace {

// An [ignite_fuse].
struct Ignition {
    double at = 0;  // share of the lifetime
    std::string fuse;
    double lifetime = 0;  // instead of the fuse's own (Fuse::OverrideLifetime), 0 keeps that
};

// As in the file: times are shares of the lifetime.
struct Written {
    Fuse fuse;
    std::vector<Ignition> ignitions;
};
using Book = std::map<std::string, Written>;

float value_of(const IniSection& section, const char* name) {
    const IniEntry* entry = find_entry(section, name);
    return entry && !entry->values.empty() ? number(entry->values.front()) : 0;
}

Vec3 vector_of(const IniSection& section, const char* name) {
    const IniEntry* entry = find_entry(section, name);
    if (!entry || entry->values.size() < 3) return {};
    return {number(entry->values[0]), number(entry->values[1]), number(entry->values[2])};
}

// ponytail: impulses, damage, debris that flies off, burning cargo and the flash in the camera are left out. Of a time
// with a range (at_t = from, to) the first value counts, the original rolls one in between.
void read_action(const IniSection& section, Written& into) {
    const double at = value_of(section, "at_t");
    if (same_name(section.name, "start_effect")) {
        const Mat4 offset = translation(vector_of(section, "pos_offset")) * turned(vector_of(section, "ori_offset"));
        into.fuse.effects.push_back({at, text_value(section, "effect"), text_value(section, "hardpoint"), offset,
                                     same_name(text_value(section, "attached"), "true")});
    }
    if (same_name(section.name, "destroy_group"))
        into.fuse.breaks.push_back({at, lower(text_value(section, "group_name"))});
    if (same_name(section.name, "ignite_fuse"))
        into.ignitions.push_back({at, lower(text_value(section, "fuse")), value_of(section, "fuse_t")});
}

// Everything that burns once this one is lit. The files have fuses that ignite each other in a circle; assumption: each
// burns once, from the first time it is reached (the original keeps one of a kind per ship, server.dll 0x06cec4d0).
void add_burning(const Book& book, const std::string& first, Fuse& out) {
    std::multimap<double, Ignition> waiting = {{0, {0, first, 0}}};
    std::set<std::string> burnt;
    while (!waiting.empty()) {
        const double start = waiting.begin()->first;
        const Ignition lit = waiting.begin()->second;
        waiting.erase(waiting.begin());
        const auto found = book.find(lit.fuse);
        if (found == book.end() || !burnt.insert(lit.fuse).second) continue;
        const Written& own = found->second;
        const double lifetime = lit.lifetime > 0 ? lit.lifetime : own.fuse.lifetime;
        for (FuseEffect effect : own.fuse.effects) {
            effect.at = start + effect.at * lifetime;
            out.effects.push_back(std::move(effect));
        }
        for (FuseBreak piece : own.fuse.breaks) {
            piece.at = start + piece.at * lifetime;
            out.breaks.push_back(std::move(piece));
        }
        for (const Ignition& next : own.ignitions) waiting.emplace(start + next.at * lifetime, next);
    }
}

}  // namespace

Fuses load_fuses(const Install& install) {
    Book book;
    for (const DataFile& file : install.data_files) {
        if (!same_name(file.key, "fuses") || file.path.empty()) continue;
        Written* current = nullptr;
        for (const IniSection& section : parse_ini(read_file(file.path))) {
            if (same_name(section.name, "fuse")) {
                current = &book[lower(text_value(section, "name"))];
                *current = {};
                current->fuse.lifetime = value_of(section, "lifetime");
                current->fuse.death = same_name(text_value(section, "death_fuse"), "true");
            } else if (current) {
                read_action(section, *current);
            }
        }
    }
    Fuses fuses;
    const auto earlier = [](const auto& a, const auto& b) { return a.at < b.at; };
    for (const auto& entry : book) {
        Fuse& fuse = fuses[entry.first];
        fuse.lifetime = entry.second.fuse.lifetime;
        fuse.death = entry.second.fuse.death;
        add_burning(book, entry.first, fuse);
        std::stable_sort(fuse.effects.begin(), fuse.effects.end(), earlier);
        std::stable_sort(fuse.breaks.begin(), fuse.breaks.end(), earlier);
    }
    return fuses;
}

}  // namespace fl
