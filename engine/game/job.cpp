#include "game/job.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <stdexcept>

#include "core/archive.h"
#include "core/text.h"

namespace fl {
namespace {

constexpr std::uint32_t kJobVersion = 2;
// The official guide (docs/quellen.md, G, chapter 9): stay within 2,500 m of the waypoint, else the fight is left.
// Assumed: the enemies are there from twice as far.
constexpr float kArrive = 5000, kLeave = 2500;
constexpr double kReinforceAfter = 30;                // seconds, as the choices of the tree are called
constexpr float kFirstNear = 5500, kFirstFar = 6000;  // of the first fight from the second (content.dll 0x06f9c100)
constexpr float kCrateHull = 250;                     // hit_pts of the rm_* cargo
constexpr float kCrateSize = 15;
constexpr double kCrateSafe = 3;   // seconds until the shots that were still under way are gone
constexpr float kFleeHull = 0.5f;  // the target gets away from the first fight with this share
constexpr float kPi = 3.14159265f;
constexpr std::uint32_t kBack = 0xC0101828u, kText = 0xFFFFFFFFu, kMark = 0xFFFFD040u;

float distance_to_line(Vec3 point, Vec3 from, Vec3 to) {
    const Vec3 way = to - from;
    const float length_squared = dot(way, way);
    const float share =
        length_squared > 0 ? std::max(0.0f, std::min(1.0f, dot(point - from, way) / length_squared)) : 0;
    return length(from + way * share - point);
}

Vec3 on_ring(Vec3 middle, float radius, Dice& dice) {
    const float angle = dice.next() * 2 * kPi;
    return middle + Vec3{std::cos(angle) * radius, 0, std::sin(angle) * radius};
}

}  // namespace

Job::Job(JobOffer offer, Space& space, Skirmish& skirmish, const JobBook& book)
    : offer_(std::move(offer)), space_(space), skirmish_(skirmish), book_(book), dice_(offer_.seed) {
    first_place_ = on_ring(offer_.place, kFirstNear + dice_.next() * (kFirstFar - kFirstNear), dice_);
}

Bytes Job::save() const {
    Archive a;
    std::uint32_t version = kJobVersion;
    JobOffer offer = offer_;
    bool carried = phase_ == Phase::Return;
    a(version, offer, carried);
    std::uint32_t sum = checksum(a.bytes().data(), a.bytes().size());
    a(sum);
    return a.bytes();
}

std::unique_ptr<Job> Job::load(const Bytes& saved, Space& space, Skirmish& skirmish, const JobBook& book) {
    if (saved.size() < sizeof(std::uint32_t)) return nullptr;
    const size_t size = saved.size() - sizeof(std::uint32_t);
    if (ByteView{saved.data(), saved.size()}.read<std::uint32_t>(size) != checksum(saved.data(), size)) return nullptr;
    Archive a(ByteView{saved.data(), size});
    std::uint32_t version = 0;
    a(version);
    if (version != kJobVersion) return nullptr;
    JobOffer offer;
    bool carried = false;
    a(offer, carried);
    auto job = std::make_unique<Job>(std::move(offer), space, skirmish, book);
    if (carried) job->phase_ = Phase::Return;
    return job;
}

float Job::from(Vec3 point) const {
    return length(space_.ship().position - point);
}

Vec3 Job::goal() const {
    if (phase_ == Phase::Loot) return crate_place_;
    const bool first = phase_ == Phase::PreBattle || (phase_ == Phase::Travel && offer_.has("pre_battle"));
    return first ? first_place_ : offer_.place;
}

// The share of the whole difficulty one wave has (content.dll 0x06f9b790 for ships, 0x06f9a700 for solars).
float Job::wave_difficulty() const {
    const auto waves = [this](std::initializer_list<const char*> names) {
        float n = 0;
        for (const char* name : names) n += offer_.has(name) ? 1.0f : 0.0f;
        return n;
    };
    if (offer_.kind == JobKind::Solars)
        return offer_.difficulty * 0.6f /
               std::max(1.0f, waves({"hostile_ships_at_installation", "hostile_ships_after_30_s"}));
    const float whole = offer_.difficulty * (offer_.has("bring_back_loot") ? 0.9f : 1.0f);
    if (offer_.kind == JobKind::Assassinate)
        return whole / ((waves({"pre_battle_non_target_wave", "main_battle_non_target_wave"}) + 2) * 0.5f);
    return whole /
           ((waves({"pre_battle_wave_1", "pre_battle_wave_2", "main_battle_wave_1", "main_battle_wave_2"}) + 1) * 0.5f);
}

int Job::bring_ship(const std::string& group, int rank, Vec3 at) {
    const JobGroup* who = book_.group(group);
    if (!who) return 0;
    std::vector<const JobShip*> fitting;
    for (const JobShip& ship : who->fighters)
        if (ship.ranks.count(rank)) fitting.push_back(&ship);
    if (fitting.empty()) return 0;
    const JobShip& ship = *fitting[static_cast<size_t>(dice_.between(0, static_cast<int>(fitting.size()) - 1))];
    ShipState state;
    state.position = at;
    state.rotation = heading(normalize(space_.ship().position - at));
    const bool foe = same_name(group, offer_.hostile);
    try {
        const int id = skirmish_.add(ship.arch, ship.loadout, foe ? kEnemySide : kPlayerSide, state);
        skirmish_.set_pilot(id, ship.pilot);
        skirmish_.set_group(id, group);
        skirmish_.battle().attack(id, 0);
        return id;
    } catch (const std::runtime_error& error) {
        std::printf("job: %s\n", error.what());
        return 0;
    }
}

// A difficulty no rank of the group answers takes the nearest easier one, then the nearest harder one.
std::vector<int> Job::bring_wave(const std::string& group, float difficulty, Vec3 at, int most) {
    JobWave wave = roll_wave(book_, group, difficulty, dice_);
    for (float d = difficulty; !wave.count && d > 0.01f; d *= 0.8f) wave = roll_wave(book_, group, d, dice_);
    for (float d = difficulty; !wave.count && d < 100; d *= 1.25f) wave = roll_wave(book_, group, d, dice_);
    std::vector<int> ids;
    for (int i = 0; i < std::min(wave.count, most); ++i) {
        const int id = bring_ship(group, wave.rank, at + Vec3{static_cast<float>(i) * 80, 0, 0});
        if (id) ids.push_back(id);
    }
    return ids;
}

void Job::bring_target(Vec3 at) {
    const bool alone = !offer_.has("main_battle_non_target_wave");
    const float difficulty = wave_difficulty() * 1.5f * (alone ? 1.3f : 1.0f);
    const std::vector<int> ids =
        bring_wave(offer_.hostile, difficulty, at, offer_.has("target_spawns_with_wave") ? 8 : 1);
    if (ids.empty()) return;
    target_ = ids.front();
    ships_.insert(ids.begin(), ids.end());
}

void Job::bring_solars() {
    for (const JobTarget& solar : offer_.solars) {
        ShipState state;
        state.position = offer_.place + solar.offset;
        const int id = skirmish_.add_solar(solar.archetype, solar.loadout, kEnemySide, state);
        if (!id) continue;
        skirmish_.battle().set_hull(id, solar.hull);
        skirmish_.set_pilot(id, solar.pilot);
        skirmish_.set_group(id, offer_.hostile);
        (solar.big ? stations_ : platforms_).insert(id);
    }
}

void Job::start_pre_battle() {
    phase_ = Phase::PreBattle;
    since_ = space_.time();
    const bool hunt = offer_.kind == JobKind::Assassinate;
    const int waves =
        hunt ? (offer_.has("pre_battle_non_target_wave") ? 1 : 0) : 1 + (offer_.has("pre_battle_wave_2") ? 1 : 0);
    if (hunt && offer_.has("target_spawns_at_pre_battle")) {
        bring_target(first_place_);
        if (target_) skirmish_.battle().protect(target_, kFleeHull);
    }
    for (int i = 0; i < waves; ++i)
        for (const int id : bring_wave(offer_.hostile, wave_difficulty(), on_ring(first_place_, 600, dice_), 8))
            ships_.insert(id);
}

void Job::flee() {
    phase_ = Phase::Chase;
    for (const int id : ships_) skirmish_.battle().go_to(id, offer_.place);
    if (target_) skirmish_.battle().protect(target_, 1);
}

void Job::start_battle() {
    inside_ = false;
    phase_ = Phase::Battle;
    since_ = space_.time();
    for (const int id : ships_) skirmish_.battle().attack(id, 0);
    bring_solars();
    const Vec3 at = on_ring(offer_.place, 700, dice_);
    if (offer_.kind == JobKind::Assassinate) {
        if (target_)
            skirmish_.battle().protect(target_, 0);
        else
            bring_target(at);
    }
    const bool wave = offer_.kind == JobKind::Solars        ? offer_.has("hostile_ships_at_installation")
                      : offer_.kind == JobKind::Assassinate ? offer_.has("main_battle_non_target_wave")
                                                            : true;
    if (wave)
        for (const int id : bring_wave(offer_.hostile, wave_difficulty(), on_ring(at, 300, dice_), 8))
            ships_.insert(id);
    if (offer_.has("friendly_ships_at_installation") || offer_.has("friendly_ships_at_main_battle"))
        bring_wave(offer_.group, wave_difficulty() * 0.5f, on_ring(offer_.place, 2500, dice_), 8);
    // ponytail: the tree also knows reinforcements without end; here a second wave comes once.
    reinforced_ = false;
}

void Job::reinforce() {
    reinforced_ = true;
    if (offer_.has("hostile_ships_after_30_s") || offer_.has("main_battle_wave_2"))
        for (const int id : bring_wave(offer_.hostile, wave_difficulty(), on_ring(offer_.place, 2500, dice_), 8))
            ships_.insert(id);
    if (offer_.has("friendly_ships_after_30_s"))
        bring_wave(offer_.group, wave_difficulty() * 0.5f, on_ring(space_.ship().position, 1500, dice_), 8);
}

bool Job::won() const {
    const bool waves_to_come =
        !reinforced_ && (offer_.has("hostile_ships_after_30_s") || offer_.has("main_battle_wave_2"));
    if (offer_.kind == JobKind::Assassinate) return target_dead_;
    if (offer_.kind == JobKind::Ships) return ships_.empty() && platforms_.empty() && !waves_to_come;
    return (stations_.empty() || !offer_.has("pk_big_solar")) &&
           (platforms_.empty() || !offer_.has("pk_defensive_solars")) &&
           ((ships_.empty() && !waves_to_come) || !offer_.has("pk_hostile_ships"));
}

void Job::hear(const std::vector<BattleEvent>& events) {
    for (const BattleEvent& event : events) {
        if (event.type != BattleEvent::Type::Destroyed) continue;
        ships_.erase(event.ship);
        stations_.erase(event.ship);
        platforms_.erase(event.ship);
        if (!target_ || event.ship != target_) continue;
        target_ = 0;
        target_dead_ = true;
        crate_place_ = event.position;
    }
}

// The escorts are beaten and the target has had enough, or whoever runs has fought long enough.
bool Job::first_fight_over() {
    const Fighter* target = target_ ? skirmish_.battle().find(target_) : nullptr;
    const bool runs = target || offer_.has("pre_battle_wave_runs");
    if (runs && space_.time() - since_ > kReinforceAfter) return true;
    if (target && target->hull > target->spec.hull * (kFleeHull + 0.01f)) return false;
    return ships_.size() == (target_ ? 1u : 0u);
}

void Job::fight_on() {
    const bool waited = space_.time() - since_ > kReinforceAfter;
    if (!reinforced_ && (waited || (ships_.empty() && !target_dead_))) reinforce();
    if (!won()) return;
    if (offer_.loot.empty()) {
        outcome_ = Outcome::Done;
        return;
    }
    phase_ = Phase::Loot;
    crate_hull_ = kCrateHull;
}

void Job::go_on() {
    if (phase_ == Phase::PreBattle) {
        if (first_fight_over()) flee();
        return;
    }
    if (phase_ == Phase::Battle) {
        fight_on();
        return;
    }
    if (phase_ == Phase::Loot || from(goal()) >= kArrive) return;
    if (phase_ == Phase::Travel && offer_.has("pre_battle"))
        start_pre_battle();
    else
        start_battle();
}

void Job::watch_loot() {
    const std::vector<Crate>& crates = skirmish_.loot().crates();
    const auto crate = std::find_if(crates.begin(), crates.end(), [this](const Crate& c) { return c.id == crate_; });
    if (crate == crates.end()) {  // the first time, or the field dropped it for its age
        crate_ = skirmish_.loot().spawn(offer_.loot, 1, crate_place_, {});
        return;
    }
    crate_place_ = crate->position;
    if (crate->age < kCrateSafe) return;
    for (const Shot& shot : skirmish_.battle().shots()) {
        if (shot.owner != skirmish_.player()) continue;
        const Vec3 next = shot.position + shot.velocity * kTick;
        if (distance_to_line(crate_place_, shot.position, next) < kCrateSize) crate_hull_ -= shot.hull_damage;
    }
    if (crate_hull_ > 0) return;
    skirmish_.loot().remove(crate_);
    outcome_ = offer_.has("destroy_loot") ? Outcome::Done : Outcome::Failed;
}

// Assumed: cargo that was to be destroyed and is taken on board instead is out of the enemy's hands just as well.
bool Job::take(const std::string& item) {
    if (phase_ != Phase::Loot || !same_name(item, offer_.loot)) return false;
    if (offer_.has("bring_back_loot"))
        phase_ = Phase::Return;
    else
        outcome_ = Outcome::Done;
    return true;
}

void Job::landed(const std::string& base) {
    if (phase_ == Phase::Return && same_name(base, offer_.base)) outcome_ = Outcome::Done;
}

void Job::watch_range() {
    const float away = from(goal());
    inside_ = inside_ || away < kLeave;  // the way in does not count
    outside_ = inside_ && away > kLeave ? outside_ + kTick : 0;
    if (outside_ > kReturnSeconds) fail();
}

void Job::tick() {
    if (outcome_ != Outcome::Running || phase_ == Phase::Return) {
        space_.clear_waypoint();
        return;
    }
    if (!same_name(space_.sector().system, offer_.system)) {
        if (phase_ != Phase::Travel) fail();  // the ships of the fight are gone with the system
        return;
    }
    space_.set_waypoint(goal());
    go_on();
    if (phase_ == Phase::Loot && outcome_ == Outcome::Running) watch_loot();
    if (phase_ == Phase::PreBattle || phase_ == Phase::Battle) watch_range();
}

void Job::leave() {
    space_.clear_waypoint();
}

std::string Job::objective() const {
    const auto words = [this](const char* name) {
        const auto found = offer_.objectives.find(name);
        return found == offer_.objectives.end() ? std::string() : found->second;
    };
    if (outside_ > 0) return words("return_to_battle");
    switch (phase_) {
        case Phase::Travel:
            return words(offer_.has("pre_battle") ? "guide_to_pre_battle" : "guide_to_main_battle");
        case Phase::PreBattle:
            return words(target_ && offer_.objectives.count("pb_kill_big_ships") ? "pb_kill_big_ships"
                                                                                 : "pb_kill_ships");
        case Phase::Chase:
            return words("guide_to_main_from_pre");
        case Phase::Loot:
            return words(offer_.has("destroy_loot") ? "destroy_loot" : "tractor_loot");
        case Phase::Return:
            return words("return_loot");
        case Phase::Battle:
            break;
    }
    if (offer_.kind == JobKind::Assassinate) return words("mb_kill_big_ships");
    if (!stations_.empty() && offer_.has("pk_big_solar")) return words("kill_big_solar");
    const bool platforms = offer_.kind == JobKind::Ships || offer_.has("pk_defensive_solars");
    if (ships_.empty() && !platforms_.empty() && platforms) return words("kill_other_solars");
    return words("mb_kill_ships");
}

void Job::draw(Painter& painter, const FlightView& view) const {
    const auto w = static_cast<float>(painter.width()), h = static_cast<float>(painter.height());
    const int size = static_cast<int>(0.026f * h);
    const std::string words = objective();
    if (!words.empty()) {
        const std::vector<std::string> lines = wrapped(painter, words, size, 0.26f * w);
        painter.fill(
            {0.72f * w, 0.05f * h, 0.27f * w, static_cast<float>(lines.size()) * static_cast<float>(size) * 1.25f + 8},
            kBack);
        for (size_t i = 0; i < lines.size(); ++i)
            painter.text({0.725f * w, 0.05f * h + 4 + static_cast<float>(i) * size * 1.25f}, lines[i], size, kText);
    }
    const Fighter* target = target_ ? skirmish_.battle().find(target_) : nullptr;
    float x = 0, y = 0;
    if (target && view.project(target->ship.position, x, y))
        painter.text({x * w + 0.03f * h, y * h - 0.05f * h}, offer_.target, size, kMark);
}

}  // namespace fl
