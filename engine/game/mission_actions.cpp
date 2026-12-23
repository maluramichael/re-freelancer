// What the actions of a mission do: keep the runner's own books, or ask the world.
#include <algorithm>
#include <cmath>

#include "core/text.h"
#include "game/mission.h"

namespace fl {
namespace {

std::string word(const MissionCall& call, size_t at) {
    return at < call.args.size() ? call.args[at].text : std::string();
}

float amount(const MissionCall& call, size_t at) {
    return at < call.args.size() ? number(call.args[at]) : 0.0f;
}

bool yes(const MissionCall& call, size_t at) {
    return same_name(word(call, at), "true") || amount(call, at) != 0;
}

// A point from args[first] on, and a quaternion after it if there are seven.
void place_from(const MissionCall& call, size_t first, MissionPlace& place) {
    if (call.args.size() < first + 3) return;
    place.position = {amount(call, first), amount(call, first + 1), amount(call, first + 2)};
    place.placed = true;
    if (call.args.size() < first + 7) return;
    place.turn = {amount(call, first + 3), amount(call, first + 4), amount(call, first + 5), amount(call, first + 6)};
    place.turned = true;
}

struct ActKind {
    const char* name;
    MissionActKind kind;
    bool per_ship;  // the first word names the ship, label or formation
};

constexpr ActKind kActs[] = {
    {"Invulnerable", MissionActKind::Invulnerable, true},
    {"AdjHealth", MissionActKind::AdjHealth, true},
    {"Cloak", MissionActKind::Cloak, true},
    {"LightFuse", MissionActKind::Fuse, true},
    {"SetLifetime", MissionActKind::Lifetime, true},
    {"MarkObj", MissionActKind::Mark, true},
    {"SetOrient", MissionActKind::Orient, true},
    {"Jumper", MissionActKind::Jumper, true},
    {"DisableFriendlyFire", MissionActKind::FriendlyFire, true},
    {"SetPriority", MissionActKind::Priority, true},
    {"NNPath", MissionActKind::ObjectivePath, false},
    {"SetVibeOfferBaseHack", MissionActKind::OfferHack, false},
    {"RemoveCargo", MissionActKind::RemoveCargo, false},
    {"SetRep", MissionActKind::Reputation, false},
    {"LockDock", MissionActKind::LockDock, false},
    {"EnableManeuver", MissionActKind::EnableManeuver, false},
    {"LockManeuvers", MissionActKind::LockManeuvers, false},
    {"DisableTradelane", MissionActKind::DisableTradelane, false},
    {"PlayMusic", MissionActKind::Music, false},
    {"PlaySoundEffect", MissionActKind::Sound, false},
    {"CallThorn", MissionActKind::Scene, false},
    {"RevertCam", MissionActKind::RevertCamera, false},
    {"StaticCam", MissionActKind::StaticCamera, false},
    {"AddRTC", MissionActKind::AddScene, false},
    {"RemoveRTC", MissionActKind::RemoveScene, false},
    {"AddAmbient", MissionActKind::AddAmbient, false},
    {"RemoveAmbient", MissionActKind::RemoveAmbient, false},
    {"PopUpDialog", MissionActKind::Popup, false},
    {"NagDistLeaving", MissionActKind::NagLeaving, false},
    {"NagDistTowards", MissionActKind::NagTowards, false},
    {"NagOff", MissionActKind::NagOff, false},
    {"NagGreet", MissionActKind::NagGreet, false},
    {"NagClamp", MissionActKind::NagClamp, false},
    {"NNIds", MissionActKind::LogEntry, false},
    {"SetNNState", MissionActKind::ObjectiveState, false},
    {"SetNNHidden", MissionActKind::ObjectiveHidden, false},
    {"GiveNNObjs", MissionActKind::GiveObjectives, false},
    {"Save", MissionActKind::Save, false},
    {"AdjAcct", MissionActKind::Money, false},
    {"SetShipAndLoadout", MissionActKind::SetShip, false},
    {"SetOffer", MissionActKind::OfferText, false},
    {"SetTitle", MissionActKind::TitleText, false},
    {"SpawnLoot", MissionActKind::SpawnLoot, false},
    {"ForceLand", MissionActKind::ForceLand, false},
    {"RandomPop", MissionActKind::RandomPop, false},
    {"RandomPopSphere", MissionActKind::RandomPopSphere, false},
    {"RpopAttClamp", MissionActKind::RandomPopAttacks, false},
    {"HostileClamp", MissionActKind::HostileClamp, false},
    {"GCSClamp", MissionActKind::GcsClamp, false},
    {"PlayerEnemyClamp", MissionActKind::EnemyClamp, false},
    {"EnableEnc", MissionActKind::Encounter, false},
    {"DisableEnc", MissionActKind::EncounterOff, false},
    {"RpopTLAttacksEnabled", MissionActKind::LaneRaids, false},
    {"DockRequest", MissionActKind::DockRequest, false},
    {"PobjIdle", MissionActKind::PlayerIdle, false},
    {"DebugMsg", MissionActKind::Debug, false},
};

const ActKind* act_kind(const std::string& name) {
    for (const ActKind& kind : kActs)
        if (same_name(name, kind.name)) return &kind;
    return nullptr;
}

// The words for how one sees another; the values behind them are assumed.
bool attitude_of(const IniValue& value, float& out) {
    struct Level {
        const char* name;
        float value;
    };
    static const Level levels[] = {{"REP_FRIEND_MAXIMUM", 1.0f},   {"REP_FRIEND_THRESHOLD", 0.6f},
                                   {"REP_NEUTRAL_FRIENDLY", 0.3f}, {"REP_NEUTRAL", 0.0f},
                                   {"REP_NEUTRAL_HOSTILE", -0.3f}, {"REP_HOSTILE_THRESHOLD", -0.6f},
                                   {"REP_HOSTILE_MAXIMUM", -1.0f}};
    for (const Level& level : levels)
        if (same_name(value.text, level.name)) {
            out = level.value;
            return true;
        }
    out = number(value);
    return value.type != IniValue::Type::String || value.text.find_first_not_of("-.0123456789") == std::string::npos;
}

}  // namespace

MissionRunner::Handler MissionRunner::handler_of(const std::string& name) {
    struct Verb {
        const char* name;
        Handler handler;
    };
    static const Verb verbs[] = {
        {"ActTrig", &MissionRunner::activate},
        {"DeactTrig", &MissionRunner::deactivate},
        {"ChangeState", &MissionRunner::finish},
        {"StartDialog", &MissionRunner::start_dialog},
        {"SpawnShip", &MissionRunner::spawn_ship},
        {"SpawnFormation", &MissionRunner::spawn_formation},
        {"SpawnSolar", &MissionRunner::spawn_solar},
        {"Destroy", &MissionRunner::destroy},
        {"GiveObjList", &MissionRunner::give_orders},
        {"RelocateShip", &MissionRunner::relocate},
        {"MovePlayer", &MissionRunner::move_player},
        {"SetInitialPlayerPos", &MissionRunner::initial_player_place},
        {"GiveMB", &MissionRunner::give_behavior},
        {"SetVibe", &MissionRunner::set_attitudes},
        {"SetVibeLbl", &MissionRunner::set_attitudes},
        {"SetVibeLblToShip", &MissionRunner::set_attitudes},
        {"SetVibeShipToLbl", &MissionRunner::set_attitudes},
        {"SendComm", &MissionRunner::send_comm},
        {"EtherComm", &MissionRunner::ether_comm},
        {"SetNNObj", &MissionRunner::show_objective},
        {"PlayerCanDock", &MissionRunner::permit_docking},
        {"PlayerCanTradelane", &MissionRunner::permit_lanes},
    };
    for (const Verb& verb : verbs)
        if (same_name(name, verb.name)) return verb.handler;
    return nullptr;
}

bool MissionRunner::knows_action(const std::string& name) {
    return handler_of(name) != nullptr || act_kind(name) != nullptr;
}

void MissionRunner::run(const MissionCall& action) {
    if (const Handler handler = handler_of(action.name)) {
        (this->*handler)(action);
        return;
    }
    const ActKind* kind = act_kind(action.name);
    if (!kind) {
        unknown_.insert("Act_" + action.name);
    } else if (!kind->per_ship) {
        send_act({kind->kind, "", action.args}, action.name);
    } else {
        const std::vector<IniValue> rest(action.args.begin() + (action.args.empty() ? 0 : 1), action.args.end());
        for (const std::string& ship : members(word(action, 0))) send_act({kind->kind, ship, rest}, action.name);
    }
}

void MissionRunner::send_act(const MissionAct& act, const std::string& name) {
    if (!world_.act(act)) not_done_.insert("Act_" + name);
}

void MissionRunner::activate(const MissionCall& action) {
    const int at = trigger_index(word(action, 0));
    if (at < 0)
        dangling_.insert(word(action, 0));
    else if (triggers_[static_cast<size_t>(at)].state != State::Waiting)
        arm(static_cast<size_t>(at));
}

void MissionRunner::deactivate(const MissionCall& action) {
    const int at = trigger_index(word(action, 0));
    if (at < 0)
        dangling_.insert(word(action, 0));
    else if (triggers_[static_cast<size_t>(at)].state == State::Waiting)
        triggers_[static_cast<size_t>(at)].state = State::Idle;
}

// "SUCCEED" or "FAIL, text".
void MissionRunner::finish(const MissionCall& action) {
    outcome_ = same_name(word(action, 0), "SUCCEED") ? MissionOutcome::Succeeded : MissionOutcome::Failed;
    outcome_ids_ = static_cast<int>(amount(action, 1));
}

void MissionRunner::start_dialog(const MissionCall& action) {
    const MissionDialog* dialog = find_named(mission_.dialogs, word(action, 0));
    if (!dialog) {
        unknown_.insert("dialog " + word(action, 0));
        return;
    }
    if (dialog->lines.empty()) return;
    talks_.push_back({dialog, 0, time_ + dialog->lines.front().pause, false});
    talk();
}

// Says the line that is due in each dialog that runs.
void MissionRunner::talk() {
    for (Talk& talk : talks_) {
        if (talk.speaking || talk.ready > time_) continue;
        talk.speaking = true;
        const MissionLine& line = talk.dialog->lines[talk.line];
        MissionComm comm;
        comm.line = line.line;
        comm.speaker = line.speaker;
        comm.listener = line.listener;
        world_.say(comm);
    }
}

// The next line of the first dialog that waited for this one.
void MissionRunner::line_done(const std::string& line) {
    for (size_t i = 0; i < talks_.size(); ++i) {
        Talk& talk = talks_[i];
        if (!talk.speaking || !same_name(talk.dialog->lines[talk.line].line, line)) continue;
        if (++talk.line == talk.dialog->lines.size()) {
            talks_.erase(talks_.begin() + static_cast<std::ptrdiff_t>(i));
        } else {
            talk.speaking = false;
            talk.ready = time_ + talk.dialog->lines[talk.line].pause;
        }
        return;
    }
}

void MissionRunner::spawn(const MissionSpawn& spawn) {
    ships_[lower(spawn.nickname)].alive = true;
    world_.spawn(spawn);
}

const MissionOrderList* MissionRunner::order_list(const std::string& name) {
    if (name.empty() || same_name(name, "no_ol")) return nullptr;
    const MissionOrderList* list = find_named(mission_.order_lists, name);
    if (!list) dangling_.insert(name);  // the files of M05 and M07 name a list they do not define: nothing to give
    return list;
}

bool MissionRunner::ship_spawn(const std::string& name, MissionSpawn& spawn) {
    spawn.ship = find_named(mission_.ships, name);
    if (!spawn.ship) {
        dangling_.insert("ship " + name);  // a formation of M11 lists a ship its file does not have
        return false;
    }
    spawn.nickname = spawn.ship->nickname;
    spawn.npc = find_named(mission_.npcs, spawn.ship->npc);
    if (!spawn.npc) unknown_.insert("NPC " + spawn.ship->npc);
    spawn.place = spawn.ship->place;
    return true;
}

// "ship[, order list[, x, y, z[, quaternion]]]"
void MissionRunner::spawn_ship(const MissionCall& action) {
    MissionSpawn request;
    if (!ship_spawn(word(action, 0), request)) return;
    request.orders = order_list(action.args.size() > 1 ? word(action, 1) : request.ship->orders);
    place_from(action, 2, request.place);
    spawn(request);
}

// "formation[, x, y, z[, quaternion]]"
void MissionRunner::spawn_formation(const MissionCall& action) {
    const MissionFormation* formation = find_named(mission_.formations, word(action, 0));
    if (!formation) {
        // M04 names single ships here: the battleship and the cruisers of the chase.
        if (find_named(mission_.ships, word(action, 0))) return spawn_ship(action);
        unknown_.insert("formation " + word(action, 0));
        return;
    }
    MissionPlace place = formation->place;
    place_from(action, 1, place);
    for (size_t slot = 0; slot < formation->ships.size(); ++slot) {
        MissionSpawn request;
        if (!ship_spawn(formation->ships[slot], request)) continue;
        request.place = place;
        request.formation = formation;
        request.slot = static_cast<int>(slot);
        request.orders = order_list(request.ship->orders);
        spawn(request);
    }
}

void MissionRunner::spawn_solar(const MissionCall& action) {
    MissionSpawn request;
    request.solar = find_named(mission_.solars, word(action, 0));
    if (!request.solar) {
        unknown_.insert("solar " + word(action, 0));
        return;
    }
    request.nickname = request.solar->nickname;
    request.place = request.solar->place;
    spawn(request);
}

// "name[, SILENT]": without SILENT it counts as an explosion.
void MissionRunner::destroy(const MissionCall& action) {
    const bool silent = same_name(word(action, 1), "SILENT");
    for (const std::string& name : members(word(action, 0))) {
        const auto ship = ships_.find(lower(name));
        if (ship == ships_.end() || !ship->second.alive) continue;
        ship->second.alive = false;
        world_.remove(name, silent ? MissionRemoval::Silent : MissionRemoval::Explode);
        post({MissionEvent::Type::Destroyed, name, "", silent ? kSilentLoss : ""});
    }
}

void MissionRunner::give_orders(const MissionCall& action) {
    const MissionOrderList* list = order_list(word(action, 1));
    if (!list) return;
    for (const std::string& ship : members(word(action, 0))) world_.give_orders(ship, *list);
}

// "ship, x, y, z[, quaternion]"
void MissionRunner::relocate(const MissionCall& action) {
    MissionPlace place;
    place_from(action, 1, place);
    for (const std::string& ship : members(word(action, 0))) world_.place(ship, place);
}

// "x, y, z, radius"
void MissionRunner::move_player(const MissionCall& action) {
    MissionPlace place;
    place_from(action, 0, place);
    place.radius = amount(action, 3);
    world_.place("Player", place);
}

// "x, y, z, quaternion"
void MissionRunner::initial_player_place(const MissionCall& action) {
    MissionPlace place;
    place_from(action, 0, place);
    world_.place("Player", place);
}

// "ship, behavior": a behavior the file does not define has nothing to run (M06 names one that no file has, assumed to
// be left over); one it defines goes to the world, which may not do it yet.
void MissionRunner::give_behavior(const MissionCall& action) {
    const bool defined = std::any_of(mission_.behaviors.begin(), mission_.behaviors.end(),
                                     [&](const std::string& name) { return same_name(name, word(action, 1)); });
    if (!defined) {
        dangling_.insert(word(action, 1));
        return;
    }
    for (const std::string& ship : members(word(action, 0)))
        send_act({MissionActKind::MetaBehavior, ship, {action.args.begin() + 1, action.args.end()}}, action.name);
}

// All four forms are "who, towards whom, how": ships, labels and formations alike.
// "ship, toward, level[, op]": how the ship sees the other, by what the mission set; the game changes nothing itself.
// M06 gives "eq" (equal); M04 gives no op: a negative level is met at that value or worse, a positive one at it or
// better (assumed), and only after the mission set something.
bool MissionRunner::vibe_met(const MissionCall& condition) {
    float level = 0;
    const bool equal = same_name(word(condition, 3), "eq");
    if (!attitude_of(condition.args.size() > 2 ? condition.args[2] : IniValue(), level) ||
        (!equal && !word(condition, 3).empty())) {
        unknown_.insert("WatchVibe " + word(condition, 2) + " " + word(condition, 3));
        return false;
    }
    for (const std::string& of : members(word(condition, 0)))
        for (const std::string& toward : members(word(condition, 1))) {
            const auto row = vibes_.find({lower(of), lower(toward)});
            const float now = row == vibes_.end() ? 0.0f : row->second;
            if (equal ? std::fabs(now - level) < 0.01f
                      : (row != vibes_.end() && (level < 0 ? now <= level : now >= level)))
                return true;
        }
    return false;
}

void MissionRunner::set_attitudes(const MissionCall& action) {
    float attitude = 0;
    if (action.args.size() < 3 || !attitude_of(action.args[2], attitude)) {
        unknown_.insert("attitude " + word(action, 2));
        return;
    }
    for (const std::string& of : members(word(action, 0)))
        for (const std::string& toward : members(word(action, 1)))
            if (!same_name(of, toward)) {
                vibes_[{lower(of), lower(toward)}] = attitude;
                world_.set_attitude(of, toward, attitude);
            }
}

// "speaker, listener, line"
void MissionRunner::send_comm(const MissionCall& action) {
    MissionComm comm;
    comm.speaker = word(action, 0);
    comm.listener = word(action, 1);
    comm.line = word(action, 2);
    world_.say(comm);
}

// "voice, name, listener, line, -1, head, body[, accessory]"
void MissionRunner::ether_comm(const MissionCall& action) {
    MissionComm comm;
    comm.ether = true;
    comm.speaker = word(action, 0);
    comm.name_ids = static_cast<int>(amount(action, 1));
    comm.listener = word(action, 2);
    comm.line = word(action, 3);
    comm.costume.reserve(action.args.size());
    for (size_t i = 5; i < action.args.size(); ++i) comm.costume.push_back(word(action, i));
    world_.say(comm);
}

// "objective[, OBJECTIVE_HISTORY]"
void MissionRunner::show_objective(const MissionCall& action) {
    const MissionObjective* objective = find_named(mission_.objectives, word(action, 0));
    if (!objective && word(action, 0).empty()) return;  // M12 writes the number 0: no objective (assumed)
    if (!objective) {
        dangling_.insert(word(action, 0));  // M06 shows one its file does not define: nothing to show
        return;
    }
    const bool history = same_name(word(action, 1), "OBJECTIVE_HISTORY");
    // A log entry after an objective of the same trigger is its text for the log (M12, the shield): the objective
    // stays (assumed). On its own it clears what is current.
    if (history && showed_objective_) return;
    showed_objective_ = showed_objective_ || !history;
    world_.show_objective(*objective, history ? MissionObjectiveShown::History : MissionObjectiveShown::Current);
}

void MissionRunner::permit(MissionPermit::What what, const MissionCall& action) {
    MissionPermit permit;
    permit.what = what;
    permit.allowed = yes(action, 0);
    permit.except.reserve(action.args.size());
    for (size_t i = 1; i < action.args.size(); ++i) permit.except.push_back(word(action, i));
    world_.permit(permit);
}

void MissionRunner::permit_docking(const MissionCall& action) {
    permit(MissionPermit::What::Dock, action);
}

void MissionRunner::permit_lanes(const MissionCall& action) {
    permit(MissionPermit::What::TradeLane, action);
}

}  // namespace fl
