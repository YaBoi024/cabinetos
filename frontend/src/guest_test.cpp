// `--guest-test`: Guest's rules (guest.h) against a scratch root, with no
// screen and no server. That nothing reaches RomM while a real game is played
// is seen from RomM's own log, not here.

#include "guest.h"

#include <cstdio>
#include <cstdlib>
#include <algorithm>
#include <functional>

#include "accounts.h"
#include "cache.h"
#include "fileio.h"
#include "pending.h"
#include "romm.h"
#include "storage.h"
#include "uploader.h"

int guest::test() {
    int failures = 0;
    auto check = [&](bool ok, const char* what) {
        std::printf("  %s  %s\n", ok ? "ok  " : "FAIL", what);
        if (!ok) ++failures;
    };

    char root[] = "/tmp/cabinetos-guest-XXXXXX";
    if (!mkdtemp(root)) {
        std::fprintf(stderr, "[guest] could not make a scratch root\n");
        return 1;
    }
    storage::setRoot(root);
    setenv("HOME", root, 1);
    setenv("CABINETOS_DRIVES", (std::string(root) + "/drives").c_str(), 1);
    std::string err;
    if (!storage::ensureTree(&err)) {
        std::fprintf(stderr, "[guest] scratch root unusable: %s\n", err.c_str());
        return 1;
    }

    accounts::Account ann;
    ann.id = 4;
    ann.name = "Ann";
    accounts::Account sam;
    sam.id = 7;
    sam.name = "Sam";
    accounts::add(ann, "ann-token", &err);
    accounts::add(sam, "sam-token", &err);
    storage::User annUser;
    annUser.id = 4;
    annUser.name = "Ann";
    const storage::User me = user();
    const auto file = [](const std::string& path) {
        const std::vector<uint8_t> b = cab::readBytes(path);
        return std::string(b.begin(), b.end());
    };
    const auto put = [](const storage::User& u, int romId, const char* name) {
        const std::string dir = storage::savesDir(u, "snes", romId, "snes9x");
        storage::makeDirs(dir);
        cab::writeBytes(dir + "/" + name, std::string("a save"));
        return dir + "/" + name;
    };

    // ---- Added, and who the console is ----------------------------------------
    check(!on() && !signedIn(), "off until it is added");
    check(!accounts::setActive(storage::kGuestId, &err) && accounts::activeId() == 4,
          "and until then nobody can be Guest");
    check(add(&err) && on() && !signedIn(), "added, and nobody is switched");
    check(accounts::all().size() == 2, "Guest is no account");
    check(accounts::setActive(7, &err) && accounts::setActive(storage::kGuestId, &err) &&
              accounts::activeId() == storage::kGuestId && signedIn(),
          "chosen, the console is Guest");
    check(accounts::ownerId() == 4 && accounts::signInId() == 4 &&
              accounts::signInUser().dirName() == annUser.dirName(),
          "signed in with the owner's, whoever was in before");
    {
        const std::string list = file(accounts::listPath());
        check(list.find(kName) == std::string::npos && list.find("-1") == std::string::npos &&
                  list.find("\"active\":4") != std::string::npos,
              "accounts.json names the owner meanwhile, which is all an older build reads");
    }

    // ---- What a guest may ask RomM --------------------------------------------
    {
        romm::Client c;
        const std::string refused = "nothing of a person's for Guest";
        const auto says = [&](const std::function<bool(std::string*)>& ask) {
            std::string e;
            return !ask(&e) && e == refused;
        };
        std::vector<romm::Asset> rows;
        std::vector<romm::Game> found;
        std::vector<romm::Channel> channels;
        std::vector<int> outcome;
        const auto picture = [&](std::string* e) { return c.uploadScreenshot(9, "a.png", {1}, e); };
        const auto saves = [&](std::string* e) { return c.fetchSaves(9, &rows, e); };
        check(accounts::signIn(storage::kGuestId, c) && c.haveToken(), "Guest has a sign-in to use");
        check(says(saves) && says([&](std::string* e) { return c.fetchStates(9, &rows, e); }) &&
                  says([&](std::string* e) { return c.fetchChannels({9}, &channels, e); }),
              "no save, state or save channel is asked for");
        check(says([&](std::string* e) { return c.fetchRecent(5, &found, e); }) &&
                  says([&](std::string* e) { return c.fetchFavorites(5, &found, e); }),
              "nor what anybody played or starred");
        check(says(picture) && says([&](std::string* e) {
                  return c.postPlaySessions({{9, "a", "b", 1}}, &outcome, e);
              }),
              "and no picture or play time is sent");
        romm::Client beside;
        beside.copySignIn(c);
        std::string e;
        check(!beside.fetchSaves(9, &rows, &e) && e == refused, "a worker's copy is held to it too");
        check(accounts::signIn(4, c) && !says(saves) && !says(picture),
              "the owner's own sign-in is not");
    }

    // ---- Whose saves they are -------------------------------------------------
    storage::setCurrentUser(me);
    check(!me.valid() && me.hasFolder() && !storage::exists(storage::configDir() + "/user.json"),
          "a folder on the console and nobody on RomM");
    const std::string annSave = put(annUser, 31, "Zelda.srm");
    check(!hasSaves() && played().empty(), "the owner's saves are not Guest's");
    storage::makeDirs(storage::savesDir(me, "snes", 30, "snes9x"));
    check(!hasSaves(), "a game started that saved nothing leaves nothing");
    const std::string save = put(me, 31, "Zelda.srm");
    check(hasSaves() && played().size() == 1 && played()[0].first == 31 && played()[0].second > 0,
          "a save is one, and Home can tell the game and when");
    {
        cache::Owed o;
        o.romId = 31;
        o.fileName = "Zelda.srm";
        o.localPath = save;
        cache::markPending(me, o, 6);
        Uploader up;   // never started, so what it took is still in it
        Uploader::Job j;
        j.romId = 31;
        j.isScreenshot = true;
        j.who = me;
        storage::setCurrentUser(annUser);   // written late, as the next person
        up.push(j);
        up.pushSnapshot(31, me);
        check(up.pending() == 0 && cache::pendingCount(me) == 0 &&
                  cache::pendingCount(annUser) == 0,
              "it is owed to nobody, late or not");
        j.who = annUser;
        up.push(j);
        check(up.pending() == 1, "where the owner's would be");
        storage::setCurrentUser(me);
    }

    // ---- Kept, started fresh, removed -----------------------------------------
    check(setColour("blue") && accounts::setSounds(storage::kGuestId, "wood") && colour() == "blue" &&
              sounds() == "wood" && accounts::all()[0].colour.empty(),
          "a color and sounds of its own");
    check(accounts::setActive(7, &err) && accounts::activeId() == 7 && !signedIn() && on() &&
              hasSaves(),
          "somebody else chosen: Guest and its saves stay");
    check(accounts::setActive(storage::kGuestId, &err) && !remove(&err) && on() && hasSaves(),
          "not removed while it is the one playing");
    cab::writeBytes(storage::keepsDir(me) + "/31.json", std::string("roms/snes/31"));
    const std::vector<storage::User> known = storage::knownUsers();
    check(std::any_of(known.begin(), known.end(),
                      [](const storage::User& u) { return u.guest(); }) &&
              cache::isKeptByAnyone(31),
          "a game a guest downloaded is kept");
    check(startFresh(&err) && !hasSaves() && !storage::exists(save) && on() && signedIn() &&
              cache::isKeptBy(me, 31) && storage::exists(annSave),
          "started fresh, the saves go, and the downloads and the owner's saves do not");
    put(me, 31, "Zelda.srm");
    check(accounts::setActive(4, &err) && remove(&err) && !on() &&
              !storage::exists(storage::userDir(me)) && !cache::isKeptByAnyone(31) &&
              storage::exists(annSave) && accounts::all().size() == 2,
          "removed, all of it goes, and nobody else's");
    check(remove(&err) && add(&err) && colour().empty(), "and added again it is new");
    check(accounts::setActive(storage::kGuestId, &err) && accounts::forgetEveryone() && !on() &&
              accounts::activeId() == 0,
          "signing the console out takes it as well");

    if (!storage::removeEntry(root)) std::printf("\n  (could not remove %s)\n", root);
    std::printf("\nguest: %d failure%s\n", failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
