// Text as a picture: white letters whose alpha is their coverage, drawn by GDI (text.cpp) or Core Text (text_mac.cpp)
// with a font of this computer. The game asks for "Agency FB"; where it is missing the system takes a similar one.
#pragma once
#include <string>

#include "assets/texture.h"

namespace fl {

// `height` is the cell height in pixels. The picture is as wide as the text; "" gives an empty one.
Image render_text(const std::string& utf8, int height, const char* face);

}  // namespace fl
