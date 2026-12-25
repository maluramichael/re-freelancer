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

// The contacts a filter of the list lets through.
std::vector<fl::Contact> shown(fl::Voyage& voyage, fl::ContactFilter filter) {
    std::vector<fl::Contact> list = voyage.skirmish().contacts(voyage.space());
    list.erase(std::remove_if(list.begin(), list.end(),
                              [filter](const fl::Contact& contact) { return !fl::passes(contact, filter); }),
               list.end());
    return list;
}

// Clicks what the list was drawn with: a filter button, an arrow or the row of a contact.
bool click(fl::Voyage& voyage, fl::ListHit::Does does, fl::ContactFilter filter, fl::Contact::Kind kind) {
    hud(voyage);
    for (const fl::ListHit& hit : voyage.skirmish().list_hits()) {
        if (hit.does != does) continue;
        if (does == fl::ListHit::Does::Filter && hit.filter != filter) continue;
        if (does == fl::ListHit::Does::Row && hit.contact.kind != kind) continue;
        return voyage.click_hud({hit.box.x + hit.box.w / 2, hit.box.y + hit.box.h / 2});
    }
    return false;
}

size_t rows(fl::Voyage& voyage, fl::Contact::Kind kind) {
    hud(voyage);
    const auto& hits = voyage.skirmish().list_hits();
    return static_cast<size_t>(std::count_if(hits.begin(), hits.end(), [kind](const fl::ListHit& hit) {
        return hit.does == fl::ListHit::Does::Row && hit.contact.kind == kind;
    }));
}

}  // namespace

RE_TEST_DATA(data_hud_lists_stations_and_loot_and_filters_them) {
    using Does = fl::ListHit::Does;
    using Filter = fl::ContactFilter;
    using Kind = fl::Contact::Kind;
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    fl::Voyage voyage(install, texts, kEnglish);
    voyage.launch("Li01_01_Base");  // in front of the station
    for (int i = 0; i < 80; ++i) voyage.advance(0.1);
    fl::Skirmish& fight = voyage.skirmish();  // no fight yet: the list is there all the same
    voyage.show(16.0f / 9);
    const fl::ShipState own = voyage.space().ship();
    fight.loot().spawn("commodity_gold", 2, own.position + fl::transform_direction(own.rotation, {20, 10, -400}), {});
    voyage.show(16.0f / 9);
    picture(voyage, "contacts-all");

    check(fight.filter() == Filter::Important, "the list starts with what is important");
    check(rows(voyage, Kind::Solar) > 0 && rows(voyage, Kind::Loot) == 0, "a station, no crate");
    check(click(voyage, Does::Filter, Filter::Loot, Kind::Loot), "the loot button takes the click");
    check(fight.filter() == Filter::Loot && rows(voyage, Kind::Loot) == 1 && rows(voyage, Kind::Solar) == 0,
          "only the crate");
    click(voyage, Does::Filter, Filter::Solars, Kind::Solar);
    check(rows(voyage, Kind::Solar) > 0 && rows(voyage, Kind::Loot) == 0, "only places");
    click(voyage, Does::Filter, Filter::Ships, Kind::Ship);
    check(rows(voyage, Kind::Solar) == 0 && rows(voyage, Kind::Loot) == 0, "stations and crates filtered out");

    click(voyage, Does::Filter, Filter::Solars, Kind::Solar);
    voyage.space().select(-1);
    check(click(voyage, Does::Row, Filter::Solars, Kind::Solar), "a row takes the click");
    check(voyage.space().target() >= 0, "and its place is the target");
    check(!voyage.click_hud({0.5f, 0.5f}), "a click beside the list is the gun's");

    // More rows than fit: the arrows scroll, the list stops at its end.
    click(voyage, Does::Filter, Filter::Loot, Kind::Loot);
    for (int i = 0; i < 11; ++i)
        fight.loot().spawn("commodity_gold", 1, own.position + fl::Vec3{0, 0, 30.0f + 30.0f * i}, {});
    const auto first = [&] {
        hud(voyage);
        for (const fl::ListHit& hit : fight.list_hits())
            if (hit.does == Does::Row) return hit.contact.id;
        return 0;
    };
    const int top = first();
    check(rows(voyage, Kind::Loot) == 8, "eight rows");
    check(click(voyage, Does::Down, Filter::Loot, Kind::Loot) && first() != top, "one row further");
    check(click(voyage, Does::Up, Filter::Loot, Kind::Loot) && first() == top, "and back");
    for (int i = 0; i < 20; ++i) click(voyage, Does::Down, Filter::Loot, Kind::Loot);
    check(rows(voyage, Kind::Loot) == 8, "the end of the list stays full");
    picture(voyage, "contacts-loot");
}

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
    check(parts_of(voyage, kRed) == red + 10, "a frame of eight parts in view and a marked line in the list");
    picture(voyage, "contacts-ahead");
    fight.battle().remove(ahead);

    const int behind = add(fl::kEnemySide, {-900, 0, 1500});
    fight.battle().set_hostile(fight.player(), behind, true);
    check(parts_of(voyage, kRed) == red + 7,
          "behind: a pointer of five parts at the edge and a marked line in the list");
    const int friendly = add(fl::kPlayerSide, {-80, -30, -1200});
    fight.set_group(friendly, "li_p_grp");
    picture(voyage, "contacts");
    const std::vector<fl::Contact> list = shown(voyage, fl::ContactFilter::Ships);
    check(list.size() == 2 && list.front().id == behind && list.back().id == friendly, "the enemy comes first");
    check(parts_of(voyage, kGreen) > green, "a mark on a ship that is no enemy");

    // Beyond the scanner nothing lists it.
    add(fl::kEnemySide, {0, 0, 20000});
    check(shown(voyage, fl::ContactFilter::Ships).size() == 2, "out of the scanner's reach");
}
