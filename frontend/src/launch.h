// A launch: the job a Play or a Download press starts, and the call that
// starts it. beginLaunch (launch.cpp) does the frame thread's half and starts
// a worker that fetches the game (launch_routes.cpp); the App owns the one
// LaunchJob (app.h) and reads it every frame. Moved out of main.cpp in the
// restructure (#398).

#pragma once

#include <atomic>
#include <cstdint>
#include <string>
#include <thread>
#include <vector>

#include "disc.h"
#include "kinectpeople.h"
#include "lightgun.h"
#include "lightgun_games.h"
#include "romm.h"
#include "saves.h"
#include "standalone.h"
#include "storage.h"

// A launch in progress, off the frame thread.
//
// Downloading on the thread that draws is what the old planLaunch did, and it
// was fine only because Tetris is 19 KB. Press Enter on the reference library's
// 1.78 GB arcade set and the console freezes solid — no animation, nothing to
// look at, no way to cancel — for as long as a few gigabytes takes. That is
// worse than the memory cost, because it is the part a person experiences.
//
// So a worker does it, the frame loop reads a snapshot every frame, and the
// bytes go straight to disk. The client was deliberately built synchronous so
// that callers could do exactly this, the same way ImageCache already does.
struct LaunchJob {
    // Converting: RomM making a file this console can play of the game's own,
    // before a byte of it comes down (convert.h). SettingUpWindows: a Windows
    // arcade game's Windows setup being built, once, after its download
    // (standalone.h, windowsSetup).
    enum class Stage {
        Idle,
        Firmware,
        Converting,
        Downloading,
        Unpacking,
        Installing,
        SettingUpWindows,
        Ready,
        Failed
    };

    std::atomic<Stage> stage{Stage::Idle};
    // How long this job has been doing something a person would wait for, in
    // seconds. Advanced by the frame loop rather than by the worker: it is a
    // fact about what has been on the screen, not about the work.
    float busyFor = 0.0f;
    std::atomic<int64_t> got{0};
    std::atomic<int64_t> total{0};
    std::atomic<bool> cancel{false};
    // The game's file comes converted (convert.h), from the moment RomM is
    // asked for it to the end of the job: its row on the page glows, and
    // moves between its words without a cut (detailscreen.h).
    std::atomic<bool> converts{false};

    // The same fetch serves both things a person can ask for, because they are
    // the same fetch. Pressing Play on a game that is not here downloads it and
    // starts it; choosing Download puts it here and keeps it. The only
    // differences are what happens at the end, so they are two flags rather
    // than two code paths that would drift.
    bool playWhenReady = true;
    bool keepWhenReady = false;
    // WHAT A FAILED LAUNCH SAYS, in words (#146, #90). The worker notes
    // whether a system that cannot start without its BIOS got none from the
    // server; if the game then fails, that is what the page says, "No Saturn
    // BIOS on the server", rather than the core's own wording. It is never
    // a reason to refuse: the core is still asked, and may manage.
    std::atomic<bool> biosMissing{false};
    std::string systemName;
    // WHERE THE PERSON WAS WHEN THEY PRESSED PLAY, as an integer the launch
    // machinery does not have to understand. See `startedOn` at the press site
    // and the ready branch in pumpLaunch: a download that finishes while
    // somebody has moved on somewhere else must not drag them out of it.
    int startedOn = -1;
    // Whether the ready branch has started bringing the curtain down for this
    // job, so that a launch abandoned part way can put it back up without
    // touching a curtain somebody else lowered.
    bool loweredCurtain = false;

    // Written by the worker before it sets Ready or Failed, read by the frame
    // thread only after it observes one of those. The atomic stage is the
    // handover.
    std::string romPath;
    // A GAME ON SEVERAL DISCS (#162): its discs in order, and `romPath` is
    // the console's list in the game's folder. Empty for one disc.
    std::vector<disc::Disc> discs;
    std::string coreName;
    // Carried through so the session can be built when the game loads: which
    // game it is, which platform it belongs to, and where its files are.
    int romId = 0;
    // WHERE THE GAME LIVES ON DISK, which is `<location>/roms/<platform>/…`
    // when somebody keeps it and `<location>/cache/<platform>/…` when nobody
    // does. One entry, named `<romId> - <title>` — a file when the game is a
    // single payload and a directory when its archive unpacked into several.
    // The worker may rename it (a folder collapsed to one file, a file moved
    // into a folder), so it is read only after the stage is Ready or Failed.
    std::string entryPath;
    // THE DRIVE THE JOB WRITES TO, the location `entryPath` is under. Set by
    // beginLaunch before the worker starts and never written by the worker,
    // so the frame thread may read it while the job is busy: Eject asks it
    // whether the download must stop first (#404).
    std::string location;
    // ONE SPELLING OF A PLATFORM, EVERYWHERE. RomM's `fs_slug` — "Sony
    // Playstation", not "psx". See storage.h for why the short one lost.
    std::string platformFsSlug;
    // AND THE SHORT ONE AS WELL, for the one question that has to be asked of
    // the platform rather than the core: which file, if any, the core writes
    // its save into. `fs_slug` is what a server's owner can rename; `slug` is
    // RomM's own and is what catalog is keyed on. Both are carried because
    // each answers a different question, and the arcade rows need both.
    std::string platformSlug;
    // RomM's `title_id`, or the code this console read off the file when RomM
    // had none: Wii asks it which controller each player's port holds (wii.h).
    std::string titleId;
    // A WII GAME'S SAVE FOLDER (wii::saveKind), read off its file by the
    // worker before its saves are fetched; empty for every other game.
    std::string wiiKind;
    // RomM's platform id: a Wii launch looks for the Mii Channel among its
    // games (copyMiisInto).
    int platformId = 0;
    // RomM's `ra_hash`, for RetroAchievements (achievements.h).
    std::string raHash;
    // RomM's `md5_hash`, for the Vectrex sheets (vectrexsheets.h).
    std::string md5;
    // RomM's regions, for a CD-i game's PAL or NTSC (catalog::regionOptions).
    std::vector<std::string> regions;
    // The server's own file name for this game, with its extension removed —
    // `Ikaruga (Japan)`, `lethalen`. This console's copy of a save and the
    // save a snapshot carries are named after it (GameSession::fsStem).
    std::string fsStem;
    std::string corePath;
    // AN ARCADE GAME (catalog::Coverage::arcade): its emulator was named at
    // the press by its zip's name, and the worker asks again of its files
    // (arcadematch.h). `arcadePicked` once it has, and from the press for a
    // game its folder names the emulator of (arcadematch::playsByFolder,
    // Triforce's), whose files are never asked; `coreChanged` when the
    // files named another emulator, `coreName` and `corePath` then being
    // that one's, which the frame thread loads behind the curtain
    // (pumpLaunch). Written by the worker before Ready, as `romPath` is.
    bool arcade = false;
    bool arcadePicked = false;
    bool coreChanged = false;
    // THE START IS WAITING FOR THE KINECT, in a game that needs one: set by the
    // worker once the game is on the disk (launch_routes.cpp, finish),
    // read each frame by App::followKinect.
    std::atomic<bool> wantsKinect{false};
    // A LIGHT-GUN GAME by the arcade lists (arcadematch::Answer::gun), set
    // with the pick, or a home game by the console's list (`homeGun`), set
    // as the worker finishes: the guns go to its emulator (#575, lightgun.h).
    bool lightGunGame = false;
    // WHAT THE HOME LIST SAYS OF THE GAME, by what its file holds
    // (lightgun_games.h): its gun, and the list's other words for it. Empty
    // for an arcade game and every home game not on the list.
    lightgun::HomeGame homeGun;
    // THE ADAPTER THE LIST OF FOUR-PLAYER GAMES NAMES for it, by what its
    // file holds (multitap.h, listed), set as the worker finishes: a Genesis
    // game's "4wayplay", "teamplayer1" or "teamplayer2"; empty for every
    // game not on it.
    std::string fourPlayerAdapter;
    // STARTED BY A LIGHT GUN: the press on Play that started the game came
    // from a gun (App::lastPressFromGun; a gun's presses in the menus carry
    // its own pad id, lightgun::isGun). Whoever starts a home light-gun game
    // decides (#575): a gun's start has its guns in from the start, any other
    // has them wait for their trigger (lightgun::gunsWaitForTrigger), and on
    // the 3DO the start orders the ports (lightgun::portsFor). False for
    // every other start, a controller's, a Wii Remote's, LinkUp's, a Resume
    // or a state: cleared by beginLaunch, set by the Play press (actions.cpp).
    bool startedByGun = false;
    // THE CONTROLLER WHOSE PRESS STARTED THE GAME (App::lastPressPad), 0
    // for none: it is player 1 for the game, or a guitar's start puts the
    // guitars first (players::startedBy), or a Wii Remote's puts it before the
    // pads (Core::setRealRemotes). Cleared by beginLaunch, set after it by
    // Play (actions.cpp), a state (states.cpp), Home's Resume (home.cpp), a
    // LinkUp host's pick (linkupsession.cpp) and Start over
    // on disc N, which keeps the player 1 the game had (discs.cpp).
    uint32_t startedByPad = 0;
    std::string title;
    std::string message;
    // THE GAME'S SAVE AS RomM HOLDS IT, fetched by the worker once the game
    // is on the disk (#481, LAUNCH-17; saves.h, SaveFetch): which save the
    // start continues from and its bytes; and for a Wii game the Mii
    // Channel's. The stages behind the curtain restore from these and ask the
    // server nothing. Released once the game is up.
    SaveFetch saves;
    SaveFetch miiSaves;
    // And in a Kinect game, everybody's avatar and the others' saves
    // (kinectpeople.h).
    kinectpeople::Fetched kinectPeople;

    std::thread worker;

    ~LaunchJob() { stop(); }
    void stop() {
        cancel = true;
        if (worker.joinable()) worker.join();
    }
    bool busy() const {
        const Stage st = stage.load();
        return st == Stage::Firmware || st == Stage::Converting || st == Stage::Downloading ||
               st == Stage::Unpacking || st == Stage::Installing ||
               st == Stage::SettingUpWindows;
    }
    // Finished, and not yet taken by the frame loop (takeFinishedJob): a
    // Ready game waits there while the curtain comes down. No new launch
    // replaces it (#472).
    bool waiting() const {
        const Stage st = stage.load();
        return st == Stage::Ready || st == Stage::Failed;
    }
};

// Starts one; the comment above it in launch.cpp says what it decides. The
// default arguments are here, on the declaration only.
bool beginLaunch(LaunchJob& job, romm::Client& client, const romm::Game& game,
                 const std::string& coreDir, std::string* err,
                 bool playWhenReady = true, bool keepWhenReady = false);

// A game's save as RomM holds it, fetched for a start on the launch worker
// (saves.h, fetchSaves), on the files its channels are remembered to be on.
void fetchSavesOf(int romId, romm::Client& client, const storage::User& user, const char* tag,
                  const OwnForm* own, const std::atomic<bool>* cancel, SaveFetch* out);

// WHAT A DOWNLOADED GAME TAKES AT ITS PEAK (#769), for where beginLaunch puts
// it and whether it may be kept: the room its route asks before the first
// byte. A Lindbergh or Windows arcade game, the zip and what it unpacks to
// (lindberghprograms::unpackedKept); a game of one zip or 7z its core does not
// open itself (`validExts`, `blockExtract`), the zip and what it unpacks to, by
// RomM's list of its members as the game's page read it (romm_types.h,
// Facts::unpacked), else the zip's own size again (cache::roomToUnpack); any
// other game, its size, or a converted one's (convert::sizeHere), which is not
// known before RomM has converted it: the worker asks again once it is.
int64_t keptBytes(const romm::Game& game, const cab::standalone::Emulator* emu,
                  const std::string& validExts, bool blockExtract);

namespace cab {
class Core;
}

// THE LIGHT GUNS SET UP ON A CORE BEFORE IT LOADS THE GAME (#575), the one
// setup a library launch (App::restoreBeforeLoad) and the developer launch
// (App::startDeveloperLaunch, --core) share, so a headless gun run proves the
// path a player takes. The caller says what the game is: `game`, the gun its
// list names; `gunGame`, whether it is a light-gun game at all; `homeGame`
// and `startedByGun`, as Core::setGuns reads them. Here: how the core takes a
// gun (lightgun::takes), the guns put in its ports (Core::setGuns), and for a
// gun game the options that turn its gun on (lightgun::coreOptions) and MAME
// 0.289's own crosshair off (mamehome::crosshairsOff), in `saveDir`, for the
// set `romPath` names. The answer: gun 1's device, 0 when the core is handed
// no gun, and whether the core puts its own gun in.
struct GunStart {
    unsigned device = 0;
    bool byCore = false;
};
GunStart setUpGuns(cab::Core& core, const std::string& coreName, const std::string& platformSlug,
                   const lightgun::GunGame& game, bool gunGame, bool startedByGun, bool homeGame,
                   const std::string& saveDir, const std::string& romPath);

// --ps2-upscale and --ps2-aniso, from the command line (cli.cpp). The two values
// live in launch.cpp, the only place that reads them; see the comment there.
void setPs2Upscale(float upscale);
void setPs2Anisotropy(int anisotropy);
// --ps2-copy, defined beside the PS2 window (ps2window.cpp), which reads it,
// and set by the command line (cli.cpp).
extern bool gPs2Copy;

// beginLaunch's worker, in launch_routes.cpp, run on job.worker and called by
// nothing else. Its parameters are the thread's captures: job and client by
// reference, the other thirteen copies (`user`, the person pressing Play, is
// copied because the worker must not read the current one).
void launchWorker(LaunchJob& job, romm::Client& client, int id, int platformId,
                  std::string slug, std::string fsSlug, std::string fsName,
                  const cab::standalone::Emulator* emu, std::string entryPath,
                  std::string location, std::string validExts, bool blockExtract,
                  int64_t expectedSize, bool multiFile, storage::User user);
