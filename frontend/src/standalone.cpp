#include "standalone.h"

#include "arcadematch.h"
#include "fileio.h"
#include "libretro.h"
#include "proc.h"
#include "standalone_internal.h"
#include "storage.h"
#include "unsettled.h"
#include "vpad.h"
#include "x360profile.h"
#include "xtitles.h"

#include <dirent.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fstream>
#include <sstream>
#include <vector>

namespace cab::standalone {
namespace {

// Eden and xemu are pinned in system_files/usr/share/cabinetos/flatpaks.list.
// RPCS3, Xenia, Cemu, Vita3K, shadPS4, sm2-emu, Supermodel, xemu-chihiro, Linux Loader
// and windowsarcadeloader are in the image (build_files/install-*.sh).
const Emulator kEmulators[] = {
    // Eden's words for a game it cannot load (yuzu/main_window.cpp, before its
    // "Error while loading ROM!" box).
    {"eden", "dev.eden_emu.eden", nullptr, "eden", "user/log/eden_log.txt",
     {"Failed to load ROM", "Failed to obtain loader"},
     // Eden's loader codes (core/loader/loader.h) for a key the file needs and
     // the keys do not hold: 21 is a master key newer than the file has, which
     // is what Metroid Prime 4 Beyond gave against RomM's v19 keys on
     // 2026-09-28; 18 and 19 are its title key and title key key.
     {"(Error 21)", "(Error 18)", "(Error 19)", "(Error 13)"},
     nullptr, nullptr,
     // "Eden | <version> | <compiler>" idle, and the game's name, its version
     // and the GPU after that while one runs (main_window.cpp,
     // UpdateWindowTitle).
     "Eden |", 5, nullptr,
     // notesPlaying (#213): Eden writes its saves straight into the person's
     // folder (user/save/), as Xenia and Cemu do, so a session cut off by a
     // crash, a power cut or an app restart is sent at the next start or
     // launch instead of being overwritten by the older copy on RomM.
     "nsp|xci", "keys", false, false, false, false, false, true, false, false, true, false, false, false, false, false, false, false, Guns::None, false},

    // PLAYSTATION 3. Its log sits beside its cache, in the game's folder
    // (XDG_CACHE_HOME, rpcs3/ appended: Utilities/File.cpp, get_cache_dir).
    // A load that fails is a FATAL line, `·F ` in its log, and RPCS3 then
    // opens its error box as a second process (rpcs3.cpp,
    // report_fatal_error). The licence line is Crypto/unself.cpp's. No title
    // check: started with --no-gui, RPCS3 quits by itself when the game
    // ends (gui_application.cpp, try_to_quit).
    {"rpcs3", nullptr, "/usr/lib/cabinetos/rpcs3/usr/bin/rpcs3", "rpcs3", "rpcs3/RPCS3.log",
     {"\xC2\xB7" "F ", nullptr},
     {nullptr, nullptr, nullptr, nullptr},
     "Failed to locate the game license file",
     "Emulation has been frozen",
     nullptr, 0, nullptr,
     // notesPlaying (#213): its savedata is in the person's folder too
     // (hdd0/home/<user>/savedata), the same case as Eden's. guitars: a
     // guitar plays as a PS3 guitar (guitar.h).
     // guns: its Move as a gun reads the virtual guns (standalone_rpcs3.cpp).
     "iso|pkg", "firmware", true, true, true, false, false, true, false, true, false, false, true, false, false, false, false, false, Guns::Virtual, false},

    // ORIGINAL XBOX. xemu keeps no log of its own; what it prints is it. A
    // game is a folder, as a PS3 game is, because its hard drive lives beside
    // the disc (`installs`: fetched file by file, then installGame). No title
    // check: xemu's window title never names the game (ui/xemu.c). SIGTERM
    // closes it cleanly: qemu drains and closes the drive first
    // (system/runstate.c, qemu_cleanup). Issue #172.
    {"xemu", "app.xemu.xemu", nullptr, "xemu", nullptr,
     {nullptr, nullptr},
     {nullptr, nullptr, nullptr, nullptr},
     nullptr, nullptr,
     nullptr, 0, nullptr,
     "iso|xiso", "BIOS", true, false, false, true, true, false, false, false, false, false, false, false, false, false, false, false, Guns::None, false},

    // XBOX 360. Xenia Edge's own Linux build, in the image
    // (build_files/install-xenia.sh). Its log is where the console tells it
    // (`--log_file`); a load that fails, and any fatal error later, is an
    // `x>` line there, then an error box nobody can press (base/logging.cc,
    // FatalError). SIGTERM does nothing: SDL takes it and Edge never reads
    // SDL's quit (measured on the A9, 2026-09-29), so it is closed by its
    // window, which exits 0 at once. A game that quits to the dashboard
    // leaves Edge open on its own list, and its window title loses the
    // `| [TITLEID vVER] Name` part: `Xenia-edge (...) <x64>` idle,
    // `Xenia-edge (...) | [4D530AA4 v0.0.0.12] Forza Horizon 2 <...>` in a
    // game (emulator_window.cc). Issue #192; open question 34.
    {"xenia", nullptr, "/usr/lib/cabinetos/xenia/usr/bin/xenia_edge", "xenia_edge", "xenia.log",
     {"Failed to launch target", "x> "},
     {nullptr, nullptr, nullptr, nullptr},
     nullptr,
     "x> ",
     "Xenia-edge", 2, nullptr,
     "iso|xex|zar", "", false, false, true, false, false, true, false, false, false, false, false, false, false, false, false, false, Guns::None, false},

    // XBOX 360 GAMES THAT NEED A KINECT (#890). Xenia Edge's Kinect build,
    // MMagTech/xenia-edge, in the image (build_files/install-xenia-kinect.sh):
    // the same program as above, so its log and its window are watched the same
    // way, but it closes itself when a game quits to the dashboard
    // (standalone_kinect.cpp), so no title watch. Closed by its window, it
    // stops the Kinect's cameras and projector and puts its light out first,
    // in 0.25 to 0.30 s; killed, it cannot, and the console does (kinect.h).
    {"xenia-kinect", nullptr, "/usr/lib/cabinetos/xenia-kinect/usr/bin/xenia_edge", "xenia_edge",
     "xenia-kinect.log",
     {"Failed to launch target", "x> "},
     {nullptr, nullptr, nullptr, nullptr},
     nullptr,
     "x> ",
     nullptr, 0, nullptr,
     "iso|xex|zar", "system update", false, false, true, false, false, true, false, false, false, false, false, false, false, false, false, false, Guns::None, false},

    // WII U. Cemu main, built from source at a pin (cores/build-cemu.sh) and in
    // the image at /usr/lib/cabinetos/cemu. Its log is under its home
    // (XDG_DATA_HOME/Cemu). Started with `-g`, it builds no game list and
    // CLOSES ITSELF when the game ends, returning the game's own exit status
    // (OnRequestGameExit, CemuApp::OnExit), so no title watch. A game it
    // cannot open is a desktop box titled "Error" over its empty window, and
    // only some of those reach the log, so both are watched. SIGTERM is
    // `_Exit(0)`, no clean shutdown; the window close saves and stops the
    // game (measured on the A9, 2026-10-01: exit 0, save intact). Mid-game,
    // an unrecoverable Vulkan error is logged and thrown. Issue #174; open
    // question 36.
    {"cemu", nullptr, "/usr/lib/cabinetos/cemu/bin/Cemu", "Cemu", "Cemu/log.txt",
     {"Mounting failed", "Unable to find RPX executable"},
     {nullptr, nullptr, nullptr, nullptr},
     nullptr,
     "Unrecoverable error in Vulkan",
     nullptr, 0, "Error",
     // dualsense (#669): Cemu reads a pad's own sensors, as SDL pairs them;
     // onlyPlayerOneTilts: the GamePad, the one Wii U controller with a gyro.
     "wua", "", false, false, true, false, false, true, false, false, true, true, false, false, false, false, false, false, Guns::None, false},

    // PLAYSTATION VITA. Vita3K's own build, in the image
    // (build_files/install-vita3k.sh), started through its SDL frontend: a
    // plain window that runs the one game and quits with it, with the game's
    // own exit status, so no title watch and no error box. A game it cannot
    // start is one of these two lines in its log (sdl-frontend/session.cpp),
    // and it exits by itself, 255. SIGTERM is SDL's quit, which stops the
    // game and exits (measured on the A9 2026-10-20: 0.1 s). Its log is under
    // its home (XDG_CACHE_HOME/Vita3K). A game is installed before it runs,
    // as a PS3 package is (`installs`): its zip, with the licence inside, is
    // extracted and decrypted into the game's folder by Vita3K itself.
    // Issue #198; open question 49.
    {"vita3k", nullptr, "/usr/lib/cabinetos/vita3k/bin/Vita3K", "Vita3K", "Vita3K/vita3k.log",
     {"Failed to load or start the app session", "in apps list"},
     {nullptr, nullptr, nullptr, nullptr},
     nullptr,
     nullptr,
     nullptr, 0, nullptr,
     // notesPlaying: Vita3K writes the saves straight into the person's
     // folder, through the link standalone_vita3k.cpp makes, as Xenia does.
     // dualsense (#669): Vita3K reads a pad's own sensors, as SDL pairs them;
     // onlyPlayerOneTilts: the Vita is one handheld, held by player 1.
     "zip|vpk", "firmware", true, false, false, false, false, true, true, false, true, true, false, false, false, false, false, false, Guns::None, false},

    // PLAYSTATION 4. shadPS4, built from source at a pin with two fixes of ours
    // (cores/build-shadps4.sh), in the image at /usr/lib/cabinetos/shadps4. A
    // game is a `.zar`, read as it is. Its log is under its home
    // (XDG_DATA_HOME/shadPS4). It plays the one game and quits with it, so no
    // title watch, and has no error box: a game it cannot start is one of these
    // two lines (src/emulator.cpp), after the second of which it exits 0. SIGTERM is SDL's quit, which closes the
    // saves and exits 0 (measured on the A9 2026-12-28: 0.23 to 0.5 s). A
    // crash is an assertion and a signal. #710.
    {"shadps4", nullptr, "/usr/lib/cabinetos/shadps4/shadps4", "shadps4",
     "shadPS4/log/shad_log.txt",
     {"Guest app's main executable", "kern_execve failed"},
     {nullptr, nullptr, nullptr, nullptr},
     nullptr,
     nullptr,
     nullptr, 0, nullptr,
     // notesPlaying: it writes the saves straight into the person's folder.
     // dualsense: every player's controller has its motion, as a PS4's has.
     "zar", "", false, false, false, false, false, true, false, false, true, false, false, false, false, false, false, false, Guns::None, false},

    // SEGA MODEL 2. sm2-emu, built from source at a pin (cores/build-sm2emu.sh)
    // and in the image at /usr/lib/cabinetos/sm2emu, for the Model 2 games
    // the arcade match gives it (arcadematch.h). Started on the game's zip with
    // its set named, it opens no game list and no window of its own but the
    // game's; it keeps no log of its own, so what it prints is it. A game it
    // cannot open is one of these two lines (src/rom/rom_loader.cpp), and it
    // exits 1 before any window. SIGTERM is SDL's quit, which ends its loop,
    // writes NVRAM and EEPROM and exits 0 (measured on the A9, 2026-10-28).
    // docs/decisions/2026-10-28-model-2-and-model-3.md.
    {"sm2emu", nullptr, "/usr/lib/cabinetos/sm2emu/bin/sm2-emu", "sm2-emu", nullptr,
     {"does not contain any game sm2-emu recognises", "missing required ROM"},
     {nullptr, nullptr, nullptr, nullptr},
     nullptr,
     nullptr,
     nullptr, 0, nullptr,
     // notesPlaying: it writes the board's NVRAM straight into the person's
     // folder, as Cemu writes its saves. guns: its gun mode reads the virtual
     // guns (standalone_sm2emu.cpp).
     "zip|7z", "", false, false, false, false, false, true, false, false, false, false, false, false, false, false, false, false, Guns::Virtual, false},

    // SEGA MODEL 3. Supermodel, built from source at a pin
    // (cores/build-supermodel.sh) and in the image at
    // /usr/lib/cabinetos/supermodel, for the Model 3 games the arcade match
    // gives it (arcadematch.h). Started on the game's zip, it opens no window
    // of its own but the game's; its log is Supermodel.log in its home, its
    // working folder (standalone_supermodel.cpp). A zip it cannot use is one
    // of these two lines (src/GameLoader.cpp), and it exits 1 before any
    // window. SIGTERM is SDL's quit, which ends its loop, writes NVRAM and
    // exits 0 (measured on the A9, 2026-10-29). It opens a zip only, never a
    // 7z (arcadematch.cpp). docs/decisions/2026-10-28-model-2-and-model-3.md.
    {"supermodel", nullptr, "/usr/lib/cabinetos/supermodel/bin/supermodel", "supermodel",
     "Supermodel.log",
     {"No complete Model 3 games found", "Could not open"},
     {nullptr, nullptr, nullptr, nullptr},
     nullptr,
     nullptr,
     nullptr, 0, nullptr,
     // notesPlaying: its NVRAM is written straight into the person's folder,
     // through the link standalone_supermodel.cpp makes, as Vita3K's saves are.
     // guns: on the stick, since it reads one mouse and no gun.
     "zip", "", false, false, false, false, false, true, false, false, false, false, false, false, false, false, false, false, Guns::Stick, false},

    // SEGA CHIHIRO. xemu-chihiro, Tovarichtch's xemu fork, built from source
    // at a pin (cores/build-xemu-chihiro.sh) and in the image at
    // /usr/lib/cabinetos/xemu-chihiro, for the Chihiro games the arcade match
    // gives it (arcadematch.h): one converted image each, `<set>.bin`. Started
    // on it, it boots the board and the game in a window of its own and keeps
    // no log but what it prints. An image it cannot read, or a board file it
    // lacks, is one of these two lines, and it then waits on its own screen
    // (measured on the A9, 2026-11-25), so the console closes it. SIGTERM is
    // qemu's shutdown: the board's backup is written and it exits 0 in 0.26 s
    // (measured on the A9, 2026-11-25). Guide, and Back with Start, open its
    // own menu, which no setting turns off: Guide never reaches it, and Back
    // and Start are held back as for xemu (blocksBackStart).
    // docs/decisions/2026-11-26-chihiro-in-the-xemu-fork.md.
    {"xemu-chihiro", nullptr, "/usr/lib/cabinetos/xemu-chihiro/bin/xemu-chihiro", "xemu-chihiro",
     nullptr,
     {"is not a FATX image", "Chihiro: ERROR"},
     {nullptr, nullptr, nullptr, nullptr},
     nullptr,
     nullptr,
     nullptr, 0, nullptr,
     // notesPlaying: it writes the board's backup straight into the person's
     // folder, as sm2-emu its NVRAM. dpadOnStick: it takes one input for each
     // control, and steering is on the stick and the d-pad both. guns: it
     // reads each player's pointer itself, the virtual guns
     // (standalone_chihiro.cpp).
     "bin", "BIOS", false, false, false, true, false, true, false, false, false, false, false, true, false, false, false, false, Guns::Virtual, false},

    // SEGA LINDBERGH. Linux Loader, its own AppImage unpacked into the image at
    // /usr/lib/cabinetos/linuxloader with the image's own libraries taken out
    // (build_files/install-linuxloader.sh), for the Lindbergh games the arcade
    // match gives it (arcadematch.h): each one its hard drive's folder. It is
    // started on the folder holding the game's program, finds the program
    // there and starts it as a child of its own through the shell, the game
    // drawing in its own window; it keeps no log but what it prints, and a
    // folder with no program it knows is one of these two lines, after which
    // it exits by itself. Its quit is its own, ExitGame, on player 1's Guide
    // (quitsOnGuide): it writes the board's memory and exits 0 in 0.3 s
    // (measured on the A9, 2026-11-26). It has no SIGTERM handler, so SIGTERM
    // skips that clean exit, three of seven games ignore it, and one to the
    // loader leaves the game running; so a pause and a kill reach the whole
    // process group (gameIsChild). It exits 0 however the game ended, even
    // when the game could not load a library it needs (#840), and an arcade
    // game has no quit of its own (neverQuits). docs/decisions/
    // 2026-11-26-lindbergh-in-linux-loader.md.
    {"linuxloader", nullptr, "/usr/lib/cabinetos/linuxloader/usr/bin/linuxloader", "linuxloader",
     nullptr,
     {"No known game file found", "Directory does not exist"},
     {nullptr, nullptr, nullptr, nullptr},
     nullptr,
     nullptr,
     nullptr, 0, nullptr,
     // notesPlaying: it writes the board's memory straight into the person's
     // folder, as xemu-chihiro its backup. guns: on the stick, since it
     // reads one mouse and no gun but by a board's own wiring.
     "", "", false, false, false, false, false, true, false, false, false, false, false, false,
     true, true, false, true, Guns::Stick, false},
    // WINDOWS ARCADE BOARDS. windowsarcadeloader, built from source at a pin
    // (cores/build-windowsarcadeloader.sh) and in the image at
    // /usr/lib/cabinetos/windowsarcadeloader with GE-Proton beside it
    // (build_files/install-windowsarcadeloader.sh), for the Windows
    // arcade games the arcade match gives it (arcadematch.h): each one its
    // folder with a `<gameid>.windowsloader` file in it. Its launcher starts
    // the game under Wine in a process group of its own, with Wine's server
    // beside it, so the sandbox is a process space of its own and the
    // launcher is found in it by name (ownPidSpace). SIGTERM to the launcher
    // stops Wine's server, and the game with it, and exits 0, in under 0.7 s
    // for every game tried (measured on the A9, 2026-11-26). It exits 0 when
    // the game ends by itself too, and an arcade game has no quit of its own
    // (neverQuits). It keeps no log but what it prints.
    // docs/decisions/2026-11-26-windows-arcade-in-windowsarcadeloader.md.
    {"windowsarcadeloader", nullptr,
     "/usr/lib/cabinetos/windowsarcadeloader/dist/arcade-launcher", "arcade-launcher", nullptr,
     {nullptr, nullptr},
     {nullptr, nullptr, nullptr, nullptr},
     nullptr,
     nullptr,
     nullptr, 0, nullptr,
     // notesPlaying: the game writes into this person's layers, in their
     // folder for the game (standalone_windows.cpp). guns: it reads each gun
     // itself, the virtual guns, and draws their border (ownGunBorder).
     "", "", false, false, false, false, false, true, false, false, false, false, false, false,
     false, false, true, true, Guns::Virtual, true},

    // PINBALL TABLES. Visual Pinball X, the VPX team's own Linux BGFX build,
    // in the image at /usr/lib/cabinetos/vpinball
    // (build_files/install-vpinball.sh), for every table on RomM's `pinball`
    // platform (#812): each one its folder, the `.vpx` in it handed to VPX
    // (launch_routes.cpp, pinballFolder). It draws in its own window, full
    // screen, and logs to what it prints. A table it cannot open, and a
    // machine ROM PinMAME cannot run (missing or wrong), are these two lines
    // (src/parts/pintable.cpp, plugins/pinmame/Controller.cpp). SIGTERM
    // closes it and it exits 0 in 0.2 s (measured on the A9, 2026-12-07).
    {"vpinball", nullptr, "/usr/lib/cabinetos/vpinball/VPinballX_BGFX", "VPinballX_BGFX",
     nullptr,
     {"Errors while loading the table definition", "Failed to start emulation of rom"},
     {nullptr, nullptr, nullptr, nullptr},
     nullptr,
     nullptr,
     nullptr, 0, nullptr,
     "", "", false, false, false, false, false, false, false, false, false, false, false,
     false, false, false, false, false, Guns::None, false},
};

// How long a program that was asked to close gets before it is made to.
// Eden took 0.8 s on the A9; ten is room for a slow disk flushing a save.
// One that crashes as it closes is gone at once (no core file, proc::spawn);
// this is spent only on one that hangs, as Eden 0.2.1 now and then does
// (docs/lessons/emulators.md, "Switch (Eden)").
constexpr int64_t kStopGraceMs = 10 * 1000;
// A failed load shows the emulator's own error box and waits for a click
// nobody can make, so its log is watched for this long after a start.
constexpr int64_t kLoadWatchMs = 60 * 1000;

}  // namespace

// The helpers, declared in standalone_internal.h for the emulators' files.
namespace detail {

// WHERE AN EMULATOR IN THE IMAGE IS, or, for development only,
// `CABINETOS_BINARY_<core>` (CABINETOS_BINARY_rpcs3=...), so a build of the
// frontend can be tried against an emulator before any image carries it. The
// console's session sets none.
std::string binaryOf(const Emulator& e) {
    const std::string var = std::string("CABINETOS_BINARY_") + e.core;
    if (const char* v = std::getenv(var.c_str()); v && *v) return v;
    return e.binary ? e.binary : "";
}

// NO EMULATOR REACHES THE NETWORK (#557; the ones inside the console's
// program, netblock.h). This is the sandbox for a program in the image, up to
// its "--", the emulator's command to follow. bwrap gives it a network of its
// own with nothing in it, and hides systemd-resolved's folder, whose Unix
// socket otherwise still answers a name lookup there: measured on the A9, the
// Mario Kart Wii server's name resolved in 0.1 s; hidden, a lookup failed in
// 8 ms and a connection in 1 ms. Everything else is the console's own, devices
// included, and gamescope's X11 socket is a path, so it is reached as before.
// A Flatpak is given --unshare=network instead (Run::start, startXemu), whose
// sandbox already hides the folder.
std::vector<std::string> noNetwork() {
    return {"bwrap", "--dev-bind", "/", "/", "--unshare-net",
            "--tmpfs", "/run/systemd/resolve", "--"};
}

// THE SAME FOR A RUN THAT ONLY INSTALLS SOMETHING (rpcs3Headless,
// vitaHeadless), which proc::run waits for, up to the emulator's `env`.
// proc::run stops what it started, and that is bwrap, with the emulator below
// it, so --die-with-parent takes the emulator with it on a cancel. Without it
// the install goes on writing into a folder the console is deleting. No core
// file either: RPCS3 aborts on the way out of every install (rpcs3Headless).
std::vector<std::string> noNetworkInstall() {
    std::vector<std::string> args = noNetwork();
    args.insert(args.begin() + 1, "--die-with-parent");
    args.insert(args.end(), {"prlimit", "--core=0", "--"});
    return args;
}

int64_t nowMs() {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return static_cast<int64_t>(ts.tv_sec) * 1000 + ts.tv_nsec / 1000000;
}

bool isDir(const std::string& p) {
    struct stat st;
    return ::stat(p.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
}

std::string readFile(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

bool writeFile(const std::string& path, const std::string& data) {
    const std::string tmp = path + ".tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out) return false;
        out << data;
        if (!out) return false;
    }
    return std::rename(tmp.c_str(), path.c_str()) == 0;
}

// A NOTE THAT SAYS WHAT IS BESIDE IT IS COMPLETE. On any drive, a note is a
// file of its own and can be there after a power cut with the files it
// vouches for never written, and be trusted at every start (#559, fileio.h).
//
// A firmware's stamp, shared by every game of its system, is written only
// once the drive holding it has every file the install wrote; it is on the
// console's own drive, so that is quick. No note when the drive did not take
// them, so the next start installs again.
bool writeDoneNote(const std::string& path, const std::string& note) {
    return cab::syncDrive(path.substr(0, path.find_last_of('/'))) && writeFile(path, note);
}

// What was installed into a game's folder (kInstalledNote), which can be on a
// slow USB drive: listed first (unsettled.h), so a power cut before the drive
// has the install means that game installs again at its next start. With no
// list to put it in, it waits for the drive as writeDoneNote does.
bool writeInstalledNote(const std::string& path, const std::string& note) {
    return (unsettled::note({path}) || cab::syncDrive(path.substr(0, path.find_last_of('/')))) &&
           writeFile(path, note);
}

// Whether an installed note holds `line`, whole.
bool noteHas(const std::string& note, const std::string& line) {
    std::istringstream in(note);
    for (std::string l; std::getline(in, l);)
        if (l == line) return true;
    return false;
}

// Copies `from` to `to` unless `to` already holds the same bytes.
bool placeFile(const std::string& from, const std::string& to) {
    const std::string bytes = readFile(from);
    if (bytes.empty()) return false;
    if (readFile(to) == bytes) return true;
    return writeFile(to, bytes);
}

// Sets `key=value` in `[section]` of an INI file, keeping everything else the
// emulator wrote. Eden rewrites the whole file on exit, so the console's
// choices are laid over whatever is there before every start rather than
// written once.
//
// AND FOR EDEN EACH ONE NEEDS A `key\default=false` BESIDE IT. Eden reads a
// setting's value only when that flag says it is not the default; a value on
// its own is silently ignored (frontend_common/config.cpp,
// ReadSettingGeneric). `withDefaults` off for anything else (RPCS3's Qt
// settings file).
std::string applyIni(const std::string& text, const std::vector<IniSet>& sets,
                     bool withDefaults) {
    std::vector<std::string> lines;
    {
        std::istringstream in(text);
        for (std::string l; std::getline(in, l);) {
            if (!l.empty() && l.back() == '\r') l.pop_back();
            lines.push_back(l);
        }
    }
    auto sectionOf = [&](size_t upto) {
        std::string s;
        for (size_t i = 0; i < upto; ++i)
            if (!lines[i].empty() && lines[i].front() == '[' && lines[i].back() == ']')
                s = lines[i].substr(1, lines[i].size() - 2);
        return s;
    };
    auto setOne = [&](const std::string& section, const std::string& key,
                      const std::string& value) {
        const std::string prefix = key + "=";
        for (size_t i = 0; i < lines.size(); ++i) {
            if (lines[i].compare(0, prefix.size(), prefix) != 0) continue;
            if (sectionOf(i) != section) continue;
            lines[i] = prefix + value;
            return;
        }
        // Not there: at the end of its section, or a new section at the end.
        const std::string header = "[" + section + "]";
        auto at = std::find(lines.begin(), lines.end(), header);
        if (at == lines.end()) {
            if (!lines.empty() && !lines.back().empty()) lines.push_back("");
            lines.push_back(header);
            lines.push_back(prefix + value);
            return;
        }
        auto end = at + 1;
        while (end != lines.end() && !(!end->empty() && end->front() == '[')) ++end;
        while (end != at + 1 && (end - 1)->empty()) --end;
        lines.insert(end, prefix + value);
    };
    for (const IniSet& s : sets) {
        if (withDefaults) setOne(s.section, std::string(s.key) + "\\default", "false");
        setOne(s.section, s.key, s.value);
    }
    std::string out;
    for (const std::string& l : lines) out += l + "\n";
    return out;
}

bool isFile(const std::string& p) {
    struct stat st;
    return ::stat(p.c_str(), &st) == 0 && S_ISREG(st.st_mode);
}

bool removeTree(const std::string& path) {
    struct stat st;
    if (::lstat(path.c_str(), &st) != 0) return false;
    if (!S_ISDIR(st.st_mode)) return ::unlink(path.c_str()) == 0;
    if (DIR* d = opendir(path.c_str())) {
        while (dirent* e = readdir(d)) {
            if (std::strcmp(e->d_name, ".") == 0 || std::strcmp(e->d_name, "..") == 0) continue;
            removeTree(path + "/" + e->d_name);
        }
        closedir(d);
    }
    return ::rmdir(path.c_str()) == 0;
}

std::vector<std::string> listDir(const std::string& dir) {
    std::vector<std::string> names;
    if (DIR* d = opendir(dir.c_str())) {
        while (dirent* e = readdir(d)) {
            if (std::strcmp(e->d_name, ".") == 0 || std::strcmp(e->d_name, "..") == 0) continue;
            names.push_back(e->d_name);
        }
        closedir(d);
    }
    std::sort(names.begin(), names.end());
    return names;
}

bool endsWithNoCase(const std::string& s, const char* suffix) {
    const size_t n = std::strlen(suffix);
    if (s.size() < n) return false;
    for (size_t i = 0; i < n; ++i)
        if (std::tolower(static_cast<unsigned char>(s[s.size() - n + i])) !=
            std::tolower(static_cast<unsigned char>(suffix[i])))
            return false;
    return true;
}

// A YAML scalar that means exactly this string: a path can hold ": " or
// start with something YAML reads as syntax.
std::string yamlQuote(const std::string& v) {
    std::string out = "\"";
    for (const char c : v) {
        if (c == '"' || c == '\\') out += '\\';
        out += c;
    }
    return out + "\"";
}

// A TOML basic string, for xemu's and xemu-chihiro's settings: a game's
// folder can hold an apostrophe.
std::string tomlQuote(const std::string& v) {
    std::string out = "\"";
    for (const char c : v) {
        if (c == '"' || c == '\\') out += '\\';
        out += c;
    }
    return out + "\"";
}

// `link` made a link to `target`, whatever was there. A real folder there
// is the emulator's own, made while a link was missing (Vita3K's under
// ux0/user, Supermodel's NVRAM): it is moved aside, never deleted, since it
// may hold saves.
bool placeLink(const std::string& target, const std::string& link) {
    struct stat st;
    if (::lstat(link.c_str(), &st) == 0) {
        if (S_ISDIR(st.st_mode)) {
            const std::string aside = link + ".aside-" + std::to_string(std::time(nullptr));
            std::fprintf(stderr, "[standalone] %s was a folder; moved to %s\n", link.c_str(),
                         aside.c_str());
            if (::rename(link.c_str(), aside.c_str()) != 0) return false;
        } else {
            ::unlink(link.c_str());
        }
    }
    return ::symlink(target.c_str(), link.c_str()) == 0;
}

// An arcade game's set, from its zip's name: `scud` from `.../scud.zip`. The
// arcade match picked the emulator by that name (arcadematch.h), so it is in
// that emulator's list.
std::string arcadeSet(const std::string& romPath) {
    std::string base = romPath.substr(romPath.find_last_of('/') + 1);
    const size_t dot = base.find_last_of('.');
    if (dot != std::string::npos) base.erase(dot);
    for (char& c : base) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return base;
}

}  // namespace detail

// What the emulators' files share (standalone_internal.h), used here bare.
using namespace detail;

const Emulator* find(const std::string& core) {
    for (const Emulator& e : kEmulators)
        if (core == e.core) return &e;
    return nullptr;
}

bool takesGuns(const std::string& core) {
    const Emulator* e = find(core);
    return e && e->guns != Guns::None;
}

Guns gunsFor(const Emulator& e, const std::string& platformSlug) {
    if (std::strcmp(e.core, "linuxloader") == 0 && !detail::lindberghBoard(platformSlug))
        return Guns::Virtual;
    return e.guns;
}

vgun::Layout gunLayout(const Emulator& e) {
    return std::strcmp(e.core, "rpcs3") == 0 ? vgun::Layout::Ps3Move : vgun::Layout::Batocera;
}

GunPicture gunPicture(const Emulator& e, const std::string& entryPath, quality::Level level) {
    if (std::strcmp(e.core, "supermodel") == 0) return supermodelGunPicture(level);
    if (std::strcmp(e.core, "linuxloader") == 0) return lindberghGunPicture(entryPath, level);
    return GunPicture{};
}

int16_t stickOf(float u) {
    return static_cast<int16_t>(std::lround(std::clamp(u, 0.0f, 1.0f) * 65534.0f) - 32767);
}

bool offPicture(float u, float v) { return u <= 0.01f || u >= 0.99f || v <= 0.01f || v >= 0.99f; }

int controllersFor(const Emulator& e, bool guns, int seated) {
    return std::max(guns && e.guns == Guns::Stick ? lightgun::kMaxGuns : 1, seated);
}

uint32_t gunPadPresses(const Emulator& e, uint16_t buttons, bool padOn) {
    uint32_t retro = lightgun::padPresses(buttons, false, false);
    // The RetroPad's B is the south button, which RPCS3's controls put on
    // Cross (rpcs3Controls).
    if (!padOn && std::strcmp(e.core, "rpcs3") == 0 && (buttons & lightgun::kThird))
        retro |= 1u << RETRO_DEVICE_ID_JOYPAD_B;
    return retro;
}

std::vector<const Emulator*> all() {
    std::vector<const Emulator*> out;
    for (const Emulator& e : kEmulators) out.push_back(&e);
    return out;
}

bool installed(const Emulator& e) {
    if (e.binary) return ::access(binaryOf(e).c_str(), X_OK) == 0;
    // The system installation, where cabinetos-flatpak-setup puts it.
    return isDir(std::string("/var/lib/flatpak/app/") + e.flatpak + "/current/active/files");
}

std::string home(const Emulator& e) { return storage::emulatorsDir() + "/" + e.core; }

bool installedFile(const Emulator& e, const std::string& entryPath, const std::string& fileName,
                   int64_t sizeBytes) {
    const std::string note = readFile(entryPath + "/" + kInstalledNote);
    return noteHas(note, std::to_string(sizeBytes) + " " + fileName) &&
           (noteHas(note, kKeysKept) || sizeBytes >= kKeyPackageMax ||
            std::strcmp(e.core, "rpcs3") != 0);
}

std::string bootPath(const std::string& entryPath) {
    // A stamped decrypted disc image, which RPCS3 opens as it is (open
    // question 19). The largest, should there ever be more than one. BEFORE
    // anything installed beside it: a game with a disc image is started from
    // it, and what was installed is its update, which started by itself stops
    // at "Disc directory not found" (#749, run on the pinned RPCS3).
    std::string pick;
    int64_t pickSize = -1;
    for (const std::string& name : listDir(entryPath)) {
        struct stat st;
        const std::string p = entryPath + "/" + name;
        if (endsWithNoCase(name, ".iso") && ::stat(p.c_str(), &st) == 0 && S_ISREG(st.st_mode) &&
            st.st_size > pickSize) {
            pick = p;
            pickSize = st.st_size;
        }
    }
    if (!pick.empty()) return pick;
    // An installed game is a title directory with USRDIR/EBOOT.BIN; anything
    // else in the folder is the emulator's (rpcs3/) or the console's (dot).
    for (const std::string& name : listDir(entryPath)) {
        if (name[0] == '.') continue;
        const std::string eboot = entryPath + "/" + name + "/USRDIR/EBOOT.BIN";
        if (isFile(eboot)) return eboot;
    }
    // An installed Vita game, in the folder's own Vita storage
    // (standalone_vita3k.cpp): what Vita3K is started on, by its title ID.
    {
        const std::string apps = entryPath + "/" + kVitaGameFs + "/ux0/app";
        for (const std::string& id : listDir(apps))
            if (isFile(apps + "/" + id + "/eboot.bin")) return apps + "/" + id;
    }
    return {};
}

int64_t installRoom(const Emulator& e, const std::string& entryPath) {
    return std::strcmp(e.core, "xemu") == 0 ? xboxInstallRoom(entryPath) : 0;
}

bool reinstallIfGone(const Emulator& e, const std::string& entryPath,
                     const std::vector<std::string>& listed) {
    return std::strcmp(e.core, "rpcs3") == 0 && rpcs3ReinstallIfGone(entryPath, listed);
}

bool installGame(const Emulator& e, const std::string& entryPath,
                 const std::atomic<bool>& cancel, std::string* romPath,
                 std::string* message) {
    if (std::strcmp(e.core, "xemu") == 0)
        return installXbox(entryPath, cancel, romPath, message);
    if (std::strcmp(e.core, "vita3k") == 0)
        return installVita3k(e, entryPath, cancel, romPath, message);
    if (std::strcmp(e.core, "rpcs3") != 0) {
        *message = "Couldn't install this game";
        return false;
    }
    return installRpcs3(e, entryPath, cancel, romPath, message);
}

bool prepare(const Emulator& e, const std::string& entryPath, const std::string& romPath,
             const std::string& saveDir, const std::string& player, const std::string& title,
             int romId, int players, quality::Level level, bool guns,
             const std::string& platformSlug, bool* missingKeys, std::string* err) {
    *missingKeys = false;
    storage::makeDirs(saveDir);
    if (std::strcmp(e.core, "eden") == 0)
        return prepareEden(e, romPath, saveDir, player, players, level, missingKeys, err);
    if (std::strcmp(e.core, "rpcs3") == 0)
        return prepareRpcs3(e, entryPath, saveDir, player, title, players, level, guns,
                            missingKeys, err);
    if (std::strcmp(e.core, "xemu") == 0)
        return prepareXemu(e, entryPath, players, level, missingKeys, err);
    if (std::strcmp(e.core, "xenia") == 0) return prepareXenia(e, saveDir, err);
    if (std::strcmp(e.core, "xenia-kinect") == 0)
        return prepareKinect(e, saveDir, missingKeys, err);
    if (std::strcmp(e.core, "cemu") == 0) return prepareCemu(e, saveDir, players, err);
    if (std::strcmp(e.core, "vita3k") == 0)
        return prepareVita3k(e, entryPath, saveDir, player, players, level, missingKeys, err);
    if (std::strcmp(e.core, "shadps4") == 0)
        return prepareShadps4(e, entryPath, romPath, saveDir, player, err);
    if (std::strcmp(e.core, "sm2emu") == 0)
        return prepareSm2emu(e, saveDir, players, level, guns, err);
    if (std::strcmp(e.core, "supermodel") == 0)
        return prepareSupermodel(e, romPath, saveDir, players, level, guns, err);
    if (std::strcmp(e.core, "xemu-chihiro") == 0)
        return prepareChihiro(e, saveDir, players, level, guns, missingKeys, err);
    if (std::strcmp(e.core, "linuxloader") == 0)
        return prepareLindbergh(e, saveDir, players, level, guns,
                                lindberghBoard(platformSlug), err);
    if (std::strcmp(e.core, "windowsarcadeloader") == 0)
        return prepareWindows(e, romPath, saveDir, players, level, guns, err);
    if (std::strcmp(e.core, "vpinball") == 0)
        return prepareVpx(e, romPath, romId, players, level, err);
    *err = std::string("nothing prepares ") + e.core;
    return false;
}

std::string saveRoot(const Emulator& e, const std::string& saveDir) {
    // Xbox: a copy of the drive's E: as far as saves go, `UDATA/<title ID>/`
    // and `TDATA/<title ID>/`, so the zip drops straight onto any xemu drive.
    if (std::strcmp(e.core, "xemu") == 0) return saveDir + "/E";
    // Xbox 360: Edge's content root, `<XUID>/` and `0000000000000000/`.
    if (std::strcmp(e.core, "xenia") == 0 || std::strcmp(e.core, "xenia-kinect") == 0)
        return xeniaContent(saveDir);
    // Wii U: the games' save folders in this person's mlc, one per title,
    // `<title low>/user/` and `<title low>/meta/`.
    if (std::strcmp(e.core, "cemu") == 0) return cemuMlc(saveDir) + "/usr/save/00050000";
    if (std::strcmp(e.core, "rpcs3") == 0)
        return saveDir + "/hdd0/home/" + kPs3User + "/savedata";
    if (std::strcmp(e.core, "eden") == 0) return edenSaveRoot(e, saveDir);
    // Vita: the person's `savedata/`, linked in as Vita3K's ux0/user/00/savedata.
    if (std::strcmp(e.core, "vita3k") == 0) return vita3kSaveRoot(saveDir);
    // PS4: the four people's folders, whose `savedata/` is what travels.
    if (std::strcmp(e.core, "shadps4") == 0) return shadps4SaveRoot(saveDir);
    // Model 2: the board's NVRAM and EEPROM, as sm2-emu names them.
    if (std::strcmp(e.core, "sm2emu") == 0) return sm2emuNvram(saveDir);
    // Model 3: the board's NVRAM, as Supermodel names it.
    if (std::strcmp(e.core, "supermodel") == 0) return supermodelNvram(saveDir);
    // Chihiro: the board's backup, the media board's, and a player's card,
    // as xemu-chihiro names them (standalone_chihiro.cpp).
    if (std::strcmp(e.core, "xemu-chihiro") == 0) return chihiroSaves(saveDir);
    // Lindbergh: the board's `eeprom.bin` and `sram.bin` and a player's
    // cards, as Linux Loader is told to name them, and a TeknoParrot game's
    // layer over its folder, `game/` (standalone_lindbergh.cpp).
    if (std::strcmp(e.core, "linuxloader") == 0) return lindberghSaves(saveDir);
    // Windows arcade boards: this person's layers over the game's folder and
    // the Windows setup (standalone_windows.cpp).
    if (std::strcmp(e.core, "windowsarcadeloader") == 0) return windowsSaves(saveDir);
    // Pinball: what VPX and PinMAME write into the table's folder, under
    // the same paths (standalone_vpx.cpp).
    if (std::strcmp(e.core, "vpinball") == 0) return vpxSaveRoot(saveDir);
    return {};
}

bool hasPictureLevels(const Emulator& e, const std::string& romPath) {
    if (std::strcmp(e.core, "windowsarcadeloader") != 0) return true;
    return !arcadematch::windowsGame(arcadematch::windowsGameId(romPath)).options.empty();
}

bool turnsArcadePads(const Emulator& e, const std::string& romPath) {
    if (std::strcmp(e.core, "windowsarcadeloader") != 0) return false;
    const arcadematch::WindowsGame game =
        arcadematch::windowsGame(arcadematch::windowsGameId(romPath));
    return game.known && !game.ownPadLayout;
}

std::string aloneSave(const Emulator& e, const std::string& romPath) {
    if (std::strcmp(e.core, "xemu-chihiro") == 0) return chihiroAloneSave(e, romPath);
    return {};
}

std::string saveProfile(const Emulator& e) {
    if (std::strcmp(e.core, "eden") == 0) return edenProfileFolder(e);
    return {};
}

bool beforeStart(const Emulator& e, const std::string& entryPath, const std::string& saveDir,
                 const std::string& player, const std::string& note,
                 const std::string& platformSlug, std::string* err) {
    // The note first, in the person's folder: from here until the save is
    // zipped, the emulator writes there and nothing has been sent.
    if (e.notesPlaying && !writePlayingNote(saveDir, note)) {
        *err = "could not mark " + saveDir + " as playing";
        return false;
    }
    if (std::strcmp(e.core, "xenia") == 0)
        return xeniaBeforeStart(entryPath, saveDir, player, x360profile::kXuid, err);
    if (std::strcmp(e.core, "xenia-kinect") == 0)
        return kinectBeforeStart(entryPath, saveDir, player, err);
    if (std::strcmp(e.core, "windowsarcadeloader") == 0)
        return windowsBeforeStart(e, entryPath, saveDir, err);
    if (std::strcmp(e.core, "linuxloader") == 0)
        return lindberghBeforeStart(e, entryPath, saveDir, platformSlug, err);
    if (std::strcmp(e.core, "shadps4") == 0) shadps4KeepSaves(saveDir);
    if (std::strcmp(e.core, "vpinball") == 0) return vpxBeforeStart(entryPath, saveDir, note, err);
    if (std::strcmp(e.core, "xemu") != 0) return true;
    return xemuBeforeStart(e, entryPath, saveDir, note, err);
}

void mendSaves(const Emulator& e, const std::string& saveDir) {
    if (std::strcmp(e.core, "shadps4") != 0) return;
    shadps4MendSaves(saveDir);
    shadps4KeepSaves(saveDir);
}

bool afterEnd(const Emulator& e, const std::string& entryPath, const std::string& saveDir,
              std::string* err) {
    mendSaves(e, saveDir);
    if (std::strcmp(e.core, "windowsarcadeloader") == 0) windowsAfterEnd(e, entryPath, saveDir);
    if (std::strcmp(e.core, "linuxloader") == 0) unmountGame(e);
    if (std::strcmp(e.core, "vpinball") == 0) return vpxAfterEnd(entryPath, saveDir, err);
    if (std::strcmp(e.core, "xemu") != 0) return true;
    return xemuAfterEnd(e, entryPath, saveDir, err);
}

// The note in the person's folder goes, whichever wrote it: beforeStart
// (`notesPlaying`), or another person's start that brought this person's
// saves out of a game's folder for them (App::recoverDriveSaves). Nothing else
// is ever there, and one that is not there costs nothing.
void finished(const Emulator&, const std::string& saveDir) {
    removePlayingNote(saveDir);
}

std::string playingNote(const std::string& folder) {
    return readFile(folder + "/" + kPlayingNote);
}

bool hasPlayingNote(const std::string& folder) {
    return isFile(folder + "/" + kPlayingNote);
}

bool writePlayingNote(const std::string& folder, const std::string& note) {
    return writeFile(folder + "/" + kPlayingNote, note);
}

void removePlayingNote(const std::string& folder) {
    ::unlink((folder + "/" + kPlayingNote).c_str());
}

bool Run::start(const Emulator& e, const std::string& romPath, const std::string& entryPath,
                const std::string& saveDir, quality::Level level, bool guns, std::string* err) {
    emu_ = &e;
    ended_ = End::None;
    program_ = -1;
    stopAtMs_ = 0;
    failedLoad_ = false;
    oldKeys_ = false;
    noLicence_ = false;
    froze_ = false;
    readyLine_ = std::strcmp(e.core, "vpinball") == 0 ? "Startup done" : nullptr;
    ready_ = readyLine_ == nullptr;
    frozen_ = false;
    frozenPids_.clear();
    sawGameTitle_ = false;
    titleCheckMs_ = 0;
    errorCheckMs_ = 0;
    logCheckMs_ = 0;
    if (qmpFd_ >= 0) ::close(qmpFd_);
    qmpFd_ = -1;
    qmpCheckMs_ = 0;
    xboxTitle_ = 0;
    const std::string dir = home(e);
    // A fresh log each start, so a failure from the last game is not read as
    // this one's.
    const std::string out = storage::logsDir() + "/" + e.core + ".log";
    logPath_ = e.log ? (e.cacheInGame ? entryPath : dir) + "/" + e.log : out;
    storage::makeDirs(logPath_.substr(0, logPath_.find_last_of('/')));
    ::unlink(logPath_.c_str());
    logRead_ = 0;
    saveDir_ = saveDir;
    keptMs_ = 0;
    closeShadps4();

    // A FLATPAK'S SANDBOX SEES THREE THINGS OF OURS: the emulator's own home,
    // this person's save folder for this game, and the folder the game is in,
    // read-only. Nothing else of the console's and nobody else's saves. The
    // game may be on an external drive, which is why its folder is named per
    // launch rather than granted once. A program in the image sees all of it
    // and only loses the network (below).
    std::string gameDir = romPath;
    if (const size_t slash = gameDir.find_last_of('/'); slash != std::string::npos)
        gameDir.erase(slash);
    storage::makeDirs(storage::logsDir());
    // ITS OWN LOG, LINKED BESIDE WHAT IT PRINTS: the diagnostic report
    // (system_files/usr/libexec/cabinetos-report) reads logs/*.log, and an
    // emulator's own log is elsewhere, in the game's folder for RPCS3 and a
    // .txt for Eden and Cemu.
    if (e.log) {
        const std::string link = storage::logsDir() + "/" + e.core + ".own.log";
        ::unlink(link.c_str());
        if (::symlink(logPath_.c_str(), link.c_str()) != 0)
            std::fprintf(stderr, "[standalone] could not link %s: %s\n", link.c_str(),
                         std::strerror(errno));
    }

    // A PROGRAM IN THE IMAGE has no `flatpak run` to carry its settings, so
    // `env` does, and then becomes it, under bwrap: the emulator is bwrap's
    // child, found as a Flatpak's is. Its settings are in its home
    // (XDG_CONFIG_HOME); what it builds per game goes in the game's folder
    // (XDG_CACHE_HOME, when `cacheInGame`), which is how a removed game takes
    // its cache with it. It has no network (noNetwork).
    if (e.binary) {
        // THE GRAPHICS DRIVER'S MEMORY STAYS SHARED, where the console's own
        // is, even though RPCS3's cache moves into the game's folder: Mesa
        // would otherwise follow XDG_CACHE_HOME there too. The first thing
        // RPCS3 does on every start is build its shader interpreter's
        // pipelines, which are the same for every game: 3 min 25 s on the
        // A9 the first time (Super Stardust HD, 2026-09-28), all 24 threads.
        // Shared, that is paid once per console (and again when an update
        // brings a new Mesa), not once per game. Mesa caps the folder (1 GB,
        // its default) and ages out the oldest itself. MMagTech, 2026-09-28.
        const char* xdgCache = std::getenv("XDG_CACHE_HOME");
        const char* userHome = std::getenv("HOME");
        const std::string mesaCache = xdgCache && *xdgCache
                                          ? std::string(xdgCache)
                                          : std::string(userHome ? userHome : "") + "/.cache";
        std::vector<std::string> full = noNetwork();
        full.insert(full.end(), {
            "env",
            "XDG_CONFIG_HOME=" + dir,
            "XDG_CACHE_HOME=" + (e.cacheInGame ? entryPath : dir),
            // Mesa adds mesa_shader_cache/ itself (util/disk_cache_os.c).
            "MESA_SHADER_CACHE_DIR=" + mesaCache,
            // gamescope's Xwayland, as for Eden below.
            "QT_QPA_PLATFORM=xcb",
            "SDL_JOYSTICK_HIDAPI=0",
            binaryOf(e),
        });
        if (std::strcmp(e.core, "xenia") == 0) {
            xeniaArgs(full, dir, saveDir, logPath_, level, romPath);
        } else if (std::strcmp(e.core, "xenia-kinect") == 0) {
            kinectArgs(full, dir, logPath_, level, romPath);
        } else if (std::strcmp(e.core, "cemu") == 0) {
            cemuArgs(full, dir, romPath);
        } else if (std::strcmp(e.core, "vita3k") == 0) {
            vita3kArgs(full, e, dir, romPath);
        } else if (std::strcmp(e.core, "shadps4") == 0) {
            shadps4Args(full, e, dir);
            shadps4_.assign(full.begin(), std::find(full.begin(), full.end(), binaryOf(e)) + 1);
            shadps4Out_ = out;
        } else if (std::strcmp(e.core, "sm2emu") == 0) {
            sm2emuArgs(full, dir, saveDir, romPath);
        } else if (std::strcmp(e.core, "supermodel") == 0) {
            supermodelArgs(full, e, dir, romPath);
        } else if (std::strcmp(e.core, "xemu-chihiro") == 0) {
            chihiroArgs(full, saveDir, romPath);
        } else if (std::strcmp(e.core, "linuxloader") == 0) {
            lindberghArgs(full, e, romPath, entryPath);
        } else if (std::strcmp(e.core, "windowsarcadeloader") == 0) {
            windowsArgs(full, e, romPath, entryPath, saveDir);
        } else if (std::strcmp(e.core, "vpinball") == 0) {
            vpxArgs(full, dir, romPath);
        } else {
            rpcs3Args(full, e, romPath, guns);   // the one program in the image left
        }
        root_ = shadps4_.empty() ? proc::spawn(full, out) : spawnShadps4(full, out, &control_);
        if (root_ <= 0) {
            *err = "could not start " + binaryOf(e);
            root_ = -1;
            return false;
        }
        startMs_ = nowMs();
        std::fprintf(stderr, "[standalone] started %s (pid %d) on %s\n", e.program, root_,
                     romPath.c_str());
        return true;
    }

    if (std::strcmp(e.core, "xemu") == 0) return startXemu(e, romPath, dir, gameDir, out, err);

    const std::vector<std::string> args = {
        "flatpak", "run",
        "--unshare=network",
        "--cwd=" + dir,
        "--filesystem=" + dir,
        "--filesystem=" + saveDir,
        "--filesystem=" + gameDir + ":ro",
        // gamescope's Xwayland. Eden also offers Wayland, and there it puts up
        // a warning box first; the console runs on X11 anyway (lessons,
        // "THE CONSOLE RUNS ON X11").
        "--env=QT_QPA_PLATFORM=xcb",
        // Its SDL keeps its hands off the real pads' HID devices. It is given
        // virtual controllers instead (vpad.h), and two programs driving one
        // Switch or PlayStation pad's HID protocol at once fight over it.
        "--env=SDL_JOYSTICK_HIDAPI=0",
        std::string("--command=") + e.program,
        e.flatpak,
        "-f", "-g", romPath,
    };
    root_ = proc::spawn(args, out);
    if (root_ <= 0) {
        *err = "could not start flatpak";
        root_ = -1;
        return false;
    }
    startMs_ = nowMs();
    std::fprintf(stderr, "[standalone] started %s (pid %d) on %s\n", e.flatpak, root_,
                 romPath.c_str());
    return true;
}

// The emulator itself, below what was started. A program in the image is
// bwrap's one child, whatever it calls itself (Cemu names its main thread
// "cemu"); a Flatpak's is found by its name, and so is one in a process space
// of its own (`ownPidSpace`), where bwrap's child is that space's first
// process and the emulator is below it.
int Run::findProgram() const {
    return proc::findDescendant(root_,
                                emu_->binary && !emu_->ownPidSpace ? "" : emu_->program);
}

void Run::freeze() {
    if (!active() || frozen_ || stopping()) return;
    if (program_ <= 0) program_ = findProgram();
    if (program_ <= 0) return;
    if (shadps4GameRuns() && tellShadps4("PAUSE\n")) {
        shadps4Paused_ = true;
    } else if (emu_->ownPidSpace) {
        // EVERY PROCESS OF ITS SANDBOX (`ownPidSpace`): the game, Wine's
        // server and services, the launcher. The same ones are carried on
        // by thaw, whatever has started since.
        frozenPids_ = proc::descendants(root_);
        for (const int pid : frozenPids_) ::kill(pid, SIGSTOP);
    } else if (emu_->gameIsChild) {
        // A GAME THE EMULATOR STARTS AS A CHILD (`gameIsChild`) stops with it:
        // the whole process group, which the sandbox, the emulator and the
        // game share (proc::spawn).
        ::kill(-root_, SIGSTOP);
    } else {
        ::kill(program_, SIGSTOP);
    }
    frozen_ = true;
    std::fprintf(stderr, "[standalone] %s frozen\n", emu_->program);
}

void Run::thaw() {
    if (!frozen_) return;
    if (shadps4Paused_) {
        tellShadps4("RESUME\n");
        shadps4Paused_ = false;
    } else if (emu_->ownPidSpace) {
        for (const int pid : frozenPids_) ::kill(pid, SIGCONT);
        frozenPids_.clear();
    } else if (emu_->gameIsChild) {
        ::kill(-root_, SIGCONT);
    } else if (program_ > 0) {
        ::kill(program_, SIGCONT);
    }
    frozen_ = false;
    std::fprintf(stderr, "[standalone] %s thawed\n", emu_->program);
}

void Run::stop() {
    if (!active() || stopping()) return;
    thaw();
    stopAtMs_ = nowMs();
    if (program_ <= 0) program_ = findProgram();
    if (program_ > 0 && emu_->quitsOnGuide) {
        // ITS OWN QUIT, on player 1's Guide (`quitsOnGuide`), held until it
        // has gone: it reads the button once a frame, and a press let go in
        // the same frame is never seen. Let go with the controllers
        // (vpad::close, finishStandalone).
        cab::vpad::button(0, SDL_GAMEPAD_BUTTON_GUIDE, true);
        std::fprintf(stderr, "[standalone] pressed Guide on player 1's controller to close %s "
                     "(pid %d)\n", emu_->program, program_);
    } else if (program_ > 0 && emu_->closesByWindow && gTitles.closeWindowsOf(program_) > 0) {
        std::fprintf(stderr, "[standalone] asked %s's window (pid %d) to close\n",
                     emu_->program, program_);
    } else if (program_ > 0) {
        ::kill(program_, SIGTERM);
        std::fprintf(stderr, "[standalone] asked %s (pid %d) to close\n", emu_->program,
                     program_);
    } else {
        // Not up yet, so there is nothing that would close politely.
        std::fprintf(stderr, "[standalone] %s is not up yet; stopping the sandbox\n",
                     emu_->program);
        kill9();
    }
}

void Run::kill9() {
    if (program_ <= 0) program_ = findProgram();
    if (program_ > 0) ::kill(program_, SIGKILL);
    ::kill(root_, SIGKILL);
    // And whatever it started: RPCS3 shows a fatal error as a second RPCS3
    // (`--error`), in the session spawn gave it, which would otherwise stay
    // on the television.
    if (emu_->binary) ::kill(-root_, SIGKILL);
}

void Run::readLog(bool watchLoad) {
    if (FILE* f = std::fopen(logPath_.c_str(), "r")) {
        std::fseek(f, logRead_, SEEK_SET);
        char line[1024];
        while (std::fgets(line, sizeof line, f)) {
            if (!ready_ && std::strstr(line, readyLine_)) {
                std::fprintf(stderr, "[standalone] %s is ready\n", emu_->program);
                ready_ = true;
            }
            if (watchLoad && ((emu_->loadFailed[0] && std::strstr(line, emu_->loadFailed[0])) ||
                              (emu_->loadFailed[1] && std::strstr(line, emu_->loadFailed[1])))) {
                std::fprintf(stderr, "[standalone] %s could not load the game: %s",
                             emu_->program, line);
                failedLoad_ = true;
                for (const char* k : emu_->keysTooOld)
                    if (k && std::strstr(line, k)) oldKeys_ = true;
                if (emu_->noLicence && std::strstr(line, emu_->noLicence)) noLicence_ = true;
                break;
            }
            if (emu_->froze && std::strstr(line, emu_->froze)) {
                std::fprintf(stderr, "[standalone] %s froze: %s", emu_->program, line);
                froze_ = true;
                break;
            }
        }
        logRead_ = std::ftell(f);
        std::fclose(f);
    }
}

bool Run::poll() {
    if (!active()) return false;

    int status = 0;
    const pid_t got = waitpid(root_, &status, WNOHANG);
    if (got == root_) {
        const int64_t ran = nowMs() - startMs_;
        // Anything it left behind, its error box included (kill9).
        if (emu_->binary) ::kill(-root_, SIGKILL);
        // A LOAD THAT FAILED AND CLOSED BY ITSELF, exit 0 (shadPS4), said why
        // in the last lines, which the look below never got to.
        if (!stopping() && !failedLoad_ && ran < kLoadWatchMs) readLog(true);
        if (failedLoad_ && oldKeys_) {
            ended_ = End::KeysTooOld;
        } else if (failedLoad_ && noLicence_) {
            ended_ = End::NoLicence;
        } else if (std::strcmp(emu_->core, "xenia-kinect") == 0 && WIFEXITED(status) &&
                   kinectEnd(WEXITSTATUS(status), &ended_)) {
            // Its own word for a system update it could not install.
        } else if (froze_) {
            ended_ = End::Crashed;
        } else if (failedLoad_) {
            ended_ = End::CouldNotLoad;
        } else if (stopping()) {
            ended_ = End::Asked;
        } else if (emu_->neverQuits) {
            // NOBODY ASKED, AND ITS GAMES NEVER QUIT (`neverQuits`): in the
            // first minute it could not be started, after it it crashed.
            ended_ = ran < kLoadWatchMs ? End::CouldNotLoad : End::Crashed;
        } else if (WIFEXITED(status) && WEXITSTATUS(status) == 0) {
            ended_ = End::Quit;
        } else {
            ended_ = End::Crashed;
        }
        std::fprintf(stderr, "[standalone] %s ended after %.1f s (%s %d)\n", emu_->program,
                     ran / 1000.0, WIFEXITED(status) ? "exit" : "signal",
                     WIFEXITED(status) ? WEXITSTATUS(status) : WTERMSIG(status));
        root_ = -1;
        program_ = -1;
        stopAtMs_ = 0;
        frozen_ = false;
        frozenPids_.clear();
        gTitles.close();
        if (qmpFd_ >= 0) ::close(qmpFd_);
        qmpFd_ = -1;
        closeShadps4();
        return false;
    }

    const int64_t now = nowMs();
    // EACH SAVE THE GAME HAS CLOSED, kept as it is every five seconds, so one
    // it is later cut off writing goes back to how it last was.
    if (std::strcmp(emu_->core, "shadps4") == 0 && !frozen_ && now - keptMs_ >= 5000) {
        keptMs_ = now;
        detail::shadps4KeepSaves(saveDir_);
    }
    if (control_ >= 0 && !frozen_ && !stopping() && now - nextCheckMs_ >= 250) {
        nextCheckMs_ = now;
        if (startShadps4Next()) return true;
    }
    if (program_ <= 0 && now - startMs_ > 200) {
        program_ = findProgram();
        if (program_ > 0)
            std::fprintf(stderr, "[standalone] %s is pid %d\n", emu_->program, program_);
    }
    const bool watchLoad = !failedLoad_ && now - startMs_ < kLoadWatchMs;

    if (stopping() && now - stopAtMs_ > kStopGraceMs) {
        std::fprintf(stderr, "[standalone] %s did not close in %lld s; forcing it\n",
                     emu_->program, static_cast<long long>(kStopGraceMs / 1000));
        kill9();
        stopAtMs_ = now;   // and again after another grace, should even that not take
    }

    // A LOAD THAT FAILED is an error box nobody can close, so the emulator's
    // log is read, as it grows, for its words for that in the first minute,
    // and the console closes it instead. Errors are written at once, unlike
    // the rest of the log.
    //
    // AND ONE THAT FROZE, for as long as the game runs (`froze`): RPCS3 holds
    // the last picture with its window up and waits for somebody to close it,
    // which is a crash to the person holding the controller. Read twice a
    // second, only what was added since the last read.
    const bool watchFreeze = emu_->froze && !froze_ && now - logCheckMs_ >= 500;
    // AND THE LINE THAT SAYS IT IS READY (ready()), five times a second.
    const bool watchReady = !ready_ && now - logCheckMs_ >= 200;
    if (!stopping() && (watchLoad || watchFreeze || watchReady)) {
        logCheckMs_ = now;
        readLog(watchLoad);
        // Not asked to close: its error box is modal and holds the close
        // back (measured on Contra, which waited out the whole grace), and a
        // game that never started has nothing to write.
        if (failedLoad_ || froze_) {
            stopAtMs_ = now;
            kill9();
        }
    }

    // ITS OWN ERROR BOX for a game it could not open (`errorBox`), which only
    // some of its failures put in the log. Twice a second, in the same first
    // minute.
    if (!stopping() && watchLoad && emu_->errorBox && program_ > 0 &&
        now - errorCheckMs_ >= 500) {
        errorCheckMs_ = now;
        if (gTitles.hasWindowTitled(program_, emu_->errorBox)) {
            std::fprintf(stderr, "[standalone] %s could not open the game: its \"%s\" box is up\n",
                         emu_->program, emu_->errorBox);
            failedLoad_ = true;
            stopAtMs_ = now;
            kill9();
        }
    }

    // THE XBOX'S DASHBOARD (watchesDashboard): the game quit, or never ran.
    watchDashboard(now);

    // A GAME THAT STOPPED, by itself or through the emulator's own exit
    // shortcut, leaves the emulator's window up: its title loses the game.
    // Twice a second is plenty, and a frozen emulator's title does not move.
    if (!stopping() && !frozen_ && emu_->titlePrefix && now - titleCheckMs_ >= 500) {
        titleCheckMs_ = now;
        const int parts = gTitles.parts(emu_->titlePrefix);
        if (parts >= emu_->titleParts) {
            sawGameTitle_ = true;
        } else if (sawGameTitle_ && parts > 0) {
            std::fprintf(stderr, "[standalone] emulation stopped; closing %s\n",
                         emu_->program);
            stop();
        }
    }
    return true;
}

}  // namespace cab::standalone
