// The sounds of the flight, from the files of the player's game. No sound card: the mixer is mixed here and its samples
// are compared with the clip that has to be heard.
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

#include "audio/mixer.h"
#include "data/install.h"
#include "data/sounds.h"
#include "data/texts.h"
#include "game/flight_sound.h"
#include "game/voyage.h"
#include "re/test.h"

using re::test::check;

namespace {

constexpr size_t kBlock = 4410;  // a tenth of a second
constexpr bool kOnce = false, kGerman = false;

std::vector<std::int16_t> mixed(fl::Mixer& mixer, size_t frames) {
    std::vector<std::int16_t> out(frames * 2);
    mixer.mix(out.data(), frames);
    return out;
}

// Plays everything that does not loop to its end.
void drain(fl::Mixer& mixer) {
    for (int i = 0; i < 1200; ++i) mixed(mixer, kBlock);
}

int loudness(const std::vector<std::int16_t>& samples) {
    int peak = 0;
    for (const std::int16_t sample : samples) peak = std::max(peak, std::abs(static_cast<int>(sample)));
    return peak;
}

long long energy(const std::vector<std::int16_t>& samples) {
    long long sum = 0;
    for (const std::int16_t sample : samples) sum += static_cast<long long>(sample) * sample;
    return sum;
}

// The samples the mixer gives if exactly this sound starts now, at full volume of the setting.
std::vector<std::int16_t> alone(fl::SoundBank& bank, const std::string& nickname) {
    fl::Mixer mixer;
    mixer.play(bank.clip(nickname), bank.gain(nickname), kOnce);
    return mixed(mixer, kBlock);
}

struct Rig {
    fl::Install install;
    fl::SoundBank bank;
    fl::Mixer mixer;
    fl::FlightSound sound;
    fl::FlightState state;

    explicit Rig(const std::string& game) : install(fl::open_install(game)), bank(install), sound(install, mixer) {
        state.system = "li01";
        state.drifting = true;  // no engine loops in the way
        sound.update(state, 1.0f);
        drain(mixer);
    }

    // true if the change of state is heard as exactly this sound.
    bool heard(const std::string& nickname) {
        sound.update(state, 1.0f);
        const std::vector<std::int16_t> got = mixed(mixer, kBlock), want = alone(bank, nickname);
        drain(mixer);
        if (got != want || !loudness(want)) std::printf("     not heard as %s\n", nickname.c_str());
        return got == want && loudness(want) > 0;
    }
};

}  // namespace

RE_TEST_DATA(data_engine_and_weapons_name_sounds_that_decode) {
    const fl::Install install = fl::open_install(game_dir);
    fl::SoundBank bank(install);
    const fl::EngineSounds engine = fl::load_engine_sounds(install, "msn_playerloadout");
    for (const std::string& nickname : {engine.start, engine.loop, engine.rumble, engine.kill, engine.cruise_start,
                                        engine.cruise_loop, engine.cruise_stop})
        check(bank.clip(nickname) != nullptr, "engine sound " + nickname);
    check(engine.rumble_idle < engine.rumble_full, "the rumble grows with the throttle");

    const auto weapons = fl::load_weapon_sounds(install);
    size_t heard = 0, dry = 0;
    for (const auto& weapon : weapons) {
        heard += bank.clip(weapon.second.fire) ? 1 : 0;
        dry += !weapon.second.dry.empty() && bank.clip(weapon.second.dry) ? 1 : 0;
    }
    std::printf("     %zu weapons, %zu with a shot, %zu with a dry click\n", weapons.size(), heard, dry);
    check(weapons.size() > 500 && heard == weapons.size() && dry > 0, "every weapon has its shot");

    const auto doors = fl::load_open_sounds(install);
    for (const char* archetype : {"dock_ring", "jumpgate"}) {
        const auto found = doors.find(archetype);
        check(found != doors.end() && bank.clip(found->second), archetype);
    }
    check(!bank.clip("no_such_sound") && !bank.find("no_such_sound"), "an unknown nickname is silent");
}

RE_TEST_DATA(data_flight_sounds_are_heard_when_they_happen) {
    Rig rig(game_dir);
    const fl::EngineSounds engine = fl::load_engine_sounds(rig.install, "msn_playerloadout");
    check(!loudness(mixed(rig.mixer, kBlock)), "a drifting ship is silent");

    rig.state.target = 3;
    check(rig.heard("ui_target_change"), "choosing a target");
    rig.state.order = fl::Order::Dock;
    rig.state.target_type = "dock_ring";
    check(rig.heard("ring_open_sound"), "the docking ring opens");
    rig.state.order = fl::Order::None;
    check(!loudness((rig.sound.update(rig.state, 1.0f), mixed(rig.mixer, kBlock))), "giving up is silent");
    rig.state.cruise_on = true;
    check(rig.heard(engine.cruise_start), "cruise charges");
    rig.state.cruise_on = false;
    check(rig.heard(engine.cruise_stop), "cruise ends");
    rig.state.system = "li02";
    check(rig.heard("jump_out"), "arriving through a jump gate");
    rig.state.docked = true;
    check(rig.heard("engine_playership_land"), "docking");
    rig.state.pictures = 1;
    check(rig.heard("ui_select_confirm"), "another room");
    rig.state.choice = {1, 0, 0};
    check(rig.heard("ui_rollover"), "another button");
    rig.state.choice = {1, 0, 2};
    check(rig.heard("ui_select_item"), "another ware");
    rig.state.money = -10;
    check(rig.heard("ui_execute_transaction"), "buying");
    rig.state.money = 0;
    check(rig.heard("ui_receive_money"), "selling");

    const auto weapons = fl::load_weapon_sounds(rig.install);
    rig.sound.fire("LI_GUN01_MARK01");
    check(mixed(rig.mixer, kBlock) == alone(rig.bank, weapons.at("li_gun01_mark01").fire), "a shot by weapon name");
    drain(rig.mixer);
    rig.sound.fire("no_such_gun");
    check(!loudness(mixed(rig.mixer, kBlock)), "an unknown weapon is silent");
}

RE_TEST_DATA(data_flight_engine_loops_follow_the_ship) {
    Rig rig(game_dir);
    const auto loop = [&](float volume) {
        rig.sound.update(rig.state, volume);
        drain(rig.mixer);
        return energy(mixed(rig.mixer, 44100));
    };
    rig.state.drifting = false;
    const long long idle = loop(1.0f);
    rig.state.throttle = 1;
    const long long full = loop(1.0f);
    check(idle > 0 && full > idle, "the engine goes on and is louder at full throttle");
    rig.state.cruise_on = rig.state.cruise_runs = true;
    check(loop(1.0f) > full, "with cruise on top");
    rig.state.cruise_on = rig.state.cruise_runs = false;
    rig.state.order = fl::Order::Lane;
    check(loop(1.0f) > 0, "the wind of the trade lane");
    check(loop(0.0f) == 0, "nothing at volume 0");
    check(loop(1.0f) > 0, "and back");
    rig.sound.silence();
    check(!loudness(mixed(rig.mixer, kBlock)), "nothing loops once the flight is left");
}

// The same from a real voyage: keys in, samples out.
RE_TEST_DATA(data_voyage_is_heard) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    fl::Voyage voyage(install, texts, kGerman);
    fl::Mixer mixer;
    fl::FlightSound sound(install, mixer);
    voyage.land("Li01_01_Base");
    voyage.space().enter("Li01");
    sound.update(fl::observe(voyage), 1.0f);
    check(!loudness(mixed(mixer, kBlock)), "standing on a base is quiet");
    voyage.launch("Li01_01_Base");
    sound.update(fl::observe(voyage), 1.0f);
    check(loudness(mixed(mixer, kBlock)) > 0, "launching is heard");
    drain(mixer);
    while (voyage.space().launching_or_docking()) voyage.advance(0.1);  // the controls are locked
    voyage.press('Z');
    voyage.advance(0.1);
    sound.update(fl::observe(voyage), 1.0f);
    check(fl::observe(voyage).drifting, "Z switches the engine off");
    drain(mixer);
    voyage.press(0x09);
    check(fl::observe(voyage).boosting, "Tab is the thruster");
}
