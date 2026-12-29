// Sega Lindbergh, and the TeknoParrot games of other boards, through Linux
// Loader in the image: its settings and its controls written whole in this
// person's folder for the game before every start (prepareLindbergh), a
// TeknoParrot game's folder under this person's layer (lindberghBeforeStart),
// and its command line and sandbox (lindberghArgs).

#include "standalone_internal.h"

#include "arcadematch.h"
#include "fileio.h"
#include "proc.h"
#include "quality.h"
#include "storage.h"
#include "vgun.h"
#include "vpad.h"

#include <linux/input.h>
#include <sys/stat.h>

#include <cstdio>
#include <map>
#include <string>
#include <vector>

namespace cab::standalone::detail {

// --- Sega Lindbergh (Linux Loader) ----------------------------------------------
//
// Decided with MMagTech 2026-11-26 (#620, "Sega Lindbergh: The House of the
// Dead 4 and more with Linux Loader"; docs/decisions/
// 2026-11-26-lindbergh-in-linux-loader.md): Linux Loader v3.0.15, its own
// AppImage unpacked into the image with every library the image has taken
// out, its own Mesa among them, so the image's 32-bit Mesa draws
// (build_files/install-linuxloader.sh), drawing with OpenGL as measured, never
// patched, and run with no network like every emulator (Run::start's sandbox),
// none of its network settings on besides. No save states, as for every
// program of its own. No free play, Test and Service off, region Export, as
// every arcade game here. Its light-gun games play while a gun is plugged in
// (arcadematch.h), each gun on its player's virtual controller (below).
//
// HOW IT RUNS A GAME. The loader is given the folder holding the game's
// program (`-g`) and the program's own name (lindberghArgs), and starts it
// through the shell as a child of its own, with its library loaded into it,
// which plays the board around the game. So a pause, a quit and a
// kill reach the game only through the loader's whole process group
// (standalone.h, `gameIsChild`), and the quit is the loader's own (below).
//
// WHERE THINGS ARE. The loader refuses a settings, controls or controller
// list whose path has a space (mainShared.c, hasSpaces), and a person's
// folder always has one (`1 - <name>`), so those three are written in its
// home, `run/` (`-c`, `-o`, `-d`), on the console's own storage, before every
// start and whole. NOT AT A FIXED PATH IN /var/tmp OR /tmp, which the loader
// takes for the game's own temporary files and turns into the game folder's
// `tmp/` (filesystemShared.c): a game folder put there could not open its
// own files (Hummer Extreme quit 4 s in, on the A9, 2026-11-26). The board's
// `eeprom.bin` (its settings, coin counts and later a gun's calibration) and
// `sram.bin` (scores and rankings), and a player's cards, go in `saves/` in
// this person's folder for the game (EEPROM_PATH, SRAM_PATH, ID_CARDFOLDER,
// CARDFILE_01 and 02, read whole, spaces and all), which travels to RomM in
// its arcade form (saveRoot; catalog::SaveForm::aloneAsItIs). The sandbox's
// /var/tmp is the run's own, where The House of the Dead 4 writes its empty
// `mwlogo`. The loader
// writes both of the board's files through stdio with no flush (eeprom.c,
// baseBoard.c), so only its own clean exit keeps the last write: hence the
// quit below, never SIGTERM, which it has no handler for.
//
// WHAT ELSE IT WRITES stays in the game's folder and goes with it when the
// cache evicts it (cache.h): the shaders it converts on a first start
// (`fs/compiledmesa`), a game's own files under `tmp/` where it redirects
// them, and Let's Go Jungle Special's empty `warning`.
//
// THE CONSOLE'S QUIT IS THE LOADER'S OWN: its ExitGame, bound here to the
// Guide button of player 1's virtual controller alone, which the console
// presses to close it (Run::stop). The loader then exits cleanly with the
// board's memory written (sdlQuit, exit 0; 0.3 s in the trial). A player's
// Guide never reaches a game (it opens the pause menu), so no press of
// theirs can end one, and Start with Back no longer does.
//
// EVERY KEY BELOW IS ONE THE LOADER READS at the pin (config.c,
// applyIniConfig; sdlInput.c's action names), asserted in
// build_files/install-linuxloader.sh against the program itself.

namespace {

struct Line {
    const char* section;
    const char* key;
    std::string value;
};

std::string quoted(const std::string& v) { return "\"" + v + "\""; }

// The settings file, whole: the loader's own defaults (its `--create
// config`) but for the values chosen for a console at home, the same for
// every game; no game gets a branch of its own.
std::vector<Line> settings(const std::string& saves, quality::Level level, bool lindbergh) {
    const int lines = quality::lindberghLines(level);
    return {
        // THE GAME'S OWN SHAPE at every level: the height by the level and
        // the width worked out by the loader from the game's own size, so a
        // 4:3 game stays 4:3 and Hummer its 5:3 (config.c, applyIniConfig);
        // the game's own size at Performance. Full screen, the render boost
        // drawing the 3D inside higher where the loader knows how.
        {"Display", "WIDTH", "AUTO"},
        {"Display", "HEIGHT", lines > 0 ? std::to_string(lines) : std::string("AUTO")},
        {"Display", "BOOST_RENDER_RES", "true"},
        {"Display", "FULLSCREEN", "true"},
        {"Display", "DISPLAY_INDEX", "0"},
        {"Display", "BORDER_ENABLED", "false"},
        {"Display", "WHITE_BORDER_PERCENTAGE", "2.0"},
        {"Display", "BLACK_BORDER_PERCENTAGE", "0.0"},
        {"Display", "KEEP_ASPECT_RATIO", "true"},
        {"Display", "SCALING_FILTER", "LINEAR"},
        {"Display", "HIDE_CURSOR", "true"},
        {"Display", "FPS_LIMITER_ENABLED", "true"},
        {"Display", "FPS_TARGET", "60.0"},
        {"Display", "FPS_OVERLAY_ENABLED", "false"},
        {"Display", "FPS_OVERLAY_POSITION", "0"},
        // SDL's controllers, the virtual ones (lindberghArgs), on Sega's
        // Lindbergh; on any other board evdev, the virtual guns and
        // controllers by their event nodes (evdevControls), which its code
        // reads alone.
        {"Input", "INPUT_MODE", lindbergh ? "1" : "2"},
        // THE CABINET as every arcade game here: Export, coins, the board's
        // own free-play setting left as it is; its boards played by the
        // loader where a game has one.
        {"Emulation", "REGION", "EX"},
        {"Emulation", "FREEPLAY", "none"},
        {"Emulation", "EMULATE_JVS", "true"},
        {"Emulation", "EMULATE_RIDEBOARD", "AUTO"},
        {"Emulation", "EMULATE_DRIVEBOARD", "AUTO"},
        {"Emulation", "EMULATE_MOTIONBOARD", "AUTO"},
        {"Emulation", "EMULATE_HW210_CARDREADER", "AUTO"},
        // The name the loader reads; its `--create` writes
        // EMULATE_ID_CARD_READER, which nothing reads.
        {"Emulation", "EMULATE_ID_CARDREADER", "AUTO"},
        {"Emulation", "EMULATE_TOUCHSCREEN", "AUTO"},
        // A PLAYER'S CARDS, this person's.
        {"Cards", "ID_CARDFILE_AUTOLOAD", "true"},
        {"Cards", "CARDFILE_01", quoted(saves + "/Card_01.crd")},
        {"Cards", "CARDFILE_02", quoted(saves + "/Card_02.crd")},
        {"Cards", "ID_CARDFOLDER", quoted(saves)},
        // THE BOARD'S MEMORY, this person's. The serial ports as the loader
        // has them: a board it does not play is one no console has.
        {"Paths", "JVS_PATH", quoted("/dev/ttyUSB0")},
        {"Paths", "SERIAL_1_PATH", quoted("/dev/ttyS0")},
        {"Paths", "SERIAL_2_PATH", quoted("/dev/ttyS1")},
        {"Paths", "SRAM_PATH", quoted(saves + "/sram.bin")},
        {"Paths", "EEPROM_PATH", quoted(saves + "/eeprom.bin")},
        {"Paths", "LIBCG_PATH", quoted("")},
        {"Graphics", "HUMMER_FLICKER_FIX", "false"},
        {"Graphics", "LGJ_RENDER_WITH_MESA", "true"},
        {"Graphics", "DISABLE_BUILTIN_FONT", "false"},
        {"Graphics", "DISABLE_BUILTIN_LOGOS", "false"},
        {"Cursor", "CUSTOM_CURSOR_ENABLED", "false"},
        {"Cursor", "CUSTOM_CURSOR", quoted("")},
        {"Cursor", "CUSTOM_CURSOR_WIDTH", "32"},
        {"Cursor", "CUSTOM_CURSOR_HEIGHT", "32"},
        {"Cursor", "TOUCH_CURSOR", quoted("")},
        {"Cursor", "TOUCH_CURSOR_WIDTH", "32"},
        {"Cursor", "TOUCH_CURSOR_HEIGHT", "32"},
        // OutRun 2 SP SDX's tower and drive board, which no console has:
        // only OutRun reads it.
        {"GameSpecific", "PRIMEVAL_HUNT_SCREEN_MODE", "2"},
        {"GameSpecific", "PRIMEVAL_HUNT_TEST_SCREEN_SINGLE", "true"},
        {"GameSpecific", "SKIP_OUTRUN_CABINET_CHECK", "true"},
        {"GameSpecific", "MJ4_ENABLED_ALL_THE_TIME", "false"},
        {"GameSpecific", "CPU_FREQ_GHZ", "0.0"},
        {"GameSpecific", "RAMBO_GUNS_SWITCH", "false"},
        {"GameSpecific", "HARLEY_ANALOG_REMAP", "false"},
        {"GameSpecific", "ID5_CHINESE_LANGUAGE", "false"},
        {"GameSpecific", "ID_STEERING_REDUCTION_PERCENTAGE", "0.0"},
        {"CrossHairs", "ENABLE_CROSSHAIRS", "false"},
        {"CrossHairs", "P1_CROSSHAIR_PATH", quoted("")},
        {"CrossHairs", "P2_CROSSHAIR_PATH", quoted("")},
        {"CrossHairs", "CUSTOM_CROSSHAIRS_WIDTH", "64"},
        {"CrossHairs", "CUSTOM_CROSSHAIRS_HEIGHT", "64"},
        {"CrossHairs", "GSEVO_CROSSHAIR_ALWAYS_ON", "false"},
        {"CrossHairs", "GSEVO_CROSSHAIR_ALWAYS_OFF", "false"},
        {"System", "DEBUG_MSGS", "false"},
        {"System", "LINDBERGH_COLOUR", "YELLOW"},
        // NO NETWORK OF ITS OWN: none of its patches for linked cabinets, which
        // Batocera turns off too (Harley-Davidson does not boot with them),
        // inside a sandbox with no network anyway; and no cabinet's address,
        // which only those patches read: empty, the loader's own default when
        // a key is missing (config.c), not the examples --create writes.
        {"Network", "ENABLE_NETWORK_PATCHES", "false"},
        {"Network", "NIC_NAME", quoted("")},
        {"Network", "ID_IP_SEAT_1", quoted("")},
        {"Network", "ID_IP_SEAT_2", quoted("")},
        {"Network", "OR2_IPADDRESS", quoted("")},
        {"Network", "OR2_NETMASK", quoted("")},
        {"Network", "IP_CAB1", quoted("")},
        {"Network", "IP_CAB2", quoted("")},
        {"Network", "IP_CAB3", quoted("")},
        {"Network", "IP_CAB4", quoted("")},
        {"Network", "2SPICY_IP_CAB1", quoted("")},
        {"Network", "2SPICY_IP_CAB2", quoted("")},
        {"Network", "SRTV_IPADDRESS", quoted("")},
    };
}

// A virtual controller as the loader records it: SDL's GUID with the name's
// checksum cleared (sdlInput.c, initSdlInput), so all four read the same and
// player 1 is the first, which the console makes first.
std::string loaderGuid(int player) {
    std::string g = cab::vpad::sdlGuid(player);
    if (g.size() >= 8) g.replace(4, 4, "0000");
    return g;
}

// Where the three files are written before every start.
std::string runDir(const Emulator& e) { return home(e) + "/run"; }

// The unpacked AppImage's root, from the program's path in it
// (`usr/bin/linuxloader`).
std::string loaderRoot(const Emulator& e) {
    std::string root = binaryOf(e);
    for (int up = 0; up < 3; ++up) root = root.substr(0, root.find_last_of('/'));
    return root;
}

}  // namespace

// --- What the library's owner gives: PhysX and FMOD (#840) ---------------------
//
// Libraries some of the loader's games load that only their makers may give
// out, NVIDIA's PhysX and Firelight's FMOD, which CabinetOS therefore never
// ships (docs/decisions/2026-12-13-linux-arcade-files-from-the-admin.md).
// The library's owner packs them into `linux-arcade-files.tar`
// (tools/windows-arcade-admin.sh, `linux-files`, which names the same
// libraries) and puts it in RomM's firmware for the TeknoParrot platform,
// where the firmware step of every start fetches it into bios/ as any BIOS
// (launch_routes.cpp, launchWorker). Unpacked once beside it, in
// `bios/linux-arcade-files/`, again only when it is another file, and that
// folder is on every game's library path (lindberghArgs). A game is known
// to need them by the libraries its program asks for (arcadematch.h,
// programNeeds), whatever the game, so one added later is checked as these
// were.
namespace {

std::string linuxFilesDir() { return storage::biosDir() + "/linux-arcade-files"; }

const char* const kLinuxFilesNote = "/.cabinetos-from";

// THE LIBRARIES THE OWNER'S FILE HOLDS, as the script packs them. A program
// asking for one of them, with no file in bios/, is told so on the page; one
// the file lacks is named in the log as any library that is nowhere.
const std::vector<std::string>& linuxFileNames() {
    static const std::vector<std::string> names = {
        "libPhysXLoader.so.1", "libPhysXCore.so", "libNxCooking.so", "libNxCharacter.so.1",
        "libfmod.so.7",        "libfmodstudio.so.7", "libfmod.so.10", "libfmodstudio.so.10"};
    return names;
}

// The owner's file unpacked in linuxFilesDir, from the file in bios/ now;
// nothing done when it is unpacked already, or when there is none.
void unpackLinuxFiles(const std::string& pack) {
    struct stat st;
    if (::stat(pack.c_str(), &st) != 0 || !S_ISREG(st.st_mode)) return;
    const std::string dir = linuxFilesDir();
    const std::string note =
        std::to_string(st.st_size) + " " + std::to_string(modifiedNs(pack)) + "\n";
    if (readFile(dir + kLinuxFilesNote) == note) return;
    removeTree(dir);
    storage::makeDirs(dir);
    const proc::Result r = proc::run({"tar", "-xf", pack, "-C", dir}, 120);
    if (!r.ok()) {
        std::fprintf(stderr, "[lindbergh] could not unpack %s: %s\n", pack.c_str(), r.err.c_str());
        return;
    }
    writeFile(dir + kLinuxFilesNote, note);
    std::fprintf(stderr, "[lindbergh] unpacked %s\n", pack.c_str());
}

// A library found nowhere the game's own loader looks, as the console sets it
// out (lindberghArgs) and the loader adds to it (mainShared.c,
// setEnvironmentVariables: the game's folder, `lib/` and `../lib`), nor
// where the system keeps its own.
bool foundNowhere(const std::string& name, const std::string& root, const std::string& gameDir) {
    for (const std::string& d :
         {root + "/usr/lib32", root + "/usr/lib64", linuxFilesDir(), gameDir, gameDir + "/lib",
          gameDir + "/../lib", std::string("/usr/lib"), std::string("/usr/lib64")})
        if (isFile(d + "/" + name)) return false;
    return true;
}

}  // namespace

// The controls file, whole: the loader's own layout for each kind of game
// (its `--create controls`: Driving, Flying, Digital, Shooting, Mahjong),
// the same for every game, with four changes. Coin on Back, as every arcade
// game here (the loader puts Service there). Test and Service on nothing.
// ExitGame on player 1's Guide alone, which only the console presses (above):
// not Escape, not Start with Back. And the card slot's Guide taken off, which
// a player's Guide never reaches. Each player is a virtual controller, by its
// GUID, so the loader asks nothing of the real pads and writes no controls
// file of its own into the game's folder.
//
// A LIGHT-GUN GAME'S GUNS (#575) are on each player's virtual controller, as
// the loader reads no gun of its own and one mouse (sdlInput.c): the aim on
// the right stick, where the console lays it onto the picture
// (App::gunsOnPads, lindberghGunPicture), read as a place, the middle of the
// stick the middle of the picture, with no dead zone (the loader's 8000 would
// hold an aim near the middle on the middle); the trigger on the south face
// button, the pump on the east, Reload, which the console also holds while
// the gun is aimed off the picture, as the loader does for its own mouse; the
// front right the gun's own button; the D-pad the pedals. Player 2's coin and
// Start on their controller too, in a light-gun game alone, as gun 2 presses
// them there. The loader puts each action on the game's own board inputs
// (remapPerGame: Let's Go Jungle's axes the other way round). The [Shooting]
// section is read by a light-gun game alone, and every one of those is
// played with a gun.
//
// EACH PLAYER'S START IS THEIR ACTION BUTTON TOO, the loader's ActionButton,
// the board's push 4 in a shooting game (sdlInput.c, initJvsMappings), player
// 2's in a light-gun game alone, as their Start is: Let's Go Jungle Special
// gives each player one, and The House of the Dead 4 Special one on the ride,
// read as player 1's, which a player mashes to break free. Start does nothing
// while a player is alive in an arcade game, and a game asks for Action only
// while one plays, so the two never clash. It is Sega's own design in Let's Go
// Jungle, whose lit Start is each seat's action button, and RetroBat's default
// (docs/decisions/2026-11-29-lindbergh-gun-start-is-action.md).
std::string lindberghControls(bool guns) {
    std::string t =
        "# Written by CabinetOS before every start (standalone_lindbergh.cpp).\n"
        "[Config]\n"
        "Steer_DeadZone = 500\n"
        "Gas_DeadZone = 500\n"
        "Brake_DeadZone = 500\n"
        "FLYING_X_DeadZone = 500\n"
        "FLYING_Y_DeadZone = 500\n"
        "Throttle_DeadZone = 500\n"
        "GunX_Centering = 1\n"
        "GunY_Centering = 1\n"
        "GunX_DeadZone = 0\n"
        "GunY_DeadZone = 0\n"
        "ShakeIncreaseRate = 1.0\n"
        "ShakeDecayRate = 0.95\n"
        "ShakeMinScreenFraction = 0.15\n"
        "CardInsert_Toggle = 1\n"
        "Card1Insert_Toggle = 1\n"
        "Card2Insert_Toggle = 1\n"
        "\n[ControllerGUIDs]\n";
    for (int p = 0; p < cab::vpad::kMaxPlayers; ++p)
        t += "P" + std::to_string(p + 1) + "_GUID = " + loaderGuid(p) + "\n";
    t +=
        "\n[Common]\n"
        "Test =\n"
        "ExitGame = GC0_BUTTON_GUIDE\n"
        "P1_Coin = KEY_5, GC0_BUTTON_BACK\n"
        "P2_Coin = KEY_6" + std::string(guns ? ", GC1_BUTTON_BACK" : "") + "\n"
        "P1_Start = KEY_1, JOY0_BUTTON_11, GC0_BUTTON_START\n"
        "P2_Start = KEY_2" + std::string(guns ? ", GC1_BUTTON_START" : "") + "\n"
        "P1_Service =\n"
        "\n[Digital]\n"
        "P1_Up = KEY_Up, GC0_BUTTON_DPUP, GC0_AXIS_LEFTY_NEGATIVE, JOY0_HAT0_UP, JOY0_AXIS_1_NEGATIVE\n"
        "P1_Down = KEY_Down, GC0_BUTTON_DPDOWN, GC0_AXIS_LEFTY_POSITIVE, JOY0_HAT0_DOWN, "
        "JOY0_AXIS_1_POSITIVE\n"
        "P1_Left = KEY_Left, GC0_BUTTON_DPLEFT, GC0_AXIS_LEFTX_NEGATIVE, JOY0_HAT0_LEFT, "
        "JOY0_AXIS_0_NEGATIVE\n"
        "P1_Right = KEY_Right, GC0_BUTTON_DPRIGHT, GC0_AXIS_LEFTX_POSITIVE, JOY0_HAT0_RIGHT, "
        "JOY0_AXIS_0_POSITIVE\n"
        "P1_Button1 = KEY_Q, GC0_BUTTON_A, JOY0_BUTTON_0\n"
        "P1_Button2 = KEY_W, GC0_BUTTON_B, JOY0_BUTTON_1\n"
        "P1_Button3 = KEY_E, GC0_BUTTON_X, JOY0_BUTTON_2\n"
        "P1_Card1Insert = KEY_F7, JOY0_BUTTON_11\n"
        "P2_Card2Insert = KEY_F8, JOY1_BUTTON_11\n"
        "\n[Driving]\n"
        "P1_Steer_Left = KEY_Left\n"
        "P1_Steer_Right = KEY_Right\n"
        "P1_Gas_Digital = KEY_Up\n"
        "P1_Brake_Digital = KEY_Down\n"
        "ViewChange = KEY_V, GC0_BUTTON_Y, JOY0_BUTTON_2\n"
        "Boost = KEY_Q, GC0_BUTTON_A, JOY0_BUTTON_0\n"
        "BoostRight = KEY_W, GC0_BUTTON_B, JOY0_BUTTON_1\n"
        "GearUp = KEY_A, GC0_BUTTON_RIGHTSHOULDER, JOY0_BUTTON_5\n"
        "GearDown = KEY_Z, GC0_BUTTON_LEFTSHOULDER, JOY0_BUTTON_4\n"
        "MusicChange = KEY_M, GC0_BUTTON_X, JOY0_BUTTON_3\n"
        "Up = KEY_I, GC0_BUTTON_DPUP, JOY0_HAT0_UP\n"
        "Down = KEY_K, GC0_BUTTON_DPDOWN, JOY0_HAT0_DOWN\n"
        "Left = KEY_J, GC0_BUTTON_DPLEFT, JOY0_HAT0_LEFT\n"
        "Right = KEY_L, GC0_BUTTON_DPRIGHT, JOY0_HAT0_RIGHT\n"
        "CardInsert = KEY_F7, JOY0_BUTTON_12\n"
        "P1_Steer = GC0_AXIS_LEFTX, JOY0_AXIS_0\n"
        "P1_Gas = GC0_AXIS_RIGHTTRIGGER, JOY0_AXIS_5\n"
        "P1_Brake = GC0_AXIS_LEFTTRIGGER, JOY0_AXIS_2\n"
        "\n[Flying]\n"
        "Flying_Left = KEY_Left\n"
        "Flying_Right = KEY_Right\n"
        "Flying_Up = KEY_Up\n"
        "Flying_Down = KEY_Down\n"
        "Throttle_Accelerate = KEY_A\n"
        "Throttle_Slowdown = KEY_Z\n"
        "GunTrigger = KEY_Q, GC0_BUTTON_A, JOY0_BUTTON_0\n"
        "MissileTrigger = KEY_W, GC0_BUTTON_B, JOY0_BUTTON_1\n"
        "ClimaxSwitch = KEY_E, GC0_BUTTON_Y, JOY0_BUTTON_4\n"
        "Flying_X = GC0_AXIS_LEFTX, JOY0_AXIS_0\n"
        "Flying_Y = GC0_AXIS_LEFTY, JOY0_AXIS_1\n"
        "Throttle = GC0_AXIS_RIGHTY_INVERTED, GC0_AXIS_RIGHTTRIGGER_POSITIVE_HALF, "
        "GC0_AXIS_LEFTTRIGGER_NEGATIVE_HALF, JOY0_AXIS_4_INVERTED, JOY0_AXIS_5_POSITIVE_HALF, "
        "JOY0_AXIS_4_NEGATIVE_HALF\n"
        // The light-gun games' guns (above); the mahjong panels' own, not
        // supported (arcadematch.h), as the loader writes them.
        "\n[Shooting]\n"
        "P1_GunX = GC0_AXIS_RIGHTX\n"
        "P1_GunY = GC0_AXIS_RIGHTY\n"
        "P1_Trigger = GC0_BUTTON_A, KEY_Q\n"
        "P1_Reload = GC0_BUTTON_B, KEY_W\n"
        "P1_GunButton = GC0_BUTTON_X, KEY_E\n"
        "P1_ActionButton = KEY_R, GC0_BUTTON_START\n"
        "P1_PedalLeft = GC0_BUTTON_DPLEFT, KEY_Left\n"
        "P1_PedalRight = GC0_BUTTON_DPRIGHT, KEY_Right\n"
        "P2_GunX = GC1_AXIS_RIGHTX\n"
        "P2_GunY = GC1_AXIS_RIGHTY\n"
        "P2_Trigger = GC1_BUTTON_A\n"
        "P2_Reload = GC1_BUTTON_B\n"
        "P2_GunButton = GC1_BUTTON_X\n" +
        std::string(guns ? "P2_ActionButton = GC1_BUTTON_START\n" : "") +
        "P2_PedalLeft = GC1_BUTTON_DPLEFT\n"
        "P2_PedalRight = GC1_BUTTON_DPRIGHT\n"
        "\n[Mahjong]\n"
        "ButtonA = KEY_Y\n"
        "ButtonB = KEY_U\n"
        "ButtonC = KEY_I\n"
        "ButtonD = KEY_O\n"
        "ButtonE = KEY_G\n"
        "ButtonF = KEY_H\n"
        "ButtonG = KEY_J\n"
        "ButtonH = KEY_K\n"
        "ButtonI = KEY_L\n"
        "ButtonJ = KEY_V\n"
        "ButtonK = KEY_B\n"
        "ButtonL = KEY_N\n"
        "ButtonM = KEY_M\n"
        "ButtonN = KEY_,\n"
        "ButtonChi = KEY_F1\n"
        "ButtonPon = KEY_F2\n"
        "ButtonKan = KEY_F3\n"
        "ButtonReach = KEY_F4\n"
        "ButtonAgari = KEY_F5\n"
        "ButtonCancel = KEY_F6\n"
        "CardInsert = KEY_F7\n";
    return t;
}

std::string lindberghSaves(const std::string& saveDir) { return saveDir + "/saves"; }

// WHERE THE LOADER DRAWS A GAME OF ITS OWN SIZE `nw` by `nh`, as a share of a
// screen `sw` by `sh`, for a gun on a stick (#575): the game drawn at `lines`
// (its own size at 0), its width worked out from its own shape as the loader
// works it (config.c, applyIniConfig: even, rounded up), full screen, its
// shape kept and centred (graphics/blitStretching.c). It reloads its mouse
// aimed off that picture, so a gun aimed off it holds Reload too.
GunPicture lindberghGunPictureOf(int nw, int nh, int lines, int sw, int sh) {
    GunPicture g;
    g.reloadsOff = true;
    if (nw <= 0 || nh <= 0 || sw <= 0 || sh <= 0) return g;
    const int h = lines > 0 ? lines : nh;
    const int w = lines > 0 ? ((lines * nw / nh) + 1) & ~1 : nw;
    const float game = static_cast<float>(w) / static_cast<float>(h);
    const float screen = static_cast<float>(sw) / static_cast<float>(sh);
    int dx = 0, dy = 0, dw = sw, dh = sh;
    if (screen > game) {
        dw = static_cast<int>(static_cast<float>(sh) * game);
        dx = (sw - dw) / 2;
    } else if (screen < game) {
        dh = static_cast<int>(static_cast<float>(sw) / game);
        dy = (sh - dh) / 2;
    }
    g.x = static_cast<float>(dx) / static_cast<float>(sw);
    g.y = static_cast<float>(dy) / static_cast<float>(sh);
    g.w = static_cast<float>(dw) / static_cast<float>(sw);
    g.h = static_cast<float>(dh) / static_cast<float>(sh);
    return g;
}

// The same for the game in `entryPath`, by its program's version and the
// size the loader's table gives it (arcadematch.h, linuxLoaderVersion), on
// this screen. A version with no size, which the catalogue never has, is
// taken as filling the screen.
GunPicture lindberghGunPicture(const std::string& entryPath, quality::Level level) {
    int nw = 0, nh = 0;
    uint32_t crc = 0;
    bool byFile = false;
    const std::string program = arcadematch::lindberghProgram(entryPath);
    if (program.empty() || !arcadematch::linuxLoaderVersion(program, &crc, &byFile) ||
        !arcadematch::lindberghSize(crc, &nw, &nh))
        std::fprintf(stderr, "[lindbergh] no size for %s; the gun aims at the whole screen\n",
                     program.c_str());
    int sw = 3840, sh = 2160;
    if (const SDL_DisplayMode* dm = SDL_GetCurrentDisplayMode(SDL_GetPrimaryDisplay());
        dm && dm->w > 0 && dm->h > 0) {
        sw = dm->w;
        sh = dm->h;
    }
    if (nw <= 0 || nh <= 0) {
        nw = sw;
        nh = sh;
    }
    return lindberghGunPictureOf(nw, nh, quality::lindberghLines(level), sw, sh);
}

bool lindberghBoard(const std::string& platformSlug) {
    return !arcadematch::isWindowsSlug(platformSlug);
}

// THE OTHER BOARDS' CONTROLS (#840): the loader's [EVDEV] names (evdevInput.c,
// arcadeInputs), each given its sources by the device's event node and the
// event's type and code (`/dev/input/event18:KEY:272`, `...:ABS:17:MIN` for an
// axis pushed to one end), the form every reader of the table in the loader
// takes: its shared one (evdevInput.c, inputTechName), Halo's own
// (g7Halo.c, evSource) and the Unity games' (unityInput.c), the last two no
// other. A switch takes several, any of which holds it; Halo reads only the
// first, so a gun's comes before its player's controller's. A device not open
// (no gun in a pad game, no second player) gives none.
//
// IN A LIGHT-GUN GAME each player's virtual gun (vgun.h, Batocera's layout),
// as the loader's Raw Thrills and Unity code reads a gun
// (its Raw Thrills input page, in the fork's docs): the aim on ANALOGUE_1 and 2
// (gun 2 on 3 and 4), the trigger on BUTTON_1, the pump on BUTTON_2, the
// front right on BUTTON_3 (Aliens Armageddon's grenade), the rear buttons on
// Start and Coin, the D-pad on the menu's directions. In any game each
// player's virtual controller too: its face buttons on BUTTON_1 to 4, Start,
// Back as Coin, the D-pad and the left stick both as the directions; in a
// game played without guns, player 1's left stick, right trigger and left
// trigger on ANALOGUE_1, 2 and 3 (the wheel, gas and brake of Raw Thrills'
// driving games).
//
// THE CONSOLE'S QUIT, as on Lindbergh: EXIT_GAME on player 1's Guide alone,
// which only the console presses (Run::stop).
std::string evdevControls(bool guns, const EvdevNodes& nodes) {
    std::map<std::string, std::vector<std::string>> in;
    const auto source = [](const std::string& node, const char* type, unsigned code,
                           const char* end = "") {
        return node + ":" + type + ":" + std::to_string(code) + end;
    };
    for (int n = 1; n <= 2; ++n) {
        const std::string p = "PLAYER_" + std::to_string(n) + "_";
        const std::string& gun = nodes.gun[n - 1];
        const std::string& pad = nodes.pad[n - 1];
        const auto gunKey = [&](const std::string& key, lightgun::Button b) {
            in[key].push_back(source(gun, "KEY", cab::vgun::code(b)));
        };
        const auto padKey = [&](const std::string& key, unsigned code) {
            in[key].push_back(source(pad, "KEY", code));
        };
        const auto padEnd = [&](const std::string& key, unsigned axis, const char* end) {
            in[key].push_back(source(pad, "ABS", axis, end));
        };
        if (guns && !gun.empty()) {
            in["ANALOGUE_" + std::to_string(2 * n - 1)].push_back(source(gun, "ABS", ABS_X));
            in["ANALOGUE_" + std::to_string(2 * n)].push_back(source(gun, "ABS", ABS_Y));
            gunKey(p + "BUTTON_1", lightgun::kTrigger);
            gunKey(p + "BUTTON_2", lightgun::kSecond);
            gunKey(p + "BUTTON_3", lightgun::kThird);
            gunKey(p + "BUTTON_START", lightgun::kStart);
            gunKey(p + "COIN", lightgun::kCoin);
            gunKey(p + "BUTTON_UP", lightgun::kUp);
            gunKey(p + "BUTTON_DOWN", lightgun::kDown);
            gunKey(p + "BUTTON_LEFT", lightgun::kLeft);
            gunKey(p + "BUTTON_RIGHT", lightgun::kRight);
        }
        if (pad.empty()) continue;
        padKey(p + "BUTTON_1", BTN_SOUTH);
        padKey(p + "BUTTON_2", BTN_EAST);
        padKey(p + "BUTTON_3", BTN_WEST);
        padKey(p + "BUTTON_4", BTN_NORTH);
        padKey(p + "BUTTON_START", BTN_START);
        padKey(p + "COIN", BTN_SELECT);
        padEnd(p + "BUTTON_UP", ABS_HAT0Y, ":MIN");
        padEnd(p + "BUTTON_DOWN", ABS_HAT0Y, ":MAX");
        padEnd(p + "BUTTON_LEFT", ABS_HAT0X, ":MIN");
        padEnd(p + "BUTTON_RIGHT", ABS_HAT0X, ":MAX");
        padEnd(p + "BUTTON_UP", ABS_Y, ":MIN");
        padEnd(p + "BUTTON_DOWN", ABS_Y, ":MAX");
        padEnd(p + "BUTTON_LEFT", ABS_X, ":MIN");
        padEnd(p + "BUTTON_RIGHT", ABS_X, ":MAX");
    }
    if (!guns && !nodes.pad[0].empty()) {
        in["ANALOGUE_1"].push_back(source(nodes.pad[0], "ABS", ABS_X));
        in["ANALOGUE_2"].push_back(source(nodes.pad[0], "ABS", ABS_RZ));
        in["ANALOGUE_3"].push_back(source(nodes.pad[0], "ABS", ABS_Z));
    }
    if (!nodes.pad[0].empty()) in["EXIT_GAME"].push_back(source(nodes.pad[0], "KEY", BTN_MODE));
    std::string t = "\n[EVDEV]\n";
    for (const auto& [key, sources] : in) {
        t += key + " = ";
        for (size_t i = 0; i < sources.size(); ++i) t += (i ? "," : "") + sources[i];
        t += "\n";
    }
    return t;
}

EvdevNodes evdevNodesOpen() {
    EvdevNodes nodes;
    for (int n = 0; n < 2; ++n) {
        nodes.pad[n] = cab::vpad::eventNode(n);
        nodes.gun[n] = cab::vgun::eventNode(n);
    }
    return nodes;
}

bool prepareLindbergh(const Emulator& e, const std::string& saveDir, int players,
                      quality::Level level, bool guns, bool lindbergh, std::string* err) {
    storage::makeDirs(lindberghSaves(saveDir));
    const std::string run = runDir(e);
    storage::makeDirs(run);
    if (run.find(' ') != std::string::npos)
        std::fprintf(stderr, "[lindbergh] %s has a space, which Linux Loader refuses\n",
                     run.c_str());
    // EACH PLAYER'S CONTROLLER, BY NAME, for the loader's SDL, which knows
    // none of the virtual ones by itself.
    std::string db;
    for (int p = 0; p < cab::vpad::kMaxPlayers; ++p) db += cab::vpad::sdlMapping(p) + "\n";
    std::string ini = "# Written by CabinetOS before every start (standalone_lindbergh.cpp).\n";
    const char* section = "";
    for (const Line& l : settings(lindberghSaves(saveDir), level, lindbergh)) {
        if (std::string(section) != l.section) {
            ini += std::string("\n[") + l.section + "]\n";
            section = l.section;
        }
        ini += std::string(l.key) + " = " + l.value + "\n";
    }
    if (!lindbergh) ini += evdevControls(guns, evdevNodesOpen());
    if (!writeFile(run + "/gamecontrollerdb.txt", db) || !writeFile(run + "/linuxloader.ini", ini) ||
        !writeFile(run + "/controls.ini", lindberghControls(guns))) {
        *err = "could not write Linux Loader's settings in " + run;
        return false;
    }
    const int lines = quality::lindberghLines(level);
    std::fprintf(stderr, "[lindbergh] settings for %d player(s) at %s, %s\n", players,
                 lines > 0 ? (std::to_string(lines) + " lines").c_str() : "the game's own size",
                 lindbergh ? "Sega's Lindbergh board" : "another board, controls by evdev");
    return true;
}

bool lindberghBeforeStart(const Emulator& e, const std::string& entryPath,
                          const std::string& saveDir, const std::string& platformSlug,
                          std::string* err) {
    unmountGame(e);
    if (lindberghBoard(platformSlug)) return true;
    return layGameFolder(e, entryPath, lindberghSaves(saveDir) + "/game",
                         saveDir + "/layers/game", err);
}

void lindberghArgs(std::vector<std::string>& full, const Emulator& e,
                   const std::string& romPath, const std::string& entryPath) {
    // THE SANDBOX'S OWN /var/tmp, before bwrap's "--".
    for (size_t i = 0; i < full.size(); ++i) {
        if (full[i] != "--") continue;
        full.insert(full.begin() + static_cast<long>(i), {"--tmpfs", "/var/tmp"});
        break;
    }
    const std::string root = loaderRoot(e);
    const std::string run = runDir(e);
    // As its AppImage's own start sets it (AppRun): where its library and
    // the rest of its own are, and its libraries before the image's; then
    // the 64-bit ones the image adds for its games
    // (build_files/install-linuxloader.sh) and the library owner's
    // (linuxFilesDir). ONLY THE VIRTUAL CONTROLLERS, as for every program:
    // its SDL sees no real pad.
    full.insert(full.end() - 1, "APP_IMG_ROOT=" + root);
    full.insert(full.end() - 1, "LD_LIBRARY_PATH=" + root + "/usr/lib32:" + root + "/usr/lib64:" +
                                    linuxFilesDir());
    // ITS GAMES' REAL-TIME THREADS AT NORMAL PRIORITY: the console's own
    // library, preloaded into the loader, which keeps it in every game's
    // preload list (normalpriority/normalpriority.c). "$LIB" is ld.so's, left
    // as it is: each program, 32- or 64-bit, loads its own half
    // (build_files/install-linuxloader.sh puts them in lib/ and lib64/).
    full.insert(full.end() - 1,
                "LD_PRELOAD=" + root + "/normalpriority/$LIB/libcabinetos-normal-priority.so");
    full.insert(full.end() - 1, "SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT=" + cab::vpad::sdlIds());
    // AND ITS SDL HEARS THEM WITHOUT ITS WINDOW HAVING THE FOCUS, as the
    // console's own does (startup.cpp): the console's window has it under the
    // pause menu, where Exit to Home presses the loader's quit, and SDL drops
    // a pad's presses for an unfocused window by default, so the quit went
    // unheard (on the A9, 2026-11-26).
    full.insert(full.end() - 1, "SDL_JOYSTICK_ALLOW_BACKGROUND_EVENTS=1");
    // THE FOLDER HOLDING THE PROGRAM, as it sits in the game's folder (the
    // top, or `elf/` and the like in a TeknoParrot copy), and for a
    // TeknoParrot game as this person's layer shows it (lindberghBeforeStart).
    const std::string game =
        mounted(gameMount(e)) ? underMount(e, romPath, entryPath) : romPath;
    full.insert(full.end(), {"-g", game.substr(0, game.find_last_of('/')), "-c",
                             run + "/linuxloader.ini", "-o", run + "/controls.ini", "-d",
                             run + "/gamecontrollerdb.txt"});
    // AND THE PROGRAM ITSELF, BY ITS BARE NAME, when the game is one: the one
    // the console chose by its fingerprint (arcadematch.h,
    // linuxLoaderVersion). Given only the folder, the loader takes the first
    // name of its own list there is a file of, script or not: Initial D
    // Arcade Stage 5's folder holds the cabinet's 751-byte start script
    // `drive.elf`, which comes before `id5.elf`, and the game went back to
    // Home at once (2026-12-14). A name with no slash after -g is the program
    // in that folder (mainShared.c, commandOnlyElf; asserted by
    // cores/arcade-sets.sh). A Unity game is its data folder, not a program,
    // and is left to the loader; the 64-bit loader it hands such a game, or a
    // g7 game, to reads no name (linuxloader64.c).
    struct stat st;
    if (::stat(romPath.c_str(), &st) == 0 && S_ISREG(st.st_mode))
        full.insert(full.end(), game.substr(game.find_last_of('/') + 1));
}

}  // namespace cab::standalone::detail

namespace cab::standalone {

LinuxFiles linuxArcadeFiles(const std::string& program, std::string* missing) {
    using namespace detail;
    const std::string pack = storage::biosDir() + "/linux-arcade-files.tar";
    unpackLinuxFiles(pack);
    std::vector<std::string> needs;
    if (!arcadematch::programNeeds(program, &needs)) return LinuxFiles::Ready;
    if (!isFile(pack))
        for (const std::string& need : needs)
            for (const std::string& n : linuxFileNames())
                if (need == n) {
                    *missing = n;
                    return LinuxFiles::NoFile;
                }
    // ANYTHING IT ASKS FOR THAT IS NOWHERE, the owner's file's or another,
    // said in the log only, a line a library, which a report then names.
    // The game is not stopped for it: a game can find a library in its own
    // ways, and one that cannot closes at its start.
    const Emulator* e = find("linuxloader");
    const std::string gameDir = program.substr(0, program.find_last_of('/'));
    for (const std::string& need : needs)
        if (e && foundNowhere(need, loaderRoot(*e), gameDir))
            std::fprintf(stderr, "[lindbergh] %s asks for %s, which is nowhere the console has\n",
                         program.c_str(), need.c_str());
    return LinuxFiles::Ready;
}

}  // namespace cab::standalone
