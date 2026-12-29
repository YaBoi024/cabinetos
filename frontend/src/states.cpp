#include "states.h"

#include <dirent.h>
#include <sys/stat.h>

#include <algorithm>
#include <cstdio>
#include <ctime>

#include "core.h"
#include "disc.h"
#include "discs.h"
#include "fileio.h"
#include "app.h"
#include "proc.h"
#include "ps2.h"
#include "savepush.h"
#include "screenparts.h"
#include "statefile.h"
#include "storage.h"
#include "timewords.h"
#include "wiiremote.h"

// A SAVE STATE GOES IN ON ITS OWN DISC (#162 item 9). The disc is in the
// state's name ("(Disc 2)"), so a state from any device carries it; it is
// put in before the state, because only PS1's core restores it by itself.
//
// A CORE WITH NO DRIVE (3DO) CANNOT TAKE ANOTHER DISC'S STATE: the state is
// the machine without its disc, and nothing can put that disc in, so it
// would run on in the wrong disc's data. It is refused and the notice names
// its disc; Insert and restart on that disc, then Load latest state.
static int gStateOnDisc = 0;   // set when a state was refused for its disc
bool loadStateOnItsDisc(GameSession& sess, const std::string& name,
                        const std::vector<uint8_t>& bytes) {
    gStateOnDisc = 0;
    cab::Core& core = cab::Core::shared();
    int discWithState = -1;
    if (!sess.discs.empty() && sess.discChange == disc::Change::Insert) {
        const int want = disc::discInStateName(name);
        // PCSX2 PUTS THE DISC IN WITH THE STATE (#871), so one it refuses, or
        // a memory card still saving, leaves the game on the disc it had.
        if (want > 0 && want != sess.disc) {
            if (core.isPs2()) discWithState = discIndexOf(sess, want);
            else discSwapNow(sess, want, "for the state");
        }
    }
    // GAMECUBE (#872): Dolphin neither keeps the disc in a state nor checks it.
    if (!sess.discs.empty() && sess.discChange == disc::Change::Automatic) {
        const int want = disc::discInStateName(name);
        if (want > 0 && want != gameCubeDiscNow(sess) && !gameCubeDiscIn(sess, want)) {
            gStateOnDisc = want;
            return false;
        }
    }
    if (!sess.discs.empty() && sess.discChange == disc::Change::StartOver) {
        const int want = disc::discInStateName(name);
        if (want > 0 && want != sess.disc) {
            std::fprintf(stderr, "[disc] the state is on disc %d, disc %d is in: not loaded\n",
                         want, sess.disc);
            gStateOnDisc = want;
            return false;
        }
    }
    // THE CORE'S BYTES, AND THE ACHIEVEMENT PROGRESS BESIDE THEM when the
    // state carries it (#279, statefile.h): RetroArch's blocks, or core
    // data alone, as every state before #279 is.
    statefile::Parts parts;
    if (!statefile::split(bytes, &parts)) return false;
    const bool ok =
        parts.wrapped
            ? core.loadState(std::vector<uint8_t>(parts.core, parts.core + parts.coreSize),
                             discWithState)
            : core.loadState(bytes, discWithState);
    if (ok && !sess.discs.empty()) syncDiscFromCore(sess);
    // The memory jumped, and what each achievement was waiting for with it.
    if (ok) ra::stateLoaded(parts.progress, parts.progressSize);
    // The game is past its start, so a Balance Board need not wait (#866).
    if (ok) wiiremote::holdBoards(false);
    return ok;
}

std::string stateRefusedText() {
    if (cab::Core::shared().isPs2() && ps2::cardBusy()) return kCardBusy;
    return gStateOnDisc > 0 ? "That state is on Disc " + std::to_string(gStateOnDisc)
                            : std::string("Couldn't load that state");
}

// The moment a press is named by: the UTC time to the millisecond with its
// separators dashed, "2026-09-26 17-45-12-345", and the same in milliseconds
// since 1970.
static std::string pressStamp(int64_t* ms = nullptr) {
    struct timespec ts{};
    clock_gettime(CLOCK_REALTIME, &ts);
    struct tm utc{};
    gmtime_r(&ts.tv_sec, &utc);
    char stamp[48];
    const size_t n = std::strftime(stamp, sizeof stamp, "%Y-%m-%d %H-%M-%S", &utc);
    std::snprintf(stamp + n, sizeof stamp - n, "-%03ld", ts.tv_nsec / 1000000L);
    if (ms) *ms = static_cast<int64_t>(ts.tv_sec) * 1000 + ts.tv_nsec / 1000000;
    return stamp;
}

// The game's own frame as a press has it, null when there is none to read.
static std::shared_ptr<cab::FrameRead> frameNow() {
    auto frame = std::make_shared<cab::FrameRead>();
    if (!cab::Core::shared().readFrame(*frame)) return nullptr;
    return frame;
}

// WHAT THE PRESS LEAVES IS WRITTEN BY A WORKER (#726, presswriter.h), which
// says so once it is on the drive. Here only what needs the core: its state,
// and its frame.
void saveStateNow(GameSession& sess, PressWriter& files, MenuNotice& notice) {
    cab::Core& core = cab::Core::shared();
    if (sess.discInserting) {
        notice.say("Not while the disc is changing", Tone::Info);
        return;
    }
    // GAMECUBE CHANGES ITS OWN DISCS, so which one is in is asked now, and a
    // state that could not say its disc is not made (#872).
    const bool ownDiscs =
        !sess.discs.empty() && sess.discChange == disc::Change::Automatic;
    const int onDisc = ownDiscs ? gameCubeDiscNow(sess) : sess.disc;
    if (ownDiscs && onDisc == 0) {
        std::fprintf(stderr, "[state] which GameCube disc is in could not be read\n");
        notice.say("Couldn't save the state", Tone::Problem);
        return;
    }
    PressWriter::State st{{}, {}, sess.stateDir, "", 0, sess, storage::currentUser(), nullptr};
    // A REFUSAL IS A FAILURE, NOT A SYSTEM WITHOUT STATES (#222). A core
    // with no states at all says a size of 0 (Game & Watch, VeMUlator), and
    // that is still "No save states". One that has them and would not make
    // this one (Flycast's "Serializer overflow", #222) failed, and says so.
    if (!core.saveState(st.core) || st.core.empty()) {
        if (core.isPs2() && ps2::cardBusy()) {
            notice.say(kCardBusy, Tone::Info);
        } else if (core.stateSize() == 0) {
            std::fprintf(stderr, "[state] this core cannot serialize\n");
            notice.say("No save states for this system", Tone::Info);
        } else {
            std::fprintf(stderr, "[state] the core would not make this state\n");
            notice.say("Couldn't save the state", Tone::Problem);
        }
        return;
    }
    // WITH THE ACHIEVEMENT PROGRESS (#279), as RetroArch's states carry it,
    // so a state resumed here or on another console goes on counting where
    // it stopped. None to carry, and the core's bytes go alone, as before.
    st.progress = ra::progress();
    // Named with a timestamp because states accumulate on purpose; a save
    // overwrites, a state does not.
    //
    // CABINET'S NAME, TO THE CHARACTER (#99, MMagTech 2026-09-26): the game's
    // file name without its extension, then the moment (pressStamp), "Super
    // Mario World (USA) [2026-09-26 17-45-12-345]" (TVPlayerView.swift,
    // stateFileStem). It was the title and local time to the second, so a
    // list of states read differently depending on where each was made.
    // Nothing here reads the name back: the newest local state is found by
    // date.
    //
    // RomM's own rewrite of the name, so the state on the drive and on RomM
    // have one name (#484, ROMM-02).
    std::string base =
        rommKeptStem(sess.fsStem.empty() ? sanitisedStem(sess.title) : sess.fsStem);
    // AND ITS DISC, on a game with several (#162): "Panzer Dragoon (Disc 2)
    // [...]". It travels with the state, so loading it puts that disc in.
    if (!sess.discs.empty()) base += disc::stateNamePart(onDisc);
    st.stem = base + " [" + pressStamp(&st.madeMs) + "]";
    // THE PICTURE (#99): the game's own frame, the menu not in it, upright
    // and in the shape the TV shows it in (#725). Kept beside the state, so a
    // state that has to wait for the server still has it when it goes. A
    // state without one is still a state: nothing here stops the save.
    st.frame = frameNow();
    if (!st.frame) std::fprintf(stderr, "[state] no picture for this state\n");
    files.save(std::move(st));
}

// A SCREENSHOT (#79): the shortcut button and Y. The game's own frame, as a
// state's picture is (the menu is never in it), saved on this console first
// and then sent to this person's gallery on RomM, retried like a save when
// RomM is away. Named as a state is, the game's file name and the UTC time,
// so two never collide. No gallery on the console: they are seen and
// deleted in RomM (decided 2026-09-27).
void screenshotNow(GameSession& sess, PressWriter& files, MenuNotice& notice) {
    std::shared_ptr<cab::FrameRead> frame = frameNow();
    if (!frame) {
        std::fprintf(stderr, "[screenshot] no picture to take\n");
        notice.say("No screenshots for this system", Tone::Info);
        return;
    }
    // RomM's own rewrite of the name, so the screenshot on the drive and on
    // RomM have one name (#484, ROMM-02).
    const std::string base =
        rommKeptStem(sess.fsStem.empty() ? sanitisedStem(sess.title) : sess.fsStem);
    const storage::User who = storage::currentUser();
    files.take({storage::screenshotsDir(who) + "/" + std::to_string(sess.romId),
                base + " [" + pressStamp() + "].png", sess.romId, who, std::move(frame)});
}

// Load latest state, from the pause menu or a shortcut. NOT BEFORE A STATE
// STILL BEING WRITTEN IS ON THE DRIVE (#726): the newest there is that one,
// and a load begun now would take the one before it. Begun by
// loadWaitingState, a frame after it is marked.
void App::loadLatestState() {
    if (!pressWriter.saving()) {
        beginLoadLatestState(stateLoad, session, liveClient, menuNotice);
        return;
    }
    loadAfterSave = true;
    menuNotice.say("Loading\xE2\x80\xA6", Tone::Busy);
}

void App::loadWaitingState() {
    if (!loadAfterSave || pressWriter.saving()) return;
    loadAfterSave = false;
    if (playing) beginLoadLatestState(stateLoad, session, liveClient, menuNotice);
}

static std::string newestLocalState(const GameSession& sess);

// `wantId`: a particular state, picked on the launch screen, rather than the
// newest. Everything else is the same, the fallback included.
void beginLoadLatestState(StateLoad& load, GameSession& sess,
                          romm::Client& client, MenuNotice& notice, int wantId,
                          bool quiet) {
    if (load.running.load()) return;
    if (sess.discInserting) {
        if (!quiet) notice.say("Not while the disc is changing", Tone::Info);
        return;
    }

    load.quiet = quiet;
    if (!quiet) notice.say("Loading\xE2\x80\xA6", Tone::Busy);
    if (sess.stateTag.empty()) {
        // THIS SYSTEM'S STATES NEVER LEAVE THE CONSOLE, so the newest one here
        // IS the latest. Until 2026-09-23 this refused outright — so on NES,
        // SNES, N64 and six others Save state wrote a state that Load latest
        // state would then refuse to find.
        const std::string local = newestLocalState(sess);
        const std::vector<uint8_t> bytes =
            local.empty() ? std::vector<uint8_t>{} : cab::readBytes(local);
        if (bytes.empty()) {
            std::fprintf(stderr, "[state] no settled tag and nothing saved here\n");
            if (!quiet) notice.say("No saved state for this game", Tone::Info);
            return;
        }
        const bool ok = loadStateOnItsDisc(sess, local, bytes);
        std::fprintf(stderr, "[state] local-only %s -> %s\n", local.c_str(),
                     ok ? "restored" : "REFUSED");
        notice.say(ok ? "State loaded" : stateRefusedText(), ok ? Tone::Done : Tone::Problem);
        load.loaded = ok;
        return;
    }
    if (load.worker.joinable()) load.worker.join();
    load.running = true;
    load.ready = false;
    load.serverFailed = false;
    const int romId = sess.romId;
    const std::string tag = sess.stateTag;
    const std::string stateDir = sess.stateDir;
    const storage::User who = storage::currentUser();
    load.worker = std::thread([&load, &client, romId, tag, wantId, stateDir, who]() {
        // READY BEFORE NOT RUNNING (#484, PLAY-16): loadPendingStates ends a
        // launch-screen wait when both read false, so in the other order a
        // frame between the two stores ran the game one frame before the
        // state was applied.
        auto done = [&load] {
            load.ready = true;
            load.running = false;
        };
        // RomM's bytes of a state, by its id. None (RomM away, or the state
        // gone): this machine's own newest is what is left, and it is better
        // than a refusal.
        auto fromRomm = [&](int id, const std::string& name) {
            load.data = client.fetchAsset("states", id);
            load.note = name;
            if (load.data.empty()) {
                load.note = name + " did not come down from RomM";
                load.serverFailed = true;
                load.tryLocal = true;
            }
        };
        // A STATE PICKED ON THE LAUNCH SCREEN, by its id on RomM.
        if (wantId) {
            fromRomm(wantId, "state " + std::to_string(wantId));
            done();
            return;
        }
        // THE NEWEST THE GAME OFFERS (savepush::offeredStates): the newest
        // under the console's own name on RomM, wherever it is there, or one
        // made here and still owed; off this console when it has the file,
        // else down from RomM by its id. Only this core's: a state from
        // another emulator does not fail cleanly, it boots something that
        // looks like the game and is not. With RomM away, not answering or
        // too old for save channels (romm::serverTakesSaves), this console's
        // own files.
        std::vector<romm::Asset> rows;
        std::string err;
        const bool asks = romm::serverTakesSaves();
        const bool listed = asks && client.fetchStates(romId, &rows, &err);
        const std::vector<savepush::OfferedState> offered =
            savepush::offeredStates(who, romId, tag, stateDir, listed ? &rows : nullptr);
        const savepush::OfferedState* top = offered.empty() ? nullptr : &offered.front();
        // A RomM TOO OLD FOR SAVE CHANNELS is not asked, and nothing is said
        // of it (decision 7 of 2026-11-15): this console's own are all there
        // are, so none is "No saved state", never "Couldn't reach RomM".
        if (!top && !listed && (asks || romm::serverAway())) {
            // RomM could not be asked and this console has none, which is
            // Cabinet's offline case by another name.
            load.note = err.empty() ? "RomM is away" : err;
            load.serverFailed = true;
            load.tryLocal = true;
        } else if (top && !top->path.empty()) {
            load.data = cab::readBytes(top->path);
            load.note = top->path;
            if (load.data.empty()) load.tryLocal = true;
        } else if (top) {
            fromRomm(top->id, top->fileName);
        } else {
            load.note = "none for " + tag;
            load.tryLocal = true;
        }
        done();
    });
}

// The newest .state file this console wrote for this game, or empty.
//
// THE FALLBACK, NOT THE FIRST CHOICE (settled 2026-09-21, from Cabinet's
// `TVPlayerView.loadLatestState`: "offline falls back to the newest local
// state, online the server stays the source of truth"). States live on RomM
// so that "latest" means latest across every device a person owns, and the
// game offers the newest of its own on RomM, wherever it is there, with what
// this console made since (savepush.h). This file is read only when that
// cannot be had.
static std::string newestLocalState(const GameSession& sess) {
    DIR* d = ::opendir(sess.stateDir.c_str());
    if (!d) return {};
    std::string best;
    time_t bestAt = 0;
    while (struct dirent* e = ::readdir(d)) {
        const std::string name = e->d_name;
        if (name.size() < 7 || name.compare(name.size() - 6, 6, ".state") != 0) continue;
        const std::string full = sess.stateDir + "/" + name;
        struct stat st;
        if (::stat(full.c_str(), &st) != 0 || !S_ISREG(st.st_mode)) continue;
        if (best.empty() || st.st_mtime > bestAt) { best = full; bestAt = st.st_mtime; }
    }
    ::closedir(d);
    return best;
}

// Called once per frame. Applying the state is the only part that touches the
// core, so it happens here and nowhere else.
void pumpStateLoad(StateLoad& load, GameSession& sess,
                   MenuNotice& notice) {
    if (!load.ready.load()) return;
    load.ready = false;
    if (load.worker.joinable()) load.worker.join();
    if (load.data.empty()) {
        std::fprintf(stderr, "[state] %s\n", load.note.c_str());
        // THE FALLBACK. The server had nothing for this core or could not be
        // asked; this machine's own newest state is what is left. Read here
        // rather than on the worker because loading one touches the core.
        if (load.tryLocal) {
            load.tryLocal = false;
            if (const std::string local = newestLocalState(sess); !local.empty()) {
                const std::vector<uint8_t> bytes = cab::readBytes(local);
                if (!bytes.empty()) {
                    const bool ok = loadStateOnItsDisc(sess, local, bytes);
                    std::fprintf(stderr, "[state] fell back to local %s -> %s\n",
                                 local.c_str(), ok ? "restored" : "REFUSED");
                    notice.say(ok ? "State loaded" : stateRefusedText(),
                               ok ? Tone::Done : Tone::Problem);
                    load.loaded = ok;
                    return;
                }
            }
        }
        // NOT `note` itself, which is a line for the journal ("none for
        // gambatte-native (3 for other emulators)", or a server error) and was
        // shown on the television raw until 2026-09-23. It stays in the log
        // above; the person gets the sentence that means the same thing.
        if (!load.quiet)
            notice.say(load.serverFailed ? "Couldn't reach RomM" : "No saved state for this game",
                       load.serverFailed ? Tone::Problem : Tone::Info);
        return;
    }
    const bool ok = loadStateOnItsDisc(sess, load.note, load.data);
    std::fprintf(stderr, "[state] %s (%zu bytes) -> %s\n", load.note.c_str(),
                 load.data.size(), ok ? "restored" : "REFUSED");
    // A REFUSED state is the one that matters most. It means the bytes were
    // found and the core would not take them, which is a different problem from
    // there being none — and silently carrying on with the game running from
    // where it was is indistinguishable from nothing having happened.
    notice.say(ok ? "State loaded" : stateRefusedText(), ok ? Tone::Done : Tone::Problem);
    load.loaded = ok;
    load.data.clear();
}

// ---- Play from a state, on a game's page ---------------------------------
// A member of the App (app.h), moved out of apply in batch (e).

void App::playFromState(const screens::Result& res) {
    if (refuseStartWithoutController(detailScreen.game().romId)) return;
    sound::play(sound::Cue::Activate);
    std::fprintf(stderr, "[detail] play from state %d\n", res.value);
    // Negative: one of this console's own states, by its file.
    const bool local = res.value < 0 &&
                       static_cast<size_t>(-res.value) <= detailLocalStates.size();
    // SET ONLY WHEN THE PRESS COUNTS, and then in place of what an earlier
    // press of the same launch asked for (#484). A press refused because
    // another game is downloading cleared that game's picked state, and two
    // picks on a joined download loaded both, one over the other.
    if (!launchById(detailScreen.game().romId)) return;
    launchJob.startedByPad = lastPressPad;   // it leads the game (LaunchJob::startedByPad)
    forgetLaunchAsks();
    if (local) {
        pendingStatePath = detailLocalStates[static_cast<size_t>(-res.value) - 1];
        // ON THE STATE'S OWN DISC (#162): no swap to wait on,
        // and the only way in for a core with no drive (3DO).
        gNextStartDisc = disc::discInStateName(pendingStatePath);
    } else {
        pendingStateId = res.value;
    }
}

// ---- The states in play (#398) --------------------------------------------
// A standalone emulator's screenshot, the states picked before a game and
// the hold after a load. Members of the App (app.h),
// moved out of main.cpp in batch (f).

// A SCREENSHOT OF A GAME THIS WINDOW DID NOT DRAW: gamescope's own, of the
// game's plane only, which leaves the menu out (open question 24, and
// measured: about two seconds for a 4K PNG, written by gamescope after
// the command returns). The menu says so once the file is whole, and it
// travels to RomM's gallery the way every other screenshot does.
void App::standaloneScreenshot() {
    if (!standaloneShot.path.empty()) return;   // one at a time
    const std::string base =
        rommKeptStem(session.fsStem.empty() ? sanitisedStem(session.title) : session.fsStem);
    const std::string dir = storage::screenshotsDir(storage::currentUser()) + "/" +
                            std::to_string(session.romId);
    storage::makeDirs(dir);
    standaloneShot.name = base + " [" + pressStamp() + "].png";
    standaloneShot.path = dir + "/" + standaloneShot.name;
    standaloneShot.romId = session.romId;
    standaloneShot.size = -1;
    standaloneShot.askedMs = standaloneShot.checkedMs = SDL_GetTicks();
    const proc::Result r = proc::run({"gamescopectl", "screenshot", standaloneShot.path}, 5);
    if (!r.ok()) {
        std::fprintf(stderr, "[screenshot] gamescopectl: %s\n", proc::trimmed(r.err).c_str());
        standaloneShot.path.clear();
        menuNotice.say("Couldn't save the screenshot", Tone::Problem);
    }
}

// Twice a second: the file is whole when its size stops changing. A file
// gamescope never writes is given up on after ten seconds (#484, PLAY-17),
// or every later Screenshot would wait behind it for the life of the process.
void App::pumpStandaloneShot() {
    if (standaloneShot.path.empty()) return;
    const uint64_t now = SDL_GetTicks();
    if (now - standaloneShot.checkedMs < 500) return;
    standaloneShot.checkedMs = now;
    struct stat st;
    if (::stat(standaloneShot.path.c_str(), &st) != 0 || st.st_size <= 0) {
        if (now - standaloneShot.askedMs < 10000) return;
        std::fprintf(stderr, "[screenshot] gamescope wrote nothing in 10 s: %s\n",
                     standaloneShot.name.c_str());
        standaloneShot.path.clear();
        menuNotice.say("Couldn't save the screenshot", Tone::Problem);
        return;
    }
    if (st.st_size != standaloneShot.size) {
        standaloneShot.size = st.st_size;
        return;
    }
    std::vector<uint8_t> png = cab::readBytes(standaloneShot.path);
    std::fprintf(stderr, "[screenshot] %zu bytes, %s\n", png.size(),
                 standaloneShot.name.c_str());
    menuNotice.say("Screenshot saved", Tone::Done);
    Uploader::Job job;
    job.romId = standaloneShot.romId;
    job.emulator = "screenshot";
    job.fileName = standaloneShot.name;
    job.data = std::move(png);
    job.localPath = standaloneShot.path;
    job.isScreenshot = true;
    uploader.push(std::move(job));
    standaloneShot.path.clear();
}

// The game held still while its state is fetched. PS2 RUNS A QUARTER OF A
// SECOND FIRST (#878): PCSX2 stopped in its first frames and then given a
// state drew nothing from then on, a black screen with sound, on 12 of 24
// starts on the A9 and on none of 29 left to run first (2026-12-24). A state
// that arrives sooner goes in while it runs.
void App::holdForState() {
    constexpr Uint64 kPs2RunsFirstMs = 250;
    stateHoldWaiting = true;
    stateHoldFrom = SDL_GetTicks() + (cab::Core::shared().isPs2() ? kPs2RunsFirstMs : 0);
}

// A state picked before the game started, loaded once the core runs, and
// the hold after any load (the frame loop calls this every frame).
void App::loadPendingStates() {
    // A frame has run, so there is a machine to put a state in. PS2 in its own
    // window hands over no frames to count, and its sound says it runs.
    auto gameStarted = [] {
        const cab::Core& core = cab::Core::shared();
        return core.running() && (core.isPs2() || core.framesRun() >= 1);
    };
    // THE STATE PICKED ON THE LAUNCH SCREEN goes in once the core is
    // running, the same way Load latest state does, by id.
    if (pendingStateId && playing && gameStarted() && !stateLoad.running.load()) {
        beginLoadLatestState(stateLoad, session, liveClient, menuNotice, pendingStateId);
        pendingStateId = 0;
        if (stateLoad.running.load()) holdForState();
    }
    // ONE OF THIS CONSOLE'S OWN STATES, picked on the game's page (#88):
    // read off the disk, so there is nothing to wait for.
    if (!pendingStatePath.empty() && playing && gameStarted() && !stateLoad.running.load()) {
        const std::vector<uint8_t> bytes = cab::readBytes(pendingStatePath);
        const bool ok = !bytes.empty() && loadStateOnItsDisc(session, pendingStatePath, bytes);
        std::fprintf(stderr, "[state] picked on the game's page: %s -> %s\n",
                     pendingStatePath.c_str(), ok ? "restored" : "REFUSED");
        menuNotice.say(ok ? "State loaded" : stateRefusedText(),
                       ok ? Tone::Done : Tone::Problem);
        stateLoad.loaded = ok;   // and it waits on that frame, as any load does
        pendingStatePath.clear();
    }
    if (pendingResume && playing && gameStarted() && !stateLoad.running.load()) {
        pendingResume = false;
        if (session.snapshots) {
            std::fprintf(stderr, "[resume] loading the newest state, if there is one\n");
            beginLoadLatestState(stateLoad, session, liveClient, menuNotice, 0, true);
            if (stateLoad.running.load()) holdForState();
        }
    }
    if (stateLoad.loaded) {
        stateLoad.loaded = false;
        rewindKeep.reset();   // the history led somewhere else
        rewindLastFrame = cab::Core::shared().framesRun();
        closeOverlay();
        stateHold = true;
        stateHoldWaiting = false;
    }
    // A launch-screen state that did not load: the game just goes on.
    if (stateHoldWaiting && !stateLoad.running.load() && !stateLoad.ready.load())
        stateHoldWaiting = false;
}

// THE WAIT AFTER A STATE LOADS: the game's frozen picture, a little
// darker, and the prompt low on it. Not while the pause menu is up.
void App::drawStateHold(float sc) {
    if (playing && stateHold && overlayFade.value() < 0.001f) {
        renderer.draw(ui::Rect{0, 0, ui::kCanvasWidth, ui::kCanvasHeight, 0,
                               ui::Color::black(0.35f)});
        drawPressPrompt(renderer, text, sc, "Press", "to continue",
                        ui::kCanvasHeight * 0.82f, 1.0f);
    }
}
