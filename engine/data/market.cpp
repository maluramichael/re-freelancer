#include "data/market.h"

#include <cmath>
#include <cstdint>
#include <map>

#include "assets/ini.h"
#include "core/files.h"
#include "core/text.h"

namespace fl {
namespace {

// All sections of that name in the files of one kind of [Data].
template <class Visit>
void for_each_section(const Install& install, const char* key, const char* name, Visit visit) {
    for (const DataFile& file : install.data_files) {
        if (file.key != key || file.path.empty()) continue;
        for (const IniSection& section : parse_ini(read_file(file.path)))
            if (same_name(section.name, name)) visit(section);
    }
}

float value_of(const IniSection& section, const char* name, float fallback) {
    const IniEntry* entry = find_entry(section, name);
    return entry && !entry->values.empty() ? number(entry->values[0]) : fallback;
}

}  // namespace

std::vector<Ware> load_market(const Install& install, const Texts& texts, const std::string& base) {
    std::map<std::string, Ware> wares;
    for_each_section(install, "equipment", "Commodity", [&](const IniSection& section) {
        Ware ware;
        ware.nickname = lower(text_value(section, "nickname"));
        ware.name = texts.name(static_cast<std::uint32_t>(value_of(section, "ids_name", 0)));
        ware.volume = static_cast<int>(value_of(section, "volume", 1));
        wares[ware.nickname] = ware;
    });
    for_each_section(install, "goods", "Good", [&](const IniSection& section) {
        const auto ware = wares.find(lower(text_value(section, "nickname")));
        if (ware != wares.end()) ware->second.price = static_cast<int>(value_of(section, "price", 0));
    });
    // MarketGood = good, rank, reputation, stock from, stock to, 0 sells / 1 only buys, price factor
    for_each_section(install, "markets", "BaseGood", [&](const IniSection& section) {
        if (!same_name(text_value(section, "base"), base)) return;
        for (const IniEntry& entry : section.entries) {
            if (!same_name(entry.name, "MarketGood") || entry.values.size() < 7) continue;
            const auto ware = wares.find(lower(entry.values[0].text));
            if (ware == wares.end()) continue;
            ware->second.sold = number(entry.values[5]) == 0;
            // Assumption: how the original rounds the product is not known to us.
            ware->second.price =
                static_cast<int>(std::lround(static_cast<float>(ware->second.price) * number(entry.values[6])));
        }
    });
    std::vector<Ware> market;
    market.reserve(wares.size());
    for (auto& ware : wares) market.push_back(std::move(ware.second));
    return market;
}

}  // namespace fl
