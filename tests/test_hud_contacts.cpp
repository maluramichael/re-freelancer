// The other ships on the HUD: a hostile one past the distance it is drawn at still shows, in view and out of view.
#include <algorithm>
#include <cstdlib>

#include "core/bmp.h"
#include "data/install.h"
#include "data/texts.h"
#include "game/voyage.h"
#include "re/test.h"
#include "render/soft_renderer.h"

using re::test::check;

namespace {
constexpr bool kEnglish = false;
constexpr std::uint32_t kRed = 0xFFFF6050u, kGreen = 0xFF70E090u;

fl::Scene hud(const fl::Voyage& voyage) {
    fl::Scene scene;
    fl::TextCache texts([](const std::string&, int) { return fl::Image{1, 1, {0xFFFFFFFFu}}; });
    fl::Painter painter(scene, texts, 1280, 720);
    voyage.draw_hud(painter);
    return scene;
}

size_t parts_of(const fl::Voyage& voyage, std::uint32_t colour) {
    const fl::Scene scene = hud(voyage);
    return static_cast<size_t>(std::count_if(scene.overlay.begin(), scene.overlay.end(),
                                             [colour](const auto& quad) { return quad.color == colour; }));
}

// With FREELANCER_PICTURES=<folder> the picture of this moment is written there, without the HUD's texts.
void picture(fl::Voyage& voyage, const std::string& name) {
    const char* folder = std::getenv("FREELANCER_PICTURES");
    if (!folder) return;
    fl::Scene scene = voyage.show(16.0f / 9);
    fl::TextCache texts([](const std::string&, int) { return fl::Image{1, 1, {0u}}; });
    fl::Painter painter(scene, texts, 1280, 720);
    voyage.draw_hud(painter);
    fl::write_bmp(std::string(folder) + "/" + name + ".bmp", fl::render_software(scene, 1280, 720));
}

}  // namespace

RE_TEST_DATA(data_hud_marks_ships_beyond_their_draw_distance) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    fl::Voyage voyage(install, texts, kEnglish);
    voyage.launch("Li01_01_Base");
    for (int i = 0; i < 80; ++i) voyage.advance(0.1);
    fl::Skirmish& fight = voyage.skirmish();
    fight.join(voyage.space());
    const fl::ShipState own = voyage.space().ship();
    const auto at = [&](fl::Vec3 way) {
        fl::ShipState state = own;
        state.position = state.position + fl::transform_direction(own.rotation, way);
        return state;
    };
    const auto add = [&](int side, fl::Vec3 way) {
        return fight.add("pi_fighter", "fc_lr_pi_fighter_loadout01", side, at(way));
    };
    voyage.show(16.0f / 9);
    const size_t red = parts_of(voyage, kRed), green = parts_of(voyage, kGreen);

    // 1.8 km ahead: further than a fighter is drawn, within the scanner.
    const int ahead = add(fl::kEnemySide, {60, 40, -1800});
    fight.battle().set_hostile(fight.player(), ahead, true);
    check(parts_of(voyage, kRed) == red + 9, "a frame of eight parts in view and a line in the list");
    picture(voyage, "contacts-ahead");
    fight.battle().remove(ahead);

    const int behind = add(fl::kEnemySide, {-900, 0, 1500});
    fight.battle().set_hostile(fight.player(), behind, true);
    check(parts_of(voyage, kRed) == red + 6, "behind: a pointer of five parts at the edge and a line in the list");
    const int friendly = add(fl::kPlayerSide, {-80, -30, -1200});
    fight.set_group(friendly, "li_p_grp");
    picture(voyage, "contacts");
    const std::vector<fl::Contact> list = fight.contacts();
    check(list.size() == 2 && list.front().ship == behind && list.back().ship == friendly, "the enemy comes first");
    check(parts_of(voyage, kGreen) > green, "a mark on a ship that is no enemy");

    // Beyond the scanner nothing lists it.
    add(fl::kEnemySide, {0, 0, 20000});
    check(fight.contacts().size() == 2, "out of the scanner's reach");
}
