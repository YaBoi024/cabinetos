// PlayStation 3, through RPCS3 in the image: its system software and a game's
// packages installed once, on the download worker (installRpcs3, for
// installGame), and the settings, controls, licence and hard drive the console
// decides for it before every start (prepareRpcs3). What every row with
// installs uses (installedFile, bootPath and the installGame dispatcher) stays
// in standalone.cpp. Moved out of standalone.cpp in the restructure (#398).

#include "standalone_internal.h"

#include "guitar.h"
#include "lightgun_games.h"
#include "proc.h"
#include "storage.h"
#include "updates.h"
#include "vgun.h"
#include "vpad.h"

#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

#include <sigil.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>
#include <utility>
#include <vector>

namespace cab::standalone::detail {
namespace {

// --- RPCS3 -----------------------------------------------------------------
//
// WHERE EVERYTHING GOES, decided by MMagTech 2026-09-28 (docs/PROJECT.md, open
// question 19) and measured on the A9 the same day with the build the image
// pins:
//
//   emulators/rpcs3/rpcs3/        its settings and the PS3's system software
//                                 (dev_flash, 189 MB, once per console)
//   <the game's folder>/          the installed game (<title ID>/USRDIR/...),
//                                 its `.rap`, its unlock key (`.edat`), and
//                                 rpcs3/, its compile cache and log: removed
//                                 with the game
//   <this person's save folder>/  hdd0/, the PS3's hard drive as the game
//                                 sees it: saves, the licence and the key,
//                                 trophies
//
// RPCS3 starts an installed game from OUTSIDE its hard drive by itself: it
// mounts the game's folder at /dev_hdd0/game/<title ID> (Emu/System.cpp, the
// HG category). Measured: Super Stardust HD booted from its own folder,
// decrypted with its `.rap`, and wrote its save into the save folder.

// Where an install is built before it is moved into place.
constexpr const char* kStaging = ".install";

// The virtual guns RPCS3's Move reads in a light-gun game (vgun.h).
constexpr int kGunCount = cab::vgun::kGuns;

// THE RPCS3 TEAM'S OWN SETTINGS FOR EACH GAME, the snapshot the image carries
// beside the program (build_files/install-rpcs3.sh puts it there). RPCS3
// keeps a per-game settings database that only its own window downloads,
// into GuiConfigs/config_database.dat, and lays the game's entry over
// config.yml at every boot, `--no-gui` included (rpcs3qt/config_database.cpp;
// Emu/System.cpp, "Applying database config"). The console starts RPCS3
// without its window and fetches nothing from rpcs3.net, so until the
// snapshot no PS3 game got its entry: Lollipop Chainsaw's is Write Color
// Buffers (found 2026-11-06). prepareRpcs3 copies it in, so a game gets what
// a plain RPCS3 install gives it. An entry the pinned build cannot read RPCS3
// drops by itself, whole, when it reads the file; a game with no entry boots
// as before. docs/decisions/2026-11-06-rpcs3-settings-database-snapshot.md.
constexpr const char* kImageDatabase = "/usr/lib/cabinetos/rpcs3/config_database.dat";

std::string rpcs3Config(const Emulator& e) { return home(e) + "/rpcs3"; }
std::string rpcs3Flash(const Emulator& e) { return rpcs3Config(e) + "/dev_flash"; }
std::string firmwareNote(const Emulator& e) { return rpcs3Flash(e) + "/.cabinetos-firmware"; }

// The PS3 system software RomM serves: `PS3UPDAT*.PUP` in `bios/`, the highest
// version in its name when there are several (4.96 over 4.93).
std::string newestPup(const std::string& biosDir) {
    std::string pick;
    long pickVersion = -1;
    for (const std::string& name : listDir(biosDir)) {
        std::string lower = name;
        for (char& ch : lower) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        if (lower.compare(0, 8, "ps3updat") != 0 || !endsWithNoCase(lower, ".pup")) continue;
        long v = 0;
        for (const char ch : lower)
            if (std::isdigit(static_cast<unsigned char>(ch))) v = v * 10 + (ch - '0');
        if (v > pickVersion) {
            pick = biosDir + "/" + name;
            pickVersion = v;
        }
    }
    return pick;
}

// RPCS3 WITHOUT A WINDOW, to install something, and its log afterwards.
// `configHome` is a scratch folder of its own, so an install never touches the
// settings a game runs with, and the whole of it is deleted after.
//
// IT EXITS 134 AFTER A SUCCESSFUL INSTALL: an abort in a static destructor,
// after it has logged "Successfully installed" (lessons, the PS3 notes;
// measured again 2026-09-28 on the pinned build). So the log line decides,
// never the exit code. `prlimit --core=0` (in noNetworkInstall) because every
// one of those aborts would otherwise leave a core file of a process with
// gigabytes mapped.
std::string rpcs3Headless(const Emulator& e, const std::string& configHome,
                          const std::vector<std::string>& what, const std::atomic<bool>& cancel) {
    std::vector<std::string> args = noNetworkInstall();
    args.insert(args.end(), {
        "env", "XDG_CONFIG_HOME=" + configHome, "XDG_CACHE_HOME=" + configHome,
        binaryOf(e), "--headless",
    });
    args.insert(args.end(), what.begin(), what.end());
    // Half an hour: 20 GB went in at 161 MB/s on the VM's slow disk; a USB
    // hard drive could be a fifth of that.
    const proc::Result r = proc::run(args, 30 * 60, &cancel);
    std::fprintf(stderr, "[standalone] rpcs3 %s: exit %d%s\n", what.front().c_str(), r.status,
                 r.timedOut ? " (stopped)" : "");
    return readFile(configHome + "/rpcs3/RPCS3.log");
}

// THE PS3'S SYSTEM SOFTWARE, once per console and again only when RomM's
// file changes, the way Eden's firmware is (installFirmware, in
// standalone_eden.cpp). 1.1 s and 189 MB on the A9.
bool installPs3Firmware(const Emulator& e, const std::atomic<bool>& cancel,
                        std::string* message) {
    const std::string pup = newestPup(storage::biosDir());
    const std::string note = firmwareNote(e);
    const std::string had = readFile(note);
    if (pup.empty()) {
        // Nothing on the server, or no server: whatever is installed stands.
        if (!had.empty()) return true;
        *message = "No PlayStation 3 firmware on the server";
        return false;
    }
    struct stat st;
    ::stat(pup.c_str(), &st);
    const std::string stamp =
        pup.substr(pup.find_last_of('/') + 1) + " " + std::to_string(st.st_size) + "\n";
    if (had == stamp) return true;

    const std::string scratch = home(e) + "/" + kStaging;
    removeTree(scratch);
    storage::makeDirs(scratch + "/rpcs3");
    storage::makeDirs(rpcs3Flash(e));
    writeFile(scratch + "/rpcs3/vfs.yml",
              "/dev_flash/: " + yamlQuote(rpcs3Flash(e) + "/") + "\n" +
              "/dev_hdd0/: " + yamlQuote(scratch + "/hdd0/") + "\n");
    const std::string log = rpcs3Headless(e, scratch, {"--installfw", pup}, cancel);
    removeTree(scratch);
    if (log.find("Successfully installed PS3 firmware") == std::string::npos) {
        std::fprintf(stderr, "[standalone] PS3 firmware from %s did not install\n", pup.c_str());
        *message = "Couldn't install the PlayStation 3 firmware";
        return false;
    }
    writeDoneNote(note, stamp);
    std::fprintf(stderr, "[standalone] PS3 firmware installed from %s\n", pup.c_str());
    return true;
}

// A PS3 PACKAGE, BY WHAT IT IS rather than by its name: every PKG starts
// 7F 'P' 'K' 'G'. Found 2026-09-28: Zombie Apocalypse's PKG on the reference
// server has no extension at all, and a name test would have skipped it.
bool isPkg(const std::string& path) {
    char magic[4] = {};
    std::ifstream in(path, std::ios::binary);
    return in.read(magic, 4) && std::memcmp(magic, "\x7FPKG", 4) == 0;
}

// AN UNLOCK KEY, by what its package says it is: a PS3 package's clear header
// lists what is in it, and the entry numbered 2 is its kind, 11 for a key
// (RPCS3's PKG_CONTENT_TYPE_LICENSE, Crypto/unpkg.h). A game sold as a trial
// comes with one, a few kilobytes, and is the full game with it. It installs
// one file, `<content ID>.edat`, into the PS3 user's exdata, beside where a
// licence goes, and no title folder (#748).
bool isKeyPkg(const std::string& path) {
    if (!isPkg(path)) return false;
    std::ifstream in(path, std::ios::binary);
    const auto word = [&in](std::streamoff at) -> uint32_t {
        unsigned char b[4] = {};
        in.seekg(at);
        if (!in.read(reinterpret_cast<char*>(b), 4)) return 0;
        return uint32_t{b[0]} << 24 | uint32_t{b[1]} << 16 | uint32_t{b[2]} << 8 | b[3];
    };
    std::streamoff at = word(8);
    // A header holds about a dozen entries; one that says more is not one.
    const uint32_t count = std::min<uint32_t>(word(12), 64);
    for (uint32_t i = 0; i < count && in; ++i) {
        const uint32_t id = word(at), size = word(at + 4);
        if (id == 2) return word(at + 8) == 0x0B;
        at += std::streamoff{8} + size;
    }
    return false;
}

// Moves every file ending `.edat` out of `exdata`, where a key's package put
// it, into the game's folder, where the licence is too: prepareRpcs3 gives both
// to whoever plays.
bool keepKeys(const std::string& exdata, const std::string& entryPath) {
    bool ok = true;
    for (const std::string& f : listDir(exdata))
        if (endsWithNoCase(f, ".edat") &&
            ::rename((exdata + "/" + f).c_str(), (entryPath + "/" + f).c_str()) != 0)
            ok = false;
    return ok;
}

// A PS3 PACKAGE'S CONTENT ID, from its clear header at 0x30
// ("UP0001-BLUS30463_00-SONGPACK00000001"), whose characters 7 to 15 are the
// title it installs under; empty when the file is not a package.
std::string contentId(const std::string& path) {
    char head[0x54];
    std::ifstream in(path, std::ios::binary);
    if (!in.read(head, sizeof head) || std::memcmp(head, "\x7FPKG", 4) != 0) return {};
    std::string id(head + 0x30, 0x24);
    id.erase(std::find(id.begin(), id.end(), '\0'), id.end());
    return id.size() >= 16 ? id : std::string();
}
std::string titleOf(const std::string& contentId) {
    return contentId.size() >= 16 ? contentId.substr(7, 9) : std::string();
}

// THE GAME'S OWN TITLE, for the log lines about its DLC and updates (#181): a
// disc image's, read by Sigil; or its own package's, the largest at the top
// of the folder; or the installed game's folder name. Empty when none says.
std::string gameTitle(const std::string& entryPath) {
    const std::string boot = bootPath(entryPath);
    if (endsWithNoCase(boot, ".iso")) {
        sigil_options opts{};
        opts.struct_version = SIGIL_OPTIONS_V1;
        sigil_result r{};
        r.struct_version = SIGIL_RESULT_V4;
        if (sigil_extract_from_path(boot.c_str(), SIGIL_PLATFORM_PS3, &opts, &r) != SIGIL_OK) return {};
        std::string id = r.title_id;
        id.erase(std::remove(id.begin(), id.end(), '-'), id.end());
        return id;
    }
    int64_t most = -1;
    std::string title;
    for (const std::string& name : listDir(entryPath)) {
        struct stat st;
        const std::string p = entryPath + "/" + name;
        if (name[0] != '.' && ::stat(p.c_str(), &st) == 0 && S_ISREG(st.st_mode) && st.st_size > most &&
            !isKeyPkg(p))
            if (const std::string t = titleOf(contentId(p)); !t.empty()) {
                most = st.st_size;
                title = t;
            }
    }
    if (!title.empty() || boot.empty()) return title;
    const std::string dir = boot.substr(0, boot.size() - std::string("/USRDIR/EBOOT.BIN").size());
    return dir.substr(dir.find_last_of('/') + 1);
}

// Whether `<content ID>.rap`, a DLC's licence, is in the game's folder, its
// `dlc/` or its `update/`, where placeLicences takes licences from.
bool hasLicence(const std::string& entryPath, const std::string& contentId) {
    for (const std::string sub : {"", "/dlc", "/update"})
        for (const std::string& f : listDir(entryPath + sub))
            if (f.size() == contentId.size() + 4 && endsWithNoCase(f, ".rap") &&
                strncasecmp(f.c_str(), contentId.c_str(), contentId.size()) == 0)
                return true;
    return false;
}

// EVERY PACKAGE IN THE GAME'S FOLDER, installed into it, then deleted: the
// game's own first, largest first (the game before its key, or before an
// update kept loose beside it); then its updates from `update/`; then its
// DLC from `dlc/` (#181). RPCS3 installs into its hard drive's game/<title
// ID>, and a key into its user's exdata; that drive is pointed at a staging
// folder inside the game's own, so the result is on the same disk and moves
// into place with a rename, never a copy.
//
// UPDATES GO IN THE ORDER RPCS3 TAKES THEM, never by name or size: each
// update names the version it must go on (TARGET_APP_VER in its PARAM.SFO),
// and RPCS3 refuses one that does not fit (Crypto/unpkg.cpp,
// check_target_app_version). So every update not yet in is tried, and tried
// again while any went in, until a round takes none: 1.21, 1.19, 1.20 end at
// 1.21, and with 1.20 missing they stop at 1.19 and the game plays there.
// Measured with fake packages 2026-12-04 (updates-dlc-181-kit/fake-files).
// The game always goes first: an update installed before its game is
// silently undone by it. A refused update stays in `update/`, noted, and is
// tried again only once another goes in. A refused update or DLC never stops
// the game.
//
// A PACKAGE THE NOTE ALREADY HOLDS is here again because it may be a key
// (installedFile): one that is, is installed for its key, and one that is not
// is only deleted, since RPCS3 refuses an update it already has and the game
// would fail with it.
//
// A GAME ALREADY INSTALLED goes back into staging first, so a later update
// lands on top of it rather than beside it. AN INTERRUPTED INSTALL leaves its
// staging behind, and nothing else would clean it (lessons, the PS3 notes),
// so it is deleted before starting.
//
// WHAT BECAME OF EACH UPDATE AND DLC this time goes into `said`, by its name
// in the game's folder, for the log (sayExtras): installed and its version,
// or refused with RPCS3's reason; a DLC with no licence beside it, or one
// whose content ID names another title than the game's (installed all the
// same: Rock Band 3 reads Rock Band's song packs, BLUS30050).
bool installPackages(const Emulator& e, const std::string& entryPath,
                     const std::atomic<bool>& cancel, std::string* message,
                     std::map<std::string, std::string>* said) {
    // Packages by their name relative to the game's folder ("update/x.pkg").
    const auto packagesIn = [&entryPath](const std::string& sub) {
        std::vector<std::pair<int64_t, std::string>> out;
        const std::string dir = sub.empty() ? entryPath : entryPath + "/" + sub;
        for (const std::string& name : listDir(dir)) {
            struct stat st;
            const std::string rel = sub.empty() ? name : sub + "/" + name;
            const std::string p = entryPath + "/" + rel;
            if (name[0] != '.' && ::stat(p.c_str(), &st) == 0 && S_ISREG(st.st_mode) && isPkg(p))
                out.emplace_back(st.st_size, rel);
        }
        return out;
    };
    std::vector<std::pair<int64_t, std::string>> pkgs = packagesIn("");
    const std::vector<std::pair<int64_t, std::string>> ups = packagesIn("update");
    const std::vector<std::pair<int64_t, std::string>> dlcs = packagesIn("dlc");
    if (pkgs.empty() && ups.empty() && dlcs.empty()) return true;
    std::sort(pkgs.begin(), pkgs.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    const std::string game = gameTitle(entryPath);   // before the install moves it
    // What a package that went in says beyond its version: another title's.
    const auto beside = [&game](const std::string& title) {
        return game.empty() || title.empty() || title == game
                   ? std::string()
                   : ", though it names " + title + ", not this game's " + game;
    };

    const std::string staging = entryPath + "/" + kStaging;
    const std::string games = staging + "/hdd0/game";
    removeTree(staging);
    storage::makeDirs(staging + "/rpcs3");
    storage::makeDirs(games);
    writeFile(staging + "/rpcs3/vfs.yml",
              "/dev_hdd0/: " + yamlQuote(staging + "/hdd0/") + "\n" +
              "/dev_flash/: " + yamlQuote(rpcs3Flash(e) + "/") + "\n");
    std::vector<std::string> hadBefore;
    for (const std::string& name : listDir(entryPath))
        if (isFile(entryPath + "/" + name + "/PARAM.SFO") &&
            ::rename((entryPath + "/" + name).c_str(), (games + "/" + name).c_str()) == 0)
            hadBefore.push_back(name);

    std::string note = readFile(entryPath + "/" + kInstalledNote);
    // One package into staging: true when RPCS3 says it went in. `why` gets
    // the version it names when it went in, and RPCS3's own reason when it
    // did not ("... does not match the target app version (01.20)").
    const auto install = [&](const std::string& name, std::string* why) {
        const std::string pkg = entryPath + "/" + name;
        const std::string log = rpcs3Headless(e, staging, {"--installpkg", pkg}, cancel);
        // "Successfully installed <path> (title_id=NPEA00014, title=...,
        // version=01.05)." on its own line (rpcs3qt/main_window.cpp).
        if (const size_t ok = log.find("Successfully installed " + pkg);
            ok != std::string::npos && !cancel.load()) {
            if (why) {
                why->clear();
                const size_t line = log.find('\n', ok);
                const size_t v = log.find("version=", ok);
                if (v != std::string::npos && v < line) {
                    const size_t end = log.find_first_of(",)\n", v);
                    *why = log.substr(v + 8, end == std::string::npos ? std::string::npos : end - v - 8);
                }
            }
            return true;
        }
        if (why) {   // the installer's last error line, "·E ... {PKG Installer} PKG: <reason>"
            why->clear();
            for (size_t at = log.find("{PKG Installer} PKG: "); at != std::string::npos;
                 at = log.find("{PKG Installer} PKG: ", at + 1)) {
                const size_t line = log.rfind('\n', at) + 1, end = log.find('\n', at);
                if (log.find("\xC2\xB7" "E ", line) < at)
                    *why = log.substr(at + 21, end == std::string::npos ? std::string::npos : end - at - 21);
            }
        }
        std::fprintf(stderr, "[standalone] %s did not install%s%s\n", pkg.c_str(),
                     why && !why->empty() ? ": " : "", why ? why->c_str() : "");
        return false;
    };
    bool ok = true, keys = true;
    for (const auto& [bytes, name] : pkgs) {
        const std::string pkg = entryPath + "/" + name;
        const std::string line = std::to_string(bytes) + " " + name;
        const bool again = noteHas(note, line);
        if (again && !isKeyPkg(pkg)) continue;
        if (!install(name, nullptr)) {
            if (again && !cancel.load()) {   // the game is installed and plays as it did
                keys = false;
                continue;
            }
            ok = false;
            break;
        }
        if (!again) note += line + "\n";
        std::fprintf(stderr, "[standalone] installed %s (%lld bytes)\n", name.c_str(),
                     static_cast<long long>(bytes));
    }
    // The updates, round after round, then the DLC, once each.
    std::vector<std::pair<int64_t, std::string>> left;
    bool newOne = false;
    for (const auto& u : ups) {
        const std::string line = std::to_string(u.first) + " " + u.second;
        if (noteHas(note, line)) continue;
        if (noteHas(note, "refused " + line)) {
            left.push_back(u);
            continue;
        }
        left.insert(left.begin(), u);   // never tried: this round
        newOne = true;
    }
    for (bool took = ok && newOne; took && !cancel.load();) {
        took = false;
        for (size_t i = 0; i < left.size();) {
            std::string why;
            if (!install(left[i].second, &why)) {
                (*said)[left[i].second] = "left out: RPCS3 refused it" + (why.empty() ? "" : ": " + why);
                ++i;
                continue;
            }
            const std::string line = std::to_string(left[i].first) + " " + left[i].second;
            if (const size_t at = note.find("refused " + line + "\n");
                at != std::string::npos && (at == 0 || note[at - 1] == '\n'))
                note.erase(at, line.size() + 9);
            note += line + "\n";
            (*said)[left[i].second] = "used: installed now" + (why.empty() ? "" : ", version " + why) +
                                      beside(titleOf(contentId(entryPath + "/" + left[i].second)));
            left.erase(left.begin() + static_cast<long>(i));
            took = true;
        }
    }
    for (const auto& u : left) {
        const std::string line = "refused " + std::to_string(u.first) + " " + u.second;
        if (!noteHas(note, line)) note += line + "\n";
    }
    for (const auto& [bytes, name] : ok ? dlcs : decltype(dlcs){}) {
        const std::string line = std::to_string(bytes) + " " + name;
        if (noteHas(note, line) || noteHas(note, "refused " + line) || cancel.load()) continue;
        const std::string id = contentId(entryPath + "/" + name);
        std::string why;
        const bool in = install(name, &why);
        note += (in ? "" : "refused ") + line + "\n";
        std::string& what = (*said)[name];
        what = in ? "used: installed now" + beside(titleOf(id))
                  : "left out: RPCS3 refused it" + (why.empty() ? "" : ": " + why);
        if (in && !id.empty() && !hasLicence(entryPath, id))
            what += "; no licence (" + id + ".rap) beside it, so it plays only if it needs none";
    }
    if (ok && !keepKeys(staging + "/hdd0/home/" + kPs3User + "/exdata", entryPath)) {
        std::fprintf(stderr, "[standalone] could not keep the unlock key in %s\n",
                     entryPath.c_str());
        ok = false;
    }
    if (keys && !noteHas(note, kKeysKept)) note += std::string(kKeysKept) + "\n";

    // WHAT CAME OUT, back into the game's folder: every title directory with
    // its PARAM.SFO. RPCS3 also makes TEST12345 and a lock folder on any new
    // hard drive, which are not the game. AFTER A FAILURE only what was
    // installed before goes back: a half-installed new title in the folder
    // would be found by bootPath and started, offline, as if it were whole.
    for (const std::string& name : listDir(games)) {
        const bool keep = ok || std::find(hadBefore.begin(), hadBefore.end(), name) !=
                                    hadBefore.end();
        if (keep && isFile(games + "/" + name + "/PARAM.SFO"))
            ::rename((games + "/" + name).c_str(), (entryPath + "/" + name).c_str());
    }
    removeTree(staging);
    if (!ok) {
        *message = "Couldn't install this game";
        return false;
    }
    // Only now: a PKG is deleted once the game it became is in place. A
    // refused update stays, to be tried again when another arrives.
    writeInstalledNote(entryPath + "/" + kInstalledNote, note);
    for (const auto& list : {pkgs, ups, dlcs})
        for (const auto& [bytes, name] : list)
            if (noteHas(note, std::to_string(bytes) + " " + name))
                ::unlink((entryPath + "/" + name).c_str());
    return true;
}

// ONE LINE PER UPDATE AND DLC FILE AT EVERY PLAY (updates::say, #181): what
// this Play did with it (`said`, from installPackages), or else what the
// installed note says an earlier Play did. A file the note does not name
// was not tried: the game itself did not install.
void sayExtras(const std::string& entryPath, const std::map<std::string, std::string>& said) {
    const std::string note = readFile(entryPath + "/" + kInstalledNote);
    std::map<std::string, std::string> what;   // name in the folder, what became of it
    std::istringstream in(note);
    for (std::string l; std::getline(in, l);) {
        const bool refused = l.rfind("refused ", 0) == 0;
        const size_t sp = l.find(' ', refused ? 8 : 0);
        const std::string name = sp == std::string::npos ? "" : l.substr(sp + 1);
        if (name.rfind("update/", 0) != 0 && name.rfind("dlc/", 0) != 0) continue;
        what[name] = !refused ? "used: installed at an earlier Play"
                     : name[0] == 'u'
                         ? "left out: RPCS3 refused it at an earlier Play; tried again when another "
                           "update comes"
                         : "left out: RPCS3 refused it at an earlier Play";
    }
    for (const std::string sub : {"update", "dlc"})
        for (const std::string& f : listDir(entryPath + "/" + sub)) {
            const std::string rel = sub + "/" + f;
            if (f[0] == '.' || !isFile(entryPath + "/" + rel) || what.count(rel)) continue;
            what[rel] = endsWithNoCase(f, ".rap") || endsWithNoCase(f, ".edat")
                            ? "used: a licence, placed for whoever plays"
                        : !isPkg(entryPath + "/" + rel) ? "left out: not a PS3 package"
                                                        : "left out: not tried, the game did not install";
        }
    for (const auto& [name, w] : said) what[name] = w;
    // Updates first, then DLC, as they go in.
    for (const bool up : {true, false})
        for (const auto& [name, w] : what)
            if ((name[0] == 'u') == up) updates::say(entryPath, name, w);
}

// THE LICENCE AND THE UNLOCK KEY, where RPCS3 says they must be: exdata, with
// lower-case endings (its own errors, Crypto/unself.cpp). They stay in the
// game's folder too, so a second person gets them. A DLC's licence comes in
// `dlc/` beside its package (#181).
void placeLicences(const std::string& entryPath, const std::string& exdata) {
    for (const std::string sub : {"", "/dlc", "/update"})
        for (const std::string& f : listDir(entryPath + sub))
            for (const std::string ending : {".rap", ".edat"})
                if (endsWithNoCase(f, ending.c_str()))
                    placeFile(entryPath + sub + "/" + f,
                              exdata + "/" + f.substr(0, f.size() - ending.size()) + ending);
}

// THE CONSOLE'S SETTINGS FOR RPCS3, written whole before every start: every
// one is a box, a pause or a hint that would otherwise land on the
// television. Names from Emu/system_config.h. Everything else is RPCS3's
// default, which is what RetroArch-style "it just works" means for it.
constexpr const char* kRpcs3Settings =
    "Miscellaneous:\n"
    "  Automatically start games after boot: true\n"
    "  Exit RPCS3 when process finishes: true\n"
    "  Pause emulation on RPCS3 focus loss: false\n"
    "  Start games in fullscreen mode: true\n"
    "  Prevent display sleep while running games: true\n"
    "  Show trophy popups: false\n"
    "  Show RPCN popups: false\n"
    "  Show shader compilation hint: false\n"
    "  Show PPU compilation hint: false\n"
    "  Show autosave/autoload hint: false\n"
    "  Show pressure intensity toggle hint: false\n"
    "  Show analog limiter toggle hint: false\n"
    "  Show mouse and keyboard toggle hint: false\n"
    "  Show capture hints: false\n";

}  // namespace

// EACH PLAYER'S CONTROLS, on their virtual controller (vpad.h), found by its
// NAME: RPCS3's evdev handler matches a device by the name it reports, so
// there are no numbers to get wrong. The buttons are RPCS3's names for the
// evdev codes the virtual controller sends (Input/evdev_joystick_handler.h),
// laid out by POSITION as a DualShock 3 is.
//
// SQUARE IS "Y" AND TRIANGLE IS "X", and that is not a slip. The virtual
// controller sends the west button as BTN_WEST and the north as BTN_NORTH,
// which are the same codes Linux also calls BTN_Y and BTN_X, and RPCS3 names
// the codes by those older words. Its own default (Square "X") suits pads
// whose drivers send by label rather than position. Players past `players`
// are unplugged, or a game would see four pads.
//
// AND THEIR TILT (#683), from the motion device beside the controller
// (vpad.h): RPCS3's "Buddy Device", found by name the same way
// (Input/evdev_joystick_handler.cpp, add_motion_device). Its four sensors are
// a DualShock 3's, the accelerometer's X, Y and Z, and G, the yaw rate, on RY,
// which is RPCS3's own default for G; the device already speaks the
// DualShock 3's units, so nothing is mirrored or shifted. Every PS3 game gets
// them. A player whose pad has no sensor has no motion device, and "Null",
// RPCS3's word for none, leaves that player's pad lying still as before.
//
// A PLAYER HOLDING A GUITAR (guitar.h) is told so: the pad's class, vendor
// and product are a PS3 guitar's, which RPCS3 hands the game
// (Emu/Io/pad_config.h, "Device Class Type", "Vendor ID", "Product ID"), the
// Rock Band one, or the Guitar Hero one for the two games made before the
// series shared instruments (guitar::rpcs3For); and Square and Triangle are
// where that guitar has its yellow and blue frets. Its virtual controller already sends the guitar's shape (vpad.h).
std::string rpcs3Controls(int players, const std::string& title) {
    const guitar::Rpcs3Guitar kind = guitar::rpcs3For(title);
    std::string out;
    for (int p = 1; p <= 7; ++p) {
        out += "Player " + std::to_string(p) + " Input:\n";
        if (p > players || p > cab::vpad::kMaxPlayers) {
            out += "  Handler: \"Null\"\n  Device: \"Null\"\n";
            continue;
        }
        out += "  Handler: Evdev\n";
        out += "  Device: " + yamlQuote("CabinetOS player " + std::to_string(p)) + "\n";
        const std::string motion = cab::vpad::motionName(p - 1);
        out += "  Buddy Device: " + yamlQuote(motion.empty() ? std::string("Null") : motion) + "\n";
        out += "  Config:\n";
        const bool holdsGuitar = cab::vpad::carriesGuitar(p - 1);
        const char* map[][2] = {
            {"Left Stick Left", "LX-"},   {"Left Stick Down", "LY+"},
            {"Left Stick Right", "LX+"},  {"Left Stick Up", "LY-"},
            {"Right Stick Left", "RX-"},  {"Right Stick Down", "RY+"},
            {"Right Stick Right", "RX+"}, {"Right Stick Up", "RY-"},
            {"Start", "Start"},           {"Select", "Select"},
            {"PS Button", "Mode"},
            {"Square", holdsGuitar ? kind.square : "Y"},
            {"Cross", "A"},
            {"Circle", "B"},
            {"Triangle", holdsGuitar ? kind.triangle : "X"},
            {"Left", "Hat0 X-"},          {"Down", "Hat0 Y+"},
            {"Right", "Hat0 X+"},         {"Up", "Hat0 Y-"},
            {"R1", "TR"},                 {"R2", "RZ+"},
            {"R3", "Thumb R"},            {"L1", "TL"},
            {"L2", "LZ+"},                {"L3", "Thumb L"},
        };
        for (const auto& m : map) out += std::string("    ") + m[0] + ": " + yamlQuote(m[1]) + "\n";
        const char* sensors[][2] = {
            {"Motion Sensor X", "X"}, {"Motion Sensor Y", "Y"},
            {"Motion Sensor Z", "Z"}, {"Motion Sensor G", "RY"},
        };
        for (const auto& s : sensors)
            out += std::string("    ") + s[0] + ":\n      Axis: " + yamlQuote(s[1]) +
                   "\n      Mirrored: false\n      Shift: 0\n";
        if (holdsGuitar) out += guitar::rpcs3Lines(kind);
    }
    return out;
}

// --- Light guns (#575): RPCS3's Move as a gun ----------------------------------
//
// RPCS3 OFFERS TWO WAYS TO PLAY A GUN GAME at our pin (rpcs3/Emu/Io and
// rpcs3/Emu/Cell/Modules/cellGem.cpp at 1707d7fc): the USB guns, GunCon 3 and
// the Top Shots, whose aim it takes from the pointer in its one window, so
// one gun at most; and the PlayStation Move as a gun, `Move: Gun`, which reads
// light guns itself, each a Move controller, up to four. The console takes the
// second, as Batocera does: it alone takes two guns, each with its own aim.
// A game made for the GunCon 3 alone does not see it and plays with pads
// (docs/decisions/2026-11-28-ps3-guns-as-playstation-move.md).
//
// WHAT RPCS3 TAKES FOR A GUN (Emu/Io/evdev_gun_handler.cpp, init), once in
// each of a game's programs, as the game first asks for a Move (cellGemInit):
// udev's list of the input nodes it marks ID_INPUT_MOUSE, event, mouse and
// joystick nodes alike, CUT AT THE FIRST EIGHT in udev's order, which is by
// their paths in /sys (max_devices); then those eight by their nodes' names,
// every event node before any joystick or mouse node and the event nodes by
// number, each it can open with absolute X and Y and a key a Move, gun 1 the
// first. A node it cannot open, or that is no event node, still takes one of
// the eight. On the reference console udev marks so Sunshine's virtual
// keyboard and two mice, each Sinden's own mouse, and each virtual gun; all
// but the keyboard have a mouse node beside the event node, and Sunshine's
// absolute mouse and each virtual gun a joystick node too. With only the other
// mice's event nodes hidden, the first eight on 2026-11-29 were the Sindens' and
// Sunshine's mouse nodes, Sunshine's joystick node and gun 1's three, so
// gun 2's were never reached and player 2 had no Move (RPCS3's log: eight
// "Lightgun: found device" lines, "Adding device 0" for gun 1 alone). And
// the Sindens' event nodes, which the console's user can open
// (72-cabinetos-light-gun.rules), numbered before any virtual gun's, would
// make the two real guns Move 1 and Move 2, and they tell it nothing, since
// the console holds them (lightgun.h). So in its world every input node udev
// marks a mouse but the virtual guns' event nodes has an empty udev entry
// (rpcs3HiddenMice), and it finds the two virtual guns alone (vgun.h), gun 1
// first: made first, gun 1's node has the lower number. A virtual gun's own
// mouse and joystick nodes that udev has not marked yet as RPCS3 starts are
// left in its list: with both guns' event nodes that is six at most, inside
// the eight, and the event nodes come first.
//
// ITS SETTINGS (rpcs3GunLines): Move as a gun; the camera a fake PS Eye,
// since a Move game looks for the camera a Move is seen by (Batocera's RPCS3
// launcher sets the same two); and no cursor of its own
// (docs/decisions/2026-11-28-no-crosshair-in-light-gun-games.md). The Move's
// buttons are codes RPCS3 fixes, which the virtual guns send
// (vgun::Layout::Ps3Move). The aim is the whole screen, which a PS3 game's
// picture fills, and a gun at an edge of it is past the edge: RPCS3 turns
// that into a Move aimed off the screen itself (pos_to_gem_state, "Time
// Crisis 4 needs this"), which is a reload where a game takes one there.
//
// THE PS3'S OWN BOXES (save data, a message to press Cross) read a pad and
// never a Move: RPCS3's own read its pad handlers' pads alone
// (Emu/RSX/Overlays/overlays.cpp, run_input_loop). So with only guns and no
// pad on, player 1 keeps their virtual controller in the controls
// (controllersFor), and gun 1's front right presses its Cross as well as the
// Move's, as gun 1's Start, Select and D-pad already press its own
// (gunPadPresses, App::gunsOnPads). With a pad on, nothing of that.

std::string rpcs3GunLines(bool guns) {
    if (!guns) return "";
    return "Input/Output:\n"
           "  Move: Gun\n"
           "  Camera: Fake\n"
           "  Camera type: PS Eye\n"
           "  Show move cursor: false\n";
}

std::vector<std::string> rpcs3HiddenMice(const std::string& sysInput, const std::string& udevData,
                                         std::vector<std::string>* guns) {
    auto trim = [](std::string v) {
        while (!v.empty() && (v.back() == '\n' || v.back() == ' ')) v.pop_back();
        return v;
    };
    char ids[kGunCount][5];
    for (int n = 0; n < kGunCount; ++n)
        std::snprintf(ids[n], sizeof ids[n], "%04x", cab::vgun::product(n));
    char vendor[5];
    std::snprintf(vendor, sizeof vendor, "%04x", cab::vgun::kVendor);
    std::vector<std::string> hidden;
    std::string ours[kGunCount];
    for (const std::string& node : listDir(sysInput)) {
        // An input device itself (inputN) has no node, so it takes none of
        // RPCS3's eight.
        const std::string dev = trim(readFile(sysInput + "/" + node + "/dev"));
        if (dev.empty()) continue;
        const std::string entry = udevData + "/c" + dev;
        if (("\n" + readFile(entry)).find("\nE:ID_INPUT_MOUSE=1\n") == std::string::npos) continue;
        const std::string id = sysInput + "/" + node + "/device/id/";
        int gun = -1;
        if (node.rfind("event", 0) == 0 && trim(readFile(id + "vendor")) == vendor)
            for (int n = 0; n < kGunCount; ++n)
                if (trim(readFile(id + "product")) == ids[n]) gun = n;
        if (gun >= 0) ours[gun] = node;
        else hidden.push_back(entry);
    }
    std::sort(hidden.begin(), hidden.end());
    if (guns) {
        guns->clear();
        if (!ours[0].empty() && !ours[1].empty()) guns->assign(ours, ours + kGunCount);
    }
    return hidden;
}

void rpcs3Args(std::vector<std::string>& full, const Emulator& e, const std::string& romPath,
               bool guns) {
    if (guns) {
        std::vector<std::string> nodes;
        const std::vector<std::string> hidden =
            rpcs3HiddenMice("/sys/class/input", "/run/udev/data", &nodes);
        const std::string empty = rpcs3Config(e) + "/.no-udev-entry";
        writeFile(empty, "");
        std::vector<std::string> binds;
        for (const std::string& h : hidden) binds.insert(binds.end(), {"--ro-bind", empty, h});
        for (size_t i = 0; i < full.size(); ++i) {
            if (full[i] != "--") continue;
            full.insert(full.begin() + static_cast<long>(i), binds.begin(), binds.end());
            break;
        }
        // Which Move each gun is: RPCS3 numbers them by their nodes' numbers.
        auto number = [](const std::string& node) { return std::atoi(node.c_str() + 5); };
        if (nodes.size() == kGunCount && number(nodes[0]) < number(nodes[1]))
            std::fprintf(stderr, "[lightgun] RPCS3's Moves are the virtual guns alone, gun 1 on %s "
                                 "and gun 2 on %s; %zu other mouse nodes hidden from it\n",
                         nodes[0].c_str(), nodes[1].c_str(), hidden.size());
        else if (nodes.size() == kGunCount)
            std::fprintf(stderr, "[lightgun] gun 2's node %s came before gun 1's %s: RPCS3 makes "
                                 "gun 2 player 1's Move\n", nodes[1].c_str(), nodes[0].c_str());
        else
            std::fprintf(stderr, "[lightgun] the virtual guns had no udev entry yet as RPCS3 "
                                 "started; it looks for them when the game first asks for a "
                                 "Move; %zu other mouse nodes hidden from it\n", hidden.size());
    }
    // A DISC GAME'S UPDATE AND DLC (#181): installed into the game's folder
    // beside the disc image (installPackages), and read by RPCS3 from its
    // hard drive's game/<title ID>, which is this person's save folder. So
    // each one is bound there for the run, never linked: RPCS3 does not
    // follow a link there (measured 2026-11-24), and a bind is not on the
    // disk the save walk reads. The drive is the one prepareRpcs3 wrote.
    if (endsWithNoCase(romPath, ".iso")) {
        const std::string entry = romPath.substr(0, romPath.find_last_of('/'));
        const std::string vfs = readFile(rpcs3Config(e) + "/vfs.yml");
        const size_t at = vfs.find("/dev_hdd0/: ");
        std::string hdd0 = at == std::string::npos ? "" : vfs.substr(at + 12, vfs.find('\n', at) - at - 12);
        if (hdd0.size() >= 2 && hdd0.front() == '"') hdd0 = hdd0.substr(1, hdd0.size() - 2);
        std::vector<std::string> binds;
        for (const std::string& name : hdd0.empty() ? std::vector<std::string>{} : listDir(entry)) {
            if (name[0] == '.' || !isFile(entry + "/" + name + "/PARAM.SFO")) continue;
            const std::string at0 = hdd0 + "game/" + name;
            storage::makeDirs(at0);
            binds.insert(binds.end(), {"--bind", entry + "/" + name, at0});
            std::fprintf(stderr, "[standalone] %s is the disc's hard-drive part, bound at %s\n",
                         name.c_str(), at0.c_str());
        }
        for (size_t i = 0; i < full.size() && !binds.empty(); ++i) {
            if (full[i] != "--") continue;
            full.insert(full.begin() + static_cast<long>(i), binds.begin(), binds.end());
            break;
        }
    }
    full.insert(full.end(), {"--no-gui", "--fullscreen", romPath});
}

bool prepareRpcs3(const Emulator& e, const std::string& entryPath, const std::string& saveDir,
                  const std::string& player, const std::string& title, int players,
                  quality::Level level, bool guns, bool* missing, std::string* err) {
    // Which update this person's saves are made on (updates::noteSaveUpdate,
    // #181): the version the game's own installed folder says, once an
    // update is in.
    {
        const bool updated = readFile(entryPath + "/" + kInstalledNote).find(" update/") != std::string::npos;
        const std::string id = gameTitle(entryPath);
        const std::string sfo = id.empty() ? "" : readFile(entryPath + "/" + id + "/PARAM.SFO");
        const std::string ver = lightgun::sfoValue(std::vector<uint8_t>(sfo.begin(), sfo.end()), "APP_VER");
        updates::noteSaveUpdate(saveDir, updated && !ver.empty() ? "update version " + ver : "no update file");
    }
    // The download installs it; without it RPCS3 opens its own "no firmware"
    // box over the game, so the console refuses first.
    if (readFile(firmwareNote(e)).empty()) {
        *missing = true;
        return false;
    }
    const std::string config = rpcs3Config(e);
    storage::makeDirs(config + "/GuiConfigs");
    storage::makeDirs(config + "/input_configs/global");

    // THIS PERSON'S HARD DRIVE FOR THIS GAME, as Eden's save folder is: the
    // game's saves, its licence and its trophies, and nobody else's.
    const std::string hdd0 = saveDir + "/hdd0";
    const std::string user = hdd0 + "/home/" + kPs3User;
    storage::makeDirs(user + "/savedata");
    storage::makeDirs(user + "/exdata");
    // The name some games show, cut to the PS3's sixteen bytes at a whole
    // character.
    std::string name = player.empty() ? std::string("Player") : player;
    if (name.size() > 16) {
        size_t cut = 16;
        while (cut > 0 && (static_cast<unsigned char>(name[cut]) & 0xC0) == 0x80) --cut;
        name.resize(cut);
    }
    writeFile(user + "/localusername", name);
    placeLicences(entryPath, user + "/exdata");

    const std::string vfs = "/dev_hdd0/: " + yamlQuote(hdd0 + "/") + "\n" +
                            "/dev_flash/: " + yamlQuote(rpcs3Flash(e) + "/") + "\n";
    const std::string gui = config + "/GuiConfigs/CurrentSettings.ini";
    const std::string gui_text = applyIni(readFile(gui), {
        // "Exit Game?" on the close the console sends, and the welcome.
        {"main_window", "confirmationBoxExitGame", "false"},
        {"main_window", "confirmationBoxBootGame", "false"},
        {"main_window", "infoBoxEnabledWelcome", "false"},
        {"main_window", "infoBoxEnabledInstallPKG", "false"},
        {"main_window", "infoBoxEnabledInstallPUP", "false"},
        {"main_window", "confirmationObsoleteCfg", "false"},
    }, /*withDefaults=*/false);
    // VSYNC ON (#209, MMagTech 2026-10-04), off by RPCS3's default. Under
    // gamescope a frame shown without it waits in a one-picture mailbox and
    // the next replaces it, so some never reach the screen (PS2 lost 4 in
    // 60, #226). With it they queue. On a VRR television it costs nothing.
    // The key is "VSync Mode" (Disabled, Adaptive, Full) in the pinned RPCS3
    // (Emu/system_config.h); a "VSync: true" line is ignored. Full is FIFO;
    // Adaptive asks for mailbox first (VK/vkutils/swapchain.cpp).
    const std::string video = "Video:\n  VSync Mode: Full\n" + quality::rpcs3(level);
    // The RPCS3 team's entry for this game comes from the image's snapshot
    // (kImageDatabase), copied here only when it differs. A copy left by an
    // image that carried one goes when this image does not, so RPCS3 never
    // reads a snapshot older than the image.
    const std::string database = config + "/GuiConfigs/config_database.dat";
    const bool imageHasDatabase = isFile(kImageDatabase);
    if (!imageHasDatabase) ::unlink(database.c_str());
    // A LIGHT-GUN GAME's Move reads the virtual guns (rpcs3GunLines); any
    // other game's settings say nothing of the Move, the camera or a mouse,
    // which is RPCS3's own none of each.
    if (!writeFile(config + "/vfs.yml", vfs) || !writeFile(config + "/config.yml",
                   std::string(kRpcs3Settings) + video + rpcs3GunLines(guns)) ||
        !writeFile(gui, gui_text) ||
        !writeFile(config + "/input_configs/global/Default.yml", rpcs3Controls(players, title)) ||
        (imageHasDatabase && !placeFile(kImageDatabase, database))) {
        *err = "could not write RPCS3's settings in " + config;
        return false;
    }
    // Its list of games held outside its hard drive, one line per game it
    // has started; every game here is, so it would only ever grow.
    ::unlink((config + "/games.yml").c_str());
    return true;
}

// What installGame does for a PS3 game, on the download worker: the system
// software, then every package in the folder, then what to start.
bool installRpcs3(const Emulator& e, const std::string& entryPath,
                  const std::atomic<bool>& cancel, std::string* romPath, std::string* message) {
    if (!installPs3Firmware(e, cancel, message)) return false;
    std::map<std::string, std::string> said;
    const bool installed = installPackages(e, entryPath, cancel, message, &said);
    sayExtras(entryPath, said);
    if (!installed) return false;
    *romPath = bootPath(entryPath);
    if (romPath->empty()) {
        std::fprintf(stderr, "[standalone] nothing to start in %s\n", entryPath.c_str());
        *message = "Couldn't open this game's file";
        return false;
    }
    return true;
}

// A PS3 GAME WHOSE INSTALLED UPDATE OR DLC LEFT ROMM (#181, MMagTech's pick
// 2026-12-04): what RPCS3 installed cannot be taken back out of the game, so
// the game's install is removed and done again from what RomM lists now.
// Every title folder in the game's folder goes (the installed game, its
// updates and DLC, each a folder with PARAM.SFO), and the installed note
// with them, so the next install fetches and puts in the game first, then
// the updates by the version inside, then the DLC. A disc image stays (it
// is the game, never installed) and so does the compile cache (rpcs3/).
// Saves and licences are this person's, under users/, and are not touched.
// An update RPCS3 refused was never in the game: its note line just goes.
bool rpcs3ReinstallIfGone(const std::string& entryPath, const std::vector<std::string>& listed) {
    const std::string notePath = entryPath + "/" + kInstalledNote;
    const std::string note = readFile(notePath);
    std::string kept, gone;
    std::istringstream in(note);
    for (std::string l; std::getline(in, l);) {
        const bool refused = l.rfind("refused ", 0) == 0;
        const std::string line = refused ? l.substr(8) : l;
        const size_t sp = line.find(' ');
        const std::string name = sp == std::string::npos ? "" : line.substr(sp + 1);
        if ((name.rfind("update/", 0) == 0 || name.rfind("dlc/", 0) == 0) &&
            std::find(listed.begin(), listed.end(), line) == listed.end()) {
            if (!refused && gone.empty()) gone = name;
            if (refused) continue;
        }
        kept += l + "\n";
    }
    if (gone.empty()) {
        if (kept != note) writeInstalledNote(notePath, kept);
        return false;
    }
    for (const std::string& name : listDir(entryPath))
        if (name[0] != '.' && isFile(entryPath + "/" + name + "/PARAM.SFO"))
            removeTree(entryPath + "/" + name);
    ::unlink(notePath.c_str());
    updates::say(entryPath, gone,
                 "no longer on the server as it was installed, so the game's install is removed "
                 "and done again from what RomM lists now");
    return true;
}

}  // namespace cab::standalone::detail
