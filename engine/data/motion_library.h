// Character animations of an installation, indexed once and decoded only when a room or script asks for them.
#pragma once
#include <mutex>

#include "assets/motion.h"

namespace fl {

struct Install;

class MotionLibrary {
public:
    MotionSet load(const Install& install, const std::set<std::string>& wanted);
    size_t files_opened() const;
    size_t bytes_read() const;

private:
    struct Entry {
        size_t file = 0;
        std::uint32_t offset = 0;
    };

    mutable std::mutex lock_;
    struct Archive {
        std::string path;
        UtfIndex index;
    };
    std::vector<Archive> files_;
    std::map<std::string, Entry> index_;
    MotionSet decoded_;
    size_t files_opened_ = 0, bytes_read_ = 0;
    bool indexed_ = false;
};

MotionSet load_character_motions(const Install& install, const std::set<std::string>& wanted);

}  // namespace fl
