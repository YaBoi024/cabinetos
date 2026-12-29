#include "pin.h"

#include "panels.h"
#include "sound.h"

#include <algorithm>
#include <cmath>

namespace screens {

namespace {

constexpr int kLength = 4;

// The pad, as a phone draws it. The bottom row's two action keys are known by
// their position (isCancel, isDelete) rather than by their label, so a change
// of wording cannot change what they do.
constexpr const char* kKeys[4][3] = {
    {"1", "2", "3"},
    {"4", "5", "6"},
    {"7", "8", "9"},
    {"Cancel", "0", "Delete"},
};
bool isCancel(int r, int c) { return r == 3 && c == 0; }
bool isDelete(int r, int c) { return r == 3 && c == 2; }

// Layout, in canvas points. Starting values, judged on the television.
//
// A PANEL IN THE MIDDLE, NOT A SCREEN. The first version covered the whole
// screen in purple; MMagTech on the TV, 2026-09-24: *"do we really need a full
// screen ui for a pin pad"*. A scrim and the pause menu's panel and buttons
// (design::menuPanel), shared with the question panel.
constexpr float kPanelPad = 40.0f;       // the keyboard's
constexpr float kPanelMaxW = 1200.0f;
constexpr float kDotSize = 26.0f;
constexpr float kDotSpacing = 56.0f;

// Beside whose it is (Ask::beside).
constexpr float kBesideKeysX = 1045.0f;
constexpr float kBesideKeysY = 240.0f;
constexpr float kBesideDotsY = 785.0f;   // their middle
constexpr float kBesideDotSpacing = 58.0f;
constexpr float kBesideDotRing = 3.0f;
constexpr float kBesideTextW = 800.0f;
constexpr float kBesideSlide = 50.0f;    // the keys come in from the right

constexpr float kAppear = 0.280f;        // Settings' own arrival
constexpr float kBesideWait = 0.20f;
constexpr float kBesideAppear = 0.35f;
constexpr float kBesideLeave = 0.22f;
constexpr float kShake = 0.40f;
constexpr float kFull = 0.18f;           // four filled dots, before they count

}  // namespace

struct PinScreen::Pad {
    float keyW, keyH, gap, radius, focusScale;
    // Focus is a white key with its label dark, as the ring round a picture
    // there is white, and not the panel's rim.
    bool white;
};

void PinScreen::open(Mode mode, std::string title, std::string detail) {
    Ask ask;
    ask.title = std::move(title);
    ask.detail = std::move(detail);
    open(mode, std::move(ask));
}

void PinScreen::open(Mode mode, Ask ask) {
    const bool goesOn = ask.beside && ask_.beside && visible();
    open_ = true;
    mode_ = mode;
    ask_ = std::move(ask);
    typed_.clear();
    first_.clear();
    entered_.clear();
    message_.clear();
    row_ = 0;
    col_ = 0;
    shake_ = 0.0f;
    full_ = 0.0f;
    wait_ = ask_.beside && !goesOn ? kBesideWait : 0.0f;
    if (!goesOn) {
        appear_.from = appear_.to = 0.0f;
        appear_.elapsed = 0.0f;
    }
    appear_.retarget(1.0f, ask_.beside ? kBesideAppear : kAppear);
    focus_.settle(1.0f);
}

void PinScreen::close() {
    open_ = false;
    full_ = 0.0f;
    if (ask_.beside) {
        // As it was, its dots too, while it goes.
        appear_.retarget(0.0f, kBesideLeave);
        return;
    }
    typed_.clear();
    first_.clear();
}

void PinScreen::reject(const std::string& why) {
    typed_.clear();
    entered_.clear();
    message_ = why;
    shake_ = kShake;
}

void PinScreen::lockFor(float seconds) {
    lockLeft_ = seconds;
    typed_.clear();
}

PinScreen::Outcome PinScreen::add(char digit) {
    if (locked()) { sound::play(sound::Cue::Edge); return Outcome::None; }
    // Typed on, faster than the four were shown: they count now.
    if (const Outcome o = finish(); o != Outcome::None) return o;
    typed_ += digit;
    // The message was about the last attempt; a new digit is a new attempt.
    message_.clear();
    sound::play(sound::Cue::Move);
    // FOUR IN, AND IT GOES BY ITSELF. No OK key: a PIN of a fixed length is
    // finished when it is long enough, which is how a phone does it.
    if (static_cast<int>(typed_.size()) == kLength) full_ = kFull;
    return Outcome::None;
}

PinScreen::Outcome PinScreen::finish() {
    if (full_ <= 0.0f) return Outcome::None;
    full_ = 0.0f;
    if (mode_ == Mode::Check) {
        entered_ = typed_;
        return Outcome::Entered;
    }
    if (first_.empty()) {
        // The title changes to "Enter it again"; see draw.
        first_ = typed_;
        typed_.clear();
        return Outcome::None;
    }
    if (typed_ != first_) {
        first_.clear();
        reject("Those didn't match");
        sound::play(sound::Cue::Edge);
        return Outcome::None;
    }
    entered_ = typed_;
    return Outcome::Entered;
}

PinScreen::Outcome PinScreen::deleteOne() {
    if (typed_.empty() || full_ > 0.0f) return Outcome::None;
    typed_.pop_back();
    sound::play(sound::Cue::Back);
    return Outcome::None;
}

void PinScreen::holdDelete() {
    if (!open_) return;
    deleteHold_.start();
    deleteOne();
}

PinScreen::Outcome PinScreen::typeDigit(char c) {
    if (!open_ || c < '0' || c > '9') return Outcome::None;
    return add(c);
}

// Whether there is a key there: with nothing to go back to, the 0 has the
// bottom row to itself.
bool PinScreen::keyHere(int r, int c) const {
    if (c < 0 || c > 2 || r < 0 || r > 3) return false;
    return r < 3 || c == 1 || ask_.cancel;
}

void PinScreen::focusOn(int r, int c) {
    row_ = r;
    col_ = c;
    focus_.retarget(0.0f, 0.0f);
    focus_.elapsed = 0.0f;
    focus_.retarget(1.0f, design::kFocusDuration);
    sound::play(sound::Cue::Move);
}

PinScreen::Outcome PinScreen::key(Nav n) {
    if (!open_) return Outcome::None;
    auto move = [&](int dr, int dc) {
        const int r = row_ + dr;
        // Down onto a 0 on its own is from any column.
        const int c = r == 3 && !ask_.cancel && dc == 0 ? 1 : col_ + dc;
        // NO WRAPPING. Three columns is short enough to cross, and a pad
        // that wraps puts Delete one press from Cancel.
        if (!keyHere(r, c)) {
            sound::play(sound::Cue::Edge);
            return;
        }
        focusOn(r, c);
    };
    switch (n) {
        case Nav::Up: move(-1, 0); return Outcome::None;
        case Nav::Down: move(1, 0); return Outcome::None;
        case Nav::Left: move(0, -1); return Outcome::None;
        case Nav::Right: move(0, 1); return Outcome::None;
        case Nav::Activate:
            if (isCancel(row_, col_)) {
                sound::play(sound::Cue::Back);
                return Outcome::Cancelled;
            }
            if (isDelete(row_, col_)) return deleteOne();
            return add(kKeys[row_][col_][0]);
        case Nav::Back:
            // B LEAVES, as it does everywhere else. It used to take back a
            // digit first, which only worked while a legend said so; the
            // legend went (MMagTech, 2026-09-24: people know A and B) and the
            // Delete key on the pad is how a digit comes back. With nothing
            // to go back to there is no such key, and this is.
            if (!ask_.cancel) {
                if (typed_.empty()) sound::play(sound::Cue::Edge);
                return deleteOne();
            }
            sound::play(sound::Cue::Back);
            return Outcome::Cancelled;
    }
    return Outcome::None;
}

PinScreen::Outcome PinScreen::tick(float dt) {
    if (!open_) deleteHold_.stop();
    if (deleteHold_.due(dt)) deleteOne();
    if (wait_ > 0.0f) wait_ -= dt;
    else appear_.tick(dt);
    focus_.tick(dt);
    shake_ = std::max(0.0f, shake_ - dt);
    if (lockLeft_ > 0.0f) {
        lockLeft_ = std::max(0.0f, lockLeft_ - dt);
        if (lockLeft_ <= 0.0f) message_.clear();
    }
    if (full_ <= 0.0f || full_ > dt) {
        full_ = std::max(0.0f, full_ - dt);
        return Outcome::None;
    }
    return finish();
}

std::string PinScreen::titleNow() const {
    return mode_ == Mode::Choose && !first_.empty() ? "Enter it again" : ask_.title;
}

std::string PinScreen::messageNow() const {
    if (!locked()) return message_;
    const int s = static_cast<int>(std::ceil(lockLeft_));
    return "Try again in " + std::to_string(s) + (s == 1 ? " second" : " seconds");
}

float PinScreen::shakeX() const {
    const float t = kShake - shake_;
    return shake_ > 0.0f ? std::sin(t * 50.0f) * 18.0f * (shake_ / kShake) : 0.0f;
}

void PinScreen::focusOn(int key) {
    if (!open_ || key < 0 || key > 11) return;
    if (row_ != key / 3 || col_ != key % 3) {
        row_ = key / 3;
        col_ = key % 3;
        focus_.retarget(0.0f, 0.0f);
        focus_.elapsed = 0.0f;
        focus_.retarget(1.0f, design::kFocusDuration);
    }
}

void PinScreen::draw(Ctx& c) {
    taps_.clear();   // FORK (handheld): only the keys drawn this frame can be tapped
    if (!open_) return;
    const float a = appear_.value();
    const float W = ui::kCanvasWidth, H = ui::kCanvasHeight;
    const float sc = c.sc;
    using ui::TextStyle;

    const std::string& detail = ask_.detail;
    const std::string title = titleNow();
    const std::string msg = messageNow();

    // ---- Measure, so the panel can be centred before anything is drawn ----
    // The gap, the corners and the growth are the keyboard's.
    const Pad pad{150.0f, 88.0f, 12.0f, 16.0f, 1.06f, false};
    const float padW = pad.keyW * 3 + pad.gap * 2;
    const float padH = pad.keyH * 4 + pad.gap * 3;
    float innerW = padW;
    innerW = std::max(innerW, c.text.measure(title, TextStyle::Title2, sc));
    if (!detail.empty())
        innerW = std::max(innerW, c.text.measure(detail, TextStyle::Callout, sc));
    const float panelW = std::min(kPanelMaxW, innerW + kPanelPad * 2);
    const float textMax = panelW - kPanelPad * 2;

    const float titleH = c.text.lineHeight(TextStyle::Title2, sc);
    const float lineH = c.text.lineHeight(TextStyle::Callout, sc);
    const float detailH = detail.empty() ? 0.0f : 8.0f + lineH;
    const float dotsBlock = 32.0f + kDotSize;
    const float msgBlock = 16.0f + lineH;   // kept even when empty, so nothing jumps
    const float panelH = kPanelPad + titleH + detailH + dotsBlock + msgBlock + 16.0f + padH + kPanelPad;
    const float px = (W - panelW) * 0.5f, py = (H - panelH) * 0.5f;

    // ---- The scrim and the glass --------------------------------------
    c.r.setContentAlpha(1.0f);
    c.r.draw(ui::Rect{0, 0, W, H, 0, ui::Color::black(0.55f * a)});
    c.r.setContentAlpha(a);
    // THE PAUSE MENU'S PANEL (design::menuPanel), shared with the question
    // panel so a PIN followed by a question reads as one thing.
    c.r.draw(design::menuPanel(px, py, panelW, panelH, 1.0f));

    auto centred = [&](const std::string& s, float base, TextStyle st, float alpha) {
        const std::string t = c.text.truncate(s, st, sc, textMax);
        const float w = c.text.measure(t, st, sc);
        c.text.draw(c.r, t, (W - w) * 0.5f, base, st, ui::Color::white(alpha), sc);
    };

    float y = py + kPanelPad;
    centred(title, y + c.text.ascent(TextStyle::Title2, sc), TextStyle::Title2, 1.0f);
    y += titleH;
    if (!detail.empty()) {
        centred(detail, y + 8.0f + c.text.ascent(TextStyle::Callout, sc), TextStyle::Callout,
                0.60f);
        y += detailH;
    }

    // The dots: filled for a digit typed, faint for one still to come. The
    // digits themselves are never drawn, because a PIN is typed with the
    // person it keeps out sitting on the same sofa.
    y += 32.0f;
    const float dotsW = kDotSpacing * (kLength - 1);
    for (int i = 0; i < kLength; ++i) {
        const float cx = (W - dotsW) * 0.5f + i * kDotSpacing + shakeX();
        const bool on = i < static_cast<int>(typed_.size());
        c.r.draw(ui::Rect{cx - kDotSize * 0.5f, y, kDotSize, kDotSize, kDotSize * 0.5f,
                          ui::Color::white(on ? 1.0f : 0.25f)});
    }
    y += kDotSize;

    if (!msg.empty())
        centred(msg, y + 16.0f + c.text.ascent(TextStyle::Callout, sc), TextStyle::Callout, 0.85f);
    y += msgBlock + 16.0f;

    // The pad: the keyboard's keys, brighter and a little larger under focus.
    const float f = focus_.value();
    const float padX = (W - padW) * 0.5f;
    for (int r = 0; r < 4; ++r) {
        for (int col = 0; col < 3; ++col) {
            const float x = padX + col * (kKeyW + kKeyGap);
            const float ky = y + r * (kKeyH + kKeyGap);
            const bool focused = (r == row_ && col == col_);
            const float s = focused ? 1.0f + (kKeyFocusScale - 1.0f) * f : 1.0f;
            const float dw = kKeyW * s, dh = kKeyH * s;
            const float dx = x - (dw - kKeyW) * 0.5f, dy = ky - (dh - kKeyH) * 0.5f;
            const float kf = focused ? f : 0.0f;
            c.r.draw(design::menuButton(dx, dy, dw, dh, kKeyRadius * s, kf, 1.0f));
            if (a > 0.5f) taps_.add(r * 3 + col, x, ky, kKeyW, kKeyH);
            const bool action = isCancel(r, col) || isDelete(r, col);
            const TextStyle st = action ? TextStyle::Callout : TextStyle::Title3;
            const std::string label = kKeys[r][col];
            const float lw = c.text.measure(label, st, sc);
            c.text.draw(c.r, label, dx + (dw - lw) * 0.5f,
                        dy + dh * 0.5f + c.text.ascent(st, sc) * 0.5f, st,
                        design::menuLabel(kf, 1.0f), sc);
        }
        c.r.draw(dot);
    }
    std::string said = messageNow();
    if (said.empty() && mode_ == Mode::Choose) said = titleNow();
    if (!said.empty()) {
        said = c.text.truncate(said, TextStyle::Callout, sc, kBesideTextW);
        c.text.draw(c.r, said,
                    kBesideX - c.text.measure(said, TextStyle::Callout, sc) * 0.5f,
                    kBesideDotsY + kDotSize * 0.5f + 32.0f + c.text.ascent(TextStyle::Callout, sc),
                    TextStyle::Callout, ui::Color::white(0.85f), sc);
    }
    const Pad pad{170.0f, 120.0f, 18.0f, 20.0f, 1.07f, true};
    drawKeys(c, pad, kBesideKeysX + kBesideSlide * (1.0f - a), kBesideKeysY);
}

void PinScreen::drawKeys(Ctx& c, const Pad& p, float x, float y) {
    const float sc = c.sc;
    // The one with focus last, over its neighbours.
    for (int i = 0; i <= 12; ++i) {
        const int r = i < 12 ? i / 3 : row_, col = i < 12 ? i % 3 : col_;
        const bool focused = i == 12;
        if (!keyHere(r, col) || (!focused && r == row_ && col == col_)) continue;
        // A KEY SNAPS rather than fading out, as the keyboard's do: you
        // hop around a pad quickly, and a key still half lit reads as
        // where you are (MMagTech, 2026-12-04).
        const float f = focused ? focus_.value() : 0.0f;
        const float s = 1.0f + (p.focusScale - 1.0f) * f;
        const float dw = p.keyW * s, dh = p.keyH * s;
        const float dx = x + col * (p.keyW + p.gap) - (dw - p.keyW) * 0.5f;
        const float dy = y + r * (p.keyH + p.gap) - (dh - p.keyH) * 0.5f;
        ui::Rect key = design::menuButton(dx, dy, dw, dh, p.radius * s, f, 1.0f);
        ui::Color ink = design::menuLabel(f, 1.0f);
        if (p.white) {
            // 10% at rest and 94% lit, as they are seen: a shape's alpha counts
            // twice (ui.cpp, fillExact).
            key = ui::Rect{dx, dy, dw, dh, p.radius * s, ui::Color::white(0.32f + 0.65f * f)};
            key.shadowBlur = design::kFocusShadowBlur * f;
            key.shadowOffsetY = design::kFocusShadowOffsetY * f;
            key.shadowColor = ui::Color::black(0.40f * f);
            const float dark = 1.0f - 0.88f * f;
            ink = ui::Color{dark, dark, dark, 0.88f + 0.12f * f};
        }
        c.r.draw(key);
        const char* label = kKeys[r][col];
        const ui::TextStyle st = isCancel(r, col) || isDelete(r, col) ? ui::TextStyle::Callout
                                                                      : ui::TextStyle::Title3;
        const float lw = c.text.measure(label, st, sc);
        c.text.draw(c.r, label, dx + (dw - lw) * 0.5f,
                    dy + dh * 0.5f + c.text.ascent(st, sc) * 0.5f, st, ink, sc);
    }
}

}  // namespace screens
