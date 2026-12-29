// `--library-refresh-test` (#730, libraryrefresh.h): when a read may start,
// where Home's highlight goes after one, and the lists built again as the
// light guns (#575) and the Wii Remotes (#781) come and go, with no server; and
// Recent kept full as they do (#896), against a stand-in RomM (romm_standin.h).
// Its own file because the cases are twice the length of what they test
// (docs/decisions/2026-12-12-a-test-moves-when-it-crowds-its-file.md).

#include "libraryrefresh.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <set>
#include <string>
#include <utility>

#include "app.h"

#include "arcadematch.h"
#include "cache.h"
#include "catalog.h"
#include "covertiles.h"
#include "favorites.h"
#include "fileio.h"
#include "lightgun.h"
#include "players.h"
#include "romm_standin.h"
#include "storage.h"
#include "timewords.h"
#include "wii.h"
#include "wiiremote.h"
#include "xex.h"

using namespace design;   // NOLINT: the design system's names (design.h, motion.h, card.h)

namespace libraryrefresh {
namespace {

romm::Platform platform(int id, const char* slug, const char* name, int games,
                        const char* updated = "2026-11-01T00:00:00+00:00") {
    romm::Platform p;
    p.id = id;
    p.slug = slug;
    p.fsSlug = std::string(slug) + "-folder" + std::to_string(id);
    p.name = name;
    p.romCount = games;
    p.updatedAt = updated;
    return p;
}

romm::Game game(int id, const char* name, const char* lastPlayed = "", int platformId = 1,
                const char* slug = "nes", const char* system = "NES") {
    romm::Game g;
    g.id = id;
    g.name = name;
    g.fsName = std::string(name) + ".zip";
    g.platformId = platformId;
    g.platformSlug = slug;
    g.platformFsSlug = std::string(slug) + "-folder" + std::to_string(platformId);
    g.platformName = system;
    g.lastPlayed = lastPlayed;
    g.coverPath = "/art/" + std::to_string(id) + "?ts=1";
    g.coverLargePath = g.coverPath + "&big";
    return g;
}

romm::Collection collection(int id, const char* name, int owner, int games, bool smart = false) {
    romm::Collection c;
    c.id = id;
    c.name = name;
    c.userId = owner;
    c.ownerName = owner == 7 ? "me" : "alex";
    c.romCount = games;
    c.smart = smart;
    c.coverPath = "/collection/" + std::to_string(id) + "?ts=1";
    return c;
}

// An answer to a whole read, every part of it there.
LibraryRead everything() {
    LibraryRead r;
    r.whole = true;
    r.reached = true;
    r.me = 7;
    r.gotPlatforms = r.gotCollections = r.gotSmart = r.gotRecent = r.gotFavorites =
        r.gotFavoriteEntries = true;
    return r;
}

// The same, as a read again answers.
LibraryRead again(const LibraryRead& was) {
    LibraryRead r = was;
    r.whole = false;
    r.games.clear();
    return r;
}

std::string titles(const Library& lib, const std::vector<int>& row) {
    std::string out;
    for (const int i : row)
        out += (out.empty() ? "" : ",") + lib.cards[static_cast<size_t>(i)].title;
    return out;
}

std::string tiles(const std::vector<screens::Tile>& list) {
    std::string out;
    for (const screens::Tile& t : list) out += (out.empty() ? "" : ",") + t.title + "=" + t.detail;
    return out;
}

const screens::Tile* tileOf(const std::vector<screens::Tile>& list, const char* title) {
    for (const screens::Tile& t : list)
        if (t.title == title) return &t;
    return nullptr;
}

int cardOf(const Library& lib, int id) {
    const auto it = lib.byRomId.find(id);
    return it == lib.byRomId.end() ? -1 : it->second;
}

// ---- Recent kept full (#896) ----------------------------------------------

// What was played, newest first, a letter a game: `n` NES and `s` SNES, which
// always play; `g` a light-gun game, `w` one that needs a Wii Remote, `k` one
// that needs a Kinect; `j` one on a system this console does not play. The
// first is RomM's game `from`.
std::vector<rommstandin::Rom> played(const std::string& kinds, int from) {
    std::vector<rommstandin::Rom> out;
    for (size_t i = 0; i < kinds.size(); ++i) {
        const int id = from + static_cast<int>(i), hour = 24 * 28 - 1 - static_cast<int>(i);
        char at[40];
        std::snprintf(at, sizeof at, "2026-11-%02dT%02d:00:00+00:00", 1 + hour / 24, hour % 24);
        rommstandin::Rom r{id, 1, std::string(1, kinds[i]) + std::to_string(i), false, at, ""};
        switch (kinds[i]) {
            case 's': r.system = 2; break;
            case 'g': r.system = 3; r.file = "opwolf.zip"; break;
            case 'w': r.system = 4; wii::rememberCode(id, "RSPE"); break;
            case 'k': r.system = 5; cab::xex::rememberKinectTitle(id, "4D5308A4"); break;
            case 'j': r.system = 6; break;
            default: break;
        }
        out.push_back(std::move(r));
    }
    return out;
}

// A row as those letters, and the same games by name.
std::string kindsOf(const Library& lib, const std::vector<int>& row) {
    std::string out;
    for (const int i : row) out += lib.cards[static_cast<size_t>(i)].title.substr(0, 1);
    return out;
}

// Whether every game on `now` that was not on `was` had its cover asked for.
bool coversAhead(const std::vector<int>& was, const std::vector<int>& now,
                 const std::vector<int>& ahead) {
    return std::all_of(now.begin(), now.end(), [&](int i) {
        return std::count(was.begin(), was.end(), i) || std::count(ahead.begin(), ahead.end(), i);
    });
}

template <typename Check>
void recentStaysFull(const Check& check, const storage::User& me) {
    const std::string sixteen(16, 'n');
    rommstandin::StandIn romm;
    romm.systems = {{1, "nes", "NES"}, {2, "snes", "SNES"},      {3, "arcade", "Arcade"},
                    {4, "wii", "Wii"}, {5, "xbox360", "Xbox 360"}, {6, "jaguar", "Jaguar"}};
    romm::Client client;
    std::string err;
    if (!romm.open() || !client.setAddress("http://127.0.0.1:" + std::to_string(romm.port), &err)) {
        check(false, "a stand-in RomM on loopback");
        romm.close();
        return;
    }
    // A LIGHT GUN THAT CAN BE PLUGGED IN, and is nobody's during a stream, as
    // lightgun::playable says. No Kinect and no Remote is here in the test.
    static bool gun;
    gun = false;
    arcadematch::setGunReady([](const char*) { return gun && !players::streaming(); });
    int from = 1000;
    auto load = [&](const std::string& kinds, int failsFrom = -1) {
        romm.roms = played(kinds, from);
        from += 1000;
        romm.recentAsked = 0;
        romm.recentFailsFrom = failsFrom;
        return loadLibrary(client, me);
    };

    {
        const Library lib = load(sixteen + sixteen);
        check(kindsOf(lib, lib.shelf) == sixteen && romm.recentAsked == 1 && lib.recentNext.empty(),
              "the last sixteen all play whatever is plugged in: RomM is asked once, as before");
    }
    {
        Library lib = load("kkkkwwwwggggnnnn" + sixteen);
        check(kindsOf(lib, lib.shelf) == sixteen && romm.recentAsked == 2 &&
                  lib.heroIndex == cardOf(lib, from - 1000 + 12),
              "mostly Kinect, Wii Remote and light-gun games: older ones fill the row to sixteen");
        check(kindsOf(lib, lib.recentAll).substr(0, 16) == "kkkkwwwwggggnnnn",
              "and the ones that wait keep their places");
        const std::vector<int> was = lib.shelf;
        romm.recentAsked = 0;
        const LibraryRead read = readLibrary(client, askAgain(lib, me));
        const std::vector<const romm::Game*> row = recentRow(read.recent, {});
        check(read.recent.size() == 32 && row.size() == 16 && row.front()->name == "n12" &&
                  row.back()->name == "n27",
              "a read waits for the covers the row will show, not for the ones behind them");
        check(putLibrary(lib, read, me).said.empty() && lib.shelf == was && romm.recentAsked == 2,
              "read again, it is as full");
    }
    {
        gun = true;
        Library lib = load("ngknwngnnngnnnnn" + sixteen);
        const std::vector<int> before = lib.shelf, beforeNext = lib.recentNext;
        check(kindsOf(lib, before) == "ngnngnnngnnnnnnn" && romm.recentAsked == 2,
              "with a gun in, its games are in their places");
        romm.recentAsked = 0;
        players::setStreaming(true);
        check(showPlayable(lib) && kindsOf(lib, lib.shelf) == sixteen && romm.recentAsked == 0,
              "a stream starts: they go, older ones take the places at once, and nothing is read");
        check(coversAhead(before, lib.shelf, beforeNext), "every one with its cover loaded ahead");
        const std::vector<int> streaming = lib.shelf, streamingNext = lib.recentNext;
        gun = false;
        const bool went = showPlayable(lib);
        gun = true;
        check(!went && !showPlayable(lib) && lib.shelf == streaming,
              "a gun unplugged or plugged in during it changes nothing");
        players::setStreaming(false);
        check(showPlayable(lib) && lib.shelf == before,
              "and after it every game is back in its own place");
        check(coversAhead(streaming, before, streamingNext) && romm.recentAsked == 0,
              "their covers loaded ahead too, and still nothing read");
        gun = false;
        check(showPlayable(lib) && kindsOf(lib, lib.shelf) == sixteen, "the gun going does the same");
    }
    {
        const Library lib = load("kknwnjn");
        check(kindsOf(lib, lib.shelf) == "nnn" && romm.recentAsked == 1,
              "fewer than sixteen ever played: the ones there are, asked for once");
    }
    {
        const Library lib = load(std::string(10, 'j') + "nnnnnn" + sixteen);
        check(kindsOf(lib, lib.shelf) == sixteen && romm.recentAsked == 2,
              "games on a system this console does not play take no places");
    }
    {
        const Library lib = load(std::string(95, 'k') + "n" + sixteen);
        check(kindsOf(lib, lib.shelf) == "n" && romm.recentAsked == kRecentAsks &&
                  lib.recentAll.size() == 96 && lib.recentNext.size() == kRecentNext,
              "only Kinect games for a long time: RomM is asked six times and no more");
    }
    {
        romm.roms = played("kkkkkkkknnnnnnnn" + sixteen, from);
        from += 1000;
        romm.recentFailsFrom = 16;
        LibraryAsk ask;
        ask.who = me;
        const LibraryRead read = readLibrary(client, ask);
        Library lib;
        putLibrary(lib, read, me);
        check(read.gotRecent && read.failed.rfind("older play history", 0) == 0 &&
                  kindsOf(lib, lib.shelf) == "nnnnnnnn",
              "an older part that does not come: the row has what did, and the log says so");
        romm.recentFailsFrom = -1;
        putLibrary(lib, readLibrary(client, askAgain(lib, me)), me);
        check(kindsOf(lib, lib.shelf) == sixteen, "and the next read fills it");
    }
    {
        hiddensystems::keep(me, {{"snes", "SNES"}});
        Library lib = load("snksnnnnsnnnnwnn" + sixteen);
        check(kindsOf(lib, lib.shelf) == sixteen && romm.recentAsked == 3,
              "with a system hidden as well, sixteen from the ones that show");
        check(std::none_of(lib.recentNext.begin(), lib.recentNext.end(),
                           [&](int i) { return kindsOf(lib, {i}) == "s"; }),
              "and no cover of a hidden one is loaded ahead");
        hiddensystems::hide(lib, {});
        check(kindsOf(lib, lib.shelf) == "snsnnnnsnnnnnnnn", "brought back, its games are in their places");
        lib = load(std::string(100, 's') + sixteen);
        check(kindsOf(lib, lib.shelf) == sixteen && romm.recentAsked == 2,
              "and however long only a hidden one was played, the others are the next asked for");
        hiddensystems::keep(me, {});
    }
    {
        Library lib = load("nswgk");
        auto needs = [&](size_t i) {
            return catalog::needsAccessory(lib.games[static_cast<size_t>(lib.recentAll[i])]);
        };
        const bool without = !needs(0) && !needs(1) && needs(2) && needs(3) && needs(4);
        gun = true;
        check(lib.recentAll.size() == 5 && without && needs(3),
              "what needs a Remote, a gun or a Kinect says so with one here or not");
    }
    arcadematch::setGunReady(nullptr);
    romm.close();
}

}  // namespace

int test() {
    int failures = 0;
    auto check = [&](bool ok, const char* what) {
        std::printf("  %s  %s\n", ok ? "ok  " : "FAIL", what);
        if (!ok) ++failures;
    };

    // ---- When a read may start -------------------------------------------
    {
        using enum View;
        auto at = [](double s, View v, bool pressed = false, bool away = false) {
            Moment m;
            m.at = s;
            m.view = v;
            m.pressed = pressed;
            m.away = away;
            return m;
        };
        When w;
        check(!w.asks(at(0, Home)), "Home up as the console starts asks for nothing: it was just read");
        check(w.asks(at(1, Library)), "the Library coming into view asks");
        check(!w.asks(at(2, Library)), "sitting on it does not");
        check(w.asks(at(3, Library, true)) && w.asks(at(4, Library, true)),
              "a press on it does, and so does the next");
        check(!w.asks(at(5, Neither)) && !w.asks(at(6, Neither, true)),
              "a press on another screen does not");
        check(w.asks(at(7, Library)), "and back to it from a system's list does, pressed or not");
        check(w.asks(at(8, Home)), "Home from the Library does");
        check(!w.asks(at(9, Neither)) && w.asks(at(10, Home)), "Home out of a game does");
        check(w.asks(at(11, Home, true)), "a press on Home does");
        check(!w.asks(at(300, Home)), "sitting on it does not, however long");
        check(!w.asks(at(601, Home, true, true)), "nothing asks while RomM is away");
        check(!w.asks(at(602, Home, false, true)) && w.asks(at(620, Home)),
              "RomM answering again does, with somebody there");
        check(!w.asks(at(621, Home, false, true)) && !w.asks(at(700, Home)),
              "and not with nobody there for a minute");
        check(w.asks(at(701, Home, true)), "whoever presses next does instead");

        When r;
        check(r.rested(0), "nothing read yet, nothing to wait for");
        r.ended(100);
        check(!r.rested(159.9) && r.rested(160), "a minute from the end of the last, not its start");

        When p;
        p.asks(at(0, Home));
        p.ended(0);
        int reads = 0;
        for (double s = 1; s <= 300; s += 1)
            if (p.asks(at(s, Home, true)) && p.rested(s)) {
                ++reads;
                p.ended(s + 0.25);
            }
        check(reads == 4, "a press every second for five minutes reads four times");
    }

    // ---- Where Home's highlight goes -------------------------------------
    {
        using P = Place;
        bool resume = false;
        auto to = [&](P from, std::vector<int> rw, std::vector<int> fw, std::vector<int> rn,
                      std::vector<int> fn) { return homePlace(from, rw, fw, rn, fn, &resume); };
        check(to({0, 0}, {1, 2, 3}, {}, {9, 1, 2, 3}, {}) == P{0, 0} && resume,
              "on Resume it stays first, and A is another game's now");
        check(to({0, 0}, {1, 2, 3}, {}, {1, 3, 2}, {}) == P{0, 0} && !resume,
              "on Resume with the same game first, nothing is different");
        check(to({0, 2}, {1, 2, 3}, {}, {9, 1, 2, 3}, {}) == P{0, 3} && !resume,
              "on another cover it follows the game along the row");
        check(to({0, 2}, {1, 2, 3}, {}, {3, 1, 2}, {}) == P{0, 0} && resume,
              "and to the front, where A starts it and is held");
        check(to({0, 1}, {1, 2, 3}, {}, {1, 3}, {}) == P{0, 1} && !resume,
              "a game that is gone gives it to the one in its place");
        check(to({0, 2}, {1, 2, 3}, {}, {1, 2}, {}) == P{0, 1}, "or to the last, when it was the last");
        check(to({1, 1}, {1}, {5, 6}, {1}, {6, 5}) == P{1, 0} && !resume,
              "on Favorites it follows its game too");
        check(to({1, 0}, {1, 5}, {5, 6}, {5, 1}, {6, 5}) == P{1, 1},
              "and stays on Favorites though the game is on Recent as well");
        check(to({1, 1}, {1, 2, 3}, {5, 6}, {1, 2, 3}, {}) == P{0, 1} && !resume,
              "Favorites gone, Recent has it");
        check(to({0, 0}, {1}, {5}, {}, {5}) == P{1, 0} && !resume, "Recent gone, Favorites has it");
        check(to({0, 0}, {}, {}, {4}, {5}) == P{0, 0} && resume,
              "a Home that was empty has it on Resume, held");
        check(to({0, 0}, {}, {}, {}, {5, 6}) == P{1, 0} && !resume,
              "or on Favorites when that is all there is");
        check(to({0, 0}, {1}, {}, {}, {}) == P{0, 0} && !resume, "and an emptied Home holds nothing");
    }

    // ---- How a row or a grid gets there ----------------------------------
    {
        glide::Glide g;
        check(!g.going() && g.look(0).alpha == 1.0f && g.leaving().empty(),
              "nothing glides until something changed");
        auto row = [](int n) {
            std::vector<glide::Point> p;
            for (int i = 0; i < n; ++i) p.push_back({static_cast<float>(i) * 100.0f, 0.0f});
            return p;
        };
        // Five on a row, the fourth to the front, and a sixth that is new.
        g.start({3, 0, 1, 2, 4, -1}, row(5), row(6));
        check(g.going() && g.look(0).alpha == 0.0f && g.look(0).dx == 0.0f && g.look(0).coming,
              "one that jumped past others fades in at its place");
        check(g.look(1).dx == -100.0f && g.look(3).dx == -100.0f && g.look(1).alpha == 1.0f,
              "the ones it passed slide from where they were");
        check(g.look(4).dx == 0.0f && g.look(4).alpha == 1.0f, "one that kept its place stays");
        check(g.look(5).alpha == 0.0f, "a new one fades in");
        check(g.leaving() == std::vector<int>{3} && g.leavingAlpha() == 1.0f,
              "and the jumped one fades out where it was");
        g.tick(design::kGlideDuration * 0.5f);
        check(g.look(1).dx < 0.0f && g.look(1).dx > -100.0f && g.look(0).alpha > 0.0f &&
                  g.leavingAlpha() < 1.0f,
              "halfway, it is on its way");
        g.tick(design::kGlideDuration);
        check(!g.going() && g.look(1).dx == 0.0f && g.look(0).alpha == 1.0f && g.leaving().empty(),
              "and then it is there");
        g.start({1, 2}, row(3), row(2));
        check(g.leaving() == std::vector<int>{0} && g.look(0).dx == 100.0f && g.look(1).dx == 100.0f,
              "the first one gone, the rest close up");
        // A grid of three, one put in at the front: the third wraps.
        auto grid = [](int n) {
            std::vector<glide::Point> p;
            for (int i = 0; i < n; ++i)
                p.push_back({static_cast<float>(i % 3) * 100.0f, static_cast<float>(i / 3) * 50.0f});
            return p;
        };
        g.start({-1, 0, 1, 2, 3}, grid(4), grid(5));
        check(g.look(1).dx == -100.0f && g.look(1).dy == 0.0f, "along a line of a grid, it slides");
        check(g.look(3).alpha == 0.0f && g.leaving() == std::vector<int>{2},
              "onto another line of it, it fades");
        g.stop();
        check(!g.going() && g.look(0).alpha == 1.0f && g.leaving().empty(), "stopped, it is there");
    }

    // ---- What building changes -------------------------------------------
    char root[] = "/tmp/cabinetos-refresh-XXXXXX";
    if (!mkdtemp(root)) {
        std::fprintf(stderr, "[library] could not make a scratch root\n");
        return 1;
    }
    setenv("CABINETOS_DRIVES", (std::string(root) + "/drives").c_str(), 1);
    storage::setRoot(root);
    std::string serr;
    if (!storage::ensureTree(&serr)) {
        std::fprintf(stderr, "[library] scratch root unusable: %s\n", serr.c_str());
        return 1;
    }
    // Cores for three systems, so a game on them plays: no core's bytes.
    const std::string coreDir = std::string(root) + "/cores";
    storage::makeDirs(coreDir);
    catalog::setCoreDirectory(coreDir.c_str());
    for (const char* slug : {"nes", "snes", "genesis", "arcade"})
        if (const catalog::Coverage c = catalog::coverageFor(platform(1, slug, slug, 1)); c.core)
            cab::writeBytes(coreDir + "/" + catalog::coreFileName(c.core), std::string("core"));
    // And FinalBurn Neo's, with a catalogue holding a light-gun game (#575).
    cab::writeBytes(coreDir + "/" + catalog::coreFileName("fbneo_libretro"), std::string("core"));
    cab::writeBytes(coreDir + "/fbneo_libretro.catalogue",
                    std::string("# fbneo\nopwolf w g 0000000a:10\nsf2 w - 00000001:100\n"));
    storage::User me;
    me.id = 7;
    me.name = "refresh-test";
    storage::makeDirs(storage::userDir(me));

    const char* kMon = "2026-11-02T10:00:00+00:00";
    const char* kTue = "2026-11-03T10:00:00+00:00";
    const char* kWed = "2026-11-04T10:00:00+00:00";
    const char* kThu = "2026-11-05T10:00:00+00:00";
    auto secs = [](const char* iso) { return isoMicros(iso) / 1000000; };
    LibraryRead first = everything();
    first.platforms = {platform(1, "nes", "NES", 5), platform(2, "snes", "SNES", 9)};
    first.recent = {game(11, "Wed", kWed), game(12, "Tue", kTue), game(13, "Mon", kMon)};
    first.games = {game(21, "Fav A"), game(22, "Fav B")};
    first.favorites = {21, 22};
    romm::Collection favs = collection(1, "Favorites", 7, 2);
    favs.isFavorite = true;
    first.collections = {favs, collection(2, "Beat em ups", 7, 4), collection(3, "Later", 7, 0)};
    first.smartCollections = {collection(2, "Every RPG", 7, 30, true)};
    auto fresh = [&] {
        Library lib;
        putLibrary(lib, first, storage::User{});
        return lib;
    };
    {
        Library lib = fresh();
        check(titles(lib, lib.shelf) == "Wed,Tue,Mon" && titles(lib, lib.favorites) == "Fav A,Fav B" &&
                  lib.heroIndex == cardOf(lib, 11) && lib.heroPlatform == "NES",
              "a start: Recent as RomM lists it, its first the one to resume, and Favorites");
        check(tiles(lib.platformTiles) == "NES=5 games,SNES=9 games" &&
                  tiles(lib.collectionTiles) ==
                      "Favorites=2 games,Beat em ups=4 games,Every RPG=30 games,Later=0 games",
              "its systems and collections, with their counts");
        check(!tileOf(lib.collectionTiles, "Later")->enterable &&
                  tileOf(lib.collectionTiles, "Beat em ups")->enterable &&
                  tileOf(lib.collectionTiles, "Beat em ups")->group.empty(),
              "an empty collection not to be opened, and the person's own under no heading");
        check(putLibrary(lib, again(first), {}).said.empty(), "the same answer again changes nothing");
    }
    {
        Library lib = fresh();
        LibraryRead r = again(first);
        r.recent = {game(14, "Thu", kThu), game(12, "Tue", kTue), game(13, "Mon", kMon)};
        const int kept = cardOf(lib, 11);
        putLibrary(lib, r, {});
        check(titles(lib, lib.shelf) == "Thu,Tue,Mon" && lib.heroIndex == cardOf(lib, 14),
              "played elsewhere: first on Recent; taken off Continue Playing or deleted: gone from it");
        check(lib.cards[static_cast<size_t>(kept)].title == "Wed" && cardOf(lib, 11) == kept,
              "and its card stays where every list that holds it looks");
    }
    {
        Library lib = fresh();
        LibraryRead r = again(first);
        r.recent = {};
        putLibrary(lib, r, {});
        check(lib.shelf.empty() && lib.heroIndex == -1, "nothing played any more: no Recent row, nothing to resume");
    }
    // A game left on this console.
    {
        Library lib = fresh();
        appendGame(lib, game(15, "Short"));
        lib.playedHere[15] = {secs(kThu), false};
        putLibrary(lib, again(first), {});
        check(titles(lib, lib.shelf) == "Short,Wed,Tue,Mon",
              "a game left within a minute, which RomM is never told, stays first");
        LibraryRead r = again(first);
        r.recent.insert(r.recent.begin(), game(16, "Later still", "2026-11-05T11:00:00+00:00"));
        putLibrary(lib, r, {});
        check(titles(lib, lib.shelf) == "Later still,Short,Wed,Tue,Mon",
              "and behind one played elsewhere after it");
        r = again(first);
        r.gone = {15};
        putLibrary(lib, r, {});
        check(titles(lib, lib.shelf) == "Wed,Tue,Mon", "until RomM no longer has it");
    }
    {
        Library lib;
        lib.playedHere[18] = {secs(kThu), false};
        LibraryRead r = again(first);
        r.recent = {};
        r.games = {game(18, "A guest's")};
        putLibrary(lib, r, {});
        check(titles(lib, lib.shelf) == "A guest's", "one a guest played before the last start is theirs still");
    }
    {
        Library lib = fresh();
        lib.playedHere[13] = {secs(kThu), true};
        putLibrary(lib, again(first), {});
        check(titles(lib, lib.shelf) == "Mon,Wed,Tue",
              "a game whose time is on its way to RomM is first, though RomM's is older");
        LibraryRead r = again(first);
        r.recent = {game(13, "Mon", kThu), game(11, "Wed", kWed), game(12, "Tue", kTue)};
        putLibrary(lib, r, {});
        check(titles(lib, lib.shelf) == "Mon,Wed,Tue" && lib.playedHere.empty(),
              "and once RomM has the time it is RomM's to say");
        r.recent = {game(11, "Wed", kWed), game(12, "Tue", kTue)};
        putLibrary(lib, r, {});
        check(titles(lib, lib.shelf) == "Wed,Tue", "so taken off Continue Playing, it goes");
    }
    {
        Library lib = fresh();
        appendGame(lib, game(17, "Sent"));
        lib.playedHere[17] = {secs(kThu), true};
        LibraryRead r = again(first);
        r.settled[17] = secs(kThu);
        putLibrary(lib, r, {});
        check(titles(lib, lib.shelf) == "Wed,Tue,Mon" && lib.playedHere.empty(),
              "RomM had its time before it was asked and does not list it: taken off there, it goes here");
        lib.playedHere[17] = {secs(kThu) + 60, true};
        putLibrary(lib, r, {});
        check(titles(lib, lib.shelf) == "Sent,Wed,Tue,Mon",
              "played again since it was asked, it stays");
    }
    {
        Library lib = fresh();
        LibraryRead r = again(first);
        for (int i = 0; i < 20; ++i)
            r.recent.push_back(game(100 + i, "Old", "2026-10-01T00:00:00+00:00"));
        putLibrary(lib, r, {});
        check(lib.shelf.size() == kRecentGames, "Recent holds no more than it did");
    }
    // Entries: a name, a cover, a manual, a system's name.
    {
        Library lib = fresh();
        LibraryRead r = again(first);
        r.recent[0].name = "Wed, renamed";
        r.recent[0].coverPath = "/art/11?ts=2";
        r.recent[0].manualPath = "manual.pdf";
        romm::Game a = game(21, "Fav A, renamed");
        a.coverPath = "/art/21?ts=2";
        r.games = {a};
        const LibraryChanges c = putLibrary(lib, r, {});
        const Card& wed = lib.cards[static_cast<size_t>(cardOf(lib, 11))];
        const Card& fav = lib.cards[static_cast<size_t>(cardOf(lib, 21))];
        check(wed.title == "Wed, renamed" && wed.cover == "/art/11?ts=2" &&
                  lib.games[static_cast<size_t>(cardOf(lib, 11))].manualPath == "manual.pdf" &&
                  fav.title == "Fav A, renamed",
              "a game on Home takes its new name, cover and manual, a favorite too");
        check(wed.coverWas == "/art/11?ts=1" && fav.coverWas == "/art/21?ts=1" &&
                  wed.coverLargeWas.empty(),
              "and keeps the picture it had until the new one is in");
        check(c.said.size() == 1 && c.said[0] == "2 game(s) on Home changed", "said once, as two games");
        r = again(first);
        r.platforms[0].name = "Famicom";
        putLibrary(lib, r, {});
        check(lib.cards[static_cast<size_t>(cardOf(lib, 22))].platform == "Famicom" &&
                  lib.platformNames[1] == "Famicom",
              "a system renamed is renamed on its games, read again or not");
    }
    // Favorites: which, in whose order, and what a press during a read does.
    {
        Library lib = fresh();
        LibraryRead r = again(first);
        r.favorites = {22, 23};
        r.games = {game(23, "Fav C")};
        putLibrary(lib, r, {});
        check(titles(lib, lib.favorites) == "Fav B,Fav C",
              "a favorite made in RomM is on Favorites, one taken off is not");
        r.favorites = {22, 23, 24};
        r.games = {};
        putLibrary(lib, r, {});
        check(titles(lib, lib.favorites) == "Fav B,Fav C", "one whose entry did not come waits for it");
    }
    {
        Library lib;
        putLibrary(lib, first, me);
        check(favoriteList(me) == std::vector<int>({21, 22}), "the person's list is kept for offline");
        LibraryRead r = again(first);
        r.favorites = {22};
        r.hearts = {{21, true}, {22, false}};
        putLibrary(lib, r, me);
        check(titles(lib, lib.favorites) == "Fav A" && favoriteList(me) == std::vector<int>({21}),
              "a heart pressed while RomM was asked wins over its answer, on and off");
        r.hearts.clear();
        r.favorites = {22, 21};
        putLibrary(lib, r, me);
        check(titles(lib, lib.favorites) == "Fav B,Fav A", "and the order is the console's, newest first");
    }
    // Systems and collections.
    {
        Library lib = fresh();
        LibraryRead r = again(first);
        r.platforms = {platform(2, "snes", "Super Famicom", 10), platform(3, "genesis", "Genesis", 1)};
        const LibraryChanges c = putLibrary(lib, r, {});
        check(tiles(lib.platformTiles) == "Genesis=1 game,Super Famicom=10 games" &&
                  lib.platformNames.size() == 2 && lib.tileCache.size() == 2,
              "systems: a new one, one gone, one renamed, and its count");
        check(c.said.size() == 1 && c.said[0] == "systems: new Genesis; gone NES; 1 changed",
              "and the log says so");
    }
    {
        Library lib = fresh();
        LibraryRead r = again(first);
        r.collections = {favs, collection(2, "Brawlers", 7, 4), collection(3, "Later", 7, 1),
                         collection(5, "Shared", 8, 6)};
        r.smartCollections = {};
        putLibrary(lib, r, {});
        check(tiles(lib.collectionTiles) ==
                  "Favorites=2 games,Brawlers=4 games,Later=1 game,Shared=6 games",
              "collections: one shared, one renamed, one gone, and an empty one with a game now");
        check(tileOf(lib.collectionTiles, "Later")->enterable &&
                  tileOf(lib.collectionTiles, "Shared")->group == "From alex",
              "which can be opened, and the shared one under whose it is");
    }
    // What a tile learned.
    {
        Library lib = fresh();
        screens::Tile& t = lib.collectionTiles[1];   // Beat em ups
        t.detail = "3 of 4";
        t.cards = {cardOf(lib, 11)};
        t.readId = 5;
        t.fetched = t.total = 4;
        lib.platformTiles[0].cover = "/art/first?ts=1";
        lib.tileCache[1].cover = "/art/first?ts=1";
        LibraryRead r = again(first);
        putLibrary(lib, r, {});
        const screens::Tile* now = tileOf(lib.collectionTiles, "Beat em ups");
        check(now->detail == "3 of 4" && now->cards.size() == 1 && now->readId == 5 && now->total == 4,
              "the line a collection learned stays while its count has not moved, its grid too");
        check(tileOf(lib.platformTiles, "NES")->cover == "/art/first?ts=1" &&
                  lib.tileCache[1].cover == "/art/first?ts=1",
              "a system keeps its cover");
        r.collections[1].romCount = 5;
        r.collections[1].coverPath = "/collection/2?ts=2";
        r.platforms[0] = platform(1, "nes", "NES", 6, "2026-11-09T00:00:00+00:00");
        putLibrary(lib, r, {});
        now = tileOf(lib.collectionTiles, "Beat em ups");
        check(now->detail == "5 games" && now->cards.size() == 1,
              "and once its count moves the line is the count again, its grid still read");
        check(now->cover == "/collection/2?ts=2" && now->coverWas == "/collection/2?ts=1",
              "its new cover, with the old one until it is in");
        r.collections[2].coverPath = "/game/9?ts=3";
        r.collections[2].covers = {"/game/9?ts=3", "/game/4?ts=3"};
        putLibrary(lib, r, {});
        check(tileOf(lib.collectionTiles, "Later")->cover == "/game/9?ts=3", "(a collection with no art of its own)");
        r.collections[2].coverPath = "/game/4?ts=4";
        r.collections[2].covers = {"/game/4?ts=4", "/game/9?ts=4"};
        putLibrary(lib, r, {});
        check(tileOf(lib.collectionTiles, "Later")->cover == "/game/9?ts=3",
              "one with no art of its own keeps its picture while RomM lists it, wherever");
        r.collections[2].coverPath = "/game/4?ts=5";
        r.collections[2].covers = {"/game/4?ts=5"};
        putLibrary(lib, r, {});
        check(tileOf(lib.collectionTiles, "Later")->cover == "/game/4?ts=5", "and takes another once it does not");
        check(tileOf(lib.platformTiles, "NES")->cover == "/art/first?ts=1" &&
                  lib.tileCache[1].cover.empty() && lib.tileCache[1].romCount == 6,
              "a system that changed keeps its cover on the screen, to be asked about at the next start");
    }
    {
        Library lib = fresh();
        for (screens::Tile& t : lib.platformTiles) t.coverAsked = true;
        LibraryRead r = again(first);
        r.platforms[1] = platform(2, "snes", "SNES", 9, "2026-11-09T00:00:00+00:00");
        putLibrary(lib, r, {});
        check(tileOf(lib.platformTiles, "NES")->coverAsked && !tileOf(lib.platformTiles, "SNES")->coverAsked,
              "a tile with no cover is asked about again only when its system changed");
    }
    // The Arcade tile.
    {
        Library lib;
        LibraryRead r = first;
        r.platforms.push_back(platform(45, "arcade", "Arcade", 3));
        putLibrary(lib, r, {});
        screens::Tile& t = lib.platformTiles[0];
        t.cards = {cardOf(lib, 11)};
        t.readId = 9;
        t.cover = "/art/arcade";
        LibraryRead more = again(r);
        more.platforms.push_back(platform(40, "cps2", "CPS2", 2));
        screens::LibraryScreen screen;
        screen.build(lib.platformTiles, lib.collectionTiles);
        screen.focusTile(0);
        putLibrary(lib, more, {});
        check(tiles(lib.platformTiles) == "Arcade=5 games,NES=5 games,SNES=9 games" &&
                  lib.platformTiles[0].query == "platform_ids=40&platform_ids=45" &&
                  lib.platformTiles[0].cover == "/art/arcade",
              "a new arcade folder: the same Arcade tile, with its cover");
        check(lib.platformTiles[0].cards.empty() && lib.platformTiles[0].readId == 0,
              "its list, of the folders it named, is read again when it is opened");
        more.platforms.push_back(platform(50, "genesis", "Aardvark", 1));
        putLibrary(lib, more, {});
        screen.refresh(lib.platformTiles, lib.collectionTiles, false);
        check(screen.focusedTile() == 1 && screen.visible()[1].title == "Arcade",
              "and the highlight stays on it, whatever its folders");
    }
    // What is asked for again.
    {
        Library lib = fresh();
        const LibraryAsk ask = askAgain(lib, me);
        check(!ask.whole && ask.inHand.count(21) && ask.inHand.count(11),
              "asked again, RomM is not asked for the games in hand");
    }
    // A part that did not come.
    {
        Library lib = fresh();
        LibraryRead r;
        r.whole = false;
        r.me = 7;
        check(putLibrary(lib, r, me).said.empty() && titles(lib, lib.shelf) == "Wed,Tue,Mon" &&
                  titles(lib, lib.favorites) == "Fav A,Fav B" && lib.platformTiles.size() == 2 &&
                  lib.collectionTiles.size() == 4,
              "nothing came: nothing changes");
        r = again(first);
        r.gotPlatforms = r.gotCollections = r.gotFavorites = false;
        r.platforms.clear();
        r.collections.clear();
        r.favorites.clear();
        r.smartCollections.push_back(collection(6, "Every shmup", 7, 3, true));
        r.recent.erase(r.recent.begin());
        putLibrary(lib, r, me);
        check(titles(lib, lib.shelf) == "Tue,Mon" && titles(lib, lib.favorites) == "Fav A,Fav B" &&
                  lib.platformTiles.size() == 2,
              "one part failed: it keeps what was there, and the others are new");
        check(tiles(lib.collectionTiles) == "Favorites=2 games,Beat em ups=4 games,Every RPG=30 games,"
                                            "Every shmup=3 games,Later=0 games",
              "and a list of collections that failed keeps its own beside the one that came");
        r = again(first);
        r.gotRecent = false;
        r.recent.clear();
        putLibrary(lib, r, me);
        check(titles(lib, lib.shelf) == "Tue,Mon", "Recent too");
    }
    // The clock a favorite's change is asked for by is RomM's.
    {
        Library lib;
        LibraryRead r = first;
        r.newest = "2026-11-06T00:00:00+00:00";
        putLibrary(lib, r, {});
        check(askAgain(lib, me).since == "2026-11-06T00:00:00+00:00",
              "a favorite is asked for when RomM changed it after the newest time RomM gave");
        LibraryRead late = again(first);
        late.newest = "2026-11-07T00:00:00+00:00";
        late.gotFavoriteEntries = false;
        putLibrary(lib, late, {});
        check(askAgain(lib, me).since == "2026-11-06T00:00:00+00:00",
              "which waits for an answer that failed");
    }
    // A console that started to nothing.
    {
        Library lib;
        putLibrary(lib, again(first), {});
        check(titles(lib, lib.shelf) == "Wed,Tue,Mon" && lib.platformTiles.size() == 2,
              "a console that started to an empty library fills in");
    }
    // The download mark.
    {
        Library lib = fresh();
        lib.kept = {31};
        appendGame(lib, game(31, "Kept"));
        appendGame(lib, game(32, "Not kept"));
        check(lib.cards[static_cast<size_t>(cardOf(lib, 31))].kept &&
                  !lib.cards[static_cast<size_t>(cardOf(lib, 32))].kept,
              "a downloaded game listed later has its mark");
    }
    // THE LIGHT GUNS COMING AND GOING (#575, App::followWhatPlaysOnScreen): Home's
    // rows built again from what is in hand, a light-gun game taking its place
    // on each and giving it up; the highlight on its game; a grid's and
    // Search's focus on theirs.
    {
        romm::Game wolf = game(41, "Wolf", kThu, 4, "arcade", "Arcade");
        wolf.fsName = "opwolf.zip";
        LibraryRead r = first;
        r.recent = {wolf, game(11, "Wed", kWed), game(12, "Tue", kTue)};
        r.favorites = {41, 21, 22};
        Library lib;
        putLibrary(lib, r, storage::User{});
        const std::vector<int> recentWas = lib.shelf, favoritesWas = lib.favorites;
        check(titles(lib, lib.shelf) == "Wed,Tue" && titles(lib, lib.favorites) == "Fav A,Fav B" &&
                  lib.heroIndex == cardOf(lib, 11) && !showPlayable(lib),
              "with no gun in, a light-gun game is on neither of Home's rows, and nothing changes "
              "while none comes");
        arcadematch::setGunReady([](const char*) { return true; });
        const bool came = showPlayable(lib);
        check(came && titles(lib, lib.shelf) == "Wolf,Wed,Tue" &&
                  titles(lib, lib.favorites) == "Wolf,Fav A,Fav B" &&
                  lib.heroIndex == cardOf(lib, 41) && cardOf(lib, 41) >= 0 &&
                  lib.cards[static_cast<size_t>(cardOf(lib, 41))].unavailable.empty(),
              "a gun comes: it takes its place on both, from what was read, no read again, and "
              "its card is not greyed");
        bool newResume = false;
        const Place onTue = homePlace(Place{App::RowRecent, 1}, recentWas, favoritesWas, lib.shelf,
                                      lib.favorites, &newResume);
        check(onTue == Place{App::RowRecent, 2} && !newResume,
              "the highlight on another game stays on that game as it moves along");
        const Place onResume = homePlace(Place{App::RowRecent, 0}, recentWas, favoritesWas,
                                         lib.shelf, lib.favorites, &newResume);
        check(onResume == Place{App::RowRecent, 0} && newResume,
              "and on Resume it stays first, A held a moment, the game to resume being another");

        // A grid in the server's order, the gun game greyed last, focus on Beta.
        romm::Game alpha = game(51, "Alpha", "", 4, "arcade", "Arcade");
        alpha.fsName = "sf2.zip";
        romm::Game beta2 = alpha;
        beta2.id = 52;
        beta2.name = "Beta";
        screens::Tile tile;
        tile.cards = {appendGame(lib, alpha), appendGame(lib, wolf), appendGame(lib, beta2)};
        arcadematch::setGunReady(nullptr);
        screens::GridScreen grid;
        grid.open("Arcade", screens::LineNames::Nothing, gridOrder(lib, tile), lib.cards);
        // SEARCH FOLLOWS THE TILE (#758): the same games as the grid, the gun
        // game dimmed and last, saying why, where it said "Nothing matches".
        const std::vector<int> found = searchOrder(lib, {alpha, wolf, beta2});
        check(found == gridOrder(lib, tile) && found.back() == cardOf(lib, 41) &&
                  lib.cards[static_cast<size_t>(found.back())].unavailable == "Needs a light gun",
              "Search finds the greyed gun game, dimmed last with its reason, as the grid shows it");
        check(searchOrder(lib, {wolf}) == std::vector<int>{cardOf(lib, 41)},
              "and a search for it alone finds it rather than nothing");
        grid.key(screens::Nav::Right);
        const int beta = grid.focusedCard();
        arcadematch::setGunReady([](const char*) { return true; });
        const std::vector<int> withGun = gridOrder(lib, tile);
        grid.reorder(withGun, lib.cards);
        check(beta == tile.cards[2] && withGun == tile.cards && grid.focusedCard() == beta,
              "the open grid puts the gun game in its place among the others, and focus stays on "
              "the game it was on");

        screens::SearchScreen search;
        search.open();
        search.setQuery("a");
        search.setResults("a", {tile.cards[0], tile.cards[2]}, 2);
        search.key(screens::Nav::Right);
        search.replaceResults(tile.cards, 3);
        check(search.focusedCard() == beta && search.resultCount() == 3,
              "and Search's results too");
        arcadematch::setGunReady(nullptr);
        check(showPlayable(lib) && titles(lib, lib.shelf) == "Wed,Tue" &&
                  titles(lib, lib.favorites) == "Fav A,Fav B" && lib.heroIndex == cardOf(lib, 11),
              "the gun goes: the rows are as they were before it came");
    }
    // The Library's highlight.
    {
        Library lib = fresh();
        screens::LibraryScreen s;
        s.build(lib.platformTiles, lib.collectionTiles);
        s.focusTile(1);
        LibraryRead r = again(first);
        r.platforms.push_back(platform(3, "genesis", "Genesis", 1));
        putLibrary(lib, r, {});
        s.refresh(lib.platformTiles, lib.collectionTiles, false);
        check(s.focusedTile() == 2 && s.visible()[2].title == "SNES" && s.visible()[2].focus.value() > 0.99f,
              "on a system it stays on that system, lifted as it was");
        r.platforms = {platform(1, "nes", "NES", 5), platform(3, "genesis", "Genesis", 1)};
        putLibrary(lib, r, {});
        s.refresh(lib.platformTiles, lib.collectionTiles, false);
        check(s.focusedTile() == 1 && s.visible()[1].title == "NES", "one that is gone gives it to the nearest");
        // To the Collections, and down onto Beat em ups.
        s.key(screens::Nav::Up);
        s.key(screens::Nav::Right);
        s.key(screens::Nav::Activate);
        s.key(screens::Nav::Down);
        s.key(screens::Nav::Right);
        check(s.tab() == 1 && s.visible()[static_cast<size_t>(s.focusedTile())].title == "Beat em ups",
              "(the test is on a collection)");
        r.collections.insert(r.collections.begin(), collection(8, "Aces", 7, 1));
        putLibrary(lib, r, {});
        s.refresh(lib.platformTiles, lib.collectionTiles, false);
        check(s.focusedTile() == 2 && s.visible()[2].title == "Beat em ups", "a collection too");
        r.collections = {};
        r.smartCollections = {};
        putLibrary(lib, r, {});
        s.refresh(lib.platformTiles, lib.collectionTiles, false);
        check(s.focusedTile() == -1 && s.visible().empty() && s.tab() == 1,
              "and no collections at all gives it to the switcher");
    }

    // ---- Recent kept full -------------------------------------------------
    // Dolphin's core and Xenia's two builds, so Wii and Xbox 360 games play.
    if (const catalog::Coverage c = catalog::coverageFor(platform(1, "wii", "Wii", 1)); c.core)
        cab::writeBytes(coreDir + "/" + catalog::coreFileName(c.core), std::string("core"));
    setenv("CABINETOS_BINARY_xenia", "/bin/sh", 1);
    setenv("CABINETOS_BINARY_xenia-kinect", "/bin/sh", 1);
    recentStaysFull(check, me);

    storage::removeEntry(root);
    std::printf("%s\n", failures ? "library refresh test: FAILED" : "library refresh test: passed");
    return failures ? 1 : 0;
}

}  // namespace libraryrefresh
