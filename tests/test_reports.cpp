// The kinds of faults players of our games have reported (re-playbook, chapter "Player reports"): one case per kind,
// so that none of them comes back here. report_no_original_content and report_readme read the repository and are tool
// tests (tools/test_tools.py).
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <memory>
#include <random>
#include <set>
#include <string>
#include <vector>

#include "app/game_folder.h"
#include "app/options.h"
#include "app/pacing.h"
#include "app/player_files.h"
#include "app/start.h"
#include "audio/mixer.h"
#include "config/settings.h"
#include "core/files.h"
#include "data/install.h"
#include "data/save_slots.h"
#include "game/front_end.h"
#include "platform/text.h"
#include "re/test.h"
#include "re/user_dir.h"
#include "re/vk.h"
#include "temp_folder.h"
#include "ui/painter.h"
#include "utf_file.h"
#include "video/movie.h"

namespace {

using re::test::check;

constexpr struct {
    int width, height;
} kWide[] = {{3440, 1440}, {5120, 1440}};

void write_file(const std::string& path, const std::string& content) {
    std::ofstream file(path, std::ios::binary);
    file << content;
    check(file.good(), "written: " + path);
}

// A game of a few small files, enough for the menu: its Li01 holds one planet, and the only film of the start is noise.
std::string made_up_game(const std::string& name) {
    const std::string game = make_temp_folder(name);
    make_folder(game + "/EXE");
    make_folder(game + "/DATA");
    write_file(game + "/EXE/Freelancer.ini",
               "[Freelancer]\ndata path = ..\\DATA\n[Startup]\nmovie_file = noise.wmv\n[Data]\n"
               "universe = universe.ini\nsolar = solar.ini\n");
    write_file(game + "/DATA/universe.ini", "[system]\nnickname = Li01\nfile = li01.ini\n");
    write_file(game + "/DATA/li01.ini", "[Object]\nnickname = planet\narchetype = planet\n");
    write_file(game + "/DATA/solar.ini", "[Solar]\nnickname = planet\ntype = PLANET\nDA_archetype = planet.sph\n");

    constexpr float kRadius = 1000;
    fl::Bytes radius(sizeof kRadius);
    std::memcpy(radius.data(), &kRadius, sizeof kRadius);
    std::vector<fltest::Node> sphere = {{"Radius", radius, {}}};
    for (int side = 0; side < 6; ++side) sphere.push_back({"M" + std::to_string(side), {'m', 0}, {}});
    const fl::Bytes planet = fltest::utf_file({{"Sphere", {}, sphere}});
    write_file(game + "/DATA/planet.sph", std::string(planet.begin(), planet.end()));

    std::mt19937 random(1);
    std::string noise(1000, ' ');
    for (char& byte : noise) byte = static_cast<char>(random());
    write_file(game + "/DATA/noise.wmv", noise);
    return game;
}

// Text as blocks of about its size: the menu needs widths, not letters.
fl::Image blocks(const std::string& text, int height) {
    fl::Image picture;
    picture.width = static_cast<int>(text.size()) * height / 2;
    picture.height = height;
    picture.pixels.assign(static_cast<size_t>(picture.width) * static_cast<size_t>(height), 0xFFFFFFFFu);
    return picture;
}

// The row of the options the mouse selects at this place: -1 if it selects none. `other` is a place on another row.
struct Place {
    int x, y;
};

int row_at(fl::FrontEnd& front, Place place, Place other) {
    front.move(other.x, other.y);
    const int before = front.options().row();
    front.move(place.x, place.y);
    return front.options().row() == before ? -1 : front.options().row();
}

// The lines a start would write to freelancer.log.
struct Log {
    std::string text;
    std::string last;
    fl::LogSink sink() {
        return [this](const std::string& line) {
            text += line + "\n";
            last = line;
        };
    }
    bool has(const std::string& words) const { return text.find(words) != std::string::npos; }
};

}  // namespace

// Portable use: a program in the folder of the game finds it, the setup's ini names it elsewhere, -data wins.
RE_TEST(report_portable_game_program_finds_the_game) {
    const std::string root = make_temp_folder("re-freelancer-test-report-portable");
    const std::string beside = root + "/beside", named = root + "/named", bare = root + "/bare";
    for (const std::string& folder : {beside, named, bare}) make_folder(folder);
    make_folder(beside + "/EXE");
    write_file(beside + "/EXE/Freelancer.ini", "[Data]\n");
    write_file(beside + "/freelancer.ini", "[game]\nfolder = " + root + "/elsewhere\n");
    write_file(named + "/freelancer.ini", "[game]\nfolder = " + root + "/elsewhere\n");

    check(fl::default_game_folder(beside) == beside, "the game beside the program comes first");
    check(fl::default_game_folder(named) == root + "/elsewhere", "else the folder of the ini");
    check(fl::default_game_folder(bare) == bare, "else the program's own folder");

    for (const std::string& folder : {beside, named, bare}) {
        const std::string game = root + "/given";
        check(read_options(folder, {"-data", game}).game == game, "-data wins in " + folder);
        check(read_options(folder, {}).game == fl::default_game_folder(folder), "without it the default of " + folder);
    }
}

// Wide screens: the menu lies inside the picture, the mouse reaches it, the world keeps its shape.
RE_TEST(report_wide_screen_menu_and_mouse_reach_every_edge) {
    const std::string game = made_up_game("re-freelancer-test-report-wide");
    for (const auto& size : kWide) {
        const std::string at = std::to_string(size.width) + "x" + std::to_string(size.height) + ": ";
        fl::IniFile ini;
        fl::Mixer mixer;
        fl::FrontEnd front(fl::open_install(game), ini, mixer, blocks);

        const fl::Scene scene = front.frame(0.0, size.width, size.height);
        const float aspect = scene.projection.m[1][1] / scene.projection.m[0][0];
        check(std::abs(aspect - static_cast<float>(size.width) / static_cast<float>(size.height)) < 0.001f,
              at + "the world is drawn as wide as the picture");

        const fl::MenuItem& options = front.items()[3];
        const int x = static_cast<int>((options.left + options.right) * 0.5f * static_cast<float>(size.width));
        const int y = static_cast<int>((options.top + options.bottom) * 0.5f * static_cast<float>(size.height));
        front.click(x, y);
        check(front.screen() == fl::Screen::Options, at + "the main menu is clicked");
        front.key(re::kVkNext);                     // from Game, which has one row, to Picture with several
        front.frame(0.0, size.width, size.height);  // draws the options: their mouse needs the widths of the texts

        const int rows = static_cast<int>(front.options().rows().size());
        const int middle = size.width / 2;
        std::vector<int> tops(static_cast<size_t>(rows), -1);
        int previous = front.options().row();
        for (int row_y = size.height - 1; row_y >= 0; --row_y) {  // upwards, row 0 is selected at the start
            front.move(middle, row_y);
            const int row = front.options().row();
            if (row == previous) continue;
            previous = row;
            tops[static_cast<size_t>(row)] = row_y - 2;  // a little above the lower edge of the row
        }
        for (int row = 0; row < rows; ++row)
            check(tops[static_cast<size_t>(row)] >= 0, at + "row " + std::to_string(row) + " is inside the picture");

        const Place first{middle, tops.front()}, last{middle, tops.back()};
        int left = -1, right = -1;
        for (int probe = 0; probe < size.width; probe += 4)
            if (row_at(front, {probe, first.y}, last) == 0) {
                if (left < 0) left = probe;
                right = probe;
            }
        check(left > 0 && right < size.width - 4 && std::abs(left + right - size.width) <= 8,
              at + "the menu is centred inside the picture");

        front.click(left + (right - left) * 3 / 4, first.y);  // the right half: the next value
        check(front.options().row() == 0 && front.settings().borderless, at + "a click on the first row");
        front.click(middle + 1, last.y);
        check(front.screen() == fl::Screen::Options && front.options().row() == rows - 1,
              at + "a click on the last row");
    }
}

RE_TEST_DATA(data_report_wide_screen_flight) {
    const auto letters = [](const std::string& text, int height) { return fl::render_text(text, height, "Arial"); };
    for (const auto& size : kWide) {
        const std::string at = std::to_string(size.width) + "x" + std::to_string(size.height) + ": ";
        fl::IniFile ini;
        fl::Mixer mixer;
        fl::FrontEnd front(fl::open_install(game_dir), ini, mixer, letters);
        front.fly({"Li01_01_Base"});
        // the camera of the dock looks for the first seconds, without a HUD
        for (int frame = 0; frame < 60; ++frame) front.frame(0.1, size.width, size.height);
        check(front.voyage()->docked().empty(), at + "in flight");

        fl::Scene scene = front.voyage()->show(static_cast<float>(size.width) / static_cast<float>(size.height));
        const size_t world = scene.overlay.size();  // the glare of the sun may hang over the edge
        fl::TextCache texts(letters);
        fl::Painter painter(scene, texts, size.width, size.height);
        front.voyage()->draw_hud(painter);
        check(scene.overlay.size() > world, at + "with a HUD");
        constexpr float kSlack = 0.001f;
        for (size_t i = world; i < scene.overlay.size(); ++i) {
            const fl::Quad& quad = scene.overlay[i];
            check(quad.left >= -kSlack && quad.top >= -kSlack && quad.right <= 1 + kSlack && quad.bottom <= 1 + kSlack,
                  at + "the HUD stays inside the picture: " + std::to_string(quad.left) + " " +
                      std::to_string(quad.top) + " " + std::to_string(quad.right) + " " + std::to_string(quad.bottom));
        }
    }
}

// Long uptime: the 32 bit milliseconds of the clock wrap after 49.7 days.
RE_TEST(report_long_uptime_pacing_survives_the_wrap) {
    constexpr std::uint32_t kDays28 = 28u * 24 * 60 * 60 * 1000;
    for (const std::uint32_t start : {kDays28, 0xFFFFFFFFu - 5000}) {
        const std::string at = "from tick " + std::to_string(start) + ": ";
        Pacing pacing(start);
        std::uint32_t clock = start;
        bool paused_right = true;
        int pictures = 0;
        for (int step = 0; step < 100; ++step) {  // 10 s, across the wrap in the second case
            clock += 40;                          // the work of a step
            const std::uint32_t pause = pacing.pause(clock, 100);
            paused_right = paused_right && pause == 60;
            if (pacing.picture_due(clock)) {
                pacing.pictured(clock, clock + 5);
                ++pictures;
            }
            clock += pause;
        }
        check(paused_right, at + "100 ms a step: 40 of work, 60 of pause");
        check(pictures == 100, at + "a picture a step: " + std::to_string(pictures));
        check(!pacing.picture_due(clock - 60 + 5), at + "not thirty more a second");
        clock += 5000;
        check(pacing.pause(clock, 100) == 0, at + "behind: no pause");
        clock += 40;
        check(pacing.pause(clock, 100) == 60, at + "and no catching up afterwards");
    }
}

// Films: one that cannot be read is skipped. The films of the original are WMV: Windows decodes them with its Windows
// Media Format runtime, macOS and Linux with the FFmpeg libraries of the system if the build found them; without them
// no film plays.
RE_TEST(report_movies_unreadable_film_is_skipped) {
    const std::string game = made_up_game("re-freelancer-test-report-movies");
    std::string why;
    const auto movie = fl::Movie::open(game + "/DATA/noise.wmv", why);
    check(!movie && !why.empty(), "noise is no film: " + why);

    fl::IniFile ini("[game]\nskip_intro = 0\n");
    fl::Mixer mixer;
    const fl::FrontEnd front(fl::open_install(game), ini, mixer, blocks);
    check(front.screen() == fl::Screen::Menu, "the menu comes after it");
}

// A program folder without write rights (Program Files): settings and saves go to the user folder, a made-up one here.
RE_TEST(report_folder_names_no_write_rights) {
    constexpr bool kWritable = true, kReadOnly = false;
    const std::string program = empty_folder("re-freelancer-test-report-program");
    const std::string user = empty_folder("re-freelancer-test-report-user");
    const std::string ini = "freelancer.ini";
    const std::string locked = re::choose_data_dir(program, user, kReadOnly);

    check(fl::player_path(user, re::choose_data_dir(program, user, kWritable), ini) == re::join_path(program, ini),
          "a folder that can be written keeps the files as before");
    const std::string settings = fl::player_path(user, locked, ini);
    check(settings == re::join_path(user, ini), "the user folder: " + settings);
    check(fl::save_ini(settings, fl::IniFile("[game]\nskip_intro = 0\n")), "the settings are written");
    check(fl::load_ini(settings).read("game", "skip_intro") == "0", "and read back");

    const std::string saves = fl::player_path(user, locked, "saves");
    fl::make_folder(saves);
    fl::PlayerState player;
    player.base = "Li01_01_Base";
    check(!fl::write_save(saves, player, "made up").empty(), "a save is written");
    check(!fl::list_saves(saves).empty(), "and read back");

    const std::string later = re::choose_data_dir(program, user, kWritable);
    check(fl::player_path(user, later, ini) == settings && fl::player_path(user, later, "saves") == saves,
          "what was written there keeps winning");
    fl::remove_file(settings);
    for (const std::string& file : fl::files_in(saves)) fl::remove_file(file);
    re::remove_dir(saves);
}

// A start that fails: the message names the file it needs, and the log says how far the start came.
RE_TEST(report_start_failure_log) {
    const std::string game = make_temp_folder("re-freelancer-test-report-log");
    Log log;
    std::string error;
    try {
        fl::open_game(game, log.sink());
    } catch (const std::exception& failed) {
        error = failed.what();
    }
    check(error.find("EXE/Freelancer.ini is missing (check your installation)") != std::string::npos,
          "the message names the file: " + error);
    check(log.text.compare(0, 14, "re-freelancer ") == 0, "the version comes first: " + log.text);
    check(log.has("game folder: " + game), "the folder: " + log.text);
    check(log.last == "start: game data", "the last step: " + log.last);
}

// Another edition: a film or a piece of music it does not have is left out, the start ends at a file it needs.
RE_TEST(report_other_edition_missing_film_is_left_out) {
    const std::string game = make_temp_folder("re-freelancer-test-report-edition");
    make_folder(game + "/EXE");
    make_folder(game + "/DATA");
    write_file(game + "/EXE/Freelancer.ini",
               "[Freelancer]\ndata path = ..\\DATA\n[Resources]\ndll = InfoCards.dll\n"
               "[Startup]\nmovie_file = movies\\intro.wmv\n[Data]\nuniverse = universe.ini\n");
    Log log;
    std::string error;
    try {
        fl::IniFile ini("[game]\nskip_intro = 0\n");
        fl::Mixer mixer;
        const fl::FrontEnd front(fl::open_game(game, log.sink()), ini, mixer, blocks);
    } catch (const std::exception& failed) {
        error = failed.what();
    }
    check(error == "missing game file: universe.ini (check your installation)", "the needed file: " + error);
    for (const char* name : {"EXE/resources.dll", "EXE/InfoCards.dll", "movies\\intro.wmv", "front_freelancerlogo.tga",
                             "music_awe_and_wonderment.wav", "ui_rollover.wav", "ui_select_confirm.wav"}) {
        const size_t at = log.text.find(name);
        check(at != std::string::npos && log.text.rfind("left out: ", at) != std::string::npos,
              std::string("left out and named: ") + name + "\n" + log.text);
    }
}

// The same with the real game: without its films, music, menu sounds, logo and texts it still reaches the main menu.
RE_TEST_DATA(data_report_other_edition_start_without_films) {
    const std::set<std::string> gone{"mgs_logo_final.wmv",
                                     "da_logo_final.wmv",
                                     "fl_intro.wmv",
                                     "front_freelancerlogo.tga",
                                     "music_awe_and_wonderment.wav",
                                     "ui_rollover.wav",
                                     "ui_select_confirm.wav",
                                     "resources.dll",
                                     "infocards.dll",
                                     "misctext.dll"};
    fl::pretend_missing(gone);
    Log log;
    fl::IniFile ini("[game]\nskip_intro = 0\n");
    fl::Mixer mixer;
    const fl::FrontEnd front(fl::open_game(game_dir, log.sink()), ini, mixer, blocks);
    fl::pretend_missing({});
    check(front.screen() == fl::Screen::Menu, "the main menu\n" + log.text);
    for (const char* name : {"MGS_Logo_Final.wmv", "DA_Logo_Final.wmv", "FL_Intro.wmv", "front_freelancerlogo.tga",
                             "music_awe_and_wonderment.wav", "resources.dll", "InfoCards.dll"})
        check(log.has(name), std::string("named: ") + name + "\n" + log.text);
}
