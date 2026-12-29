// A game's page: opening it, its states and their pictures, its manual,
// and what the page shows of a download (#398, restructure batch d).

#include "app.h"

#include <sys/stat.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <utility>

#include "cache.h"
#include "catalog.h"
#include "favorites.h"
#include "library.h"
#include "lindberghprograms.h"
#include "manual.h"
#include "platform.h"
#include "savepush.h"
#include "saves.h"
#include "storage.h"
#include "timewords.h"

using namespace design;   // NOLINT: the design system's names (design.h, motion.h, card.h)

void App::startDetailStates() {
    if (detailStates.busy.load() || !detailStates.wantRom) return;
    if (detailStates.worker.joinable()) detailStates.worker.join();
    const int romId = detailStates.wantRom;
    const std::string tag = detailStates.wantTag;
    const std::string saveTag = detailStates.wantSaveTag;
    const std::string stateDir = detailStates.wantStateDir;
    const std::string slug = detailStates.wantSlug;
    detailStates.wantRom = 0;
    detailStates.busy = true;
    const storage::User who = storage::currentUser();
    detailStates.worker = std::thread([this, romId, tag, saveTag, stateDir, slug, who]() {
        std::vector<screens::StateChoice> out;
        std::string err, saveWhen;
        // The files the game's save channels can be on, for the save line
        // below: as RomM just said with the game's files, else as the game's
        // record remembers them.
        romm::ChannelFiles channelFiles = rememberedChannelFiles(romId);
        // YEAR, MAKER, PLAYERS, under the cover. Whatever RomM has.
        screens::DetailScreen::Facts facts;
        {
            romm::Client::Facts f;
            std::string ferr;
            // Offline (#88): as last seen, kept beside the game's record.
            const bool fresh = !romm::serverAway() && liveClient.fetchFacts(romId, &f, &ferr);
            if (fresh) {
                // What the game unpacks to, for Download (#769).
                f.unpacked = lindberghprograms::unpackedIn(f.files);
                f.unpackedOf = f.unpacked > 0 ? f.files[0].sizeBytes : 0;
                rememberFacts(romId, f);
            }
            if (romm::ChannelFiles now = romm::channelFilesOf(f.files);
                fresh && !now.files.empty()) {
                channelFiles = std::move(now);
                rememberChannelFiles(romId, channelFiles);
            }
            if (fresh || knownFacts(romId, &f)) {
                if (f.year > 0) facts.year = std::to_string(f.year);
                facts.maker = f.maker;
                if (!f.players.empty())
                    facts.players = f.players + (f.players == "1" ? " player" : " players");
            }
            // DISC N OF M (#162), only on a game with several discs: the
            // disc Play starts on. RomM's files say how many; with no
            // server, the count the last launch here saw.
            if (disc::handles(slug) &&
                disc::systemFor(slug).change != disc::Change::Automatic) {
                // By the discs' own numbers (disc.h), so a disc missing on
                // RomM reads "Disc 1 of 4  ·  Disc 2 missing".
                const std::vector<disc::Disc> ds =
                    fresh ? disc::fromNames(disc::plan(f.files).discNames)
                          : std::vector<disc::Disc>{};
                const int count = fresh ? (ds.size() >= 2 ? disc::highest(ds) : 0)
                                        : disc::knownCount(who, romId);
                int n = disc::lastDisc(who, romId);
                if (fresh ? !disc::byNumber(ds, n) : (n < 1 || n > count))
                    n = ds.empty() ? 1 : ds.front().number;
                if (count >= 2) facts.disc = disc::ofText(n, count);
                // A DISC THE NAMES NUMBER AND RomM DOES NOT HAVE, said:
                // "Disc 2 missing". Only when RomM answered.
                if (fresh && count >= 1) {
                    const std::vector<int> gone = disc::missing(disc::plan(f.files).discNames);
                    if (!gone.empty()) {
                        std::string m = gone.size() == 1 ? "Disc " : "Discs ";
                        for (size_t k = 0; k < gone.size(); ++k)
                            m += (k ? ", " : "") + std::to_string(gone[k]);
                        m += " missing";
                        facts.disc += (facts.disc.empty() ? "" : "  \xC2\xB7  ") + m;
                    }
                }
            }
        }
        // TIME PLAYED (#128): RomM's total plus what this console has not
        // sent yet; with no server, the last total RomM gave. Nothing when
        // neither is known, rather than a number that is only part of it.
        {
            int64_t ms = 0;
            std::string perr;
            bool have = !romm::serverAway() && liveClient.fetchPlayedMs(romId, &ms, &perr);
            if (have) playtime::remember(who, romId, ms);
            else have = playtime::known(who, romId, &ms);
            if (have) facts.played = playtime::describe(ms + playtime::owedMs(who, romId));
        }
        // THE GAME'S OWN SAVE, the one a start would continue from, by the
        // launch's own rule (savepick.h). "Saved today, 8:17 PM". RomM's, in
        // a save channel or from before them, or its copy offline
        // (listSaves); or this console's own when that is newer and still
        // waiting to upload (#88).
        std::string savedAt;
        if (!saveTag.empty()) {
            SaveFetch onRomm;
            listSaves(liveClient, who, romId, channelFiles, saveTag.c_str(), &onRomm);
            if (onRomm.listed) savedAt = savepick::pickedAt(onRomm.pick, onRomm.oldRowAt);
            rememberChannelFiles(romId, onRomm.channelFiles);
        }
        for (const cache::Owed& o : cache::owed(who)) {
            if (o.romId != romId || o.isState || o.isScreenshot) continue;
            struct stat st;
            if (::stat(o.localPath.c_str(), &st) == 0 && isoUtc(st.st_mtime) > savedAt)
                savedAt = isoUtc(st.st_mtime);
        }
        // And its snapshot still owed with a save of this console's
        // (savepush.h), dated when the save was made; not RomM's own from
        // before channels on its way into one, which RomM already dated.
        if (cache::OwedPush push; cache::owedPush(who, romId, &push) && push.hasSave &&
                                  !push.fromOldRows() &&
                                  isoUtc(static_cast<time_t>(push.madeAt)) > savedAt)
            savedAt = isoUtc(static_cast<time_t>(push.madeAt));
        if (!savedAt.empty()) {
            std::string w = stateWhen(savedAt);
            if (w.rfind("Today", 0) == 0 || w.rfind("Yesterday", 0) == 0)
                w[0] = static_cast<char>(std::tolower(static_cast<unsigned char>(w[0])));
            if (!w.empty()) saveWhen = "Saved " + w;
        }
        // THE NEWEST THREE STATES, as the game offers them
        // (savepush::offeredStates): the three newest under the console's
        // own name on RomM, wherever they are there, with the ones made here
        // and still owed. With RomM away, not answering or too old for save
        // channels (romm::serverTakesSaves), or for a core whose states never
        // leave the console, this console's own files.
        std::vector<romm::Asset> rows;
        err.clear();
        const bool listed = !tag.empty() && romm::serverTakesSaves() &&
                            liveClient.fetchStates(romId, &rows, &err);
        if (!err.empty()) std::fprintf(stderr, "[detail] states: %s\n", err.c_str());
        std::vector<std::string> localPaths;
        for (const savepush::OfferedState& o :
             savepush::offeredStates(who, romId, tag, stateDir, listed ? &rows : nullptr)) {
            int id = o.id;
            if (!o.path.empty()) {
                localPaths.push_back(o.path);
                id = -static_cast<int>(localPaths.size());
            }
            out.push_back({id, o.picture, o.madeMs ? stateWhen(isoOfMs(o.madeMs)) : std::string()});
        }
        std::lock_guard<std::mutex> lk(detailStates.m);
        detailStates.romId = romId;
        detailStates.list = std::move(out);
        detailStates.localPaths = std::move(localPaths);
        detailStates.saveWhen = std::move(saveWhen);
        detailStates.facts = std::move(facts);
        detailStates.ready = true;
        detailStates.busy = false;
    });
}

// Which emulator Play would run for this game decides whose states are
// offered: another emulator's state does not load, it hangs.
void App::loadDetailStates(int romId) {
    for (const auto& g : games) {
        if (g.id != romId) continue;
        const catalog::Coverage cov = catalog::coverageFor(g);
        if (!liveClient.haveToken()) return;
        // The facts are asked for every game, playable or not; the states
        // and the save only where there is a core to have written them.
        // Guest's never leave the console (guest.h), so they are the ones here.
        const bool travel = cov.core && !storage::currentUser().guest();
        const char* tag = travel && catalog::snapshotsAllowed(cov.core, g.platformSlug)
            ? catalog::emulatorTag(cov.core) : nullptr;
        const char* saveTag = travel ? catalog::saveTag(cov.core) : nullptr;
        detailStates.wantRom = romId;
        detailStates.wantTag = tag ? tag : "";
        detailStates.wantSaveTag = saveTag ? saveTag : "";
        detailStates.wantSlug = g.platformSlug;
        detailStates.wantStateDir =
            cov.core && catalog::snapshotsAllowed(cov.core, g.platformSlug)
                ? storage::statesDir(storage::currentUser(), g.platformFsSlug, romId, cov.core)
                : std::string();
        startDetailStates();
        return;
    }
}

void App::pumpDetailStates() {
    if (detailStates.ready.exchange(false)) {
        std::lock_guard<std::mutex> lk(detailStates.m);
        if (here() == Screen::Detail && detailScreen.game().romId == detailStates.romId) {
            detailScreen.setStates(detailStates.list);
            detailLocalStates = detailStates.localPaths;
            detailScreen.setSaveWhen(detailStates.saveWhen);
            detailScreen.setFacts(detailStates.facts);
            detailScreen.detailsArrived();
        }
    }
    startDetailStates();
    if (detailStates.stale && uploader.pending() == 0) {
        detailStates.stale = false;
        if (here() == Screen::Detail) loadDetailStates(detailScreen.game().romId);
    }
}

void App::fetchManual(int romId, const std::string& manualPath, const std::string& to,
                      bool forViewer) {
    {
        std::lock_guard<std::mutex> lk(manualFetch.m);
        manualFetch.jobs.push_back({romId, manualPath, to, forViewer});
    }
    manualFetch.cv.notify_all();
    if (manualFetch.th.joinable()) return;
    manualFetch.th = std::thread([this]() {
        std::unique_lock<std::mutex> lk(manualFetch.m);
        for (;;) {
            manualFetch.cv.wait(lk, [this] { return manualFetch.stop || !manualFetch.jobs.empty(); });
            if (manualFetch.stop) return;
            const ManualFetch::Job job = manualFetch.jobs.front();
            manualFetch.jobs.pop_front();
            lk.unlock();
            bool ok = storage::exists(job.to) && manual::looksLikePdf(job.to);
            if (!ok) {
                std::string err;
                ok = fetchManualFile(
                    liveClient, job.from, job.to,
                    [this] {
                        std::lock_guard<std::mutex> g(manualFetch.m);
                        return !manualFetch.stop;
                    },
                    &err);
                if (ok)
                    std::fprintf(stderr, "[manual] fetched %s\n", job.to.c_str());
                else
                    std::fprintf(stderr, "[manual] could not fetch the manual of %d: %s\n",
                                 job.romId, err.c_str());
            }
            lk.lock();
            if (job.forViewer) {
                manualFetch.done = true;
                manualFetch.doneRom = job.romId;
                manualFetch.donePath = job.to;
                manualFetch.doneOk = ok;
            }
        }
    });
}

// A MANUAL IS A PDF (#484, ROMM-06): RomM's docs say so (using/uploads), and
// the viewer reads nothing else. A .md or .txt one, which RomM's own code also
// takes, was offered on the game's page and never opened, and a game on a
// drive fetched it and threw it away at every launch. So it is no manual.
static bool pdfManual(const std::string& path) {
    if (path.size() < 4) return false;
    std::string end = path.substr(path.size() - 4);
    for (char& ch : end) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return end == ".pdf";
}

// A GAME THAT IS ON A DRIVE GETS ITS MANUAL BESIDE IT, when it lands and
// whenever it starts without one (a game downloaded before #364), so it
// can be read with no server. Only while the server is here.
void App::manualBeside(int romId, const std::string& entryPath) {
    if (romm::serverAway() || entryPath.empty()) return;
    for (const auto& g : games) {
        if (g.id != romId) continue;
        if (!pdfManual(g.manualPath) || !cache::findManual(romId).empty()) return;
        const std::string title = g.name.empty() ? g.fsName : g.name;
        fetchManual(romId, g.manualPath, cache::manualPathFor(entryPath, romId, title),
                    false);
        return;
    }
}

void App::openManual() {
    const screens::GameDetail& g = detailScreen.game();
    if (!g.hasManual) {
        sound::play(sound::Cue::Edge);
        return;
    }
    if (manualView.romId() != g.romId) {
        manualView.open(g.romId, renderer.scale());
        const std::string onDisk = cache::findManual(g.romId);
        if (!onDisk.empty()) {
            manualView.setFile(onDisk);
        } else if (!detailManualPath.empty() && !romm::serverAway()) {
            const cache::Placement placed = cache::find(g.romId);
            fetchManual(g.romId, detailManualPath,
                        placed.present ? cache::manualPathFor(placed.entryPath, g.romId,
                                                              detailManualTitle)
                                       : kManualTemp,
                        true);
        } else {
            manualView.setFailed();
        }
        std::fprintf(stderr, "[manual] opened for %d (%s)\n", g.romId,
                     onDisk.empty() ? "fetching" : onDisk.c_str());
    }
    manualShown = true;
    manualSlide.retarget(1.0f, kManualSlide);
    sound::play(sound::Cue::Activate);
}

void App::closeManual() {
    manualShown = false;
    manualSlide.retarget(0.0f, kManualSlide);
    sound::play(sound::Cue::Back);
}

// The page was left, or a game started: the pages go, and a manual
// fetched only to be read goes with them.
void App::forgetManual() {
    manualView.close();
    manualShown = false;
    manualSlide.settle(0.0f);
    detailScreen.setSlide(0.0f);
    ::unlink(kManualTemp.c_str());
}

// Where Play would be on a game's page, what it says instead when the game
// does not play here.
static std::string whyNotPlayable(const catalog::Coverage& cov) {
    return cov.reason ? cov.reason : "Not playable on this console";
}

void App::openDetail(int cardIndex) {
    if (cardIndex < 0 || cardIndex >= static_cast<int>(cards.size())) return;
    // Before the game is asked whether it plays, so a gun or a Wii Remote that
    // comes or goes after is followed (followWhatPlaysOnDetail).
    detailPlaysSeen = whatPlaysNow();
    screens::GameDetail d;
    d.cardIndex = cardIndex;
    d.romId = cards[cardIndex].id;
    d.title = cards[cardIndex].title;
    d.cover = cards[cardIndex].cover;
    d.coverLarge = cards[cardIndex].coverLarge;
    d.art = cards[cardIndex].art;
    std::string raHash, raPlatform;
    bool raReadable = true;
    for (const auto& g : games) {
        if (g.id != d.romId) continue;
        raHash = g.raHash;
        raPlatform = g.platformSlug;
        d.platform = catalog::systemName(g);
        d.sizeBytes = g.sizeBytes;
        const catalog::Coverage cov = catalog::coverageFor(g);
        raReadable = !cov.core || ra::coreReadable(cov.core, cov.arcade);
        // FORK (handheld): and an emulator that is an app of its own, not installed yet, still lets
        // Play be pressed: the press offers its download page (launch.cpp) instead of a dead line.
        d.playable = cov.support == catalog::Support::Playable ||
                     (cov.support == catalog::Support::NotInstalled && cov.core &&
                      !platform::emulatorInstallUrl(cov.core).empty());
        d.reason = whyNotPlayable(cov);
        detailManualPath = pdfManual(g.manualPath) ? g.manualPath : std::string();
        detailManualTitle = g.name.empty() ? g.fsName : g.name;
        break;
    }
    d.kept = cache::isKeptBy(storage::currentUser(), d.romId);
    // A MANUAL (#364): RomM has one and can be asked, or one is on a
    // drive beside the game.
    d.hasManual = (!detailManualPath.empty() && !romm::serverAway()) ||
                  !cache::findManual(d.romId).empty();
    // A favourite if Home has it, or the person's list does (a game this
    // console cannot play is on the list but not on Home), or a press not
    // yet sent says so.
    d.canFavorite = !storage::currentUser().guest();
    d.favorite = std::find(favorites.begin(), favorites.end(), cardIndex) != favorites.end();
    if (const storage::User& who = storage::currentUser(); who.valid()) {
        const std::vector<int> list = favoriteList(who);
        if (std::find(list.begin(), list.end(), d.romId) != list.end()) d.favorite = true;
        const std::map<int, bool> owedFav = favOwed(who);
        if (auto it = owedFav.find(d.romId); it != owedFav.end()) d.favorite = it->second;
    }
    const int romId = d.romId;
    // A GAME OPENED FROM SEARCH'S RESULTS CLOSES ITS KEYBOARD. Up from the
    // keys leaves them open below the results, so typing can go on; left
    // open over the page they took every press until B (MMagTech on the
    // TV, 2026-10-06). Closed here, as the page comes, and not at the press:
    // the frame Search fades from is copied with the keyboard in it
    // (drawKeyboardAndDissolve), so nothing vanishes before the fade. B
    // from the page brings it back (takePendingSwitch).
    if (here() == Screen::Search && keyboard.isOpen()) keyboard.cancel();
    detailScreen.open(std::move(d));
    stack.push_back(Screen::Detail);
    loadDetailStates(romId);

    // RETROACHIEVEMENTS (#74), only for somebody signed in. A platform
    // RetroAchievements does not cover, or a game RomM has no hash for,
    // has none, and no cup, without asking anybody.
    detailAch = ra::GameList{};
    detailAchRom = romId;
    if (ra::signedIn()) {
        screens::DetailScreen::Achievements a;
        a.show = true;
        if (raHash.empty() || ra::consoleFor(raPlatform) == 0 || !raReadable) {
            a.known = a.none = true;
            detailScreen.setAchievements(a);
        } else {
            detailScreen.setAchievements(a);
            ra::fetchList(raHash, [&, romId](const ra::GameList& l) {
                if (here() != Screen::Detail || detailScreen.game().romId != romId) return;
                detailAch = l;
                screens::DetailScreen::Achievements got;
                got.show = true;
                // Not asked and nothing kept (offline, first visit): no
                // cup, rather than a guess.
                got.known = true;
                got.unavailable = !l.known;
                got.none = !l.known || l.none || l.total == 0;
                got.unlocked = l.unlocked;
                got.total = l.total;
                detailScreen.setAchievements(got);
            });
        }
    }
}

// A GAME'S PAGE FOLLOWS WHAT PLAYS (App::whatPlaysNow). An arcade
// light-gun game (#575 rule 8): Play while a gun its emulator is handed is
// there to play with (plugged in, and nobody streaming), "Needs a light gun"
// otherwise. A Wii game that needs a Remote (#781): Play while one is on,
// "Turn on a Wii Remote" otherwise. A game RomM has to convert (#877): Play
// while RomM converts, "Needs conversion turned on in RomM" otherwise. The
// page asks again (catalog::coverageFor) each time that changes while it is
// open. Asked only as it opened, it kept Play after its only gun was unplugged, and Play then refused with a sound and no word; a gun
// plugged in left "Needs a light gun" until the page was opened again. Not
// while this game is downloading or starting: its progress, and the Stop on
// it, are on the rows; asked again once that is over.
void App::followWhatPlaysOnDetail() {
    const int romId = detailScreen.game().romId;
    if ((launchJob.busy() || launchJob.waiting()) && launchJob.romId == romId) return;
    detailPlaysSeen = whatPlaysNow();
    for (const auto& g : games) {
        if (g.id != romId) continue;
        const catalog::Coverage cov = catalog::coverageFor(g);
        const bool playable = cov.support == catalog::Support::Playable;
        const std::string reason = whyNotPlayable(cov);
        const screens::GameDetail& shown = detailScreen.game();
        if (playable == shown.playable && (playable || reason == shown.reason)) return;
        std::fprintf(stderr, "[detail] %s: %s, what plays here having changed\n",
                     shown.title.c_str(), playable ? "Play" : reason.c_str());
        detailScreen.setPlayable(playable, reason);
        // Its states and its save, asked for only where there is an
        // emulator to have written them (loadDetailStates).
        if (playable) loadDetailStates(romId);
        return;
    }
}

void App::openDetailSoon(int cardIndex) {
    if (shotMode) openDetail(cardIndex);
    else pendingDetail = cardIndex;
}

// ON A GAME'S PAGE THE SHOULDERS ARE THE MANUAL'S (#364): R1 slides it
// in, L1 slides it back, and the other way is the edge. Nothing while a
// question or a panel is over the page. False off a game's page.
auto App::shoulderOnPage(int dir) -> bool {
    if (here() != Screen::Detail) return false;
    if (pinScreen.isOpen() || choiceScreen.isOpen() || raList.isOpen() ||
        downloadsPanel.isOpen())
        return true;
    if (dir > 0) {
        if (manualShown) sound::play(sound::Cue::Edge);
        else openManual();
    } else {
        if (manualShown) closeManual();
        else sound::play(sound::Cue::Edge);
    }
    return true;
}

// The launch screen is told what its own game is doing. Only its
// own: a background download of something else belongs in the bar's
// corner, not on this game's Play button.
void App::showDetailProgress() {
    screens::DetailScreen::Progress prog;
    if (launchJob.busy() && launchJob.busyFor >= kProgressDelay &&
        launchJob.romId == detailScreen.game().romId) {
        prog.active = true;
        // WHICH ROW LIT UP IS DECIDED BY WHAT WAS PRESSED. A download
        // started by "Download and keep" must not make Play look busy,
        // and a Play that joined a running download must.
        prog.action = launchJob.playWhenReady ? screens::Action::Play
                                              : screens::Action::Download;
        prog.got = launchJob.got.load();
        prog.total = launchJob.total.load();
        prog.unpacking =
            launchJob.stage.load() == LaunchJob::Stage::Unpacking;
        prog.installing =
            launchJob.stage.load() == LaunchJob::Stage::Installing;
        prog.settingUpWindows =
            launchJob.stage.load() == LaunchJob::Stage::SettingUpWindows;
        prog.converting =
            launchJob.stage.load() == LaunchJob::Stage::Converting;
        prog.converts = launchJob.converts.load();
    }
    detailScreen.setProgress(prog);
}

void App::tickDetail(float dt) {
    detailScreen.tick(dt);
    if (here() == Screen::Detail && whatPlaysNow() != detailPlaysSeen)
        followWhatPlaysOnDetail();
    // THE MANUAL (#364): gone with its page, or when a game starts;
    // otherwise it slides, and its file arrives.
    if (manualView.isOpen() &&
        (playing || here() != Screen::Detail ||
         detailScreen.game().romId != manualView.romId()))
        forgetManual();
    {
        std::lock_guard<std::mutex> lk(manualFetch.m);
        if (manualFetch.done) {
            manualFetch.done = false;
            if (manualView.isOpen() && manualFetch.doneRom == manualView.romId()) {
                if (manualFetch.doneOk) manualView.setFile(manualFetch.donePath);
                else manualView.setFailed();
            } else if (manualFetch.donePath == kManualTemp) {
                ::unlink(kManualTemp.c_str());
            }
        }
    }
    manualSlide.tick(dt);
    manualView.tick(dt);
    detailScreen.setSlide(-manualSlide.value() * ui::kCanvasWidth);
}
