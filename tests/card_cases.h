// The cases that every renderer of the graphics card has to pass which draws with the arithmetic of the software
// renderer: that one is the referee. test_metal.cpp and test_opengl.cpp give them a card.
#pragma once
#include <memory>
#include <string>

#include "platform/window.h"
#include "render/card_renderer.h"

namespace fl::test {

// What a scene from the game data may differ by, as shares of the pixels: at all, by more than one level, and by more
// than 12.
struct Tolerance {
    double any, more, far_off;
};

// A renderer without a visible window.
struct Card {
    std::string name;
    std::unique_ptr<Window> window;
    std::unique_ptr<CardRenderer> renderer;  // null: nothing to compare here
    int mixing = 0;                          // levels a pixel may be off that is mixed over what is there
    Tolerance scenes{};
};

void card_is_equal_where_it_can_be(Card card);
void card_draws_what_glows_by_itself(Card card);
void card_draws_coloured_lights(Card card);
void card_draws_a_ship(Card card, const std::string& game_dir);
void card_draws_space(Card card, const std::string& game_dir);
void card_draws_the_menu(Card card, const std::string& game_dir);
void card_draws_the_flight(Card card, const std::string& game_dir);
// Prints the frame times of the card and of the software renderer. `faster`: the card has to win.
void card_frame_times(Card card, const std::string& game_dir, bool faster);

}  // namespace fl::test
