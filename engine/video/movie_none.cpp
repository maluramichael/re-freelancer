// For a build without the FFmpeg libraries (engine/CMakeLists.txt): no film can be played, the front end skips them.
#include "video/movie.h"

namespace fl {

struct Movie::Decoder {};

std::unique_ptr<Movie> Movie::open(const std::string& path, std::string& why) {
    why = path + ": built without the FFmpeg libraries (docs/macos.md)";
    return nullptr;
}

Movie::~Movie() = default;

bool Movie::advance(double, Image&, std::vector<std::int16_t>&) {
    return false;
}

}  // namespace fl
