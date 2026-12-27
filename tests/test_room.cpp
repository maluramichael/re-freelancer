// The rooms of the first base: they load, and the camera of each sees its set.
#include <algorithm>
#include <cstdlib>
#include <map>
#include <memory>
#include <random>
#include <set>
#include <string>

#include "core/bmp.h"
#include "data/install.h"
#include "data/room.h"
#include "data/scenery.h"
#include "data/script.h"
#include "data/script_values.h"
#include "data/stage.h"
#include "data/universe.h"
#include "game/lit_draw.h"
#include "game/room_view.h"
#include "game/talk.h"
#include "game/visit.h"
#include "platform/text.h"
#include "re/test.h"
#include "render/model_scene.h"
#include "render/soft_renderer.h"

namespace {
using re::test::check;

bool inside(const fl::Quad& text, const fl::Quad& panel) {
    const float slack = 0.002f;  // text sits on whole pixels
    return text.left >= std::max(0.0f, panel.left - slack) && text.right <= std::min(1.0f, panel.right + slack) &&
           text.top >= std::max(0.0f, panel.top - slack) && text.bottom <= std::min(1.0f, panel.bottom + slack);
}

// Loads what a set names and the tables know, each template once.
void load_models(const fl::Install& install, const std::map<std::string, fl::Archetype>& templates,
                 const fl::Stage& stage, std::set<std::string>& loaded) {
    for (const fl::StageModel& model : stage.models) {
        const auto found = templates.find(model.petal);
        if (found != templates.end() && loaded.insert(model.petal).second) fl::load_asset(install, found->second);
    }
}
}  // namespace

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

// The flags of an entity say what reaches it, written as names or as a number.
RE_TEST(light_reaches_what_the_flags_say) {
    fl::Stage stage;
    stage.ambient = {0.1f, 0.1f, 0.1f};
    fl::StageLight sun;
    sun.color = {0.5f, 0.5f, 0.5f};
    sun.direction = {0, -1, 0};
    sun.directional = true;
    sun.group = 3;
    stage.lights.push_back(sun);
    const auto lit = [&stage](const std::string& flags) {
        const std::string source = "entities = { { lt_grp = 3" + flags + " } }\n";
        const fl::ScriptValue script = fl::parse_script(fl::Bytes(source.begin(), source.end()));
        return fl::light_at(stage, {}, {0, 1, 0}, fl::lit_by(script.find("entities")->items[0])).x;
    };
    for (const char* flags : {", flags = LIT_DYNAMIC", ", flags = 4", ", flags = HIDDEN + LIT_DYNAMIC"})
        check(std::abs(lit(flags) - 0.5f) < 0.001f, std::string("only the lights") + flags);
    for (const char* flags : {", flags = LIT_DYNAMIC + LIT_AMBIENT", ", flags = 6"})
        check(std::abs(lit(flags) - 0.6f) < 0.001f, std::string("lights and ambient") + flags);
    for (const char* flags : {", flags = LIT_AMBIENT", ", flags = 2"})
        check(std::abs(lit(flags) - 0.1f) < 0.001f, std::string("only the ambient") + flags);
    check(lit("") == 0, "nothing without flags");
}

RE_TEST(a_material_glows_without_light) {
    std::vector<fl::Vertex> corners(3);
    for (fl::Vertex& corner : corners) corner.color = 0xFFFFFFFFu;
    fl::Draw draw;
    draw.vertices = corners.data();
    draw.vertex_count = corners.size();
    draw.color = 0xFF808080u;
    draw.glow = 0x00400000u;
    fl::LitDraw lit;
    lit.light(draw, fl::Lighting{}, {});
    check(draw.prelit && draw.vertices[0].color == 0xFF400000u, "its own light alone");
}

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
// The goods on a deck are rtcprop_ templates, which PetalDB.ini does not list.
RE_TEST_DATA(data_rooms_a_deck_draws_its_goods) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::BaseRooms base = fl::load_base_rooms(install, "Li04_06_Base");
    const fl::Room* deck = base.room("Deck");
    check(deck != nullptr, "no deck");
    if (!deck) return;
    const std::map<std::string, fl::Archetype> templates = fl::load_templates(install);
    size_t goods = 0, others = 0;  // things, and the draws of all else
    std::map<std::string, std::unique_ptr<fl::Asset>> assets;
    for (const fl::StageModel& model : fl::load_stage(install, *deck).models) {
        if (model.petal.compare(0, 8, "rtcprop_") == 0) {
            ++goods;
            continue;
        }
        const auto found = templates.find(model.petal);
        if (found == templates.end()) continue;
        std::unique_ptr<fl::Asset>& asset = assets[model.petal];
        if (!asset) asset = fl::load_asset(install, found->second);
        fl::Scene scene;
        fl::add_model(scene, asset->model, asset->materials, model.world);
        others += scene.draws.size();
    }
    fl::RoomView view(install, *deck);
    const size_t drawn = view.scene(4.0f / 3.0f).draws.size();
    check(goods > 5 && drawn >= others + goods,
          std::to_string(drawn) + " drawn, " + std::to_string(others) + " without the " + std::to_string(goods));
}

// The ships of a city's traffic are in its room files too: not played, they would hang still in the air.
RE_TEST_DATA(data_rooms_no_ship_hangs_over_manhattan) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::BaseRooms base = fl::load_base_rooms(install, "Li01_01_Base");
    const fl::Room* city = base.room("Cityscape");
    check(city != nullptr, "no city");
    if (!city) return;
    check(!city->traffic.empty(), "no traffic over Manhattan");
    std::string still;
    for (const fl::StageModel& model : fl::load_stage(install, *city).models)
        if (model.petal.compare(0, 8, "rtcprop_") == 0) still += " " + model.name;
    check(still.empty(), "still in the air:" + still);
}

// The mining platforms use a set without a room model, and the three intro bases name no room files: placeholders.
RE_TEST_DATA(data_rooms_of_every_base_load) {
    const fl::Install install = fl::open_install(game_dir);
    size_t rooms = 0;
    size_t empty = 0;
    std::string broken;
    const std::map<std::string, fl::Archetype> templates = fl::load_templates(install);
    std::set<std::string> loaded;
    for (const auto& entry : fl::load_bases(install)) {
        if (entry.first.compare(0, 5, "intro") == 0) continue;
        try {
            for (const fl::Room& room : fl::load_base_rooms(install, entry.first).rooms) {
                ++rooms;
                const fl::Stage stage = fl::load_stage(install, room);
                empty += stage.models.empty();
                load_models(install, templates, stage, loaded);
            }
        } catch (const std::exception& error) {
            broken += " " + entry.first + " (" + error.what() + ")";
        }
    }
    check(broken.empty(), "broken rooms:" + broken.substr(0, 900));
    check(rooms > 400 && empty < 25, std::to_string(rooms) + " rooms, without a model: " + std::to_string(empty));
}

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

// The places of a bar set that are for guests, and no others, taken once each until the bar is full.
RE_TEST(guests_take_the_places_for_guests) {
    std::map<std::string, fl::Mat4> markers;
    for (const char* name : {"zg/npc/mtable2/01/a/sitlow", "zg/npc/mfloor1/01/a/stand", "zg/npc/mfloor1/02/a/stand",
                             "zg/npc/mfloor1/01/b/stand", "zg/npc/rfloor1/01/a/stand", "zs/npc/mfloor1/01/a/stand",
                             "zg/pc/player/01/a/stand"})
        markers[name] = fl::Mat4{};
    fl::Crowd crowd;
    crowd.seats = 5;
    crowd.idles[{false, "stand"}] = {"stand.thn"};
    crowd.idles[{false, "sitlow"}] = {"sit.thn"};
    fl::Guest guest;
    guest.patron.name = 1;
    crowd.factions = {{1.0f, {guest, guest}}, {3.0f, {guest, guest}}};
    std::mt19937 random(1);
    const std::vector<fl::Guest> seated = fl::seat_guests(crowd, markers, random);
    std::set<std::string> taken;
    for (const fl::Guest& one : seated) {
        taken.insert(one.person.marker);
        check(one.person.script == (one.person.marker.back() == 'w' ? "sit.thn" : "stand.thn"), one.person.marker);
    }
    check(seated.size() == 3 && taken.size() == 3, "places taken: " + std::to_string(taken.size()));
    for (const std::string& name : taken)
        check(name.compare(0, 8, "zg/npc/m") == 0 && name.find("/a/") != std::string::npos, name);
    crowd.seats = 1;
    check(fl::seat_guests(crowd, markers, random).size() == 1, "one seat, one guest");
}

// The tag names only who is under the cursor or chosen by the keys, inside the picture; with words of our own.
RE_TEST(picture_of_a_talk) {
    fl::Texts texts;
    texts.names[1] = "Guild of Nothing\n Jane Doe";
    std::string words;
    for (int i = 0; i < 24; ++i) words += "Somebody has a long story to tell about nothing at all. ";
    texts.infocards[2] = "<RDL><TEXT>" + words.substr(0, 420) + "</TEXT></RDL>";
    fl::Talk talk({{1, 2}, {1, 2}, {1, 2}}, texts);
    // The second stands before the first, the third is not in the picture.
    const std::vector<fl::Box> boxes = {{0.1f, 0.4f, 0.2f, 0.4f}, {0.2f, 0.5f, 0.2f, 0.4f}, {0, 0, 0, 0}};
    talk.point({0.5f, 0.2f}, boxes);
    check(talk.tagged() == -1, "somebody is named with the cursor on nobody");
    talk.point({0.2f, 0.6f}, boxes);
    check(talk.tagged() == 0 && talk.chosen() == -1, "the first under the cursor");
    talk.point({0.3f, 0.7f}, boxes);
    check(talk.tagged() == 1, "of two the one whose middle is nearer");
    check(talk.click({0.3f, 0.7f}, boxes) && talk.chosen() == 1, "a click starts the talk");
    check(talk.press(0x28) && talk.tagged() == 2, "the keys reach the next one");
    check(talk.press(0x28) && talk.tagged() == 0, "and go round");
    fl::TextCache cache([](const std::string& text, int height) { return fl::render_text(text, height, "Arial"); });
    fl::Scene scene;
    fl::Painter painter(scene, cache, 640, 360);
    talk.draw(painter, boxes);
    for (const fl::Quad& quad : scene.overlay)
        check(inside(quad, {0, 0, 1, 1}), "the tag or the words leave the picture");
    const fl::Image picture = fl::render_software(scene, 640, 360);
    if (const char* folder = std::getenv("FREELANCER_PICTURES"))
        fl::write_bmp(std::string(folder) + "/talk.bmp", picture);
    check(!talk.click({0.9f, 0.9f}, boxes) && talk.tagged() == -1, "a click beside them ends it");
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

// Somebody a mission waits for has a button: a long name stays on it.
RE_TEST_DATA(data_a_long_name_stays_on_its_button) {
    const fl::Install install = fl::open_install(game_dir);
    const bool german = false;
    fl::Visit visit(install, "Li01_01_Base", german);
    visit.set_people({"somebody with a name much too long for a button", "another one of the same kind"});
    fl::TextCache cache([](const std::string& text, int height) { return fl::render_text(text, height, "Arial"); });
    for (const int width : {600, 960, 1280}) {
        fl::Scene scene;
        fl::Painter painter(scene, cache, width, 720);
        visit.draw(painter);
        for (size_t i = 0; i + 1 < scene.overlay.size(); i += 2)
            check(inside(scene.overlay[i + 1], scene.overlay[i]), "button " + std::to_string(i / 2));
    }
}

// Every guest of every bar, in the old shape of a picture and a wide one: the cursor finds each of them and the tag
// stays in the picture.
RE_TEST_DATA(data_every_guest_of_every_bar_can_be_pointed_at) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    fl::TextCache cache([](const std::string& text, int height) { return fl::render_text(text, height, "Arial"); });
    size_t bars = 0, guests = 0;
    std::string broken;
    std::mt19937 random(6164);
    for (const auto& base : fl::load_bases(install)) {
        const fl::Crowd crowd = fl::load_crowd(install, base.first, "bar");
        if (crowd.factions.empty()) continue;
        const fl::BaseRooms rooms = fl::load_base_rooms(install, base.first);
        const fl::Room* bar = rooms.room("Bar");
        if (!bar) {
            broken += " " + base.first + " (no room Bar)";
            continue;
        }
        fl::RoomView view(install, *bar, fl::load_fixtures(install, base.first, "bar"));
        view.seat(install, fl::seat_guests(crowd, view.stage().markers, random));
        if (view.guests().empty()) {
            broken += " " + base.first + " (nobody)";
            continue;
        }
        ++bars;
        guests += view.guests().size();
        std::vector<fl::Patron> patrons;
        for (const fl::Guest& guest : view.guests()) patrons.push_back(guest.patron);
        cache.clear();  // a 32-bit program holds only so many pictures
        for (const int width : {960, 1280}) {
            const int height = 720;
            view.scene(static_cast<float>(width) / static_cast<float>(height));
            fl::Talk talk(patrons, texts);
            for (size_t i = 0; i < view.guests().size(); ++i) {
                const fl::Box box = view.guest_boxes()[i];
                talk.point({box.x + box.w / 2, box.y + box.h / 2}, view.guest_boxes());
                fl::Scene scene;
                fl::Painter painter(scene, cache, width, height);
                talk.draw(painter, view.guest_boxes());
                bool fine = box.w > 0 && talk.tagged() == static_cast<int>(i) && !scene.overlay.empty();
                for (const fl::Quad& quad : scene.overlay) fine = fine && inside(quad, {0, 0, 1, 1});
                if (!fine) broken += " " + base.first + "#" + std::to_string(i) + "@" + std::to_string(width);
            }
        }
    }
    check(bars > 100, "bars with guests: " + std::to_string(bars) + ", guests " + std::to_string(guests));
    check(broken.empty(), "guests that cannot be pointed at:" + broken.substr(0, 900));
}
