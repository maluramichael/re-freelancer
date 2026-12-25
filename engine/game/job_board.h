// The job board of a bar: the offers in a list, the words of the chosen one beside it, and the job one has. It is
// closed until its tab at the top is clicked or one of its keys is pressed, so that it does not cover the guests. The
// words and most labels come from the player's own game.
#pragma once
#include <string>
#include <vector>

#include "data/texts.h"
#include "game/job_offer.h"
#include "ui/painter.h"

namespace fl {

class JobBoard {
public:
    enum class Wish { None, Accept, Abort };

    // `texts` and `book` must outlive it.
    JobBoard(std::vector<JobOffer> offers, const JobBook& book, const Texts& texts, bool german);

    // Page up and down go through the offers, space takes the chosen one, delete gives the job back (Windows key
    // codes). true if the key was taken; what the player wants is then in wish(). On a closed board the first of
    // these keys only opens it.
    bool press(int code);
    // Of the picture, 0..1 from the top left. true if the point is on the board.
    bool click(Point share);
    bool covers(Point share) const;  // its tab, and its panels while it is open
    bool open() const { return open_; }
    void close() { open_ = false; }
    Wish take_wish();
    // `current` is the job one has, "" for none: its objective.
    void draw(Painter& painter, const std::string& current) const;

    const std::vector<JobOffer>& offers() const { return offers_; }
    int chosen() const { return chosen_; }
    void choose(int offer);  // and opens the board
    void remove_chosen();    // it is taken

private:
    std::string client(const JobOffer& offer) const;

    std::vector<JobOffer> offers_;
    const JobBook& book_;
    const Texts& texts_;
    bool german_;
    int chosen_ = 0;
    bool open_ = false;
    Wish wish_ = Wish::None;
};

}  // namespace fl
