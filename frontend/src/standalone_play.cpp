// A game whose emulator is its own application (#169): started with the
// console's virtual pads, its presses passed on, watched while it has the
// television, paused under the same menu, and its saves sent when it
// ends (#398, restructure batch f). And what the console adds over such a
// game: the pointer over a game that is touched through the console, the
// Vita's (#198, pointerButton); the light guns as pads for a program handed
// them (#575, gunsOnPads); the window drawn over the game (drawOverGame);
// and the curtain over a pinball table while it loads (#812,
// followPinballCurtain).

#include "app.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "arcadematch.h"
#include "cache.h"
#include "catalog.h"
#include "controls.h"
#include "dirsave.h"
#include "fightstick.h"
#include "gunaim.h"
#include "kinect.h"
#include "libretro.h"
#include "lightgun.h"
#include "overlaywin.h"
#include "quality.h"
#include "rumble.h"
#include "savepush.h"
#include "saves.h"
#include "shortcuts.h"
#include "storage.h"
#include "vgun.h"
#include "vtouch.h"

using namespace design;   // NOLINT: the design system's names (design.h, motion.h, card.h)

namespace {
// A GUN THAT CHANGED WAKES THE LOOP, when its program takes it on a stick
// (gunsOnPads): the loop otherwise waits on a press or a sixtieth of a
// second, and a gun is no SDL event. Called on the gun reader's thread
// (lightgun::setFollower); one wake waits at a time.
std::atomic<bool> gGunWake{false};
void wakeForGuns(int, const lightgun::Gun&) {
    if (gGunWake.exchange(true)) return;
    static const Uint32 type = SDL_RegisterEvents(1);
    SDL_Event e{};
    e.type = type;
    SDL_PushEvent(&e);
}
void gunIntoVirtual(int n, const lightgun::Gun& g) { cab::vgun::set(n, g); }
}  // namespace

// THE GAME IS ON THE DISK AND ITS EMULATOR IS ITS OWN APPLICATION: start
// it and let it have the television. The curtain is already down, so the
// moment between here and the emulator's first picture is black, which is
// what every launch looks like. gamescope gives the new window the screen
// by itself (measured 2026-09-28), so this window stays as it is.
void App::startStandalone(const cab::standalone::Emulator& emu) {
    const storage::User& user = storage::currentUser();
    const std::string saveDir = storage::savesDir(
        user, launchJob.platformFsSlug, launchJob.romId, launchJob.coreName);
    // ONE VIRTUAL CONTROLLER PER PLAYER, and at least one: the emulator
    // is given these and never the real pads (vpad.h). Without them the
    // game would start and nothing would move it, so that refuses here.
    // Beside them, for an emulator that reads one, a motion device for each
    // player whose pad has the sensors (PS3, #683); or, for an emulator that
    // reads a pad's own sensors, the stand-in DualSense in place of the plain
    // controller (Switch, Wii U, Vita and PS4, #669). A guitar's seat is a guitar's
    // for an emulator that takes one (PS3, guitar.h). The d-pad moves the
    // left stick too for an emulator that takes one input per control
    // (Chihiro). A pad's buttons are turned to the console's arcade layout
    // in a Windows arcade game that does not lay a pad out itself.
    //
    // A LIGHT-GUN GAME IN A PROGRAM THAT TAKES THE GUNS (#575, Emulator::guns)
    // gets both guns, plugged in or not, so one plugged in mid-game finds its
    // player's: two virtual guns made before it starts (vgun.h), or, for a
    // program that takes each gun on a stick, a virtual controller for each
    // gun's player too. In any other game a gun plays nothing.
    //
    // A HOME GUN GAME IS ONE ONLY WHEN A GUN'S PRESS ON PLAY STARTED IT, WITH
    // A GUN PLUGGED IN (PS3; LaunchJob::startedByGun): a program is told of
    // its guns once, before it starts, and RPCS3 then offers the game its
    // Move controllers in place of nothing, so one started any other way is
    // played with pads, as before, to its end, as a gun's trigger can bring
    // no gun into it (lightgun::gunsWaitForTrigger). An arcade one had a gun
    // plugged in to be started at all (rule 8), and gets its guns even
    // should one drop off USB as it loads.
    using cab::standalone::Guns;
    // How this game's guns reach the program (gunsFor): its own way, or
    // Linux Loader's on a board other than Lindbergh, the virtual guns. A
    // controller for each gun's player only where they go on a stick.
    const Guns how = cab::standalone::gunsFor(emu, launchJob.platformSlug);
    standaloneGunsOnStick = how == Guns::Stick;
    const bool guns = launchJob.lightGunGame && how != Guns::None &&
                      (launchJob.arcade || (launchJob.startedByGun && lightgun::count() > 0));
    const int pads =
        cab::standalone::controllersFor(emu, guns && how == emu.guns, players::count());
    if (!cab::vpad::open(pads, emu.motion, emu.dualsense, emu.onlyPlayerOneTilts, emu.guitars,
                         emu.dpadOnStick,
                         cab::standalone::turnsArcadePads(emu, launchJob.romPath))) {
        refuseLaunch("Couldn't start this game");
        return;
    }
    if (guns && how == Guns::Virtual && cab::vgun::open(cab::standalone::gunLayout(emu)))
        lightgun::setFollower(gunIntoVirtual);
    if (guns && how == Guns::Stick) {
        standaloneGunHeld[0] = standaloneGunHeld[1] = 0;
        standaloneGunAimed[0] = standaloneGunAimed[1] = false;
        lightgun::setFollower(wakeForGuns);
    }
    bool missingKeys = false;
    std::string err;
    // THE GAME'S PICTURE QUALITY (#63), its own choice or the console's.
    const quality::Level level = quality::forGame(launchJob.romId);
    quality::logApplied(launchJob.coreName, launchJob.romId, level);
    // A MODEL 2 OR MODEL 3 GAME'S BUTTONS AS THIS PERSON MOVED THEM
    // (controls.h), read before the settings that put them there are
    // written (controls::pressedWith). The rows come from the program's
    // catalogue, since it declares nothing. Every program's start, so no
    // earlier game's rows are left offered.
    {
        const std::string zip = launchJob.romPath.substr(launchJob.romPath.find_last_of('/') + 1);
        const int buttons =
            fightstick::isArcadeCore(emu.core) ? arcadematch::buttons(emu.core, zip) : 0;
        controls::beginProgram(emu.core, launchJob.romId, launchJob.title,
                               fightstick::programButtons(buttons));
    }
    if (!cab::standalone::prepare(emu, launchJob.entryPath, launchJob.romPath, saveDir,
                                  user.name, launchJob.title, launchJob.romId, pads, level, guns,
                                  launchJob.platformSlug, &missingKeys, &err)) {
        endProgramGuns();
        cab::vpad::close();
        if (!err.empty()) std::fprintf(stderr, "[standalone] %s\n", err.c_str());
        refuseLaunch(missingKeys ? "No " + launchJob.systemName + " " + emu.needs +
                                       " on the server"
                                 : std::string("Couldn't start this game"));
        return;
    }
    // THE SAVE COMES DOWN FIRST, as PSP's does: a zip of the game's save
    // folder, unpacked where the emulator will look. The folder inside is
    // named by the game's title ID, so the console never has to know it. A
    // Switch game's is Sigil's unit, put back under Eden's profile and the
    // device's folders (dirsave.h, ZipShape::Switch).
    const std::string root = cab::standalone::saveRoot(emu, saveDir);
    const std::string profile = cab::standalone::saveProfile(emu);
    const cab::ZipShape shape = zipShapeOf(launchJob.coreName, launchJob.platformSlug, "");
    const char* tag = catalog::saveTag(launchJob.coreName.c_str());
    // A LAST GAME HERE THAT NEVER GOT ITS SAVES ZIPPED goes up first, so
    // the restore below keeps it (finishInterruptedSave); for an Xbox game
    // or a table that is saves another person's start brought out of the
    // game's folder for this person (recoverDriveSaves).
    if (cab::standalone::hasPlayingNote(saveDir))
        finishInterruptedSave(emu, saveDir, user, uploader);
    // A GAME WHOSE LAST SAVES NEVER CAME OUT OF ITS FOLDER (the note in the
    // game's own folder: an Xbox game's drive, a pinball table's folder): out
    // now, as a start-up would take them, to this person's folder and the
    // server or to the folder of whoever they belong to (recoverDriveSaves),
    // since beforeStart writes this person's older copy over them. Only a
    // folder that will not give them up stops the game.
    if (!recoverDriveSaves(emu, launchJob.entryPath)) {
        endProgramGuns();
        cab::vpad::close();
        std::fprintf(stderr, "[standalone] %s still holds saves from its last game; "
                     "not started\n", launchJob.entryPath.c_str());
        refuseLaunch("Couldn't start this game");
        return;
    }
    // The save the start continues from (savepick.h), a save of this
    // console's that it replaces kept aside first; the notes the start
    // leaves are taken once the session is made, below.
    StartNotes startNotes;
    startNotes.asideDir = storage::replacedSaveDir(user, launchJob.platformFsSlug, launchJob.romId);
    if (!root.empty() && tag && launchJob.saves.asked)
        restoreDirSave(launchJob.saves, tag, root, launchJob.title, std::string(), &startNotes,
                       shape, profile, cab::standalone::aloneSave(emu, launchJob.romPath));
    const SaveFetch startedFrom = std::move(launchJob.saves);
    launchJob.saves = SaveFetch{};
    // Where its save came from (saves.h, noteStart), before the note below,
    // which carries what a start after a power cut cannot work out again.
    GameSession starting;
    starting.romId = launchJob.romId;
    starting.title = launchJob.title;
    starting.core = launchJob.coreName;
    starting.platformSlug = launchJob.platformSlug;
    // AN ARCADE BOARD'S SAVE FOLDER WRITTEN AGAIN WITH WHAT IT HELD is no new
    // save (syncDirSave, #353), here as in a core: sm2-emu and Supermodel
    // write the board's memory as every game closes, xemu-chihiro its
    // backup 8 s into every start, and Linux Loader the board's two files at
    // every start, changed or not.
    starting.arcade = launchJob.arcade;
    if (tag) starting.saveTag = tag;
    bool bringsOldSave = false;
    const bool elsewhere = noteStart(startedFrom, startNotes, user, &starting, &bringsOldSave);
    if (bringsOldSave) uploader.pushSnapshot(starting.romId, user);
    // EVERYBODY ELSE IN A KINECT GAME, and every avatar (kinectpeople.h).
    if (std::strcmp(emu.core, "xenia-kinect") == 0 &&
        !kinectOthers.begin(emu,
                            {launchJob.romId, launchJob.title, launchJob.coreName,
                             launchJob.platformSlug, launchJob.platformFsSlug, launchJob.fsStem,
                             starting.saveTag},
                            std::move(launchJob.kinectPeople), saveDir, uploader, &err)) {
        kinectOthers.end(uploader);
        endProgramGuns();
        cab::vpad::close();
        std::fprintf(stderr, "[standalone] %s\n", err.c_str());
        refuseLaunch("Couldn't start this game");
        return;
    }
    // AND ONTO WHERE THE EMULATOR READS THEM, when that is not a folder
    // (Xbox: its hard drive). The note says whose they are, should the
    // console go down before the game ends.
    {
        const std::string note = playingNoteFor(starting, saveDir);
        if (!cab::standalone::beforeStart(emu, launchJob.entryPath, saveDir, user.name, note,
                                          launchJob.platformSlug, &err)) {
            kinectOthers.end(uploader);
            endProgramGuns();
            cab::vpad::close();
            std::fprintf(stderr, "[standalone] %s\n", err.c_str());
            refuseLaunch("Couldn't start this game");
            return;
        }
    }
    if (!standaloneRun.start(emu, launchJob.romPath, launchJob.entryPath, saveDir, level, guns,
                             &err)) {
        std::string aerr;
        cab::standalone::afterEnd(emu, launchJob.entryPath, saveDir, &aerr);
        cab::standalone::finished(emu, saveDir);
        kinectOthers.end(uploader);
        endProgramGuns();
        cab::vpad::close();
        std::fprintf(stderr, "[standalone] %s\n", err.c_str());
        refuseLaunch("Couldn't start this game");
        return;
    }
    // Just played, for the cache's eviction order, now that it has started
    // (#484, LAUNCH-05): a game refused above, a Switch game with no keys on
    // the server, is not, as a built-in game is touched only once it loads.
    cache::touch(launchJob.entryPath);
    // A GAME FOR THE SEATS, as one of ours is (players.h): a pad that goes off
    // keeps its player, so the next pad does not take over its controller.
    // The frame loop says so while the menu is up; while the emulator has the
    // screen that loop skips it, so it is said here.
    players::setInGame(true);
    session = starting;
    session.core = launchJob.coreName;
    session.platformSlug = launchJob.platformSlug;
    session.fsStem = launchJob.fsStem;
    session.saveDir = saveDir;
    session.standaloneCore = emu.core;
    session.entryPath = launchJob.entryPath;
    session.pictureFixed = !cab::standalone::hasPictureLevels(emu, launchJob.romPath);
    session.gunProgram = guns;
    if (guns && how == Guns::Stick)
        standaloneGunPicture = cab::standalone::gunPicture(emu, launchJob.entryPath, level);
    if (guns)
        std::fprintf(stderr, "[lightgun] %s is a light-gun game, handed the guns %s\n",
                     launchJob.title.c_str(),
                     how == Guns::Virtual ? "as virtual guns" : "on its players' sticks");
    // And Sinden's software starts for each gun now, as for a core's gun game
    // (gunaim.h); while the program has the screen, followGunsInGame keeps it
    // wanted, by session.gunProgram.
    if (guns) gunaim::setWanted(true);
    // The pill when its save came from another device, drawn over the game
    // as any pill is.
    if (elsewhere) menuNotice.say(kContinuingElsewhere, Tone::Info);
    // The newest save on RomM was one this console could not use (#346,
    // step 8; saves.cpp, fetchSaves).
    else if (starting.couldNotUseNewest) menuNotice.say(kCouldNotUseNewest, Tone::Problem);
    // No save states: the pause menu has no Save state or Load latest state
    // for a program of its own (savetable.cpp, snapshotsAllowed).
    session.snapshots = catalog::snapshotsAllowed(launchJob.coreName.c_str(),
                                                  launchJob.platformSlug);
    // The baseline: what changes between here and the end is what the
    // game saved. See GameSession.
    if (!root.empty()) {
        session.dirSaveRoot = root;
        session.dirSaveCore = launchJob.coreName;
        session.dirSavePlatform = launchJob.platformSlug;
        session.dirSaveProfile = profile;
        session.dirAtLaunch = cab::listTree(root);
        std::fprintf(stderr, "[save] %s holds %zu file(s) at launch\n", root.c_str(),
                     session.dirAtLaunch.size());
    }
    // THE SAVE WATCHED FROM HERE, for its picture (savepicture.h).
    savePicture.begin(session, user, savepicture::programGame(), SDL_GetTicks());
    standaloneRan = 0.0f;
    if (session.romId > 0) {
        playClock.begin(session.romId, playtime::wallMs());
        playCheckpointClock = 0.0f;
        gameEventStarted();
    }
    // THIS WINDOW STEPS OUT OF THE WAY AND WAITS ON TOP. It becomes
    // gamescope's overlay (overlaywin.h), draws nothing, and leaves the
    // controllers with the game, so the emulator has the screen; the pause
    // menu is this same window drawing again. gamescope classifies a window
    // when it maps, hence hidden, marked, shown.
    SDL_HideWindow(window);
    cab::overlaywin::mark(window, /*takeInput=*/false);
    SDL_ShowWindow(window);
    renderer.setTransparentBackground(true);
    // The launch curtain is down, and nothing lifts it while the game runs
    // because nothing is drawn. Up at once, or the first paused frame is
    // the curtain's black rather than the frozen game; for a pinball table,
    // held down and lifted when it is up (followPinballCurtain).
    pinballCurtain = std::strcmp(emu.core, "vpinball") == 0;
    pinballReset = cab::standalone::pressesResetFirst(emu, launchJob.entryPath, saveDir);
    pinballFor = 0.0f;
    pinballReadyAt = pinballPressedAt = -1.0f;
    curtain.from = curtain.to = pinballCurtain ? 1.0f : 0.0f;
    curtain.elapsed = curtain.duration;
    if (pinballCurtain)
        std::fprintf(stderr, "[pinball] curtain held until the table is up%s\n",
                     pinballReset ? ", then Reset pressed (a first start)" : "");
    standaloneClearFrames = 30;
    standaloneDimDrawn = 0.0f;
    standalonePaused = false;
    // No dots until somebody asks for them, and then in the middle.
    pointer = Pointer{};
    // From here every press and release is the emulator's (takeStandaloneEvent),
    // so nothing still held may stay held for this loop.
    letGoOfHeld();
}

// AND WHEN IT ENDS, however it ends, the console is where it was: Home,
// or the game's screen, under the curtain lifting. A game that could not
// load says so where the press came from; one that fell over says so in
// the pill, because the person was playing, not choosing.
void App::finishStandalone() {
    // AFTER THE EMULATOR HAS GONE, which is when everything it wrote is
    // on the disk. Whatever changed is zipped and goes up as the game's
    // snapshot (savepush.h), crash or not: a game that saved and then fell
    // over still saved.
    if (const cab::standalone::Emulator* ran =
            cab::standalone::find(session.standaloneCore)) {
        std::string aerr;
        if (!cab::standalone::afterEnd(*ran, session.entryPath, session.saveDir, &aerr))
            std::fprintf(stderr, "[standalone] saves stay on the drive: %s\n", aerr.c_str());
    }
    if (!session.dirSaveRoot.empty()) syncDirSave(session);
    // The save's picture finished; a game that went by itself with its save
    // changed since its picture keeps none (savepicture.h).
    savePicture.finish(session, SDL_GetTicks());
    savepush::leave(session, storage::currentUser(), uploader);
    session.dirSaveRoot.clear();
    // The zip is on the disk and owed to the server: nothing left for a
    // restart to finish.
    if (const cab::standalone::Emulator* ran = cab::standalone::find(session.standaloneCore))
        cab::standalone::finished(*ran, session.saveDir);
    // The same for everybody else who was in a Kinect game; nobody after any
    // other (kinectpeople.h).
    kinectOthers.end(uploader);
    endPointer();
    endProgramGuns();
    cab::vpad::close();
    players::setInGame(false);
    int64_t playedMs = 0;
    if (playClock.active()) {
        const playtime::Session played = playClock.finish(playtime::wallMs());
        playedMs = played.playedMs;
        playtime::close(storage::currentUser(), played);
        uploader.sendPlay();
        playedJustNow(session.romId, played);
    }
    gameEventEnded(playedMs);
    curtain.from = curtain.to = 1.0f;
    curtain.elapsed = curtain.duration;
    curtain.retarget(0.0f, kCurtainUp);
    // Back on Home counts as somebody there. A game can end long after the
    // last press, by crashing or by its own quit, and Home must not go dark
    // the moment it is back.
    idleWatch.input(clockSeconds());
    switch (standaloneRun.ended()) {
        case cab::standalone::Run::End::CouldNotLoad:
            refuseLaunch("Couldn't start this game");
            break;
        case cab::standalone::Run::End::KeysTooOld:
            refuseLaunch("Needs newer " + launchJob.systemName + " keys on the server");
            break;
        case cab::standalone::Run::End::NoLicence:
            refuseLaunch("No license for this game on the server");
            break;
        case cab::standalone::Run::End::NoSystemUpdate:
            refuseLaunch("No " + launchJob.systemName + " system update on the server");
            break;
        case cab::standalone::Run::End::WrongSystemUpdate:
            refuseLaunch("Wrong " + launchJob.systemName + " system update on the server");
            break;
        case cab::standalone::Run::End::NoRoom:
            refuseLaunch("Not enough space");
            break;
        case cab::standalone::Run::End::Crashed:
            menuNotice.say("The game closed unexpectedly", Tone::Problem);
            break;
        default:
            break;
    }
    detailStates.stale = true;
    // And Home again: an ordinary window, opaque, with the controllers.
    if (cab::overlaywin::active()) {
        SDL_HideWindow(window);
        cab::overlaywin::unmark(window);
        SDL_ShowWindow(window);
    }
    renderer.setTransparentBackground(false);
    standalonePaused = false;
    overlayOpen = false;
    overlayFade.from = overlayFade.to = 0.0f;
    overlayFade.elapsed = overlayFade.duration;
    dropPressesFromClosing();
    letGoOfHeld();
    std::fprintf(stderr, "[standalone] back to Home\n");
    linkupHostGameEnded();
    // A Power menu choice made over its pause menu (#473), now that it
    // has gone and its saves are queued.
    if (powerAfterExit) {
        const power::Action act = *powerAfterExit;
        powerAfterExit.reset();
        powerAct(act);
    }
}

// THE PAUSE OVER A GAME THIS WINDOW DID NOT DRAW (#169), for its pause menu
// or the light guns' calibration screen. The emulator is frozen where it is,
// its controllers are let go, and this window, already the overlay, takes the
// controllers and draws over the frozen picture. When what it draws has
// closed and faded out, the controllers go back and the emulator thaws
// (watchStandalone). False with no emulator to pause, or one closing.
bool App::pauseStandalone() {
    if (!standaloneRun.active() || standaloneRun.stopping() || standalonePaused) return false;
    standaloneRun.freeze();
    cab::vpad::releaseAll();
    // The guns let go too, and are the menus' from here, as the next frame
    // says again (followGunsInGame): the reader tells the virtual guns no gun
    // until the game goes on, and what a stick's player held is held no more.
    // Left to the next frame, a D-pad held left for the calibration was
    // written into the frozen program again in between, for it to read as it
    // thawed.
    lightgun::setInMenus(true);
    cab::vgun::releaseAll();
    standaloneGunHeld[0] = standaloneGunHeld[1] = 0;
    // The pointer's fingers come off with everything else, and an L3 held
    // back is neither a click nor a long press now.
    cab::vtouch::liftAll();
    for (bool& f : pointer.finger) f = false;
    pointer.l3Player = pointer.clickPlayer = -1;
    rumble::update(false);
    cab::overlaywin::mark(window, /*takeInput=*/true);
    standalonePaused = true;
    for (auto& sh : standaloneShortcut) sh = {};
    for (auto& bs : backStart) bs = {};
    // THE SCREEN-OFF TIMER STARTS AGAIN AT THE PAUSE (#604), however the
    // menu opened. It counted from the last press the game heard, so a
    // game left running past the screen-off time went dark the instant
    // its menu opened: a pad going off, with nobody pressing anything.
    idleWatch.input(clockSeconds());
    standaloneCalibrating = false;
    return true;
}

// THE PAUSE MENU OVER IT: the same menu as every other system, from the same
// code; what differs is only what "pause" means. Resume hands the controllers
// back.
void App::openStandaloneMenu() {
    if (!pauseStandalone()) return;
    toggleOverlay();
    std::fprintf(stderr, "[standalone] paused\n");
}

// THE LIGHT GUNS' CALIBRATION SCREEN OVER IT (#575 rule 13), opened by a
// gun's D-pad held left three seconds, as over every light-gun game: the same
// pause as its menu's, the screen alone over it, at step 2; the game goes on
// once the screen has closed and faded out, as after its menu.
void App::openStandaloneCalibration(int gun) {
    if (!pauseStandalone()) {
        std::fprintf(stderr, "[guncal] gun %d's hold not taken: the emulator is closing\n",
                     gun + 1);
        return;
    }
    standaloneCalibrating = true;
    std::fprintf(stderr, "[standalone] paused for the light gun calibration\n");
    openGunCalibration(gun);
}

// THE EMULATOR HAS THE TELEVISION AND THE CONTROLLERS. Nothing here
// may act on a press it also sees, or Home would be navigated
// blind behind the game; a press only says somebody is playing.
// A request to quit still goes through.
//
// EACH REAL PAD'S PRESSES GO TO ITS PLAYER'S VIRTUAL CONTROLLER,
// the moment they arrive: this loop waits on events rather than
// sleeping while the emulator runs, so nothing is added to the
// time between a press and the game. A pad arriving or leaving
// still reaches players.h, so the order stays the console's, and
// a playing pad leaving opens the pause menu.
//
// AND THE PAUSE MENU OPENS THE WAY IT DOES FOR EVERY SYSTEM: both
// stick clicks, always, or a tap of the shortcut button with the
// in-game shortcuts on, or of a fight stick's or a guitar's Home, switch or
// not (play.cpp), or HOME held on a Wii Remote (watchStandalone). The shortcut button (Home, unless set) is
// never passed to the emulator at all: its Home is its own menu
// and a set of Home+button shortcuts, one of which leaves
// fullscreen, and none of them belong on a console.
// True when the event was the emulator's: nothing else may act on it.
bool App::takeStandaloneEvent(const SDL_Event& e) {
    if (standaloneRun.active() && !standalonePaused && e.type != SDL_EVENT_QUIT) {
        switch (e.type) {
            case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
            case SDL_EVENT_GAMEPAD_BUTTON_UP: {
                playClock.touch();
                // A PRESS IS SOMEBODY THERE (#604): it lifts the dim over the
                // game (watchStandalone) and still goes on to the game, as a
                // press does in every other game.
                if (e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
                    idleWatch.input(clockSeconds());
                    menuNotice.pressed();
                    if (players::countsAsUse(e.gbutton.button)) players::used(e.gbutton.which);
                }
                const int p = players::playerOf(e.gbutton.which);
                const auto b = static_cast<SDL_GamepadButton>(e.gbutton.button);
                const bool down = e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN;
                if (b == SDL_GAMEPAD_BUTTON_LEFT_STICK) l3Down = down;
                if (b == SDL_GAMEPAD_BUTTON_RIGHT_STICK) r3Down = down;
                if (down && l3Down && r3Down) {
                    l3Down = r3Down = false;
                    openStandaloneMenu();
                    break;
                }
                SDL_Gamepad* gp = players::gamepad(p);
                const bool shortcut = gp && shortcuts::held(gp);
                // A streaming device's Home always opens the menu, as
                // in the built-in path (players::streaming()).
                if (p >= 0 && p < cab::vpad::kMaxPlayers &&
                    (shortcuts::enabled() || players::streaming() ||
                     players::stick(e.gbutton.which) || players::guitar(e.gbutton.which))) {
                    auto& sh = standaloneShortcut[p];
                    if (sh.down && sh.pad != e.gbutton.which) sh = {};
                    // THE SHORTCUT BUTTON'S OWN PRESS IS NOT A
                    // SECOND BUTTON. Sunshine's hold-Select-for-Home
                    // lets go of Select and presses Home in the same
                    // instant, so the hold began on Select's release
                    // (Home already down) and Home's own press then
                    // counted as a combination: no menu (MMagTech's
                    // phone in a PS3 game, 2026-10-08).
                    if (shortcut && !sh.down) sh = {true, false, e.gbutton.which};
                    else if (shortcut && down && !shortcuts::isShortcut(gp, b))
                        sh.used = true;
                    if (!shortcut && sh.down) {
                        const bool tap = !sh.used;
                        sh = {};
                        if (tap) {
                            std::fprintf(stderr,
                                         "[shortcuts] player %d: tap, opening the menu\n",
                                         p + 1);
                            openStandaloneMenu();
                            break;
                        }
                    }
                    if (shortcut) break;   // held: the game hears none of it
                }
                if (b == SDL_GAMEPAD_BUTTON_GUIDE) break;
                // L3, held back for the pointer's long press (pointerButton).
                if (pointerButton(p, b, down)) break;
                // BACK AND START TOGETHER never reach an emulator that
                // opens its own menu on them (xemu): the second one
                // down is held back, press and release both.
                const cab::standalone::Emulator* running = standaloneRun.emulator();
                if (running && running->blocksBackStart && p >= 0 &&
                    p < cab::vpad::kMaxPlayers &&
                    (b == SDL_GAMEPAD_BUTTON_BACK || b == SDL_GAMEPAD_BUTTON_START)) {
                    auto& bs = backStart[p];
                    const int me = b == SDL_GAMEPAD_BUTTON_BACK ? 0 : 1;
                    if (down && bs.passed[1 - me]) {
                        bs.held[me] = true;
                        break;
                    }
                    if (!down && bs.held[me]) {
                        bs.held[me] = false;
                        break;
                    }
                    bs.passed[me] = down;
                }
                cab::vpad::button(p, b, down);
                break;
            }
            case SDL_EVENT_GAMEPAD_AXIS_MOTION: {
                if (std::abs(static_cast<int>(e.gaxis.value)) > idle::kAxisDeadzone) {
                    idleWatch.input(clockSeconds());
                    players::used(e.gaxis.which);
                }
                const int p = players::playerOf(e.gaxis.which);
                const auto a = static_cast<SDL_GamepadAxis>(e.gaxis.axis);
                // The dots' driver's sticks and triggers are the dots'.
                if (pointerAxis(p, a, e.gaxis.value)) break;
                cab::vpad::axis(p, a, e.gaxis.value);
                break;
            }
            case SDL_EVENT_GAMEPAD_ADDED:
                players::added(e.gdevice.which);
                break;
            case SDL_EVENT_GAMEPAD_REMOVED: {
                // A PLAYING PAD DROPPING OUT PAUSES THE GAME, as one of ours
                // does (handleEvent): its player would otherwise be run over
                // while they find the charger. Any pad resumes. Playing means
                // used in this game (players::usedInGame), as there. NOT IN A
                // KINECT GAME: a pad put down goes to sleep while its player
                // dances.
                const int was = players::playerOf(e.gdevice.which);
                const bool used = players::usedInGame(e.gdevice.which);
                players::removed(e.gdevice.which);
                if (was >= 0 && used && !kinectGameRuns()) {
                    std::fprintf(stderr, "[players] player %d's pad went off: pausing\n",
                                 was + 1);
                    openStandaloneMenu();
                } else if (was >= 0) {
                    std::fprintf(stderr,
                                 "[players] player %d's pad went off, not pausing: %s\n",
                                 was + 1,
                                 used ? "a Kinect game" : "it was not used in this game");
                }
                break;
            }
            case SDL_EVENT_KEY_DOWN:
                playClock.touch();
                idleWatch.input(clockSeconds());
                break;
            default:
                break;
        }
        return true;
    }
    return false;
}

bool App::kinectGameRuns() const {
    return standaloneRun.active() && session.standaloneCore == "xenia-kinect";
}

// THE KINECT IS ON FOR ITS GAMES ONLY (kinect.h, #890): from the moment a
// start wants it, on the launch's worker (LaunchJob::wantsKinect), until
// the game's emulator has gone. AND ITS PLAYER IS SOMEBODY THERE with no pad in
// their hands: the picture never dims on them and the whole game counts as
// played. Once a frame, here and from the frame loop, as followGunsInGame is.
void App::followKinect() {
    const LaunchJob::Stage st = launchJob.stage.load();
    const bool starting = launchJob.wantsKinect.load() && st != LaunchJob::Stage::Idle &&
                          st != LaunchJob::Stage::Failed;
    cab::kinect::setWanted(starting || kinectGameRuns());
    if (kinectGameRuns() && !standalonePaused) {
        idleWatch.input(clockSeconds());
        playClock.touch();
    }
}

// Every frame while an emulator of its own runs. True when this frame is
// done: while the emulator has the screen the frame loop does nothing else.
bool App::watchStandalone(float dt) {
    // THE SAVE, looked at once a second for its picture (savepicture.h).
    if (standaloneRun.active() && !standaloneRun.stopping())
        savePicture.tick(session, SDL_GetTicks());
    // HOME HELD ON A WII REMOTE, and a light gun's rear right button held,
    // open the menu here as in every game (followRemotesInGame,
    // followGunsInGame, which also raises a light-gun game's border). While
    // the emulator has the screen the frame loop stops before its own calls,
    // so they are asked here.
    if (standaloneRun.active() && !standalonePaused) {
        followRemotesInGame();
        followGunsInGame();
        followKinect();
        // Not once a hold above has paused it: the sticks were let go.
        if (session.gunProgram && !standalonePaused) gunsOnPads();
    }

    // PAUSED OVER AN EMULATOR OF ITS OWN, the ordinary loop below runs and
    // draws the menu or the calibration screen; here it only keeps watch. The
    // emulator can still end (Exit to Home asked it to, or it fell over), and
    // when both have closed and faded right out, the controllers go back and
    // it thaws.
    if (standaloneRun.active() && standalonePaused) {
        // A pause for the calibration screen is a pause menu's once that menu
        // opens over it (followGameEventsPause).
        if (overlayOpen) standaloneCalibrating = false;
        // CONTROLS, OPEN OVER IT, kept true to the controllers on, as over a
        // game of ours (play.cpp's readGameInput, which does not run here).
        followControls();
        // THE VIRTUAL CONTROLLERS ARE STILL ANSWERED, rumble held off. An
        // emulator asks its controller to stop rumbling as it shuts down,
        // and the kernel holds that request until this process answers or
        // 30 s pass. Exit to Home is chosen from here, so unanswered, God
        // of War III took a minute to close with the console sitting on
        // it, SIGKILL included (2026-09-28: its Pad Thread in
        // uinput_request_submit).
        cab::vpad::pump(static_cast<int64_t>(SDL_GetTicks()));
        rumble::update(false);
        if (!standaloneRun.poll()) {
            finishStandalone();
        } else if (!overlayOpen && overlayFade.value() <= 0.001f && !gunCal.open() &&
                   gunCal.shown.value() <= 0.001f && !standaloneRun.stopping()) {
            cab::overlaywin::mark(window, /*takeInput=*/false);
            standalonePaused = false;
            for (auto& sh : standaloneShortcut) sh = {};
            standaloneRun.thaw();
            // The menu is gone but a notice may still show (Screenshot
            // saved): cleared, or its last frame stays over the game.
            standaloneClearFrames = 30;
            std::fprintf(stderr, "[standalone] resumed\n");
        }
    }

    // LinkUp, which the frame's own call does not reach while the emulator has the screen.
    if (standaloneRun.active() && !standalonePaused) tickLinkUpLive(dt);

    // WHILE AN EMULATOR OF ITS OWN HAS THE SCREEN, this loop watches it and
    // does little else: nothing drawn but the dots and the dim, and a short
    // sleep so a watcher does not take a core from the game. Play time
    // counts as it does for any game.
    if (standaloneRun.active() && !standalonePaused) {
        // THE DIM, AS OVER EVERY GAME IN PLAY (#604): after kGameDimAfter
        // with no press (takeStandaloneEvent) the picture dims, and it never
        // goes out. It was left out here once, as a game this process cannot
        // see, and a game left running stayed at full brightness however
        // long it was left.
        idleFrame(dt, /*playingNow=*/true, kScreenOff[screenOffIndex].seconds);
        // THE POINTER: its long press, its dots moving. The dots and the dim
        // are drawn while either changes, and over either, the frames that
        // clear this window draw them instead, so they stay over the game.
        pointerTick(dt);
        // AND A PILL, as over any game: LinkUp's invite, or its slow connection. Drawn while it
        // lasts, and cleared off the game when it has gone.
        menuNotice.tick(dt);
        if (!menuNotice.text.empty()) {
            pointer.dirty = std::max(pointer.dirty, 3);
            standaloneNoticeUp = true;
        } else if (standaloneNoticeUp) {
            standaloneNoticeUp = false;
            standaloneClearFrames = 30;
        }
        if (std::abs(dimLayer.value() - standaloneDimDrawn) > 0.001f)
            pointer.dirty = std::max(pointer.dirty, 3);
        if ((pointer.on || dimLayer.value() > 0.001f) && standaloneClearFrames > 0) {
            pointer.dirty = std::max(pointer.dirty, standaloneClearFrames);
            standaloneClearFrames = 0;
        }
        if (pinballCurtain) {
            followPinballCurtain(dt);
        } else if (pointer.dirty > 0) {
            --pointer.dirty;
            drawOverGame();
        } else if (standaloneClearFrames > 0) {
            --standaloneClearFrames;
            // What clears this window keeps the gun's border on it.
            if (session.gunBorder) {
                drawOverGame();
            } else {
                glBindFramebuffer(GL_FRAMEBUFFER, 0);
                glDisable(GL_SCISSOR_TEST);
                glClearColor(0, 0, 0, 0);
                glClear(GL_COLOR_BUFFER_BIT);
                SDL_GL_SwapWindow(window);
            }
        }
        playClock.tick(dt, true);
        if (playClock.active() && (playCheckpointClock += dt) >= 60.0f) {
            playCheckpointClock = 0.0f;
            playtime::checkpoint(storage::currentUser(), playClock.now(playtime::wallMs()));
        }
        standaloneRan += dt;
        if (standaloneFreezeAfter > 0.0f && standaloneRan >= standaloneFreezeAfter &&
            !standaloneRun.frozen() && !standaloneRun.stopping()) {
            standaloneFreezeAfter = 0.0f;
            standaloneRun.freeze();
        }
        if (standaloneExitAfter > 0.0f && !standaloneRun.stopping() &&
            standaloneRan >= standaloneExitAfter) {
            std::fprintf(stderr, "[standalone] --standalone-exit: closing it\n");
            stopStandaloneGame();
        }
        // The game's rumble, to the pads in people's hands, and never
        // while it is frozen under the pause menu.
        cab::vpad::pump(static_cast<int64_t>(SDL_GetTicks()));
        rumble::update(!standaloneRun.frozen());
        if (!standaloneRun.poll()) finishStandalone();
        // This loop skips everything below, so the handover is asked here
        // too: a PS3 game did not hand over until its menu was opened
        // (2026-10-07).
        remotePlayHandover();
        // Until the next press or a sixtieth of a second, whichever is
        // first: presses pass straight on, and a watcher costs nothing. In LinkUp a friend's presses
        // arrive on another socket, so it looks sooner, or they would wait here.
        SDL_WaitEventTimeout(nullptr, linkupSessionOpen() ? 3 : 16);
        return true;
    }
    return false;
}

// An emulator of its own outlives this process unless it is closed: it has
// a session of its own. Asked, then made, inside its grace period.
void App::closeStandaloneAtExit() {
    if (standaloneRun.active()) {
        stopStandaloneGame();
        while (standaloneRun.poll()) SDL_Delay(50);
        finishStandalone();
    }
}

// EVERY CLOSE ASKED OF AN EMULATOR OF ITS OWN: Exit to Home, the Power menu,
// the console shutting down. Its save's picture is asked of gamescope first,
// while the game is still on its plane (savepicture.h).
void App::stopStandaloneGame() {
    if (standaloneRun.active() && !standaloneRun.stopping())
        savePicture.leaving(session, SDL_GetTicks());
    standaloneRun.stop();
}

// --- The pointer (#198) -------------------------------------------------------
//
// SONY'S PS TV POINTER, WITH TWO CHANGES (docs/PROJECT.md question 49,
// decision 4, MMagTech 2026-10-20). The left stick moves a white dot and L2
// touches with it; held, it is a finger kept down, so holding and moving
// drags. Moving the right stick brings a second, red dot, which R2 touches
// with. While the dots show, the sticks, L2 and R2 of whoever brought them
// work the dots and every other button goes to the game. The changes: a long
// press of L3 (half a second) shows and hides them, where the PS TV used a
// click of L3 behind a switch in its own menu, so a click of L3 stays the
// game's; and no rear pointer, since a touch screen reaches only the front.
//
// WHO DRIVES THEM: whichever player held L3. A dot starts in the middle of
// the screen and stays where it was left, for the rest of the game. THE RED
// DOT GOES WHEN THE DOTS ARE HIDDEN: each long press shows the white dot
// alone, and the red one comes again only when the right stick moves or R2
// is pulled, since most games want one finger (MMagTech, 2026-10-21, after
// it kept coming back in WipEout 2048). The long press counts only while R3
// stays up, so L3 and R3 together still open the pause menu and never show a
// dot.

namespace {
// The long press, as the plan says: about half a second.
constexpr uint64_t kPointerHoldMs = 500;
// A click of L3 passed on is held this long: the game reads the button's
// state about once a frame.
constexpr uint64_t kClickMs = 60;
// The sticks: nothing inside the dead zone, and past it the dot speeds up
// with the square of the push, so a small push places it finely. Full push
// crosses the screen's height in this many seconds' worth: 1.4 heights a
// second.
constexpr float kDeadZone = 0.15f;
constexpr float kHeightsPerSecond = 1.4f;
// L2 and R2 touch past half way and let go under a third, so a finger
// resting on a trigger does not flicker.
constexpr int16_t kTriggerDown = 16384, kTriggerUp = 10000;
// The dots, in design points (ui.h's 1920 by 1080): 15 across a radius, a
// little smaller while touching.
constexpr float kDotRadius = 15.0f, kDotPressed = 12.0f;
}  // namespace

bool App::pointerButton(int p, SDL_GamepadButton b, bool down) {
    const cab::standalone::Emulator* running = standaloneRun.emulator();
    if (!running || !running->touchPointer || b != SDL_GAMEPAD_BUTTON_LEFT_STICK || p < 0 ||
        p >= cab::vpad::kMaxPlayers)
        return false;
    if (down) {
        pointer.l3Player = p;
        pointer.l3SinceMs = SDL_GetTicks();
    } else if (pointer.l3Player == p) {
        // Let go before the long press: a click, and the game's.
        pointer.l3Player = -1;
        cab::vpad::button(p, b, true);
        pointer.clickPlayer = p;
        pointer.clickUpAtMs = SDL_GetTicks() + kClickMs;
    }
    // A release after a long press, or after L3 and R3 opened the menu, goes
    // nowhere: the game never had the press.
    return true;
}

bool App::pointerAxis(int p, SDL_GamepadAxis a, int16_t v) {
    if (!pointer.on || p != pointer.player || a < 0 || a >= SDL_GAMEPAD_AXIS_COUNT) return false;
    pointer.raw[a] = v;
    const float f = std::max(-1.0f, v / 32767.0f);
    switch (a) {
        case SDL_GAMEPAD_AXIS_LEFTX: pointer.stick[0] = f; break;
        case SDL_GAMEPAD_AXIS_LEFTY: pointer.stick[1] = f; break;
        case SDL_GAMEPAD_AXIS_RIGHTX: pointer.stick[2] = f; break;
        case SDL_GAMEPAD_AXIS_RIGHTY: pointer.stick[3] = f; break;
        case SDL_GAMEPAD_AXIS_LEFT_TRIGGER:
        case SDL_GAMEPAD_AXIS_RIGHT_TRIGGER: {
            const int which = a == SDL_GAMEPAD_AXIS_LEFT_TRIGGER ? 0 : 1;
            const bool held = pointer.finger[which] ? v > kTriggerUp : v > kTriggerDown;
            if (held == pointer.finger[which]) break;
            pointer.finger[which] = held;
            // R2 brings the red dot too, where it was left.
            if (which == 1) pointer.second = true;
            if (held) cab::vtouch::touch(which, pointer.x[which], pointer.y[which]);
            else cab::vtouch::lift(which);
            pointer.dirty = std::max(pointer.dirty, 3);
            break;
        }
        default: break;
    }
    if (std::abs(pointer.stick[2]) > kDeadZone || std::abs(pointer.stick[3]) > kDeadZone)
        pointer.second = true;
    return true;
}

void App::pointerTick(float dt) {
    const uint64_t now = SDL_GetTicks();
    if (pointer.clickPlayer >= 0 && now >= pointer.clickUpAtMs) {
        cab::vpad::button(pointer.clickPlayer, SDL_GAMEPAD_BUTTON_LEFT_STICK, false);
        pointer.clickPlayer = -1;
    }
    // THE LONG PRESS: the dots come for this player, go if they were theirs,
    // or pass to them from whoever had them.
    if (pointer.l3Player >= 0 && !r3Down && now - pointer.l3SinceMs >= kPointerHoldMs) {
        const int who = pointer.l3Player;
        pointer.l3Player = -1;
        showPointer(!(pointer.on && pointer.player == who), who);
    }
    if (!pointer.on) return;
    // Each stick moves its dot at the same speed across as down: a height of
    // the screen is a smaller fraction of its width.
    const float aspect = ui::kCanvasWidth / ui::kCanvasHeight;
    for (int d = 0; d < 2; ++d) {
        if (d == 1 && !pointer.second) break;
        bool moved = false;
        for (int axis = 0; axis < 2; ++axis) {
            const float s = pointer.stick[d * 2 + axis];
            const float m = std::abs(s);
            if (m <= kDeadZone) continue;
            const float push = (m - kDeadZone) / (1.0f - kDeadZone);
            float step = (s < 0 ? -1.0f : 1.0f) * push * push * kHeightsPerSecond * dt;
            if (axis == 0) step /= aspect;
            float& v = axis == 0 ? pointer.x[d] : pointer.y[d];
            v = std::clamp(v + step, 0.0f, 1.0f);
            moved = true;
        }
        if (!moved) continue;
        if (pointer.finger[d]) cab::vtouch::touch(d, pointer.x[d], pointer.y[d]);
        pointer.dirty = std::max(pointer.dirty, 3);
    }
}

void App::showPointer(bool on, int p) {
    if (on && !pointer.madeTouch) {
        // THE TOUCH SCREEN, at the first long press of this game rather than
        // at its start, so a game nobody points at never has one; gamescope
        // has it registered well before the first touch, which takes at
        // least a trigger's pull.
        if (!cab::vtouch::open()) {
            std::fprintf(stderr, "[pointer] no touch screen; no dots\n");
            return;
        }
        cab::vtouch::passThrough(true);
        pointer.madeTouch = true;
    }
    // Whoever had them gives the game back their sticks and triggers as
    // they are now.
    if (pointer.on) {
        cab::vtouch::liftAll();
        for (bool& f : pointer.finger) f = false;
        for (int a = 0; a < SDL_GAMEPAD_AXIS_COUNT; ++a)
            cab::vpad::axis(pointer.player, static_cast<SDL_GamepadAxis>(a), pointer.raw[a]);
    }
    if (on) {
        // And the new driver's go still in the game, until the dots go.
        for (int a = 0; a < SDL_GAMEPAD_AXIS_COUNT; ++a)
            cab::vpad::axis(p, static_cast<SDL_GamepadAxis>(a), 0);
        for (int16_t& r : pointer.raw) r = 0;
        for (float& s : pointer.stick) s = 0.0f;
        pointer.player = p;
        pointer.dirty = 3;
    } else {
        // This window clears, which takes the dots off the game, and the red
        // dot is forgotten until the right stick or R2 brings it again.
        standaloneClearFrames = 30;
        pointer.dirty = 0;
        pointer.second = false;
    }
    pointer.on = on;
    std::fprintf(stderr, "[pointer] dots %s for player %d\n", on ? "on" : "off", p + 1);
}

void App::endPointer() {
    if (pointer.clickPlayer >= 0)
        cab::vpad::button(pointer.clickPlayer, SDL_GAMEPAD_BUTTON_LEFT_STICK, false);
    if (pointer.madeTouch) {
        cab::vtouch::close();
        cab::vtouch::passThrough(false);
    }
    pointer = Pointer{};
}

// --- Light guns on a program's controllers (#575) -----------------------------
//
// A PROGRAM THAT READS NO GUN OF ITS OWN, only a pad's stick (Guns::Stick),
// takes each gun on its player's virtual controller: the aim on the right
// stick, laid onto where the program draws the game (standaloneGunPicture,
// asked of the program's own file at the start), the left edge of the
// picture full left and its top full up, a gun aimed off it held at the
// edge; and its buttons pressed on that controller, the trigger as the south
// face button, the pump as the east, the front right as the west, the rear
// buttons as Start and Select, the D-pad as the d-pad: the buttons the
// program's settings give its gun. Where the program reloads a mouse aimed
// off its picture, a gun aimed off it holds the pump too
// (GunPicture::reloadsOff). A gun that goes lets go, and its stick goes back
// to the middle, so a pad on that player aims again.
//
// A PROGRAM HANDED THE VIRTUAL GUNS reads their buttons itself; GUN 1 ALSO
// PRESSES PLAYER 1'S CONTROLLER (#575 rule 4), its Start, its coin as Select
// and its D-pad, and on the PS3 with no pad seated its front right as Cross,
// for the PS3's own boxes (standalone::gunPadPresses): where a program takes
// one input for a player's Start or coin, the pad's (xemu-chihiro), and where
// it takes both, which it adds together. Gun 2 presses no controller.
//
// Called every frame of the game, and woken by a gun that changed when its
// program takes it on a stick (wakeForGuns).
void App::gunsOnPads() {
    gGunWake = false;
    static constexpr struct {
        lightgun::Button gun;
        SDL_GamepadButton pad;
    } kOnStick[] = {
        {lightgun::kTrigger, SDL_GAMEPAD_BUTTON_SOUTH}, {lightgun::kSecond, SDL_GAMEPAD_BUTTON_EAST},
        {lightgun::kThird, SDL_GAMEPAD_BUTTON_WEST},    {lightgun::kStart, SDL_GAMEPAD_BUTTON_START},
        {lightgun::kCoin, SDL_GAMEPAD_BUTTON_BACK},     {lightgun::kUp, SDL_GAMEPAD_BUTTON_DPAD_UP},
        {lightgun::kDown, SDL_GAMEPAD_BUTTON_DPAD_DOWN},
        {lightgun::kLeft, SDL_GAMEPAD_BUTTON_DPAD_LEFT},
        {lightgun::kRight, SDL_GAMEPAD_BUTTON_DPAD_RIGHT},
    };
    static constexpr struct {
        unsigned retro;
        SDL_GamepadButton pad;
    } kBeside[] = {
        {RETRO_DEVICE_ID_JOYPAD_START, SDL_GAMEPAD_BUTTON_START},
        {RETRO_DEVICE_ID_JOYPAD_SELECT, SDL_GAMEPAD_BUTTON_BACK},
        {RETRO_DEVICE_ID_JOYPAD_UP, SDL_GAMEPAD_BUTTON_DPAD_UP},
        {RETRO_DEVICE_ID_JOYPAD_DOWN, SDL_GAMEPAD_BUTTON_DPAD_DOWN},
        {RETRO_DEVICE_ID_JOYPAD_LEFT, SDL_GAMEPAD_BUTTON_DPAD_LEFT},
        {RETRO_DEVICE_ID_JOYPAD_RIGHT, SDL_GAMEPAD_BUTTON_DPAD_RIGHT},
        {RETRO_DEVICE_ID_JOYPAD_A, SDL_GAMEPAD_BUTTON_EAST},
        {RETRO_DEVICE_ID_JOYPAD_B, SDL_GAMEPAD_BUTTON_SOUTH},
    };
    const cab::standalone::Emulator* program = standaloneRun.emulator();
    const bool stick = program && standaloneGunsOnStick;
    const cab::standalone::GunPicture& pic = standaloneGunPicture;
    for (int n = 0; n < lightgun::kMaxGuns; ++n) {
        if (!stick && n > 0) break;
        const lightgun::Gun g = lightgun::gun(n);
        uint32_t held = 0;   // SDL's buttons, one bit each
        if (stick && g.present) {
            uint16_t b = g.buttons;
            const float u = pic.w > 0.0f ? (g.x - pic.x) / pic.w : 0.5f;
            const float v = pic.h > 0.0f ? (g.y - pic.y) / pic.h : 0.5f;
            if (pic.reloadsOff && cab::standalone::offPicture(u, v)) b |= lightgun::kSecond;
            for (const auto& k : kOnStick)
                if (b & k.gun) held |= 1u << k.pad;
            cab::vpad::axis(n, SDL_GAMEPAD_AXIS_RIGHTX, cab::standalone::stickOf(u));
            cab::vpad::axis(n, SDL_GAMEPAD_AXIS_RIGHTY, cab::standalone::stickOf(v));
            standaloneGunAimed[n] = true;
        } else if (stick && standaloneGunAimed[n]) {
            cab::vpad::axis(n, SDL_GAMEPAD_AXIS_RIGHTX, 0);
            cab::vpad::axis(n, SDL_GAMEPAD_AXIS_RIGHTY, 0);
            standaloneGunAimed[n] = false;
        } else if (!stick && program && g.present) {
            const uint32_t retro =
                cab::standalone::gunPadPresses(*program, g.buttons, players::count() > 0);
            for (const auto& k : kBeside)
                if (retro & (1u << k.retro)) held |= 1u << k.pad;
        }
        for (int b = 0; b < SDL_GAMEPAD_BUTTON_COUNT && b < 32; ++b) {
            const bool now = (held >> b) & 1u, was = (standaloneGunHeld[n] >> b) & 1u;
            if (now != was) cab::vpad::button(n, static_cast<SDL_GamepadButton>(b), now);
        }
        standaloneGunHeld[n] = held;
    }
}

// THE GUNS AN EMULATOR OF ITS OWN WAS HANDED end with its game: nothing told
// of them any more, and the virtual guns gone.
void App::endProgramGuns() {
    lightgun::setFollower(nullptr);
    cab::vgun::close();
    standaloneGunHeld[0] = standaloneGunHeld[1] = 0;
    standaloneGunAimed[0] = standaloneGunAimed[1] = false;
}

// THE DOTS AND THE DIM, ON THIS WINDOW OVER THE GAME, and nothing else: it
// is gamescope's overlay while the emulator has the screen
// (startStandalone), drawn transparent wherever nothing is. The dots are
// white for the left stick's, red for the right's, as Sony's two pointers
// are; each with a dark rim so it shows on any picture, and a little
// smaller while it touches. The dim goes over them, as over everything,
// deeper than elsewhere because gamescope mixes this window in linear light
// (idle::overlayDepth), so the game under it dims as much as any other.
// NEITHER MOVES WITH THE PIXEL SHIFT: this window cannot move the game's
// picture, and a dim moved off it would leave a bright strip at one edge.
void App::drawOverGame() {
    int dw = 0, dh = 0;
    SDL_GetWindowSizeInPixels(window, &dw, &dh);
    renderer.setPixelShift(0, 0);
    renderer.beginFrame(dw, dh);
    renderer.presentScene();
    // A LinkUp friend's bars and glow around the host's game, under the rest (#692).
    if (linkupPictureBehind()) linkupPlay.drawPlace(renderer);
    // The light gun's border (followGunsInGame), under the dots and the dim.
    if (session.gunBorder) drawGunBorder(gunBorderEdge(dh));
    for (int d = 0; pointer.on && d < 2; ++d) {
        if (d == 1 && !pointer.second) break;
        const float r = pointer.finger[d] ? kDotPressed : kDotRadius;
        ui::Rect dot;
        dot.x = pointer.x[d] * ui::kCanvasWidth - r;
        dot.y = pointer.y[d] * ui::kCanvasHeight - r;
        dot.w = dot.h = 2.0f * r;
        dot.radius = r;
        dot.fill = d == 0 ? ui::Color::white(0.92f) : ui::Color::rgb(0xE8343A, 0.92f);
        dot.border = 3.0f;
        dot.borderColor = ui::Color::black(0.55f);
        dot.shadowBlur = 8.0f;
        dot.shadowColor = ui::Color::black(0.4f);
        renderer.draw(dot);
    }
    drawNotice(renderer.scale());
    drawDim(/*onOverlay=*/true);
    standaloneDimDrawn = dimLayer.value();
    renderer.setPixelShift(shiftShown.dx, shiftShown.dy);
    SDL_GL_SwapWindow(window);
}

// THE CURTAIN OVER A PINBALL TABLE (#812, choices 10 and the first start of
// 2026-12-07 night): black over VPX's loading page until its log says the
// table is up. On a first start for this person (pinballReset) VPX's Reset is
// pressed 10 s after that, on player 1's virtual controller's Guide, which is
// VPX's Reset (standalone_vpx.cpp) and which no player's press ever reaches
// (takeStandaloneEvent), held 0.3 s, and the curtain lifts 3 s later. Timed
// from the table being up, never from the launch: a first start with no
// texture cache loads in up to 13 s (findings 15). Whatever happens, it lifts
// after 90 s, so a VPX that stops writing the line never hides the game.
// Only while the game has the screen: a pause stops the clock with the game.
void App::followPinballCurtain(float dt) {
    constexpr float kResetAfter = 10.0f, kResetHeld = 0.3f, kLiftAfter = 3.0f, kGiveUp = 90.0f;
    pinballFor += dt;
    if (pinballReadyAt < 0.0f && standaloneRun.ready()) pinballReadyAt = pinballFor;
    const bool up = pinballReadyAt >= 0.0f;
    if (up && pinballReset && pinballPressedAt < 0.0f && pinballFor - pinballReadyAt >= kResetAfter) {
        cab::vpad::button(0, SDL_GAMEPAD_BUTTON_GUIDE, true);
        pinballPressedAt = pinballFor;
        std::fprintf(stderr, "[pinball] Reset pressed, a first start\n");
    }
    if (pinballPressedAt >= 0.0f && pinballReset && pinballFor - pinballPressedAt >= kResetHeld) {
        cab::vpad::button(0, SDL_GAMEPAD_BUTTON_GUIDE, false);
        pinballReset = false;
    }
    const bool done = up && (pinballPressedAt < 0.0f ? !pinballReset
                                                      : !pinballReset &&
                                                            pinballFor - pinballPressedAt >= kLiftAfter);
    if (curtain.to > 0.0f && (done || pinballFor >= kGiveUp)) {
        if (!done) std::fprintf(stderr, "[pinball] not up after %.0f s; curtain lifted\n", kGiveUp);
        if (pinballReset && pinballPressedAt >= 0.0f)
            cab::vpad::button(0, SDL_GAMEPAD_BUTTON_GUIDE, false);
        pinballReset = false;
        curtain.retarget(0.0f, kCurtainUp);
    }
    curtain.tick(dt);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glDisable(GL_SCISSOR_TEST);
    glClearColor(0, 0, 0, curtain.value());
    glClear(GL_COLOR_BUFFER_BIT);
    SDL_GL_SwapWindow(window);
    if (curtain.to <= 0.0f && curtain.value() <= 0.001f) {
        pinballCurtain = false;
        standaloneClearFrames = 30;
        std::fprintf(stderr, "[pinball] curtain lifted after %.1f s\n", pinballFor);
    }
}
