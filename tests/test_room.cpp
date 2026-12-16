// The rooms of the first base: they load, and the camera of each sees its set.
#include <algorithm>
#include <string>

#include "core/bmp.h"
#include "data/install.h"
#include "data/room.h"
#include "data/stage.h"
#include "game/room_view.h"
#include "re/test.h"
#include "render/soft_renderer.h"

namespace {
using re::test::check;
}

RE_TEST(light_falls_off_and_follows_the_surface) {
    fl::Stage stage;
    stage.ambient = {0.1f, 0.1f, 0.1f};
    fl::StageLight lamp;
    lamp.color = {1, 1, 1};
    lamp.position = {0, 2, 0};
    lamp.attenuation = {0, 0, 1};
    lamp.range = 3;
    stage.lights.push_back(lamp);
    check(std::abs(fl::light_at(stage, {0, 0, 0}, {0, 1, 0}).x - 0.35f) < 0.001f, "a quarter at two meters");
    check(std::abs(fl::light_at(stage, {0, 0, 0}, {0, -1, 0}).x - 0.1f) < 0.001f, "nothing from behind");
    check(std::abs(fl::light_at(stage, {0, -2, 0}, {0, 1, 0}).x - 0.1f) < 0.001f, "nothing beyond the range");
}

#ifdef _WIN32
RE_TEST_DATA(data_rooms_of_manhattan_show_something) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::BaseRooms base = fl::load_base_rooms(install, "Li01_01_Base");
    check(base.rooms.size() == 5 && base.room(base.start) != nullptr,
          "five rooms: " + std::to_string(base.rooms.size()));
    for (const fl::Room& room : base.rooms) {
        const fl::RoomView view(install, room);
        const fl::Image picture = fl::render_software(view.scene(4.0f / 3.0f), 640, 480);
        const size_t lit = static_cast<size_t>(std::count_if(picture.pixels.begin(), picture.pixels.end(),
                                                             [](std::uint32_t p) { return (p & 0xFCFCFCu) != 0; }));
        fl::write_bmp(".local/shots/room-" + room.nickname + ".bmp", picture);
        check(lit * 2 > picture.pixels.size(), room.nickname + " lit pixels: " + std::to_string(lit));
    }
}
#endif
