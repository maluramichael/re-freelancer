#include "game/skirmish.h"

#include <algorithm>
#include <utility>

#include "core/text.h"
#include "game/state_io.h"

namespace fl {
namespace {

constexpr size_t kKeptEvents = 4096;
constexpr float kDefaultRange = 600;  // where the guns meet with nothing chosen
// ponytail: the INI gives the tractor's reach and nothing about how close a crate must come to be taken in.
constexpr float kTakeIn = 25;

}  // namespace

Battle& Skirmish::battle() {
    if (!battle_) {
        battle_ = std::make_unique<Battle>(armory().rules());
        view();
    }
    return *battle_;
}

Armory& Skirmish::armory() const {
    if (!armory_) armory_ = std::make_unique<Armory>(install_);
    return *armory_;
}

BattleView& Skirmish::view() {
    if (!view_) view_ = std::make_unique<BattleView>(install_, library_);
    return *view_;
}

const ShipSpec* Skirmish::own_spec() const {
    if (const Fighter* own = battle_ ? battle_->find(player_) : nullptr) return &own->spec;
    if (!shown_read_) {
        shown_read_ = true;
        try {
            shown_ = std::make_unique<ShipSpec>(fitted_ ? armory().fitted(ship_, mounted_, hold_)
                                                        : armory().spec(ship_, loadout_));
        } catch (const std::exception& error) {
            std::printf("guns of the ship: %s\n", error.what());
        }
    }
    return shown_.get();
}

int Skirmish::add(const std::string& arch, const std::string& loadout, int side, const ShipState& state) {
    Battle& fight = battle();
    const int id = fight.add(armory_->spec(arch, loadout), side, state);
    const std::string group = factions().group_of_loadout(loadout);
    if (!group.empty()) groups_[id] = group;
    return id;
}

void Skirmish::set_pilot(int id, const std::string& pilot) {
    battle().set_preferences(id, armory_->preferences(pilot));
    battle().set_gunnery(id, armory_->gunnery(pilot));
}

void Skirmish::refit(const std::string& arch, std::vector<Mounted> mounted, std::map<std::string, int> hold) {
    ship_ = arch;
    mounted_ = std::move(mounted);
    hold_ = std::move(hold);
    fitted_ = true;
    shown_.reset();
    shown_read_ = false;
    if (battle_ && player_) {
        hull_ = hull();
        battle_->remove(player_);
    }
    player_ = 0;
}

int Skirmish::add_solar(const std::string& arch, const std::string& loadout, int side, const ShipState& state) {
    Battle& fight = battle();
    ShipSpec spec;
    if (!armory_->solar_spec(arch, loadout, spec)) return 0;
    const int id = fight.add(spec, side, state);
    fight.fly_outside(id);
    return id;
}

void Skirmish::ensure(const Space& space) {
    if (player_ && battle_->find(player_)) return;
    player_ = fitted_ ? battle_->add(armory_->fitted(ship_, mounted_, hold_), kPlayerSide, space.ship())
                      : add(ship_, loadout_, kPlayerSide, space.ship());
    battle_->fly_outside(player_);
    battle_->set_player(player_);
    set_hull(hull_);
}

void Skirmish::join(const Space& space) {
    battle();
    ensure(space);
}

std::vector<BattleEvent> Skirmish::take_events() {
    std::vector<BattleEvent> events;
    events.swap(events_);
    return events;
}

GunSounds Skirmish::take_sounds() {
    GunSounds sounds;
    std::swap(sounds, sounds_);
    return sounds;
}

bool Skirmish::fighting() const {
    return hunting_ && battle_ && player_ && battle_->nearest_enemy(player_) != 0;
}

void Skirmish::select_enemy() {
    target_ = battle_ && player_ ? battle_->nearest_enemy(player_) : 0;
}

void Skirmish::take_over(Space& space, Helm& helm) {
    if (!fighting() || space.launching_or_docking()) return;
    const Fighter* chosen = battle_->find(target_);
    if (!chosen || !chosen->alive || !battle_->hostile(player_, target_)) {
        select_enemy();
        breaking_ = false;
        chosen = battle_->find(target_);
    }
    Engagement engagement = engagement_of(*battle_->find(player_), *chosen);
    engagement.own = space.ship();
    engagement.flight = space.stats();
    engagement.breaking = breaking_;
    const AttackRun run = attack_run(engagement);
    breaking_ = run.breaking;
    space.order(Order::None);
    helm = run.helm;
}

float Skirmish::aim_distance(const Space& space) const {
    const Fighter* chosen = battle_ ? battle_->find(target_) : nullptr;
    if (chosen && chosen->alive) return length(chosen->ship.position - space.ship().position);
    return kDefaultRange;
}

void Skirmish::enter(const std::string& system) {
    if (!system_.empty() && !same_name(system, system_)) withdraw();
    system_ = system;
}

void Skirmish::io(Archive& a) {
    bool fight = battle_ != nullptr;
    a(system_, fight);
    if (fight) {
        battle();    // the rules and the pictures, for one that had no fight yet
        factions();  // before the standing is read: the first call sets the one of a new game
        battle_->io(a);
        if (a.loading()) battle_->shape_all([this](ShipSpec& spec) { armory_->shape(spec); });
    }
    a(carried_, events_, player_, target_, groups_, reputation_, field_, picked_, reached_, grab_, launches_);
    if (!a.loading()) return;
    sounds_ = {};
    if (view_) view_->clear();
}

void Skirmish::withdraw() {
    if (!battle_) return;
    std::vector<int> others;
    for (const auto& entry : battle_->fighters())
        if (entry.first != player_ && !carried_.count(entry.first)) others.push_back(entry.first);
    carried_.clear();
    for (const int id : others) battle_->remove(id);
    groups_.clear();
    scripted_.clear();
    battle_->clear_shots();
    field_.clear();
    view_->clear();
    target_ = 0;
}

void Skirmish::hear(const std::vector<BattleEvent>& events) {
    const auto once = [](std::vector<std::string>& names, const std::string& name) {
        if (std::find(names.begin(), names.end(), name) == names.end()) names.push_back(name);
    };
    const Fighter* own = battle_ ? battle_->find(player_) : nullptr;
    if (view_ && own)
        for (const BattleView::Lit& lit : view_->lit()) {
            const BattleView::Heard heard = view_->hearing(lit.effect);
            if (!heard.sound.empty() && length(lit.position - own->ship.position) < heard.range)
                once(sounds_.cloaks, heard.sound);
        }
    for (const BattleEvent& event : events) {
        // A ship that cloaks or appears is heard at its place, as far as the [EffectType] of its effect carries.
        if (view_ && own &&
            (event.type == BattleEvent::Type::Appearing || event.type == BattleEvent::Type::Vanishing)) {
            const BattleView::Heard heard = view_->hearing(event.effect);
            if (!heard.sound.empty() && length(event.position - own->ship.position) < heard.range)
                once(sounds_.cloaks, heard.sound);
        }
        if (event.ship != player_) continue;
        if (event.type == BattleEvent::Type::Fired) once(sounds_.fired, event.weapon);
        if (event.type == BattleEvent::Type::Empty) once(sounds_.empty, event.weapon);
    }
}

const FactionBook& Skirmish::factions() {
    if (!factions_) {
        factions_ = std::make_unique<FactionBook>(load_factions(install_));
        reputation_ = start_reputation(*factions_, "li_n_grp");
    }
    return *factions_;
}

Reputation& Skirmish::reputation() {
    factions();
    return reputation_;
}

void Skirmish::note_clash(const std::vector<BattleEvent>& events) {
    const auto hostile = [this](int id) { return battle_->hostile(id, player_); };
    for (const BattleEvent& event : events) {
        if (event.type == BattleEvent::Type::Fired && event.ship == player_ && hostile(target_)) clash_ = true;
        if (event.type != BattleEvent::Type::Hit) continue;
        if (event.ship == player_ && hostile(event.by)) clash_ = true;
        // A hit on a platform does not count, only on a ship.
        if (event.by == player_ && hostile(event.ship) && battle_->find(event.ship)->spec.type != "solar")
            clash_ = true;
    }
}

bool Skirmish::take_clash() {
    const bool clash = clash_;
    clash_ = false;
    return clash;
}

bool Skirmish::hostile_on_scanner(const Space& space) const {
    const ShipSpec* own = own_spec();
    if (!battle_ || !own) return false;
    const float reach = armory().scanner_range(*own);
    const std::map<int, Fighter>& others = battle_->fighters();
    return std::any_of(others.begin(), others.end(), [&](const auto& entry) {
        const Fighter& other = entry.second;
        return other.alive && battle_->hostile(entry.first, player_) &&
               length(other.ship.position - space.ship().position) <= reach;
    });
}

std::string Skirmish::group_of(int ship) const {
    const auto found = groups_.find(ship);
    return found == groups_.end() ? std::string() : found->second;
}

Attitude Skirmish::attitude(int ship) {
    const std::string group = group_of(ship);
    return group.empty() ? Attitude::Neutral : reputation().attitude(group);
}

// What the player destroys costs standing with its group (and its friends); whoever is hostile after that attacks.
void Skirmish::judge_kills(const std::vector<BattleEvent>& events) {
    bool changed = false;
    for (const BattleEvent& event : events)
        if (event.type == BattleEvent::Type::Destroyed && event.by == player_ && event.ship != player_)
            changed = happen(factions(), reputation_, group_of(event.ship), kKill) || changed;
    if (!changed) return;
    for (const auto& entry : battle_->fighters()) {
        if (entry.first == player_ || !entry.second.alive || attitude(entry.first) != Attitude::Hostile) continue;
        if (scripted_.count(entry.first)) continue;
        constexpr bool kHostileNow = true;
        battle_->set_hostile(entry.first, player_, kHostileNow);
        battle_->set_hostile(player_, entry.first, kHostileNow);
    }
}

const LootTable& Skirmish::loot_table() const {
    if (!loot_table_) loot_table_ = std::make_unique<LootTable>(load_loot_table(install_));
    return *loot_table_;
}

std::vector<Pickup> Skirmish::take_pickups() {
    std::vector<Pickup> picked;
    picked.swap(picked_);
    return picked;
}

// A wreck of the enemies leaves what it carried: its cargo and its fitted equipment, by the rules of the loot file.
void Skirmish::leave_loot(const std::vector<BattleEvent>& events) {
    for (const BattleEvent& event : events) {
        const Fighter* wreck = battle_->find(event.ship);
        if (event.type != BattleEvent::Type::Destroyed || event.ship == player_ || !wreck) continue;
        std::vector<Carried> carried;
        carried.reserve(wreck->spec.fitted.size() + wreck->spec.cargo.size());
        for (const Mounted& piece : wreck->spec.fitted) carried.push_back({piece.item, 1});
        for (const auto& cargo : wreck->spec.cargo) carried.push_back({cargo.first, cargo.second});
        // The same wreck rolls the same drops every time.
        Dice dice(static_cast<std::uint32_t>(event.ship) * 2654435761u +
                  static_cast<std::uint32_t>(battle_->time() * 60));
        field_.leave(roll_drops(loot_table(), carried, wreck->spec.level, dice), event.position, wreck->ship.velocity,
                     dice);
    }
}

// The player's tractor beam takes hold of crates, and the ones it brought in are picked up.
void Skirmish::pull_loot() {
    const Fighter* own = battle_->find(player_);
    if (!own) return;
    const float range = own->spec.tractor_range;
    if (grab_ && range > 0) {
        reached_ = range;
        field_.tractor(loot_table(), {own->ship.position, range, room_}, grab_ == 2 ? Grab::All : Grab::Nearest);
    }
    grab_ = 0;
    for (const Pickup& pickup : field_.step(own->ship.position, kTakeIn, range)) picked_.push_back(pickup);
}

float Skirmish::take_reach() {
    return std::exchange(reached_, 0.0f);
}

void Skirmish::tick(Space& space, const Trigger& trigger) {
    enter(space.sector().system);
    if (view_) view_->tick();
    if (space.launching_or_docking()) launches_ = {};
    // Without a fight and with the trigger let go there is nothing to do.
    if (!battle_ && !trigger.fire) return;
    try {
        battle();
        ensure(space);
    } catch (const std::exception& error) {
        std::printf("combat: %s\n", error.what());
        return;
    }
    Trigger pulled = trigger;
    pulled.fire = trigger.fire && space.current_order() != Order::Lane;
    pulled.missile = launches_.missile;
    pulled.torpedo = launches_.torpedo;
    pulled.mine = launches_.mine;
    pulled.counter = launches_.counter;
    pulled.target = target_;
    launches_ = {};
    battle_->set_state(player_, space.ship());
    battle_->set_trigger(player_, pulled);
    battle_->step();
    const std::vector<BattleEvent> events = battle_->take_events();
    note_clash(events);
    leave_loot(events);
    judge_kills(events);
    pull_loot();
    view_->update(*battle_, events);
    hear(events);
    events_.insert(events_.end(), events.begin(), events.end());
    if (events_.size() > kKeptEvents)
        events_.erase(events_.begin(), events_.end() - static_cast<std::ptrdiff_t>(kKeptEvents));
    const Fighter* chosen = battle_->find(target_);
    if (target_ && (!chosen || !chosen->alive)) select_enemy();
}

bool Skirmish::lost() const {
    const Fighter* own = battle_ ? battle_->find(player_) : nullptr;
    return own && !own->alive;
}

void Skirmish::repair() {
    hull_ = 1;
    if (battle_) battle_->restore(player_);
}

float Skirmish::hull() const {
    const Fighter* own = battle_ ? battle_->find(player_) : nullptr;
    return own && own->spec.hull > 0 ? std::clamp(own->hull / own->spec.hull, 0.0f, 1.0f) : hull_;
}

void Skirmish::set_hull(float share) {
    hull_ = share;
    if (battle_) battle_->set_health(player_, share);
}

Skirmish::Kits Skirmish::kits() const {
    const Fighter* own = battle_ ? battle_->find(player_) : nullptr;
    return own ? Kits{own->repairs, own->batteries} : Kits{};
}

void Skirmish::stock(const std::map<std::string, int>& hold) {
    hold_ = hold;
    shown_.reset();
    shown_read_ = false;
    if (battle_ && player_ && fitted_) battle_->stock(player_, armory().fitted(ship_, mounted_, hold_));
}

void Skirmish::press(int code, bool shift) {
    if (code == 'R') select_enemy();
    if (code == 'Q') (shift ? launches_.torpedo : launches_.missile) = true;
    if (code == 'B') grab_ = shift ? 1 : 2;
    if (code == 'E') launches_.mine = true;
    if (code == 'C') launches_.counter = true;
    if (code == 'G' && battle_) battle_->use_repair_kits(player_);
    if (code == 'F' && battle_) battle_->use_batteries(player_);
}

void Skirmish::draw(Scene& scene, const Sector& sector, const Mat4* hull, Vec3 aim) {
    const ShipSpec* own = hull ? own_spec() : nullptr;
    if (own) view().draw_guns(scene, {player_, *own, *hull, &aim});
    if (!battle_) return;
    view_->show_loot(&field_, loot_table_.get());
    view_->draw(scene, *battle_, player_, &sector);
}

}  // namespace fl
