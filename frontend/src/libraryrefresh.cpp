// When Home and the Library ask RomM again, and the App's side of it: the read
// out, its answer put into the live library when nothing is in front of it,
// and Home's highlight kept on what it was on (#730, libraryrefresh.h). And
// the same lists built again from what is in hand as the light guns come and
// go (#575), the Wii Remotes (#781), and RomM's converter (#877):
// followWhatPlaysOnScreen.
// --library-refresh-test is in libraryrefresh_test.cpp.

#include "libraryrefresh.h"

#include <algorithm>
#include <cstdio>
#include <memory>
#include <set>
#include <string>
#include <utility>

#include "app.h"

#include "covertiles.h"
#include "cache.h"
#include "catalog.h"
#include "convert.h"
#include "arcadematch.h"
#include "favorites.h"
#include "kinect.h"
#include "lightgun.h"
#include "players.h"
#include "storage.h"
#include "wiiremote.h"

using namespace design;   // NOLINT: the design system's names (design.h, motion.h, card.h)

namespace libraryrefresh {

bool When::asks(const Moment& m) {
    if (!started_) {
        started_ = true;
        view_ = m.view;
        away_ = m.away;
        pressedAt_ = m.at;
        return false;
    }
    const bool arrived = m.view != view_;
    if (m.pressed) pressedAt_ = m.at;
    // Back with nobody there is for whoever presses next.
    const bool back = away_ && !m.away && m.at - pressedAt_ < kThereSeconds;
    view_ = m.view;
    away_ = m.away;
    return m.view != View::Neither && !m.away && (arrived || m.pressed || back);
}

Place homePlace(Place at, const std::vector<int>& recentWas, const std::vector<int>& favoritesWas,
                const std::vector<int>& recentNow, const std::vector<int>& favoritesNow,
                bool* newResume) {
    auto card = [](const std::vector<int>& recent, const std::vector<int>& favorites, Place p) {
        const std::vector<int>& row = p.row == App::RowRecent ? recent : favorites;
        return p.slot >= 0 && p.slot < static_cast<int>(row.size()) ? row[static_cast<size_t>(p.slot)]
                                                                    : -1;
    };
    const int was = card(recentWas, favoritesWas, at);
    const bool onResume = at.row == App::RowRecent && at.slot == 0 && was >= 0;
    Place to = at;
    if (was < 0) {
        to.row = recentNow.empty() && !favoritesNow.empty() ? App::RowFavorites : App::RowRecent;
        to.slot = 0;
    } else if (recentNow.empty() && favoritesNow.empty()) {
        to = Place{};
    } else {
        if ((to.row == App::RowRecent ? recentNow : favoritesNow).empty())
            to.row = to.row == App::RowRecent ? App::RowFavorites : App::RowRecent;
        const std::vector<int>& row = to.row == App::RowRecent ? recentNow : favoritesNow;
        const auto it = std::find(row.begin(), row.end(), was);
        if (onResume && to.row == App::RowRecent) to.slot = 0;
        else if (to.row == at.row && it != row.end()) to.slot = static_cast<int>(it - row.begin());
        else to.slot = std::clamp(at.slot, 0, std::max(0, static_cast<int>(row.size()) - 1));
    }
    const int now = card(recentNow, favoritesNow, to);
    *newResume = to.row == App::RowRecent && to.slot == 0 && now >= 0 && !(onResume && now == was);
    return to;
}

std::vector<const romm::Game*> recentRow(const std::vector<romm::Game>& recent,
                                         const hiddensystems::List& hidden) {
    std::vector<const romm::Game*> row;
    for (const romm::Game& g : recent) {
        if (row.size() >= kRecentGames) break;
        if (catalog::playable(g) && !hiddensystems::hides(hidden, g.platformSlug)) row.push_back(&g);
    }
    return row;
}

}  // namespace libraryrefresh

// ---- The App's side ------------------------------------------------------
// Members of the App (app.h).

// How long a read's change waits for the covers of games new to Home, which
// come from RomM as it did: in hand, they fade in as pictures.
constexpr double kCoverWaitSeconds = 1.5;

// Once a frame: what happened that asks for a read, the one out, and its
// answer when there is one.
void App::followLibrary() {
    LibraryRefresh& r = libraryRefresh;
    const double now = power::upSeconds();
    const bool inGame = playing || standaloneRun.active();
    libraryrefresh::Moment m;
    m.at = now;
    if (!inGame && !linkUp.picking)
        m.view = here() == Screen::Home      ? libraryrefresh::View::Home
                 : here() == Screen::Library ? libraryrefresh::View::Library
                                             : libraryrefresh::View::Neither;
    m.pressed = idleWatch.lastInput() != r.inputSeen;
    r.inputSeen = idleWatch.lastInput();
    m.away = romm::serverAway() || libFromDrive;
    bool ask = r.when.asks(m);

    if (inGame || switchPendingId || leaving != Leave::None || poweringDown) dropLibraryRead();

    LibraryRead got;
    if (r.out && r.job.take(&got, nullptr, nullptr)) {
        r.out = false;
        if (!r.dropped && got.reached) {
            r.when.ended(now);
            if (got.failed != r.failing) {
                r.failing = got.failed;
                if (!r.failing.empty())
                    std::fprintf(stderr, "[library] not read again: %s\n", r.failing.c_str());
            }
            r.held = std::move(got);
            r.heldAt = now;
        } else if (!r.dropped) {
            // It never reached RomM, and RomM may have answered since.
            ask = ask || (r.askedMeanwhile && !m.away && m.view != libraryrefresh::View::Neither);
        }
        r.dropped = false;
    }
    // An answer nothing could be done with for a minute is an old one, and
    // the next arrival reads again.
    if (r.held && (r.forUser != storage::currentUser().id || libFromDrive ||
                   now - r.heldAt >= libraryrefresh::kBetweenSeconds))
        r.held.reset();
    if (r.held && libraryMayChange() && (newCoversIn(*r.held) || now - r.heldAt >= kCoverWaitSeconds)) {
        takeLibraryRead(std::move(*r.held));
        r.held.reset();
    }

    if (!ask) return;
    if (r.out) r.askedMeanwhile = true;
    else if (!r.held && r.when.rested(now)) startLibraryRead();
}

void App::startLibraryRead() {
    LibraryRefresh& r = libraryRefresh;
    const storage::User who = storage::currentUser();
    if (!rommAddress || !liveClient.haveToken() || !who.hasFolder() || leaving != Leave::None ||
        switchPendingId || poweringDown || linkupSessionOpen() || linkupGallery)
        return;
    LibraryAsk ask = askAgain(lib, who);
    r.forUser = who.id;
    r.hearts = favOwed(who);
    // A GAME LEFT HERE WHOSE TIME RomM HAS is RomM's to list again or not;
    // one still owed, or never sent, is this console's (PlayedHere).
    r.settled.clear();
    for (const auto& [id, p] : lib.playedHere)
        if (p.sent && playtime::owedMs(who, id) == 0) {
            r.settled[id] = p.at;
            std::erase(ask.playedHere, id);
        }
    r.out = true;
    r.dropped = r.askedMeanwhile = false;
    r.stop = false;
    // ITS OWN CLIENT, the live one's sign-in as it is now: stopped alone, and
    // never answering as somebody the console has since become.
    auto client = std::make_shared<romm::Client>();
    client->copySignIn(liveClient);
    client->stopWhen(&r.stop);
    r.job.start([client, ask = std::move(ask), stop = &r.stop](LibraryRead& out, std::string&) {
        out = readLibrary(*client, ask, stop);
        return true;
    });
}

// The read out, and an answer waiting, are for nobody now. Never waits: the
// worker ends by itself, within a second, and its answer is thrown away.
void App::dropLibraryRead() {
    LibraryRefresh& r = libraryRefresh;
    r.held.reset();
    if (!r.out || r.dropped) return;
    r.dropped = true;
    r.stop = true;
    r.when.ended(power::upSeconds());
}

// The whole library has just been read, some other way: the minute starts over.
void App::libraryLoaded() {
    dropLibraryRead();
    for (glide::Glide& g : shelfGlide) g.stop();   // of cards that are no more
    libraryRefresh.when.ended(power::upSeconds());
}

// Whether the library may change on the screen now: nothing of the console's
// is in front of it, no game is starting or running, and LinkUp is not
// choosing one from it or in a session.
bool App::libraryMayChange() {
    return !playing && !standaloneRun.active() && !exitPending && !arriving && !switchPendingId &&
           leaving == Leave::None && !poweringDown && curtain.value() < 0.01f && !overlayOpen &&
           !accountsOpen && !whoScreen.isOpen() && !pinScreen.isOpen() &&
           !choiceScreen.isOpen() && !raList.isOpen() &&
           !downloadsPanel.isOpen() && !padWindowOpen &&
           !(keyboard.isOpen() && here() != Screen::Search) &&
           !(launchJob.playWhenReady && (launchJob.busy() || launchJob.waiting())) &&
           pendingDetail < 0 && pendingDest < 0 && !linkUp.picking && !linkupNextOpen &&
           !linkupSessionOpen();
}

// Whether the covers of the games a read brings are here, or will not come:
// asked for before the row makes room, so none of them shows its colour there.
// Of the games played, only the ones the row will show: the older ones behind
// them (readRecent) hold nothing back, and Home loads theirs once they are in
// (Library::recentNext).
bool App::newCoversIn(const LibraryRead& read) {
    bool in = true;
    auto want = [&](const romm::Game& g) {
        if (g.coverPath.empty() || lib.byRomId.count(g.id)) return;
        // The cover the row will draw (covertiles.h), not the small one.
        const ui::Image& img = images.get(covertiles::tileFor(g.coverPath, g.coverLargePath));
        in = in && (img.ready || img.failed);
    };
    for (const romm::Game* g : libraryrefresh::recentRow(read.recent, lib.hidden)) want(*g);
    for (const romm::Game& g : read.games) want(g);
    return in;
}

void App::takeLibraryRead(LibraryRead read) {
    read.hearts = libraryRefresh.hearts;
    read.settled = libraryRefresh.settled;
    const std::vector<int> recentWas = shelf, favoritesWas = favorites;
    const LibraryChanges changes = putLibrary(lib, std::move(read), storage::currentUser());
    keepHomePlace(recentWas, favoritesWas);
    libraryScreen.refresh(platformTiles, collectionTiles, here() == Screen::Library);
    fillNewCovers();
    std::string said;
    for (const std::string& s : changes.said) said += (said.empty() ? "" : "; ") + s;
    if (!said.empty()) std::fprintf(stderr, "[library] RomM changed: %s\n", said.c_str());
}

unsigned App::whatPlaysNow() {
    return (lightgun::playable() ? 1u : 0u) | (wiiremote::anyPaired() ? 2u : 0u) |
           (wiiremote::anyWithMotionPlus() ? 4u : 0u) | (wiiremote::anyOn() ? 8u : 0u) |
           (wiiremote::anyOnWithMotionPlus() ? 16u : 0u) | (players::streaming() ? 32u : 0u) |
           (convert::on() ? 64u : 0u) |
           (static_cast<unsigned>(cab::kinect::here()) << 7);
}

// WHAT THE CONSOLE SHOWS FOLLOWS WHAT PLAYS HERE: a light-gun game plays while
// a gun is there to play with (#575 rule 8), a Wii game that needs a Remote
// while one is on (#781), a game that needs a Kinect while one is plugged in
// (#890), and a game in a format its emulator cannot open while RomM converts
// it (#877), heard once a minute. Otherwise it is greyed in its grid and in Search,
// and left off Home's rows. As that changes (whatPlaysNow), all of them are
// built again from what is in hand, with no read of RomM: Home's Recent and
// Favorites (showPlayable), the grid open or under a game's page
// (gridOrder), and Search's results; a game's page follows by itself
// (followWhatPlaysOnDetail). Nothing moves under the player: Home's
// highlight stays on its game as after a read (keepHomePlace), and the grid's
// and Search's on theirs. It waits, as a read's answer does, until nothing is
// in front of the library. Once a frame.
void App::followWhatPlaysOnScreen() {
    const unsigned now = whatPlaysNow();
    if (now == listsPlaysSeen || !libraryMayChange()) return;
    const bool there = lightgun::playable();
    listsPlaysSeen = now;
    const std::vector<int> recentWas = shelf, favoritesWas = favorites;
    const bool home = showPlayable(lib);
    if (home) keepHomePlace(recentWas, favoritesWas);
    bool grid = false;
    if (std::find(stack.begin(), stack.end(), Screen::Grid) != stack.end())
        for (auto* v : {&platformTiles, &collectionTiles})
            for (screens::Tile& t : *v)
                if (t.query == gridTileQuery && t.readId == gridReadId && !grid) {
                    gridScreen.reorder(gridOrder(lib, t), cards);
                    grid = true;
                }
    const bool search = !searchShown.query.empty() && searchShown.query == searchTyped;
    if (search) showSearchResults(/*again=*/true);
    std::fprintf(stderr,
                 "[library] what plays changed (a light gun %s, Wii Remote %s, Kinect %s, RomM %s): Home's rows %s "
                 "(Recent %zu, Favorites %zu)%s%s\n",
                 there ? "there" : "not there", wiiremote::anyOn() ? "on" : "off",
                 cab::kinect::here() == cab::kinect::Here::Ready ? "there" : "not there",
                 convert::on() ? "converts" : "does not convert",
                 home ? "changed" : "as they were",
                 shelf.size(), favorites.size(), grid ? ", the grid again" : "",
                 search ? ", Search again" : "");
}

// One of Home's rows glides from what it was to what it is now, each cover
// taking its lift with it: the row's lifts are by place (slotFocus), and the
// games moved. drawHome carries the highlight's on from there.
void App::glideRow(int row, const std::vector<int>& before, const std::vector<int>& now) {
    const float pitch = kShelfCoverWidth + kShelfSpacing;
    auto place = [&](size_t slot) {
        return glide::Point{kContentInset + static_cast<float>(slot) * pitch, 0.0f};
    };
    shelfWas[row].clear();
    std::vector<glide::Point> was, is;
    for (size_t k = 0; k < before.size(); ++k) {
        const float lift = k < slotFocus[row].size() ? slotFocus[row][k].value() : 0.0f;
        shelfWas[row].push_back({before[k], place(k).x, lift});
        was.push_back(place(k));
    }
    std::vector<int> from;
    std::vector<design::Animated> lifts(now.size());
    for (size_t i = 0; i < now.size(); ++i) {
        const auto it = std::find(before.begin(), before.end(), now[i]);
        const size_t k = static_cast<size_t>(it - before.begin());
        from.push_back(it == before.end() ? -1 : static_cast<int>(k));
        is.push_back(place(i));
        if (from.back() >= 0 && k < slotFocus[row].size()) lifts[i] = slotFocus[row][k];
    }
    slotFocus[row] = std::move(lifts);
    slotPress[row].clear();
    shelfGlide[row].start(from, was, is);
}

// Home's highlight and its rows' places, after the rows changed under them
// (homePlace).
void App::keepHomePlace(const std::vector<int>& recentWas, const std::vector<int>& favoritesWas) {
    bool newResume = false;
    const libraryrefresh::Place was{focusRow, focusSlot};
    const libraryrefresh::Place to = libraryrefresh::homePlace(was, recentWas, favoritesWas, shelf,
                                                               favorites, &newResume);
    const float pitch = kShelfCoverWidth + kShelfSpacing;
    for (int row = RowRecent; row <= RowFavorites; ++row) {
        const std::vector<int>& now = row == RowRecent ? shelf : favorites;
        const std::vector<int>& before = row == RowRecent ? recentWas : favoritesWas;
        if (now == before) continue;
        glideRow(row, before, now);
        // A shorter row is not left scrolled past its end.
        const float end = std::max(0.0f, 2.0f * kContentInset + static_cast<float>(now.size()) * pitch -
                                             kShelfSpacing - ui::kCanvasWidth);
        if (shelfScroll[row].to > end) shelfScroll[row].retarget(end, kFocusDuration * 1.6f);
    }
    focusRow = to.row;
    focusSlot = to.slot;
    if (newResume) resumeHeldUntil = clockSeconds() + libraryrefresh::kResumeHoldSeconds;
}
