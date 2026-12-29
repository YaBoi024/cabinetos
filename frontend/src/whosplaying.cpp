#include "whosplaying.h"

#include <algorithm>
#include <utility>

#include "look.h"
#include "panels.h"
#include "pin.h"
#include "screenparts.h"
#include "sound.h"

namespace whosplaying {

Ask ask(int names, bool pinSet, bool gameUp) {
    if (gameUp || names <= 0) return Ask::Nothing;
    if (names > 1) return Ask::Names;
    return pinSet ? Ask::Pin : Ask::Nothing;
}

bool cameBack(idle::Level from, idle::Level to) {
    return from == idle::Level::Blank && to != idle::Level::Blank;
}

}  // namespace whosplaying

namespace screens {

namespace {

// Layout, in canvas points. Starting values, to be judged on the television.
constexpr float kDisc = 212.0f;
constexpr float kDiscGap = 98.0f;
constexpr float kDiscFocus = 1.25f;
constexpr float kRing = 8.0f;          // the white edge round a focused picture
constexpr float kRowY = 510.0f;        // the pictures' middle
constexpr float kNameGap = 26.0f;      // under the picture, whatever its size
constexpr float kNameFocus = 1.08f;    // of a Title3
constexpr float kNoticeTop = 750.0f;
// Beside the pad, over its dots.
constexpr float kBesideDisc = 330.0f;
constexpr float kBesideY = 470.0f;
constexpr float kBesideName = 1.32f;
constexpr float kBesideRoom = 780.0f;
constexpr float kBesideSeconds = 0.5f;
constexpr float kOthersSeconds = 0.28f;
constexpr float kLeaveSeconds = 0.45f; // onto Home

}  // namespace

void WhoScreen::open(std::vector<AccountRow> names, int focus, bool alone) {
    names_ = std::move(names);
    slot_ = std::clamp(focus, 0, std::max(0, static_cast<int>(names_.size()) - 1));
    alone_ = alone;
    notice_.clear();
    open_ = true;
    // There at once, always from under something: the start-up screen, a dark
    // screen, or the switch's curtain.
    shown_.smooth = true;
    shown_.settle(1.0f);
    focus_.settle(1.0f);
    left_.reset(slot_);
    beside_.settle(alone ? 1.0f : 0.0f);
    others_.settle(1.0f);
}

void WhoScreen::setBeside(bool on) {
    beside_.retarget(on ? 1.0f : 0.0f, kBesideSeconds);
    others_.retarget(on ? 0.0f : 1.0f, kOthersSeconds);
}

void WhoScreen::leave() {
    open_ = false;
    shown_.retarget(0.0f, kLeaveSeconds);
}

void WhoScreen::close() {
    open_ = false;
    shown_.settle(0.0f);
}

int WhoScreen::chosen() const {
    return names_.empty() ? 0 : names_[static_cast<size_t>(slot_)].id;
}

WhoScreen::Outcome WhoScreen::key(Nav n) {
    if (!open_ || alone_) return Outcome::None;
    const int step = n == Nav::Left ? -1 : n == Nav::Right ? 1 : 0;
    if (n == Nav::Activate) return Outcome::Chosen;
    // Nothing to go back to, and one row: B, Up and Down are the edge.
    if (step == 0 || slot_ + step < 0 || slot_ + step >= static_cast<int>(names_.size())) {
        sound::play(sound::Cue::Edge);
        return Outcome::None;
    }
    slot_ += step;
    focus_.settle(0.0f);
    focus_.retarget(1.0f, design::kFocusDuration);
    sound::play(sound::Cue::Move);
    return Outcome::Moved;
}

void WhoScreen::tick(float dt) {
    shown_.tick(dt);
    focus_.tick(dt);
    left_.track(slot_, dt);
    beside_.tick(dt);
    others_.tick(dt);
}

void WhoScreen::drawName(Ctx& c, size_t i, float a) {
    const int at = static_cast<int>(i);
    const float f = at == slot_ ? focus_.value() : left_.of(at);
    const float t = at == slot_ ? beside_.value() : 0.0f;
    if (at != slot_) a *= others_.value();
    if (a <= 0.001f) return;
    c.r.setContentAlpha(a);

    // THE ROW IS ALWAYS CENTRED, and smaller when it would not fit between the
    // content's own edges.
    const float n = static_cast<float>(names_.size());
    const float full = n * kDisc + (n - 1.0f) * kDiscGap;
    const float fit = std::min(1.0f, (ui::kCanvasWidth - design::kContentInset * 2.0f) / full);
    const float step = (kDisc + kDiscGap) * fit;
    const float rowX = ui::kCanvasWidth * 0.5f + (static_cast<float>(i) - (n - 1.0f) * 0.5f) * step;
    const float rowD = kDisc * fit * (1.0f + (kDiscFocus - 1.0f) * f);
    const auto over = [t](float row, float beside) { return row + (beside - row) * t; };
    const float cx = over(rowX, PinScreen::kBesideX), cy = over(kRowY, kBesideY);
    const float d = over(rowD, kBesideDisc);
    const float x = cx - d * 0.5f, y = cy - d * 0.5f;

    // The highlight is the row's, and goes on the way out of it.
    const float lit = f * (1.0f - t);
    ui::Rect lift{x - kRing * lit, y - kRing * lit, d + kRing * 2 * lit, d + kRing * 2 * lit,
                  d * 0.5f + kRing * lit, ui::Color::white(0.92f * lit)};
    lift.shadowBlur = design::kOverlayPanelShadowBlur;
    lift.shadowOffsetY = design::kOverlayPanelShadowY;
    lift.shadowColor = ui::Color::black(design::kOverlayPanelShadowAlpha * lit);
    if (lit > 0.001f) c.r.draw(lift);
    // A letter goes dark as the disc behind it goes white.
    const float ink = 1.0f - 0.88f * lit;
    const AccountRow& who = names_[i];
    drawFace(c.r, c.text, c.images, c.sc, who.name, who.avatar, x, y, d,
             ui::TextStyle::LargeTitle, ui::Color::white(look::sheen(0.30f) * (1.0f - lit)),
             ui::Color{ink, ink, ink, 0.85f + 0.15f * f}, 1.0f);

    const ui::TextStyle st = ui::TextStyle::Title3;
    const float zoom = over(1.0f + (kNameFocus - 1.0f) * f, kBesideName);
    const std::string name =
        c.text.truncate(who.name, st, c.sc, over(step - 20.0f, kBesideRoom) / zoom);
    c.text.drawZoomed(c.r, name, cx - c.text.measure(name, st, c.sc) * zoom * 0.5f,
                      cy + d * 0.5f + kNameGap + c.text.ascent(st, c.sc) * zoom, st,
                      ui::Color::white(0.62f + 0.38f * f), c.sc, zoom,
                      t > 0.0f ? kBesideName : kNameFocus);
}

void WhoScreen::draw(Ctx& c) {
    if (!visible() || names_.empty()) return;
    const float a = shown_.value();
    c.r.setContentAlpha(1.0f);
    c.r.drawBackdrop(look::backdrop(), a);
    // The one highlighted last: it passes over the others on its way.
    for (size_t i = 0; i < names_.size(); ++i)
        if (static_cast<int>(i) != slot_) drawName(c, i, a);
    drawName(c, static_cast<size_t>(slot_), a);
    if (!notice_.empty()) {
        c.r.setContentAlpha(a * others_.value());
        const ui::TextStyle st = ui::TextStyle::Callout;
        c.text.draw(c.r, notice_, (ui::kCanvasWidth - c.text.measure(notice_, st, c.sc)) * 0.5f,
                    kNoticeTop + c.text.ascent(st, c.sc), st, ui::Color::white(0.85f), c.sc);
    }
    c.r.setContentAlpha(1.0f);
}

}  // namespace screens
