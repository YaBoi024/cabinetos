// PlayStation 4, through shadPS4 in the image (cores/build-shadps4.sh): its
// settings and people, and the game with its update and add-ons, before every
// start (prepareShadps4), its command line (shadps4Args), and the last whole
// copy of each save (shadps4KeepSaves, shadps4MendSaves). #710.
//
// WHERE THINGS ARE. shadPS4 keeps everything under XDG_DATA_HOME/shadPS4, in
// its home here, shared by every game and person: its settings, its log and
// its shader caches, none of which is progress. The people's folders, with
// their saves and trophies, are `<saveDir>/home` (its `home_dir`), this
// person's folder for this game, so two people and two games never share one.
// What travels is `<user>/savedata/` in shadPS4's own layout, which drops into
// any shadPS4's `home`; the trophies stay on the console.
//
// NOTHING IS UNPACKED OR COPIED. A game is a `.zar` (docs/decisions/
// 2026-12-28-ps4-games-are-zar-only.md), which shadPS4 reads as it is, and its
// update and add-ons are `.zar` files handed over as links.

#include "standalone_internal.h"

#include "dirsave.h"
#include "fileio.h"
#include "gpu.h"
#include "lightgun_games.h"
#include "proc.h"
#include "storage.h"
#include "updates.h"
#include "vpad.h"
#include "xex.h"
#include "zarchive.h"

#include <fcntl.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <vector>

namespace cab::standalone::detail {

namespace {

// shadPS4's four people, one a controller, by the numbers it gives them and
// the names of their folders. Player 1 is the first, whose name a game shows.
constexpr const char* kPs4Users[] = {"1000", "1001", "1002", "1003"};

std::string dataDir(const Emulator& e) { return home(e) + "/shadPS4"; }
std::string homeDir(const std::string& saveDir) { return saveDir + "/home"; }
std::string addonDir(const Emulator& e) { return home(e) + "/addons"; }
// THE GAME AND ITS UPDATE BY FIXED NAMES. shadPS4 takes a game's update from
// beside it, `<name>-UPDATE.zar`, by the name of the link it is started on
// and not of the file the link leads to (core/file_sys/fs.cpp at the pin).
std::string playDir(const Emulator& e) { return home(e) + "/play"; }

// --- The game, its update and its add-ons -------------------------------------

// What a `.zar` says it is, in the `sce_sys/param.sfo` every PS4 game, update
// and add-on carries.
struct Sfo {
    std::string title;      // CUSA00005
    std::string category;   // "ac" for an add-on
    std::string version;    // 01.10, an update's or the game's own
    std::string content;    // EP9000-CUSA00005_00-..., which names an add-on
};

bool readSfo(const std::string& path, Sfo* out) {
    uint64_t size = 0;
    ReadFn read;
    ZArchive zar;
    if (!xex::openFile(path, &size, &read) || !zar.open(size, read)) return false;
    const long dir = zar.child(ZArchive::kRoot, "sce_sys");
    const long file = dir < 0 ? -1 : zar.child(dir, "param.sfo");
    if (file < 0) return false;
    const uint64_t bytes = zar.sizeOf(file);
    if (bytes == 0 || bytes > 1024 * 1024) return false;   // a few KB in every one
    const std::vector<uint8_t> sfo = zar.bytesOf(file, 0, static_cast<size_t>(bytes));
    out->title = lightgun::sfoValue(sfo, "TITLE_ID");
    out->category = lightgun::sfoValue(sfo, "CATEGORY");
    out->version = lightgun::sfoValue(sfo, "APP_VER");
    out->content = lightgun::sfoValue(sfo, "CONTENT_ID");
    return !out->title.empty();
}

// "01.10" as a number to compare; 0 for one that is not written that way.
int versionOf(const std::string& v) {
    int major = 0, minor = 0;
    return std::sscanf(v.c_str(), "%d.%d", &major, &minor) == 2 ? major * 1000 + minor : 0;
}

// The links left by an earlier start gone, so a removed update or add-on is
// gone from the game too. Only links: nothing else is ever put here.
void dropLinks(const std::string& dir) {
    for (const std::string& f : listDir(dir)) {
        const std::string p = dir + "/" + f;
        struct stat st;
        if (::lstat(p.c_str(), &st) != 0) continue;
        if (S_ISLNK(st.st_mode)) ::unlink(p.c_str());
        else if (S_ISDIR(st.st_mode)) dropLinks(p);
    }
}

// THE GAME, ITS NEWEST UPDATE AND EVERY ADD-ON, linked where shadPS4 looks:
// `play/game.zar`, `play/game-UPDATE.zar` and `addons/<title ID>/`. Each is
// told by what is inside it, never by its name, and a file left out is a line
// in the log (updates::say) and nothing on the screen (docs/decisions/
// 2026-12-04-updates-newest-and-every-dlc.md). An update no newer than the
// game is left out: a game with its update already in it plays as it is.
// `*used` is the update handed over, for updates::noteSaveUpdate.
bool linkGame(const Emulator& e, const std::string& entryPath, const std::string& romPath,
              std::string* used, std::string* err) {
    const std::string play = playDir(e);
    storage::makeDirs(play);
    dropLinks(play);
    dropLinks(addonDir(e));
    if (!storage::pointAt(play + "/game.zar", romPath)) {
        *err = "could not link the game into " + play;
        return false;
    }
    *used = "no update file";
    if (!isDir(entryPath)) return true;   // one file, with nothing beside it
    Sfo game;
    if (!readSfo(romPath, &game)) {
        updates::say(entryPath, "", "the game's own title could not be read, so no update or DLC "
                                    "is used");
        return true;
    }
    struct Update {
        std::string rel;
        Sfo sfo;
    };
    std::vector<Update> fit;
    for (const std::string& f : listDir(entryPath + "/update")) {
        if (f[0] == '.') continue;
        const std::string rel = "update/" + f;
        Sfo u;
        if (!readSfo(entryPath + "/" + rel, &u) || u.category == "ac")
            updates::say(entryPath, rel, "left out: not an update .zar the console can read");
        else if (u.title != game.title)
            updates::say(entryPath, rel, "left out: for another game (title " + u.title +
                                             ", this game is " + game.title + ")");
        else if (versionOf(u.version) <= versionOf(game.version))
            updates::say(entryPath, rel, "left out: update, version " + u.version +
                                             ", and the game itself is " + game.version);
        else
            fit.push_back({rel, u});
    }
    const auto newest = std::max_element(fit.begin(), fit.end(), [](const auto& a, const auto& b) {
        return versionOf(a.sfo.version) < versionOf(b.sfo.version);
    });
    for (auto it = fit.begin(); it != fit.end(); ++it)
        updates::say(entryPath, it->rel,
                     (it == newest ? "used: the newest update, version "
                                   : "left out: not the newest, update, version ") +
                         it->sfo.version);
    if (newest != fit.end()) {
        if (!storage::pointAt(play + "/game-UPDATE.zar", entryPath + "/" + newest->rel)) {
            *err = "could not link the update into " + play;
            return false;
        }
        *used = "update version " + newest->sfo.version + " (" + newest->rel.substr(7) + ")";
    }
    const std::string addons = addonDir(e) + "/" + game.title;
    for (const std::string& f : listDir(entryPath + "/dlc")) {
        if (f[0] == '.') continue;
        const std::string rel = "dlc/" + f;
        Sfo d;
        // The content ID holds the title it is for at its 8th character,
        // which is how a PS4 tells whose an add-on is.
        if (!readSfo(entryPath + "/" + rel, &d) || d.category != "ac" || d.content.size() < 16) {
            updates::say(entryPath, rel, "left out: not a DLC .zar the console can read");
        } else if (d.content.compare(7, 9, game.title) != 0 && d.title != game.title) {
            updates::say(entryPath, rel, "left out: for another game (title " + d.title +
                                             ", this game is " + game.title + ")");
        } else {
            storage::makeDirs(addons);
            const bool linked = storage::pointAt(addons + "/" + f, entryPath + "/" + rel);
            updates::say(entryPath, rel, linked ? "used: DLC" : "left out: it could not be linked");
        }
    }
    return true;
}

// --- The system files -----------------------------------------------------------

// A PS4'S OWN MODULES AND FONTS, from this platform's firmware on RomM, which
// the launch put in `bios/` with every other system's: linked where shadPS4
// opens them, `.sprx` modules in one folder and fonts in the two a PS4 has
// (it takes a font from either). Links again at every start, so one that left
// RomM and `bios/` is gone here too. None there is a line in the log.
void linkSystemFiles(const Emulator& e) {
    const std::string modules = home(e) + "/sys_modules", fonts = home(e) + "/fonts";
    for (const std::string& d : {modules, fonts + "/font", fonts + "/font2"}) {
        storage::makeDirs(d);
        dropLinks(d);
    }
    int nModules = 0, nFonts = 0;
    for (const std::string& f : listDir(storage::biosDir())) {
        const std::string p = storage::biosDir() + "/" + f;
        if (endsWithNoCase(f, ".sprx")) {
            nModules += storage::pointAt(modules + "/" + f, p);
        } else if (endsWithNoCase(f, ".otf") || endsWithNoCase(f, ".ttf")) {
            const bool one = storage::pointAt(fonts + "/font/" + f, p);
            nFonts += storage::pointAt(fonts + "/font2/" + f, p) && one;
        }
    }
    std::fprintf(stderr, "[ps4] system files: %d modules, %d fonts\n", nModules, nFonts);
}

// --- The shader caches ------------------------------------------------------------

// ONE FOLDER A GAME, `cache/<title ID>`, shared by everyone on the console and
// never sent anywhere. Held to this much together, the ones not played for
// longest going first; a game whose cache went builds it again as it plays.
constexpr int64_t kCacheMax = int64_t{4} * 1024 * 1024 * 1024;

void boundCaches(const std::string& dir) {
    struct Cache {
        std::string path;
        int64_t bytes = 0, newest = 0;
    };
    std::vector<Cache> all;
    int64_t total = 0;
    for (const std::string& name : listDir(dir)) {
        Cache c{dir + "/" + name};
        for (const DirEntry& f : listTree(c.path)) {
            c.bytes += f.size;
            c.newest = std::max(c.newest, f.mtimeNs);
        }
        total += c.bytes;
        all.push_back(c);
    }
    std::sort(all.begin(), all.end(),
              [](const Cache& a, const Cache& b) { return a.newest < b.newest; });
    for (const Cache& c : all) {
        if (total <= kCacheMax) break;
        if (removeTree(c.path)) total -= c.bytes;
        std::fprintf(stderr, "[ps4] shader cache %s removed, %lld bytes\n", c.path.c_str(),
                     static_cast<long long>(c.bytes));
    }
}

// --- The last whole copy of each save ---------------------------------------------
//
// A PS4 GAME OPENS ITS SAVE, WRITES IT IN PLACE AND CLOSES IT, and shadPS4
// marks it with `sce_sys/corrupted` while it is open (save_instance.cpp). One
// cut off there, by a crash or the power, is half written, and unless the game
// itself asked for a backup shadPS4 opens it like that at the next start. So
// the console keeps each save as it last was when closed, in `last-good/`
// beside `home/`, and puts it back over a save that was cut off.

constexpr const char* kLastGood = "last-good";
// The save that was cut off, kept in case it was the better one after all.
constexpr const char* kCutOff = "cut-off";
constexpr const char* kOpenMark = "sce_sys/corrupted";
// A SAVE OPEN FOR LONGER THAN THIS WAS NOT BEING WRITTEN when the game ended:
// that game keeps its save open as it plays, and what it wrote stands.
constexpr int64_t kWritingNs = int64_t{60} * 1000000000;

// Every save there is under `root`, as `<user>/savedata/<title ID>/<save>`.
std::vector<std::string> savesIn(const std::string& root) {
    std::vector<std::string> out;
    for (const char* user : kPs4Users) {
        const std::string titles = std::string(user) + "/savedata";
        for (const std::string& title : listDir(root + "/" + titles))
            for (const std::string& save : listDir(root + "/" + titles + "/" + title)) {
                const std::string rel = titles + "/" + title + "/" + save;
                // shadPS4's own backups are no save a game opens.
                if (save.compare(0, 7, "sce_bu_") != 0 && isDir(root + "/" + rel))
                    out.push_back(rel);
            }
    }
    return out;
}

// `from` copied to `to`, times and all, and on the drive before this returns.
bool copyTree(const std::string& from, const std::string& to) {
    removeTree(to);
    storage::makeDirs(to);
    for (const DirEntry& f : listTree(from)) {
        const std::string dest = to + "/" + f.relPath;
        storage::makeDirs(dest.substr(0, dest.find_last_of('/')));
        std::error_code ec;
        if (!std::filesystem::copy_file(from + "/" + f.relPath, dest, ec)) return false;
        const timespec when{static_cast<time_t>(f.mtimeNs / 1000000000),
                            static_cast<long>(f.mtimeNs % 1000000000)};
        const timespec times[2] = {when, when};
        const int fd = ::open(dest.c_str(), O_RDONLY | O_CLOEXEC);
        if (fd < 0) return false;
        const bool kept = ::futimens(fd, times) == 0 && ::fsync(fd) == 0;
        ::close(fd);
        if (!kept) return false;
    }
    return true;
}

// `from` in `to`'s place, whatever was there gone only once it is.
bool replaceTree(const std::string& from, const std::string& to) {
    const std::string old = to + ".old";
    removeTree(old);
    storage::makeDirs(to.substr(0, to.find_last_of('/')));
    if (isDir(to) && ::rename(to.c_str(), old.c_str()) != 0) return false;
    if (::rename(from.c_str(), to.c_str()) != 0) {
        ::rename(old.c_str(), to.c_str());
        return false;
    }
    removeTree(old);
    return true;
}

bool isOpen(const std::string& save) { return isFile(save + "/" + kOpenMark); }

}  // namespace

// Each save that is closed and has changed, copied to `last-good/`; one the
// game deleted, forgotten there. A save the game opens while it is being
// copied is left for the next look.
void shadps4KeepSaves(const std::string& saveDir) {
    const std::string home = homeDir(saveDir), kept = saveDir + "/" + kLastGood;
    for (const std::string& rel : savesIn(kept))
        if (!isDir(home + "/" + rel)) removeTree(kept + "/" + rel);
    for (const std::string& rel : savesIn(home)) {
        const std::string save = home + "/" + rel, copy = kept + "/" + rel;
        if (isOpen(save)) continue;
        const std::vector<DirEntry> now = listTree(save);
        if (now.empty() || now == listTree(copy)) continue;
        const std::string fresh = saveDir + "/." + kLastGood;
        if (!copyTree(save, fresh)) {
            std::fprintf(stderr, "[ps4] could not keep a copy of %s\n", save.c_str());
            removeTree(fresh);
            continue;
        }
        if (!isOpen(save) && listTree(save) == now) replaceTree(fresh, copy);
        removeTree(fresh);
    }
}

// Each save the last game was cut off writing, back to its last whole copy.
void shadps4MendSaves(const std::string& saveDir) {
    const std::string home = homeDir(saveDir), kept = saveDir + "/" + kLastGood;
    for (const std::string& rel : savesIn(home)) {
        const std::string save = home + "/" + rel, copy = kept + "/" + rel;
        if (!isOpen(save)) continue;
        const std::string mark = save + "/" + kOpenMark;
        const int64_t opened = modifiedNs(mark);
        int64_t written = 0;
        for (const DirEntry& f : listTree(save))
            if (f.relPath != kOpenMark) written = std::max(written, f.mtimeNs);
        const char* what;
        // A copy caught between its two renames is under its other name.
        if (!isDir(copy) && isDir(copy + ".old")) ::rename((copy + ".old").c_str(), copy.c_str());
        if (written < opened) {
            what = "open but not written to; it stands";
        } else if (written - opened > kWritingNs) {
            what = "open as the game played; it stands";
        } else if (!isDir(copy)) {
            what = "being written, with no whole copy of it; it stands";
        } else {
            const std::string fresh = saveDir + "/." + kLastGood;
            const bool back = copyTree(copy, fresh) &&
                              replaceTree(save, saveDir + "/" + kCutOff + "/" + rel) &&
                              replaceTree(fresh, save);
            what = back ? "being written; its last whole copy is back"
                        : "being written, and its last whole copy could not be put back";
        }
        ::unlink(mark.c_str());
        std::fprintf(stderr, "[ps4] the game ended with %s %s\n", save.c_str(), what);
    }
}

std::string shadps4SaveRoot(const std::string& saveDir) { return homeDir(saveDir); }

bool prepareShadps4(const Emulator& e, const std::string& entryPath, const std::string& romPath,
                    const std::string& saveDir, const std::string& player, std::string* err) {
    const std::string data = dataDir(e);
    storage::makeDirs(data);
    storage::makeDirs(addonDir(e));
    std::string used;
    if (!linkGame(e, entryPath, romPath, &used, err)) return false;
    updates::noteSaveUpdate(saveDir, used);
    // EVERY PERSON'S FOLDER FIRST. With player 1's missing, shadPS4 opens a
    // box asking about saves of an older version, which nobody can answer.
    for (const char* user : kPs4Users)
        for (const char* d : {"/savedata", "/trophy", "/inputs"})
            storage::makeDirs(homeDir(saveDir) + "/" + user + d);
    linkSystemFiles(e);
    boundCaches(data + "/cache");
    // WHO IS PLAYING: a game shows player 1's name, at most the sixteen bytes
    // a PS4's may have, cut at a whole character. The other three are the
    // seats of players 2 to 4.
    std::string name = player.empty() ? std::string("Player") : player;
    if (name.size() > 16) {
        size_t cut = 16;
        while (cut > 0 && (static_cast<unsigned char>(name[cut]) & 0xC0) == 0x80) --cut;
        name.resize(cut);
    }
    std::string users = "{\"Users\": {\"user\": [";
    for (int p = 0; p < 4; ++p)
        users += std::string(p ? ", " : "") + "{\"user_id\": " + kPs4Users[p] +
                 ", \"user_name\": " +
                 yamlQuote(p == 0 ? name : "Player " + std::to_string(p + 1)) +
                 ", \"user_color\": " + std::to_string(p + 1) +
                 ", \"player_index\": " + std::to_string(p + 1) + "}";
    users += "]}}\n";
    // THE CONSOLE'S SETTINGS, written whole before every start; shadPS4 fills
    // in the rest with its defaults and writes the file back. Names from
    // core/emulator_settings.h at the pin.
    std::string c = "{\n";
    c += "  \"General\": {\n";
    c += "    \"home_dir\": " + yamlQuote(homeDir(saveDir)) + ",\n";
    c += "    \"addon_install_dir\": " + yamlQuote(addonDir(e)) + ",\n";
    c += "    \"sys_modules_dir\": " + yamlQuote(home(e) + "/sys_modules") + ",\n";
    c += "    \"font_dir\": " + yamlQuote(home(e) + "/fonts") + ",\n";
    // A PS4, never a PS4 Pro; English, as the console's own words are; no
    // trophy boxes over the game, as on PS3; nothing told to Discord.
    c += "    \"neo_mode\": false,\n";
    c += "    \"console_language\": 1,\n";
    c += "    \"notification_popup_disabled\": true,\n";
    c += "    \"discord_rpc_enabled\": false,\n";
    c += "    \"show_fps_counter\": false,\n";
    c += "    \"show_splash\": false\n";
    c += "  },\n";
    // NOTHING ONLINE: it has no network either (Run::start).
    c += "  \"Network\": {\n";
    c += "    \"connected_to_network\": false,\n";
    c += "    \"shad_net_enabled\": false,\n";
    c += "    \"enable_upnp\": false\n";
    c += "  },\n";
    // 1080P, which is what the games draw (measured: a smaller window saves
    // nothing), in vsync: FIFO, as on every emulator here, since its own
    // default, mailbox, loses frames under gamescope (#226).
    c += "  \"GPU\": {\n";
    c += "    \"window_width\": 1920,\n";
    c += "    \"window_height\": 1080,\n";
    c += "    \"internal_screen_width\": 1920,\n";
    c += "    \"internal_screen_height\": 1080,\n";
    c += "    \"full_screen\": true,\n";
    c += "    \"present_mode\": \"Fifo\"\n";
    c += "  },\n";
    // Vulkan on the GPU the console chose, never llvmpipe, and the shaders a
    // game has built kept for its next start.
    c += "  \"Vulkan\": {\n";
    c += "    \"gpu_id\": " + std::to_string(cab::gpu::vulkan().deviceIndex) + ",\n";
    c += "    \"pipeline_cache_enabled\": true\n";
    c += "  }\n}\n";
    if (!writeFile(data + "/users.json", users) || !writeFile(data + "/config.json", c)) {
        *err = "could not write shadPS4's settings in " + data;
        return false;
    }
    return true;
}

void shadps4Args(std::vector<std::string>& full, const Emulator& e, const std::string& dir) {
    // ONLY THE VIRTUAL CONTROLLERS, of the kind open (vpad.h), with SDL told
    // what each one is, and none of a real pad's HID protocol. shadPS4 gives
    // them to its four people in SDL's order, which is the console's. SDL on
    // gamescope's Xwayland.
    std::string db;
    for (int p = 0; p < cab::vpad::kMaxPlayers; ++p) db += cab::vpad::sdlMapping(p) + "\n";
    full.insert(full.end() - 1, "XDG_DATA_HOME=" + dir);
    full.insert(full.end() - 1, "SDL_GAMECONTROLLERCONFIG=" + db);
    full.insert(full.end() - 1, "SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT=" + cab::vpad::sdlIds());
    full.insert(full.end() - 1, "SDL_VIDEO_DRIVER=x11");
    // Told to pause over its stdin (Run::tellShadps4).
    full.insert(full.end() - 1, "SHADPS4_ENABLE_IPC=true");
    full.insert(full.end(), {"-g", playDir(e) + "/game.zar", "-f", "true"});
}

int spawnShadps4(const std::vector<std::string>& full, const std::string& out, int* control) {
    // A socket and not a pipe: a write to a shadPS4 that has gone is an error
    // here, and never a signal (MSG_NOSIGNAL).
    int ends[2];
    if (::socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, ends) != 0) return -1;
    const int pid = proc::spawn(full, out, ends[1]);
    ::close(ends[1]);
    // It waits for these two words, five seconds for the first.
    const char go[] = "RUN\nSTART\n";
    if (pid <= 0 || ::send(ends[0], go, sizeof go - 1, MSG_NOSIGNAL) < 0) {
        ::close(ends[0]);
        return pid;
    }
    *control = ends[0];
    return pid;
}

std::vector<std::string> shadps4NextArgs(const std::string& printed) {
    // `;RESTART`, how many, and each on a line of its own after a `;`
    // (IPC::SendRestart), with whatever else was printed meanwhile between.
    const std::string mark = ";RESTART\n";
    const size_t at = printed.rfind(mark);
    if (at == std::string::npos) return {};
    std::vector<std::string> given;
    size_t from = at + mark.size();
    for (size_t nl; (nl = printed.find('\n', from)) != std::string::npos; from = nl + 1)
        if (printed[from] == ';') given.push_back(printed.substr(from + 1, nl - from - 1));
    const size_t many = given.empty() ? 0 : std::strtoul(given[0].c_str(), nullptr, 10);
    if (many == 0 || given.size() < many + 1) return {};
    std::vector<std::string> next;
    for (size_t i = 1; i <= many; ++i) {
        // The one before is gone by the time this one starts.
        if (given[i] == "--wait-for-pid") ++i;
        else next.push_back(given[i]);
    }
    return next;
}

}  // namespace cab::standalone::detail

namespace cab::standalone {

bool Run::tellShadps4(const char* words) {
    return control_ >= 0 && ::send(control_, words, std::strlen(words), MSG_NOSIGNAL) ==
                                static_cast<ssize_t>(std::strlen(words));
}

// Its log names the thread each line is from, and the game's first line comes
// after its thread is one that a pause stops. A pause before that would stop
// nothing, and the Resume after it would stop the game for good.
bool Run::shadps4GameRuns() {
    if (control_ >= 0 && !shadps4Runs_)
        shadps4Runs_ = detail::readFile(logPath_).find("(Game:Main)") != std::string::npos;
    return shadps4Runs_;
}

// shadPS4 has let the game go and waits to be closed (Emulator::Relaunch).
bool Run::startShadps4Next() {
    // The last words before it waits, so the end of the file has them.
    std::string end;
    if (FILE* f = std::fopen(shadps4Out_.c_str(), "r")) {
        std::fseek(f, 0, SEEK_END);
        std::fseek(f, std::max(0L, std::ftell(f) - 65536L), SEEK_SET);
        end.resize(65536);
        end.resize(std::fread(end.data(), 1, end.size(), f));
        std::fclose(f);
    }
    const std::vector<std::string> next = detail::shadps4NextArgs(end);
    if (next.empty()) return false;
    std::fprintf(stderr, "[standalone] the game starts another of its programs\n");
    kill9();
    ::waitpid(root_, nullptr, 0);
    const std::vector<std::string> base = shadps4_;
    const std::string out = shadps4Out_;
    closeShadps4();
    ::unlink(out.c_str());
    ::unlink(logPath_.c_str());
    logRead_ = 0;
    program_ = -1;
    std::vector<std::string> full = base;
    full.insert(full.end(), {"-f", "true"});
    full.insert(full.end(), next.begin(), next.end());
    root_ = detail::spawnShadps4(full, out, &control_);
    if (root_ <= 0) {
        root_ = -1;
        ended_ = End::Crashed;
        return true;
    }
    shadps4_ = base;
    shadps4Out_ = out;
    return true;
}

void Run::closeShadps4() {
    if (control_ >= 0) ::close(control_);
    control_ = -1;
    shadps4_.clear();
    shadps4Out_.clear();
    shadps4Runs_ = false;
    shadps4Paused_ = false;
    nextCheckMs_ = 0;
}

// What of a person's `home/` is a save, by its path in it: each of the four
// people's `savedata/`, without the mark of a save that is open and shadPS4's
// backups half made. Not the trophies, nor a person's button settings.
bool shadps4SaveFile(const std::string& relPath) {
    bool theirs = false;
    for (const char* user : detail::kPs4Users)
        theirs = theirs || relPath.rfind(std::string(user) + "/savedata/", 0) == 0;
    const std::string mark = std::string("/") + detail::kOpenMark;
    return theirs && relPath.find("/sce_bu_tmp_") == std::string::npos &&
           relPath.find("/sce_bu_old_") == std::string::npos &&
           !(relPath.size() > mark.size() &&
             relPath.compare(relPath.size() - mark.size(), mark.size(), mark) == 0);
}

}  // namespace cab::standalone
