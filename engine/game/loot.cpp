#include "game/loot.h"

#include "game/state_io.h"

#include <algorithm>

#include "game/flight.h"

namespace fl {
namespace {

// ponytail: the pull speed, the drift and the life of a crate are not in the INI files (the tractor says only how far
// it reaches and how fast the beam grows); these are values to tune by feel.
constexpr float kPullSpeed = 150;   // m/s
constexpr float kDrift = 0.12f;     // 1/s, how fast a free crate comes to rest
constexpr double kCrateLife = 600;  // s
constexpr float kScatter = 6;       // m/s of the push a crate gets from the blast
constexpr float kShare = 0.3f;      // of the wreck's speed a crate keeps

}  // namespace

int LootField::spawn(const std::string& item, int count, Vec3 position, Vec3 velocity) {
    Crate crate;
    crate.id = next_++;
    crate.item = item;
    crate.count = count;
    crate.position = position;
    crate.velocity = velocity;
    crates_.push_back(std::move(crate));
    return crates_.back().id;
}

void LootField::leave(const std::vector<Drop>& drops, Vec3 position, Vec3 velocity, Dice& dice) {
    for (const Drop& drop : drops) {
        const Vec3 way = normalize({dice.next() - 0.5f, dice.next() - 0.5f, dice.next() - 0.5f});
        spawn(drop.item, drop.count, position + way * 8.0f,
              velocity * kShare + way * (kScatter * (0.5f + dice.next())));
    }
}

int LootField::tractor(const LootTable& table, Reach reach, Grab grab) {
    const Vec3 ship = reach.ship;
    float room = reach.room;
    std::vector<Crate*> in_range;
    for (Crate& crate : crates_)
        if (!crate.pulled && length(crate.position - ship) <= reach.range) in_range.push_back(&crate);
    std::sort(in_range.begin(), in_range.end(),
              [&](const Crate* a, const Crate* b) { return length(a->position - ship) < length(b->position - ship); });
    int taken = 0;
    for (Crate* crate : in_range) {
        const float volume = table.volume(crate->item) * static_cast<float>(crate->count);
        if (volume > room) continue;
        room -= volume;
        crate->pulled = true;
        ++taken;
        if (grab == Grab::Nearest) break;
    }
    return taken;
}

std::vector<Pickup> LootField::step(Vec3 ship, float reach, float range) {
    std::vector<Pickup> picked;
    std::vector<Crate> staying;
    for (Crate& crate : crates_) {
        const Vec3 way = ship - crate.position;
        const float distance = length(way);
        if (crate.pulled && distance <= reach) {
            picked.push_back({crate.item, crate.count});
            continue;
        }
        if (crate.pulled && distance > range) crate.pulled = false;  // the beam lost it
        if (crate.pulled)
            crate.velocity = normalize(way) * kPullSpeed;
        else
            crate.velocity = crate.velocity * (1 - kDrift * kTick);
        crate.position = crate.position + crate.velocity * kTick;
        crate.age += kTick;
        if (crate.age < kCrateLife) staying.push_back(std::move(crate));
    }
    crates_.swap(staying);
    return picked;
}

void LootField::remove(int id) {
    crates_.erase(std::remove_if(crates_.begin(), crates_.end(), [id](const Crate& crate) { return crate.id == id; }),
                  crates_.end());
}

void LootField::io(Archive& a) {
    a(crates_, next_);
}

}  // namespace fl
