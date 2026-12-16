// Text as a picture: white letters whose alpha is their coverage, drawn by GDI with a font of this computer. The game
// asks for "Agency FB"; where it is missing Windows takes a similar one.
#pragma once
#ifdef _WIN32
#include <string>

#include "assets/texture.h"

namespace fl {

// `height` is the cell height in pixels. The picture is as wide as the text; "" gives an empty one.
Image render_text(const std::string& utf8, int height, const char* face);

}  // namespace fl
#endif
