// The films of the game (WMV2 pictures, WMA sound) through the Windows Media Format runtime, which every Windows since
// XP has. No codec of the game is used.
#pragma once
#ifdef _WIN32
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "assets/texture.h"

struct IWMSyncReader;

namespace fl {

class Movie {
public:
    // nullptr if the file cannot be played here; `why` then says what failed.
    static std::unique_ptr<Movie> open(const std::string& path, std::string& why);

    ~Movie();
    Movie(const Movie&) = delete;
    Movie& operator=(const Movie&) = delete;
    Movie(Movie&&) = delete;
    Movie& operator=(Movie&&) = delete;

    int width() const { return width_; }
    int height() const { return height_; }
    int sound_rate() const { return rate_; }  // 0: no sound
    int sound_channels() const { return channels_; }
    int frames_read() const { return frames_; }

    // Reads up to the given time: `picture` gets the last picture due, `sound` what was decoded on the way, the sound
    // ahead of the picture. false once the film is over.
    bool advance(double seconds, Image& picture, std::vector<std::int16_t>& sound);

private:
    Movie() = default;
    // The device takes sound in steps of its own, and a slow frame must not leave it without any: that silence would
    // stay between sound and picture for the rest of the film.
    static constexpr double kSoundLead = 1.0;

    struct Track {
        unsigned short stream = 0;  // 0: the file has none
        double time = -1.0;         // start of the last sample read
        double end = 0;
        bool over = false;
    };

    bool set_up(std::string& why);
    void read(Track& track, Image& picture, std::vector<std::int16_t>& sound);
    void take_picture(const std::uint8_t* data, size_t size, Image& picture);

    IWMSyncReader* reader_ = nullptr;
    int width_ = 0;
    int height_ = 0;
    int rate_ = 0;
    int channels_ = 0;
    int frames_ = 0;
    Track video_;
    Track sound_;
    bool com_ = false;
};

}  // namespace fl
#endif
