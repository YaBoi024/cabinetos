// The Library: every system and every collection on the server, as tiles
// under the switcher (LibraryScreen, libraryscreen.h); the switcher's pills
// are drawn by screenparts.cpp (drawPill). Moved out of screens.cpp in the
// restructure (#398).

#include "libraryscreen.h"

#include <algorithm>
#include <cmath>

#include "look.h"
#include "screenparts.h"
#include "sound.h"

namespace screens {

// ---------------------------------------------------------------------------
// The Library
// ---------------------------------------------------------------------------

void LibraryScreen::setPlatformsOnly(bool on) {
    platformsOnly_ = on;
    if (on) tab_ = 0;
}

void LibraryScreen::setSessionLine(std::string line) {
    sessionLine_ = std::move(line);
    // A heading holds no focus, so focus starts on the tiles under it.
    if (!sessionLine_.empty() && row_ == 0) focusTile(rememberedTileSlot_);
}

void LibraryScreen::build(std::vector<Tile> platforms, std::vector<Tile> collections) {
    platforms_ = std::move(platforms);
    collections_ = std::move(collections);
    glideNext_ = false;
    glide_.stop();
    headGlide_.stop();
}

bool sameTile(const Tile& a, const Tile& b) {
    return a.namesFolder || b.namesFolder ? a.namesFolder && b.namesFolder : a.query == b.query;
}

void LibraryScreen::refresh(std::vector<Tile> platforms, std::vector<Tile> collections, bool seen) {
    auto find = [](const std::vector<Tile>& in, const Tile& t) {
        for (size_t i = 0; i < in.size(); ++i)
            if (sameTile(in[i], t)) return static_cast<int>(i);
        return -1;
    };
    const std::vector<Tile>& shown = tab_ == 0 ? platforms_ : collections_;
    const std::vector<Tile>& next = tab_ == 0 ? platforms : collections;
    const int at = row_ > 0 ? slot_ : rememberedTileSlot_;
    int to = -1;
    if (at >= 0 && at < static_cast<int>(shown.size())) to = find(next, shown[static_cast<size_t>(at)]);
    const bool gone = to < 0;
    if (gone) to = std::clamp(at, 0, std::max(0, static_cast<int>(next.size()) - 1));
    for (Tile& t : platforms)
        if (const int i = find(platforms_, t); i >= 0) t.focus = platforms_[static_cast<size_t>(i)].focus;
    for (Tile& t : collections)
        if (const int i = find(collections_, t); i >= 0) t.focus = collections_[static_cast<size_t>(i)].focus;
    // Glided only from a list that was on screen, and only when what is in it
    // or its order changed: a count or a name changes where it is.
    std::vector<int> from;
    bool moved = next.size() != shown.size();
    for (size_t i = 0; i < next.size(); ++i) {
        from.push_back(find(shown, next[i]));
        moved = moved || from.back() != static_cast<int>(i) ||
                next[i].group != shown[static_cast<size_t>(from.back())].group;
    }
    if (seen && moved && drawnTab_ == tab_ && drawn_.tiles.size() == shown.size()) {
        was_ = drawn_;
        from_ = std::move(from);
        wasTiles_ = shown;
        glideNext_ = true;
    }
    platforms_ = std::move(platforms);
    collections_ = std::move(collections);
    auto& tiles = tab_ == 0 ? platforms_ : collections_;
    rememberedTileSlot_ = to;
    if (row_ == 0) return;
    slot_ = to;
    if (tiles.empty()) {
        row_ = 0;
        slot_ = tab_;
        pillFocus_[slot_].retarget(1.0f, design::kFocusDuration);
    } else if (gone) {
        tiles[static_cast<size_t>(slot_)].focus.retarget(1.0f, design::kFocusDuration);
    }
}

void LibraryScreen::learnedTile(const std::string& query, const std::string& detail,
                                const std::string& cover) {
    for (auto* v : {&platforms_, &collections_}) {
        for (Tile& t : *v) {
            if (t.query != query) continue;
            if (!detail.empty()) t.detail = detail;
            // A cover already on the tile is left alone: a collection carries
            // its own from the server and must not be overwritten by whichever
            // game happened to sort first inside it.
            if (t.cover.empty()) t.cover = cover;
            return;
        }
    }
}

void LibraryScreen::enter() {
    // ARRIVING IS ANIMATED EVERY TIME, and it is outside the guard below on
    // purpose: coming back from a platform's grid is an arrival too, and a
    // screen that faded in the first time and cut in afterwards would be worse
    // than one that always cut. 280ms ease-out is the design system's own
    // transition duration.
    appear_.from = appear_.to = 0.0f;
    appear_.elapsed = 0.0f;
    appear_.retarget(1.0f, 0.280f);

    if (entered_) return;    // focus lands here ONLY the first time
    entered_ = true;
    row_ = 0;
    slot_ = 0;
    pillFocus_[0].settle(1.0f);
}

std::string LibraryScreen::focusedCover(ui::ImageCache& images) const {
    const auto& tiles = visible();
    if (tiles.empty()) return {};
    const int i = (row_ == 0) ? 0 : slot_;
    if (i < 0 || i >= static_cast<int>(tiles.size())) return {};
    return coverInHand(images, tiles[i].cover, tiles[i].coverWas);
}

void LibraryScreen::focusTile(int index) {
    auto& tiles = tab_ == 0 ? platforms_ : collections_;
    if (tiles.empty()) return;
    if (row_ == 0) pillFocus_[slot_].settle(0.0f);
    row_ = 1;
    slot_ = std::clamp(index, 0, static_cast<int>(tiles.size()) - 1);
    rememberedTileSlot_ = slot_;
    tiles[slot_].focus.settle(1.0f);
    entered_ = true;
}

int LibraryScreen::columns() const {
    // Adaptive: as many columns of at least the minimum width as fit, then
    // stretched to fill. Four on a 1920 canvas at an 80pt inset.
    const float usable = ui::kCanvasWidth - design::kLibraryInset * 2.0f;
    const int n = static_cast<int>((usable + design::kTileSpacing) /
                                   (design::kTileMinWidth + design::kTileSpacing));
    return std::max(1, n);
}

float LibraryScreen::tileWidth() const {
    const float usable = ui::kCanvasWidth - design::kLibraryInset * 2.0f;
    const int n = columns();
    return (usable - design::kTileSpacing * static_cast<float>(n - 1)) /
           static_cast<float>(n);
}

LibraryScreen::Layout LibraryScreen::layout(float headingH) const {
    Layout L;
    const auto& tiles = visible();
    const int cols = columns();
    const float pitch = design::kTileHeight + design::kTileSpacing;
    float y = 0.0f;
    for (size_t i = 0; i < tiles.size(); ++i) {
        const bool newGroup = i > 0 && tiles[i].group != tiles[i - 1].group;
        const bool newRow = i == 0 || newGroup || L.rowCount.back() == cols;
        if (newRow) {
            if (i > 0) y += pitch;
            const bool headed = (i == 0 || newGroup) && !tiles[i].group.empty();
            if (headed) {
                if (i > 0) y += design::kTileGroupGapAbove;
                L.headings.push_back({y, tiles[i].group});
                y += headingH + design::kTileGroupGapBelow;
            }
            L.rowFirst.push_back(static_cast<int>(i));
            L.rowCount.push_back(0);
            L.rowY.push_back(y);
            L.rowHeaded.push_back(headed);
        }
        L.rowOf.push_back(static_cast<int>(L.rowFirst.size()) - 1);
        L.colOf.push_back(L.rowCount.back()++);
    }
    L.bottom = tiles.empty() ? 0.0f : y + pitch;
    return L;
}

void LibraryScreen::tick(float dt) {
    appear_.tick(dt);
    for (auto& p : pillFocus_) p.tick(dt);
    scroll_.tick(dt);
    glide_.tick(dt);
    headGlide_.tick(dt);
    if (!glideNext_ && !glide_.going()) wasTiles_.clear();
    for (auto& t : platforms_) t.focus.tick(dt);
    for (auto& t : collections_) t.focus.tick(dt);
}

void LibraryScreen::moveFocus(int dx, int dy) {
    auto& tiles = tab_ == 0 ? platforms_ : collections_;
    const int count = static_cast<int>(tiles.size());

    auto leave = [&]() {
        if (row_ == 0) pillFocus_[slot_].retarget(0.0f, design::kFocusDuration);
        else if (slot_ < count) tiles[slot_].focus.retarget(0.0f, design::kFocusDuration);
    };
    auto arrive = [&]() {
        if (row_ == 0) pillFocus_[slot_].retarget(1.0f, design::kFocusDuration);
        else if (slot_ < count) tiles[slot_].focus.retarget(1.0f, design::kFocusDuration);
        // THE SCREENS PLAY THEIR OWN MOVE CUE. The app cannot tell a focus move
        // from a press that did nothing — both come back as Action::None — so
        // the only place that knows a move happened is the place that made it.
        sound::play(sound::Cue::Move);
    };

    if (row_ == 0) {
        if (dx != 0) {
            const int next = std::clamp(slot_ + dx, 0, platformsOnly_ ? 0 : 1);
            if (next == slot_) return;
            leave();
            slot_ = next;
            arrive();
            return;
        }
        if (dy > 0 && count > 0) {
            leave();
            row_ = 1;
            slot_ = std::clamp(rememberedTileSlot_, 0, count - 1);
            arrive();
        }
        return;
    }

    // In the grid, by its rows: a group starts a new one, so a row can be
    // short and the one under it is not `cols` further on.
    const Layout L = layout(0.0f);
    const int r = L.rowOf[static_cast<size_t>(slot_)];
    if (dy < 0 && r == 0) {
        // The session's heading holds no focus: nothing is above the top row.
        if (!sessionLine_.empty()) return;
        // Off the top row and back to the switcher, which is where the person
        // came in. Remembered, so coming back down lands where they left.
        leave();
        rememberedTileSlot_ = slot_;
        row_ = 0;
        // THE SWITCHER HAS TWO PLACES. The third or fourth tile's place, kept
        // here, indexed pillFocus_ past its two and wrote into the grid screen
        // beside this one, and the next grid opened crashed (A9, 2026-10-20).
        // Past the second tile, focus goes to the nearer word, Collections.
        slot_ = std::min(slot_, platformsOnly_ ? 0 : 1);
        arrive();
        return;
    }
    int next = slot_;
    if (dx != 0) {
        // Rows do not wrap. Running off the right of one row and appearing at
        // the left of the next is disorienting with a d-pad, and the reference
        // implementation's grids do not do it.
        const int rowStart = L.rowFirst[static_cast<size_t>(r)];
        const int rowEnd = rowStart + L.rowCount[static_cast<size_t>(r)] - 1;
        next = std::clamp(slot_ + dx, rowStart, rowEnd);
    } else if (dy != 0) {
        const int r2 = r + dy;
        if (r2 < 0 || r2 >= static_cast<int>(L.rowFirst.size())) return;
        // The same column, or the last tile of a shorter row.
        next = L.rowFirst[static_cast<size_t>(r2)] +
               std::min(L.colOf[static_cast<size_t>(slot_)],
                        L.rowCount[static_cast<size_t>(r2)] - 1);
    }
    if (next == slot_) return;
    leave();
    slot_ = next;
    rememberedTileSlot_ = slot_;
    arrive();
}

bool LibraryScreen::jumpGroup(int dir) {
    auto& tiles = tab_ == 0 ? platforms_ : collections_;
    std::vector<int> starts;
    for (size_t i = 0; i < tiles.size(); ++i)
        if (i == 0 || tiles[i].group != tiles[i - 1].group) starts.push_back(static_cast<int>(i));
    // On the switcher, focus is before the first group.
    int at = -1;
    if (row_ > 0)
        for (size_t g = 0; g < starts.size(); ++g)
            if (starts[g] <= slot_) at = static_cast<int>(g);
    int want = at + dir;
    if (dir < 0 && at >= 0 && starts[static_cast<size_t>(at)] < slot_) want = at;
    if (starts.size() < 2 || want < 0 || want >= static_cast<int>(starts.size())) {
        sound::play(sound::Cue::Edge);
        return false;
    }
    if (row_ == 0) pillFocus_[slot_].retarget(0.0f, design::kFocusDuration);
    else tiles[static_cast<size_t>(slot_)].focus.retarget(0.0f, design::kFocusDuration);
    row_ = 1;
    slot_ = starts[static_cast<size_t>(want)];
    rememberedTileSlot_ = slot_;
    tiles[static_cast<size_t>(slot_)].focus.retarget(1.0f, design::kFocusDuration);
    sound::play(sound::Cue::Move);
    return true;
}

Result LibraryScreen::key(Nav n) {
    auto& tiles = tab_ == 0 ? platforms_ : collections_;
    // FORK (phones): after a finger moved the list, the first press puts focus
    // in view and does nothing more (touchscroll.h).
    if (touch_.free && n != Nav::Back) {
        touch_.free = false;
        if (firstInView_ >= 0 && firstInView_ < static_cast<int>(tiles.size()) &&
            !(row_ > 0 && slot_ == firstInView_)) {
            focusOn(1, firstInView_);
            return {};
        }
    }
    switch (n) {
        case Nav::Left:  moveFocus(-1, 0); break;
        case Nav::Right: moveFocus(+1, 0); break;
        // Up out of the switcher is the bar, which is drawn above this screen
        // and belongs to the app rather than to it.
        case Nav::Up:    if (row_ == 0) return {Action::FocusBar, 0};
                         moveFocus(0, -1);
                         break;
        case Nav::Down:  moveFocus(0, +1); break;
        case Nav::Back:  return {Action::Back, 0};
        case Nav::Activate:
            if (row_ == 0) {
                if (slot_ == tab_) { sound::play(sound::Cue::Edge); return {}; }
                sound::play(sound::Cue::Activate);   // #389
                // Changing tab resets the grid position: the remembered slot
                // belonged to a different list and pointing it at this one
                // means nothing.
                tab_ = slot_;
                rememberedTileSlot_ = 0;
                touch_ = TouchScroll{};   // FORK (phones)
                scroll_.retarget(0.0f, design::kFocusDuration);
                return {};
            }
            if (slot_ >= 0 && slot_ < static_cast<int>(tiles.size())) {
                // An unplayable platform is drawn and says why, and does not
                // open. Offering a screen of games that cannot start is the
                // promise this whole catalog exists to avoid breaking.
                if (!tiles[slot_].enterable) { sound::play(sound::Cue::Edge); return {}; }
                return {Action::OpenTile, slot_};
            }
            break;
    }
    return {};
}

// FORK (handheld): a pill is spot 1000 + its place, a tile its own place.
constexpr int kPillSpot = 1000;

void LibraryScreen::focusOn(int row, int slot) {
    auto& tiles = tab_ == 0 ? platforms_ : collections_;
    const int count = static_cast<int>(tiles.size());
    if (row_ == 0) pillFocus_[slot_].retarget(0.0f, design::kFocusDuration);
    else if (slot_ < count) tiles[slot_].focus.retarget(0.0f, design::kFocusDuration);
    row_ = row;
    slot_ = slot;
    if (row_ == 0) {
        pillFocus_[slot_].retarget(1.0f, design::kFocusDuration);
    } else {
        rememberedTileSlot_ = slot_;
        tiles[slot_].focus.retarget(1.0f, design::kFocusDuration);
    }
    sound::play(sound::Cue::Move);
}

bool LibraryScreen::tapAt(float x, float y, Result* out) {
    const int id = taps_.at(x, y);
    if (id < 0) return false;
    const int count = static_cast<int>(visible().size());
    if (id >= kPillSpot) focusOn(0, id - kPillSpot);
    else if (id < count) focusOn(1, id);
    else return false;
    *out = key(Nav::Activate);
    return true;
}

void LibraryScreen::draw(Ctx& c) {
    taps_.clear();
    // Everything this screen draws is multiplied by the arrival. The backdrop
    // underneath is NOT — it belongs to the app and stays put, which is what
    // the content is fading in against.
    c.r.setContentAlpha(appear_.value());
    // Everything below scrolls, so it is clipped to the window under the bar.
    // See design::kScrollClipTop.
    c.r.setScissor(0, design::kScrollClipTop, ui::kCanvasWidth,
                   ui::kCanvasHeight - design::kScrollClipTop);
    const auto& tiles = visible();
    const float tw = tileWidth();
    const float pillH = pillHeight(c.text, c.sc);
    const float gridTop = design::kSwitcherTop + pillH + design::kSwitcherGapBelow;
    const float rowPitch = design::kTileHeight + design::kTileSpacing;
    const float headingH = c.text.lineHeight(ui::TextStyle::Title3, c.sc);
    const Layout L = layout(headingH);

    // Scroll to keep the focused row on screen, and never past the end of the
    // content: pinning the last row to the top leaves half a screen of nothing
    // under it, which reads as the layout having broken.
    const float contentH = gridTop + L.bottom + design::kScreenBottomPad;
    const float maxScroll = std::max(0.0f, contentH - ui::kCanvasHeight);
    float want = 0.0f;
    if (row_ > 0 && slot_ < static_cast<int>(L.rowOf.size())) {
        const int r = L.rowOf[static_cast<size_t>(slot_)];
        // A row under a heading brings its heading on screen with it.
        const float rowTop = gridTop + L.rowY[static_cast<size_t>(r)] -
                             (L.rowHeaded[static_cast<size_t>(r)]
                                  ? headingH + design::kTileGroupGapBelow
                                  : 0.0f);
        const float rowBottom = gridTop + L.rowY[static_cast<size_t>(r)] + design::kTileHeight;
        const float current = scroll_.to;
        if (rowBottom - current > ui::kCanvasHeight - design::kScreenBottomPad)
            want = rowBottom - (ui::kCanvasHeight - design::kScreenBottomPad);
        else if (rowTop - current < gridTop)
            want = std::max(0.0f, rowTop - gridTop);
        else
            want = current;
        want = std::clamp(want, 0.0f, maxScroll);
    }
    // FORK (phones): a finger has the list; focus does not move it.
    touch_.max = maxScroll;
    if (touch_.free) want = std::clamp(touch_.y, 0.0f, maxScroll);
    if (touch_.free) scroll_.settle(want);
    else if (std::fabs(want - scroll_.to) > 0.5f)
        scroll_.retarget(want, design::kFocusDuration);
    const float scroll = scroll_.value();
    firstInView_ = -1;

    if (tiles.empty()) {
        // An honest empty state rather than a blank grid. A library with no
        // collections is ordinary, not broken. Where hiding emptied it
        // (#886) it says so, and on the systems the way back.
        const char* line =
            tab_ == 0 ? (systemsHidden_ ? "All systems are hidden. To bring them back: Settings, System."
                                        : "No systems on this server")
                      : (collectionsHidden_ ? "No collections to show"
                                            : "No collections on this server");
        const float w = c.text.measure(line, ui::TextStyle::Title3, c.sc);
        c.text.draw(c.r, line, (ui::kCanvasWidth - w) * 0.5f, ui::kCanvasHeight * 0.5f,
                    ui::TextStyle::Title3, ui::Color::white(0.60f), c.sc);
        return;
    }

    // Where everything is, whatever it has scrolled to; a list that changed
    // glides there from where it was.
    drawnTab_ = tab_;
    drawn_ = {};
    for (size_t i = 0; i < tiles.size(); ++i)
        drawn_.tiles.push_back({design::kLibraryInset + static_cast<float>(L.colOf[i]) *
                                                            (tw + design::kTileSpacing),
                                gridTop + L.rowY[static_cast<size_t>(L.rowOf[i])]});
    for (const auto& [hy, text] : L.headings) {
        drawn_.heads.push_back({design::kLibraryInset, gridTop + hy});
        drawn_.headings.push_back(text);
    }
    if (glideNext_) {
        glideNext_ = false;
        glide_.start(from_, was_.tiles, drawn_.tiles);
        std::vector<int> headFrom;
        for (const std::string& h : drawn_.headings) {
            const auto it = std::find(was_.headings.begin(), was_.headings.end(), h);
            headFrom.push_back(it == was_.headings.end() ? -1
                                                         : static_cast<int>(it - was_.headings.begin()));
        }
        headGlide_.start(headFrom, was_.heads, drawn_.heads);
    }

    const float whole = c.r.contentAlpha();
    // The groups' headings: Title 3 on the margin, as Home's shelves.
    auto drawHeading = [&](const std::string& text, float top, float alpha) {
        if (top + headingH < 0.0f || top > ui::kCanvasHeight) return;
        c.text.draw(c.r, c.text.truncate(text, ui::TextStyle::Title3, c.sc,
                                         ui::kCanvasWidth - design::kLibraryInset * 2.0f),
                    design::kLibraryInset, top + c.text.ascent(ui::TextStyle::Title3, c.sc),
                    ui::TextStyle::Title3, ui::Color::white(alpha), c.sc);
    };
    for (size_t i = 0; i < drawn_.headings.size(); ++i) {
        const glide::Look moving = headGlide_.look(i);
        drawHeading(drawn_.headings[i], drawn_.heads[i].y + moving.dy - scroll, moving.alpha);
    }
    for (const int k : headGlide_.leaving())
        drawHeading(was_.headings[static_cast<size_t>(k)],
                    was_.heads[static_cast<size_t>(k)].y - scroll, headGlide_.leavingAlpha());

    // One tile, at its place on the screen.
    auto drawTile = [&](const Tile& t, float bx, float by) {
        const float f = t.focus.value();
        const float s = 1.0f + f * (design::kFocusScale - 1.0f);
        const float w = tw * s, h = design::kTileHeight * s;
        const float x = bx - (w - tw) * 0.5f;
        const float y = by - (h - design::kTileHeight) * 0.5f;

        // The tile's ground: the one solid panel colour in the design
        // system. Dimmed when the platform cannot be played, which is the
        // difference a person has to be able to see from a sofa.
        ui::Rect plate{x, y, w, h, design::kTileRadius,
                       t.enterable ? look::surface()
                                   : ui::Color::white(look::sheen(0.06f))};
        // NO RIM: a platform tile is a composite element, art mixed with
        // its own text, and a rectangle drawn round it crosses the text.
        applyArtworkFocus(plate, f, /*rim=*/false);
        c.r.draw(plate);

        // The cover, right-hand side, inset by the tile's padding. A cover
        // thumbnail inside another element takes the 8pt radius.
        const float pad = design::kTilePadding * s;
        // SMALLER THAN THE TILE IS TALL, and the width it gives back goes to
        // the label. A thumbnail filling the full height left 227pt for a
        // name, which is less than "Sega Master" needs at Title 3 — so the
        // artwork was winning an argument against the thing the tile is
        // actually for. A tile with no artwork at all gives the label the
        // whole width, rather than reserving a column for a picture that
        // does not exist: that is the unplayable ones, which have the most
        // to say and had the least room to say it in.
        const float artH = t.cover.empty() ? 0.0f : design::kTileArtHeight * s;
        const float artW = artH * 0.75f;      // 3:4
        const float artX = x + w - pad - artW;
        auto drawArt = [&](const ui::Image& img) {
            // The blurred echo behind everything, so the tile is the art's
            // own colours rather than a flat panel. Clipped to the tile.
            if (img.ready) {
                c.r.drawTextured(x, y, w, h, img.texture, 0, 0, 1, 1,
                                 ui::Color{1, 1, 1, look::artFill(0.35f) * img.fade}, false,
                                 design::kBackdropBlur, x, y, w, h,
                                 design::kTileRadius);
            }
            // Centred against the tile rather than pinned to the padding,
            // now that it no longer spans the full height.
            ui::drawImage(c.r, img, artX, y + (h - artH) * 0.5f, artW, artH,
                          ui::Fit::Fill, t.enterable ? 1.0f : 0.45f, 8.0f);
        };
        if (!t.cover.empty()) {
            const ui::Image& img = c.images.get(t.cover);
            if (const ui::Image* was = coverUnder(c.images, img, t.coverWas)) drawArt(*was);
            drawArt(img);
        }

        // The label, left. Title 3 for the name, Footnote for the count —
        // the ramp's own roles for a tile title and a game count.
        //
        // TWO LINES FOR THE TITLE, for the same reason grid captions get
        // two: one line truncated almost every real name at this width, and
        // here it did worse than look untidy. "Nintendo 64" and "Nintendo
        // DS" both came out as "Nintendo ..." on adjacent tiles, and
        // "Arcade (FinalBurn Neo)" and "Arcade (MAME 2003-Plus)" — the two
        // this console goes to some trouble to tell apart — both came out as
        // "Arcade (...". A tile nobody can identify is not a tile.
        //
        // LAID OUT ONCE, AT THE TILE'S RESTING SIZE, THEN DRAWN AS BIG AS THE
        // TILE IS. The break used to come from the grown width, so a name
        // that took two lines at rest fitted on one partway through focus:
        // "Sega Master System" jumped to one line and the game count under
        // it moved up. Focus makes the same tile bigger, and nothing in it
        // reflows. The words grow with it as one piece (TextRenderer::
        // drawZoomed), sharp at rest and once the tile is up.
        const float restArtW = artW / s;
        const float restTextW = restArtW > 0
            ? tw - design::kTilePadding * 2.0f - restArtW - design::kTileArtGap
            : tw - design::kTilePadding * 2.0f;
        const std::vector<std::string> titleLines =
            wrapTwoLines(c.text, t.title, ui::TextStyle::Title3, c.sc, restTextW);
        const std::string detail =
            c.text.truncate(t.detail, ui::TextStyle::Footnote, c.sc, restTextW);
        const float titleLine = c.text.lineHeight(ui::TextStyle::Title3, c.sc);
        const float labelH = titleLine * static_cast<float>(titleLines.size()) +
                             c.text.lineHeight(ui::TextStyle::Footnote, c.sc);
        // Centred against the artwork rather than pinned to the top, so a
        // one-line tile and a two-line tile both sit square in the row.
        // Resting points down from the tile's top, scaled where drawn.
        float baseline = (design::kTileHeight - labelH) * 0.5f +
                         c.text.ascent(ui::TextStyle::Title3, c.sc);
        for (const std::string& line : titleLines) {
            c.text.drawZoomed(c.r, line, x + pad, y + baseline * s, ui::TextStyle::Title3,
                              ui::Color::white(t.enterable ? 1.0f : 0.60f), c.sc, s,
                              design::kFocusScale);
            baseline += titleLine;
        }
        c.text.drawZoomed(c.r, detail, x + pad, y + baseline * s, ui::TextStyle::Footnote,
                          ui::Color::white(0.60f), c.sc, s, design::kFocusScale);
    };

    // What left the list fades out where it was, under what moves over it.
    for (const int k : glide_.leaving()) {
        c.r.setContentAlpha(whole * glide_.leavingAlpha());
        const glide::Point& p = was_.tiles[static_cast<size_t>(k)];
        drawTile(wasTiles_[static_cast<size_t>(k)], p.x, p.y - scroll);
    }
    // Unfocused first, so a focused tile's shadow lands on top of its
    // neighbours rather than under them; and under those, the ones coming into
    // the list, which the others slide off.
    for (int pass = 0; pass < 3; ++pass) {
        for (size_t i = 0; i < tiles.size(); ++i) {
            const bool isFocused = (row_ > 0 && static_cast<int>(i) == slot_);
            const glide::Look moving = glide_.look(i);
            if (pass != (isFocused ? 2 : moving.coming ? 0 : 1)) continue;
            const float by = drawn_.tiles[i].y + moving.dy - scroll;
            // Cull to what is on screen. A grid is a window onto a list, not a
            // drawing of the list — and the cover cache must not be asked for
            // art that is nowhere near the screen.
            if (by + design::kTileHeight < -rowPitch) continue;
            if (by > ui::kCanvasHeight + rowPitch) break;
            if (by >= gridTop - 1.0f && (firstInView_ < 0 || static_cast<int>(i) < firstInView_))
                firstInView_ = static_cast<int>(i);

            taps_.add(static_cast<int>(i), bx, by, tw, design::kTileHeight,
                      design::kScrollClipTop);

            const Tile& t = tiles[i];
            const float f = t.focus.value();
            const float s = 1.0f + f * (design::kFocusScale - 1.0f);
            const float w = tw * s, h = design::kTileHeight * s;
            const float x = bx - (w - tw) * 0.5f;
            const float y = by - (h - design::kTileHeight) * 0.5f;

            // The tile's ground: the one solid panel colour in the design
            // system. Dimmed when the platform cannot be played, which is the
            // difference a person has to be able to see from a sofa.
            ui::Rect plate{x, y, w, h, design::kTileRadius,
                           t.enterable ? look::surface()
                                       : ui::Color::white(0.06f)};
            // NO RIM: a platform tile is a composite element, art mixed with
            // its own text, and a rectangle drawn round it crosses the text.
            applyArtworkFocus(plate, f, /*rim=*/false);
            c.r.draw(plate);

            // The cover, right-hand side, inset by the tile's padding. A cover
            // thumbnail inside another element takes the 8pt radius.
            const float pad = design::kTilePadding * s;
            // SMALLER THAN THE TILE IS TALL, and the width it gives back goes to
            // the label. A thumbnail filling the full height left 227pt for a
            // name, which is less than "Sega Master" needs at Title 3 — so the
            // artwork was winning an argument against the thing the tile is
            // actually for. A tile with no artwork at all gives the label the
            // whole width, rather than reserving a column for a picture that
            // does not exist: that is the unplayable ones, which have the most
            // to say and had the least room to say it in.
            const float artH = t.cover.empty() ? 0.0f : design::kTileArtHeight * s;
            const float artW = artH * 0.75f;      // 3:4
            const float artX = x + w - pad - artW;
            if (!t.cover.empty()) {
                const ui::Image& img = c.images.get(t.cover);
                // The blurred echo behind everything, so the tile is the art's
                // own colours rather than a flat panel. Clipped to the tile.
                if (img.ready) {
                    c.r.drawTextured(x, y, w, h, img.texture, 0, 0, 1, 1,
                                     ui::Color{1, 1, 1, 0.35f * img.fade}, false,
                                     design::kBackdropBlur, x, y, w, h,
                                     design::kTileRadius);
                }
                // Centred against the tile rather than pinned to the padding,
                // now that it no longer spans the full height.
                ui::drawImage(c.r, img, artX, y + (h - artH) * 0.5f, artW, artH,
                              ui::Fit::Fill, t.enterable ? 1.0f : 0.45f, 8.0f);
            }

            // The label, left. Title 3 for the name, Footnote for the count —
            // the ramp's own roles for a tile title and a game count.
            //
            // TWO LINES FOR THE TITLE, for the same reason grid captions get
            // two: one line truncated almost every real name at this width, and
            // here it did worse than look untidy. "Nintendo 64" and "Nintendo
            // DS" both came out as "Nintendo ..." on adjacent tiles, and
            // "Arcade (FinalBurn Neo)" and "Arcade (MAME 2003-Plus)" — the two
            // this console goes to some trouble to tell apart — both came out as
            // "Arcade (...". A tile nobody can identify is not a tile.
            const float textW = artW > 0 ? (artX - x - pad - design::kTileArtGap)
                                         : (w - pad * 2.0f);
            const std::vector<std::string> titleLines =
                wrapTwoLines(c.text, t.title, ui::TextStyle::Title3, c.sc, textW);
            const float titleH = c.text.lineHeight(ui::TextStyle::Title3, c.sc) *
                                 static_cast<float>(titleLines.size());
            const float labelH = titleH + c.text.lineHeight(ui::TextStyle::Footnote, c.sc);
            // Centred against the artwork rather than pinned to the top, so a
            // one-line tile and a two-line tile both sit square in the row.
            float baseline = y + (h - labelH) * 0.5f +
                             c.text.ascent(ui::TextStyle::Title3, c.sc);
            for (const std::string& line : titleLines) {
                c.text.draw(c.r, line, x + pad, baseline, ui::TextStyle::Title3,
                            ui::Color::white(t.enterable ? 1.0f : 0.60f), c.sc);
                baseline += c.text.lineHeight(ui::TextStyle::Title3, c.sc);
            }
            c.text.draw(c.r, c.text.truncate(t.detail, ui::TextStyle::Footnote, c.sc, textW),
                        x + pad, baseline, ui::TextStyle::Footnote,
                        ui::Color::white(0.60f), c.sc);
        }
    }
    c.r.setContentAlpha(whole);
}

void LibraryScreen::drawGlass(Ctx& c) {
    c.r.setContentAlpha(appear_.value());
    c.r.setScissor(0, design::kScrollClipTop, ui::kCanvasWidth,
                   ui::kCanvasHeight - design::kScrollClipTop);
    // The switcher: Platforms and Collections as capsule pills. It is the only
    // heading this screen gets — the navigation bar already says "Library", and
    // a screen title that repeats the tab is chrome the reference
    // implementation deliberately removed. LinkUp's next game is the one time
    // something else stands here: who the session is with, in the same row, so
    // the tiles stay where they were.
    //
    // IT SCROLLS WITH THE TILES, which is what "a pushed page carries its title
    // as ordinary content at the top of its own SCROLL VIEW, never as system
    // chrome" means. Pinned, it sat over the grid as the grid moved under it,
    // and a tile's name ran behind a pill that was not part of the same surface.
    static const char* kLabels[2] = {"Platforms", "Collections"};
    const float y = design::kSwitcherTop - scroll_.value();
    if (y + pillHeight(c.text, c.sc) < 0.0f) return;
    // OPTICALLY ALIGNED, not box-aligned: the capsule starts a padding-width
    // LEFT of the margin so that "Platforms" begins exactly where the bar's
    // "Library" and the tiles below do. See kContentInset.
    // The TEXT starts on the margin, the same as Home's shelf headings and the
    // bar above. drawPill puts its focus capsule outside that.
    float x = design::kLibraryInset;
    if (!sessionLine_.empty()) {
        const ui::TextStyle st = ui::TextStyle::Title2;
        const float h = pillHeight(c.text, c.sc);
        c.text.draw(c.r, c.text.truncate(sessionLine_, st, c.sc, ui::kCanvasWidth - design::kLibraryInset * 2.0f), x,
                    y + (h - c.text.lineHeight(st, c.sc)) * 0.5f + c.text.ascent(st, c.sc), st,
                    ui::Color::white(1.0f), c.sc);
        return;
    }
    for (int i = 0; i < (platformsOnly_ ? 1 : 2); ++i) {
        const float f = (row_ == 0 && slot_ == i) ? pillFocus_[i].value() : 0.0f;
        taps_.add(kPillSpot + i, x - design::kPillPadX, y, pillWidth(c.text, kLabels[i], c.sc),
                  pillHeight(c.text, c.sc), design::kScrollClipTop);
        drawPill(c, kLabels[i], x, y, tab_ == i, f);
        x += pillWidth(c.text, kLabels[i], c.sc) + design::kPillGap;
    }
}

}  // namespace screens
