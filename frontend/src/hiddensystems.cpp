// The systems a person has hidden (hiddensystems.h), and the App's side of it:
// Y on a system's tile, the question it asks, the panel in Settings that
// brings one back, and what is on the screen following either at once.
// --hidden-systems-test is in hiddensystems_test.cpp.

#include "hiddensystems.h"

#include <json-c/json.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <memory>
#include <utility>

#include "app.h"

#include "accounts.h"
#include "arcadematch.h"
#include "fileio.h"
#include "library.h"
#include "romm.h"
#include "storage.h"

namespace hiddensystems {

std::string keyOf(const std::string& slug) {
    return arcadematch::isArcadeSlug(slug) ? "arcade" : slug;
}

bool hides(const List& hidden, const std::string& slug) {
    return !hidden.empty() && hidden.count(keyOf(slug)) > 0;
}

static std::string listPath(const storage::User& who) {
    return storage::userDir(who) + "/hidden-systems.json";
}

List of(const storage::User& who) {
    if (who.guest()) return of(accounts::signInUser());
    List out;
    if (!who.valid()) return out;
    json_object* o = json_object_from_file(listPath(who).c_str());
    if (!o) return out;
    if (json_object_is_type(o, json_type_object)) {
        json_object_object_foreach(o, key, name)
            if (json_object_is_type(name, json_type_string)) out[key] = json_object_get_string(name);
    }
    json_object_put(o);
    return out;
}

bool keep(const storage::User& who, const List& hidden) {
    if (!who.valid()) return false;
    if (hidden.empty()) return cab::removeFile(listPath(who));
    json_object* o = json_object_new_object();
    for (const auto& [key, name] : hidden)
        json_object_object_add(o, key.c_str(), json_object_new_string(name.c_str()));
    const std::string text = json_object_to_json_string_ext(o, JSON_C_TO_STRING_PRETTY);
    json_object_put(o);
    return cab::writeBytes(listPath(who), text);
}

std::string hiddenQuery(const std::vector<romm::Platform>& platforms, const List& hidden) {
    std::vector<int> ids;
    for (const romm::Platform& p : platforms)
        if (hides(hidden, p.slug)) ids.push_back(p.id);
    return platformsQuery(ids);
}

std::string ask(const std::vector<romm::Platform>& platforms, const List& hidden,
                const std::string& query) {
    if (query.rfind("platform_ids=", 0) == 0 || hiddenQuery(platforms, hidden).empty()) return query;
    std::vector<int> shown;
    for (const romm::Platform& p : platforms)
        if (!hides(hidden, p.slug)) shown.push_back(p.id);
    // Every one hidden: no platform is 0, so RomM answers with nothing (5.5.2).
    if (shown.empty()) shown.push_back(0);
    return query + "&" + platformsQuery(shown);
}

std::string ask(const Library& lib, const std::string& query) {
    return ask(lib.platforms, lib.hidden, query);
}

bool fetchGames(romm::Client& client, const std::string& of, Games* out, std::string* err) {
    std::vector<int> ids;
    if (!client.fetchIdsOf(of, &ids, err)) return false;
    out->of = of;
    out->ids = std::set<int>(ids.begin(), ids.end());
    return true;
}

int left(const romm::Collection& c, const Games& games, const std::string& hiddenNow) {
    if (hiddenNow.empty() || games.of != hiddenNow ||
        static_cast<int>(c.romIds.size()) != c.romCount)
        return c.romCount;
    return static_cast<int>(std::count_if(c.romIds.begin(), c.romIds.end(),
                                          [&](int id) { return !games.ids.count(id); }));
}

void hide(Library& lib, List hidden) {
    lib.hidden = std::move(hidden);
    arrangePlatformTiles(lib);
    showPlayable(lib);
    for (screens::Tile& t : lib.collectionTiles) t.loadedAtMs = 0;
    if (hiddenQuery(lib.platforms, lib.hidden).empty()) buildCollectionTiles(lib);
}

}  // namespace hiddensystems

// ---- The App's side ------------------------------------------------------
// Members of the App (app.h).

// Y ON A SYSTEM'S TILE: asked first, on Cancel, with the way back said there
// and nowhere on the Library (MMagTech, 2026-12-25). Not a collection, not the
// two words above the tiles, and not while a game is being picked for a friend.
void App::pressHideSystem() {
    if (!libraryMayChange() || here() != Screen::Library || barFocused || libraryScreen.tab() != 0)
        return;
    const int at = libraryScreen.focusedTile();
    const auto& tiles = libraryScreen.visible();
    if (at < 0 || at >= static_cast<int>(tiles.size())) return;
    const std::string key = hiddensystems::keyOf(tiles[static_cast<size_t>(at)].slug);
    const std::string name = tiles[static_cast<size_t>(at)].title;
    if (key.empty() || !storage::currentUser().valid()) return;
    sound::play(sound::Cue::Activate);
    askChoice("Hide " + name + "?", "To bring it back: Settings, System.", {"Cancel", "Hide"}, 0,
              [this, key, name](int answer) {
                  if (answer != 1) return;
                  hiddensystems::List hidden = lib.hidden;
                  hidden[key] = name;
                  setHidden(std::move(hidden));
              });
}

// WHAT IS HIDDEN CHANGED: kept, and everything on the screen follows at once
// from what is in hand, with no wait for RomM: the tile goes or comes with the
// Library's own glide, and Home's rows as after a read. RomM is asked for two
// things behind it: the hidden systems' games, for the collections' counts
// (takeHiddenGames), and Home and the Library again at the next press there,
// for the games that move up into the places left on Recent and Favorites.
void App::setHidden(hiddensystems::List hidden) {
    const storage::User who = storage::currentUser();
    if (!hiddensystems::keep(who, hidden))
        std::fprintf(stderr, "[library] what is hidden could not be kept for the next start\n");
    const std::vector<int> recentWas = shelf, favoritesWas = favorites;
    hiddensystems::hide(lib, std::move(hidden));
    std::fprintf(stderr, "[library] %zu system(s) hidden\n", lib.hidden.size());
    dropLibraryRead();
    libraryRefresh.when.due();
    askHiddenGames();
    keepHomePlace(recentWas, favoritesWas);
    showTilesAgain();
}

// On a worker, with a client of its own as the library's read has
// (startLibraryRead). One at a time: systems brought back one after another
// wait for the last answer (takeHiddenGames), never the frame.
void App::askHiddenGames() {
    if (hiddenGamesJob.busy() || !rommAddress || !liveClient.haveToken() || romm::serverAway() ||
        libFromDrive)
        return;
    hiddenGamesFor = storage::currentUser().id;
    hiddenGamesOf = hiddensystems::hiddenQuery(lib.platforms, lib.hidden);
    if (hiddenGamesOf.empty()) return;
    auto client = std::make_shared<romm::Client>();
    client->copySignIn(liveClient);
    hiddenGamesJob.start([client, of = hiddenGamesOf](hiddensystems::Games& out, std::string& err) {
        return hiddensystems::fetchGames(*client, of, &out, &err);
    });
}

// The Library's tiles as they are now, on the screen, and the covers of systems
// that came with none. An invite's list is its own (linkupPickGame), and the
// Library's comes back with its end.
void App::showTilesAgain() {
    if (linkUp.picking) return;
    libraryScreen.refresh(platformTiles, collectionTiles, here() == Screen::Library);
    fillNewCovers();
}

// The hidden systems' games, once a frame, onto the collections: the exact
// count of what is left, and no tile for one with nothing. RomM not answering
// leaves its own counts.
void App::takeHiddenGames() {
    hiddensystems::Games got;
    std::string err;
    bool ok = false;
    if (!hiddenGamesJob.take(&got, &err, &ok)) return;
    const std::string of = hiddensystems::hiddenQuery(lib.platforms, lib.hidden);
    if (libFromDrive || of.empty()) return;
    if (hiddenGamesFor != storage::currentUser().id || hiddenGamesOf != of) {
        askHiddenGames();
        return;
    }
    if (!ok) std::fprintf(stderr, "[library] the hidden systems' games: %s\n", err.c_str());
    lib.hiddenGames = std::move(got);
    buildCollectionTiles(lib);
    showTilesAgain();
}

// SETTINGS > SYSTEM, only while something is hidden, as Steam's row is.
std::optional<screens::SettingsRow> App::hiddenSystemsRow() {
    if (lib.hidden.empty() || storage::currentUser().guest()) return std::nullopt;
    return screens::SettingsRow{screens::SettingsRow::Kind::Action, SetHiddenSystems,
                                "Hidden systems", "", std::to_string(lib.hidden.size())};
}

// The panel's rows, A to Z, ignoring case.
void App::hiddenSystemsRows(std::vector<std::string>* names, std::vector<std::string>* values) {
    std::vector<std::pair<std::string, std::string>> rows(lib.hidden.begin(), lib.hidden.end());
    auto lower = [](std::string t) {
        for (char& ch : t) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        return t;
    };
    std::stable_sort(rows.begin(), rows.end(), [&](const auto& a, const auto& b) {
        return lower(a.second) < lower(b.second);
    });
    hiddenShown.clear();
    for (const auto& [key, name] : rows) {
        hiddenShown.push_back(key);
        names->push_back(name);
        values->push_back("Show");
    }
}

// Every hidden system, "Show" on each: A brings that one back at once and the
// panel stays for the next, on the row that took its place; with the last it
// closes, and its row in Settings goes.
void App::pressHiddenSystems() {
    std::vector<std::string> names, values;
    hiddenSystemsRows(&names, &values);
    if (names.empty()) return;
    askChoice("Hidden systems", "", names, 0, [this](int i) {
        if (i < 0 || i >= static_cast<int>(hiddenShown.size())) return;
        hiddensystems::List hidden = lib.hidden;
        hidden.erase(hiddenShown[static_cast<size_t>(i)]);
        setHidden(std::move(hidden));
        buildSettings();
        std::vector<std::string> left, show;
        hiddenSystemsRows(&left, &show);
        if (left.empty()) choiceScreen.close();
        else choiceScreen.replace(left, show, "", i);
    });
    choiceScreen.setValues(values);
    choiceScreen.setStaysOpen(true);
}
