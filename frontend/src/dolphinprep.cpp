#include "dolphinprep.h"

#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cctype>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sstream>
#include <vector>

#include "fileio.h"
#include "storage.h"

// DOLPHIN'S SHADER CACHE, ONE PER CONSOLE. Dolphin keeps it in its user
// directory, which is under this person's save directory for this game, so
// every person compiled every effect again for themselves. Linked to one
// folder beside the other emulators' homes, as Xenia's already is: an effect
// is compiled once per console. docs/PROJECT.md open question 35.
//
// A real folder already there is a cache made before this, by this person for
// this game; checked on the reference console, it holds only Dolphin's own
// shader, cover and achievement caches, all of which it rebuilds, so it goes.
void shareDolphinCache(const std::string& saveDir) {
    const std::string shared = storage::emulatorsDir() + "/dolphin/Cache";
    const std::string link = saveDir + "/User/Cache";
    storage::makeDirs(shared);
    storage::makeDirs(saveDir + "/User");
    struct stat st;
    if (::lstat(link.c_str(), &st) == 0) {
        if (S_ISLNK(st.st_mode)) {
            char target[4096];
            const ssize_t n = ::readlink(link.c_str(), target, sizeof target - 1);
            if (n > 0 && std::string(target, static_cast<size_t>(n)) == shared) return;
        }
        storage::removeEntry(link);
    }
    if (::symlink(shared.c_str(), link.c_str()) != 0)
        std::fprintf(stderr, "[dolphin] could not share the shader cache at %s: %s\n",
                     link.c_str(), std::strerror(errno));
}

// THE CHEAT FILES DOLPHIN WROTE FOR RETROARCH, removed. Until
// `dolphin_cheats_import` was turned off (catalog::optionOverrides) every
// GameCube launch wrote `<root>/cheats/dolphin-emu/<game>.cht`, made from
// Dolphin's own game settings, for a program this console does not have.
// Nothing here ever reads that folder or puts anything else in it.
void clearDolphinCheats() {
    const std::string dir = storage::root() + "/cheats";
    if (!storage::exists(dir + "/dolphin-emu")) return;
    storage::removeEntry(dir + "/dolphin-emu");
    ::rmdir(dir.c_str());   // only if nothing else is in it
    std::fprintf(stderr, "[dolphin] removed the RetroArch cheat files it once wrote\n");
}

// A PATH DOLPHIN WILL OPEN. Dolphin decides disc or WAD by the file's
// extension (Core/Boot/Boot.cpp), and a file on a server need not have one,
// or the right one. So the console reads the start of the file, as it does
// everywhere else, and when the name does not say what the bytes are, hands
// Dolphin a link named for what they are. The file itself is not touched.
std::string dolphinReadablePath(const std::string& romPath, int romId) {
    static const char* const kKnown[] = {"iso", "gcm", "tgc", "wbfs", "ciso", "gcz",
                                         "wia", "rvz", "wad", "elf", "dol", "m3u",
                                         "json", "dff"};
    std::string ext;
    if (const size_t dot = romPath.find_last_of('.');
        dot != std::string::npos && romPath.find('/', dot) == std::string::npos) {
        ext = romPath.substr(dot + 1);
        for (char& ch : ext) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    for (const char* k : kKnown)
        if (ext == k) return romPath;

    unsigned char b[0x40] = {};
    const int fd = ::open(romPath.c_str(), O_RDONLY);
    if (fd < 0) return romPath;
    const ssize_t n = ::pread(fd, b, sizeof b, 0);
    ::close(fd);
    if (n < static_cast<ssize_t>(sizeof b)) return romPath;
    auto be32 = [&](size_t at) {
        return (uint32_t(b[at]) << 24) | (uint32_t(b[at + 1]) << 16) |
               (uint32_t(b[at + 2]) << 8) | b[at + 3];
    };
    const char* want = nullptr;
    if (std::memcmp(b, "RVZ\x01", 4) == 0) want = "rvz";
    else if (std::memcmp(b, "WIA\x01", 4) == 0) want = "wia";
    else if (std::memcmp(b, "WBFS", 4) == 0) want = "wbfs";
    else if (std::memcmp(b, "CISO", 4) == 0) want = "ciso";
    else if (be32(0) == 0x01C00BB1u) want = "gcz";   // 0xB10BC001, little-endian
    else if (be32(0) == 0x20 && (be32(4) >> 16 == 0x4973 || be32(4) >> 16 == 0x6962 ||
                                 be32(4) >> 16 == 0x426B)) want = "wad";
    else if (be32(0x18) == 0x5D1C9EA3u || be32(0x1C) == 0xC2339F3Du) want = "iso";
    if (!want) {
        std::fprintf(stderr, "[dolphin] %s is not a disc or WAD Dolphin knows\n", romPath.c_str());
        return romPath;
    }
    const std::string dir = storage::emulatorsDir() + "/dolphin/links";
    storage::makeDirs(dir);
    const std::string link = dir + "/" + std::to_string(romId) + "." + want;
    ::unlink(link.c_str());
    if (::symlink(romPath.c_str(), link.c_str()) != 0) return romPath;
    std::fprintf(stderr, "[dolphin] the file says %s; handing Dolphin %s\n", want, link.c_str());
    return link;
}

// Dolphin's own configuration, written before the core boots.
//
// SLOT A IS DOLPHIN'S OWN DEFAULT, A FOLDER OF `.gci` FILES (#344), at its own
// default place, `User/GC/<region>/Card A/` in this person's save directory
// for the game. That is what every other Dolphin keeps and what RomM's save
// channels carry (#346), so it is said here only so that nothing can change
// it. Until 2026-10-11 slot A was one whole raw card at `<saveDir>/card.raw`,
// because Cabinet for Mac kept one; Dolphin stamped the region into that name
// (`card.USA.raw`), so a card restored from RomM never reached the game.
//
// MemcardAPath STAYS, FOR ONE THING: when the folder does not exist yet,
// Dolphin reads every save off the raw card at that path, region stamped
// (`card.USA.raw`), into the folder (MigrateFromMemcardFile). That is how a
// card made here before, or one still on RomM, becomes `.gci` files: Dolphin's
// own code, not ours. restoreDirSave puts RomM's card there when there is
// nothing newer.
//
// MemoryCardSize is not written: Dolphin refuses it from Dolphin.ini
// (ConfigLoaders/BaseConfigLoader.cpp, s_setting_disallowed), so the 2 once
// written here never did anything; every card was the default 2043 blocks.
void writeDolphinConfig(const std::string& saveDir) {
    const std::string dir = saveDir + "/User/Config";
    const std::string path = dir + "/Dolphin.ini";
    std::string ini;
    ini += "# Written by CabinetOS before every GameCube launch. See\n";
    ini += "# writeDolphinConfig in frontend/src/dolphinprep.cpp.\n";
    ini += "[Core]\n";
    // ExpansionInterface::EXIDeviceType::MemoryCardFolder, and None for slot B.
    ini += "SlotA = 8\n";
    ini += "SlotB = 255\n";
    ini += "MemcardAPath = " + saveDir + "/card.raw\n";
    // A GAME ON SEVERAL DISCS ASKS FOR THE NEXT ONE BY NAME, and Dolphin puts
    // it in from the list the console hands over (#162): no menu for it.
    ini += "AutoDiscChange = True\n";
    if (!cab::writeBytes(path, std::vector<uint8_t>(ini.begin(), ini.end()))) {
        // Said out loud. Dolphin's defaults are the same folder, so saves
        // still sync; only a card from before would not be read in.
        std::fprintf(stderr, "[save] could not write %s - an old GameCube card will not be "
                     "read into the save folder\n", path.c_str());
    }
}

// THE BALANCE BOARD'S SLOT, in `User/Config/WiimoteNew.ini`, before the core
// boots. Dolphin has a fifth slot for a real board, off by default, and libretro's
// core sets only the four Remotes' (DolphinLibretro/Input.cpp), so nothing but this
// file turns it on; the core reads it as it starts (ConfigLoaders/
// BaseConfigLoader.cpp) and then looks for the board as it does for a Remote.
// On while a board is paired, whether it is on or not. The core keeps its Remotes'
// buttons in the same file, so only the slot's own line is changed, and a person
// with no board has a file nothing here touches.
std::string withBoardSlot(const std::string& ini, bool on) {
    // WiimoteSource (Core/HW/Wiimote.h): 0 none, 2 a real one.
    const std::string line = std::string("Source = ") + (on ? "2" : "0") + "\n";
    std::istringstream in(ini);
    std::string out, l;
    bool inBoard = false, had = false;
    while (std::getline(in, l)) {
        if (!l.empty() && l[0] == '[') inBoard = l.rfind("[BalanceBoard]", 0) == 0;
        if (inBoard && l.rfind("Source ", 0) == 0) continue;
        out += l + "\n";
        if (inBoard && l[0] == '[') {
            out += line;
            had = true;
        }
    }
    if (had) return out;
    return on ? out + "[BalanceBoard]\n" + line : ini;
}

void prepareBalanceBoard(const std::string& saveDir, bool paired) {
    const std::string path = saveDir + "/User/Config/WiimoteNew.ini";
    const std::vector<uint8_t> was = cab::readBytes(path);
    const std::string before(was.begin(), was.end());
    const std::string now = withBoardSlot(before, paired);
    if (now == before) return;
    if (!cab::writeBytes(path, std::vector<uint8_t>(now.begin(), now.end())))
        std::fprintf(stderr, "[dolphin] could not write %s; the Balance Board will not work\n", path.c_str());
}

// A TRIFORCE GAME'S BOARD (#618), before the core boots, in this person's
// Dolphin user directory for the game.
//
// SEGABOOT.GCM, A WRITABLE COPY at `User/Triforce/`, where the core reads it
// at our pin: it opens it with "rb+" (AMMediaboard.cpp), so a link to the
// read-only image or to `bios/` would fail ("Failed to read") and leave the
// board's test menu off. Copied from `bios/`, where the firmware step put it
// under the core's name (catalog::firmwareAliases), whenever the two differ.
// The start refuses a game with none (launch_routes.cpp). libretro/dolphin
// #502, after our pin, reads it from the system folder first;
// cores/build-core.sh stops when the path moves.
//
// THE PATCH CODES THE MARIO KARTS NEED, laid over `User/GameSettings/` at
// every start: one file per game id, as the image carries them
// (frontend/data/triforce-game-settings/), each its OnFrame patches turned
// on. The core applies those with its cheat option off (PatchEngine.cpp,
// LoadPatches, at our pin; cores/build-core.sh stops when that changes).
// Only the copies tested have a file; any other plays without (docs/
// decisions/2026-12-15-triforce-patch-codes.md). CABINETOS_TRIFORCE_SETTINGS
// names another folder, for a build tried outside the image.
void prepareTriforce(const std::string& saveDir) {
    const std::string board = saveDir + "/User/Triforce";
    storage::makeDirs(board);
    const std::vector<uint8_t> boot = cab::readBytes(storage::biosDir() + "/segaboot.gcm");
    const std::string copy = board + "/segaboot.gcm";
    if (!boot.empty() && cab::readBytes(copy) != boot) {
        if (cab::writeBytes(copy, boot, 0644))
            std::fprintf(stderr, "[triforce] segaboot.gcm (%zu bytes) copied to %s\n",
                         boot.size(), copy.c_str());
        else
            std::fprintf(stderr, "[triforce] could not copy segaboot.gcm to %s\n", copy.c_str());
    }

    const char* env = std::getenv("CABINETOS_TRIFORCE_SETTINGS");
    const std::string from =
        env && *env ? env : "/usr/share/cabinetos/triforce-game-settings";
    const std::string to = saveDir + "/User/GameSettings";
    DIR* d = ::opendir(from.c_str());
    if (!d) {
        std::fprintf(stderr, "[triforce] no game settings at %s: %s\n", from.c_str(),
                     std::strerror(errno));
        return;
    }
    storage::makeDirs(to);
    while (const dirent* e = ::readdir(d)) {
        const std::string name = e->d_name;
        if (name.size() <= 4 || name.compare(name.size() - 4, 4, ".ini") != 0) continue;
        const std::vector<uint8_t> bytes = cab::readBytes(from + "/" + name);
        if (bytes.empty() || cab::readBytes(to + "/" + name) == bytes) continue;
        if (!cab::writeBytes(to + "/" + name, bytes))
            std::fprintf(stderr, "[triforce] could not write %s/%s\n", to.c_str(), name.c_str());
    }
    ::closedir(d);
}
