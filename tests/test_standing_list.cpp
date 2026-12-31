// The list of the standings: what is in it, in which order and colour.
#include <algorithm>
#include <cstdlib>

#include "core/bmp.h"
#include "data/install.h"
#include "data/texts.h"
#include "game/standing_list.h"
#include "game/voyage.h"
#include "platform/text.h"
#include "re/test.h"
#include "re/vk.h"
#include "render/soft_renderer.h"

using re::test::check;

namespace {
constexpr bool kEnglish = false;
constexpr std::uint32_t kRed = 0xFFFF6050u, kGreen = 0xFF70E090u, kWhite = 0xFFFFFFFFu;

fl::Scene drawn(const fl::StandingList& list) {
    fl::Scene scene;
    fl::TextCache texts([](const std::string&, int) { return fl::Image{1, 1, {0xFFFFFFFFu}}; });
    fl::Painter painter(scene, texts, 1280, 720);
    list.draw(painter);
    return scene;
}

size_t parts_of(const fl::Scene& scene, std::uint32_t colour) {
    return static_cast<size_t>(std::count_if(scene.overlay.begin(), scene.overlay.end(),
                                             [colour](const auto& quad) { return quad.color == colour; }));
}
}  // namespace

RE_TEST(standing_list_sorts_and_colours) {
    const fl::JobBook book;
    const fl::Texts texts;
    fl::Reputation reputation;
    reputation.standing = {{"nobody", 1.0f}};
    check(fl::standing_lines(reputation, book, texts).empty(), "a group without a name is not listed");

    fl::StandingList list(kEnglish);
    list.feed({{"Friend", 0.9f}, {"Stranger", 0}, {"Enemy", -0.9f}});
    const fl::Scene scene = drawn(list);
    // The name and the bar of each; the title is white too.
    check(parts_of(scene, kGreen) == 2 && parts_of(scene, kRed) == 2 && parts_of(scene, kWhite) == 3,
          "green, white and red");
    check(!list.press('W') && list.press(re::kVkDown) && list.press(re::kVkNext), "flying keys pass");
}

RE_TEST_DATA(data_standing_list_names_all_groups) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    fl::Voyage voyage(install, texts, kEnglish);
    const fl::JobBook book = fl::load_job_book(install);
    const fl::Reputation& reputation = voyage.skirmish().reputation();
    const auto lines = fl::standing_lines(reputation, book, texts);
    check(reputation.standing.count("fc_uk_grp") && lines.size() + 1 == reputation.standing.size(),
          "every group with a standing is listed, but the unknown one with a blank name");
    for (const auto& line : lines)
        check(line.name.find_first_not_of(' ') != std::string::npos && !reputation.standing.count(line.name),
              "a name, not a nickname");
    check(std::is_sorted(lines.begin(), lines.end(),
                         [](const auto& a, const auto& b) { return a.standing > b.standing; }),
          "friends first");

    // F8 in flight and on a base; with FREELANCER_PICTURES=<folder> the pictures are written there.
    const auto picture = [&](const char* name) {
        const char* folder = std::getenv("FREELANCER_PICTURES");
        if (!folder) return;
        fl::Scene scene = voyage.show(16.0f / 9);
        fl::TextCache words([](const std::string& text, int height) { return fl::render_text(text, height, "Arial"); });
        fl::Painter painter(scene, words, 1280, 720);
        voyage.draw_hud(painter);
        fl::write_bmp(std::string(folder) + "/" + name + ".bmp", fl::render_software(scene, 1280, 720));
    };
    voyage.launch("Li01_01_Base");
    for (int i = 0; i < 100; ++i) voyage.advance(0.1);
    voyage.press(re::kVkF8);
    check(voyage.window_open(), "F8 opens the list in flight");
    picture("standings_flight");
    voyage.press(re::kVkF8);
    check(!voyage.window_open(), "and closes it");
    voyage.land("Li01_01_Base");
    voyage.press(re::kVkF8);
    check(voyage.window_open(), "and on a base");
    voyage.advance(0.1);
    picture("standings_base");
    check(voyage.cancel() && !voyage.window_open(), "Escape closes it");
}
