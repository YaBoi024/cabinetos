#include "choice.h"

#include <cmath>

#include "look.h"
#include "panels.h"
#include "screenparts.h"
#include "sound.h"

#include <algorithm>

namespace screens {

namespace {

// The PIN pad's panel sizes (pin.cpp); the look is design::menuPanel.
constexpr float kPanelPad = 40.0f;
constexpr float kPanelMaxW = 1200.0f;
constexpr float kButtonW = 600.0f;
constexpr float kButtonH = 88.0f;
constexpr float kButtonGap = 12.0f;
constexpr float kButtonRadius = 16.0f;
constexpr float kFocusScale = 1.04f;
constexpr float kAppear = 0.280f;
// Back from a level of the pause menu: its rows out, then the menu's in.
constexpr float kBackFade = 0.400f;
// MORE THAN THIS SCROLLS, for a Wi-Fi list in a crowded building.
constexpr int kMaxVisible = 6;
// The scroll bar's width, Downloads' own (downloads.cpp).
constexpr float kScrollBarW = 6.0f;

}  // namespace

void ChoiceScreen::open(std::string title, std::string detail,
                        std::vector<std::string> options, int focus) {
    open_ = true;
    staysOpen_ = false;
    onlyA_ = false;
    fading_ = false;
    dimHeld_ = false;
    titleChange_ = 10.0f;
    busy_ = false;
    fixedW_ = 0.0f;
    panelW_ = panelH_ = 0.0f;
    overMenu_ = false;
    withMenu_ = false;
    fit_ = 0;
    grows_ = false;
    placeholder_.clear();
    stopGlide();
    title_ = std::move(title);
    detail_ = std::move(detail);
    options_ = std::move(options);
    values_.clear();
    disabled_.clear();
    promptBefore_.clear();
    promptButton_.clear();
    promptAfter_.clear();
    stepper_ = -1;
    stepDir_ = 0;
    slot_ = options_.empty() ? 0 : std::clamp(focus, 0, static_cast<int>(options_.size()) - 1);
    top_ = std::max(0, slot_ - (kMaxVisible - 1));
    scrollFresh_ = true;
    appear_.smooth = false;
    appear_.from = appear_.to = 0.0f;
    appear_.elapsed = 0.0f;
    appear_.retarget(1.0f, kAppear);
    focus_.settle(1.0f);
    left_.reset(slot_);
}

int ChoiceScreen::fit() const { return fit_ > 0 ? fit_ : kMaxVisible; }

// WHERE THE LIST IS SCROLLED TO, in answers: top_ eased over the focus's own
// duration, so a list past its window glides a row as focus moves, as
// Settings and the library do. It jumped a whole row at once. Called by the
// draw, after the draw has settled top_ for this frame.
float ChoiceScreen::scrolled() {
    if (scrollFresh_) {
        scrollFresh_ = false;
        scroll_.settle(static_cast<float>(top_));
    } else {
        scroll_.retarget(static_cast<float>(top_), design::kFocusDuration);
    }
    return scroll_.value();
}

// GOING IN, THE MENU'S ROWS GO AT ONCE AS THE LEVEL'S FADE IN. COMING
// BACK, ONE AFTER THE OTHER: the level's rows fade out over the first half
// of `appear_` running back down, then the menu's fade in over the second,
// eased in and out so each half takes as long. The panel under them never
// goes. (A fade across, both at once, did not look right: MMagTech at the
// TV, 2026-10-25.)
float ChoiceScreen::menuRows() const {
    if (!overMenu_) return 1.0f;
    return open_ || withMenu_ ? 0.0f : std::clamp(1.0f - 2.0f * appear_.value(), 0.0f, 1.0f);
}

float ChoiceScreen::levelShown() const {
    return open_ || withMenu_ ? appear_.value()
                              : std::clamp(2.0f * appear_.value() - 1.0f, 0.0f, 1.0f);
}

void ChoiceScreen::close() {
    open_ = false;
    withMenu_ = false;
    if (overMenu_) {
        appear_.smooth = true;
        appear_.retarget(0.0f, kBackFade);
    }
}

void ChoiceScreen::forget() {
    open_ = false;
    overMenu_ = false;
    withMenu_ = false;
    appear_.settle(0.0f);
    stopGlide();
}

void ChoiceScreen::stopGlide() {
    glide_.stop();
    glideNext_ = false;
    sinceDrawn_ = 2;
    drawnY_.clear();
    wasOptions_.clear();
    wasValues_.clear();
    wasSlot_ = -1;
}

std::vector<int> answersFrom(const std::vector<std::string>& wasOptions,
                             const std::vector<std::string>& wasValues,
                             const std::vector<std::string>& options,
                             const std::vector<std::string>& values) {
    using Answer = std::pair<std::string, std::string>;
    auto answers = [](const std::vector<std::string>& o, const std::vector<std::string>& v) {
        std::vector<Answer> out;
        for (size_t i = 0; i < o.size(); ++i) out.push_back({o[i], i < v.size() ? v[i] : ""});
        return out;
    };
    const std::vector<Answer> was = answers(wasOptions, wasValues), now = answers(options, values);
    return glide::follow(was, now, [](const Answer& a, const Answer& b) { return a.first == b.first; },
                         glide::follow(was, now, [](const Answer& a, const Answer& b) { return a == b; }));
}

void ChoiceScreen::replace(std::vector<std::string> options, std::vector<std::string> values,
                           std::string detail, int focus) {
    // Glided only in a panel of its own, drawn as it is now, and only when an
    // answer came, went or changed places: a value alone changes where it is.
    const bool drawn = open_ && !overMenu_ && sinceDrawn_ <= 1;
    const std::vector<int> cameFrom = answersFrom(options_, values_, options, values);
    if (drawn) {
        std::vector<int> from = cameFrom;
        if (glideNext_) {
            // Changed again before the last change was drawn: from what was drawn.
            for (int& k : from)
                k = k >= 0 && k < static_cast<int>(from_.size()) ? from_[static_cast<size_t>(k)] : -1;
            glideNext_ = glide::moved(from, wasOptions_.size());
            from_ = std::move(from);
        } else if (drawnY_.size() == options_.size() && glide::moved(from, options_.size())) {
            wasOptions_ = options_;
            wasValues_ = values_;
            wasDisabled_ = disabled_;
            wasY_ = drawnY_;
            wasFrame_ = drawnFrame_;
            wasBar_ = drawnBar_;
            wasSlot_ = slot_;
            from_ = std::move(from);
            glideNext_ = true;
        }
    }
    const int wasAt = slot_;
    const std::string was = (slot_ >= 0 && slot_ < static_cast<int>(options_.size()))
                                ? options_[slot_] : std::string();
    options_ = std::move(options);
    values_ = std::move(values);
    detail_ = std::move(detail);
    slot_ = 0;
    for (int i = 0; i < static_cast<int>(options_.size()); ++i)
        if (options_[i] == was) slot_ = i;
    if (focus >= 0 && !options_.empty())
        slot_ = std::min(focus, static_cast<int>(options_.size()) - 1);
    // THE HIGHLIGHT EASES to another answer as it does on a move: the one it
    // was on fades as the one it is on now comes, and one that went keeps it
    // as it fades out (wasSlot_).
    const auto before = std::find(cameFrom.begin(), cameFrom.end(), wasAt);
    const int stillAt = before == cameFrom.end() ? -1 : static_cast<int>(before - cameFrom.begin());
    left_.reset(stillAt);
    if (drawn && !options_.empty() && stillAt != slot_) {
        focus_.settle(0.0f);
        focus_.retarget(1.0f, design::kFocusDuration);
    }
    top_ = std::clamp(top_, 0, std::max(0, static_cast<int>(options_.size()) - fit()));
    if (slot_ < top_) top_ = slot_;
    if (slot_ >= top_ + fit()) top_ = slot_ - fit() + 1;
    // Answers that glide start from where they were drawn, so the scroll
    // under them is where it will be; the same ones scroll on as they were.
    if (!drawn || glideNext_) scrollFresh_ = true;
}

void ChoiceScreen::setDisabled(std::vector<bool> disabled) {
    disabled_ = std::move(disabled);
    const int n = static_cast<int>(options_.size());
    if (!isDisabled(slot_)) return;
    for (int i = 0; i < n; ++i) {
        const int j = (slot_ + i) % n;
        if (!isDisabled(j)) {
            slot_ = j;
            break;
        }
    }
    top_ = std::max(0, slot_ - (kMaxVisible - 1));
    scrollFresh_ = true;
}

ChoiceScreen::Outcome ChoiceScreen::key(Nav n) {
    if (!open_ || fading_) return Outcome::None;
    switch (n) {
        case Nav::Up:
        case Nav::Down: {
            // Past any greyed answer: focus never lands on one.
            int next = slot_ + (n == Nav::Down ? 1 : -1);
            while (next >= 0 && next < static_cast<int>(options_.size()) && isDisabled(next))
                next += (n == Nav::Down ? 1 : -1);
            if (next < 0 || next >= static_cast<int>(options_.size())) {
                sound::play(sound::Cue::Edge);
                return Outcome::None;
            }
            slot_ = next;
            if (slot_ < top_) top_ = slot_;
            if (slot_ >= top_ + fit()) top_ = slot_ - fit() + 1;
            focus_.retarget(0.0f, 0.0f);
            focus_.elapsed = 0.0f;
            focus_.retarget(1.0f, design::kFocusDuration);
            sound::play(sound::Cue::Move);
            return Outcome::None;
        }
        case Nav::Left:
        case Nav::Right:
            if (slot_ == stepper_ && (n == Nav::Left ? canLeft_ : canRight_)) {
                stepDir_ = n == Nav::Left ? -1 : 1;
                sound::play(sound::Cue::Move);
                return Outcome::Stepped;
            }
            sound::play(sound::Cue::Edge);
            return Outcome::None;
        case Nav::Activate:
            // A PROMPT THAT NAMES (A) IS ANSWERED BY A: a question with one
            // thing to do says it rather than focusing a lone button nobody
            // moved onto ("Press (A) to insert and restart", #162).
            if (options_.empty() && promptButton_ == "A") {
                slot_ = 0;
                sound::play(sound::Cue::Activate);
                return Outcome::Chosen;
            }
            if (options_.empty() || isDisabled(slot_)) {
                sound::play(sound::Cue::Edge);
                return Outcome::None;
            }
            sound::play(sound::Cue::Activate);
            return Outcome::Chosen;
        case Nav::Back:
            if (busy_ || onlyA_) {
                sound::play(sound::Cue::Edge);
                return Outcome::None;
            }
            sound::play(sound::Cue::Back);
            return Outcome::Cancelled;
    }
    return Outcome::None;
}

void ChoiceScreen::changeTitle(std::string title) {
    titleWas_ = std::move(title_);
    title_ = std::move(title);
    titleChange_ = 0.0f;
}

void ChoiceScreen::tick(float dt) {
    titleChange_ = std::min(titleChange_ + dt, 10.0f);
    appear_.tick(dt);
    focus_.tick(dt);
    scroll_.tick(dt);
    left_.track(slot_, dt);
    glide_.tick(dt);
    if (!glideNext_ && !glide_.going()) {
        wasOptions_.clear();
        wasValues_.clear();
    }
    if (sinceDrawn_ < 2) ++sinceDrawn_;
    if (busy_) spin_ += dt;
}

// A LEVEL OF THE PAUSE MENU IS DRAWN AS THE MENU DRAWS ITS OWN ROWS
// (pausemenu.cpp, drawPauseMenu): the same buttons, sizes, spacing and
// place in the panel, centred, a row with a value written "Name: value",
// a stepper's arrows at the button's ends. So opening it changes the rows'
// words and nothing else. As a list of its own (names left, values right,
// a title), the whole panel rearranged at the switch, and MMagTech at the
// TV found "something off" (2026-10-25).
void ChoiceScreen::drawMenuRows(Ctx& c, float a) {
    using ui::TextStyle;
    const float W = ui::kCanvasWidth, H = ui::kCanvasHeight, sc = c.sc;
    const float px = (W - panelW_) * 0.5f, py = (H - panelH_) * 0.5f;
    const float rowH = design::kOverlayButtonHeight, gap = design::kOverlayButtonGap;
    const int n = static_cast<int>(options_.size());
    // As many rows as the menu's panel holds (its 32 above and below), focus
    // kept in view among them.
    fit_ = std::max(1, static_cast<int>((panelH_ - 64.0f + gap) / (rowH + gap)));
    top_ = std::clamp(top_, 0, std::max(0, n - fit_));
    if (slot_ < top_) top_ = slot_;
    if (slot_ >= top_ + fit_) top_ = slot_ - fit_ + 1;
    const TextStyle st = TextStyle::Title3;
    const float f = focus_.value();
    const float sv = scrolled();
    // Rows sliding past the window's ends are cut at them, a few pixels
    // out so a focused row's growth still shows (achlist.cpp).
    const float listTop = py + 32.0f;
    const float listH = fit_ * (rowH + gap) - gap;
    const bool clip = n > fit_;
    if (clip) c.r.setScissor(0, listTop - 8.0f, W, listH + 16.0f);
    c.r.setContentAlpha(a);
    const int from = std::max(0, static_cast<int>(sv));
    for (int i = from; i < std::min(n, from + fit_ + 1); ++i) {
        const bool on = i == slot_;
        const float fi = on ? f : left_.of(i);
        const float s = 1.0f + fi * (design::kOverlayFocusScale - 1.0f);
        const float bw = (panelW_ - 64.0f) * s, bh = rowH * s;
        const float bx = px + (panelW_ - bw) * 0.5f;
        const float by = listTop + (static_cast<float>(i) - sv) * (rowH + gap) - (bh - rowH) * 0.5f;
        c.r.draw(design::menuButton(bx, by, bw, bh, design::kOverlayButtonRadius, fi, 1.0f));
        if (a > 0.5f && !isDisabled(i))
            taps_.add(i, px + 32.0f, py + 32.0f + static_cast<float>(i - top_) * (rowH + gap), panelW_ - 64.0f, rowH);
        const std::string value =
            i < static_cast<int>(values_.size()) ? values_[i] : std::string();
        const std::string line = value.empty() ? options_[i] : options_[i] + ": " + value;
        const float base = by + (bh - c.text.lineHeight(st, sc)) * 0.5f + c.text.ascent(st, sc);
        const std::string t = c.text.truncate(line, st, sc, bw - 112.0f);
        const float lw = c.text.measure(t, st, sc);
        c.text.draw(c.r, t, bx + (bw - lw) * 0.5f, base, st,
                    design::menuLabel(fi, isDisabled(i) ? 0.35f : 1.0f), sc);
        if (i == stepper_ && fi > 0.0f) {
            const char* back = "\xE2\x80\xB9";
            const char* fwd = "\xE2\x80\xBA";
            const float aw = c.text.measure(fwd, st, sc);
            c.text.draw(c.r, back, bx + 28.0f, base, st,
                        ui::Color::white((canLeft_ ? 0.70f : 0.18f) * fi), sc);
            c.text.draw(c.r, fwd, bx + bw - 28.0f - aw, base, st,
                        ui::Color::white((canRight_ ? 0.70f : 0.18f) * fi), sc);
        }
    }
    if (clip) c.r.clearScissor();
    c.r.setContentAlpha(1.0f);
}

// FORK (handheld): focus put on the answer a finger tapped, as Up and Down would put it.
void ChoiceScreen::focusOn(int i) {
    if (!open_ || fading_ || i < 0 || i >= static_cast<int>(options_.size()) || isDisabled(i)) return;
    if (i != slot_) {
        slot_ = i;
        focus_.retarget(0.0f, 0.0f);
        focus_.elapsed = 0.0f;
        focus_.retarget(1.0f, design::kFocusDuration);
    }
}

void ChoiceScreen::draw(Ctx& c) {
    taps_.clear();   // FORK (handheld): only what is drawn this frame can be tapped
    if (!visible() && !fadingWithMenu()) return;
    using ui::TextStyle;
    if (overMenu_) {
        // It fades in over the menu's panel, and fades with the menu itself.
        drawMenuRows(c, levelShown() * menuFade_);
        return;
    }
    // Closed with the pause menu, it goes as the menu does (closeWithMenu). It vanished at once, and
    // the menu's own rows showed for the rest of the menu's fade.
    const float a = appear_.value() * (withMenu_ ? menuFade_ : 1.0f);
    const float W = ui::kCanvasWidth, H = ui::kCanvasHeight, sc = c.sc;

    // The detail may be more than one line, split at '\n' (Sign out's two).
    std::vector<std::string> lines;
    for (size_t at = 0; !detail_.empty() && at <= detail_.size();) {
        size_t nl = detail_.find('\n', at);
        if (nl == std::string::npos) nl = detail_.size();
        lines.push_back(detail_.substr(at, nl - at));
        at = nl + 1;
    }
    // A LIST GROWS TO ITS LONGEST LINE, name and value, up to the panel's
    // limit, so "Universal Blue ... Image tooling" is not cut to "Unive...".
    // A question keeps its fixed buttons. Found on Credits and licences,
    // 2026-09-25; long Wi-Fi names get the same room.
    const bool list = !values_.empty();
    float rowW = kButtonW;
    if (list) {
        for (size_t i = 0; i < options_.size(); ++i) {
            const float vw = i < values_.size() && !values_[i].empty()
                ? c.text.measure(values_[i], TextStyle::Callout, sc) + 24.0f : 0.0f;
            rowW = std::max(rowW, c.text.measure(options_[i], TextStyle::Title3, sc) + vw + 48.0f);
        }
        rowW = std::min(rowW, kPanelMaxW - kPanelPad * 2);
    }
    float innerW = rowW;
    innerW = std::max(innerW, c.text.measure(title_, TextStyle::Title2, sc));
    for (const std::string& l : lines)
        innerW = std::max(innerW, c.text.measure(l, TextStyle::Callout, sc));
    if (fixedW_ > 0.0f) rowW = innerW = std::min(fixedW_, kPanelMaxW - kPanelPad * 2);
    const float panelW = std::min(kPanelMaxW, innerW + kPanelPad * 2);
    const float textMax = panelW - kPanelPad * 2;
    // A panel of a set width takes a long title on two lines rather than cutting it: LinkUp's say a
    // friend's name, and "cabinet_tester ended the session" came out without its last word.
    const auto titleLines = [&](const std::string& s) {
        return fixedW_ > 0.0f ? wrapTwoLines(c.text, s, TextStyle::Title2, sc, textMax) : std::vector<std::string>{s};
    };
    const float titleLine = c.text.lineHeight(TextStyle::Title2, sc);
    const float titleH = titleLine * static_cast<float>(titleLines(title_).size());
    const float lineH = c.text.lineHeight(TextStyle::Callout, sc);
    const float detailH = lines.empty() ? 0.0f : 8.0f + lineH * lines.size();
    const int n = static_cast<int>(options_.size());
    const int shown = grows_ ? std::max(1, std::min(n, kMaxVisible)) : std::min(n, kMaxVisible);
    const bool prompt = n == 0 && !promptButton_.empty();
    // AN ANSWER COMING OR GOING GLIDES (replace): the answers slide and fade,
    // and the panel goes from the size it had to the size it has with them,
    // about its middle, so nothing in it jumps.
    Frame frame{panelW, rowW, kPanelPad + titleH + detailH + 36.0f,
                prompt || busy_ ? kButtonH
                                : shown * kButtonH + std::max(0, shown - 1) * kButtonGap};
    const float sv = scrolled();
    std::vector<glide::Point> at;
    for (int i = 0; i < n; ++i)
        at.push_back({0.0f, (static_cast<float>(i) - sv) * (kButtonH + kButtonGap)});
    // The bar for these answers, before any glide (Bar).
    Bar bar;
    bar.alpha = n > shown && !prompt && !busy_ ? 1.0f : 0.0f;
    bar.height = bar.alpha > 0.0f ? std::max(40.0f, frame.listH * shown / n) : frame.listH;
    bar.top = (frame.listH - bar.height) * std::clamp(sv / std::max(1, n - shown), 0.0f, 1.0f);
    if (glideNext_) {
        glideNext_ = false;
        std::vector<glide::Point> was;
        for (const float wy : wasY_) was.push_back({0.0f, wy});
        glide_.start(from_, was, at);
    }
    if (glide_.going()) {
        const float t = glide_.progress();
        const auto mix = [t](float from, float to) { return from + (to - from) * t; };
        frame = {mix(wasFrame_.panelW, frame.panelW), mix(wasFrame_.rowW, frame.rowW),
                 mix(wasFrame_.listTop, frame.listTop), mix(wasFrame_.listH, frame.listH)};
        bar = {mix(wasBar_.alpha, bar.alpha), mix(wasBar_.top, bar.top),
               mix(wasBar_.height, bar.height)};
    }
    drawnFrame_ = frame;
    drawnBar_ = bar;
    sinceDrawn_ = 0;
    const float listH = frame.listH;
    const float panelH = frame.listTop + listH + kPanelPad;
    const float px = (W - frame.panelW) * 0.5f, py = (H - panelH) * 0.5f;

    c.r.setContentAlpha(1.0f);
    c.r.draw(ui::Rect{0, 0, W, H, 0, ui::Color::black(0.55f * (dimHeld_ && !withMenu_ ? 1.0f : a))});
    c.r.setContentAlpha(a);
    // THE PAUSE MENU'S PANEL (design::menuPanel). The keyboard's black glass
    // was tried first (*"forgotten about"*), then the account panel's frosted
    // glass (*"too frosted or washed out"*). MMagTech, 2026-09-24.
    c.r.draw(design::menuPanel(px, py, frame.panelW, panelH, 1.0f));

    auto centred = [&](const std::string& s, float base, TextStyle st, float alpha) {
        const std::string t = c.text.truncate(s, st, sc, textMax);
        const float w = c.text.measure(t, st, sc);
        c.text.draw(c.r, t, (W - w) * 0.5f, base, st, ui::Color::white(alpha), sc);
    };
    float y = py + kPanelPad;
    // A changed title: the old words go, a moment passes, and the new ones come.
    constexpr float kTitleLeave = 0.45f, kTitleGap = 0.10f, kTitleArrive = 0.45f;
    const auto drawTitle = [&](const std::string& s, float alpha) {
        float base = y + c.text.ascent(TextStyle::Title2, sc);
        for (const std::string& l : titleLines(s)) {
            centred(l, base, TextStyle::Title2, alpha);
            base += titleLine;
        }
    };
    if (titleChange_ < kTitleLeave) drawTitle(titleWas_, 1.0f - design::easeInOut(titleChange_ / kTitleLeave));
    else drawTitle(title_, design::easeInOut((titleChange_ - kTitleLeave - kTitleGap) / kTitleArrive));
    y += titleH;
    for (size_t i = 0; i < lines.size(); ++i)
        centred(lines[i], y + 8.0f + lineH * i + c.text.ascent(TextStyle::Callout, sc),
                TextStyle::Callout, 0.60f);
    y = py + frame.listTop;

    if (prompt) {
        // "Press (B) to cancel": the words, and the button as a white disc
        // with its dark letter on the text's x-height, as Home's empty state
        // draws "Press (A) to open the Library" (screenparts.cpp, drawPressPrompt).
        const TextStyle st = TextStyle::Title3;
        const float gap = 16.0f;
        const float badge = c.text.lineHeight(st, sc) * 0.95f;
        const float w1 = c.text.measure(promptBefore_, st, sc);
        const float w2 = c.text.measure(promptAfter_, st, sc);
        const float base = y + kButtonH * 0.5f + c.text.ascent(st, sc) * 0.40f;
        float x = (W - (w1 + gap + badge + gap + w2)) * 0.5f;
        c.text.draw(c.r, promptBefore_, x, base, st, ui::Color::white(0.92f), sc);
        x += w1 + gap;
        const float capMid = base - c.text.ascent(st, sc) * 0.36f;
        c.r.draw(ui::Rect{x, capMid - badge * 0.5f, badge, badge, badge * 0.5f,
                          ui::Color::white(0.95f)});
        const float bw = c.text.measure(promptButton_, st, sc);
        c.text.draw(c.r, promptButton_, x + (badge - bw) * 0.5f,
                    capMid + c.text.ascent(st, sc) * 0.36f, st,
                    ui::Color{0.07f, 0.05f, 0.12f, 1.0f}, sc);
        x += badge + gap;
        c.text.draw(c.r, promptAfter_, x, base, st, ui::Color::white(0.92f), sc);
    }
    if (busy_) {
        // EIGHT DOTS IN A RING, the bright one going round once a second and
        // the others fading behind it: moving, so the console is plainly not
        // stuck, with no percentage it could not honestly give.
        constexpr int kDots = 8;
        const float cx = W * 0.5f, cy = y + kButtonH * 0.5f;
        const float ring = kButtonH * 0.32f, dot = kButtonH * 0.11f;
        const float lead = spin_ * kDots;
        for (int i = 0; i < kDots; ++i) {
            const float ang = 6.2831853f * i / kDots - 1.5707963f;
            float behind = std::fmod(lead - i, static_cast<float>(kDots));
            if (behind < 0.0f) behind += kDots;
            const float alpha = 0.18f + 0.77f * (1.0f - behind / kDots);
            const float dx = cx + ring * std::cos(ang) - dot * 0.5f;
            const float dy = cy + ring * std::sin(ang) - dot * 0.5f;
            c.r.draw(ui::Rect{dx, dy, dot, dot, dot * 0.5f, ui::Color::white(alpha)});
        }
    }
    if (n == 0 && !placeholder_.empty())
        centred(placeholder_, y + listH * 0.5f + c.text.ascent(TextStyle::Callout, sc) * 0.4f,
                TextStyle::Callout, 0.45f);
    const float f = focus_.value();
    const float rw = frame.rowW;
    const float bx = (W - rw) * 0.5f;
    // One answer, its top at `rowTop`.
    auto drawAnswer = [&](const std::string& option, const std::string& value, bool greyed,
                          bool on, bool stepper, float rowTop, float alpha, float left,
                          int idx) {
        c.r.setContentAlpha(a * alpha);
        const float ff = on ? f : left;
        const float s = 1.0f + (kFocusScale - 1.0f) * ff;
        const float dw = rw * s, dh = kButtonH * s;
        const float dx = bx - (dw - rw) * 0.5f, dy = rowTop - (dh - kButtonH) * 0.5f;
        const float bf = ff;
        c.r.draw(design::menuButton(dx, dy, dw, dh, kButtonRadius * s, bf, 1.0f));
        if (a > 0.5f && !greyed) taps_.add(idx, bx, y, rowW, kButtonH);
        const float base = dy + dh * 0.5f + c.text.ascent(TextStyle::Title3, sc) * 0.40f;
        // A LIST (answers with values) reads left to right, "name ... state",
        // like a Settings row; a plain question keeps its answers centred.
        const float vw = value.empty() ? 0.0f : c.text.measure(value, TextStyle::Callout, sc);
        const float room = rw - 48.0f - (value.empty() ? 0.0f : vw + 24.0f);
        const std::string label = c.text.truncate(option, TextStyle::Title3, sc, room);
        const float lw = c.text.measure(label, TextStyle::Title3, sc);
        const float lx = list ? dx + 24.0f : dx + (dw - lw) * 0.5f;
        const float la = greyed ? 0.35f : 1.0f;
        c.text.draw(c.r, label, lx, base, TextStyle::Title3, design::menuLabel(bf, la), sc);
        if (!value.empty()) {
            float vx = dx + dw - 24.0f - vw;
            // THE STEPPER'S ARROWS, as a Settings choice row draws them: only
            // under focus, dim at an end, the value sliding aside as they
            // fade in and back as they fade out (settings.cpp).
            if (stepper && ff > 0.0f) {
                const char* back = "\xE2\x80\xB9";
                const char* fwd = "\xE2\x80\xBA";
                const float aw = c.text.measure(fwd, TextStyle::Callout, sc);
                vx -= (aw + 14.0f) * ff;
                c.text.draw(c.r, fwd, dx + dw - 24.0f - aw * ff, base, TextStyle::Callout,
                            ui::Color::white((canRight_ ? 0.70f : 0.18f) * ff), sc);
                const float bw = c.text.measure(back, TextStyle::Callout, sc);
                c.text.draw(c.r, back, vx - 14.0f - bw, base, TextStyle::Callout,
                            ui::Color::white((canLeft_ ? 0.70f : 0.18f) * ff), sc);
            }
            c.text.draw(c.r, value, vx, base, TextStyle::Callout,
                        ui::Color::white(0.60f * la), sc);
        }
    };
    auto valueOf = [&](const std::vector<std::string>& values, size_t i) {
        return list && i < values.size() ? values[i] : std::string();
    };
    // Only what shows in the list's window, the answers beyond it scrolled
    // out of view; while they glide, what slides in or out of it shows only
    // as far as it is inside, as a row still arriving shows only as far as
    // the panel has grown.
    auto inView = [&](float top) { return top + kButtonH >= -8.0f && top <= listH + 8.0f; };
    // A list past its window is cut at the window's ends too, for the rows
    // sliding through them as it scrolls.
    const bool clip = grows_ || glide_.going() || n > shown;
    const float clipTop = y - 8.0f, clipBottom = y + listH + 8.0f;
    if (clip) c.r.setScissor(0, clipTop, W, clipBottom - clipTop);
    // AN ANSWER IS WORDS ON THE PANEL, WITH NOTHING UNDER THEM TO HIDE WHAT
    // THEY PASS, so one coming or going shows only where no answer that
    // slides is: uncovered as they slide off its place, covered as they close
    // over it, as a Settings row's glass or a tile hides what it slides over.
    // Words drawn across words read as a fault.
    // `grown`: what a highlighted one stands out above and below its place.
    auto drawUncovered = [&](float top, float grown, const auto& draw) {
        float lo = top - grown, hi = top + kButtonH + grown;
        for (int i = 0; i < n; ++i) {
            const glide::Look m = glide_.look(static_cast<size_t>(i));
            if (m.coming) continue;
            const float s = at[static_cast<size_t>(i)].y + m.dy;
            if (s <= top) lo = std::max(lo, s + kButtonH);
            else hi = std::min(hi, s);
        }
        lo = std::max(y + lo, clipTop);
        hi = std::min(y + hi, clipBottom);
        if (hi <= lo) return;
        c.r.setScissor(0, lo, W, hi - lo);
        draw();
        c.r.setScissor(0, clipTop, W, clipBottom - clipTop);
    };
    // What went fades out where it was; then the answers coming in; then the
    // ones that stay, sliding.
    for (const int k : glide_.leaving()) {
        const size_t w = static_cast<size_t>(k);
        const bool had = k == wasSlot_;
        if (w < wasOptions_.size() && w < wasY_.size() && inView(wasY_[w]))
            drawUncovered(wasY_[w], had ? kButtonH * (kFocusScale - 1.0f) * 0.5f : 0.0f, [&] {
                drawAnswer(wasOptions_[w], valueOf(wasValues_, w),
                           w < wasDisabled_.size() && wasDisabled_[w], false, false, y + wasY_[w],
                           glide_.leavingAlpha(), had ? 1.0f : 0.0f, static_cast<int>(w));
            });
    }
    drawnY_.assign(static_cast<size_t>(n), 0.0f);
    for (int pass = 0; pass < 2; ++pass)
        for (int i = 0; i < n; ++i) {
            const glide::Look moving = glide_.look(static_cast<size_t>(i));
            if (pass != (moving.coming ? 0 : 1)) continue;
            const float top = at[static_cast<size_t>(i)].y + moving.dy;
            drawnY_[static_cast<size_t>(i)] = top;
            if (!inView(top)) continue;
            auto draw = [&] {
                drawAnswer(options_[static_cast<size_t>(i)], valueOf(values_, static_cast<size_t>(i)),
                           isDisabled(i), i == slot_, i == stepper_, y + top, moving.alpha,
                           left_.of(i), i);
            };
            if (moving.coming) drawUncovered(top, 0.0f, draw);
            else draw();
        }
    if (clip) c.r.clearScissor();
    if (bar.alpha > 0.0f) {
        // In the panel's margin, clear of a focused row, which grows.
        c.r.setContentAlpha(a * bar.alpha);
        const float tx = px + frame.panelW - kPanelPad * 0.35f - kScrollBarW * 0.5f;
        c.r.draw(ui::Rect{tx, y, kScrollBarW, listH, kScrollBarW * 0.5f,
                          ui::Color::white(look::sheen(0.14f))});
        c.r.draw(ui::Rect{tx, y + bar.top, kScrollBarW, bar.height, kScrollBarW * 0.5f,
                          ui::Color::white(0.75f)});
    }
    c.r.setContentAlpha(1.0f);
}

}  // namespace screens
