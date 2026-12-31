// What the cases of the front end share. Nothing opens a window: keys and clicks go straight into it.
#pragma once
#include <cstdlib>
#include <memory>
#include <string>

#include "audio/mixer.h"
#include "config/settings.h"
#include "core/bmp.h"
#include "data/install.h"
#include "game/front_end.h"
#include "platform/text.h"
#include "re/test.h"
#include "re/vk.h"
#include "render/soft_renderer.h"

namespace fltest {

inline void click_item(fl::FrontEnd& front, size_t index, int width, int height) {
    const fl::MenuItem& item = front.items()[index];
    const int x = static_cast<int>((item.left + item.right) * 0.5f * static_cast<float>(width));
    const int y = static_cast<int>((item.top + item.bottom) * 0.5f * static_cast<float>(height));
    front.move(x, y);
    front.click(x, y);
}

inline std::unique_ptr<fl::FrontEnd> front_end(const std::string& game, fl::IniFile& ini, fl::Mixer& mixer) {
    return std::make_unique<fl::FrontEnd>(fl::open_install(game), ini, mixer, [](const std::string& text, int height) {
        return fl::render_text(text, height, "Arial");
    });
}

// With FREELANCER_PICTURES=<folder> the pictures of a test are written there, to look at them.
inline void keep(fl::FrontEnd& front, const char* name) {
    const char* folder = std::getenv("FREELANCER_PICTURES");
    if (!folder) return;
    fl::write_bmp(std::string(folder) + "/" + name + ".bmp",
                  fl::render_software(front.frame(0.0, 1280, 720), 1280, 720));
}

// Opens the list from the main menu.
inline void open_saves(fl::FrontEnd& front) {
    front.frame(0.0, 1280, 720);
    click_item(front, 1, 1280, 720);
    re::test::check(front.screen() == fl::Screen::Saves, "\"load game\" opens the list");
}

// Back into the main menu from a flight.
inline void leave_flight(fl::FrontEnd& front) {
    front.key(re::kVkEscape);
    re::test::check(front.screen() == fl::Screen::Pause, "the menu over the flight");
    front.frame(0, 640, 360);
    click_item(front, 4, 640, 360);
    if (front.screen() == fl::Screen::Confirm) click_item(front, 1, 640, 360);
    re::test::check(front.screen() == fl::Screen::Menu && !front.voyage(), "left the flight");
}

// The windows and scenes of the story that open in the room come before a launch: closes them all.
inline void hear_the_story_out(fl::FrontEnd& front) {
    for (int i = 0; i < 100; ++i) {
        const fl::Voyage& voyage = *front.voyage();
        if (voyage.film() || (voyage.story() && voyage.story()->paused())) front.key(re::kVkReturn);
        front.frame(0.1, 640, 360);
    }
}

// On Manhattan the button plays the scene in which the ship takes off. A key ends it, but not one still held.
inline void launch_by(fl::FrontEnd& front, int key) {
    hear_the_story_out(front);
    front.key(key);
    fl::Voyage& voyage = *front.voyage();
    re::test::check(voyage.film() && voyage.visit()->plays() == fl::Visit::Play::Launch, "the ship takes off");
    re::test::check(!voyage.docked().empty(), "in space before the scene is over");
    for (int i = 0; i < 10; ++i) front.frame(0.1, 640, 360);
    front.key(' ');
    re::test::check(voyage.docked().empty(), "not in space after the launch");
}

}  // namespace fltest
