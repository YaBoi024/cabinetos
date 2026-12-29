// `--whos-playing-test` (whosplaying.h, pin.h): when Who's playing? asks, the
// row of names, and the PIN pad as it stands there, with no screen and
// nothing on the disk. Whose PIN opens what is --accounts-test's.

#include "whosplaying.h"

#include <cstdio>

#include "pin.h"

namespace whosplaying {

int test() {
    int failures = 0;
    auto check = [&](bool ok, const char* what) {
        std::printf("  %s  %s\n", ok ? "ok  " : "FAIL", what);
        if (!ok) ++failures;
    };

    // ---- When it asks ---------------------------------------------------------
    using idle::Level;
    check(ask(1, false, false) == Ask::Nothing, "one name with no PIN goes straight to Home");
    check(ask(1, true, false) == Ask::Pin, "one name with a PIN is asked for it");
    check(ask(2, false, false) == Ask::Names, "two names are asked who, with no PIN");
    check(ask(2, true, false) == Ask::Names, "and with one: the PIN comes after the name");
    check(ask(0, false, false) == Ask::Nothing, "nobody on the console, nobody to ask");
    check(ask(2, true, true) == Ask::Nothing && ask(1, true, true) == Ask::Nothing,
          "never over a game");
    check(cameBack(Level::Blank, Level::Awake), "the screen back from off asks");
    check(cameBack(Level::Blank, Level::Dim), "to the dim as well");
    check(!cameBack(Level::Dim, Level::Awake), "the dim going does not");
    check(!cameBack(Level::Dim, Level::Blank) && !cameBack(Level::Awake, Level::Dim) &&
              !cameBack(Level::Awake, Level::Awake) && !cameBack(Level::Blank, Level::Blank),
          "nor does the screen going, or staying as it is");

    // ---- The names ------------------------------------------------------------
    using screens::Nav;
    using Who = screens::WhoScreen::Outcome;
    screens::WhoScreen who;
    check(!who.isOpen() && !who.visible() && who.key(Nav::Activate) == Who::None,
          "closed, it takes no press");
    who.open({{1, "Ann", ""}, {2, "Sam", ""}, {5, "Kim", ""}}, 1, false);
    check(who.isOpen() && who.visible() && who.chosen() == 2, "it opens on who played last");
    check(who.key(Nav::Activate) == Who::Chosen && who.chosen() == 2, "one press of A is them");
    check(who.key(Nav::Right) == Who::Moved && who.chosen() == 5, "Right is the next");
    check(who.key(Nav::Right) == Who::None && who.chosen() == 5, "the last is the edge");
    check(who.key(Nav::Left) == Who::Moved && who.key(Nav::Left) == Who::Moved &&
              who.key(Nav::Left) == Who::None && who.chosen() == 1,
          "and so is the first");
    check(who.key(Nav::Back) == Who::None && who.key(Nav::Up) == Who::None &&
              who.key(Nav::Down) == Who::None && who.isOpen(),
          "B, Up and Down leave it as it is");
    who.leave();
    check(!who.isOpen() && who.visible() && who.key(Nav::Activate) == Who::None,
          "leaving, it is still seen and takes no press");
    for (int i = 0; i < 60; ++i) who.tick(1.0f / 60.0f);
    check(!who.visible(), "and then it is gone");
    who.open({{1, "Ann", ""}}, 0, true);
    check(who.key(Nav::Activate) == Who::None && who.chosen() == 1,
          "one name with a PIN: the presses are the pad's");
    who.close();
    check(!who.visible(), "closed at once, behind the curtain");

    // ---- The pad there --------------------------------------------------------
    using screens::PinScreen;
    using Pin = PinScreen::Outcome;
    PinScreen pad;
    PinScreen::Ask one;
    one.title = "Enter the PIN";
    one.cancel = false;
    one.beside = true;
    pad.open(PinScreen::Mode::Check, one);
    check(pad.key(Nav::Back) == Pin::None && pad.isOpen(), "with nobody to go back to, B stays");
    // Down the left side, 1, 4, 7, and onto the 0, which is all there is there.
    for (int i = 0; i < 3; ++i) pad.key(Nav::Down);
    pad.key(Nav::Left);
    pad.key(Nav::Right);
    pad.key(Nav::Down);
    for (int i = 0; i < 4; ++i) pad.key(Nav::Activate);
    check(pad.finish() == Pin::Entered && pad.pin() == "0000",
          "Down past 7 is the 0, with nothing beside it or under it");
    pad.open(PinScreen::Mode::Check, one);
    for (const char d : {'1', '2', '3'}) pad.typeDigit(d);
    check(pad.key(Nav::Back) == Pin::None && pad.typeDigit('9') == Pin::None &&
              pad.typeDigit('4') == Pin::None && pad.finish() == Pin::Entered &&
              pad.pin() == "1294",
          "and B takes back a digit");
    PinScreen::Ask some = one;
    some.cancel = true;
    pad.open(PinScreen::Mode::Check, some);
    pad.typeDigit('1');
    check(pad.key(Nav::Back) == Pin::Cancelled, "with somebody, B goes back to them at once");
    for (int i = 0; i < 3; ++i) pad.key(Nav::Down);
    check(pad.key(Nav::Activate) == Pin::Cancelled, "and so does Cancel, under 7");
    pad.open(PinScreen::Mode::Check, one);
    pad.typeDigit('1');
    pad.typeDigit('2');
    pad.typeDigit('3');
    check(pad.typeDigit('4') == Pin::None && pad.tick(1.0f / 60.0f) == Pin::None,
          "the fourth dot is filled for a moment first");
    check(pad.tick(1.0f) == Pin::Entered && pad.pin() == "1234" && pad.finish() == Pin::None,
          "then four digits are the PIN, once");
    pad.open(PinScreen::Mode::Choose, one);
    for (const char d : {'1', '2', '3', '4', '1', '2', '3', '4'}) pad.typeDigit(d);
    check(pad.finish() == Pin::Entered && pad.pin() == "1234",
          "typed straight on, the fifth digit is the second entry's first");
    pad.open(PinScreen::Mode::Check, some);
    for (const char d : {'1', '2', '3', '4'}) pad.typeDigit(d);
    check(pad.key(Nav::Back) == Pin::Cancelled, "B still leaves while the four are shown");
    pad.close();
    check(pad.tick(1.0f) == Pin::None, "and they never count");
    pad.open(PinScreen::Mode::Check, one);
    const auto aSecond = [&pad] { for (int i = 0; i < 60; ++i) pad.tick(1.0f / 60.0f); };
    aSecond();
    pad.close();
    check(!pad.isOpen() && pad.visible(), "it fades away here");
    aSecond();
    check(!pad.visible(), "and then it is gone");
    pad.open(PinScreen::Mode::Check, "Enter the PIN", "To change Wi-Fi");
    for (int i = 0; i < 4; ++i) pad.key(Nav::Down);
    check(pad.key(Nav::Activate) == Pin::Cancelled, "Settings' ask has Cancel at the foot of it");
    pad.close();
    check(!pad.visible(), "and is gone at once, as before");

    std::printf("%s\n", failures ? "who's playing test: FAILED" : "who's playing test: passed");
    return failures ? 1 : 0;
}

}  // namespace whosplaying
