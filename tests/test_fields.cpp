// Asteroid fields and nebulae: the shapes of the zones, and in the game data that rocks lie where the zones are.
#include <string>
#include <vector>

#include "assets/ini.h"
#include "data/fields.h"
#include "data/install.h"
#include "game/field.h"
#include "game/sector.h"
#include "re/test.h"

namespace {
using re::test::check;
}

RE_TEST(zone_music_is_that_of_the_smallest_zone) {
    const std::string text =
        "[Zone]\nnickname = big\nshape = SPHERE\nsize = 100\nmusic = around\nsort = 1\n"
        "[Zone]\nnickname = quiet\nshape = SPHERE\nsize = 5\n"
        "[Zone]\nnickname = small\nshape = ELLIPSOID\nsize = 10, 20, 30\nmusic = within\nsort = 99\n";
    const std::vector<fl::Zone> zones = fl::read_music_zones(fl::parse_ini(fl::Bytes(text.begin(), text.end())));
    check(zones.size() == 2, "a zone without music is none of them");
    check(fl::zone_music(zones, {}) == "within", "both hold the point: the smaller one");
    check(fl::zone_music(zones, {50, 0, 0}) == "around" && fl::zone_music(zones, {101, 0, 0}).empty(), "one, none");
}

RE_TEST(zones_know_what_they_hold) {
    fl::Zone zone;
    zone.shape = fl::Zone::Shape::Ellipsoid;
    zone.position = {100, 0, 0};
    zone.size = {50, 10, 200};
    check(zone.depth({100, 0, 0}) == 0 && zone.depth({100, 0, 150}) < 1 && zone.depth({100, 20, 0}) > 1, "ellipsoid");
    zone.turn = fl::turned({0, 90, 0});
    check(zone.depth({250, 0, 0}) < 1 && zone.depth({100, 0, 150}) > 1, "turned by a quarter");
    zone.shape = fl::Zone::Shape::Cylinder;
    zone.turn = {};
    zone.size = {10, 100, 0};
    check(zone.depth({100, 49, 9}) < 1 && zone.depth({100, 51, 0}) > 1 && zone.depth({111, 0, 0}) > 1, "cylinder");
    zone.shape = fl::Zone::Shape::Box;
    zone.size = {20, 40, 60};
    check(zone.depth({109, 19, 29}) < 1 && zone.depth({111, 0, 0}) > 1, "box of full sides");
    zone.shape = fl::Zone::Shape::Ring;
    zone.size = {50, 30, 10};
    check(zone.depth({140, 4, 0}) < 1 && zone.depth({140, 6, 0}) > 1, "ring as high as it says");
    check(zone.depth({120, 0, 0}) > 1 && zone.depth({151, 0, 0}) > 1, "nothing in its middle, nothing outside");
    zone.shape = fl::Zone::Shape::Box;
    zone.size = {20, 40, 60};

    fl::Region region{zone, {}};
    fl::Zone cut;
    cut.position = {100, 0, 0};
    cut.size = {5, 0, 0};
    region.exclusions.push_back(cut);
    check(!region.holds({100, 0, 0}) && region.holds({108, 0, 0}), "a zone with a hole");
}

RE_TEST_DATA(data_fields_of_new_york) {
    const fl::Sector sector = fl::load_sector(fl::open_install(game_dir), "Li01");
    check(sector.fields.asteroids.size() >= 8, "asteroid fields: " + std::to_string(sector.fields.asteroids.size()));
    check(sector.fields.nebulae.size() == 2, "nebulae: " + std::to_string(sector.fields.nebulae.size()));
    check(!sector.rock_kinds.empty(), "rock kinds: " + std::to_string(sector.rock_kinds.size()));
    size_t shaped = 0;
    for (const auto& kind : sector.rock_kinds) shaped += kind.second.thing.solids != nullptr;
    check(shaped * 2 > sector.rock_kinds.size(), "rocks with a collision shape: " + std::to_string(shaped));
    size_t filled = 0;
    for (const fl::AsteroidField& field : sector.fields.asteroids) {
        const std::vector<fl::PlacedRock> rocks = fl::rocks_near(sector, field.region.zone.position, 1600);
        filled += !rocks.empty();
        const std::vector<fl::PlacedRock> again = fl::rocks_near(sector, field.region.zone.position, 1600);
        check(again.size() == rocks.size(), "the same place holds the same rocks");
    }
    check(filled >= 6, "fields with rocks at their middle: " + std::to_string(filled));
}
