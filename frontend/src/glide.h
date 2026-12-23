// A ROW OR A GRID WHOSE THINGS CHANGE WHILE THE PERSON IS LOOKING AT IT (#730)
// glides to how it is now, where it used to change between one frame and the
// next. What kept its place among the others slides from where it was; what
// came, or jumped past another, fades in at its new place; what went, or
// jumped, fades out at the one it had. Home's rows, the Library's tiles, and
// the rows of Settings and of a panel (SettingsScreen::setCategories,
// ChoiceScreen::replace), a grid of games (GridScreen::reorder, #781) and
// Search's results (SearchScreen::glideFrom).
//
// It says only where each thing is drawn meanwhile, and which thing is which
// (follow). What changed, and where the highlight goes, are libraryrefresh.h's
// and the screens' own.

#pragma once

#include <cstddef>
#include <vector>

#include "motion.h"

namespace glide {

struct Point {
    float x = 0.0f, y = 0.0f;
};

// How a thing is drawn this frame: moved from its place by this much, at this
// strength. A coming one is drawn under what slides, which uncovers it.
struct Look {
    float dx = 0.0f, dy = 0.0f, alpha = 1.0f;
    bool coming = false;
};

class Glide {
public:
    // `from[i]` is where in `was` the i-th thing now is found, -1 for one that
    // was not there. The places are the content's own, whatever it has
    // scrolled to. A thing that moved onto another line fades, as one that
    // would cross the whole screen; with `acrossLines` it slides there
    // instead, for a grid of games, where most of a reorder is a cover
    // stepping back or on a place or two past the end of its row.
    void start(const std::vector<int>& from, const std::vector<Point>& was,
               const std::vector<Point>& now, bool acrossLines = false);
    void stop();
    void tick(float dt);
    bool going() const { return clock_.elapsed < clock_.duration; }

    Look look(size_t i) const;
    // Which of `was` fade out at the place they had, and how strong they are.
    const std::vector<int>& leaving() const { return leaving_; }
    float leavingAlpha() const;
    // How far the slides have got, 0 to 1 and eased as they are: for what
    // moves along with them, a panel's size. 1 when nothing glides.
    float progress() const { return going() ? clock_.value() : 1.0f; }

private:
    std::vector<Point> offset_;   // per thing now, at the start
    std::vector<bool> coming_;    // per thing now: it fades in
    std::vector<int> leaving_;
    design::Animated clock_ = {.from = 0, .to = 0, .elapsed = 1, .duration = 1, .smooth = true};
};

// WHICH IS WHICH, once a list is made again: where in `was` each of `now` is
// found, -1 for one that came. Each of `was` is taken once, by the first of
// `now` that `same` pairs it with, in order. Given `from` part filled, it
// pairs only what that left, so a looser test can follow a stricter one.
template <class T, class Same>
std::vector<int> follow(const std::vector<T>& was, const std::vector<T>& now, Same same,
                        std::vector<int> from = {}) {
    from.resize(now.size(), -1);
    std::vector<bool> taken(was.size(), false);
    for (const int f : from)
        if (f >= 0 && f < static_cast<int>(was.size())) taken[static_cast<size_t>(f)] = true;
    for (size_t i = 0; i < now.size(); ++i) {
        if (from[i] >= 0) continue;
        for (size_t k = 0; k < was.size(); ++k)
            if (!taken[k] && same(was[k], now[i])) {
                from[i] = static_cast<int>(k);
                taken[k] = true;
                break;
            }
    }
    return from;
}

// Whether anything in a list of `was` things came, went or changed places:
// only then is there anything to glide.
inline bool moved(const std::vector<int>& from, size_t was) {
    if (from.size() != was) return true;
    for (size_t i = 0; i < from.size(); ++i)
        if (from[i] != static_cast<int>(i)) return true;
    return false;
}

}  // namespace glide
