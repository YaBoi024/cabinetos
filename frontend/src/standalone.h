// Emulators that are whole applications, played as games.
//
// WHAT THIS IS FOR. Switch (Eden), PS3 (RPCS3), Xbox (xemu), Xbox 360 (Xenia
// Edge), Wii U (Cemu), PlayStation Vita (Vita3K), PlayStation 4 (shadPS4), Sega Model 2 (sm2-emu), Sega
// Model 3 (Supermodel), Sega Chihiro (xemu-chihiro), Sega Lindbergh (Linux
// Loader), the Windows arcade boards (windowsarcadeloader) and pinball
// tables (Visual Pinball X) are not
// libretro cores and cannot be loaded into this process the
// way the other systems are (PS2 included). Eden and xemu come from Flathub,
// pinned in flatpaks.list; RPCS3 is the RPCS3 team's own build, in the image
// (build_files/install-rpcs3.sh), because its Flatpak shows a warning box on
// every start; Xenia Edge, Vita3K and Linux Loader are their developers' own
// builds, in the image too (build_files/install-xenia.sh, install-vita3k.sh,
// install-linuxloader.sh), because none is on Flathub; Visual Pinball X is
// its team's own Linux build that draws through Vulkan, in the image
// (build_files/install-vpinball.sh); Cemu, shadPS4, sm2-emu,
// Supermodel and xemu-chihiro are built here at a pin (cores/build-cemu.sh,
// cores/build-shadps4.sh,
// cores/build-sm2emu.sh, cores/build-supermodel.sh,
// cores/build-xemu-chihiro.sh), and so is windowsarcadeloader, with the Wine
// it runs games under beside it (cores/build-windowsarcadeloader.sh,
// build_files/install-windowsarcadeloader.sh). sm2-emu, Supermodel,
// xemu-chihiro, Linux Loader and windowsarcadeloader play the Model 2, Model
// 3, Chihiro, Lindbergh and Windows arcade games the arcade match gives them
// (arcadematch.h), from any arcade folder.
// Each one opens its own window and draws its own picture.
// So the console starts the emulator as a separate program, hands it the
// television, and takes the screen back when it ends. docs/PROJECT.md, open
// questions 21, 24 and 32; issue #169.
//
// ONE MECHANISM, ONE ROW PER EMULATOR. Everything here is the same for all of
// them; what differs (where it comes from, the program's name, where its keys
// and settings go) is one row in the table in standalone.cpp and one `prepare`
// case. PS3 is a row, not a second copy of this file; what it needs that
// Switch did not (games that are installed, a close through the window) is a
// field on the row, so the next emulator that needs it gets it the same way.
//
// WHERE THE CODE IS. standalone.cpp is the mechanism and the table; each
// emulator's own setup is in its file (standalone_eden.cpp,
// standalone_rpcs3.cpp, standalone_xemu.cpp, standalone_xenia.cpp,
// standalone_cemu.cpp, standalone_vita3k.cpp, standalone_shadps4.cpp, standalone_sm2emu.cpp,
// standalone_supermodel.cpp, standalone_chihiro.cpp,
// standalone_lindbergh.cpp, standalone_windows.cpp and standalone_vpx.cpp),
// and what they share
// is standalone_internal.h.
// Since the restructure (#398).
//
// WHERE ITS STATE LIVES. Each emulator gets `emulators/<core>/` under the
// storage root and runs with that as its working directory. Eden treats a
// `user` folder in its working directory as its whole home (keys, system
// memory, saves, settings, shader cache), so nothing lands in the Flatpak's
// hidden default under ~/.var/app, and no source patch is needed. Batocera
// patched Citron's source to move its keys; this does not have to.
//
// MEASURED ON THE A9, 2026-09-28, before any of this was written: Eden 0.2.1
// from Flathub played Retro City Rampage DX with RomM's v19 keys and no
// firmware; gamescope gave it the screen on its own; SIGTERM to Eden closed
// it cleanly in 0.8 s with `confirmStop=2`.

#pragma once

#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

#include "quality.h"
#include "vgun.h"

namespace cab::standalone {

// HOW AN EMULATOR OF ITS OWN IS HANDED THE LIGHT GUNS in a light-gun game
// (#575), when it is: one virtual gun per player that it finds and reads
// itself, laying the aim onto its picture (vgun.h); or each gun's aim on its
// player's virtual controller's right stick, laid onto the program's picture
// by the console, with its buttons pressed on that controller (a program that
// reads no gun of its own, only a stick).
enum class Guns : uint8_t { None, Virtual, Stick };

struct Emulator {
    // The name the catalog uses for it, the way a libretro row names its core.
    const char* core;
    // WHERE IT COMES FROM: the Flatpak, or the program's path in the image.
    // Exactly one is set.
    const char* flatpak;
    const char* binary;
    // The program itself, by process name, which is the process that takes
    // signals: inside the sandbox for a Flatpak, where it is found by this
    // name (a program in the image is bwrap's one child, Run::findProgram).
    const char* program;
    // Its own log, and the two phrases it writes there when a game will not
    // load. That case is an error box on the television that nobody can
    // close, so the console reads the log and closes it instead. The log is
    // under its home, or under the game's own folder when `cacheInGame`;
    // nullptr when it keeps none and what it prints is the log (xemu).
    const char* log;
    const char* loadFailed[2];
    // And the ones among those failures that mean the keys on the console are
    // too old for this game: a newer prod.keys in RomM is the whole fix, so
    // the console says that rather than "Couldn't start".
    const char* keysTooOld[4];
    // A load that failed because the game's licence is not on the console
    // (a PS3 PKG without its `.rap`), so the console says that instead.
    const char* noLicence;
    // WHAT IT WRITES WHEN IT HAS STOPPED FOR GOOD MID-GAME and left its window
    // up with the picture held (RPCS3's "Emulation has been frozen!"). Watched
    // for the whole game, not only the first minute, and closed as a crash.
    const char* froze;
    // HOW TO TELL THE GAME HAS STOPPED while the emulator stays open on its
    // own window, which the console then closes as if the game had been
    // exited. Its window title starts with `titlePrefix`, and has at least
    // `titleParts` " | "-separated parts only while a game is running.
    //
    // NOT THE LOG. The first version read Eden's log for its "Force stopping
    // EmuThread" line, and it never arrived in time: Eden writes its log in
    // batches and flushes at once only for errors, so the line landed when
    // Eden exited. Shredder's Revenge sat on Eden's game list for minutes
    // with the log still ending at 12 s (2026-09-28).
    const char* titlePrefix;
    int titleParts;
    // ITS OWN ERROR BOX, by window title, for a game it could not open: the
    // ones that say so only in the box and not in the log. Cemu's "Unable to
    // launch game because the base files were not found" is a box titled
    // "Error" over its empty window (gui/wxgui/MainWindow.cpp, FileLoad).
    // Watched in the first minute, as the log is, and closed the same way.
    const char* errorBox;
    // The game files it opens as they are, libretro's `valid_extensions`
    // format. The console never unpacks them.
    const char* extensions;
    // What it cannot start a game without, in the words the console refuses
    // with: "No Switch keys on the server", "No PS3 firmware on the server".
    const char* needs;
    // GAMES THAT HAVE TO BE INSTALLED BEFORE THEY RUN (a PS3 PKG, a Vita
    // game's zip). The game is always a folder, fetched file by file into it,
    // and installGame runs before it is started. The folder is also where the emulator keeps what
    // it builds for that game (`cacheInGame`), so removing the game removes
    // both, and the cache never has to be told about either.
    bool installs;
    bool cacheInGame;
    // ASKED TO CLOSE THROUGH ITS WINDOW, as a person closing it would, rather
    // than by SIGTERM: RPCS3 has no handler for SIGTERM and simply dies, where
    // a close asks the game to stop first. Set for RPCS3, Xenia and Cemu; not
    // for Vita3K, whose SDL takes SIGTERM as its quit.
    bool closesByWindow;
    // BACK AND START TOGETHER OPEN THE EMULATOR'S OWN MENU (xemu: for pads
    // with no Guide button), which nothing can turn off. So the console holds
    // back whichever of the two is pressed second. MMagTech, 2026-09-29.
    bool blocksBackStart;
    // THE XBOX'S DASHBOARD MEANS THE GAME HAS ENDED. A game that quits goes
    // to the dashboard on the drive, inside the same xemu, and the console
    // must never show it (MMagTech, 2026-09-29). So the program the Xbox is
    // running is read once a second over qemu's control socket (QMP): the
    // title ID in its header, where xemu itself reads it (xemu-xbe.c). The
    // dashboard after a game closes xemu as a quit; the dashboard before any
    // game means the disc did not boot.
    bool watchesDashboard;
    // IT WRITES THE SAVES STRAIGHT INTO THE PERSON'S FOLDER FOR THE GAME
    // (Xenia's content root, Cemu's mlc, Eden's user/save, RPCS3's hdd0
    // savedata; the last two since #213), so a note there says a game is
    // running until its saves are zipped. One still there at the next start
    // of the console, or of that game, means the last game never got its
    // saves sent, and the whole folder goes then (beforeStart).
    bool notesPlaying;
    // ITS GAMES ARE TOUCHED THROUGH THE CONSOLE'S POINTER: two dots on the
    // sticks, shown and hidden by a long press of L3, touching through the
    // virtual touch screen (vtouch.h; App::pointerButton). The Vita, played
    // as a PS TV (docs/PROJECT.md question 49, decision 4).
    bool touchPointer;
    // IT READS EACH PLAYER'S TILT FROM A MOTION DEVICE beside their virtual
    // controller (vpad.h), which the console makes for every player whose
    // pad has the sensors: RPCS3's Buddy Device, for every PS3 game (#683).
    bool motion;
    // IT READS EACH PLAYER'S TILT FROM THE PAD'S OWN SENSORS, as SDL pairs
    // them, so its virtual controller is the stand-in DualSense of
    // vdualsense.h and not the plain one: Eden, Cemu and Vita3K (#669). The
    // two switches are never both set.
    bool dualsense;
    // THE MACHINE HAS ONE GYRO, AND PLAYER 1 HOLDS IT: the Wii U's GamePad
    // (Cemu), the Vita itself (Vita3K), as a Game Boy Advance's or a 3DS's
    // tilt is player 1's controller's. With `dualsense`, only player 1's stand-in
    // carries tilt and every other player's shows no sensors, so a second
    // controller never moves the game: Vita3K reads every controller's
    // motion into the one Vita. Never set without `dualsense`.
    bool onlyPlayerOneTilts;
    // IT IS TOLD A GUITAR'S SEAT HOLDS A GUITAR (guitar.h): that seat's virtual
    // controller carries a guitar's shape and its controls say so. RPCS3.
    bool guitars;
    // IT TAKES ONE INPUT FOR EACH OF A GAME'S CONTROLS, and the arcade layout
    // steers on the left stick and the d-pad both, so each player's d-pad
    // moves their virtual controller's left stick too (vpad.h): xemu-chihiro,
    // whose bindings name one input apiece (#619).
    bool dpadOnStick;
    // IT STARTS THE GAME AS A CHILD OF ITS OWN, which then plays apart from
    // it: Linux Loader starts the game's program through the shell (#620). So
    // the pause menu's pause, and a kill, reach the whole process group the
    // sandbox, the emulator and the game share, not the emulator alone.
    bool gameIsChild;
    // IT IS ASKED TO CLOSE BY ITS OWN QUIT ON PLAYER 1'S GUIDE, which the
    // console presses on that virtual controller and a player's Guide never
    // reaches (it opens the pause menu): Linux Loader, whose ExitGame writes
    // the board's memory and exits cleanly where SIGTERM, which it has no
    // handler for, does neither (#620). Not with `closesByWindow`.
    bool quitsOnGuide;
    // ITS GAME IS MANY PROCESSES THAT BELONG TO NO ONE GROUP: under Wine a
    // game runs in a process group of its own beside Wine's server and
    // services, which leave their parent (windowsarcadeloader, #762). So its
    // sandbox is a process space of its own, with its own /proc: the pause
    // menu's pause reaches every process in it, a kill ends them all, and the
    // emulator is found in it by its name, being no longer the sandbox's one
    // child.
    bool ownPidSpace;
    // IT EXITS 0 HOWEVER THE GAME ENDED, AND ITS GAMES HAVE NO QUIT OF THEIR
    // OWN (an arcade board runs until it is switched off), so an end nobody
    // asked for is never the player's: in the first minute the game could not
    // be started (a `.windowsloader` file that names the wrong program opens
    // and closes, a game missing a library), after it the game crashed
    // (windowsarcadeloader, #762; Linux Loader, #840).
    bool neverQuits;
    // HOW ITS LIGHT-GUN GAMES ARE HANDED THE GUNS (Guns, above): sm2-emu,
    // xemu-chihiro and windowsarcadeloader read the virtual guns; Supermodel
    // and Linux Loader take each gun on a stick. None for
    // every other, whose games no list marks a light-gun game, or which no
    // gun reaches yet. Its light-gun games play only while a gun is plugged
    // in (arcadematch.h).
    Guns guns;
    // IT DRAWS THE GUN'S BORDER ITSELF, the game's picture fitted inside it
    // and each gun's aim laid onto that (#575 rule 9): windowsarcadeloader,
    // which its gun games are made and tested with. For every other the
    // console draws it on its own window over the game (App::followGunsInGame
    // raises it, App::drawOverGame draws it).
    bool ownGunBorder;
};

// Whether a light-gun game of the catalog core `core` is handed the guns by
// one of these (Emulator::guns).
bool takesGuns(const std::string& core);

// The codes its virtual guns send their buttons on (vgun.h): RPCS3's Move's
// for RPCS3, Batocera's layout for every other.
vgun::Layout gunLayout(const Emulator& e);

// HOW A GAME'S GUNS REACH ITS EMULATOR: the emulator's own way
// (Emulator::guns), but for Linux Loader on a board other than Sega's
// Lindbergh, a game of RomM's TeknoParrot platform (#840), whose Raw Thrills
// and Unity code reads guns from evdev and no pad: there as the virtual guns
// (lindberghBoard).
Guns gunsFor(const Emulator& e, const std::string& platformSlug);

// WHERE A PROGRAM THAT TAKES EACH GUN ON A STICK (Guns::Stick) DRAWS THE
// GAME, as a share of the screen, worked out as the program works it out from
// the settings prepare wrote; and whether it reloads a gun aimed off that
// picture, which the console then does by holding the gun's second button,
// as the program does for its own mouse (App::gunsOnPads).
struct GunPicture {
    float x = 0.0f, y = 0.0f, w = 1.0f, h = 1.0f;
    bool reloadsOff = false;
};
GunPicture gunPicture(const Emulator& e, const std::string& entryPath, quality::Level level);
// A share `u` of the picture's width (or height) as a stick's value: 0 full
// left (up), 1 full right (down), past either end held there.
int16_t stickOf(float u);
// Off the picture, as Linux Loader takes its mouse: within 1% of an edge or
// past it (sdlInput.c, SDL_EVENT_MOUSE_MOTION).
bool offPicture(float u, float v);

// HOW MANY VIRTUAL CONTROLLERS (vpad.h) A GAME IS GIVEN, `seated` the players
// seated now (players::count): one each, and at least one, or the game would
// start with nothing to move it; with no pad on, that one is player 1's, which
// gun 1 presses in a light-gun game (gunPadPresses). In a light-gun game
// (`guns`) of a program that takes each gun on a stick, one for each gun's
// player too (App::startStandalone).
int controllersFor(const Emulator& e, bool guns, int seated);
// WHICH OF GUN 1'S BUTTONS PRESS PLAYER 1'S VIRTUAL CONTROLLER in a light-gun
// game of a program handed the virtual guns (App::gunsOnPads), as the
// RetroPad's buttons, one bit per id: Start, the coin as Select and the D-pad
// (lightgun::padPresses, #575 rule 4). And in RPCS3 with no pad on (`padOn`:
// a pad is seated as a player), the front right as Cross too, so a player
// with only guns can answer the PS3's own boxes, which read a pad and never a
// Move (docs/decisions/2026-11-29-ps3-gun-answers-the-ps3s-boxes.md).
uint32_t gunPadPresses(const Emulator& e, uint16_t buttons, bool padOn);

// --program-gun-test: what each program's settings say of the guns, and the
// sticks' arithmetic, with no gun and no program (standalone_guns_test.cpp).
int gunTest();
// --program-settings-test: each settings file written for a program holds
// each table once and each key once in it, in every case it is written in
// (standalone_settings_test.cpp).
int settingsTest();
// --pinball-memory-test: a table's own machine memory starts each new player
// and no player's memory ever reaches another (standalone_vpx_test.cpp).
int tableMemoryTest();
// --ps4-test: the update, add-ons, person and saves shadPS4 is handed
// (standalone_shadps4_test.cpp).
int ps4Test();

// The emulator for a catalog core name, or nullptr for an ordinary core.
const Emulator* find(const std::string& core);
// Every one, for what is done for all that share a field (notesPlaying).
std::vector<const Emulator*> all();

// Whether a firmware file is Microsoft's Xbox 360 system update, which only
// the Kinect build is given (standalone_kinect.cpp): 116 MB, so it is not
// fetched for a game known to need no Kinect (launch_routes.cpp).
bool isSystemUpdate(const std::string& fileName, int64_t sizeBytes);

// THE CONTENT FOLDER A KINECT GAME READS AND WRITES (standalone_kinect.cpp),
// put together from links before each start, and nothing left in it from the
// one before: `profiles`, each person's own profile folder by its id; `shared`,
// the shared profile's; and the saved faces, in the emulator's home.
struct KinectProfile {
    std::string xuid;
    std::string folder;
};
bool kinectContent(const Emulator& e, const std::vector<KinectProfile>& profiles,
                   const std::string& shared, std::string* err);
// The file of keys Dance Central 2 and 3 cannot read their own data without,
// beside the game in its folder on RomM: its path, or empty when `romPath`
// has none beside it. And whether a game, by its title ID, is one of the two.
std::string titleKeysBeside(const std::string& romPath);
bool wantsTitleKeys(const std::string& kinectTitle);

// Whether this console has it. First boot installs a Flatpak from Flathub
// (cabinetos-flatpak-setup), so on a new machine, or one with no internet,
// the answer can be no for a while or for good. One in the image is there.
bool installed(const Emulator& e);

// Its whole home: `<storage root>/emulators/<core>`.
std::string home(const Emulator& e);

// --- Games that are installed (`installs`) ---------------------------------
//
// Whether `fileName` (as it is named on the disk), of `sizeBytes`, was already
// installed into the game at `entryPath` and deleted, so it is not fetched
// again. No for a PS3 package that may be an unlock key installed before the
// console kept them (#748): it is fetched once more.
bool installedFile(const Emulator& e, const std::string& entryPath, const std::string& fileName,
                   int64_t sizeBytes);
// What to start in a game's folder, or empty when there is nothing: a disc
// image, the installed PS3 game's EBOOT.BIN, or an installed Vita game's
// folder.
std::string bootPath(const std::string& entryPath);
// THE ROOM THE INSTALL WRITES BESIDE THE FILES IN `entryPath`, read off the
// files themselves once they are down (#768), for the room check before it:
// an Xbox full disc dump's game partition, which installXbox copies out
// before the dump goes. 0 for every other emulator, whose install the route
// counts from RomM's sizes before the download (launch_routes.cpp).
int64_t installRoom(const Emulator& e, const std::string& entryPath);
// AN INSTALLED UPDATE OR DLC THE SERVER NO LONGER LISTS, before the
// download (#181): for a PS3 game, whose install cannot take one back out,
// the game's install is removed so this Play installs it again from what
// RomM lists now (standalone_rpcs3.cpp). `listed` is the update and DLC
// files RomM lists, as updates::noteLines gives them. True when it was
// removed; false, with nothing done, for every other emulator.
bool reinstallIfGone(const Emulator& e, const std::string& entryPath,
                     const std::vector<std::string>& listed);
// Runs on the download worker, after the files are in `entryPath`: whatever
// the console must install once (PS3 firmware, from `bios/`), then every
// package in the folder, each deleted once it is in. `*romPath` is what to
// start. False with `*message`, the sentence for the game's screen.
bool installGame(const Emulator& e, const std::string& entryPath,
                 const std::atomic<bool>& cancel, std::string* romPath,
                 std::string* message);

// Everything the emulator needs before a game starts: the folders, its keys
// out of `bios/` under the names it opens, and the settings the console
// decides for it (fullscreen, no prompts, docked). `entryPath` is the game's
// own file or folder on the disk, and `romPath` the file it will be started
// on (sm2-emu's and Supermodel's settings name the game's buttons, which its
// set says).
//
// `*missingKeys` for xenia-kinect: Microsoft's system update is not in `bios/`
// (standalone_kinect.cpp).
//
// `*missingKeys` for xemu-chihiro: chihiro.zip or seganetw.zip, the board's
// files, is not in `bios/` (standalone_chihiro.cpp).
//
// `saveDir` is this person's folder for this game (storage::savesDir), and
// the emulator writes the game's save inside it, so two people and two games
// never share one. `player` is the name a game shows for the person playing,
// and `title` the game's name as the console shows it (RPCS3 picks a guitar's
// kind by it, guitar.h).
//
// False with `*missingKeys` when what it cannot run without (`needs`) is not
// on the console; false with an `*err` for anything else.
//
// `players` is how many virtual controllers (vpad.h) there are, and each
// player's controls are written for theirs, in the console's order.
//
// `level` is the picture quality this game runs at (quality.h), written into
// the emulator's settings with everything else.
//
// `guns`: a light-gun game the emulator is handed the guns in (takesGuns);
// its settings then take them, and in every other game no gun of theirs.
//
// `romId`: the game's RomM id, for a choice kept per game on this console
// (a pinball table's Score row, vpxScoreOn).
//
// `platformSlug`: the game's platform in RomM, which says which board Linux
// Loader plays (lindberghBoard).
bool prepare(const Emulator& e, const std::string& entryPath, const std::string& romPath,
             const std::string& saveDir, const std::string& player, const std::string& title,
             int romId, int players, quality::Level level, bool guns,
             const std::string& platformSlug, bool* missingKeys, std::string* err);

// Where, inside `saveDir`, the game's own save folders are: the root of what
// travels to RomM as a zip, whose top-level folders are one per game. For
// Eden, `user/save/0000000000000000`: the profile's folder (saveProfile) and
// the all-zero one every profile on the device shares, each game's folder
// inside named by its title ID, which is why no title ID is needed to send a
// save; the zip is Sigil's unit for them (dirsave.h, ZipShape::Switch). For RPCS3,
// `hdd0/home/00000001/savedata`, whose folders are named by the game too.
// For sm2-emu, `nvram`, the board's NVRAM and EEPROM, `<set>.nv` and
// `<set>.eeprom`; for Supermodel, `nvram`, the board's `<set>.nv`; for
// xemu-chihiro, `xemu/xemu/saves`, the board's `<game>.sav`, the media
// board's `<game>.dimm` and a player's card, with no folders, which travels
// as RomM takes an arcade save (catalog::SaveForm::aloneAsItIs); for Linux
// Loader, `saves`, the board's `eeprom.bin` and `sram.bin` and a player's
// cards, in the same form; for windowsarcadeloader, `save`, this person's
// layer over the game's folder (`game/`) and over the Windows setup
// (`prefix/`), of which windowsSaveFile says what travels, a zip of its
// folders.
std::string saveRoot(const Emulator& e, const std::string& saveDir);

// Whether a file under windowsarcadeloader's save root, by its path from it,
// is part of the game's save: what the game wrote into its own folder, its
// run folder in the Windows setup and Wine's user folders, and no log, cache,
// program or note of the loader's (standalone_windows.cpp).
bool windowsSaveFile(const std::string& relPath);

// Whether a file under shadPS4's save root, by its path from it, is part of a
// save: the four people's `savedata/`, and not their trophies, nor the mark a
// save carries while a game has it open (standalone_shadps4.cpp).
bool shadps4SaveFile(const std::string& relPath);

// SAVES A GAME WAS CUT OFF WRITING, put right before they are sent, after a
// game ends (afterEnd) or at the next start of the console. shadPS4's; every
// other emulator's are left as they are.
void mendSaves(const Emulator& e, const std::string& saveDir);

// A WINDOWS ARCADE GAME'S WINDOWS SETUP, built once for the console from the
// file the library's owner put in RomM's firmware for the TeknoParrot platform, with no
// network (standalone_windows.cpp). Runs on the download worker, for minutes
// the first time and no time after. `*detail`, for the log, says what was
// missing or what went wrong.
//   Ready         the setup holds everything the game's profile asks for
//   NoFiles       RomM has no Windows files for the console
//   FilesMissing  the file RomM has lacks one this game needs (made for an
//                 older loader)
//   Failed        it could not be built
enum class WindowsSetup { Ready, NoFiles, FilesMissing, Failed };
WindowsSetup windowsSetup(const std::string& gameId, const std::atomic<bool>& cancel,
                          std::string* detail);
// The same question with nothing built, asked before a game is downloaded,
// so a library with no Windows files says so at once and not after gigabytes
// have come down: Ready when the setup is built or the file RomM gave holds
// everything it needs.
WindowsSetup windowsSetupReady(const std::string& gameId, std::string* detail);

// THE LIBRARIES A LINUX LOADER GAME LOADS THAT ONLY THE LIBRARY'S OWNER CAN
// GIVE (#840): PhysX's and FMOD's, in `linux-arcade-files.tar` in RomM's
// firmware for the TeknoParrot platform (standalone_lindbergh.cpp). Unpacks
// the file in bios/ when it is new, then reads what `program` asks for, and
// names in the log every library it asks for that the console has nowhere.
//   Ready   it can start (what is missing, if anything, is in the log)
//   NoFile  it asks for one of the file's libraries, `*missing`, and there
//           is no file
enum class LinuxFiles { Ready, NoFile };
LinuxFiles linuxArcadeFiles(const std::string& program, std::string* missing);

// Whether `entryPath` is the folder a TeknoParrot game is mounted from now,
// in windowsarcadeloader or Linux Loader: its layer (fuse-overlayfs) at
// `game/` in the loader's home, whose lower folder is a link to it, as one
// left by a console that went down mid-game stays until that loader's next
// start lets go of it. False for every other folder. No other emulator
// mounts a game's folder outside its own sandbox, and no launch starts while
// an emulator of its own runs (App::launchById).
bool gameFolderMounted(const std::string& entryPath);

// A pinball table's `.vpx` files (#812): those at the top of its folder, else
// those one folder down, sorted. One is the table; none or several is a
// table that cannot start (launch_routes.cpp, pinballFolder).
std::vector<std::string> vpxTables(const std::string& entryPath);

// A pinball table's Score row (#812, choice 4): whether VPX's score corner
// shows, from the next start. The player's choice for the table, kept on
// this console (config/vpinball-score.json, by RomM id), else the rule: on
// for a table with no machine ROM, off for one with a ROM, unless the
// table's own settings file says otherwise.
bool vpxScoreOn(int romId, const std::string& entryPath);
void setVpxScoreOn(int romId, bool on);

// A pinball table's own machine memory (#812, decided 2026-12-08): the `.nv`
// files its folder came with, in `pinmame/nvram/` or, where older packs put
// them, `nvram/`, copied aside in the table's folder (`.cabinetos-memory/`),
// because every start clears `pinmame/nvram/` for the player's own. Called
// once, when the folder has just been unpacked and is still as RomM sent it
// (launch_routes.cpp, wholeFolder), never later: by then `pinmame/nvram/`
// holds the last player's. A new player starts from a copy of what is kept
// (standalone_vpx.cpp, vpxBeforeStart). A folder with no one table, or no
// such file, is left as it is, and so is one holding a player's save (the
// note of a game in play), which is not as RomM sent it. False when a copy
// could not be written.
bool keepTableMemory(const std::string& entryPath, std::string* err);

// A pinball table's first start for this person, on a machine with nothing
// to start from (#812, decided 2026-12-08): a machine ROM in the table's
// folder, no machine memory for it in their save, and none the folder came
// with (keepTableMemory). A 1990s machine's memory starts empty and its game
// waits on a factory reset; VPX's Reset, pressed once by the console after
// the table is up (App::followPinballCurtain), is that. False for every
// other emulator.
bool pressesResetFirst(const Emulator& e, const std::string& entryPath,
                       const std::string& saveDir);

// The room building a game's Windows setup takes at once on the console's
// own storage, where it is built: the admin's file unpacked and the setup
// itself, measured (standalone_windows.cpp, setupRoom); 0 when it is built.
// Asked before windowsSetup, as every fetch asks for its room.
int64_t windowsSetupRoom(const std::string& gameId);

// --windows-setup-test: when a Windows setup was made with another Wine and
// is made again (standalone_windows.cpp, otherWine, refreshStamp), the room a
// build asks for (setupRoom) and how its log line ends, no screen, no loader.
// 0 when all pass.
int windowsSetupTest();

// Whether a picture level changes anything for this game in `e`: yes for
// every emulator's every game, but for a Windows arcade game whose profile in
// the loader offers no picture size or scale (arcadematch::WindowsGame's
// options), which is drawn at its own size whatever the level.
bool hasPictureLevels(const Emulator& e, const std::string& romPath);

// Whether a pad player's buttons are turned to where the console's other
// arcade systems put them (vpad.h, arcadePadButton): for a Windows arcade
// game whose profile in the loader gives a pad no layout of its own
// (arcadematch::WindowsGame's ownPadLayout), and for no other game in `e` or
// in any other emulator.
bool turnsArcadePads(const Emulator& e, const std::string& romPath);

// The name a save folder's one file is put back under, for an emulator whose
// folder travels as that file when it holds only that
// (catalog::SaveForm::aloneAsItIs): xemu-chihiro's `<game>.sav`, the board's
// backup, named after the game's parent set (arcadematch::gameName). Empty
// for every other emulator.
std::string aloneSave(const Emulator& e, const std::string& romPath);

// The profile's folder under saveRoot, whose saves are the person's own, for
// an emulator that keeps them per profile beside the device's: Eden's first
// profile (standalone_eden.cpp). Empty for every other emulator, and for Eden
// before it has a profile.
std::string saveProfile(const Emulator& e);

// The prod.keys Eden is given, the newest `prod*.keys` RomM serves in `bios/`,
// which Sigil also reads a Switch game's title ID with (switchsave.h). Empty
// when there is none.
std::string switchKeys();

// AROUND A GAME. `beforeStart` runs after this person's saves are unpacked
// into saveRoot, `afterEnd` after the emulator has gone and before they are
// zipped, `finished` once the zip is written and owed to the server.
//
// xemu and VPX, whose saves sit in the GAME's folder: xemu's are carried
// onto its hard drive image and off it again, VPX's into the table's folder
// and out of it again (standalone_vpx.cpp). While a game runs, the game's
// folder holds a note saying whose saves are in it, written once they are
// in; eviction leaves such a folder alone
// (cache.cpp), and the next start of the console, or the next launch of that
// game, finishes it after a crash, a power cut or a copy-off that failed
// (App::recoverDriveSaves): this person's go up; another person's are copied
// into that person's folder with the note moved there, so they go up as them
// the way the next paragraph's do, and the game starts. Only saves the drive
// will not give up keep the game from starting.
//
// Xenia, its Kinect build, Cemu, Eden, RPCS3, Vita3K, shadPS4, sm2-emu, Supermodel, xemu-chihiro, Linux
// Loader and windowsarcadeloader (`notesPlaying`): the note goes in the PERSON's folder for
// the game (`saveDir`), where the emulator writes the saves itself. A note
// still there at the next start or the next launch of that game means the
// last one never got its saves zipped, and the whole folder is sent then.
// Xenia's profile is written too, named `player` (x360profile.h).
//
// windowsarcadeloader, and Linux Loader for a TeknoParrot game
// (`platformSlug`): the game's folder is mounted under this person's layer
// before the start and let go of after the end (standalone_windows.cpp).
//
// Nothing for the others.
bool beforeStart(const Emulator& e, const std::string& entryPath, const std::string& saveDir,
                 const std::string& player, const std::string& note,
                 const std::string& platformSlug, std::string* err);
bool afterEnd(const Emulator& e, const std::string& entryPath, const std::string& saveDir,
              std::string* err);
void finished(const Emulator& e, const std::string& saveDir);
// The note in a folder (a game's for xemu and VPX, a person's for the others
// and for saves brought out of a game's folder for them), or empty; one
// written there,
// and one taken away.
std::string playingNote(const std::string& folder);
bool hasPlayingNote(const std::string& folder);
bool writePlayingNote(const std::string& folder, const std::string& note);
void removePlayingNote(const std::string& folder);

// One running game.
class Run {
public:
    // Starts `romPath` in `e`, able to write `saveDir`. `entryPath` is the
    // game's own file or folder. False with a reason when it could not start.
    // `level` as for prepare: Xenia takes its settings on the command line.
    // `guns`: a light-gun game it is handed the guns in, as for prepare; RPCS3
    // then sees no mouse but the virtual guns (rpcs3Args).
    bool start(const Emulator& e, const std::string& romPath, const std::string& entryPath,
               const std::string& saveDir, quality::Level level, bool guns, std::string* err);
    // Once a frame. True while the game is still going; false once it has
    // ended, after which `ended()` says how.
    bool poll();
    // Asks it to close the way its own window close would: SIGTERM to the
    // program (found by its name for `ownPidSpace`), the close itself
    // (`closesByWindow`), or its own quit on player 1's Guide
    // (`quitsOnGuide`). `poll` forces it after
    // a deadline if it does not. A frozen
    // program is thawed first, or it never hears the request (measured: Eden
    // asked while frozen had to be forced after the full grace).
    void stop();
    // THE PAUSE MENU'S PAUSE (decision C): the whole program stops where it
    // is, sound and all, and carries on from the same instant when thawed.
    // Measured on the A9 2026-09-28: frozen for 10, 20 and 30 s, Eden's
    // picture held still and moved again the moment it was thawed. Every
    // process of an `ownPidSpace` emulator's sandbox stops and carries on.
    // shadPS4 is asked to pause its game instead (tellShadps4).
    void freeze();
    void thaw();
    bool frozen() const { return frozen_; }
    // Whether its log has said the game is on screen: VPX's `Startup done`
    // (#812), behind which the console holds its curtain, VPX's own loading
    // page having no off switch. True from the start for every other
    // emulator.
    bool ready() const { return ready_; }

    bool active() const { return root_ > 0; }
    // What is running, or nullptr.
    const Emulator* emulator() const { return active() ? emu_ : nullptr; }
    bool stopping() const { return stopAtMs_ > 0; }

    enum class End {
        None, Asked, Quit, Crashed, CouldNotLoad, KeysTooOld, NoLicence,
        // The Kinect build's, about Microsoft's system update (kinectEnd).
        NoSystemUpdate, WrongSystemUpdate, NoRoom
    };
    End ended() const { return ended_; }

private:
    void kill9();
    int findProgram() const;

    // SHADPS4 PAUSES ITS OWN GAME, over its stdin (its IPC, src/core/ipc/ipc.cpp
    // at the pin). Stopped whole as the rest are, a game that was waiting for
    // its picture finds the wait long run out and closes: Resogun did at every
    // Resume (A9, 2026-12-28). Its own pause stops the game's threads, lets the
    // picture arrive and takes the pause off the game's clock.
    bool tellShadps4(const char* words);
    bool shadps4GameRuns();
    // A game made of several programs asks for the next one, a collection's
    // menu for the game picked on it. True when it was started.
    bool startShadps4Next();
    void closeShadps4();

    // The log read as it grows, for the lines Run::poll watches for.
    void readLog(bool watchLoad);

    const Emulator* emu_ = nullptr;
    int root_ = -1;          // what we started: its sandbox (flatpak run, or bwrap)
    int program_ = -1;       // the emulator itself, once it is found
    int64_t startMs_ = 0;
    int64_t stopAtMs_ = 0;
    std::vector<int> frozenPids_;   // what freeze stopped, for `ownPidSpace`
    std::string logPath_;    // the emulator's own log, read for a failed load
    std::string saveDir_;    // this person's folder for the game (shadps4KeepSaves)
    int64_t keptMs_ = 0;
    int control_ = -1;                // shadPS4's stdin
    std::vector<std::string> shadps4_;  // what it is started with, up to its own arguments
    std::string shadps4Out_;            // where its answers go
    bool shadps4Runs_ = false;        // the game's own threads exist
    bool shadps4Paused_ = false;
    int64_t nextCheckMs_ = 0;         // the last look for a next program
    long logRead_ = 0;
    bool failedLoad_ = false;
    bool oldKeys_ = false;
    bool noLicence_ = false;
    bool froze_ = false;
    const char* readyLine_ = nullptr;   // the log's line for ready(), or none
    bool ready_ = true;
    int64_t logCheckMs_ = 0;
    bool frozen_ = false;
    bool sawGameTitle_ = false;
    int64_t titleCheckMs_ = 0;
    int64_t errorCheckMs_ = 0;   // the last look for its error box (errorBox)
    // The Xbox's running program, over QMP (watchesDashboard).
    int qmpFd_ = -1;
    int64_t qmpCheckMs_ = 0;
    uint32_t xboxTitle_ = 0;   // the game's, once one has run
    uint32_t pollXboxTitle();
    // Run::start's and Run::poll's pieces for the Xbox (standalone_xemu.cpp,
    // as is pollXboxTitle).
    bool startXemu(const Emulator& e, const std::string& romPath, const std::string& dir,
                   const std::string& gameDir, const std::string& out, std::string* err);
    void watchDashboard(int64_t now);
    End ended_ = End::None;
};

}  // namespace cab::standalone
