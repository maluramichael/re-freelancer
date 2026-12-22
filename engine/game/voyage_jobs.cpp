// The voyage's part in the job board: the offers of a base, taking and giving back a job, what its end brings, and the
// free play that begins when the story is over.
#include <algorithm>
#include <cstdio>
#include <stdexcept>

#include "core/archive.h"
#include "core/text.h"
#include "game/voyage.h"

namespace fl {
namespace {

constexpr std::uint32_t kHaveJobText = 1840;  // "you have a mission already"
constexpr double kNoticeSeconds = 8;

}  // namespace

const JobBook& Voyage::job_book() {
    if (!job_book_) job_book_ = std::make_unique<JobBook>(load_job_book(install_));
    return *job_book_;
}

// The offers of a base are made anew with every landing (content.dll 0x06f047e0) and stay while one is there.
void Voyage::open_board() {
    const auto base = bases_.find(lower(docked_));
    if (base == bases_.end()) return;
    try {
        if (!offers_made_) {
            const JobPlaces places = load_job_places(install_, texts_, base->second.system);
            const JobAsk ask{job_book(),
                             places,
                             skirmish_.factions(),
                             skirmish_.reputation(),
                             texts_,
                             docked_,
                             base->second.system,
                             base->second.name,
                             story_difficulty(job_book(), player_.done)};
            const std::string now =
                lower(docked_) + std::to_string(player_.money) + "/" + std::to_string(space_.time());
            offers_ = make_offers(ask, load_job_board(install_, docked_),
                                  checksum(reinterpret_cast<const std::uint8_t*>(now.data()), now.size()));
            offers_made_ = true;
        }
        if (!offers_.empty() || job_) board_ = std::make_unique<JobBoard>(offers_, job_book(), texts_, german_);
    } catch (const std::exception& error) {
        std::printf("jobs of %s: %s\n", docked_.c_str(), error.what());
    }
}

void Voyage::act_on_board() {
    const JobBoard::Wish wish = board_->take_wish();
    if (wish == JobBoard::Wish::Accept) accept_job();
    if (wish == JobBoard::Wish::Abort) abort_job();
}

bool Voyage::accept_job() {
    if (!board_ || board_->offers().empty()) return false;
    if (job_ || story_) {
        notify(texts_.name(kHaveJobText));
        return false;
    }
    job_ =
        std::make_unique<Job>(board_->offers()[static_cast<size_t>(board_->chosen())], space_, skirmish_, job_book());
    board_->remove_chosen();
    offers_ = board_->offers();
    save();
    return true;
}

void Voyage::abort_job() {
    if (!job_) return;
    happen(skirmish_.factions(), skirmish_.reputation(), job_->offer().group, kMissionAborted);
    job_->leave();
    job_.reset();
    if (!story_) skirmish_.withdraw();
    notify(word("Mission aborted", "Einsatz abgebrochen"));
    save();
}

void Voyage::tick_job() {
    if (!job_) return;
    job_->hear(skirmish_.take_events());
    job_->tick();
    if (!skirmish_.lost()) settle_job();
}

void Voyage::settle_job() {
    if (!job_ || job_->outcome() == Job::Outcome::Running) return;
    const bool done = job_->outcome() == Job::Outcome::Done;
    const JobOffer& offer = job_->offer();
    happen(skirmish_.factions(), skirmish_.reputation(), offer.group, done ? kMissionDone : kMissionFailed);
    if (done) pay(offer.pay);
    notify(done ? offer.reward + "  $ " + std::to_string(offer.pay) : offer.failure);
    job_->leave();
    job_.reset();
    save();
}

void Voyage::load_job(const Bytes& saved) {
    if (job_) job_->leave();
    job_.reset();
    if (saved.empty()) return;
    try {
        job_ = Job::load(saved, space_, skirmish_, job_book());
    } catch (const std::exception& error) {
        std::printf("saved job: %s\n", error.what());
    }
}

// The last mission says how every group feels about the player from now on.
void Voyage::end_story() {
    for (const auto& standing : story_->reputation()) skirmish_.reputation().standing[standing.first] = standing.second;
    story_->finish();
    story_.reset();
    save();
}

void Voyage::notify(const std::string& text) {
    notice_ = text;
    notice_until_ = clock_ + kNoticeSeconds;
}

void Voyage::draw_notice(Painter& painter) const {
    if (clock_ >= notice_until_) return;
    const auto w = static_cast<float>(painter.width()), h = static_cast<float>(painter.height());
    const int size = static_cast<int>(0.03f * h);
    const float wide = painter.text_width(notice_, size);
    painter.fill({(w - wide) / 2 - 8, 0.03f * h, wide + 16, 0.045f * h}, 0xD0101828u);
    painter.text({(w - wide) / 2, 0.037f * h}, notice_, size, 0xFFFFD040u);
}

}  // namespace fl
