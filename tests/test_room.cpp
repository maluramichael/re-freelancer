// The rooms of the first base: they load, and the camera of each sees its set.
#include <algorithm>
#include <cstdlib>
#include <string>

#include "core/bmp.h"
#include "data/install.h"
#include "data/room.h"
#include "data/stage.h"
#include "data/universe.h"
#include "game/room_view.h"
#include "game/talk.h"
#include "platform/text.h"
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
        fl::RoomView view(install, room);
        const fl::Image picture = fl::render_software(view.scene(4.0f / 3.0f), 640, 480);
        const size_t lit = static_cast<size_t>(std::count_if(picture.pixels.begin(), picture.pixels.end(),
                                                             [](std::uint32_t p) { return (p & 0xFCFCFCu) != 0; }));
        if (const char* folder = std::getenv("FREELANCER_PICTURES"))
            fl::write_bmp(std::string(folder) + "/room-" + room.nickname + ".bmp", picture);
        check(lit * 2 > picture.pixels.size(), room.nickname + " lit pixels: " + std::to_string(lit));
    }
}
// The mining platforms use a set without a room model, and the three intro bases name no room files: placeholders.
RE_TEST_DATA(data_rooms_of_every_base_load) {
    const fl::Install install = fl::open_install(game_dir);
    size_t rooms = 0;
    size_t empty = 0;
    std::string broken;
    for (const auto& entry : fl::load_bases(install)) {
        if (entry.first.compare(0, 5, "intro") == 0) continue;
        try {
            for (const fl::Room& room : fl::load_base_rooms(install, entry.first).rooms) {
                ++rooms;
                empty += fl::load_stage(install, room).models.empty();
            }
        } catch (const std::exception& error) {
            broken += " " + entry.first + " (" + error.what() + ")";
        }
    }
    check(broken.empty(), "broken rooms:" + broken.substr(0, 900));
    check(rooms > 400 && empty < 25, std::to_string(rooms) + " rooms, without a model: " + std::to_string(empty));
}
#endif

// The people behind their counters: they are there, they move, and their pictures are kept for a look.
RE_TEST_DATA(data_the_people_of_manhattan_stand_and_move) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::BaseRooms base = fl::load_base_rooms(install, "Li01_01_Base");
    for (const char* name : {"Bar", "Trader", "ShipDealer"}) {
        const fl::Room* room = base.room(name);
        check(room != nullptr, name);
        if (!room) continue;
        fl::RoomView view(install, *room, fl::load_fixtures(install, "Li01_01_Base", name));
        check(view.people() > 0, std::string("nobody in ") + name);
        const fl::Image first = fl::render_software(view.scene(16.0f / 9, 0), 640, 360);
        const fl::Image later = fl::render_software(view.scene(16.0f / 9, 7), 640, 360);
        check(first.pixels != later.pixels, std::string("nothing moves in ") + name);
        if (const char* folder = std::getenv("FREELANCER_PICTURES"))
            fl::write_bmp(std::string(folder) + "/people-" + name + ".bmp", later);
    }
}

// Somebody in the bar has something to tell. Only counted: the words are the game's.
RE_TEST_DATA(data_the_bar_of_manhattan_has_something_to_tell) {
    const fl::Install install = fl::open_install(game_dir);
    fl::Talk talk(fl::load_patrons(install, "Li01_01_Base"), fl::load_texts(install));
    check(talk.size() > 0, "nobody to talk to");
    check(talk.press(0x28), "down does not choose");
}

// The words of an infocard without its markup.
RE_TEST(plain_words_of_an_infocard) {
    const std::string card = "<RDL><PUSH/><TEXT>Fuel &amp; ore</TEXT><PARA/><TEXT>are &lt;cheap&gt;</TEXT><POP/></RDL>";
    check(fl::plain_words(card) == "Fuel & ore are <cheap>", fl::plain_words(card));
    check(fl::plain_words("<RDL><TEXT>open").empty(), "an unclosed element counts");
    fl::Texts texts;
    texts.names[1] = "Fort Bush%M, 5%Mix%M";
    check(texts.name(1) == "Fort Bush, 5%Mix", texts.name(1));
}

#ifdef _WIN32
// The list and the words, with words of our own: they must break into lines and stay clear of the buttons.
RE_TEST(picture_of_a_talk) {
    fl::Texts texts;
    texts.names[1] = "Jane Doe";
    std::string words;
    for (int i = 0; i < 24; ++i) words += "Somebody has a long story to tell about nothing at all. ";
    texts.infocards[2] = "<RDL><TEXT>" + words.substr(0, 420) + "</TEXT></RDL>";
    fl::Talk talk({{1, 2}, {1, 2}, {1, 2}}, texts);
    check(talk.click({0.05f, 0.13f}), "the second name is not hit");
    check(!talk.click({0.5f, 0.5f}), "the middle of the picture is a name");
    fl::TextCache cache([](const std::string& text, int height) { return fl::render_text(text, height, "Arial"); });
    fl::Scene scene;
    fl::Painter painter(scene, cache, 640, 360);
    talk.draw(painter);
    const fl::Image picture = fl::render_software(scene, 640, 360);
    if (const char* folder = std::getenv("FREELANCER_PICTURES"))
        fl::write_bmp(std::string(folder) + "/talk.bmp", picture);
}
#endif
