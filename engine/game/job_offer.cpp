#include "game/job_offer.h"

#include <algorithm>
#include <cmath>

#include "core/archive.h"
#include "core/text.h"

namespace fl {
namespace {

// The tables of names in the forms a sentence needs: a table for each form, one behind the other.
constexpr std::uint32_t kGroupNames = 328680, kSolarNames = 329680, kLootNames = 330680, kZoneNames = 331680;
constexpr std::uint32_t kStep = 100, kZoneStep = 200;
constexpr float kPi = 3.14159265f;
constexpr float kRefuses = -0.2f;        // who feels like this offers nothing (content.dll 0x06f35140)
constexpr float kEnemies = -0.6f;        // assumed: the groups another one fights, as everywhere in the engine
constexpr float kPlatformShare = 0.25f;  // of the difficulty, for the platforms beside something else

enum class SolarKind { Station, Platform };

// What the placeholders of a sentence stand for, by their letter and number.
struct Words {
    std::vector<std::uint32_t> groups, solars, loot, zones;
    std::string sector;
    std::vector<std::string> strings, bases;
    std::vector<int> numbers;
};

template <class T>
const T* at(const std::vector<T>& list, size_t i) {
    return i < list.size() ? &list[i] : nullptr;
}

// What stands behind a %: the letter, the number of the thing and the grammatical form.
struct Slot {
    char kind = 0;
    size_t index = 0;
    std::uint32_t form = 0;
};

std::string placeholder(const Texts& texts, const Words& words, const Slot& slot) {
    const char kind = slot.kind;
    const size_t index = slot.index;
    const auto table = [&](const std::vector<std::uint32_t>& list, std::uint32_t first, std::uint32_t step) {
        const std::uint32_t* name = at(list, index);
        return name ? texts.name(first + slot.form * step + *name) : std::string();
    };
    if (kind == 'F') return table(words.groups, kGroupNames, kStep);
    if (kind == 'I') return table(words.solars, kSolarNames, kStep);
    if (kind == 'L') return table(words.loot, kLootNames, kStep);
    if (kind == 'Z') {
        const std::uint32_t* zone = at(words.zones, index);
        return table(words.zones, kZoneNames, kZoneStep) + (zone && !*zone ? " " + words.sector : "");
    }
    if (kind == 'd') return at(words.numbers, index) ? std::to_string(words.numbers[index]) : "";
    const std::string* text = at(kind == 'B' ? words.bases : words.strings, index);
    return text ? *text : "";
}

bool digit(const std::string& text, size_t i) {
    return i < text.size() && text[i] >= '0' && text[i] <= '9';
}

// %F0v4: the group number 0 in its form 4; without a number it is the next one of its letter.
std::string filled(const Texts& texts, const std::string& text, const Words& words) {
    std::string out;
    std::map<char, size_t> next;
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] != '%' || i + 1 >= text.size() || std::string("FILZdsB").find(text[i + 1]) == std::string::npos) {
            out += text[i];
            continue;
        }
        const char kind = text[++i];
        size_t index = next[kind];
        if (digit(text, i + 1)) index = static_cast<size_t>(text[++i] - '0');
        next[kind] = index + 1;
        std::uint32_t form = 0;
        if (i + 1 < text.size() && text[i + 1] == 'v' && digit(text, i + 2)) {
            form = static_cast<std::uint32_t>(text[i + 2] - '0');
            i += 2;
        }
        out += placeholder(texts, words, {kind, index, form});
    }
    return out;
}

// One offer in the making: what the arguments of the texts stand for.
struct Draft {
    const JobAsk& ask;
    JobOffer offer;
    const JobZone* zone = nullptr;
    const JobLoot* loot = nullptr;
    std::string first, last;

    std::uint32_t solar(SolarKind kind) const {
        for (const JobTarget& target : offer.solars)
            if (target.big == (kind == SolarKind::Station)) return target.name;
        return 0;
    }

    void add(const std::string& argument, Words& words) const {
        const auto group = [&](const std::string& name) {
            const JobGroup* found = ask.book.group(name);
            words.groups.push_back(found ? found->name : 0);
        };
        if (argument == "offer_group") group(offer.group);
        if (argument == "hostile_group") group(offer.hostile);
        if (argument == "big_solar") words.solars.push_back(solar(SolarKind::Station));
        if (argument == "other_solar") words.solars.push_back(solar(SolarKind::Platform));
        if (argument == "critical_loot") words.loot.push_back(loot ? loot->name : 0);
        if (argument == "offer_base") words.bases.push_back(ask.texts.name(ask.base_name));
        if (argument == "mission_difficulty") words.numbers.push_back(shown_difficulty(offer.difficulty));
        if (argument == "reward_money") words.numbers.push_back(offer.pay);
        if (argument == "target_full_name") {
            words.strings.push_back(first);
            words.strings.push_back(last);
        }
        if (argument != "target_zone") return;
        words.zones.push_back(zone->area);
        words.sector = zone->sector;
    }

    bool fits(const JobPhrase& phrase) const {
        if (phrase.when == JobPhrase::When::Always) return true;
        for (const std::string& argument : phrase.args) {
            if (argument != "offer_group" && argument != "hostile_group") continue;
            const JobGroup* group = ask.book.group(argument == "offer_group" ? offer.group : offer.hostile);
            return group && group->plural == (phrase.when == JobPhrase::When::Plural);
        }
        return phrase.when == JobPhrase::When::Singular;
    }

    std::string say(const JobText& text) const {
        std::string out;
        for (const JobPhrase& phrase : text) {
            if (!fits(phrase)) continue;
            Words words;
            for (const std::string& argument : phrase.args) add(argument, words);
            if (words.numbers.empty()) words.numbers.push_back(kReturnSeconds);  // the one text with a bare number
            const std::string sentence = filled(ask.texts, ask.texts.name(phrase.ids), words);
            if (!out.empty() && out.back() != ' ' && out.back() != '\n') out += ' ';
            out += sentence;
        }
        while (!out.empty() && (out.back() == ' ' || out.back() == '\n' || out.back() == '\r')) out.pop_back();
        return out;
    }
};

using Path = std::vector<const JobNode*>;

// The ways through the tree that this offer may take, with the choices on them.
struct Walk {
    const Draft& draft;
    std::string zone_kind;
    std::map<const JobNode*, std::vector<std::pair<Path, std::set<std::string>>>> ends;  // by the last node
    std::vector<const JobNode*> order;  // of the ends, as they were found
    Path path;
    std::set<std::string> flags;

    bool allowed(const JobNode& node) const {
        const JobOffer& offer = draft.offer;
        if (!node.implemented || offer.difficulty < node.low || offer.difficulty > node.high) return false;
        if (!node.offers.empty() && !node.offers.count(offer.group)) return false;
        if (!node.hostiles.empty() && !node.hostiles.count(offer.hostile)) return false;
        return node.zones.empty() || node.zones.count(zone_kind) > 0;
    }

    void go(int id) {
        const auto found = draft.ask.book.nodes.find(id);
        if (found == draft.ask.book.nodes.end() || path.size() > 200 || !allowed(found->second)) return;
        const JobNode& node = found->second;
        if (std::find(path.begin(), path.end(), &node) != path.end()) return;  // a damaged file: a loop
        const std::set<std::string> before = flags;
        path.push_back(&node);
        if (!node.flag.empty()) flags.insert(node.flag);
        if (node.children.empty()) {
            if (!ends.count(&node)) order.push_back(&node);
            ends[&node].emplace_back(path, flags);
        }
        const std::set<std::string> here = flags;
        for (size_t i = 0; i < node.children.size(); ++i) {
            flags = here;
            // "branch" only sorts by who offers: it is no choice of the mission.
            if (!node.decision.empty() && node.decision != "branch" && i == 0) flags.insert(node.decision);
            go(node.children[i]);
        }
        flags = before;
        path.pop_back();
    }
};

template <class T, class Weight>
const T* choose(const std::vector<T>& list, Dice& dice, Weight weight) {
    float sum = 0;
    for (const T& each : list) sum += weight(each);
    float left = dice.next() * sum;
    for (const T& each : list) {
        left -= weight(each);
        if (left < 0) return &each;
    }
    return list.empty() ? nullptr : &list.back();
}

template <class T>
const T* any(const std::vector<T>& list, Dice& dice) {
    return list.empty() ? nullptr : &list[static_cast<size_t>(dice.between(0, static_cast<int>(list.size()) - 1))];
}

// A solar of the group for this difficulty; without one for exactly it the nearest easier one.
const JobSolar* pick_solar(const Draft& draft, SolarKind kind, float difficulty, Dice& dice) {
    std::vector<const JobSolar*> right;
    const JobSolar* easier = nullptr;
    for (const JobSolar& solar : draft.ask.book.solars) {
        if (solar.big != (kind == SolarKind::Station) ||
            (!solar.groups.empty() && !solar.groups.count(draft.offer.hostile)))
            continue;
        if (!solar.only_in.empty() && draft.zone->kind == "open") continue;
        if (difficulty >= solar.low && difficulty <= solar.high) right.push_back(&solar);
        if (solar.high <= difficulty && (!easier || solar.high > easier->high)) easier = &solar;
    }
    const JobSolar* const* found = any(right, dice);
    return found ? *found : easier;
}

JobTarget placed(const JobSolar& solar, Vec3 offset, float difficulty) {
    const float share = solar.high > solar.low ? (difficulty - solar.low) / (solar.high - solar.low) : 0;
    const float hull = solar.hull + (solar.hull_most - solar.hull) * std::max(0.0f, std::min(1.0f, share));
    // content.dll 0x06f9af40: the harder the offer is for this station, the better its gunner.
    constexpr const char* kPilots[] = {"pilot_rm_solar_easiest", "pilot_rm_solar_easy", "pilot_rm_solar_hard",
                                       "pilot_rm_solar_hardest"};
    const int pilot = static_cast<int>(std::max(0.0f, std::min(0.999f, share)) * static_cast<float>(solar.pilots));
    return {solar.archetype, solar.loadout, solar.big, hull, offset, solar.name, kPilots[std::min(pilot, 3)]};
}

// false if the group has no such thing.
bool place_solars(Draft& draft, Dice& dice) {
    JobOffer& offer = draft.offer;
    const bool big = offer.has("big_solar"), battle = offer.has("defensive_solars_at_main_battle");
    const bool platforms = battle || offer.has("defensive_solars");
    if (!big && !platforms) return true;
    std::vector<const JobFormation*> shapes;
    for (const JobFormation& shape : draft.ask.book.formations)
        if (shape.big.empty() != big) shapes.push_back(&shape);
    const JobFormation* const* shape = any(shapes, dice);
    if (!shape) return false;
    if (big) {
        const JobSolar* station = pick_solar(draft, SolarKind::Station, offer.difficulty, dice);
        if (!station) return false;
        offer.solars.push_back(placed(*station, (*shape)->big.front(), offer.difficulty));
    }
    if (!platforms) return true;
    const auto spots = static_cast<int>((*shape)->defensive.size());
    // ponytail: one kind of platform for a place; its number is that of a main battle in content.dll 0x06f9bee0.
    const int count = std::min(spots, dice.between(1, 3));
    const JobSolar* platform = pick_solar(draft, SolarKind::Platform, offer.difficulty * kPlatformShare, dice);
    if (!platform || count <= 0) return false;
    for (int i = 0; i < count; ++i) {
        offer.solars.push_back(
            placed(*platform, (*shape)->defensive[static_cast<size_t>(i)], offer.difficulty * kPlatformShare));
        if (count > 1) offer.solars.back().name = platform->name + 1;  // the tables have the plural behind it
    }
    return true;
}

bool pick_loot(Draft& draft, Dice& dice) {
    if (!draft.offer.has("target_drops_critical_loot")) return true;
    const char* kind = draft.offer.has("bring_back_loot")   ? "return"
                       : draft.offer.has("tractor_in_loot") ? "tractor"
                                                            : "destroy";
    std::vector<const JobLoot*> fitting;
    for (const JobLoot& loot : draft.ask.book.loot)
        if (loot.kind == kind && (loot.groups.empty() || loot.groups.count(draft.offer.hostile)))
            fitting.push_back(&loot);
    const JobLoot* const* found = any(fitting, dice);
    if (!found) return false;
    draft.loot = *found;
    draft.offer.loot = draft.loot->item;
    return true;
}

// One of the names a group's pilots have; the original has numbers of texts for them.
std::string pick_name(const Texts& texts, std::pair<std::uint32_t, std::uint32_t> range, Dice& dice) {
    if (range.second < range.first) return "";
    return texts.name(range.first +
                      static_cast<std::uint32_t>(dice.between(0, static_cast<int>(range.second - range.first))));
}

void write_texts(Draft& draft, const Path& path, Dice& dice) {
    const size_t version = static_cast<size_t>(dice.between(0, 2));  // three wordings, one for the whole offer
    JobOffer& offer = draft.offer;
    std::vector<std::string> parts;
    for (const JobNode* node : path) {
        if (!node->texts.empty()) {
            const std::string words = draft.say(node->texts[version % node->texts.size()]);
            if (!words.empty()) parts.push_back(words);
        }
        for (const auto& objective : node->objectives) offer.objectives[objective.first] = draft.say(objective.second);
        if (!node->reward.empty()) offer.reward = draft.say(node->reward);
        if (!node->failure.empty()) offer.failure = draft.say(node->failure);
    }
    // The first text of the tree is the line with difficulty and pay.
    if (!parts.empty()) offer.headline = parts.front();
    for (size_t i = 1; i < parts.size(); ++i) offer.text += (i > 1 ? " " : "") + parts[i];
}

// Who the group fights there. Assumed: an enemy of the group that flies in the system and that the zone is for; the
// place in the original's code was not followed.
std::string pick_hostile(const JobAsk& ask, const std::string& group, const JobZone& zone, Dice& dice) {
    const Faction* client = ask.factions.find(group);
    std::vector<std::string> in_system, all;
    if (!client) return "";
    for (const auto& toward : client->toward) {
        const JobGroup* enemy = ask.book.group(toward.first);
        if (toward.second > kEnemies || !enemy || enemy->fighters.empty()) continue;
        if (enemy->lawful ? !zone.lawful : !zone.unlawful) continue;
        all.push_back(toward.first);
        if (ask.places.groups.count(toward.first)) in_system.push_back(toward.first);
    }
    const std::string* found = any(in_system.empty() ? all : in_system, dice);
    return found ? *found : std::string();
}

bool fill_offer(Draft& draft, Dice& dice) {
    JobOffer& offer = draft.offer;
    Walk walk{draft, draft.zone->kind, {}, {}, {}, {}};
    walk.go(2);  // the root of the tree
    const JobNode* const* end = choose(walk.order, dice, [](const JobNode* node) { return node->weight; });
    if (!end) return false;
    const auto& way = *any(walk.ends[*end], dice);
    offer.flags = way.second;
    offer.kind = offer.has("destroy_solars_mission") ? JobKind::Solars
                 : offer.has("assassinate_ship")     ? JobKind::Assassinate
                                                     : JobKind::Ships;
    if (!place_solars(draft, dice) || !pick_loot(draft, dice)) return false;
    if (offer.kind == JobKind::Assassinate) {
        const JobGroup* enemy = draft.ask.book.group(offer.hostile);
        draft.first = pick_name(draft.ask.texts, enemy->first_names, dice);
        draft.last = pick_name(draft.ask.texts, enemy->last_names, dice);
        offer.target = draft.first + " " + draft.last;
    }
    write_texts(draft, way.first, dice);
    return true;
}

}  // namespace

void JobOffer::io(Archive& a) {
    a(kind, base, system, zone, group, hostile, place, difficulty, pay, seed, flags);
    const std::uint32_t n = a.count(solars.size());
    if (a.loading()) solars.resize(n);
    for (JobTarget& solar : solars)
        a(solar.archetype, solar.loadout, solar.big, solar.hull, solar.offset, solar.name, solar.pilot);
    a(loot, target, text, headline, reward, failure, objectives);
}

// content.dll 0x06f4ad60: from the player's difficulty / 1.3689^3 to times 1.3689^3, cut to the band of the base; the
// cosine makes the easier half likelier.
float roll_difficulty(float player, float low, float high, Dice& dice) {
    const float reach = 1.3689f * 1.3689f * 1.3689f;
    const float least = std::min(100.0f, player / reach), most = std::min(100.0f, player * reach);
    if (most <= low) return -1;
    const float top = high <= most ? high : most;
    const float bottom = std::max(low, high <= most ? high / reach : least);
    return top - (top - bottom) * std::cos(dice.next() * kPi / 2);
}

// content.dll 0x06f9e9b0.
int shown_difficulty(float difficulty) {
    const float d = difficulty;
    const float shown = d >= 0.900376f ? 6.3693f * std::log(d) + 13.668f
                                       : 15.193f * d * d * d - 28.236f * d * d + 28.682f * d - 1.0113f;
    return std::max(1, static_cast<int>(std::floor(std::max(0.0f, shown) + 0.5f)));
}

// content.dll 0x06f04450: so many tries for so many offers, by the weights of the groups on the base.
std::vector<JobOffer> make_offers(const JobAsk& ask, const JobBoardData& board, std::uint32_t seed) {
    Dice dice(seed);
    std::vector<JobClient> clients;
    for (const JobClient& client : board.clients)
        if (ask.reputation.of(client.group) > kRefuses) clients.push_back(client);
    std::vector<JobOffer> offers;
    const int wanted = dice.between(board.fewest, board.most);
    if (clients.empty() || ask.places.zones.empty()) return offers;
    for (int tries = std::max(20, 2 * wanted); tries > 0 && static_cast<int>(offers.size()) < wanted; --tries) {
        const JobClient& client = *choose(clients, dice, [](const JobClient& each) { return each.weight; });
        Draft draft{ask, {}, any(ask.places.zones, dice), nullptr, "", ""};
        JobOffer& offer = draft.offer;
        offer.difficulty = roll_difficulty(ask.player, client.low, client.high, dice);
        offer.group = client.group;
        offer.hostile = pick_hostile(ask, client.group, *draft.zone, dice);
        if (offer.difficulty < 0 || offer.hostile.empty()) continue;
        offer.base = ask.base;
        offer.system = ask.system;
        offer.zone = draft.zone->nickname;
        offer.place = draft.zone->middle;
        offer.pay = static_cast<int>(on_curve(ask.book.pay, offer.difficulty));
        offer.seed = static_cast<std::uint32_t>(dice.between(1, 1 << 30));
        if (fill_offer(draft, dice)) offers.push_back(std::move(offer));
    }
    return offers;
}

}  // namespace fl
