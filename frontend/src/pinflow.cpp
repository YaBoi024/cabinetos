// The PIN: asked before what it protects, chosen, changed and turned off,
// and the pad's answers (#398, restructure batch e). A Remote Play pairing
// rides on the same pad through pinCode (remoteplayflow.cpp).

#include "app.h"

#include <cstdio>
#include <utility>

using namespace design;   // NOLINT: the design system's names (design.h, motion.h, card.h)

void App::askPin(const std::string& title, const std::string& detail,
                 std::function<void()> then, bool always) {
    if (pinUnlocked && !always) {
        pinExpect.clear();
        then();
        return;
    }
    screens::PinScreen::Ask ask;
    ask.title = title;
    ask.detail = detail;
    askPinOf(accounts::ownerId(), std::move(ask), std::move(then));
}

// Somebody's own PIN, the owner's or not. None set: it just goes.
void App::askPinOf(int id, screens::PinScreen::Ask ask, std::function<void()> then, bool picked) {
    pinExpect.clear();
    pinPicked = picked;
    if (!accounts::pinIsSet(id)) { then(); return; }
    pinWhose = id;
    pinThen = std::move(then);
    std::fprintf(stderr, "[pin] asked: %s (%d's)\n", ask.title.c_str(), id);
    pinScreen.open(screens::PinScreen::Mode::Check, std::move(ask));
}

// Their PIN is gone: the code (accounts.h, kForgotPinCode) was typed in its
// place, which lets them in as the PIN would have, so the next one is asked for
// here rather than left to be found in Settings. Back, and Cancel on the pad,
// go back to the names: with no PIN, choosing theirs again is all it takes.
void App::askNewPin(int id, std::function<void()> then) {
    askChoice("Set a new PIN?", "", {"Set a PIN", "Not now"}, 0,
              [this, id, then = std::move(then)](int i) {
                  if (i == 0) choosePin("Choose a PIN", "", then, id);
                  else then();
              });
    choiceBack = [this]() { backToNames(); };
}

void App::askCode(const std::string& code, const std::string& title,
                  const std::string& detail, std::function<void()> then) {
    pinExpect = code;
    pinPicked = false;
    pinThen = std::move(then);
    pinScreen.open(screens::PinScreen::Mode::Check, title, detail);
    std::fprintf(stderr, "[pin] code asked: %s\n", title.c_str());
}

void App::choosePin(const std::string& title, const std::string& detail,
                    std::function<void()> then, int id) {
    pinExpect.clear();
    pinPicked = false;
    pinWhose = id ? id : accounts::activeId();
    pinThen = std::move(then);
    screens::PinScreen::Ask ask;
    ask.title = title;
    ask.detail = detail;
    ask.beside = whoScreen.isOpen();
    pinScreen.open(screens::PinScreen::Mode::Choose, std::move(ask));
}

// DEVELOPER ACCESS NEEDS A PIN TO EXIST (MMagTech, 2026-10-07). It hands
// over the whole machine, so turning it on is the one place a console
// with no PIN asks for one: the PIN is what a Linux install's admin
// password would be. It only lets somebody at the television turn it on
// and see the password; the network still needs the password. NOT File
// access: the PIN is one lock for the whole console, and requiring it
// there would put every family that only copies saves behind PIN prompts
// for Wi-Fi, accounts and updates too. It is the owner's, which only the owner
// can set, so anybody else on a console without one is told who can.
void App::askPinToOpen(const std::string& detail, std::function<void()> then) {
    if (accounts::pinIsSet()) {
        askPin("Enter the PIN", detail, std::move(then));
        return;
    }
    if (accounts::activeId() != accounts::ownerId()) {
        menuNotice.say("Needs a PIN from " + accountName(accounts::ownerId()), Tone::Problem);
        sound::play(sound::Cue::Edge);
        return;
    }
    choosePin("Choose a PIN", detail, [&, then = std::move(then)]() {
        pinUnlocked = true;
        then();
    });
}

void App::pinOutcome(screens::PinScreen::Outcome o) {
    using O = screens::PinScreen::Outcome;
    if (o == O::None) return;
    if (pinCode) {
        auto took = std::move(pinCode);
        auto left = std::move(pinCodeCancel);
        pinCode = nullptr;
        pinCodeCancel = nullptr;
        const std::string digits = pinScreen.pin();
        pinScreen.close();
        if (o == O::Cancelled) {
            if (left) left();
        } else {
            sound::play(sound::Cue::Activate);
            took(digits);
        }
        return;
    }
    if (o == O::Cancelled) {
        pinScreen.close();
        pinThen = nullptr;
        pinExpect.clear();
        std::fprintf(stderr, "[pin] left without one\n");
        backToNames();
        return;
    }
    if (!pinExpect.empty()) {
        if (pinScreen.pin() != pinExpect) {
            sound::play(sound::Cue::Edge);
            pinScreen.reject("Wrong code");
            return;
        }
        pinExpect.clear();
    } else if (pinScreen.mode() == screens::PinScreen::Mode::Check) {
        if (!accounts::checkPin(pinScreen.pin(), pinWhose)) {
            if (pinPicked && accounts::forgotPin(pinScreen.pin(), pinWhose)) {
                std::fprintf(stderr, "[pin] the code cleared %d's\n", pinWhose);
                pinFails = 0;
                pinScreen.close();
                sound::play(sound::Cue::Activate);
                askNewPin(pinWhose, std::move(pinThen));
                pinThen = nullptr;
                return;
            }
            ++pinFails;
            sound::play(sound::Cue::Edge);
            std::fprintf(stderr, "[pin] wrong, %d of %d\n", pinFails, kPinTries);
            pinScreen.reject(pinPicked && pinFails >= kPinHintTries ? "Forgot it? See the wiki."
                                                                    : "Wrong PIN");
            if (pinFails >= kPinTries) {
                pinFails = 0;
                pinScreen.lockFor(kPinLockSeconds);
            }
            return;
        }
        pinFails = 0;
        // Settings' lock is the owner's PIN, and nobody else's opens it.
        if (pinWhose == accounts::ownerId()) pinUnlocked = true;
        std::fprintf(stderr, "[pin] accepted\n");
    } else {
        std::string err;
        if (!accounts::setPin(pinScreen.pin(), &err, pinWhose)) {
            pinScreen.reject("The PIN could not be saved");
            std::fprintf(stderr, "[pin] could not save: %s\n", err.c_str());
            return;
        }
        std::fprintf(stderr, "[pin] set\n");
    }
    // CLOSED BEFORE THE ACTION RUNS, so an action that opens the pad
    // again (Change PIN: the old one, then the new one) opens it fresh.
    pinScreen.close();
    auto then = std::move(pinThen);
    pinThen = nullptr;
    sound::play(sound::Cue::Activate);
    if (then) then();
}

// Leaving Settings locks the PIN again.
void App::lockPinOffSettings() {
    if (here() != Screen::Settings && !pinScreen.isOpen()) pinUnlocked = false;
}

void App::pressPinOff() {
    const int me = accounts::activeId();
    screens::PinScreen::Ask ask;
    ask.title = "Enter the PIN";
    ask.detail = "To turn it off";
    askPinOf(me, std::move(ask), [this, me]() {
        std::string err;
        if (accounts::setPin("", &err, me))
            std::fprintf(stderr, "[pin] turned off\n");
        buildSettings();
    });
    sound::play(sound::Cue::Activate);
}

void App::pressPinChange() {
    // ALWAYS ASKS (#237), even after the PIN was entered once
    // this visit: the once-per-visit rule is for Downloads, and
    // changing or removing the PIN itself must prove you know it.
    screens::PinScreen::Ask ask;
    ask.title = "Enter your current PIN";
    askPinOf(accounts::activeId(), std::move(ask), [this]() {
        choosePin("Choose a new PIN", "",
                  [&]() { buildSettings(); });
    });
    sound::play(sound::Cue::Activate);
}

void App::pressPinSet() {
    choosePin("Choose a PIN", "",
              [&]() { buildSettings(); });
    sound::play(sound::Cue::Activate);
}
