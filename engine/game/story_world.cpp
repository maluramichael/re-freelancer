// What the running mission asks of the game (game/mission_world.h).
#include <algorithm>
#include <cstdio>
#include <stdexcept>

#include "core/load_trace.h"
#include "core/math.h"
#include "core/text.h"
#include "data/reputation.h"
#include "game/story.h"
#include "game/voyage.h"

namespace fl {
namespace {

constexpr float kOutOfTheDock = 200;  // how far a ship that comes out of something stands off
constexpr float kTau = 6.2831853f;

std::string text_arg(const MissionAct& act, size_t at) {
    return at < act.args.size() ? act.args[at].text : std::string();
}

float number_arg(const MissionAct& act, size_t at) {
    return at < act.args.size() ? number(act.args[at]) : 0.0f;
}

bool yes_arg(const MissionAct& act, size_t at) {
    return same_name(text_arg(act, at), "true") || number_arg(act, at) != 0;
}

// Act_PlayMusic = space, danger, battle, motif, seconds, once (content.dll 0x06ecd160): each may be missing or "none".
// Nothing at all, or "no_params", gives the system its music back.
MissionMusic music_of(const MissionAct& act) {
    if (text_arg(act, 0).empty() || same_name(text_arg(act, 0), "no_params")) return {};
    const auto track = [&](size_t at) {
        return same_name(text_arg(act, at), "none") ? std::string() : text_arg(act, at);
    };
    MissionMusic music;
    music.tracks = {track(0), track(1), track(2)};
    music.motif = track(3);
    if (act.args.size() > 4 && !same_name(text_arg(act, 4), "none")) music.fade = number_arg(act, 4);
    music.once = yes_arg(act, 5);
    return music;
}

// A direction of its own for every name, the same in every run.
Vec3 aside_of(const std::string& name) {
    unsigned hash = 2166136261u;
    for (const char c : name) hash = (hash ^ static_cast<unsigned char>(c)) * 16777619u;
    const float angle = static_cast<float>(hash % 1024) / 1024 * kTau;
    return {std::cos(angle), static_cast<float>(hash % 7) / 30 - 0.1f, std::sin(angle)};
}

}  // namespace

// Where a new ship stands: at its place, out of its dock or somewhere near something, then into its formation.
ShipState Story::placed(const MissionSpawn& spawn) const {
    ShipState state;
    const MissionPlace& place = spawn.place;
    const Sector& sector = voyage_.space().sector();
    const int dock = spawn.ship->arrival.empty() ? -1 : sector.find(spawn.ship->arrival);
    const MissionNear& beside =
        spawn.ship->near_to.thing.empty() && spawn.formation ? spawn.formation->near_to : spawn.ship->near_to;
    Vec3 at;
    if (place.placed) {
        state.position = place.position;
    } else if (dock >= 0) {
        const Thing& thing = sector.things[static_cast<size_t>(dock)];
        state.position = thing.object.position + aside_of(spawn.nickname) * (thing.radius + kOutOfTheDock);
    } else if (!beside.thing.empty() && position(beside.thing, at)) {
        state.position = at + aside_of(spawn.nickname) * ((beside.least + beside.most) / 2);
    }
    const MissionTurn& turn = place.turn;
    if (place.turned) state.rotation = from_quaternion(turn.w, turn.x, turn.y, turn.z);
    if (!spawn.formation || spawn.slot == 0) return state;
    const auto shape = shapes_.find(lower(spawn.formation->shape));
    const auto slot = static_cast<size_t>(spawn.slot);
    if (shape != shapes_.end() && slot < shape->second.size())
        state.position = state.position + transform_direction(state.rotation, shape->second[slot] - shape->second[0]);
    return state;
}

// ponytail: solars the mission adds have a place but no model; only the films of the prologue show them. Those that
// can be destroyed also stand in the battle, without guns.
// A solar appears in the system the player is in, whatever `system` its [MsnSolar] says: so does the original
// (content.dll 0x06f169a0), and M11 puts a platform of Li05 into New York that way.
void Story::spawn(const MissionSpawn& spawn) {
    if (spawn.solar) {
        solars_[lower(spawn.nickname)] = spawn.place.position;
        if (!spawn.solar->base.empty())
            docks_.push_back({spawn.nickname, spawn.solar->system, spawn.solar->base, spawn.place.position});
        ShipState state;
        state.position = spawn.place.position;
        const MissionTurn& turn = spawn.place.turn;
        if (spawn.place.turned) state.rotation = from_quaternion(turn.w, turn.x, turn.y, turn.z);
        fleet_.add_solar(spawn, state);
        return;
    }
    if (!spawn.npc) return;
    try {
        fleet_.add(spawn, placed(spawn));
    } catch (const std::exception& error) {
        std::printf("mission: %s: %s\n", spawn.nickname.c_str(), error.what());
        return;
    }
    if (spawn.orders) fleet_.give(spawn.nickname, *spawn.orders);
}

void Story::open_dock(const std::string& base) {
    for (const MissionSolar& solar : runner_.mission().solars) {
        if (!same_name(solar.base, base) || !same_name(solar.system, voyage_.space().sector().system)) continue;
        SystemObject object;
        object.nickname = solar.nickname;
        object.archetype = lower(solar.archetype);
        object.position = solar.place.position;
        object.dock_with = solar.base;
        voyage_.space().add_dock(object);
        return;
    }
}

void Story::remove(const std::string& name, MissionRemoval) {
    if (const Fighter* own = fleet_.fighter(name)) wrecks_[lower(name)] = own->ship.position;
    fleet_.remove(name);
    solars_.erase(lower(name));
    docks_.erase(std::remove_if(docks_.begin(), docks_.end(), [&](const Dock& d) { return same_name(d.name, name); }),
                 docks_.end());
}

// ponytail: of the orders for the player an Idle stops the ship and a Follow holds it to that ship as a formation does
// (distance and offset are the formation's); who follows the player is the fleet's, the rest is what the player does.
void Story::give_orders(const std::string& ship, const MissionOrderList& orders) {
    if (same_name(ship, "Player")) {
        if (!orders.orders.empty() && orders.orders.front().kind == MissionOrderKind::Idle) {
            formation_.clear();
            voyage_.space().hold();
        }
        for (const MissionOrder& order : orders.orders)
            if (order.kind == MissionOrderKind::Follow && fleet_.fighter(order.target)) {
                voyage_.space().hold();
                formation_ = order.target;
                formation_way_.forget();
                leader_rode_ = false;
            }
    }
    fleet_.give(ship, orders);
}

void Story::place(const std::string& ship, const MissionPlace& place) {
    const Fighter* other = fleet_.fighter(ship);
    const bool player = same_name(ship, "Player");
    if (!player && !other) return;
    ShipState state = player ? voyage_.space().ship() : other->ship;
    state.position = place.position;
    if (place.turned) state.rotation = from_quaternion(place.turn.w, place.turn.x, place.turn.y, place.turn.z);
    state.velocity = {};
    state.spin = {};
    if (!player) {
        fleet_.set_state(ship, state);
        return;
    }
    formation_.clear();
    state.cruise = -1;
    state.throttle = 0;
    voyage_.space().put(state);
}

void Story::set_attitude(const std::string& of, const std::string& toward, float attitude) {
    fleet_.set_attitude(of, toward, attitude);
}

bool Story::player_in(const std::string& system) const {
    return same_name(voyage_.space().sector().system, system);
}

bool Story::position(const std::string& name, Vec3& out) const {
    if (same_name(name, "Player")) {
        out = voyage_.space().ship().position;
        return voyage_.docked().empty();
    }
    if (const Fighter* own = fleet_.fighter(name)) {
        out = own->ship.position;
        return own->alive;
    }
    const auto solar = solars_.find(lower(name));
    if (solar != solars_.end()) {
        out = solar->second;
        return true;
    }
    const auto lying = loot_.find(lower(name));
    if (lying != loot_.end()) {
        out = lying->second;
        return true;
    }
    const Sector& sector = voyage_.space().sector();
    const int thing = sector.find(name);
    if (thing < 0) return false;
    out = sector.things[static_cast<size_t>(thing)].object.position;
    return true;
}

float Story::health(const std::string& name) const {
    const Fighter* own = fleet_.fighter(name);
    return own && own->spec.hull > 0 ? own->hull / own->spec.hull : 1.0f;
}

void Story::say(const MissionComm& comm) {
    CommLine line{comm.speaker, comm.line, static_cast<std::uint32_t>(std::max(0, comm.name_ids))};
    const Mission& mission = runner_.mission();
    if (same_name(comm.speaker, "Player")) {
        line.voice = "trent_voice";  // assumption: the hero of the original
    } else if (!comm.ether) {
        if (const MissionShip* ship = find_named(mission.ships, comm.speaker)) {
            const MissionNpc* npc = find_named(mission.npcs, ship->npc);
            line.voice = npc ? npc->voice : "";
            line.speaker = npc ? static_cast<std::uint32_t>(npc->name_ids) : 0;
        } else if (const MissionSolar* solar = find_named(mission.solars, comm.speaker)) {
            line.voice = solar->voice;
            line.speaker = static_cast<std::uint32_t>(solar->name_ids);
        }
    }
    comm_.say(line);
}

void Story::show_objective(const MissionObjective& objective, MissionObjectiveShown shown) {
    if (shown ==
        MissionObjectiveShown::History) {  // into the log, which is not shown: nothing is current then (assumed)
        objective_.clear();
        objective_text_.clear();
        return;
    }
    objective_ = objective.nickname;
    objective_text_ = texts_.name(objective.ids);
    if (objective_text_.empty()) objective_text_ = texts_.card(objective.ids);
}

void Story::permit(const MissionPermit& permit) {
    Permits& permits = voyage_.space().permits();
    if (permit.what == MissionPermit::What::Dock) {
        permits.dock = permit.allowed;
        permits.dock_except = permit.except;
    } else {
        permits.lane = permit.allowed;
        permits.lane_except = permit.except;
    }
}

// Invulnerable: on, player passes, share of the hull it can lose.
void Story::protect(const MissionAct& act) {
    const bool given = act.args.size() > 2 && (act.args[2].type != IniValue::Type::String || !act.args[2].text.empty());
    // Assumption: the hull does not fall below the rest (0.9: a tenth is left). Librelancer keeps a floor too.
    // Nothing given (or an empty field): no damage to the hull at all.
    const float floor = given ? 1 - number_arg(act, 2) : 1.0f;
    // Assumption for the second argument: set for ships the player has to damage (M02: Ashcroft down to 35%).
    fleet_.protect(act.target, yes_arg(act, 0) ? floor : 0.0f, yes_arg(act, 1));
}

// Orient: w, x, y, z.
bool Story::orient(const MissionAct& act) {
    const Fighter* own = fleet_.fighter(act.target);
    if (!own) return false;
    ShipState state = own->ship;
    state.rotation = from_quaternion(number_arg(act, 0), number_arg(act, 1), number_arg(act, 2), number_arg(act, 3));
    fleet_.set_state(act.target, state);
    return true;
}

// Fuse: burns, and takes the ship along if it is one of death.
bool Story::light_fuse(const MissionAct& act) {
    const auto fuse = fuses_.find(lower(text_arg(act, 0)));
    if (fuse == fuses_.end()) return false;
    voyage_.skirmish().burn(fleet_.id(act.target), fuse->second);
    if (fuse->second.death) fleet_.kill(act.target, fuse->second.lifetime);
    return true;
}

bool Story::ship_act(const MissionAct& act) {
    const bool there = fleet_.id(act.target) != 0;
    switch (act.kind) {
        case MissionActKind::Invulnerable:
            protect(act);
            return true;
        case MissionActKind::AdjHealth:
            fleet_.heal(act.target, number_arg(act, 0));
            return there;
        case MissionActKind::Cloak:
            fleet_.cloak(act.target, yes_arg(act, 0));
            return true;
        case MissionActKind::Lifetime:
            fleet_.expire(act.target, number_arg(act, 0));
            return there;
        case MissionActKind::Mark:
            fleet_.mark(act.target, number_arg(act, 0) != 0);
            return true;
        case MissionActKind::Jumper:        // ponytail: the ships of a mission never use a gate on their own
        case MissionActKind::FriendlyFire:  // ponytail: shots of ours do not pick their targets by friend or foe
            return true;
        case MissionActKind::Priority:
            fleet_.prioritize(act.target, same_name(text_arg(act, 0), "ALWAYS_EXECUTE"));
            return there;
        case MissionActKind::Orient:
            return orient(act);
        case MissionActKind::Fuse:
            return there && light_fuse(act);
        default:
            return false;
    }
}

bool Story::maneuver_act(const MissionAct& act) {
    Permits& permits = voyage_.space().permits();
    switch (act.kind) {
        case MissionActKind::LockDock: {  // who, what, lock
            const std::string dock = lower(text_arg(act, 1));
            if (same_name(text_arg(act, 2), "lock"))
                permits.locked.insert(dock);
            else
                permits.locked.erase(dock);
            return true;
        }
        case MissionActKind::EnableManeuver:
            if (same_name(text_arg(act, 0), "Dock"))
                permits.dock_maneuver = yes_arg(act, 1);
            else
                permits.formation_maneuver = yes_arg(act, 1);
            return true;
        case MissionActKind::LockManeuvers:
            permits.maneuvers_locked = yes_arg(act, 0);
            return true;
        case MissionActKind::DisableTradelane:
            voyage_.space().break_ring(text_arg(act, 0));
            return true;
        case MissionActKind::DockRequest: {  // ponytail: the ship docks at the thing by itself, as if ordered with F3
            Space& space = voyage_.space();
            if (space.docking()) space.hold();  // the mission may change what the player cannot
            space.select(space.sector().find(text_arg(act, 0)));
            space.order(Order::Dock);
            return space.current_order() == Order::Dock;
        }
        default:
            return false;
    }
}

// ponytail: loot is a spot in space the player picks up by flying into it; what it is does not matter yet (no cargo
// hold).
bool Story::loot_act(const MissionAct& act) {
    const std::string name = lower(text_arg(act, 0));
    if (act.kind == MissionActKind::RemoveCargo) return cargo_.erase(name) > 0;
    const MissionLoot* loot = find_named(runner_.mission().loot, name);
    if (!loot) return false;
    Vec3 at;
    const auto wreck = wrecks_.find(lower(loot->near_to));
    if (loot->placed)
        at = loot->position;
    else if (wreck != wrecks_.end())
        at = wreck->second;
    else if (!position(loot->near_to, at))
        return false;
    loot_[name] = at + loot->offset;
    return true;
}

// ponytail: the way to a thing is shown as an objective of its own; the drawing of the marker comes with the HUD.
bool Story::path_act(const MissionAct& act) {
    switch (act.kind) {
        case MissionActKind::ObjectivePath:  // text, text, the thing, its system
            path_ = MissionObjective{
                "path", "rep_inst",      text_arg(act, 3), to_int(number_arg(act, 0)), to_int(number_arg(act, 1)),
                {},     text_arg(act, 2)};
            show_objective(path_, MissionObjectiveShown::Current);
            return true;
        case MissionActKind::SpawnLoot:
        case MissionActKind::RemoveCargo:
            return loot_act(act);
        case MissionActKind::OfferHack:  // the offers of this game are open as long as the scene is there
            return true;
        case MissionActKind::Reputation:
            return set_standing(act);
        default:
            return false;
    }
}

// "who, faction, standing": holds from this moment on, not from the end of the mission (content.dll 0x06ec97e0).
// Assumed to matter for the player alone: M04 and M10 also set it for Juni and von Claussen.
bool Story::set_standing(const MissionAct& act) {
    float standing = 0;
    if (act.args.size() < 3 || !standing_of(act.args[2], standing)) return false;
    if (same_name(text_arg(act, 0), "Player"))
        voyage_.skirmish().reputation().standing[lower(text_arg(act, 1))] = standing;
    return true;
}

bool Story::player_act(const MissionAct& act) {
    switch (act.kind) {
        case MissionActKind::AddScene:
            add_scene(text_arg(act, 0));
            return true;
        case MissionActKind::RemoveScene:
            remove_scene(text_arg(act, 0));
            return true;
        case MissionActKind::AddAmbient:  // script, room, base
            add_ambient(text_arg(act, 0), text_arg(act, 1), text_arg(act, 2));
            return true;
        case MissionActKind::RemoveAmbient:
            remove_ambient(text_arg(act, 0));
            return true;
        case MissionActKind::Popup:
            open_popup(to_int(number_arg(act, 0)), to_int(number_arg(act, 1)));
            return true;
        case MissionActKind::Save:
            saved_ = text_arg(act, 0);
            keep_due_ = true;
            voyage_.save();
            return true;
        case MissionActKind::Money:
            voyage_.pay(to_int(number_arg(act, 0)));
            return true;
        case MissionActKind::SetShip:  // the ship the flight has, or none for the films
            return same_name(text_arg(act, 0), "none") || same_name(text_arg(act, 0), "ge_fighter");
        case MissionActKind::ForceLand:
            land_ = text_arg(act, 0);
            return true;
        case MissionActKind::PlayerIdle:
            formation_.clear();
            voyage_.space().hold();
            return true;
        default:
            return path_act(act);
    }
}

bool Story::camera(StageCamera& out) const {
    if (still_) {
        out = *still_;
        return true;
    }
    if (!shot_ || !shot_->camera()) return false;
    out = shot_->lens();
    return true;
}

// Who a camera script hangs on: the player, a ship or a solar of the mission, or a thing of the system.
bool Story::anchor_of(const std::string& name, Mat4& out) const {
    const ShipState* ship = nullptr;
    if (same_name(name, "Player"))
        ship = &voyage_.space().ship();
    else if (const Fighter* own = fleet_.fighter(name))
        ship = &own->ship;
    if (ship) {
        out = translation(ship->position) * ship->rotation;
        return true;
    }
    Vec3 at;
    if (!position(name, at)) return false;
    out = translation(at);
    if (const MissionSolar* solar = find_named(runner_.mission().solars, lower(name))) {
        const MissionTurn& turn = solar->place.turn;
        if (solar->place.turned) out = out * from_quaternion(turn.w, turn.x, turn.y, turn.z);
    }
    return true;
}

// Act_CallThorn (content.dll 0x06ec52e0): the script, then whom it hangs on (the player if nothing is said) or a place
// of three numbers. Act_StaticCam (0x06ece9b0): a place and a turn (w, x, y, z).
bool Story::camera_act(const MissionAct& act) {
    if (act.kind == MissionActKind::Scene) {
        play_camera(act);
        return true;
    }
    end_camera();
    if (act.kind == MissionActKind::StaticCamera && act.args.size() >= 7) {
        still_ = std::make_unique<StageCamera>();
        // A plain camera of the engine, 35 degrees to each side (freelancer.exe 0x0051b2f0, class StaticCamera);
        // bars as for a script (0x0051e920). No mission passes the two further numbers of the act.
        still_->half_width_degrees = 35;
        still_->world = translation({number_arg(act, 0), number_arg(act, 1), number_arg(act, 2)}) *
                        from_quaternion(number_arg(act, 3), number_arg(act, 4), number_arg(act, 5), number_arg(act, 6));
    }
    return true;
}

void Story::play_camera(const MissionAct& act) {
    static const MotionSet none;  // no script of a mission moves a person in space
    const std::string file = text_arg(act, 0);
    Mat4 at;
    std::string on;
    if (act.args.size() >= 4) {
        at = translation({number_arg(act, 1), number_arg(act, 2), number_arg(act, 3)});
    } else {
        on = text_arg(act, 1);
        if (on.empty()) on = "Player";
        if (!anchor_of(on, at)) return;  // nothing there to hang it on: the original plays nothing
    }
    try {
        const std::string path = resolve(install_.data_dir, file);
        if (path.empty()) return;
        const LoadTimer loading("camera", file);
        SceneScript script = read_scene_script(parse_script(read_file(path)));
        // Before the first events: some act at once and never again.
        for (SceneEntity& entity : script.entities)
            if (entity.anchor) entity.camera.world = at;
        end_camera();
        shot_on_ = on;
        // ponytail: only its cameras are used; the models in these scripts are not drawn (the mission has its own
        // ships)
        shot_ = std::make_unique<SceneRun>(std::move(script), none);
    } catch (const std::exception& error) {
        std::printf("camera %s: %s\n", file.c_str(), error.what());
    }
}

void Story::step_camera() {
    if (!shot_ && !still_) return;
    if (!voyage_.docked().empty()) return end_camera();
    if (shot_) {
        shot_->step();
        Mat4 at;
        if (!shot_on_.empty() && anchor_of(shot_on_, at)) shot_->anchor(at);
        if (shot_->over()) return end_camera();
    }
    // The original makes the player invincible as long as it looks elsewhere (content.dll 0x06ec54b0, 0x06eb8d10).
    voyage_.skirmish().battle().spare(voyage_.skirmish().player(), true);
}

void Story::end_camera() {
    if (!shot_ && !still_) return;
    shot_.reset();
    still_.reset();
    voyage_.skirmish().battle().spare(voyage_.skirmish().player(), false);
}

bool Story::skip_camera() {
    if (!shot_ && !still_) return false;
    end_camera();
    return true;
}

bool Story::act(const MissionAct& act) {
    switch (act.kind) {
        case MissionActKind::Invulnerable:
        case MissionActKind::AdjHealth:
        case MissionActKind::Cloak:
        case MissionActKind::Fuse:
        case MissionActKind::Lifetime:
        case MissionActKind::Mark:
        case MissionActKind::Orient:
        case MissionActKind::Jumper:
        case MissionActKind::FriendlyFire:
        case MissionActKind::Priority:
            return ship_act(act);
        case MissionActKind::LockDock:
        case MissionActKind::EnableManeuver:
        case MissionActKind::LockManeuvers:
        case MissionActKind::DisableTradelane:
        case MissionActKind::DockRequest:
            return maneuver_act(act);
        case MissionActKind::Scene:
        case MissionActKind::RevertCamera:
        case MissionActKind::StaticCamera:
            return camera_act(act);
        case MissionActKind::EncounterOff:  // there are no random encounters to switch off
        case MissionActKind::LaneRaids:
        case MissionActKind::Debug:
            return true;
        case MissionActKind::Music:
            music_ = music_of(act);
            return true;
        case MissionActKind::EnemyClamp:  // the first of the two numbers is not used, see Battle::choose_again
            fleet_.clamp_attackers(to_int(number_arg(act, 1)));
            return true;
        default:
            return player_act(act);
    }
}

}  // namespace fl
