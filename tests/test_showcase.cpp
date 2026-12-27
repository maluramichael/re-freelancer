// -showcase-record makes its pictures from the game time the voyage reports.
#include <cmath>
#include <string>

#include "data/install.h"
#include "data/texts.h"
#include "game/flight.h"
#include "game/voyage.h"
#include "re/test.h"

RE_TEST_DATA(data_showcase_hears_all_game_time) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    constexpr bool kGerman = false;
    fl::Voyage voyage(install, texts, kGerman);
    voyage.launch("Li01_01_Base");
    double seconds = 0;
    int calls = 0;
    voyage.on_time([&](double passed) {
        seconds += passed;
        ++calls;
    });
    for (int i = 0; i < 100; ++i) voyage.advance(0.1);
    re::test::check(std::abs(seconds - 10) < 2 * fl::kTick, "ten seconds: " + std::to_string(seconds));
    re::test::check(calls >= 599, "after every tick: " + std::to_string(calls));
    voyage.on_time({});
}
