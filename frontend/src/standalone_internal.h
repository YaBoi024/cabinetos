// What the standalone emulators' files share: the helpers, defined in
// standalone.cpp, and each emulator's own entry points, defined in its file.
// Internal: only standalone.cpp, standalone_eden.cpp, standalone_rpcs3.cpp,
// standalone_xenia.cpp, standalone_kinect.cpp, standalone_cemu.cpp, standalone_xemu.cpp,
// standalone_vita3k.cpp, standalone_shadps4.cpp, standalone_sm2emu.cpp, standalone_supermodel.cpp,
// standalone_chihiro.cpp, standalone_lindbergh.cpp and standalone_windows.cpp
// include it, and the self-tests that read what those write,
// standalone_guns_test.cpp and standalone_settings_test.cpp.
// Moved out of standalone.cpp's anonymous namespace in the restructure (#398).

#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "arcadematch.h"
#include "lightgun.h"
#include "standalone.h"

namespace cab::standalone::detail {

// Where a game's folder records what was installed into it and deleted.
constexpr const char* kInstalledNote = ".cabinetos-installed";
// A line of that note, beside the packages': whatever PS3 unlock keys were
// among them are in the game's folder (installPackages). A note without it was
// written before the keys were kept (#748), and installedFile has each package
// small enough to be one fetched once more.
constexpr const char* kKeysKept = "unlock keys kept";
constexpr int64_t kKeyPackageMax = 1024 * 1024;
// The note a folder holds from the start of a game until its saves are sent
// (beforeStart): a game's folder for xemu and VPX, a person's for the others,
// and a person's for saves another person's start brought out of a game's
// folder for them (App::recoverDriveSaves). cache.cpp spells it out as well, to leave a
// game's folder holding one alone.
constexpr const char* kPlayingNote = ".cabinetos-playing";
// The Vita storage inside an installed Vita game's folder, which holds the
// game at ux0/app/<title ID> (standalone_vita3k.cpp; bootPath finds it).
constexpr const char* kVitaGameFs = "vita";
// RPCS3's one user, as it names the folder. The console's people are told
// apart by whose save folder `hdd0` is, not by PS3 users.
constexpr const char* kPs3User = "00000001";

// Defined in standalone.cpp, each with what it does and why.
std::string binaryOf(const Emulator& e);
std::vector<std::string> noNetwork();
std::vector<std::string> noNetworkInstall();
int64_t nowMs();
bool isDir(const std::string& p);
std::string readFile(const std::string& path);
bool writeFile(const std::string& path, const std::string& data);
bool writeDoneNote(const std::string& path, const std::string& note);
bool writeInstalledNote(const std::string& path, const std::string& note);
bool noteHas(const std::string& note, const std::string& line);
bool placeFile(const std::string& from, const std::string& to);
struct IniSet {
    const char* section;
    const char* key;
    const char* value;
};
std::string applyIni(const std::string& text, const std::vector<IniSet>& sets,
                     bool withDefaults = true);
bool isFile(const std::string& p);
bool removeTree(const std::string& path);
std::vector<std::string> listDir(const std::string& dir);
bool endsWithNoCase(const std::string& s, const char* suffix);
std::string yamlQuote(const std::string& v);
std::string tomlQuote(const std::string& v);
bool placeLink(const std::string& target, const std::string& link);
std::string arcadeSet(const std::string& romPath);

// Switch (standalone_eden.cpp).
bool prepareEden(const Emulator& e, const std::string& romPath, const std::string& saveDir,
                 const std::string& player,
                 int players, quality::Level level, bool* missingKeys, std::string* err);
std::string edenSaveRoot(const Emulator& e, const std::string& saveDir);
std::string edenProfileFolder(const Emulator& e);

// PlayStation 3 (standalone_rpcs3.cpp). With `guns`, its Move reads the
// virtual guns (vgun.h).
bool prepareRpcs3(const Emulator& e, const std::string& entryPath, const std::string& saveDir,
                  const std::string& player, const std::string& title, int players,
                  quality::Level level, bool guns, bool* missing, std::string* err);
// Its controls, each of `players` on their virtual controller, the rest none;
// `title` the game's name, by which a guitar's kind is picked.
std::string rpcs3Controls(int players, const std::string& title);
// Its settings' Input/Output lines, with the guns or without.
std::string rpcs3GunLines(bool guns);
// Run::start's arguments for RPCS3, as for xeniaArgs: with `guns`, before
// bwrap's "--", every input device it would take for a gun but the virtual
// guns made no mouse in its world (rpcs3HiddenMice); then the game.
void rpcs3Args(std::vector<std::string>& full, const Emulator& e, const std::string& romPath,
               bool guns);
// The udev database entries (`udevData`/c<major>:<minor>) of every input
// node under `sysInput` (/sys/class/input), event, mouse and joystick nodes
// alike, that udev marks a mouse, but the virtual guns' event nodes; and in
// `guns` the event nodes of the virtual guns, gun 1's first, where both are
// there.
std::vector<std::string> rpcs3HiddenMice(const std::string& sysInput, const std::string& udevData,
                                         std::vector<std::string>* guns);
bool installRpcs3(const Emulator& e, const std::string& entryPath,
                  const std::atomic<bool>& cancel, std::string* romPath, std::string* message);
bool rpcs3ReinstallIfGone(const std::string& entryPath, const std::vector<std::string>& listed);

// Xbox 360 (standalone_xenia.cpp).
std::string xeniaContent(const std::string& saveDir);
bool prepareXenia(const Emulator& e, const std::string& saveDir, std::string* err);
bool xeniaBeforeStart(const std::string& entryPath, const std::string& saveDir,
                      const std::string& player, const std::string& xuid, std::string* err);
// Run::start's arguments for Edge. `full` is Run::start's command so far, the
// environment entries ending with the program: every environment entry goes in
// before the program (full.end() - 1), and the game's path is last.
void xeniaArgs(std::vector<std::string>& full, const std::string& dir, const std::string& saveDir,
               const std::string& logPath, quality::Level level, const std::string& romPath);
// What both of Edge's builds are given, signed in as `xuid`, its content root
// `content`, with one's `own` settings; xeniaArgs is this with the ordinary
// build's.
void edgeArgs(std::vector<std::string>& full, const std::string& dir, const std::string& content,
              const std::string& logPath, quality::Level level, const std::string& romPath,
              const std::string& xuid, const std::vector<std::string>& own);

// Xbox 360 games that need a Kinect, in Edge's Kinect build
// (standalone_kinect.cpp).
bool prepareKinect(const Emulator& e, const std::string& saveDir, bool* missingUpdate,
                   std::string* err);
bool kinectBeforeStart(const std::string& entryPath, const std::string& saveDir,
                       const std::string& player, std::string* err);
void kinectArgs(std::vector<std::string>& full, const std::string& dir,
                const std::string& logPath, quality::Level level, const std::string& romPath);
// What an exit code of its own means; false for any other.
bool kinectEnd(int exitCode, Run::End* end);

// Wii U (standalone_cemu.cpp).
std::string cemuMlc(const std::string& saveDir);
bool prepareCemu(const Emulator& e, const std::string& saveDir, int players, std::string* err);
// Run::start's arguments for Cemu, as for xeniaArgs: the environment entries
// before the program, then `-g`, the game's path and `-f` after it.
void cemuArgs(std::vector<std::string>& full, const std::string& dir, const std::string& romPath);

// PlayStation Vita (standalone_vita3k.cpp).
std::string vita3kSaveRoot(const std::string& saveDir);
bool prepareVita3k(const Emulator& e, const std::string& entryPath, const std::string& saveDir,
                   const std::string& player, int players, quality::Level level, bool* missing,
                   std::string* err);
bool installVita3k(const Emulator& e, const std::string& entryPath,
                   const std::atomic<bool>& cancel, std::string* romPath, std::string* message);
// Run::start's arguments for Vita3K, as for xeniaArgs: the environment entries
// before the program, then the game, by its title ID, after it.
void vita3kArgs(std::vector<std::string>& full, const Emulator& e, const std::string& dir,
                const std::string& romPath);

// PlayStation 4 (standalone_shadps4.cpp).
std::string shadps4SaveRoot(const std::string& saveDir);
bool prepareShadps4(const Emulator& e, const std::string& entryPath, const std::string& romPath,
                    const std::string& saveDir, const std::string& player, std::string* err);
// The last whole copy of each of this person's saves of the game: made of
// every one closed and changed since (before a start, every few seconds as
// the game plays, and as it ends), and put back over one the game was cut
// off writing.
void shadps4KeepSaves(const std::string& saveDir);
void shadps4MendSaves(const std::string& saveDir);
// Run::start's arguments for shadPS4, as for xeniaArgs: the environment
// entries before the program, then the game, by its link in `play/`.
void shadps4Args(std::vector<std::string>& full, const Emulator& e, const std::string& dir);
// proc::spawn with shadPS4's stdin held in `control`, and told to begin.
int spawnShadps4(const std::vector<std::string>& full, const std::string& out, int* control);
// The arguments shadPS4 asks to be started again with, in what it printed;
// empty while it asks for nothing, or has not said them all.
std::vector<std::string> shadps4NextArgs(const std::string& printed);

// Sega Model 2 (standalone_sm2emu.cpp). With `guns`, its two guns are the
// virtual ones (vgun.h).
std::string sm2emuNvram(const std::string& saveDir);
bool prepareSm2emu(const Emulator& e, const std::string& saveDir, int players,
                   quality::Level level, bool guns, std::string* err);
// Its [lightgun] section's lines, with the guns or without.
std::string sm2emuGunLines(bool guns);
// Run::start's arguments for sm2-emu, as for xeniaArgs: the environment
// entries before the program, then its folders, the set and the game's zip.
void sm2emuArgs(std::vector<std::string>& full, const std::string& dir,
                const std::string& saveDir, const std::string& romPath);

// Sega Model 3 (standalone_supermodel.cpp). With `guns`, each player's gun
// on their virtual controller's right stick (Guns::Stick), and where it draws
// the game for that (supermodelGunPicture).
std::string supermodelNvram(const std::string& saveDir);
bool prepareSupermodel(const Emulator& e, const std::string& romPath, const std::string& saveDir,
                       int players, quality::Level level, bool guns, std::string* err);
GunPicture supermodelGunPicture(quality::Level level);
// The same in a window `w` by `h` pixels, in the screen's shape.
GunPicture supermodelGunPictureIn(int w, int h);
// Run::start's arguments for Supermodel, as for sm2emuArgs, and before them
// its working folder, bwrap's --chdir after "bwrap".
void supermodelArgs(std::vector<std::string>& full, const Emulator& e, const std::string& dir,
                    const std::string& romPath);

// Sega Chihiro (standalone_chihiro.cpp).
std::string chihiroData(const std::string& saveDir);
std::string chihiroSaves(const std::string& saveDir);
std::string chihiroAloneSave(const Emulator& e, const std::string& romPath);
bool prepareChihiro(const Emulator& e, const std::string& saveDir, int players,
                    quality::Level level, bool guns, bool* missing, std::string* err);
// Its settings, xemu.toml, whole, as prepareChihiro writes them in `saveDir`
// before every start, with the guns or without: each table once and each key
// once in it, which the fork holds to (--program-settings-test).
std::string chihiroSettings(const Emulator& e, const std::string& saveDir, quality::Level level,
                            bool guns);
// A gun's button as its settings number it, and the pointer it names player
// `n`'s gun by (the virtual gun's ids).
std::string gunButton(lightgun::Button b);
std::string chihiroGunIdentity(int n);
// Run::start's arguments for xemu-chihiro, as for xeniaArgs: the environment
// entries before the program, then its settings and the game.
void chihiroArgs(std::vector<std::string>& full, const std::string& saveDir,
                 const std::string& romPath);

// Sega Lindbergh, and the other boards Linux Loader plays
// (standalone_lindbergh.cpp).
std::string lindberghSaves(const std::string& saveDir);
// WHICH BOARD: Sega's Lindbergh for a game of RomM's `lindbergh` platform,
// read through SDL's controllers (INPUT_MODE 1); any other, a TeknoParrot
// game's (Raw Thrills, Unity and the rest, #840), through evdev (INPUT_MODE
// 2, evdevControls). The input mode follows the board, never the game.
bool lindberghBoard(const std::string& platformSlug);
bool prepareLindbergh(const Emulator& e, const std::string& saveDir, int players,
                      quality::Level level, bool guns, bool lindbergh, std::string* err);
// The [EVDEV] lines of a board other than Lindbergh, with the guns or
// without: each player's virtual gun and controller by their event nodes
// (`/dev/input/eventN`, empty for one not open), as every reader of the
// table in the loader takes them.
struct EvdevNodes {
    std::string pad[2], gun[2];
};
std::string evdevControls(bool guns, const EvdevNodes& nodes);
// The nodes of the virtual controllers and guns open now (vpad.h, vgun.h).
EvdevNodes evdevNodesOpen();
// With the guns, each on its player's stick (Guns::Stick): where the loader
// draws the game in `entryPath`, and the same for a game of its own size
// `nw` by `nh` drawn at `lines` on a screen `sw` by `sh`.
GunPicture lindberghGunPicture(const std::string& entryPath, quality::Level level);
GunPicture lindberghGunPictureOf(int nw, int nh, int lines, int sw, int sh);
// Its controls file, whole, with the guns or without.
std::string lindberghControls(bool guns);
// Run::start's arguments for Linux Loader, as for xeniaArgs: the sandbox's
// own /var/tmp before bwrap's "--", the environment entries before the
// program, then the folder holding the game's program (`romPath`), its
// three files and, when `romPath` is a program, its bare name.
void lindberghArgs(std::vector<std::string>& full, const Emulator& e, const std::string& romPath,
                   const std::string& entryPath);
// A TeknoParrot game's folder under this person's layer, `game/` in their
// save root, once their save is in place (a Lindbergh game writes only where
// its settings point); let go of once the game has gone.
bool lindberghBeforeStart(const Emulator& e, const std::string& entryPath,
                          const std::string& saveDir, const std::string& platformSlug,
                          std::string* err);

// Windows arcade boards (standalone_windows.cpp).
// THE GAME'S FOLDER UNDER A PERSON'S LAYER, for windowsarcadeloader and for
// Linux Loader's TeknoParrot games: where it is mounted in the program's
// home; whether something is mounted at a folder; the mount let go of; laid
// (`upper`, the person's layer, and `work`, fuse-overlayfs's own folder
// beside it); and a file of the game (`romPath`, under `entryPath`) as the
// mount shows it.
std::string gameMount(const Emulator& e);
bool mounted(const std::string& dir);
void unmountGame(const Emulator& e);
bool layGameFolder(const Emulator& e, const std::string& entryPath, const std::string& upper,
                   const std::string& work, std::string* err);
std::string underMount(const Emulator& e, const std::string& romPath,
                       const std::string& entryPath);
std::string windowsSaves(const std::string& saveDir);
bool prepareWindows(const Emulator& e, const std::string& romPath, const std::string& saveDir,
                    int players, quality::Level level, bool guns, std::string* err);
// The layer's lines for the light guns (`guns`) or none, under `input:` and
// under `env:`, for a screen `w` by `h`.
std::string windowsGunInput(bool guns);
std::string windowsGunEnv(bool guns, int w, int h);
// The console's settings layer for `game`, whole, as prepareWindows writes it
// before every start, at `level` and with the guns or without.
std::string windowsLayer(const Emulator& e, const arcadematch::WindowsGame& game,
                         quality::Level level, bool guns);
// The game's folder mounted under this person's layer, once their save is in
// place, and let go of once the game has gone.
bool windowsBeforeStart(const Emulator& e, const std::string& entryPath,
                        const std::string& saveDir, std::string* err);
void windowsAfterEnd(const Emulator& e, const std::string& entryPath,
                     const std::string& saveDir);
// Run::start's arguments for windowsarcadeloader, as for xeniaArgs: the
// sandbox's own process space and this person's layer over the Windows setup
// before bwrap's "--", the environment entries before the program, then
// `run`, the game's `.windowsloader` file (`romPath`, as the mount shows it),
// the loader's root and the console's layer.
void windowsArgs(std::vector<std::string>& full, const Emulator& e, const std::string& romPath,
                 const std::string& entryPath, const std::string& saveDir);

// Pinball tables (standalone_vpx.cpp).
bool prepareVpx(const Emulator& e, const std::string& romPath, int romId, int players,
                quality::Level level, std::string* err);
// The player's Score row for a table, kept on this console by RomM id in
// config/vpinball-score.json, or none (the rule decides).
std::optional<bool> vpxScoreChoice(int romId);
// This person's save for a table: `table/` in their folder, holding the
// table folder's own paths (`pinmame/nvram/`, `pinmame/cfg/`,
// `user/VPReg.ini`).
std::string vpxSaveRoot(const std::string& saveDir);
bool vpxBeforeStart(const std::string& entryPath, const std::string& saveDir,
                    const std::string& note, std::string* err);
bool vpxAfterEnd(const std::string& entryPath, const std::string& saveDir, std::string* err);
// Run::start's arguments for Visual Pinball X: the table's folder as bwrap's
// working folder, SDL's video driver before the program, then its home as
// its settings folder, both settings files and the table (`romPath`).
void vpxArgs(std::vector<std::string>& full, const std::string& dir, const std::string& romPath);

// Xbox (standalone_xemu.cpp).
bool prepareXemu(const Emulator& e, const std::string& entryPath, int players,
                 quality::Level level, bool* missing, std::string* err);
bool installXbox(const std::string& entryPath, const std::atomic<bool>& cancel,
                 std::string* romPath, std::string* message);
int64_t xboxInstallRoom(const std::string& entryPath);
bool xemuBeforeStart(const Emulator& e, const std::string& entryPath, const std::string& saveDir,
                     const std::string& note, std::string* err);
bool xemuAfterEnd(const Emulator& e, const std::string& entryPath, const std::string& saveDir,
                  std::string* err);

}  // namespace cab::standalone::detail
