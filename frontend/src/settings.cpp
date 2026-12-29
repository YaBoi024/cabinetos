#include "settings.h"
#include "choice.h"
#include "look.h"
#include "qr.h"
#include "wikiqr.h"
#include "wikiqrview.h"

#include "sound.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace screens {

using Kind = SettingsRow::Kind;

namespace {

// The right side cross-fading to a different category. Quicker than the
// design system's 220 ms segmented choice, because this happens once per step
// down the list. A starting value.
constexpr float kPaneChange = 0.150f;

// The one arrow the product already uses for "this opens something": the
// shelf headings on Home carry it.
constexpr const char* kChevron = "\xE2\x80\xBA";
// Its mirror, for a choice row's "left moves it this way".
constexpr const char* kChevronBack = "\xE2\x80\xB9";

// A choice row's arrows: bright where left or right still goes somewhere,
// faint at the end it cannot pass. Starting values.
constexpr float kChoiceArrowOn = 0.70f;
constexpr float kChoiceArrowOff = 0.18f;
constexpr float kChoiceArrowGap = 14.0f;

float rowHeight(Ctx& c, const SettingsRow& row) {
    float h = design::kRowPadY * 2.0f + c.text.lineHeight(ui::TextStyle::Title3, c.sc);
    if (!row.detail.empty())
        h += design::kSettingsDetailGap + c.text.lineHeight(ui::TextStyle::Callout, c.sc);
    return h;
}

// Where the rows start, left edge and width. The list's capsules are pulled
// back by their own padding so their LABELS sit on the product's one margin,
// the same rule the bar and the switcher follow; the rows start a gap to the
// right of the list's capsules.

}  // namespace

std::vector<int> rowsFrom(const std::vector<SettingsRow>& was, const std::vector<SettingsRow>& now) {
    return glide::follow(was, now, [](const SettingsRow& a, const SettingsRow& b) {
        return a.id != 0 || b.id != 0 ? a.id == b.id : a.title == b.title;
    });
}

void SettingsScreen::setCategories(std::vector<SettingsCategory> cats) {
    const int id = focusable(cat_, row_) ? cats_[cat_].rows[row_].id : 0;
    // Glided only in the category open, while it is the one open, and only
    // from rows on screen as they are now: a change made while another
    // screen covered this one is there when it shows again.
    if (cat_ >= 0 && cat_ < static_cast<int>(cats_.size()) &&
        cat_ < static_cast<int>(cats.size()) && cats[cat_].name == cats_[cat_].name) {
        std::vector<int> from = rowsFrom(cats_[cat_].rows, cats[cat_].rows);
        if (glideNext_) {
            // Changed again before the last change was drawn: from what was drawn.
            for (int& k : from)
                k = k >= 0 && k < static_cast<int>(from_.size()) ? from_[static_cast<size_t>(k)] : -1;
            glideNext_ = glide::moved(from, wasRows_.size());
            from_ = std::move(from);
        } else if (sinceDrawn_ <= 1 && drawnY_.size() == cats_[cat_].rows.size() &&
                   glide::moved(from, cats_[cat_].rows.size())) {
            wasRows_ = cats_[cat_].rows;
            wasY_ = drawnY_;
            from_ = std::move(from);
            glideNext_ = true;
        }
    } else {
        stopGlide();
    }
    cats_ = std::move(cats);
    if (cats_.empty()) { cat_ = 0; row_ = -1; return; }
    cat_ = std::clamp(cat_, 0, static_cast<int>(cats_.size()) - 1);
    bool kept = false;
    if (id != 0)
        for (int r = 0; r < static_cast<int>(cats_[cat_].rows.size()); ++r)
            if (cats_[cat_].rows[r].id == id) {
                row_ = r;
                kept = true;
            }
    if (id != 0 && !kept && row_ >= 0) row_ = nearestFocusable(cat_, row_);
    if (row_ >= 0 && !focusable(cat_, row_)) row_ = firstFocusable(cat_);
}

void SettingsScreen::enter() {
    // Animated every time, for the reason the Library gives: coming back is an
    // arrival too, and a screen that faded in once and cut in after is worse
    // than one that always cut.
    appear_.from = appear_.to = 0.0f;
    appear_.elapsed = 0.0f;
    appear_.retarget(1.0f, 0.280f);
    row_ = -1;
    scroll_.settle(0.0f);
    // Ease-in-out, so the two sets of rows cross at the middle.
    paneChange_.smooth = true;
    paneChange_.settle(1.0f);
    focus_.settle(1.0f);
    stopGlide();
}

void SettingsScreen::stopGlide() {
    glide_.stop();
    glideNext_ = false;
    drawnY_.clear();
    wasRows_.clear();
}

void SettingsScreen::focusCategory(int index, bool intoRows) {
    if (cats_.empty()) return;
    cat_ = std::clamp(index, 0, static_cast<int>(cats_.size()) - 1);
    row_ = intoRows ? firstFocusable(cat_) : -1;
    // Settled, not arriving: a capture should show the resting screen, not a
    // frame part-way through the fade in.
    appear_.settle(1.0f);
    focus_.settle(1.0f);
    paneChange_.settle(1.0f);
    stopGlide();
}

bool SettingsScreen::focusable(int cat, int row) const {
    if (cat < 0 || cat >= static_cast<int>(cats_.size())) return false;
    const auto& rows = cats_[cat].rows;
    if (row < 0 || row >= static_cast<int>(rows.size())) return false;
    return rows[row].kind == Kind::Action || rows[row].kind == Kind::Toggle ||
           rows[row].kind == Kind::Choice || (rows[row].kind == Kind::Info && rows[row].pressable);
}

void SettingsScreen::focusSetting(int id, bool intoRow) {
    for (int c = 0; c < static_cast<int>(cats_.size()); ++c) {
        const auto& rows = cats_[static_cast<size_t>(c)].rows;
        for (int r = 0; r < static_cast<int>(rows.size()); ++r) {
            if (rows[static_cast<size_t>(r)].id != id) continue;
            focusCategory(c, false);
            if (intoRow && focusable(c, r)) row_ = r;
            return;
        }
    }
}

int SettingsScreen::choiceOf(int id) const {
    for (const auto& cat : cats_)
        for (const auto& row : cat.rows)
            if (row.kind == Kind::Choice && row.id == id) return row.choice;
    return -1;
}

int SettingsScreen::firstFocusable(int cat) const {
    if (cat < 0 || cat >= static_cast<int>(cats_.size())) return -1;
    for (int i = 0; i < static_cast<int>(cats_[cat].rows.size()); ++i)
        if (focusable(cat, i)) return i;
    return -1;
}

int SettingsScreen::nearestFocusable(int cat, int row) const {
    if (cat < 0 || cat >= static_cast<int>(cats_.size())) return -1;
    const int n = static_cast<int>(cats_[cat].rows.size());
    for (int i = std::clamp(row, 0, n); i < n; ++i)
        if (focusable(cat, i)) return i;
    for (int i = std::min(row, n) - 1; i >= 0; --i)
        if (focusable(cat, i)) return i;
    return -1;
}

void SettingsScreen::retargetFocus() {
    focus_.retarget(0.0f, 0.0f);
    focus_.elapsed = 0.0f;
    focus_.retarget(1.0f, design::kFocusDuration);
}

void SettingsScreen::setHasFocus(bool on) {
    if (on == hasFocus_) return;
    hasFocus_ = on;
    if (on) retargetFocus();
}

void SettingsScreen::tick(float dt) {
    appear_.tick(dt);
    focus_.tick(dt);
    inList_.retarget(row_ < 0 && hasFocus_ ? 1.0f : 0.0f, design::kFocusDuration);
    inList_.tick(dt);
    if (cat_ != lastCat_) {
        leftRow_ = -1;
        if (lastCat_ >= 0 && row_ < 0) {
            leftCat_ = lastCat_;
            leftCatFade_.from = leftCatFade_.to = 1.0f;
            leftCatFade_.elapsed = leftCatFade_.duration;
            leftCatFade_.retarget(0.0f, design::kFocusDuration);
        }
    } else if (row_ != lastRow_ || hasFocus_ != lastFocus_) {
        if (lastRow_ >= 0 && lastFocus_) {
            leftRow_ = lastRow_;
            leftFade_.from = leftFade_.to = 1.0f;
            leftFade_.elapsed = leftFade_.duration;
            leftFade_.retarget(0.0f, design::kFocusDuration);
        }
    }
    lastCat_ = cat_;
    lastRow_ = row_;
    lastFocus_ = hasFocus_;
    leftFade_.tick(dt);
    leftCatFade_.tick(dt);
    scroll_.tick(dt);
    paneChange_.tick(dt);
    glide_.tick(dt);
    if (!glideNext_ && !glide_.going()) wasRows_.clear();
    if (sinceDrawn_ < 2) ++sinceDrawn_;
}

Result SettingsScreen::key(Nav n) {
    if (cats_.empty()) return n == Nav::Back ? Result{Action::Back, 0} : Result{};
    const int cats = static_cast<int>(cats_.size());

    // ---- In the category list ----
    if (row_ < 0) {
        switch (n) {
            case Nav::Up:
                // Up off the first category is the bar, drawn above this
                // screen and owned by the app.
                if (cat_ == 0) return {Action::FocusBar, 0};
                [[fallthrough]];
            case Nav::Down: {
                const int next = cat_ + (n == Nav::Down ? 1 : -1);
                if (next < 0 || next >= cats) { sound::play(sound::Cue::Edge); return {}; }
                prevCat_ = cat_;
                cat_ = next;
                // THE RIGHT SIDE FOLLOWS AT ONCE. That is the whole reason for
                // this shape: no open, no back, just look.
                paneChange_.retarget(0.0f, 0.0f);
                paneChange_.elapsed = 0.0f;
                paneChange_.retarget(1.0f, kPaneChange);
                scroll_.settle(0.0f);
                stopGlide();
                retargetFocus();
                sound::play(sound::Cue::Move);
                return {};
            }
            case Nav::Right:
            case Nav::Activate: {
                // Into the rows, on the first one that does something. A
                // category with nothing built yet has nowhere to go, and says
                // so with the edge sound rather than moving focus onto a row
                // that would do nothing.
                const int r = firstFocusable(cat_);
                if (r < 0) { sound::play(sound::Cue::Edge); return {}; }
                row_ = r;
                retargetFocus();
                sound::play(sound::Cue::Move);
                return {};
            }
            case Nav::Left:
                sound::play(sound::Cue::Edge);
                return {};
            case Nav::Back:
                return {Action::Back, 0};
        }
        return {};
    }

    // ---- In the rows ----
    auto& rows = cats_[cat_].rows;

    // A CHOICE ROW TAKES LEFT AND RIGHT FOR ITSELF, which is what makes it
    // one row rather than a page: the level changes where you are standing.
    // Back is the way out to the list from it. Nothing here sounds: the app
    // applies the change first, so a sounds row is heard at its new level.
    if (row_ >= 0 && rows[row_].kind == Kind::Choice &&
        (n == Nav::Left || n == Nav::Right || n == Nav::Activate)) {
        SettingsRow& row = rows[row_];
        const int count = static_cast<int>(row.choices.size());
        int next = row.choice + (n == Nav::Left ? -1 : 1);
        // A walks forward and wraps, so the row also works from A alone.
        if (n == Nav::Activate && next >= count) next = 0;
        if (count == 0 || next < 0 || next >= count) {
            sound::play(sound::Cue::Edge);
            return {};
        }
        row.choice = next;
        return {Action::SettingChoice, row.id};
    }

    switch (n) {
        case Nav::Up:
        case Nav::Down: {
            const int d = (n == Nav::Down) ? 1 : -1;
            int next = row_ + d;
            while (next >= 0 && next < static_cast<int>(rows.size()) &&
                   !focusable(cat_, next))
                next += d;
            if (next < 0 || next >= static_cast<int>(rows.size())) {
                sound::play(sound::Cue::Edge);
                return {};
            }
            row_ = next;
            retargetFocus();
            sound::play(sound::Cue::Move);
            return {};
        }
        // LEFT AND BACK BOTH RETURN TO THE LIST, and Back does not leave
        // Settings from here: somebody who walked into a category and pressed
        // Back wants the category list, not Home.
        case Nav::Left:
        case Nav::Back:
            row_ = -1;
            retargetFocus();
            sound::play(n == Nav::Back ? sound::Cue::Back : sound::Cue::Move);
            return {};
        case Nav::Right:
            sound::play(sound::Cue::Edge);
            return {};
        case Nav::Activate:
            if (focusable(cat_, row_)) return {Action::Setting, rows[row_].id};
            return {};
    }
    return {};
}

// FORK (handheld): a category is spot 1000 + its place, a row of the open
// category its own place.
constexpr int kCategorySpot = 1000;

bool SettingsScreen::tapAt(float x, float y, Result* out) {
    const int id = taps_.at(x, y);
    if (id < 0) return false;
    if (id >= kCategorySpot) {
        const int next = id - kCategorySpot;
        if (next >= static_cast<int>(cats_.size())) return false;
        if (next != cat_ || row_ >= 0) {
            // As walking onto it with the d-pad does: the rows on the right follow at once.
            if (next != cat_) {
                prevCat_ = cat_;
                cat_ = next;
                paneChange_.retarget(0.0f, 0.0f);
                paneChange_.elapsed = 0.0f;
                paneChange_.retarget(1.0f, kPaneChange);
                scroll_.settle(0.0f);
            }
            row_ = -1;
            retargetFocus();
            sound::play(sound::Cue::Move);
        }
        *out = {};
        return true;
    }
    if (id >= static_cast<int>(cats_[cat_].rows.size()) || !focusable(cat_, id)) {
        *out = {};
        return true;   // on a row, but one that does nothing: taken, not acted on
    }
    row_ = id;
    retargetFocus();
    *out = key(Nav::Activate);
    return true;
}

void SettingsScreen::draw(Ctx&) {
    // Nothing: every surface on this screen is glass, which reads the scene
    // through itself and so has to draw after presentScene. See drawGlass.
}

void SettingsScreen::drawGlass(Ctx& c) {
    taps_.clear();   // FORK (handheld)
    if (cats_.empty()) return;
    const float a = appear_.value();
    c.r.setContentAlpha(a);
    c.r.setScissor(0, design::kScrollClipTop, ui::kCanvasWidth,
                   ui::kCanvasHeight - design::kScrollClipTop);

    const float top = design::kContentTop;
    const float f = focus_.value();

    // ---- The category list ----
    //
    // SELECTION IS NOT FOCUS, and both show at once: the category whose rows
    // are on the right is full white with a quiet ground under it; the one
    // the cursor is on gets the focused tint and grows a little. Walking into
    // the rows leaves the ground, so which category you are in survives focus
    // leaving the list. The two cross-fade as focus walks in and out (inList_),
    // where they used to swap in one frame.
    const float itemH = c.text.lineHeight(ui::TextStyle::Title3, c.sc) +
                        design::kSettingsListPadY * 2.0f;
    float y = top;
    const float inList = inList_.value();
    for (int i = 0; i < static_cast<int>(cats_.size()); ++i) {
        const bool selected = (i == cat_);
        // In the list, the cursor's own grow (f); walking into the rows, the
        // glass eases out with inList rather than with f, which starts again
        // from nothing at every move.
        const bool leaving = i == leftCat_ && !selected && hasFocus_;
        const float ff = leaving                    ? leftCatFade_.value() * inList
                         : !(selected && hasFocus_) ? 0.0f
                         : row_ < 0                 ? f * inList
                                                    : inList;
        const float s = 1.0f + ff * (design::kRowFocusScale - 1.0f);
        const float w0 = design::settingsListWidth();
        const float w = w0 * s, h = itemH * s;
        const float x = design::settingsListX() - (w - w0) * 0.5f;
        const float iy = y - (h - itemH) * 0.5f;
        if (ff > 0.0f)
            c.r.drawGlass(ui::Rect{x, iy, w, h, design::kRowRadius, ui::Color::white(0)},
                          design::kRegularMaterialBlur,
                          ui::Color::white(look::sheen(design::kSettingsFocusTint * ff)));
        if (selected && hasFocus_ && inList < 1.0f)
            c.r.draw(ui::Rect{x, iy, w, h, design::kRowRadius,
                              ui::Color::white(look::sheen(design::kSettingsGroundTint * (1.0f - inList)))});
        // FORK (handheld): a step smaller, and shortened if it must be, when the list is narrow.
        const float nameRoom = design::settingsListWidth() - (design::kContentInset - design::settingsListX()) * 2.0f;
        const ui::TextStyle catStyle =
            c.text.measure(cats_[i].name, ui::TextStyle::Title3, c.sc) <= nameRoom ? ui::TextStyle::Title3 : ui::TextStyle::Callout;
        c.text.draw(c.r, c.text.truncate(cats_[i].name, catStyle, c.sc, nameRoom), design::kContentInset,
                    iy + design::kSettingsListPadY * s +
                        c.text.ascent(ui::TextStyle::Title3, c.sc),
                    catStyle,
                    ui::Color::white(selected ? (row_ < 0 && hasFocus_ ? 0.60f + 0.40f * f : 1.0f)
                                     : leaving  ? 0.60f + 0.40f * leftCatFade_.value()
                                                : 0.60f),
                    c.sc);
        taps_.add(kCategorySpot + i, design::settingsListX(), y, design::settingsListWidth(), itemH,
                  design::kScrollClipTop);
        y += itemH + design::kSettingsListGap;
    }

    // ---- The rows ----
    const auto& rows = cats_[cat_].rows;
    const float px = design::settingsPaneX(), pw = design::settingsPaneW();
    const float gap = design::kDetailRowGap;

    // Scroll to keep the focused row on screen, never past the end.
    float contentH = 0.0f;
    float focusTop = 0.0f, focusBottom = 0.0f;
    for (int i = 0; i < static_cast<int>(rows.size()); ++i) {
        const float h = rowHeight(c, rows[i]);
        if (i == row_) { focusTop = contentH; focusBottom = contentH + h; }
        contentH += h + gap;
    }
    const float room = ui::kCanvasHeight - design::kScreenBottomPad - top;
    const float maxScroll = std::max(0.0f, contentH - gap - room);
    float want = scroll_.to;
    if (row_ >= 0) {
        if (focusBottom - want > room) want = focusBottom - room;
        else if (focusTop - want < 0.0f) want = focusTop;
    }
    want = std::clamp(want, 0.0f, maxScroll);
    if (std::fabs(want - scroll_.to) > 0.5f) scroll_.retarget(want, design::kFocusDuration);

    // One row, its top at `rowTop` on screen.
    auto drawRow = [&](const SettingsRow& row, float rowTop, float alpha, bool focused,
                       float leaving = 0.0f) {
        c.r.setContentAlpha(a * alpha);
        const float rh = rowHeight(c, row);
        const bool on = focused && hasFocus_;
        const float rf = on ? f : leaving;
        const bool dimmed = row.kind == Kind::Disabled;
        const float s = 1.0f + rf * (design::kRowFocusScale - 1.0f);
        const float w = pw * s, h = rh * s;
        const float x = px - (w - pw) * 0.5f;
        const float ry = rowTop - (h - rh) * 0.5f;

        // Treatment 3, the row: a surface that is always there, brighter under
        // focus. A dimmed row keeps a fainter surface so the list still
        // reads as one list.
        c.r.drawGlass(ui::Rect{x, ry, w, h, design::kRowRadius, ui::Color::white(0)},
                      design::kRegularMaterialBlur,
                      ui::Color::white(look::sheen(
                          dimmed ? 0.04f : 0.08f + (design::kSettingsFocusTint - 0.08f) * rf)));

        const float textA = dimmed ? design::kSettingsUnbuiltAlpha : 1.0f;
        const bool chevron = row.kind == Kind::Action;
        const float chevW = chevron
            ? c.text.measure(kChevron, ui::TextStyle::Title3, c.sc) : 0.0f;
        const bool choice = row.kind == Kind::Choice && !row.choices.empty();
        const int pick = choice ? std::clamp(row.choice, 0,
                                             static_cast<int>(row.choices.size()) - 1)
                                : 0;
        const std::string value = choice ? row.choices[pick] : row.value;
        const float valueW = value.empty()
            ? 0.0f : c.text.measure(value, ui::TextStyle::Callout, c.sc);
        float right = x + w - design::kRowPadX;

        // The value and the chevron sit on the TITLE's line, so a row with a
        // detail line under it still reads left to right as "name ... state".
        const float titleBase = ry + design::kRowPadY * s +
                                c.text.ascent(ui::TextStyle::Title3, c.sc);
        if (chevron) {
            right -= chevW;
            c.text.draw(c.r, kChevron, right, titleBase, ui::TextStyle::Title3,
                        ui::Color::white(0.30f), c.sc);
            right -= 16.0f;
        }
        // A CHOICE ROW UNDER FOCUS shows which way it can still go, an arrow
        // either side of the value. Unfocused it reads like any other value,
        // because the arrows only mean something when left and right do.
        // The room the right arrow takes grows and shrinks with the focus, so
        // the value slides aside as the arrow fades in and back as it fades
        // out; taking the whole room at once made the value jump.
        if (choice && rf > 0.0f) {
            const float aw = c.text.measure(kChevron, ui::TextStyle::Callout, c.sc);
            const bool canRight = pick + 1 < static_cast<int>(row.choices.size());
            c.text.draw(c.r, kChevron, right - aw * rf, titleBase, ui::TextStyle::Callout,
                        ui::Color::white((canRight ? kChoiceArrowOn : kChoiceArrowOff) * rf),
                        c.sc);
            right -= (aw + kChoiceArrowGap) * rf;
        }
        if (!value.empty()) {
            right -= valueW;
            c.text.draw(c.r, value, right, titleBase, ui::TextStyle::Callout,
                        ui::Color::white(0.60f), c.sc);
            right -= 24.0f;
        }
        if (choice && rf > 0.0f) {
            const float aw = c.text.measure(kChevronBack, ui::TextStyle::Callout, c.sc);
            c.text.draw(c.r, kChevronBack, right + 24.0f - kChoiceArrowGap - aw, titleBase,
                        ui::TextStyle::Callout,
                        ui::Color::white((pick > 0 ? kChoiceArrowOn : kChoiceArrowOff) * rf),
                        c.sc);
            right -= (aw + kChoiceArrowGap) * rf;
        }

        const float textX = x + design::kRowPadX;
        const float titleMax = std::max(0.0f, right - textX);
        c.text.draw(c.r, c.text.truncate(row.title, ui::TextStyle::Title3, c.sc, titleMax),
                    textX, titleBase, ui::TextStyle::Title3,
                    ui::Color::white((0.92f + 0.08f * rf) * textA), c.sc);
        if (!row.detail.empty()) {
            const float detailBase = ry + design::kRowPadY * s +
                                     c.text.lineHeight(ui::TextStyle::Title3, c.sc) +
                                     design::kSettingsDetailGap +
                                     c.text.ascent(ui::TextStyle::Callout, c.sc);
            const float detailMax = x + w - design::kRowPadX - textX;
            c.text.draw(c.r,
                        c.text.truncate(row.detail, ui::TextStyle::Callout, c.sc, detailMax),
                        textX, detailBase, ui::TextStyle::Callout,
                        ui::Color::white(0.60f * textA), c.sc);
        }
    };
    // A CATEGORY CHANGE CROSS-FADES: the rows that were showing fade out as
    // the new ones fade in, with no movement, because a person runs down this
    // list quickly and anything that slid would be busy. MMagTech asked,
    // 2026-09-24; the old rows used to vanish in one frame. A change to the
    // rows of the category open glides instead (setCategories).
    auto drawRows = [&](const std::vector<SettingsRow>& list, float alpha, int focusRow,
                        float scrollY, bool open) {
        // Where each row is, from the top of what scrolls.
        std::vector<float> at;
        float y = 0.0f;
        for (const SettingsRow& row : list) {
            at.push_back(y);
            y += rowHeight(c, row) + gap;
        }
        if (!open) {
            for (size_t i = 0; i < list.size(); ++i)
                drawRow(list[i], top - scrollY + at[i], alpha, static_cast<int>(i) == focusRow);
            return;
        }
        sinceDrawn_ = 0;
        if (glideNext_) {
            glideNext_ = false;
            std::vector<glide::Point> was, now;
            for (const float wy : wasY_) was.push_back({0.0f, wy});
            for (const float ny : at) now.push_back({0.0f, ny});
            glide_.start(from_, was, now);
        }
        // What went fades out where it was, under what slides over it; under
        // those, the rows coming in, which the others slide off.
        for (const int k : glide_.leaving())
            if (k < static_cast<int>(wasRows_.size()))
                drawRow(wasRows_[static_cast<size_t>(k)], top - scrollY + wasY_[static_cast<size_t>(k)],
                        alpha * glide_.leavingAlpha(), false);
        drawnY_.assign(list.size(), 0.0f);
        for (int pass = 0; pass < 2; ++pass)
            for (size_t i = 0; i < list.size(); ++i) {
                const glide::Look moving = glide_.look(i);
                if (pass != (moving.coming ? 0 : 1)) continue;
                drawnY_[i] = at[i] + moving.dy;
                const bool left = static_cast<int>(i) == leftRow_ && static_cast<int>(i) != row_;
                drawRow(list[i], top - scrollY + drawnY_[i], alpha * moving.alpha,
                        static_cast<int>(i) == focusRow, left ? leftFade_.value() : 0.0f);
                // FORK (handheld): the drawn place, so the spot and the row stay together.
                taps_.add(static_cast<int>(i), px, top - scrollY + drawnY_[i], pw,
                          rowHeight(c, list[i]), design::kScrollClipTop);
            }
    };
    // A CATEGORY WITH A QR CODE (How to's Wiki): its rows as any other
    // category's (the address is a row's value), then the code centred under
    // them, a clear gap below the last row, as large as reaches the bottom of
    // the category's own item in the list. The card above anchors it and the
    // list's item ends level with it. Alone, at the pane's edge or centred,
    // it floated (MMagTech on the TV, 2026-10-10). Sized from the drawn
    // category's own item, not the focused one's, so a code fading out keeps
    // its size (SETTINGS-16).
    auto drawQr = [&](int ci, float alpha) {
        const SettingsCategory& cat = cats_[ci];
        // THE WIKI'S CODE IS MADE ONCE, with the cabinet in it
        // (tools/make-wiki-qr.py, level H): its address never changes.
        const bool wiki = cat.qr == wikiqr::kUrl;
        if (qrFor_ != cat.qr) {
            std::string err;
            if (wiki) {
                qr_.set(wikiqr::qrCode(wikiqr::Which::Wiki));
            } else {
                qr_.set(qr::encode(cat.qr, &err));
            }
            qrFor_ = cat.qr;
        }
        float below = 0.0f;
        for (const SettingsRow& r : cat.rows) below += rowHeight(c, r) + gap;
        c.r.setContentAlpha(a * alpha);
        const float qy = top + below + 28.0f;
        const float itemBottom = top + ci * (itemH + design::kSettingsListGap) + itemH;
        const float side = std::clamp(itemBottom - qy, 360.0f, std::min(pw, 640.0f));
        const float qx = px + (pw - side) * 0.5f;
        if (qr_.valid()) qr_.draw(c.r, qx, qy, side);
        if (wiki && qr_.valid())
            wikiqr::drawPatch(wikiqr::Which::Wiki, c.r, qx, qy, side, alpha);
    };
    auto drawPane = [&](int ci, float alpha, int focusRow, float scrollY) {
        drawRows(cats_[ci].rows, alpha, focusRow, scrollY, ci == cat_);
        if (!cats_[ci].qr.empty()) drawQr(ci, alpha);
    };
    const float pa = paneChange_.value();
    if (pa < 1.0f && prevCat_ >= 0 && prevCat_ < static_cast<int>(cats_.size()) &&
        prevCat_ != cat_)
        drawPane(prevCat_, 1.0f - pa, -1, 0.0f);
    drawPane(cat_, pa, row_, scroll_.value());
}

// ---- --rows-glide-test ------------------------------------------------------

int rowsGlideTest() {
    int failures = 0;
    auto check = [&](bool ok, const char* what) {
        std::printf("  %s  %s\n", ok ? "ok  " : "FAIL", what);
        if (!ok) ++failures;
    };
    using From = std::vector<int>;

    // ---- Settings: which row is which ----
    auto row = [](int id, const char* title, const char* value = "") {
        return SettingsRow{Kind::Action, id, title, "", value};
    };
    const SettingsRow pads = row(1, "Controllers", "1 connected"), wii = row(2, "Wii controllers", "None"),
                      rumble = row(3, "Rumble"), shortcuts = row(4, "In-game shortcuts"),
                      use = row(5, "Shortcuts use", "Home"), guns = row(6, "Light guns", "1 connected");
    {
        const std::vector<SettingsRow> was = {pads, wii, rumble, shortcuts};
        const From from = rowsFrom(was, {pads, wii, rumble, shortcuts, use});
        check(from == From{0, 1, 2, 3, -1} && glide::moved(from, was.size()),
              "Settings: Shortcuts use coming under its switch is a row that came");
        check(rowsFrom({pads, wii, rumble, shortcuts, use}, was) == From{0, 1, 2, 3},
              "and going, one that went");
        check(rowsFrom(was, {pads, wii, guns, rumble, shortcuts}) == From{0, 1, -1, 2, 3},
              "a row coming between others is a row that came, the rest the same rows");
        SettingsRow two = pads;
        two.value = "2 connected";
        check(!glide::moved(rowsFrom(was, {two, wii, rumble, shortcuts}), was.size()),
              "a value changing moves nothing");
        SettingsRow off = rumble;
        off.kind = Kind::Disabled;
        check(!glide::moved(rowsFrom(was, {pads, wii, off, shortcuts}), was.size()),
              "nor a row greyed out in its place");
    }
    {
        const SettingsRow mainDrive{Kind::Info, 0, "CabinetOS", "40 GB free", ""};
        const SettingsRow blank{Kind::Disabled, 0, "Internal", "Blank", ""};
        const SettingsRow downloads{Kind::Disabled, 0, "Downloads", "None", ""};
        check(rowsFrom({mainDrive, blank, downloads}, {mainDrive, downloads}) == From{0, 2},
              "rows with no id are told apart by their titles");
    }

    // ---- Settings: what moves ----
    {
        // Rows of one height, a hundred apart from the top of what scrolls.
        auto places = [](size_t n) {
            std::vector<glide::Point> p;
            for (size_t i = 0; i < n; ++i) p.push_back({0.0f, static_cast<float>(i) * 100.0f});
            return p;
        };
        glide::Glide g;
        g.start(rowsFrom({pads, wii, rumble, shortcuts}, {pads, wii, guns, rumble, shortcuts}),
                places(4), places(5));
        check(g.look(0).dy == 0.0f && g.look(1).dy == 0.0f && g.look(0).alpha == 1.0f &&
                  g.look(1).alpha == 1.0f,
              "a row coming: the rows above it never move");
        check(g.look(2).coming && g.look(2).alpha == 0.0f && g.look(2).dy == 0.0f,
              "it fades in at its own place");
        check(g.look(3).dy == -100.0f && g.look(4).dy == -100.0f && !g.look(3).coming,
              "and the rows below slide down from where they were");
        g.tick(design::kGlideDuration * 0.5f);
        check(g.look(0).dy == 0.0f && g.look(3).dy < 0.0f && g.look(3).dy > -100.0f &&
                  g.look(2).alpha > 0.0f && g.look(2).alpha < 1.0f,
              "halfway, the rows above still where they were, the others on their way");
        g.tick(design::kGlideDuration);
        check(!g.going() && g.look(3).dy == 0.0f && g.look(2).alpha == 1.0f, "and then all there");
        g.start(rowsFrom({pads, wii, guns, rumble, shortcuts}, {pads, wii, rumble, shortcuts}),
                places(5), places(4));
        check(g.look(0).dy == 0.0f && g.look(1).dy == 0.0f && g.look(2).dy == 100.0f &&
                  g.look(3).dy == 100.0f && g.leaving() == From{2},
              "a row going fades out where it was, the rows below close up and the ones above stay");
    }

    // ---- A panel: which answer is which ----
    {
        const std::vector<std::string> one = {"Light gun", "Recoil", "Calibrate"};
        const std::vector<std::string> oneValues = {"Player 1", "Off", ""};
        const std::vector<std::string> two = {"Light gun", "Light gun", "Recoil", "Calibrate"};
        const std::vector<std::string> twoValues = {"Player 1", "Player 2", "Off", ""};
        check(answersFrom(one, oneValues, two, twoValues) == From{0, -1, 1, 2},
              "a panel: a second gun is an answer that came under the first");
        check(answersFrom(two, twoValues, {"Light gun", "Recoil", "Calibrate"},
                          {"Player 2", "Off", ""}) == From{1, 2, 3},
              "gun 1 out: the answer that went is gun 1's, though both read Light gun");
        const From pressed = answersFrom(one, oneValues, one, {"\xE2\x80\xA2 Player 1", "On", ""});
        check(pressed == From{0, 1, 2} && !glide::moved(pressed, one.size()),
              "a value changing moves nothing");
        check(answersFrom({"Pad", "Pad", "Add a controller"}, {"Player 1", "Player 2", ""},
                          {"Pad", "Add a controller"}, {"Player 2", ""}) == From{1, 2},
              "of two pads named alike, the one that stayed is the one with its value");
        check(answersFrom({"Home", "Upstairs"}, {"", ""}, {"Home", "Garage", "Upstairs"},
                          {"", "", ""}) == From{0, -1, 1},
              "a network found between two is an answer that came");
    }

    std::printf("%s\n", failures ? "rows glide test: FAILED" : "rows glide test: passed");
    return failures ? 1 : 0;
}

}  // namespace screens
