// Windows arcade boards, through windowsarcadeloader in the image: its root
// and its settings layer written before every start (prepareWindows), the
// game's folder and the Windows setup each under a layer of this person's
// own (windowsBeforeStart, windowsArgs), the Windows setup built once from
// the admin's file (windowsSetup), and what of those layers is the save
// (windowsSaveFile).

#include "standalone_internal.h"

#include "arcadematch.h"
#include "cache.h"
#include "proc.h"
#include "quality.h"
#include "storage.h"
#include "vpad.h"

#include <dirent.h>
#include <sys/stat.h>

// FORK (iOS): Apple's xattr prototypes carry a trailing flags argument that
// Linux's do not (removexattr: 2 params on Linux, 3 on Apple; setxattr and
// lremovexattr likewise). The calls in this file are written for Linux's
// arity. sys/xattr.h cannot carry the declarations on Apple either — it
// declares the same names as function-like macros there, which collides with
// any prototype. So: declare Linux's shapes first; the system header then
// sees the names already declared as functions and leaves them alone, and
// the calls below compile with their Linux argument counts. Flags stay 0 —
// this overlay work never runs on a phone; it only has to compile.
#if defined(__APPLE__)
#include <sys/types.h>
extern "C" {
int removexattr(const char *path, const char *name);
int setxattr(const char *path, const char *name, const void *value,
             size_t size, int flags);
int lremovexattr(const char *path, const char *name);
}
#endif
#include <sys/xattr.h>
#include <unistd.h>

#include <algorithm>
#include <cctype>
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <string>
#include <vector>

// FORK (iOS): Apple's xattr API takes a flags argument that Linux's does not
// (sys/xattr.h: removexattr(path, name) on Linux, removexattr(path, name, int)
// on Apple; likewise setxattr gains a trailing flags argument). The calls in
// this file are written for Linux's arity; pass 0 flags on Apple. This file's
// overlay work never runs on a phone, but it must compile.
#if defined(__APPLE__)
#define removexattr(p, n) ::removexattr((p), (n), 0)
#define setxattr(p, n, v, l) ::setxattr((p), (n), (v), (l), 0)
#define lremovexattr(p, n) ::lremovexattr((p), (n), 0)
#endif

namespace cab::standalone {
namespace detail {

// --- Windows arcade boards (windowsarcadeloader) ---------------------------------
//
// Decided with MMagTech 2026-11-26 (#762, "Windows Arcade: games from
// Windows-based arcade boards, in windowsarcadeloader"; docs/decisions/
// 2026-11-26-windows-arcade-in-windowsarcadeloader.md): the loader built at a
// pin with GE-Proton beside it
// (cores/build-windowsarcadeloader.sh,
// build_files/install-windowsarcadeloader.sh), never patched, run with no
// network like every emulator. No save states and no RetroAchievements, as
// for every program of its own. Coins, as every arcade game here: Coin on
// Back, and the cabinet's Service and Test switches on the stick clicks, the
// loader's own layout, which is how a game's own operator settings are
// reached. Its light-gun games play while a gun is plugged in (arcadematch.h),
// with the console's virtual guns (windowsGunInput, below).
//
// HOW IT RUNS A GAME. The loader is given the game's `<gameid>.windowsloader`
// file, whose name is the game and whose first line is its program
// (arcadematch.h). It builds a run folder for the game inside the Windows
// setup (`drive_c/wal/<system>/<gameid>`: links into the game's folder, its
// own DLLs beside the program), starts the game under Wine in a process
// group of its own, and feeds it the controllers. Wine's own server and
// services run beside the game and belong to nobody's process group. So the
// sandbox is a process space of its own (`ownPidSpace`, standalone.h): a
// pause and a kill reach every process in it, and nothing of Wine's outlives
// it.
//
// ITS ROOT IS A FOLDER IN ITS HOME, `root/`, with links to the image's
// `dist`, `systemprofiles` and `wine-runners` and real `wine-prefix/` and
// `userprofiles/` beside them, so every path a profile gives from the root
// (the runner, the payloads, a game's own Windows setup) is where the loader
// looks, and nothing is written into the image. The console's choices are one
// layer the loader reads last (`--profile`), written whole before every
// start, the same for every game but for its picture options (below).
//
// THREE PLACES A GAME WRITES, AND NONE OF THEM SHARED (the trial of
// 2026-11-26): its own folder (a board's memory in `sv/`, an Unreal game's
// `Saved/`), its run folder in the Windows setup (a program that writes
// beside itself), and Wine's user folders. The game's folder on the drive is
// the one every person plays, and the Windows setup is one for the console.
// So neither is ever written. Each is run under a layer of this person's own
// for this game, in their save folder: what the game writes lands in the
// layer, and what it reads comes from the layer first and then from what is
// underneath.
//   - THE GAME'S FOLDER through fuse-overlayfs, mounted for the length of
//     the game at `game/` in the loader's home (windowsBeforeStart,
//     windowsAfterEnd). Not the kernel's own layering: a games drive can be
//     exFAT, which the kernel refuses to layer over (measured on the test VM,
//     2026-11-27: bwrap's overlay over an exFAT folder fails with "Invalid
//     argument"; fuse-overlayfs works).
//   - THE WINDOWS SETUP through the kernel's own layering, inside the sandbox
//     only (bwrap's --overlay, windowsArgs): it is always on the console's
//     own drive, and Wine opens thousands of its files at every start.
// The layers are `save/game` and `save/prefix` in this person's folder for
// the game, and what travels to RomM is the save root, `save/`: everything in
// the game's layer, and the run folder and Wine's user folders out of the
// setup's layer, less what is no save (windowsSaveFile). The rest of the
// setup's layer is what Wine and the loader write at every start (the
// registry, links, the loader's DLLs): it is emptied before each start, so a
// game always starts on the shared setup as it is now. THE GAME'S OWN
// REGISTRY KEYS are the one thing taken out of it first (keepRegistry): a
// Unity game keeps its screen size there, and without it TMNT drew in a
// quarter of the screen at every start (21 of 22 pictures on the A9,
// 2026-11-27; full screen in 6 of 6 with its keys put back). They travel as
// one file among Wine's user folders and are laid over the shared setup's
// registry before each start (putRegistry).
//
// PROVED ON THE A9, 2026-11-27, with this file's steps run by hand on the
// trial's games: the game's folder and the shared setup unchanged by
// checksum after every run; a stop in under 0.6 s with nothing left; the
// pause and the kill reaching every process; Scarlet Dawn's first picture
// 19.6 s through the mount and 19.6 s without it.
//
// THE QUIT is SIGTERM to the launcher, which stops Wine's server and with it
// the game and exits 0 (under 0.7 s for every game of the trial). It exits 0
// when a game ends by itself too, and an arcade game has no quit of its own,
// so an end nobody asked for is a failed start or a crash (`neverQuits`).
//
// EVERY KEY THE LAYER WRITES IS ONE THE LOADER READS at the pin, asserted in
// build_files/install-windowsarcadeloader.sh against its source.

namespace {

// The loader's own files in the image, from the launcher's path in them
// (`dist/arcade-launcher`).
std::string imageDir(const Emulator& e) {
    std::string dir = binaryOf(e);
    for (int up = 0; up < 2; ++up) dir = dir.substr(0, dir.find_last_of('/'));
    return dir;
}

std::string rootDir(const Emulator& e) { return home(e) + "/root"; }
std::string layerFile(const Emulator& e) { return home(e) + "/layer.yaml"; }
// The game's own registry keys, in this person's save: beside Wine's user
// folders, under no user's name, so nothing rests on what Wine calls its user.
const char* const kRegistryKept = "/prefix/drive_c/users/cabinetos-registry.reg";

// A game's Windows setup, by the name its profile gives it (`full`, the one
// nearly every game shares).
std::string prefixDir(const Emulator& e, const std::string& name) {
    return rootDir(e) + "/wine-prefix/" + name;
}

std::string lowered(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

bool endsWith(const std::string& s, const char* suffix) {
    const size_t n = std::strlen(suffix);
    return s.size() >= n && s.compare(s.size() - n, n, suffix) == 0;
}

// THE ROOT, made or mended: three links into the image and two real folders.
bool makeRoot(const Emulator& e, std::string* err) {
    const std::string root = rootDir(e);
    if (!storage::makeDirs(root + "/wine-prefix") || !storage::makeDirs(root + "/userprofiles")) {
        *err = "could not make " + root;
        return false;
    }
    for (const char* part : {"dist", "systemprofiles", "wine-runners"}) {
        const std::string target = imageDir(e) + "/" + part;
        char now[4096];
        const ssize_t n = ::readlink((root + "/" + part).c_str(), now, sizeof now - 1);
        if (n > 0 && std::string(now, static_cast<size_t>(n)) == target) continue;
        if (!placeLink(target, root + "/" + part)) {
            *err = "could not link " + root + "/" + part;
            return false;
        }
    }
    return true;
}

// A game's picture options at a level (arcadematch::WindowsOption, read from
// the loader's own profile for the game): what the game starts with at
// Performance, the loader's own default. A size (`1920x1080`): at Balanced
// the largest up to 1080 lines, at Quality the largest up to 2160. A scale
// (a list of numbers, or a range): at Quality the most, at Balanced the one
// nearest halfway from the default to the most. Measured on the A9,
// 2026-11-27: Scarlet Dawn's scale at 60, 85 and 100 all held 61.8 frames a
// second at 4K with the graphics chip at most 41% busy. A game that declares
// none is drawn at its own size and the screen scales it.
std::string optionAt(const arcadematch::WindowsOption& o, quality::Level level) {
    if (level == quality::Level::Performance) return o.def;
    const double def = std::atof(o.def.c_str());
    if (o.choices.empty()) {
        if (o.max <= def) return o.def;
        return std::to_string(level == quality::Level::Quality
                                  ? o.max
                                  : static_cast<int>(def + (o.max - def) / 2));
    }
    const bool sizes = o.def.find('x') != std::string::npos;
    if (sizes) {
        const int cap = level == quality::Level::Quality ? 2160 : 1080;
        std::string best = o.def;
        int bestLines = 0;
        for (const std::string& c : o.choices) {
            const size_t x = c.find('x');
            const int lines = x == std::string::npos ? 0 : std::atoi(c.c_str() + x + 1);
            if (lines > bestLines && lines <= cap) {
                best = c;
                bestLines = lines;
            }
        }
        return best;
    }
    double most = def;
    for (const std::string& c : o.choices) most = std::max(most, std::atof(c.c_str()));
    const double want = level == quality::Level::Quality ? most : def + (most - def) / 2;
    std::string best = o.def;
    double bestGap = -1;
    for (const std::string& c : o.choices) {
        const double v = std::atof(c.c_str());
        if (v < def) continue;
        const double gap = v > want ? v - want : want - v;
        if (bestGap < 0 || gap < bestGap) {
            best = c;
            bestGap = gap;
        }
    }
    return best;
}

}  // namespace

// THE LIGHT GUNS (#575), in a light-gun game: the loader's own gun reader on
// (the game's own profile turns it on too), which takes the devices udev
// marks a gun, the console's virtual guns (vgun.h), in the order of their
// event nodes, gun 1 made first; not grabbed, since nothing else reads them;
// and no mouse made a gun. Their buttons are the loader's own defaults for
// a Sinden, which the virtual gun's layout is, so a game's profile that moves
// a gun's button finds it where it expects. In any other game, no gun.
std::string windowsGunInput(bool guns) {
    return std::string("  guns_enabled: ") + (guns ? "true" : "false") +
           "\n"
           "  guns_grab: false\n"
           "  guns_mouse: false\n";
}

// THE BORDER IS THE LOADER'S OWN in a light-gun game, the game's whole picture
// fitted inside it and each gun's aim laid onto that picture, the way its gun
// games are made and tested (#575 rule 9; the console draws none over it,
// Emulator::ownGunBorder): white, as wide as the console's, 2% of the screen's
// height, which the loader takes as a share of the screen's width
// (crates/protocol/src/border.rs). No crosshair in any game
// (docs/decisions/2026-11-28-no-crosshair-in-light-gun-games.md).
std::string windowsGunEnv(bool guns, int w, int h) {
    if (w <= 0 || h <= 0) {
        w = 3840;
        h = 2160;
    }
    char size[32];
    std::snprintf(size, sizeof size, "%.4f", 100.0 * lightgun::kBorderShare * h / w);
    std::string t = std::string("  WAL_SINDEN_BORDER: \"") + (guns ? "1" : "0") + "\"\n";
    if (guns) {
        t += std::string("  WAL_SINDEN_BORDER_SIZE: \"") + size + "\"\n";
        t += "  WAL_SINDEN_BORDER_COLOR: \"white\"\n";
    }
    t += "  WAL_CROSSHAIR: \"0\"\n";
    return t;
}

// THE CONSOLE'S LAYER, whole. The loader's own defaults stand but for these:
//   - GE-Proton's own FFmpeg ahead of the image's. The loader puts the
//     system's first, and Wine's movie code was built with the runner's: with
//     the image's, Let's Go Island's movies were black and silent and a coin
//     froze it (the trial's fault 1).
//   - No way out but the console's: the loader's own Back with Start, Escape
//     and its keyboard layout are off, so Coin with Start never ends a game.
//   - Every window managed, so gamescope sees it: a profile that leaves its
//     window unmanaged (Elevator Action Invasion's) drew a game gamescope
//     could neither time nor photograph (fault 5).
//   - 60 frames a second for every Direct3D version through DXVK, as the
//     boards ran: the loader's own limit covers Direct3D 8 and 9 only, and an
//     Unreal game ran uncapped with the graphics chip at 100% (fault 5). By
//     DXVK's own setting, given in its environment variable: Elevator Action
//     Invasion 59.8 frames a second with it (the A9, 2026-11-27).
//   - Coins, as every arcade game here.
//   - The light guns in a light-gun game, and in any other none
//     (windowsGunInput, windowsGunEnv).
std::string windowsLayer(const Emulator& e, const arcadematch::WindowsGame& game,
                         quality::Level level, bool guns) {
    const std::string ffmpeg =
        rootDir(e) + "/wine-runners/" + game.runner + "/lib/x86_64-linux-gnu";
    std::string t =
        "# Written by CabinetOS before every start (standalone_windows.cpp).\n"
        "lib64_dirs: [" + yamlQuote(ffmpeg) + ", \"/usr/lib64\"]\n"
        "input:\n"
        "  exit_combo: []\n"
        "  exit_keys: []\n"
        "  keyboard_enabled: false\n" +
        windowsGunInput(guns) +
        "env:\n"
        "  WAL_DESKTOP_UNMANAGED: \"0\"\n"
        "  DXVK_CONFIG: \"dxvk.maxFrameRate=60\"\n"
        "  WAL_FREEPLAY: \"0\"\n";
    int w = 0, h = 0;
    if (const SDL_DisplayMode* dm = SDL_GetCurrentDisplayMode(SDL_GetPrimaryDisplay())) {
        w = dm->w;
        h = dm->h;
    }
    t += windowsGunEnv(guns, w, h);
    for (const arcadematch::WindowsOption& o : game.options)
        t += "  " + o.key + ": " + yamlQuote(optionAt(o, level)) + "\n";
    return t;
}

namespace {

// THE SETUP'S LAYER EMPTIED OF EVERYTHING THAT IS NO SAVE, before a start:
// what Wine and the loader wrote into it last time (the registry, links, the
// loader's DLLs, a deleted file's marker) would otherwise stand over the
// shared setup for good, an older registry over a newer setup's among them.
// A folder the layer replaced whole loses that mark too, so the setup's own
// files under it show again.
void emptyOfChurn(const std::string& layerRoot, const std::string& rel) {
    const std::string dir = rel.empty() ? layerRoot : layerRoot + "/" + rel;
    for (const std::string& name : listDir(dir)) {
        const std::string childRel = rel.empty() ? name : rel + "/" + name;
        const std::string child = layerRoot + "/" + childRel;
        struct stat st;
        if (::lstat(child.c_str(), &st) != 0) continue;
        if (S_ISDIR(st.st_mode)) {
            ::removexattr(child.c_str(), "user.overlay.opaque");
            emptyOfChurn(layerRoot, childRel);
            ::rmdir(child.c_str());   // only when nothing of the save is in it
        } else if (!S_ISREG(st.st_mode) || !windowsSaveFile("prefix/" + childRel)) {
            ::unlink(child.c_str());
        }
    }
}

std::string gameIdOf(const std::string& romPath) {
    return arcadematch::windowsGameId(romPath);
}

// One key of Wine's registry file with its values: from its `[...]` line to
// the next.
std::vector<std::string> registrySections(const std::string& text) {
    std::vector<std::string> out;
    size_t at = 0;
    while (at < text.size()) {
        size_t end = text.find('\n', at);
        end = end == std::string::npos ? text.size() : end + 1;
        const std::string line = text.substr(at, end - at);
        if (line[0] == '[') out.push_back(line);
        else if (!out.empty()) out.back() += line;
        at = end;
    }
    return out;
}

// THE GAME'S OWN REGISTRY KEYS, out of what Wine left in the setup's layer
// after a game: every key of the person's registry under `Software\` that
// the shared setup's registry does not have at all, with a value in it, as
// Wine wrote it (a key's path has its backslashes doubled there), and not
// Wine's, Microsoft's, the classes' or the policies'. A key the shared setup
// has is the setup's or the runner's own, whatever it holds now: the runner
// rewrites a few of its own at every start (Valve's, a sound one of Intel's),
// and kept, they made a save out of every start of a game that keeps nothing
// (Contra, through the console on the A9, 2026-11-27). Written among Wine's
// user folders, where the save's rule takes it; none kept, none written.
void keepRegistry(const std::string& sharedPrefix, const std::string& saveDir) {
    const std::string kept = windowsSaves(saveDir) + kRegistryKept;
    auto keyOf = [](const std::string& section) {
        return lowered(section.substr(0, section.find(']') + 1));
    };
    std::set<std::string> shared;
    for (const std::string& s : registrySections(readFile(sharedPrefix + "/user.reg")))
        shared.insert(keyOf(s));
    std::string out;
    for (const std::string& s : registrySections(readFile(windowsSaves(saveDir) + "/prefix/user.reg"))) {
        const std::string head = keyOf(s);
        if (head.compare(0, 11, "[software\\\\") != 0 || shared.count(head)) continue;
        bool ours = true;
        for (const char* skip : {"wine", "microsoft", "classes", "policies"}) {
            const size_t n = std::strlen(skip);
            if (head.compare(11, n, skip) == 0 && !std::isalnum(static_cast<unsigned char>(head[11 + n])))
                ours = false;
        }
        if (!ours) continue;
        // WITHOUT WINE'S TIMES, the number after the key's name and its
        // `#time=` line, which are new at every start, AND WITHOUT THE UNITY
        // ENGINE'S OWN COUNTERS, the values it names `unity.` (how many times
        // the game has started, an id for each start, an id for its usage
        // statistics), which it rewrites at every start of every Unity game:
        // with either, every sitting made a new save out of a game nobody
        // had played (TMNT through the console on the A9, 2026-11-27). A
        // value's line begins with its name in quotes, or `@` for the key's
        // own, and a long one goes on over lines that end in a backslash.
        std::string kept1;
        bool hasValue = false, first = true, skipping = false;
        size_t at = 0;
        while (at < s.size()) {
            size_t end = s.find('\n', at);
            end = end == std::string::npos ? s.size() : end + 1;
            std::string line = s.substr(at, end - at);
            at = end;
            const bool goesOn = line.size() > 1 && line[line.size() - 2] == '\\';
            if (first) {
                line = line.substr(0, line.find(']') + 1) + "\n";
                first = false;
            } else if (skipping) {
                skipping = goesOn;
                continue;
            } else if (line.compare(0, 6, "#time=") == 0) {
                continue;
            } else if (lowered(line.substr(0, 7)) == "\"unity.") {
                skipping = goesOn;
                continue;
            } else if (line[0] == '"' || line.compare(0, 2, "@=") == 0) {
                hasValue = true;
            }
            kept1 += line;
        }
        if (!hasValue) continue;
        out += kept1;
        while (out.size() > 1 && out[out.size() - 1] == '\n' && out[out.size() - 2] == '\n')
            out.pop_back();
        out += "\n";
    }
    if (out.empty()) {
        ::unlink(kept.c_str());
        return;
    }
    storage::makeDirs(kept.substr(0, kept.find_last_of('/')));
    if (!writeFile(kept, out))
        std::fprintf(stderr, "[windows] could not keep the game's registry keys in %s\n",
                     kept.c_str());
}

// AND LAID BACK BEFORE A START, over the shared setup's registry as it is
// now: the layer's own copy of the person's registry is the shared one with
// the kept keys after it, and Wine reads a key named twice as one, the later
// values winning. Nothing kept, nothing written, and the game reads the
// shared registry itself.
void putRegistry(const std::string& sharedPrefix, const std::string& saveDir) {
    const std::string kept = readFile(windowsSaves(saveDir) + kRegistryKept);
    if (kept.empty()) return;
    std::string base = readFile(sharedPrefix + "/user.reg");
    if (base.empty()) return;
    while (!base.empty() && base.back() == '\n') base.pop_back();
    if (!writeFile(windowsSaves(saveDir) + "/prefix/user.reg", base + "\n\n" + kept))
        std::fprintf(stderr, "[windows] could not lay the game's registry keys back\n");
}

// A folder the kernel's layering used as its work folder, gone: it leaves a
// folder nobody may open (mode 000) with a file in it, which removeTree
// cannot enter until it is opened up.
void removeWork(const std::string& dir) {
    ::chmod((dir + "/work").c_str(), 0700);
    removeTree(dir);
}

}  // namespace

// THE GAME'S FOLDER UNDER A PERSON'S LAYER, as this file's opening says:
// windowsarcadeloader's games and Linux Loader's TeknoParrot games
// (standalone_lindbergh.cpp), each at `game/` in its program's home.
std::string gameMount(const Emulator& e) { return home(e) + "/game"; }

bool mounted(const std::string& dir) {
    struct stat here, above;
    return ::stat(dir.c_str(), &here) == 0 &&
           ::stat(dir.substr(0, dir.find_last_of('/')).c_str(), &above) == 0 &&
           here.st_dev != above.st_dev;
}

void unmountGame(const Emulator& e) {
    const std::string mnt = gameMount(e);
    if (!mounted(mnt)) return;
    proc::Result r = proc::run({"fusermount3", "-u", mnt}, 10);
    if (mounted(mnt)) r = proc::run({"fusermount3", "-u", "-z", mnt}, 10);
    if (mounted(mnt))
        std::fprintf(stderr, "[%s] could not let go of %s: %s\n", e.core, mnt.c_str(),
                     proc::trimmed(r.err).c_str());
}

bool layGameFolder(const Emulator& e, const std::string& entryPath, const std::string& upper,
                   const std::string& work, std::string* err) {
    // THE THREE FOLDERS BY LINKS WITH PLAIN NAMES: fuse-overlayfs takes them
    // in one option string, where a comma or a colon in a game's or a
    // person's name would end a path early.
    const std::string links = home(e) + "/layers";
    storage::makeDirs(links);
    storage::makeDirs(upper);
    storage::makeDirs(work);
    storage::makeDirs(gameMount(e));
    if (!placeLink(entryPath, links + "/lower") || !placeLink(upper, links + "/upper") ||
        !placeLink(work, links + "/work")) {
        *err = "could not link the game's layers in " + links;
        return false;
    }
    const std::string mnt = gameMount(e);
    const proc::Result r = proc::run(
        {"fuse-overlayfs", "-o",
         "lowerdir=" + links + "/lower,upperdir=" + links + "/upper,workdir=" + links + "/work",
         mnt},
        30);
    if (!r.ok() || !mounted(mnt)) {
        *err = "could not lay this person's folder over " + entryPath + ": " +
               proc::trimmed(r.err);
        return false;
    }
    return true;
}

std::string underMount(const Emulator& e, const std::string& romPath,
                       const std::string& entryPath) {
    const std::string inGame = romPath.compare(0, entryPath.size(), entryPath) == 0
                                   ? romPath.substr(entryPath.size())
                                   : romPath.substr(romPath.find_last_of('/'));
    return gameMount(e) + inGame;
}

std::string windowsSaves(const std::string& saveDir) { return saveDir + "/save"; }

bool prepareWindows(const Emulator& e, const std::string& romPath, const std::string& saveDir,
                    int players, quality::Level level, bool guns, std::string* err) {
    const std::string id = gameIdOf(romPath);
    const arcadematch::WindowsGame game = arcadematch::windowsGame(id);
    if (!game.known) {
        *err = "windowsarcadeloader has no game called " + id;
        return false;
    }
    if (!makeRoot(e, err)) return false;
    const std::string saves = windowsSaves(saveDir);
    for (const char* part : {"/game", "/prefix"}) storage::makeDirs(saves + part);
    removeWork(saveDir + "/layers/prefix");
    for (const char* part : {"/layers/game", "/layers/prefix"}) storage::makeDirs(saveDir + part);
    storage::makeDirs(gameMount(e));
    if (!writeFile(layerFile(e), windowsLayer(e, game, level, guns))) {
        *err = "could not write " + layerFile(e);
        return false;
    }
    std::fprintf(stderr, "[windows] %s in the %s setup, layer for %d player(s) at %s\n",
                 id.c_str(), game.prefix.c_str(), players, quality::levelWord(level));
    return true;
}

bool windowsBeforeStart(const Emulator& e, const std::string& entryPath,
                        const std::string& saveDir, std::string* err) {
    unmountGame(e);
    // THE SAVE IS IN PLACE BY NOW (startStandalone restores it before this),
    // so what is left in the setup's layer that is no save goes, and the
    // game's own registry keys are laid over the shared setup's.
    emptyOfChurn(windowsSaves(saveDir) + "/prefix", "");
    {
        const arcadematch::WindowsGame game = arcadematch::windowsGame(
            arcadematch::windowsGameId(arcadematch::windowsLoaderFile(entryPath)));
        if (game.known) putRegistry(prefixDir(e, game.prefix), saveDir);
    }
    return layGameFolder(e, entryPath, windowsSaves(saveDir) + "/game",
                         saveDir + "/layers/game", err);
}

void windowsAfterEnd(const Emulator& e, const std::string& entryPath,
                     const std::string& saveDir) {
    unmountGame(e);
    const arcadematch::WindowsGame game = arcadematch::windowsGame(
        arcadematch::windowsGameId(arcadematch::windowsLoaderFile(entryPath)));
    if (game.known) keepRegistry(prefixDir(e, game.prefix), saveDir);
    removeWork(saveDir + "/layers/prefix");
}

void windowsArgs(std::vector<std::string>& full, const Emulator& e, const std::string& romPath,
                 const std::string& entryPath, const std::string& saveDir) {
    const arcadematch::WindowsGame game = arcadematch::windowsGame(gameIdOf(romPath));
    const std::string prefix = prefixDir(e, game.prefix);
    // A PROCESS SPACE OF ITS OWN, with its own /proc (Wine reads it), and
    // this person's layer over the Windows setup, before bwrap's "--".
    for (size_t i = 0; i < full.size(); ++i) {
        if (full[i] != "--") continue;
        full.insert(full.begin() + static_cast<long>(i),
                    {"--proc", "/proc", "--unshare-pid", "--overlay-src", prefix, "--overlay",
                     windowsSaves(saveDir) + "/prefix", saveDir + "/layers/prefix", prefix});
        break;
    }
    // ONLY THE VIRTUAL CONTROLLERS, as for every program, named for the
    // loader's SDL, which knows none of them by itself; Wine's own SDL
    // inherits the same, so a game that reads a controller itself sees no
    // real pad either.
    std::string db;
    for (int p = 0; p < cab::vpad::kMaxPlayers; ++p) db += cab::vpad::sdlMapping(p) + "\n";
    full.insert(full.end() - 1, "SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT=" + cab::vpad::sdlIds());
    full.insert(full.end() - 1, "SDL_GAMECONTROLLERCONFIG=" + db);
    // THE GAME AS THIS PERSON'S LAYER SHOWS IT: the same file, under the mount.
    full.insert(full.end(), {"run", underMount(e, romPath, entryPath), "--root", rootDir(e),
                             "--profile", layerFile(e)});
}

}  // namespace detail

// What of a person's two layers is the game's save, by its path under the
// save root (`game/...`, `prefix/drive_c/...`): everything the game wrote into
// its own folder, its run folder and Wine's user folders, less what is no
// save. One rule for every game: logs, crash dumps and the crash reporter's
// folders, caches (DXVK's and Unity's among them), a usage-statistics queue,
// temporary files, a program or a library (the loader copies its own DLLs and
// some games' programs into the run folder), and the loader's own notes.
// Links and the kernel's marker for a deleted file are no files and never get
// here (cab::listTree). fuse-overlayfs marks a folder the game made over one
// of its own with an empty file, `.wh..wh..opq`, which does travel: put back
// on another console, it hides the same files there.
//
// MEASURED ON THE A9, 2026-11-27, on seven games, each played once and
// started twice more with nothing done: no save was dropped (a board's
// memory in `sv/`, Scarlet Dawn's `AMFS/` and `AppData/`, Senxin Aleste's
// `save.dat` and rankings, TMNT's scores and operator settings, Elevator
// Action's ranking and settings), and what was new at every start with
// nothing saved was dropped: DXVK's cache in every game, Unreal's crash
// reporter's folder, TMNT's Unity usage statistics, Senxin Aleste's `Log.txt`.
bool windowsSaveFile(const std::string& relPath) {
    const bool inGame = relPath.compare(0, 5, "game/") == 0;
    const bool inSetup = relPath.compare(0, 21, "prefix/drive_c/users/") == 0 ||
                         relPath.compare(0, 19, "prefix/drive_c/wal/") == 0;
    if (!inGame && !inSetup) return false;
    const std::string rest = detail::lowered(relPath.substr(relPath.find('/') + 1));
    size_t at = 0;
    for (;;) {
        const size_t slash = rest.find('/', at);
        if (slash == std::string::npos) break;
        const std::string part = rest.substr(at, slash - at);
        if (part == "temp" || part == "tmp" || part == "log" || part == "logs" ||
            part == "crashes" || part == "crashreportclient" || part == "dxvk" ||
            part == "analytics" || part.find("cache") != std::string::npos ||
            part.find("shader") != std::string::npos)
            return false;
        at = slash + 1;
    }
    const std::string name = rest.substr(at);
    if (name == "log.txt") return false;
    for (const char* ending : {".log", ".dmp", ".tmp", ".dxvk-cache", ".exe", ".dll"})
        if (detail::endsWith(name, ending)) return false;
    return name.compare(0, 5, ".wal-") != 0;
}

namespace {

using namespace cab::standalone::detail;

// The sandbox the setup is built in: no network, a process space of its own
// (Wine's server goes with it), its own /tmp and a runtime folder in it, and
// no screen or session bus of the console's. The command follows what is
// returned.
std::vector<std::string> setupSandbox() {
    std::vector<std::string> args = noNetworkInstall();
    args.insert(std::find(args.begin(), args.end(), "--"),
                {"--proc", "/proc", "--unshare-pid", "--tmpfs", "/tmp", "--perms", "0700",
                 "--dir", "/tmp/xdg"});
    args.insert(args.end(), {"env", "-u", "DISPLAY", "-u", "WAYLAND_DISPLAY",
                             "XDG_RUNTIME_DIR=/tmp/xdg",
                             // No session bus in there, and none started for it.
                             "DBUS_SESSION_BUS_ADDRESS=unix:path=/tmp/xdg/no-session-bus"});
    return args;
}

// THE WINDOWS SETUP, BUILT ONCE (BUILT AGAIN ONLY FOR WHAT IS NEW). A game's
// setup is ready when the loader's own record in it, `.wal-tricks`, names
// every verb the catalogue gives the game, and it was made with the Wine the
// image carries now (below). Otherwise the loader's own `prepare` builds it,
// exactly as it would on any computer, with one difference: no network. The
// loader installs each verb itself (its wine/tricks.rs) from the installers
// in its cache when the file there has the checksum it expects, and the cache
// is filled from the admin's file (`windows-arcade-files.tar` in RomM's
// firmware for the TeknoParrot platform, made by tools/windows-arcade-admin.sh;
// docs/decisions/2026-11-26-windows-files-from-the-admin.md), so it downloads
// nothing. The installers open windows, so it runs under a gamescope with no
// screen of its own. The cache is `winetricks/` (the loader keeps winetricks'
// layout) under a cache folder of the run's own, XDG_CACHE_HOME.
// Built this way on the A9 with no network, 2026-11-27: 2 min 28 s, all 40
// of a game's verbs in, 1.4 GB.
// The verbs of a game's setup the loader's record does not name yet.
std::vector<std::string> missingVerbs(const Emulator& e, const arcadematch::WindowsGame& game) {
    const std::string done = readFile(prefixDir(e, game.prefix) + "/.wal-tricks");
    std::vector<std::string> out;
    for (const std::string& v : game.verbs)
        if (!noteHas(done, v)) out.push_back(v);
    return out;
}

// A SETUP MADE WITH ANOTHER WINE IS REFRESHED ONCE. The setup holds links into
// the Wine it was made with, by that Wine's folder name (its runner,
// `wine-runners/GE-Proton…`), which an image with a newer Wine no longer has.
// The loader refreshes a setup when the Wine it runs is newer than the one
// its stamp, `.wal-update-timestamp`, names (wine.rs, prepare_prefix), by the
// date of Wine's files; but in the image every file is dated 1970, so every
// Wine looks the same to it. So the console keeps its own note in the setup,
// `.cabinetos-runner`, of the Wine it was made with, and when that is not the
// image's, writes a stamp no Wine has before the loader's `prepare`, which
// then refreshes the setup as it would on any computer; the note is written
// once it has.
const char* const kRunnerNote = "/.cabinetos-runner";
const char* const kLoaderStamp = "/.wal-update-timestamp";

// Whether the setup's note names another Wine than `runner`, or none.
bool otherWine(const std::string& note, const std::string& runner) {
    std::string n = note;
    while (!n.empty() && std::isspace(static_cast<unsigned char>(n.back()))) n.pop_back();
    return n != runner;
}

// The stamp that makes the loader refresh: never a stamp of its own, which is
// a number of seconds.
std::string refreshStamp(const std::string& runner) { return "made before " + runner + "\n"; }

std::string packPath() { return storage::biosDir() + "/windows-arcade-files.tar"; }

// THE WINDOWS SETUP'S SIZE ON THE DISK, at most: the shared one, every
// verb of every game that runs in it put in, measured at 1.4 GB, built on the
// A9 with no network on 2026-11-27 (2 min 28 s, 40 verbs). No list gives it:
// the catalogue and the files list name the verbs and their installers, not
// what they install. A prefix of a game's own holds fewer of them.
constexpr int64_t kSetupBytes = 1400LL * 1000 * 1000;

// THE ROOM A SETUP'S BUILD TAKES AT ONCE on the console's own storage: the
// admin's file unpacked into the build's cache (a plain tar, so its own size,
// removed after the build) and the setup itself, with cache::kOverheadFraction
// on top; none when it is built. A refresh for a new Wine changes files the
// setup has, so it asks none.
int64_t setupRoom(bool built, int64_t packBytes) {
    if (built) return 0;
    const int64_t room = packBytes + kSetupBytes;
    return room + static_cast<int64_t>(static_cast<double>(room) * cache::kOverheadFraction);
}

// HOW THE SETUP'S BUILD ENDED, the end of its line in the setup's log and the
// console's own: cut short by a cancel (a person backing out, the console
// stopping) or by its hour, else nothing. proc::run reports a cancel as
// `timedOut` too, so the cancel is read from the build's own flag, and it
// wins: a build cancelled never ran its hour.
const char* passEnd(bool timedOut, bool cancelled) {
    if (cancelled) return ", stopped when the start was cancelled";
    return timedOut ? ", stopped at its hour" : "";
}

// WHETHER A GAME'S SETUP IS THERE, OR CAN BE BUILT FROM WHAT THE CONSOLE HAS:
// Ready with `*built` when the loader's record names every verb and the setup
// was made with this Wine; Ready without it when only the Wine is new (a
// refresh needs no file) or the admin's file holds every file the loader's
// verbs download (arcadematch::windowsFiles: every one, since the shared
// setup takes every game's verbs); else what is missing. Builds nothing.
WindowsSetup checkSetup(const Emulator& e, const arcadematch::WindowsGame& game, bool* built,
                        std::string* detail) {
    const std::string prefix = prefixDir(e, game.prefix);
    const std::vector<std::string> todo = missingVerbs(e, game);
    const bool there = isFile(prefix + "/system.reg");
    *built = todo.empty() && there && !otherWine(readFile(prefix + kRunnerNote), game.runner);
    if (*built || (todo.empty() && there)) return WindowsSetup::Ready;
    const std::string pack = packPath();
    if (!isFile(pack)) {
        *detail = pack + " is not there";
        return WindowsSetup::NoFiles;
    }
    // The admin's file's MANIFEST: the files list it was made from, a file
    // a line, its path and SHA-256 the two words before the URL (a list
    // made before 2026-12-11 has the verb first, which this passes over).
    const proc::Result listed = proc::run({"tar", "-xOf", pack, "MANIFEST"}, 60);
    std::set<std::string> held;   // "<cache folder>/<file> <sha256>"
    for (const std::string& line : proc::lines(listed.out)) {
        if (line.empty() || line[0] == '#') continue;
        const size_t url = line.find_last_of(' ');
        const size_t sha = url == std::string::npos || url == 0 ? std::string::npos
                                                                : line.find_last_of(' ', url - 1);
        if (sha == std::string::npos || sha == 0) continue;
        const size_t path = line.find_last_of(' ', sha - 1);
        const size_t from = path == std::string::npos ? 0 : path + 1;
        held.insert(line.substr(from, url - from));
    }
    std::string lacking;
    for (const arcadematch::WindowsFile& f : arcadematch::windowsFiles())
        if (!held.count(f.path + " " + f.sha256)) lacking += (lacking.empty() ? "" : ", ") + f.path;
    if (!lacking.empty()) {
        *detail = "the file on the server lacks " + lacking;
        return WindowsSetup::FilesMissing;
    }
    return WindowsSetup::Ready;
}

WindowsSetup buildSetup(const Emulator& e, const arcadematch::WindowsGame& game,
                        const std::string& gameId, const std::atomic<bool>& cancel,
                        std::string* detail) {
    bool built = false;
    const WindowsSetup can = checkSetup(e, game, &built, detail);
    if (can != WindowsSetup::Ready || built) return can;
    const std::string prefix = prefixDir(e, game.prefix);
    const std::string pack = packPath();
    std::vector<std::string> todo = missingVerbs(e, game);

    // A setup made with another Wine: the stamp that makes the loader refresh
    // it (above).
    const bool refresh = isFile(prefix + "/system.reg") &&
                         otherWine(readFile(prefix + kRunnerNote), game.runner);
    if (refresh && !writeFile(prefix + kLoaderStamp, refreshStamp(game.runner))) {
        *detail = "could not write " + prefix + kLoaderStamp;
        return WindowsSetup::Failed;
    }
    // The installers, only when a verb is still to go in.
    const std::string cacheHome = home(e) + "/setup-cache";
    removeTree(cacheHome);
    storage::makeDirs(cacheHome + "/winetricks");
    if (!todo.empty() &&
        !proc::run({"tar", "-xf", pack, "-C", cacheHome + "/winetricks"}, 10 * 60, &cancel).ok()) {
        removeTree(cacheHome);
        *detail = "could not unpack " + pack;
        return WindowsSetup::Failed;
    }
    std::vector<std::string> args = setupSandbox();
    args.insert(args.end(), {
        "XDG_CACHE_HOME=" + cacheHome,
        "gamescope", "--backend", "headless", "-W", "1920", "-H", "1080", "--",
        binaryOf(e), "prepare", gameId, "--root", rootDir(e),
    });
    std::fprintf(stderr, "[windows] building the %s setup for %s: %zu verb(s) to go in%s\n",
                 game.prefix.c_str(), gameId.c_str(), todo.size(),
                 refresh ? (", made again for " + game.runner).c_str() : "");
    // An hour: two and a half minutes on the reference console; a slow drive
    // has room. Its whole output is in the setup's log, which starts afresh
    // with each build, under a line saying how many verbs were missing before
    // and after it, so a build that failed shows in a report. The status it
    // ends with is the headless gamescope's, not the loader's, so it is not
    // told: the verbs missing are.
    const std::string logPath = storage::logsDir() + "/windowsarcadeloader-setup.log";
    storage::makeDirs(storage::logsDir());
    const size_t before = todo.size();
    const proc::Result ran = proc::run(args, 60 * 60, &cancel);
    removeTree(cacheHome);
    todo = missingVerbs(e, game);
    const char* end = passEnd(ran.timedOut, cancel.load());
    char head[200];
    std::snprintf(head, sizeof head, "=== %zu verb(s) missing before, %zu after%s%s ===\n", before,
                  todo.size(), refresh ? ", made again for a new Wine" : "", end);
    writeFile(logPath, head + ran.out + ran.err + "\n");
    std::fprintf(stderr, "[windows] the setup's build: %zu verb(s) missing before, %zu after%s\n",
                 before, todo.size(), end);
    // Refreshed: the loader wrote a stamp of its own over the console's.
    const bool refreshed =
        !refresh || readFile(prefix + kLoaderStamp) != refreshStamp(game.runner);
    if (!todo.empty() || !isFile(prefix + "/system.reg") || !refreshed) {
        std::string left;
        for (const std::string& v : todo) left += (left.empty() ? "" : ", ") + v;
        *detail = cancel.load()  ? "stopped when the start was cancelled"
                  : ran.timedOut ? "stopped before it was done"
                  : !refreshed   ? "not made again for " + game.runner
                                 : "not in: " + (left.empty() ? std::string("the setup itself") : left);
        return WindowsSetup::Failed;
    }
    if (!writeFile(prefix + kRunnerNote, game.runner + "\n")) {
        *detail = "could not write " + prefix + kRunnerNote;
        return WindowsSetup::Failed;
    }
    std::fprintf(stderr, "[windows] the %s setup is ready\n", game.prefix.c_str());
    return WindowsSetup::Ready;
}

}  // namespace

WindowsSetup windowsSetup(const std::string& gameId, const std::atomic<bool>& cancel,
                          std::string* detail) {
    const Emulator* e = find("windowsarcadeloader");
    const arcadematch::WindowsGame game = arcadematch::windowsGame(gameId);
    if (!e || !game.known) {
        *detail = "no game called " + gameId;
        return WindowsSetup::Failed;
    }
    std::string err;
    if (!makeRoot(*e, &err)) {
        *detail = err;
        return WindowsSetup::Failed;
    }
    return buildSetup(*e, game, gameId, cancel, detail);
}

int windowsSetupTest() {
    int failures = 0;
    auto check = [&](bool ok, const char* what) {
        std::printf("  %s  %s\n", ok ? "ok  " : "FAIL", what);
        if (!ok) ++failures;
    };
    check(otherWine("", "GE-Proton11-17-x86_64"), "a setup with no note was made with another Wine");
    check(otherWine("GE-Proton11-14-x86_64\n", "GE-Proton11-17-x86_64"),
          "one whose note names another Wine was");
    check(!otherWine("GE-Proton11-17-x86_64\n", "GE-Proton11-17-x86_64"),
          "one whose note names this Wine was not, its line's end passed over");
    {
        const std::string stamp = refreshStamp("GE-Proton11-17-x86_64");
        check(std::any_of(stamp.begin(), stamp.end(),
                          [](char c) { return std::isalpha(static_cast<unsigned char>(c)); }),
              "the stamp that makes the loader refresh is never one of its own, a number");
    }
    const int64_t pack = 615LL * 1000 * 1000;
    check(setupRoom(false, pack) >= pack + kSetupBytes &&
              setupRoom(false, pack) ==
                  pack + kSetupBytes +
                      static_cast<int64_t>(static_cast<double>(pack + kSetupBytes) *
                                           cache::kOverheadFraction),
          "a setup to build asks room for the admin's file unpacked and the setup, and the "
          "overhead");
    check(setupRoom(true, pack) == 0, "a setup already built asks none");
    check(std::strcmp(passEnd(true, true), ", stopped when the start was cancelled") == 0,
          "a build cut short by a cancel says so, though proc::run calls it timed out");
    check(std::strcmp(passEnd(true, false), ", stopped at its hour") == 0,
          "one that ran its hour says that");
    check(std::strcmp(passEnd(false, false), "") == 0, "one that ended by itself says neither");
    std::printf("\n%s\n", failures ? "FAILED" : "all passed");
    return failures ? 1 : 0;
}

bool gameFolderMounted(const std::string& entryPath) {
    for (const char* core : {"windowsarcadeloader", "linuxloader"}) {
        const Emulator* e = find(core);
        if (!e || !mounted(gameMount(*e))) continue;
        char lower[PATH_MAX], entry[PATH_MAX];
        if (::realpath((home(*e) + "/layers/lower").c_str(), lower) &&
            ::realpath(entryPath.c_str(), entry) && std::strcmp(lower, entry) == 0)
            return true;
    }
    return false;
}

int64_t windowsSetupRoom(const std::string& gameId) {
    const Emulator* e = find("windowsarcadeloader");
    const arcadematch::WindowsGame game = arcadematch::windowsGame(gameId);
    if (!e || !game.known) return 0;
    struct stat st;
    const int64_t pack = ::stat(packPath().c_str(), &st) == 0 ? static_cast<int64_t>(st.st_size) : 0;
    const bool built =
        missingVerbs(*e, game).empty() && isFile(prefixDir(*e, game.prefix) + "/system.reg");
    return setupRoom(built, pack);
}

WindowsSetup windowsSetupReady(const std::string& gameId, std::string* detail) {
    const Emulator* e = find("windowsarcadeloader");
    const arcadematch::WindowsGame game = arcadematch::windowsGame(gameId);
    if (!e || !game.known) {
        *detail = "no game called " + gameId;
        return WindowsSetup::Failed;
    }
    bool built = false;
    return checkSetup(*e, game, &built, detail);
}

}  // namespace cab::standalone
