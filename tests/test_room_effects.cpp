// The particle effects of a room's own ambient scripts: smoke and flares on a landing pad, steam on a deck.
#include <algorithm>
#include <cstdlib>
#include <string>

#include "core/bmp.h"
#include "core/text.h"
#include "data/install.h"
#include "data/room.h"
#include "data/texts.h"
#include "game/room_view.h"
#include "game/story.h"
#include "game/voyage.h"
#include "re/test.h"
#include "render/soft_renderer.h"

namespace {
using re::test::check;

constexpr float kWide = 16.0f / 9;
constexpr int kSecond = 60;  // ticks

// Particles are drawn as backdrops that mix with what is behind them; a room has no other.
size_t particle_draws(const fl::Scene& scene) {
    return static_cast<size_t>(std::count_if(scene.draws.begin(), scene.draws.end(), [](const fl::Draw& draw) {
        return draw.backdrop && draw.blend != fl::Blend::None;
    }));
}

void picture(const fl::Scene& scene, const std::string& name) {
    if (const char* folder = std::getenv("FREELANCER_PICTURES"))
        fl::write_bmp(std::string(folder) + "/effects-" + name + ".bmp", fl::render_software(scene, 1280, 720));
}

fl::Room room_of(const fl::Install& install, const std::string& base, const std::string& name) {
    const fl::BaseRooms rooms = fl::load_base_rooms(install, base);
    const fl::Room* room = rooms.room(name);
    check(room != nullptr, base + " has no room " + name);
    return room ? *room : fl::Room{};
}
}  // namespace

RE_TEST_DATA(data_room_effects_smoke_over_the_pad_of_pittsburgh) {
    const fl::Install install = fl::open_install(game_dir);
    fl::RoomView view(install, room_of(install, "Li01_02_Base", "Planetscape"));
    check(view.particles() == 0, "smoke before any time has passed");
    for (int tick = 0; tick < kSecond; ++tick) view.step();
    check(view.particles() > 0, "no particles after a second");
    fl::Scene scene = view.scene(kWide, 1);
    check(particle_draws(scene) == 0, "particles before the end of the picture");
    view.add_effects(scene);
    check(particle_draws(scene) > 0, "particles that are not drawn");
    for (int tick = 0; tick < 9 * kSecond; ++tick) view.step();
    scene = view.scene(kWide, 10);
    view.add_effects(scene);
    picture(scene, "pittsburgh");
}

// The film s006x brings effects of its own at most; those of the pad go on under it.
RE_TEST_DATA(data_room_effects_go_on_under_the_film_on_pittsburgh) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    constexpr bool kGerman = false;
    fl::Voyage voyage(install, texts, kGerman);
    voyage.show_films(true);
    voyage.begin_mission("M01b", nullptr);
    voyage.land("Li01_02_base");
    for (int tick = 0; tick < 10 * kSecond && !voyage.story()->film(); ++tick) voyage.advance(1.0 / kSecond);
    check(voyage.story()->film() && fl::lower(voyage.story()->film_file()).find("s006x") != std::string::npos,
          "no film on the pad");
    for (int tick = 0; tick < 8 * kSecond; ++tick) voyage.advance(1.0 / kSecond);
    check(voyage.story()->film() != nullptr, "the film is over");
    check(voyage.visit()->particles() > 0, "no smoke during the film");
    const fl::Scene scene = voyage.show(kWide);
    check(particle_draws(scene) > 0, "the film hides the smoke");
    picture(scene, "s006x");
}

// Its scripts last two minutes and their effects five: a stay outlasts both.
RE_TEST_DATA(data_room_effects_do_not_end_with_their_script) {
    const fl::Install install = fl::open_install(game_dir);
    fl::RoomView view(install, room_of(install, "Ku02_02_Base", "Deck"));
    for (int tick = 0; tick < 310 * kSecond; ++tick) view.step();
    check(view.particles() > 0, "the effects of the deck have ended");
}
