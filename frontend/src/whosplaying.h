// Who's playing?: the full screen that asks at start, after Sleep, when the
// screen comes back from off and on Lock in the Power menu, on a console with
// two or more names on it. The names stand in a row, whoever played last
// highlighted, so it is one press of A, and nothing on it says what it is for:
// a row of faces does (MMagTech, 2026-12-25). Somebody with a PIN moves to the
// left as the others go, and the pad's keys come in on the right (pin.h,
// PinScreen::Ask::beside). On a console with one name and a PIN on it, that is
// where it starts, with nobody to choose from.
//
// When it asks is `ask` and `cameBack` below. What choosing somebody does is
// the App's (accountsflow.cpp): their PIN, then Home, or the switch the bar's
// list makes.
//
// IT IS A LAYER, NOT A SCREEN ON THE STACK, as the PIN pad is, and covers
// everything while it asks: Home and the bar are not drawn under it, and it
// fades away onto them.

#pragma once

#include <string>
#include <vector>

#include "accountpanel.h"
#include "idle.h"
#include "motion.h"
#include "screens.h"

namespace whosplaying {

enum class Ask {
    Nothing,   // straight to Home
    Names,     // who, and then their PIN if they have one
    Pin,       // the one name's PIN
};

// `names` is how many the console knows, `pinSet` whether the one name has a
// PIN, where there is one. NEVER OVER A GAME: a paused one stays paused, and
// nothing is asked when it is left either (MMagTech, 2026-12-25).
Ask ask(int names, bool pinSet, bool gameUp);

// Whether the screen coming from one idle level to the next came back from
// off. The five-minute dim is not off.
bool cameBack(idle::Level from, idle::Level to);

// The background's fade to the highlighted person's colour.
constexpr float kColourSeconds = 0.6f;

// `--whos-playing-test`, whosplaying_test.cpp. 0 when all pass.
int test();

}  // namespace whosplaying

namespace screens {

class WhoScreen {
public:
    enum class Outcome { None, Moved, Chosen };

    // The names in order and which is highlighted. `alone`: one name, already
    // beside its pad.
    void open(std::vector<AccountRow> names, int focus, bool alone);
    // Whoever is highlighted over to the left, beside their pad, and the
    // others gone; or all of them back in their row.
    void setBeside(bool on);
    // Fades away onto what is under it, taking no press meanwhile.
    void leave();
    // Gone at once: behind the switch's curtain, or under a game.
    void close();

    bool isOpen() const { return open_; }
    bool visible() const { return open_ || shown_.value() > 0.001f; }
    bool alone() const { return alone_; }
    // Who is highlighted: the id its row carries, 0 with no row.
    int chosen() const;
    // Under the names: why a switch did not happen.
    void setNotice(std::string s) { notice_ = std::move(s); }

    Outcome key(Nav n);
    void tick(float dt);
    void draw(Ctx& c);

private:
    void drawName(Ctx& c, size_t i, float a);

    bool open_ = false;
    bool alone_ = false;
    std::vector<AccountRow> names_;
    int slot_ = 0;
    std::string notice_;
    design::Animated shown_;
    design::Animated focus_;
    design::LeftFocus left_;   // the name focus just left
    design::Animated beside_;  // 0 in the row, 1 beside the pad
    design::Animated others_;  // how much the rest of the row is there
};

}  // namespace screens
