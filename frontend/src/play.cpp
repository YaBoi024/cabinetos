// The game in play: the pads read into the core with the in-game
// shortcuts, fast forward and rewind, the picture, and the way out
// (finishExit: every save gathered around the unload, then its one snapshot
// queued for RomM), at Exit to Home and at a shutdown mid-game (#398,
// restructure batch f).

#include "app.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "arcadesettings.h"
#include "controls.h"
#include "core.h"
#include "dancemat.h"
#include "discs.h"
#include "fightstick.h"
#include "gunaim.h"
#include "guncamera.h"
#include "lightgun.h"
#include "platform.h"
#include "ps2.h"
#include "savepush.h"
#include "saves.h"
#include "savetable.h"
#include "screenfx.h"
#include "shortcuts.h"
#include "storage.h"
#include "vectrexsheets.h"
#include "vkhost.h"
#include "wii.h"
#include "wiiboard.h"

using namespace design;   // NOLINT: the design system's names (design.h, motion.h, card.h)

// A PRESS THAT ARRIVED WHILE A GAME CLOSED IS DROPPED, from every
// controller, on both ways home (a core here, an emulator of its own).
// Closing blocks for a moment (the unload, the saves), and a press queued
// meanwhile, a second press of A or a Remote's button bouncing, reached
// Home as a fresh one and started the game it had just left: A9
// 2026-10-03 21:53:49, Geometry Wars again 34 ms after Exit. The same
// family as #103, on the way out. Releases stay, and the power and Sleep
// keys always go through.
void App::dropPressesFromClosing() {
    SDL_PumpEvents();
    SDL_FilterEvents([](void*, SDL_Event* ev) {
        if (ev->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) return false;
        if (ev->type == SDL_EVENT_KEY_DOWN)
            return ev->key.key == SDLK_POWER || ev->key.key == SDLK_SLEEP;
        return true;
    }, nullptr);
}

void App::finishExit() {
    // A SCREENSHOT PCSX2 STILL OWES, while its game runs to give it
    // (presswriter.h), and before anything else asks PCSX2 for a frame.
    pressWriter.framesTaken();
    loadAfterSave = false;
    // THE SAVE'S PICTURE, while the game is still on screen: a save that
    // changed since its last picture takes one now (savepicture.h).
    savePicture.leaving(session, SDL_GetTicks());
    // TIME PLAYED (#128): the session ends as the game does, and goes to
    // RomM with the save. Game events (#716) says so, with the minutes.
    int64_t playedMs = 0;
    if (playClock.active()) {
        const playtime::Session played = playClock.finish(playtime::wallMs());
        playedMs = played.playedMs;
        playtime::close(storage::currentUser(), played);
        uploader.sendPlay();
        playedJustNow(session.romId, played);
    }
    gameEventEnded(playedMs);
    syncSave(session);
    // The disc in the drive, kept for this person's next Play (#162);
    // GameCube changes its own discs, so the core is asked.
    if (!session.discs.empty()) {
        // LEFT DURING INSERT'S WAIT: the disc goes in and the lid closes
        // before anything else, as it would have a moment later.
        if (session.discInserting) {
            cab::Core& c = cab::Core::shared();
            c.setDiscIndex(discIndexOf(session, session.discInserting));
            c.setDiscEjected(false);
            std::fprintf(stderr, "[disc] left during the change: disc %d in, lid closed\n",
                         session.discInserting);
            session.discInserting = 0;
        }
        syncDiscFromCore(session);
        if (session.discChange != disc::Change::Automatic)
            std::fprintf(stderr, "[disc] left on disc %d of %d\n", session.disc,
                         disc::highest(session.discs));
        // THE DRIVE BACK ON THE LIST'S FIRST ENTRY BEFORE THE UNLOAD, for
        // every core with a drive. Flycast (a172e00) keeps its disc index
        // across games: retro_unload_game never resets it, and read_m3u
        // reads no line unless it is 0, so after a change to disc 2 the
        // NEXT Dreamcast game's list read as empty and Flycast tried the
        // .m3u itself as a disc ("Unknown disk format"), refusing every
        // Dreamcast game until the app restarted. Measured 2026-10-11
        // (#162). RetroArch does not do this; it has the same exposure.
        // Reported upstream: flyinghead/flycast#2541. THE LID IS CLOSED
        // AGAIN: Flycast keeps the lid too, and a lid left open started
        // the next Dreamcast game with it open (measured 2026-10-11).
        // NOT PLAYSTATION 2, whose every start names its own disc (#871).
        cab::Core& core = cab::Core::shared();
        if (core.hasDiscControl() && !core.worksOwnTray() && core.discIndex() > 0) {
            const bool opened = core.setDiscEjected(true);
            const bool set = core.setDiscIndex(0);
            const bool closed = core.setDiscEjected(false);
            std::fprintf(stderr, "[disc] the drive put back on the first entry before the "
                                 "unload: open %s, set %s, close %s\n",
                         opened ? "yes" : "no", set ? "yes" : "no", closed ? "yes" : "no");
        }
    }
    // Before the unload: rcheevos reads the core's memory until told not to.
    ra::endGame();
    // And the same curtain on the way out — `unloadGame` blocks too, and a
    // game vanishing into Home mid-frame is the same cut in the other
    // direction.
    curtain.from = curtain.to = 1.0f;
    curtain.elapsed = curtain.duration;
    curtain.retarget(0.0f, kCurtainUp);
    cab::Core::shared().unloadGame();
    vectrexsheets::release();
    closePs2Window();
    // AND THE EMULATOR SHUT DOWN, retro_deinit, as RetroArch's Close Content
    // does, before any save below is gathered. Until 2026-10-28 this waited
    // for the next launch, and libretro MAME writes its NVRAM, settings and
    // high scores only there (measured on the A9: a quit wrote nothing), so
    // they came late, or never when the console was switched off. Every core,
    // since a core may write anything at deinit; the next launch loads it
    // afresh, as it always has. After closePs2Window, the order PlayStation 2
    // had at the next launch.
    cab::Core::shared().unload();
    // AFTER the unload, for the one platform whose save is a tree. The
    // battery above is read out of the core's own memory and is finished
    // the moment the game stopped writing to it; a directory save is files
    // on a disk, and retro_unload_game is where a core flushes them. The
    // reference implementation captures this class after shutdown for
    // exactly that reason, and it is the same rule that lost saves here
    // once already when it was ignored.
    //
    // Safe to run twice: syncDirSave compares against its own baseline and
    // gathers nothing when nothing moved.
    if (!session.dirSaveRoot.empty()) syncDirSave(session);
    // The HOME Menu's rumble switch, read back from the game's SYSCONF
    // now that Dolphin has written it (#274, wii.h). Every Wii game has
    // its NAND under its save directory.
    if (session.platformSlug == "wii" && session.core == "dolphin")
        wii::keepRumbleFrom(session.saveDir + "/User/Wii/shared2/sys/SYSCONF");
    // And the same trigger for the same reason, for the class that is one
    // file rather than a tree. This is where a Dreamcast's card, which
    // Flycast writes under the disc's product number, goes back to the
    // game's own name.
    syncFileSaves(session);
    // The save's picture finished, if it is still being made, and every
    // state and screenshot this game was asked for (presswriter.h): the push
    // below carries the states and their pictures.
    savePicture.finish(session, SDL_GetTicks());
    pressWriter.finish(menuNotice);
    // WHAT THE SESSION LEFT GOES UP AS ONE SNAPSHOT, ONCE, now that the game
    // has closed and every kind of save is gathered and written on this
    // console (#346, savepush.h): marked as owed here, sent on the upload
    // queue's thread. Nothing changed means nothing sent.
    savepush::leave(session, storage::currentUser(), uploader);
    // The game ended: its note that it was playing goes (saves.h,
    // notePlaying), now that what it saved is marked owed.
    cab::standalone::removePlayingNote(session.saveDir);
    // A dance mat's raw node, opened for the game, closes with it (dancemat.h).
    dancemat::close();
    // Whatever sound the game had queued goes with it, rather than playing
    // on over Home (see where the stream's rate is set, at launch).
    if (audioStream) SDL_ClearAudioStream(audioStream);
    pendingStateId = 0;
    pendingStatePath.clear();
    pendingResume = false;
    // A quit that was waiting on the core is answered by any exit, or the
    // next game's pumpExit would quit it the moment it is up (#398). So is
    // a Power menu choice waiting with it (#473): pumpExit has kept its own.
    exitPending = false;
    powerAfterExit.reset();
    stateHold = stateHoldWaiting = false;
    rewindKeep.reset();
    rewindAvailable = -1;
    rewindLastFrame = 0;
    rewindWorstMs = 0.0;
    detailStates.stale = true;   // Continue from may have changed
    playing = false;
    platform::gamePlaying(false, "");   // FORK (Android): its buttons away, screen-on off
    overlayOpen = false;
    // THE MENU GOES WITH THE GAME, as it does for an emulator of its own
    // (finishStandalone): faded out, its scrim and panel went on fading
    // over Home after the game had gone (MMagTech on the TV, 2026-10-19).
    // exitToHome's wait for a booting core still fades it, since the game
    // is on screen then.
    overlayFade.from = overlayFade.to = 0.0f;
    overlayFade.elapsed = overlayFade.duration;
    dropPressesFromClosing();
    std::fprintf(stderr, "[overlay] exited to Home\n");
    linkupHostGameEnded();
}

void App::exitToHome() {
    if (!cab::Core::shared().running()) {
        // Still building the machine. Close the overlay so the quit looks
        // like it was accepted — it has been — and let the loop finish it.
        exitPending = true;
        exitWaitStart = SDL_GetTicksNS();
        overlayOpen = false;
        overlayFade.retarget(0.0f, overlayFadeSeconds);
        std::fprintf(stderr, "[overlay] quit accepted; waiting for the core to boot\n");
        return;
    }
    finishExit();
}

void App::pumpExit() {
    if (!exitPending || !playing) return;
    // WALL CLOCK, NOT FRAMES, and that distinction is the whole fix. The
    // first version capped the wait at 120 FRAMES, which crashed in one
    // configuration and not another for a reason that looked like magic: a
    // capture at 1920x1080 and one at the 1024x768 window differ threefold
    // in fill rate on a software rasteriser, so the same 120 frames are
    // seconds in one and an instant in the other. The core's boot takes the
    // time it takes.
    const double waited = (SDL_GetTicksNS() - exitWaitStart) / 1e9;
    const bool up = cab::Core::shared().running();
    if (up || waited > 15.0) {
        std::fprintf(stderr, "[overlay] quitting after %.1fs%s\n", waited,
                     up ? "" : " — the core never booted, unloading anyway");
        exitPending = false;
        // A Power menu choice that waited for the core (#473) is made now,
        // once the game is left.
        const std::optional<power::Action> then = powerAfterExit;
        finishExit();
        if (then) powerAct(*then);
    }
}

// A PS2 DISC PCSX2 CANNOT OPEN ENDS THE GAME AND SAYS SO (#506), as a
// game whose core will not load it does (loadLaunchedGame). It started as
// if it were playing, with nothing on the screen: PCSX2's start returns
// before the machine is built, and the machine that then failed was never
// asked about again (Destroy All Humans! 2, a CHD made with createcd from
// a DVD). Asked every frame until the machine runs. A game that never ran
// is not time played and does not move up Recent. The words are
// MMagTech's; a BIOS missing on the server keeps its own.
void App::watchPs2Start() {
    if (!playing) return;
    cab::Core& core = cab::Core::shared();
    if (!core.isPs2() || core.running()) return;
    const std::string why = ps2::stoppedWhy();
    if (why.empty()) return;
    std::fprintf(stderr, "[ps2] the machine stopped before it ran: %s\n", why.c_str());
    if (playClock.active()) playClock.finish(playtime::wallMs());
    finishExit();
    refuseLaunch(launchJob.biosMissing.load()
                     ? "No " + launchJob.systemName + " BIOS on the server"
                     : std::string("Disc can't be read"));
}

// A GAME THE CORE REFUSED AFTER SAYING IT LOADED IT ENDS AND SAYS SO
// (#819), as one it will not load does (loadLaunchedGame): AnyBOR answers its
// load true and draws its own error page for a game it will not play (a
// protected SPAK, a 7z or a RAR), and logs why at error level
// (Core::refusedGame). Asked every frame while a game plays. Nothing of it is
// time played, and the game's page says "Couldn't start this game", as for
// any game that will not start.
void App::watchCoreRefusal() {
    if (!playing || !cab::Core::shared().refusedGame()) return;
    std::fprintf(stderr, "[launch] %s refused the game after loading it\n",
                 session.core.c_str());
    if (playClock.active()) playClock.finish(playtime::wallMs());
    finishExit();
    refuseLaunch("Couldn't start this game");
}

// REAL WII REMOTES (#200): while a Wii game runs Dolphin drives them,
// and a press of HOME is the game's HOME menu, as on a Wii. Out of the
// game each Remote gets its own light again. HOME HELD ON ONE IS THE
// CONSOLE'S OWN MENU IN EVERY GAME, an emulator of its own included, as
// both stick clicks are on a pad: in any other game the Remote plays
// nothing, and a Remote that started one with no pad on was stuck in it.
// The frame loop calls this, and watchStandalone does while an emulator
// of its own has the screen, since the loop then stops before its call.
void App::followRemotesInGame() {
    wiiremote::setGameRunning(playing && session.platformSlug == "wii");
    wiiremote::setInGame(playing || standaloneRun.active());
    if (wiiremote::boardsHeld() && !wiiboard::stillWaits(playing, cab::Core::shared().framesRun()))
        wiiremote::holdBoards(false);
    if (!wiiremote::takeHomeHold()) return;
    if (standaloneRun.active() && !standalonePaused) openStandaloneMenu();
    else if (playing || standalonePaused || overlayOpen) toggleOverlay();
}

// THE LIGHT GUN'S BORDER (#575 rule 9): 2% of the screen's height, in whole
// pixels of the screen it is drawn on.
float App::gunBorderEdge(int dh) const {
    return dh > 0 ? std::round(lightgun::kBorderShare * static_cast<float>(dh)) /
                        (static_cast<float>(dh) / ui::kCanvasHeight)
                  : lightgun::kBorderShare * ui::kCanvasHeight;
}

// White around the whole screen, every pixel of it 255: four exact
// rectangles (Renderer::fillExact) on the screen's whole pixels, the edge's
// width in from each side. As four shapes, each soft edge left grey where it
// crossed another side's white (245, 200, 200, 245 measured in each corner at
// 4K), the inner edge was soft, and the dither left pixels at 254.
void App::drawGunBorder(float edge) {
    const float w = ui::kCanvasWidth, h = ui::kCanvasHeight;
    const ui::Color white = ui::Color::white(1.0f);
    renderer.fillExact(0, 0, w, edge, white);
    renderer.fillExact(0, h - edge, w, edge, white);
    renderer.fillExact(0, 0, edge, h, white);
    renderer.fillExact(w - edge, 0, edge, h, white);
}

// LIGHT GUNS (#575, lightgun.h). Where their presses go: the menus while
// nothing plays, the pause menu or the calibration screen is up, or a loaded
// state waits on "Press (A) to continue", which the trigger answers as a
// pad's A does; the game otherwise. A press in a
// game is a press for the screen's dim and time played, as a pad's is. The
// rear right button held a second opens the pause menu in every game, an
// emulator of its own included, and closes it, as a Wii Remote's HOME held
// does (rule 3). In a light-gun game a gun plugged in mid-game goes into the
// port its core takes it in (Core::plugGun), and once a gun has been in, the
// border stays for the game. WHOEVER STARTED A HOME GAME DECIDES: in one a
// gun's press on Play did not start, each gun comes in on its first trigger
// pull in the game (Core::letGunIn, lightgun::gunsWaitForTrigger), and until
// one has it is no light-gun game. A gun whose port is the pad beside gun 1's
// (the Master System's gun 2) comes in on its own trigger the same way,
// however the game started.
// A LIGHT-GUN GAME is one the lists name on a core the console puts the gun
// in for, or any game whose core put its own gun in and reads it (Duck Hunt).
// A GUN'S D-PAD HELD LEFT three seconds opens the calibration screen over a
// light-gun game, a core's or an emulator of its own's (gunGameHasScreen),
// which it pauses (rule 13; guncalibration.cpp): an emulator of its own is
// paused as its pause menu pauses it (openStandaloneCalibration). Never in
// the menus, where the D-pad only moves through them and Settings' Calibrate
// opens the screen, nor over any other game, where a gun does nothing but the
// pause menu's hold (rule 3); a hold made there is dropped as it is made, and
// one made on the open screen is noted there (lightgun::calibrateHere). AND
// THE CAMERAS (guncamera.h) are kept while a light-gun game shows its border
// and is being played, and while the calibration screen is open, and at no
// other time. The border is the
// console's own, over a game of ours or over an emulator of its own's
// picture, or the one an emulator of its own draws itself
// (Emulator::ownGunBorder). SINDEN'S SOFTWARE (gunaim.h) runs while a
// light-gun game has the screen, paused or not (gunGameHasScreen), and
// while the calibration screen is open; at no other time but the seconds a
// copy takes to load a gun's settings, as the gun comes or the Recoil switch
// changes.
// The frame loop calls this, and watchStandalone does while an emulator of
// its own has the screen.
void App::followGunsInGame() {
    const bool inGame = playing || standaloneRun.active();
    lightgun::setInMenus(!inGame || overlayOpen || standalonePaused || stateHold ||
                         gunCal.open());
    lightgun::setInGame(inGame);
    lightgun::setCalibrateHere(lightgun::calibrateHere(gunGameHasScreen(), gunCal.open()));
    if (int n = -1; lightgun::takeCalibrateHold(&n)) {
        if (standaloneRun.active() && !standalonePaused) openStandaloneCalibration(n);
        else openGunCalibration(n);
    }
    const cab::standalone::Emulator* program = standaloneRun.emulator();
    const bool ownBorder = program && program->ownGunBorder;
    cab::Core& core = cab::Core::shared();
    if (playing && (session.gunDevice || (session.gunsByCore && core.gunPortsRead())))
        for (int n = 0; n < lightgun::kMaxGuns; ++n)
            if (core.gunWaits(n) && (lightgun::gun(n).buttons & lightgun::kTrigger) &&
                core.letGunIn(n))
                std::fprintf(stderr, "[lightgun] gun %d's trigger brings it into %s\n", n + 1,
                             session.title.c_str());
    if (gunGameHasScreen()) {
        const unsigned plugged = lightgun::plugged();
        if (playing)
            for (int n = 0; n < lightgun::kMaxGuns; ++n)
                if (plugged & (1u << n)) core.plugGun(n);
        // THE BORDER (#575 rule 9), once a gun has been plugged in, for the
        // rest of the game
        // (docs/decisions/2026-11-27-light-gun-border-stays-for-the-game.md):
        // the console's own, around the whole screen. Over a game of ours its
        // picture is drawn inside it (drawGamePicture). Over an emulator of
        // its own it is on this window (drawOverGame) and cannot shrink the
        // program's picture, so it covers that picture's outermost rows,
        // those inside 2% of the screen's height from its edge (in a 4:3 game
        // on a wide screen, only at the top and the bottom); the gun aims at
        // the whole screen and the program lays that onto its picture, so the
        // aim is unchanged. A program that draws the border itself, the
        // picture fitted inside it, gets none of the console's
        // (Emulator::ownGunBorder;
        // docs/decisions/2026-11-28-light-gun-border-over-a-program.md).
        if (plugged && !session.gunBorder && !ownBorder) {
            session.gunBorder = true;
            if (program) pointer.dirty = std::max(pointer.dirty, 3);
            std::fprintf(stderr, "[lightgun] the border is up for %s\n", session.title.c_str());
            ps2ClearFrames = 30;
        }
    }
    // THE CAMERAS, kept while a light-gun game shows its border and is
    // played: not under the pause menu or the calibration screen, nor held on
    // a state's "Press (A) to continue", nor while an emulator of its own is
    // paused or closing.
    const bool held = overlayOpen || stateHold || stateHoldWaiting || standalonePaused ||
                      standaloneRun.stopping() || gunCal.open();
    guncamera::setWanted(gunGameHasScreen() && (session.gunBorder || ownBorder) && !held,
                         gunCal.open());
    gunaim::setWanted(gunGameHasScreen() || gunCal.open());
    if (lightgun::takePressInGame()) {
        playClock.touch();
        idleWatch.input(clockSeconds());
    }
    if (!lightgun::takePauseHold()) return;
    if (standaloneRun.active() && !standalonePaused) openStandaloneMenu();
    else if (playing || standalonePaused || overlayOpen) toggleOverlay();
}

bool App::gunGameHasScreen() const {
    const cab::Core& core = cab::Core::shared();
    const bool coreGunGame =
        (session.gunDevice != 0 || (session.gunsByCore && core.gunPortsRead())) && core.gunsIn();
    return (playing && coreGunGame) || (standaloneRun.active() && session.gunProgram);
}

// Buttons first, then run: a core samples input inside retro_run,
// so anything set afterwards is a frame late.
// Returns whether rewind is held this frame (pace.cpp steps the game by it).
bool App::readGameInput(cab::Core& core) {
    followControls();
    cab::PadState pad;
    const bool* keys = SDL_GetKeyboardState(nullptr);
    auto held = [&](SDL_Scancode k) { return keys && keys[k]; };
    pad.buttons = 0;
    // The RetroPad, which every core speaks whatever the real hardware
    // had. Keyboard here; a real pad is wired the same way below.
    using cab::bit;
    if (held(SDL_SCANCODE_UP)) pad.buttons |= bit(cab::Up);
    if (held(SDL_SCANCODE_DOWN)) pad.buttons |= bit(cab::Down);
    if (held(SDL_SCANCODE_LEFT)) pad.buttons |= bit(cab::Left);
    if (held(SDL_SCANCODE_RIGHT)) pad.buttons |= bit(cab::Right);
    if (held(SDL_SCANCODE_X)) pad.buttons |= bit(cab::A);
    if (held(SDL_SCANCODE_Z)) pad.buttons |= bit(cab::B);
    if (held(SDL_SCANCODE_RETURN)) pad.buttons |= bit(cab::Start);
    if (held(SDL_SCANCODE_RSHIFT)) pad.buttons |= bit(cab::Select);
    // The disc rig's presses (#162, --disc-script `press`).
    if (discScript.pad && core.framesRun() < discScript.padUntil)
        pad.buttons |= discScript.pad;

    // A real pad, mapped by SDL's own gamepad abstraction so the
    // hundreds of controllers in its database all arrive the same way.
    // The keyboard is player one as well: both OR together, neither is
    // required.
    //
    // EVERY SEATED PAD IS ITS OWN PLAYER (players.h, issue #64). Until
    // 2026-09-26 a game read only the first pad SDL listed, so a second
    // person's pad walked the menus and did nothing in a game.
    bool fastForward = false, rewinding = false;
    const bool menuWasUp = overlayOpen || stateHold || gunCal.open() || menuUpAtLastRead;
    menuUpAtLastRead = overlayOpen || stateHold || gunCal.open();
    for (int p = 0; p < players::kMax; ++p) {
        cab::PadState st = p == 0 ? pad : cab::PadState{};
        if (SDL_Gamepad* gp = players::gamepad(p)) {
            auto down = [&](SDL_GamepadButton b) {
                return SDL_GetGamepadButton(gp, b);
            };
            // A DANCE MAT'S ARROWS (dancemat.h) come from its own report,
            // which keeps a jump that SDL's hat reads as nothing; any other
            // pad's d-pad is SDL's, untouched.
            const SDL_JoystickID padId = SDL_GetGamepadID(gp);
            const dancemat::Mat* mat = players::danceMat(padId);
            uint32_t dpad = 0;
            if (down(SDL_GAMEPAD_BUTTON_DPAD_UP)) dpad |= bit(cab::Up);
            if (down(SDL_GAMEPAD_BUTTON_DPAD_DOWN)) dpad |= bit(cab::Down);
            if (down(SDL_GAMEPAD_BUTTON_DPAD_LEFT)) dpad |= bit(cab::Left);
            if (down(SDL_GAMEPAD_BUTTON_DPAD_RIGHT)) dpad |= bit(cab::Right);
            st.buttons |= dancemat::dpad(p, padId, mat, dpad);
            // South is the bottom face button whatever it is
            // labelled: A on Xbox, B on Nintendo, Cross on
            // PlayStation. SDL normalises by POSITION, which is the
            // only thing that is actually the same across pads.
            if (down(SDL_GAMEPAD_BUTTON_SOUTH)) st.buttons |= bit(cab::B);
            if (down(SDL_GAMEPAD_BUTTON_EAST)) st.buttons |= bit(cab::A);
            if (down(SDL_GAMEPAD_BUTTON_WEST)) st.buttons |= bit(cab::Y);
            if (down(SDL_GAMEPAD_BUTTON_NORTH)) st.buttons |= bit(cab::X);
            if (down(SDL_GAMEPAD_BUTTON_START)) st.buttons |= bit(cab::Start);
            // A MAT'S SELECT HELD TWO SECONDS opens the pause menu, and
            // closes it (dancemat.h): the game hears it only as a tap,
            // once let go sooner.
            if (mat) {
                const dancemat::SelectHold::Step s =
                    matSelect[p].step(padId, down(SDL_GAMEPAD_BUTTON_BACK), SDL_GetTicks());
                if (s.select) st.buttons |= bit(cab::Select);
                if (s.pause && !stateHold && !stateHoldWaiting && !controlsPanel.listen) {
                    std::fprintf(stderr, "[dancemat] player %d: Select held, %s the menu\n", p + 1,
                                 overlayOpen ? "closing" : "opening");
                    toggleOverlay(padId);
                }
            } else if (down(SDL_GAMEPAD_BUTTON_BACK)) {
                st.buttons |= bit(cab::Select);
            }

            // THE SHOULDERS, THE TRIGGERS AND THE RIGHT STICK.
            // None of these were mapped until 2026-09-19 — the
            // pad sent a d-pad, four face buttons, Start, Select
            // and one stick, and RetroPad's other six inputs went
            // nowhere. Found by MMagTech on the A9 trying to play
            // Crazy Taxi, where the triggers ARE drive and
            // reverse, so the game could not be played at all.
            //
            // It survived because nothing headless presses a
            // button: every measurement to date drove the pad
            // from code or watched an attract demo.
            if (down(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER))  st.buttons |= bit(cab::L);
            if (down(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER)) st.buttons |= bit(cab::R);
            // L3/R3 also open the overlay as a pair (input.cpp), and
            // a lone click reaches the core only once kStickPairMs
            // has passed without the other (stickPair, app.h), so
            // the pair itself reaches nobody: on the DS and 3DS the
            // click a frame ahead tapped the touch screen as the
            // menu opened.
            {
                StickPair& sp = stickPair[p];
                if (sp.pad != SDL_GetGamepadID(gp)) sp = {{}, {}, SDL_GetGamepadID(gp)};
                const Uint64 now = SDL_GetTicks();
                const bool l3 = down(SDL_GAMEPAD_BUTTON_LEFT_STICK);
                const bool r3 = down(SDL_GAMEPAD_BUTTON_RIGHT_STICK);
                auto heard = [now](StickClick& c, bool raw, bool other) {
                    if (c.tapped) c.tapped = false;   // last frame's tap, let go
                    if (raw && !c.raw) c = {true, false, false, false, now};
                    if (raw) {
                        if (other && !c.heard) c.paired = true;
                        if (!c.paired && !c.heard && now - c.downAt >= kStickPairMs)
                            c.heard = true;
                        return c.heard;
                    }
                    const bool tap = c.raw && !c.heard && !c.paired;
                    c = {};
                    c.tapped = tap;
                    return tap;
                };
                if (heard(sp.l3, l3, r3)) st.buttons |= bit(cab::L3);
                if (heard(sp.r3, r3, l3)) st.buttons |= bit(cab::R3);
            }

            // Analog triggers as digital L2/R2, which is what a
            // RetroPad's L2/R2 are for every core in this set.
            // Half travel: a hair-trigger fires on the spring's
            // own slop and a full-travel one never fires on a worn
            // pad.
            const int kTrigger = 16384;
            const int lt = SDL_GetGamepadAxis(gp, SDL_GAMEPAD_AXIS_LEFT_TRIGGER);
            const int rt = SDL_GetGamepadAxis(gp, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER);
            if (lt > kTrigger) st.buttons |= bit(cab::L2);
            if (rt > kTrigger) st.buttons |= bit(cab::R2);
            // AND HOW FAR, not just whether. A Dreamcast reads its
            // triggers as a continuous value — they are the
            // accelerator and the brake in a driving game — and
            // Flycast asks for that through the analogue channel
            // rather than the button. The digital bits above still
            // go out for every core that wants a shoulder.
            //
            // A pad with switches instead of springs, which is what
            // a Switch Pro Controller's ZL and ZR are, hands SDL a
            // clean 0 or 32767 and arrives here as 0 or 1.
            st.leftTrigger = std::clamp(lt / 32767.0f, 0.0f, 1.0f);
            st.rightTrigger = std::clamp(rt / 32767.0f, 0.0f, 1.0f);

            st.leftX = SDL_GetGamepadAxis(gp, SDL_GAMEPAD_AXIS_LEFTX) / 32767.0f;
            st.leftY = SDL_GetGamepadAxis(gp, SDL_GAMEPAD_AXIS_LEFTY) / 32767.0f;
            st.rightX = SDL_GetGamepadAxis(gp, SDL_GAMEPAD_AXIS_RIGHTX) / 32767.0f;
            st.rightY = SDL_GetGamepadAxis(gp, SDL_GAMEPAD_AXIS_RIGHTY) / 32767.0f;
        }
        // FORK (iOS): THE ON-SCREEN BUTTONS ARE PLAYER ONE'S SECOND HAND (players.h, onScreen). With
        // no other pad they are player one's pad and the block above read them; with one, the game
        // hears both. Only the buttons the phone draws: no triggers, no sticks.
        if (p == 0) {
            SDL_Gamepad* tp = players::onScreen();
            if (tp && tp != players::gamepad(0)) {
                auto down = [&](SDL_GamepadButton b) { return SDL_GetGamepadButton(tp, b); };
                if (down(SDL_GAMEPAD_BUTTON_DPAD_UP)) st.buttons |= bit(cab::Up);
                if (down(SDL_GAMEPAD_BUTTON_DPAD_DOWN)) st.buttons |= bit(cab::Down);
                if (down(SDL_GAMEPAD_BUTTON_DPAD_LEFT)) st.buttons |= bit(cab::Left);
                if (down(SDL_GAMEPAD_BUTTON_DPAD_RIGHT)) st.buttons |= bit(cab::Right);
                if (down(SDL_GAMEPAD_BUTTON_SOUTH)) st.buttons |= bit(cab::B);
                if (down(SDL_GAMEPAD_BUTTON_EAST)) st.buttons |= bit(cab::A);
                if (down(SDL_GAMEPAD_BUTTON_WEST)) st.buttons |= bit(cab::Y);
                if (down(SDL_GAMEPAD_BUTTON_NORTH)) st.buttons |= bit(cab::X);
                if (down(SDL_GAMEPAD_BUTTON_START)) st.buttons |= bit(cab::Start);
                if (down(SDL_GAMEPAD_BUTTON_BACK)) st.buttons |= bit(cab::Select);
                if (down(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER)) st.buttons |= bit(cab::L);
                if (down(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER)) st.buttons |= bit(cab::R);
            }
        }
        // THE SHORTCUT BUTTON (shortcuts.h), only with the switch on.
        // While it is held the game hears nothing from this pad's
        // buttons, so neither it nor the second button of a shortcut
        // reaches the game; on release, whatever is still held is kept
        // back until let go, the way the menu's buttons are (#103).
        // A tap opens the pause menu, or closes it. Shortcuts do
        // nothing while the menu is up, but still count as a hold.
        // WHILE A DEVICE STREAMS, ITS HOME ALWAYS OPENS THE MENU,
        // switch or not: a phone's touch controls cannot click both
        // sticks, and holding Select is Home there (Sunshine's
        // back_button_timeout), so it is the one way to pause from any
        // app (MMagTech, 2026-10-08). The shortcuts themselves stay
        // the switch's. The pads seated during a stream are only the
        // stream's, so nothing changes at the TV. A FIGHT STICK'S HOME,
        // AND A GUITAR'S, OPEN IT THE SAME WAY, in every game: neither has
        // the stick clicks for the pair to hand (fightstick.h, guitar.h).
        const bool combos = shortcuts::enabled();
        // LinkUp's friend pauses on their own console: player two's pad holds no shortcut here.
        if (SDL_Gamepad* gp = players::gamepad(p);
            gp && !players::setAside(SDL_GetGamepadID(gp)) &&
            (combos || players::streaming() || players::stick(SDL_GetGamepadID(gp)) ||
             players::guitar(SDL_GetGamepadID(gp)))) {
            ShortcutHold& h = shortcutHold[p];
            const SDL_JoystickID who = SDL_GetGamepadID(gp);
            if (h.down && h.pad != who) h = {};
            const bool down = shortcuts::held(gp);
            // The shortcut button pressed to end a wait is that press,
            // not a tap that opens the menu on its release.
            if (down && !h.down) h = {true, stateHoldJustEnded, st.buttons, who};
            if (h.down) {
                if (combos && down && (st.buttons & bit(cab::R2)) && !overlayOpen &&
                    !stateHold && !stateHoldWaiting)
                    fastForward = true;
                if (combos && down && (st.buttons & bit(cab::L2)) && !overlayOpen &&
                    !stateHold && !stateHoldWaiting)
                    rewinding = true;
                const uint32_t fresh = st.buttons & ~h.before;
                h.before = st.buttons;
                if (fresh) {
                    h.used = true;
                    // The screenshot shortcut works in the pause menu too,
                    // on the paused frame. Nothing else does there.
                    if (combos && overlayOpen && !powerMenu && !controlsPanel.listen &&
                        (fresh & bit(cab::Y))) {
                        std::fprintf(stderr,
                                     "[shortcuts] player %d: screenshot, paused\n", p + 1);
                        screenshotNow(session, pressWriter, menuNotice);
                    }
                    if (combos && !overlayOpen && !stateHold && !stateHoldWaiting) {
                        const bool save = fresh & bit(cab::R);
                        const bool load = !save && (fresh & bit(cab::L));
                        if (!save && !load && (fresh & bit(cab::Y))) {
                            std::fprintf(stderr, "[shortcuts] player %d: screenshot\n",
                                         p + 1);
                            screenshotNow(session, pressWriter, menuNotice);
                        }
                        if ((save || load) && !session.snapshots) {
                            menuNotice.say("No save states for this system",
                                           Tone::Info);
                        } else if (save) {
                            std::fprintf(stderr, "[shortcuts] player %d: save state\n",
                                         p + 1);
                            saveStateNow(session, pressWriter, menuNotice);
                        } else if (load) {
                            std::fprintf(stderr, "[shortcuts] player %d: load newest\n",
                                         p + 1);
                            loadLatestState();
                        }
                    }
                }
                if (!down) {
                    h.down = false;
                    heldThroughMenu[p] |= st.buttons;
                    // Not while Controls listens: the shortcut button
                    // is no control, and pressing it does nothing there.
                    if (!h.used && !stateHold && !stateHoldWaiting && !controlsPanel.listen) {
                        std::fprintf(stderr, "[shortcuts] player %d: tap, %s the menu\n",
                                     p + 1, overlayOpen ? "closing" : "opening");
                        toggleOverlay(who);
                    }
                } else {
                    st.buttons = 0;
                    st.leftTrigger = st.rightTrigger = 0;
                }
            }
        }
        // #103: what closed the menu is the menu's, not the game's.
        // The keyboard is in `st` for player one, so it is covered
        // too. A trigger that is swallowed goes to zero as well, or a
        // Dreamcast would still read the pull through its analogue
        // channel.
        if (menuWasUp) heldThroughMenu[p] = st.buttons;
        heldThroughMenu[p] &= st.buttons;
        st.buttons &= ~heldThroughMenu[p];
        if (heldThroughMenu[p] & bit(cab::L2)) st.leftTrigger = 0;
        if (heldThroughMenu[p] & bit(cab::R2)) st.rightTrigger = 0;
        // A FIGHT STICK IN AN ARCADE GAME (fightstick.h): its eight
        // buttons, read above as any pad's and kept from the game above
        // the same way, are moved last to where the game's layout puts
        // them. No other pad, and no other game, has a layout. CONTROLS
        // (controls.h): where this person moved the game's buttons for
        // this kind of pad, the same place, over the layout or the plain
        // table, in its stead.
        if (SDL_Gamepad* gp = players::gamepad(p)) {
            const fightstick::Layout* layout = fightstick::forPort(p, gp, session.arcadeCore());
            if (const controls::Map* moved = controls::forPort(p, gp, layout))
                controls::apply(*moved, st);
            else if (layout)
                fightstick::apply(*layout, st);
        }
        // A DS OR 3DS GAME'S SCREENS (screenview.h): player 1's L3, as the
        // game is about to hear it, shows both, the top alone or the bottom
        // alone, at once. The DS's lid moves to R2.
        if (p == 0)
            if (const std::optional<screenview::View> v =
                    screenview::step(screenPress, session.core, st.buttons, core.framesRun()))
                for (const auto& kv : screenview::coreOptions(session.core, *v))
                    core.setOptionLive(kv.first, kv.second);
        // HOLDING START IN AN ARCADE GAME (#577, arcadesettings.h): player
        // 1's buttons as the game is about to hear them, so a hold kept from
        // the game above does not count; and in a light-gun game the rear
        // left of player 1's gun, gun 1, by the same rule (#575 rule 10).
        if (p == 0)
            core.setKey(arcadesettings::kMenuKey,
                        arcadesettings::step(
                            arcadeHold, session.arcadeCore(), st.buttons, core.framesRun(),
                            session.gunDevice && (lightgun::gun(0).buttons & lightgun::kStart)));
        else
            arcadesettings::keepClicks(session.arcadeCore(), st.buttons);
        core.setPad(p, st);
    }
    // THE LIGHT GUNS (#575), in a game on a core that takes them: each gun's
    // aim laid onto the picture where it was drawn last frame (by this
    // window, or by PCSX2 in its own: followPs2Picture), for the port the
    // core's rules give it (Core::setGuns), and while a menu is up none of
    // its buttons (lightgun::gun), as a pad's are kept from the game above.
    // In any other game a gun plays nothing.
    followPs2Picture();
    for (int n = 0; n < lightgun::kMaxGuns; ++n) {
        cab::GunState g;
        if (session.gunDevice || session.gunsByCore) {
            const lightgun::Gun gun = lightgun::gun(n);
            g.present = gun.present;
            g.buttons = gun.buttons;
            g.onPicture = gun.present &&
                          lightgun::onPicture(gun.x, gun.y, gunPicture[0], gunPicture[1],
                                              gunPicture[2], gunPicture[3], &g.x, &g.y);
        }
        core.setGun(n, g);
    }

    // Wall-clock pacing is the product's, and it is wrong for a
    // capture. `--frames 180` asks for 180 drawn frames, and with
    // nothing to wait for offscreen those 180 take under a tenth of a
    // second — so the core is paced against a tenth of a second and
    // emulates FIVE frames, which is a black boot screen for every
    // console ever made. The first run of Mupen64Plus reported exactly
    // that and it looked like the core had failed.
    //
    // So a capture steps one emulated frame per drawn frame: `--frames`
    // then means what it says, and the same command gives the same
    // picture on a fast machine and a slow one. The instrument being
    // the thing that is wrong has cost this project a day already.
    // THE OVERLAY PAUSES THE EMULATOR. It did not until 2026-09-19,
    // so the game carried on being played behind the menu — in Crazy
    // Taxi you would still be driving while reading it. Cabinet
    // always did this (`openMenu` set `renderer.paused = true`);
    // this console simply never did, because nobody had opened the
    // overlay with a game they were actually playing.
    //
    // Not the game's own pause: the core stops being stepped, which
    // works for every system whether or not it has a pause button.
    // AND FOR PLAYSTATION 2 THAT IS NOT ENOUGH, because PCSX2 is not
    // stepped by this loop at all: it runs its own machine on a thread
    // of its own and would carry on playing behind the menu exactly as
    // every core did before 2026-09-19. It has to be TOLD. A no-op for
    // every libretro core, so it is stated unconditionally
    // rather than behind a test somebody has to remember.
    stateHoldJustEnded = false;
    if (fastForward &&
        !catalog::fastForwardAllowed(session.core.c_str(), session.platformSlug)) {
        if (!fastForwardSaid) menuNotice.say("No fast forward for this system", Tone::Info);
        fastForwardSaid = true;
        fastForward = false;
    } else if (!fastForward) {
        fastForwardSaid = false;
    }
    if (fastForward != (core.speed() > 1.0))
        std::fprintf(stderr, "[shortcuts] fast forward %s\n", fastForward ? "on" : "off");
    core.setSpeed(fastForward && !rewinding ? kFastForward : 1.0);
    // Whether this game can rewind, decided once it is running.
    // A core with no rewind is not asked its state's size: for Azahar that
    // question makes a whole state, up to 0.9 s, in the game's first frames.
    // NOTHING IS KEPT WITH THE SHORTCUTS OFF (MMagTech, 2026-10-29): the
    // shortcut is the only way to rewind, so the snapshots would hold the
    // game's frame twice a second for nothing. The switch is in Settings,
    // which a game never shows, so asking once per game is enough.
    if (rewindAvailable < 0 && core.running() && core.framesRun() > 0) {
        const bool shortcutsOn = shortcuts::enabled();
        const bool allowed = shortcutsOn && session.snapshots &&
                             catalog::rewindAllowed(session.core.c_str(), session.platformSlug);
        const size_t sz = allowed ? core.stateSize() : 0;
        rewindAvailable = allowed && sz > 0 ? 1 : 0;
        rewindLastFrame = core.framesRun();
        if (!shortcutsOn)
            std::fprintf(stderr, "[rewind] off: in-game shortcuts are off\n");
        else
            std::fprintf(stderr, "[rewind] %s (state %zu KB)\n",
                         rewindAvailable ? "available" : "not offered", sz / 1024);
    }
    // WHAT REWIND IS HOLDING, in the log each time it starts: the
    // numbers the memory budget was argued from, measured.
    static bool wasRewinding = false;
    if (rewinding && !wasRewinding && rewindAvailable == 1) {
        const size_t n = rewindKeep.count(), b = rewindKeep.bytes();
        std::fprintf(stderr,
                     "[rewind] %zu states, %.1f s, %.1f MB in memory "
                     "(%.0f KB each, from %zu KB); slowest snapshot %.1f ms\n",
                     n, n * 0.5, b / 1048576.0, n ? b / 1024.0 / n : 0.0,
                     core.stateSize() / 1024, rewindWorstMs);
        rewindStepWait = 0.0f;   // the first step is at once
    }
    wasRewinding = rewinding;
    if (rewinding && rewindAvailable != 1) {
        if (!rewindSaid) menuNotice.say("No rewind for this system", Tone::Info);
        rewindSaid = true;
        rewinding = false;
    } else if (!rewinding) {
        rewindSaid = false;
    }
    return rewinding;
}

// OURS ONLY WHILE A BUILT-IN GAME RUNS (#212). Paused over a separate
// emulator, gameUp is true and the core still holds the LAST
// built-in game's picture: Burnout 3 was drawn behind the pause
// menu over Mario Kart in Eden and stayed after Resume. That
// emulator draws its own picture; this window draws none of it.
void App::drawGamePicture(cab::Core& core, int dh) {
    // PCSX2 IN ITS OWN WINDOW draws the game (ps2window.cpp); over it, in a
    // light-gun game once a gun has come, this window draws the border, over
    // the picture's edges (followPs2Picture says why).
    if (playing && ps2Window && session.gunDevice && session.gunBorder) {
        drawGunBorder(gunBorderEdge(dh));
        return;
    }
    if (playing && core.texture() && core.frameWidth() > 0) {
        // Integer-scaled and centred. A Game Boy is 160x144 and its
        // pixels were each a deliberate choice; scaling by 6.4 makes
        // some of them twice the size of their neighbours, which is
        // visible from a sofa and looks like a fault. Phase 8 can offer
        // the non-integer option; the default should be honest.
        const float srcW = static_cast<float>(core.frameWidth());
        const float srcH = static_cast<float>(core.frameHeight());
        //
        // A VERTICAL ARCADE BOARD TURNS THE PICTURE AND THE LAYOUT
        // WITH IT. Its monitor was bolted into the cabinet sideways,
        // so the board renders sideways and asks for a quarter turn.
        // After the turn the picture is TALL: the rows running down
        // the screen are the source's columns.
        const bool quarterTurn = core.rotatedQuarterTurn();
        //
        // THE SHAPE IS THE CORE'S, TURNED OR NOT (cab::shownAspect,
        // core.h), and it is the shape of every picture made of the
        // game (Core::snapshot). A turned picture took its shape from
        // raw pixels until #725, on the belief that the boards that
        // turn have square ones: PGM's 448x224 and CPS-2's 384x224
        // have not, and their games were drawn too thin.
        const float shownAspect = core.shownAspect();
        //
        // EXCEPT for a hardware-rendered core, where integer scaling
        // is the wrong idea rather than a stricter one. A Dreamcast's
        // output is already a rendering of a 3D scene at whatever
        // internal resolution the core was asked for — there is no
        // grid of deliberate pixels to preserve — and at 3x internal
        // resolution the frame is 1920x1440, where flooring to an
        // integer gives zero, clamps to one, and draws 360 rows off
        // the bottom of the screen.
        //
        // Everything from here is in terms of the picture as SHOWN
        // rather than as stored, which is the only version of it the
        // screen has an opinion about.
        const float shownRows = quarterTurn ? srcW : srcH;
        //
        // AND A TURNED PICTURE FILLS THE HEIGHT RATHER THAN INTEGER
        // SCALING. MMagTech's call, 2026-09-19, asked because nothing
        // makes a vertical game fill a horizontal screen without
        // lying and the two honest answers differ. A 240x320 board
        // integer-scaled into 1080 points gives 3x, a 720-point-tall
        // window with 180 points of dead space above and below it on
        // top of the pillarboxing that is already unavoidable; filling
        // the height gives 3.375x and the largest true-shaped picture
        // the panel can show. The dot grid argument that earns integer
        // scaling a Game Boy is worth less here than the 33% of the
        // screen it costs.
        // EVERY SYSTEM FILLS THE HEIGHT NOW — changed 2026-09-21.
        //
        // MMagTech: *"all systems should go to top and bottom of the
        // screen."* Integer scaling was the default and it cost real
        // screen: a 320x240 core on a 1080 canvas scaled by 4 rather
        // than 4.5, so a 960-point picture sat inside 120 points of
        // black bar for no reason a person watching it would accept.
        //
        // WHAT IS GIVEN UP, because it is not nothing. An integer scale
        // makes every source pixel exactly the same size; 4.5 makes
        // some of them five rows tall and some four. On a Game Boy at
        // 160x144 that is a 7.5x scale and the unevenness is visible if
        // you go looking for it. The argument for integer scaling is
        // that those pixels were each a deliberate choice; the argument
        // against is that a third of the screen is a bigger price, and
        // it is the one MMagTech is paying.
        //
        // THE VERTICAL ARCADE BOARDS ALREADY WORKED THIS WAY and the
        // reasoning recorded for them is the same one, reached first:
        // "the dot grid argument that earns integer scaling a Game Boy
        // is worth less here than the 33% of the screen it costs". This
        // is that decision applied everywhere rather than in one place.
        //
        // `--integer-scale` puts it back, for comparing the two on a
        // television, which is the only place the question can be
        // settled.
        const bool integerScale =
            integerScaling && !core.hardwareRendered() && !quarterTurn;
        // THE LIGHT GUN'S BORDER (#575 rule 9): white, 2% of the screen's
        // height, around the whole screen, in a light-gun game once a gun
        // has been plugged in (followGunsInGame). The picture is drawn inside
        // it, by the same rule as always, in what the border leaves.
        const bool border = (session.gunDevice || session.gunsByCore) && session.gunBorder;
        const float edge = border ? gunBorderEdge(dh) : 0.0f;
        const float roomW = ui::kCanvasWidth - 2.0f * edge;
        const float roomH = ui::kCanvasHeight - 2.0f * edge;
        float scale = std::min(roomW / (shownRows * shownAspect), roomH / shownRows);
        if (integerScale) {
            // COUNTED IN THE SCREEN'S OWN ROWS, not the 1080-point
            // canvas (2026-10-02). On a 2160-line TV the canvas made
            // the steps twice as coarse: 240 rows got 4x, 960 of 1080
            // points with bars, where the real panel takes 9x and
            // fills exactly. Shown to MMagTech to decide again.
            const float perPoint =
                dh > 0 ? static_cast<float>(dh) / ui::kCanvasHeight : 1.0f;
            float rows = std::floor(scale * perPoint);
            if (rows < 1.0f) rows = 1.0f;
            scale = rows / perPoint;
        }
        // Real screen pixels per canvas point, for a screen look's
        // output size: read here, before `dh` means the picture.
        const float physPerPoint =
            dh > 0 ? static_cast<float>(dh) / ui::kCanvasHeight : 1.0f;
        // ON WHOLE SCREEN PIXELS, edges and size. A screen look is
        // drawn at a whole number of pixels and put on screen nearest
        // texel to pixel; a rectangle a fraction wider or off by half
        // a pixel repeated one column to make up the difference. On
        // the TV that is invisible, but it moved a CRT mask by one
        // pixel from there on, and Remote Play's shrink of the 4K
        // picture turned the shift into a green left half and a
        // purple right one, split at column 1924 (Double Dragon,
        // crt-easymode, 2026-10-07, #286).
        auto snap = [physPerPoint](float v) {
            return std::round(v * physPerPoint) / physPerPoint;
        };
        const float dh = snap(shownRows * scale);
        const float dw = snap(shownRows * scale * shownAspect);
        const float px = snap((ui::kCanvasWidth - dw) * 0.5f);
        const float py = snap((ui::kCanvasHeight - dh) * 0.5f);
        // Where the picture actually sits in that texture. A
        // software core answers "all of it, the right way up"; a
        // hardware core answers a corner of a larger target with its
        // rows the other way round, and neither the layout above nor
        // the draw below has to know which.
        float u0, v0, u1, v1;
        core.frameUV(u0, v0, u1, v1);
        // Said once per game. The picture's geometry is four numbers
        // that have to agree — what the core hands back, what it says
        // the shape is, the quad the layout builds, and the corner of
        // the texture that is sampled — and when the picture comes out
        // the wrong shape there is no way from outside to tell which
        // of the four is lying.
        {
            static int saidFor = -1;
            if (saidFor != session.romId) {
                saidFor = session.romId;
                std::fprintf(stderr,
                             "[picture] core %gx%g aspect %.4f%s -> quad %.0fx%.0f "
                             "(%.4f) at %.0f,%.0f  uv %.4f,%.4f..%.4f,%.4f\n",
                             srcW, srcH, core.avInfo().aspectRatio,
                             quarterTurn ? " TURNED" : "", dw, dh, dw / dh, px, py,
                             u0, v0, u1, v1);
            }
        }
        // Opaque, always. A game's frame is a picture, and whatever is
        // in its alpha channel is the emulated machine's own state
        // rather than a compositing instruction. Found on PPSSPP:
        // Lumines leaves the PSP framebuffer's alpha at nearly zero,
        // the blend took it literally, and the whole 1920x1080 capture
        // peaked at RGB (4,4,4) — a picture that was there all along
        // and read as a core that renders black.
        //
        // The turn goes to the DRAW and the shape goes to the layout,
        // and they are two different things. frameUV has already said
        // where the picture is in the texture and which way up its
        // rows are; rotation says how the picture it found is turned,
        // and the two compose — which is what a hardware-rendered
        // vertical board needs.
        // THE SCREEN LOOK (#122): RetroArch's shader files over the
        // picture, sized to the real pixels it covers on the screen,
        // in the game's own orientation and turned afterwards, as
        // RetroArch does. None chosen, or one that failed to load,
        // draws the picture as before.
        // FORK (phones): A DS GAME'S TWO SCREENS APART, where the machine places them
        // (platform::dsScreens): the frame's top half in one rectangle and its bottom
        // half in the other, each the shape it is. Only with both screens showing.
        touchPicture = TouchPicture{};
        touchPicture.shown = true;
        touchPicture.all[0] = px; touchPicture.all[1] = py;
        touchPicture.all[2] = dw; touchPicture.all[3] = dh;
        {
            float t[4], b[4];
            int pw = 0, ph = 0;
            if (session.core == "melonds" && screenPress.view == screenview::View::Both &&
                core.rotation() == 0 && platform::dsScreens(t, b) && window &&
                SDL_GetWindowSizeInPixels(window, &pw, &ph) && pw > 0 && ph > 0 &&
                ui::gCanvasScale > 0.0f) {
                auto toCanvas = [&](const float* r, float* out) {
                    out[0] = (r[0] * pw - ui::gCanvasLeft) / ui::gCanvasScale;
                    out[1] = (r[1] * ph - ui::gCanvasTop) / ui::gCanvasScale;
                    out[2] = r[2] * pw / ui::gCanvasScale;
                    out[3] = r[3] * ph / ui::gCanvasScale;
                };
                touchPicture.split = true;
                toCanvas(t, touchPicture.top);
                toCanvas(b, touchPicture.bottom);
                // FORK (phones): the handheld's body and a bezel round each screen, under them.
                {
                    float body[4], bezel[4];
                    if (platform::dsLook(body, bezel)) {
                        renderer.draw(ui::Rect{0, 0, ui::kCanvasWidth, ui::kCanvasHeight, 0,
                                               ui::Color{body[0], body[1], body[2], body[3]}});
                        const float mg = 0.014f * pw / ui::gCanvasScale;
                        for (const float* r : {touchPicture.top, touchPicture.bottom})
                            renderer.draw(ui::Rect{r[0] - mg, r[1] - mg, r[2] + 2.0f * mg, r[3] + 2.0f * mg,
                                                   mg * 1.5f, ui::Color{bezel[0], bezel[1], bezel[2], bezel[3]}});
                    }
                }
                const float vm = (v0 + v1) * 0.5f;
                const float* tr = touchPicture.top;
                const float* br = touchPicture.bottom;
                ui::drawImageTexture(renderer, core.texture(), tr[0], tr[1], tr[2], tr[3], u0, v0, u1, vm,
                                     true, 0);
                ui::drawImageTexture(renderer, core.texture(), br[0], br[1], br[2], br[3], u0, vm, u1, v1,
                                     true, 0);
                return;
            }
        }
        // A LIGHT-GUN GAME WITH A GUN IN IS DRAWN FLAT (#575,
        // docs/decisions/2026-11-28-gun-games-drawn-flat.md): the aim is laid
        // on the flat rectangle the picture is drawn in, so a look that bends
        // the picture is drawn with its curve at zero, its scanlines, mask
        // and glow kept (looks.h, Look::flat). The border's own condition,
        // for every look; any other game is drawn as chosen.
        static const std::vector<screenfx::Setting> kAsChosen;
        screenfx::Chain& look = screenfx::shared();
        look.use(screenfx::presetFor(session.platformSlug),
                 border ? screenfx::flatFor(session.platformSlug) : kAsChosen);
        GLuint looked = 0;
        if (look.active()) {
            const int rot = static_cast<int>(core.rotation());
            const int qw = static_cast<int>(std::lround(dw * physPerPoint));
            const int qh = static_cast<int>(std::lround(dh * physPerPoint));
            const bool turned = rot == 1 || rot == 3;
            looked = look.run(core.texture(), u0, v0, u1, v1, static_cast<int>(srcW),
                              static_cast<int>(srcH), turned ? qh : qw,
                              turned ? qw : qh);
        }
        if (looked)
            ui::drawImageTexture(renderer, looked, px, py, dw, dh, 0, 0, 1, 1, true,
                                 static_cast<int>(core.rotation()));
        else
            ui::drawImageTexture(renderer, core.texture(), px, py, dw, dh, u0, v0, u1,
                                 v1, true, static_cast<int>(core.rotation()));
        // Where the picture is, for a light gun's aim (readGameInput).
        gunPicture[0] = px / ui::kCanvasWidth;
        gunPicture[1] = py / ui::kCanvasHeight;
        gunPicture[2] = dw / ui::kCanvasWidth;
        gunPicture[3] = dh / ui::kCanvasHeight;
        // THE BORDER, AND NOTHING ELSE OF THE CONSOLE'S OVER THE GAME: no
        // screen sheet and no glow in the bars, so the border is the one
        // bright frame the gun's camera looks for (rule 9).
        if (border) {
            drawGunBorder(edge);
            linkupTellPlace(px, py, dw, dh);
            return;
        }
        // A VECTREX GAME'S SCREEN SHEET (#224), over exactly the picture, as
        // the printed sheet sat over the tube: stretched with it, and drawn
        // only for a Vectrex game with a sheet and Overlays on.
        vectrexsheets::draw(renderer, px, py, dw, dh);

        // The glow goes over the bars, not under the picture: it is
        // drawn after, and its shader discards inside the picture rect,
        // so no game pixel is ever covered. An integer-scaled handheld
        // on a 4K set is mostly dead space, which is exactly the case
        // this exists for.
        //
        // It reshapes itself for a vertical board for free, and that
        // is worth saying because it looks like it should need work.
        // The shader ramps from the picture's edge to the screen's in
        // each direction separately, so handing it a tall rect lights
        // two wide bars at the sides and nothing above or below, where
        // a picture that fills the height leaves no room to ramp
        // across. The rect is the whole interface.
        renderer.drawBiasGlow(px, py, dw, dh, glowPeak);
        // A LinkUp friend draws the same glow on their own TV, from where the picture sits (#692).
        linkupTellPlace(px, py, dw, dh);
    }
}

// A SHUTDOWN MID-GAME LEAVES THE WAY EXIT TO HOME DOES — docs/PROJECT.md,
// open question 10b. Until 2026-09-22 it did not: the loop ended, the code
// below unloaded the core, and nothing uploaded, so pressing the power
// button during a game threw away whatever the game had saved since it
// started. finishExit is the one way out of a game and it carries every
// save class there is — battery, directory, file — so going through it is
// what makes this true for every emulator, present and future, rather
// than for the ones somebody remembered. The uploads it queues are
// drained below, before the process ends.
//
// Not while the machine is still being built: nothing has been played, and
// finishExit's own caller waits for exactly that case rather than calling
// it. And never for a capture, which is not a person's evening.
void App::leaveGameAtExit() {
    if (playing && askedToStop && !shotMode && cab::Core::shared().running()) {
        std::fprintf(stderr, "[shutdown] leaving the game the way Exit to Home does\n");
        finishExit();
    }
}

// After the loop, while a game is still up: the core's statistics, then the
// unload. leaveGameAtExit has already ended a game whose core was running
// when the console was asked to stop.
void App::reportAndUnloadCore() {
    pressWriter.finish(menuNotice);
    if (playing) {
        cab::Core& core = cab::Core::shared();
        const double realtime = core.audioFramesTotal() / core.avInfo().sampleRate;
        std::fprintf(stderr,
                     "[core] %llu frames, %llu audio frames = %.2fs of emulated time\n",
                     static_cast<unsigned long long>(core.framesRun()),
                     static_cast<unsigned long long>(core.audioFramesTotal()), realtime);
        // What the bridge between Vulkan and GL cost, when there was one. The
        // whole question "does handing a Vulkan picture to a GLES UI hurt"
        // gets an answer here rather than an opinion. See vkhost.h.
        {
            uint64_t vframes = 0;
            double vseconds = 0.0;
            cab::vk::presentCost(vframes, vseconds);
            if (vframes > 0)
                std::fprintf(stderr,
                             "[vulkan] %llu pictures crossed into GL in %.3fs "
                             "= %.3f ms each\n",
                             static_cast<unsigned long long>(vframes), vseconds,
                             1000.0 * vseconds / static_cast<double>(vframes));
            if (vframes > 0) {
                double rec = 0.0, wait = 0.0;
                cab::vk::presentCostSplit(rec, wait);
                std::fprintf(stderr,
                             "[vulkan]   of which %.3f ms recording the copy and "
                             "%.3f ms waiting for the GPU\n",
                             1000.0 * rec / static_cast<double>(vframes),
                             1000.0 * wait / static_cast<double>(vframes));
            }
        }
        // NOT UNLOADED WHILE THE MACHINE IS STILL BEING BUILT (#473), the
        // rule exitToHome keeps (core.h, running): asked to stop in the
        // first seconds of a PSP game, the unload killed PPSSPP's boot
        // thread. The core is stepped until it runs, at most five seconds,
        // and unloaded then whatever it says.
        if (!core.running()) {
            const Uint64 since = SDL_GetTicksNS();
            while (!core.running() && (SDL_GetTicksNS() - since) / 1e9 < 5.0)
                core.runFor(1.0 / std::max(core.avInfo().fps, 1.0));
            std::fprintf(stderr, "[shutdown] the core was still starting; %s after %.1fs\n",
                         core.running() ? "running" : "unloading anyway",
                         (SDL_GetTicksNS() - since) / 1e9);
        }
        core.unload();
    }
}
