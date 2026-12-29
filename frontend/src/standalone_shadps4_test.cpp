// --ps4-test: what the console hands shadPS4 and what it keeps of a save
// (standalone_shadps4.cpp, #710): the newest update and every add-on told by
// what is inside each `.zar`, one person's saves apart from another's, and a
// save a game was cut off writing back to its last whole copy. In a scratch
// root, with no shadPS4, no game, no server and no screen: the test makes the
// `.zar` files, and writes what shadPS4 writes.

#include "standalone.h"
#include "standalone_internal.h"

#include "dirsave.h"
#include "fileio.h"
#include "savetable.h"
#include "storage.h"

#include <fcntl.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cstdio>
#include <string>
#include <utility>
#include <vector>

namespace cab::standalone {

namespace {

std::string text(const std::string& path) {
    const std::vector<uint8_t> b = cab::readBytes(path);
    return std::string(b.begin(), b.end());
}

void put(const std::string& path, const std::string& what) {
    storage::makeDirs(path.substr(0, path.find_last_of('/')));
    cab::writeBytes(path, what);
}

std::string be(uint64_t v, int n) {
    std::string s;
    for (int i = n - 1; i >= 0; --i) s += static_cast<char>(v >> (8 * i));
    return s;
}

std::string le(uint32_t v, int n) {
    std::string s;
    for (int i = 0; i < n; ++i) s += static_cast<char>(v >> (8 * i));
    return s;
}

// A param.sfo of text values, keys in order.
std::string sfo(const std::vector<std::pair<std::string, std::string>>& values) {
    std::string index, keys, data;
    for (const auto& [k, v] : values) {
        const uint32_t len = static_cast<uint32_t>(v.size() + 1);
        index += le(static_cast<uint32_t>(keys.size()), 2) + le(0x0204, 2) + le(len, 4) +
                 le(len, 4) + le(static_cast<uint32_t>(data.size()), 4);
        keys += k + '\0';
        data += v + '\0';
    }
    const uint32_t at = static_cast<uint32_t>(0x14 + index.size());
    return std::string("\0PSF", 4) + le(0x101, 4) + le(at, 4) +
           le(at + static_cast<uint32_t>(keys.size()), 4) +
           le(static_cast<uint32_t>(values.size()), 4) + index + keys + data;
}

// A `.zar` holding `sce_sys/param.sfo` alone, its one block stored as it is
// (zarchive.cpp says how the format goes).
std::string zar(const std::string& file) {
    const std::string block = file + std::string(64 * 1024 - file.size(), '\0');
    const std::string rec = be(0, 8) + be(0xFFFF, 2) + std::string(30, '\0');
    const std::string names = std::string("\x07sce_sys") + "\x09param.sfo";
    const std::string tree = be(0x7FFFFFFF, 4) + be(1, 4) + be(1, 4) + be(0, 4) +
                             be(0, 4) + be(2, 4) + be(1, 4) + be(0, 4) +
                             be(0x80000008u, 4) + be(0, 4) + be(file.size(), 4) + be(0, 4);
    std::string out = block + rec + names + tree, footer;
    uint64_t at = 0;
    for (const size_t n : {block.size(), rec.size(), names.size(), tree.size()}) {
        footer += be(at, 8) + be(n, 8);
        at += n;
    }
    footer += be(at, 8) + be(0, 8) + be(at, 8) + be(0, 8) + std::string(32, '\0');
    return out + footer + be(out.size() + 144, 8) + be(0x61bf3a01, 4) + be(0x169f52d6, 4);
}

std::string package(const char* category, const char* title, const char* version) {
    return zar(sfo({{"APP_VER", version},
                    {"CATEGORY", category},
                    {"CONTENT_ID", std::string("EP0000-") + title + "_00-THETEST000000000"},
                    {"TITLE_ID", title}}));
}

std::string leadsTo(const std::string& link) {
    char to[4096];
    const ssize_t n = ::readlink(link.c_str(), to, sizeof to);
    return n > 0 ? std::string(to, static_cast<size_t>(n)) : std::string();
}

void setTime(const std::string& path, time_t when) {
    const timespec t[2] = {{when, 0}, {when, 0}};
    ::utimensat(AT_FDCWD, path.c_str(), t, 0);
}

}  // namespace

int ps4Test() {
    using namespace detail;
    std::printf("what the console hands shadPS4, and what it keeps of a save\n\n");
    int failures = 0;
    auto check = [&](bool ok, const char* what) {
        std::printf("  %s  %s\n", ok ? "ok  " : "FAIL", what);
        if (!ok) ++failures;
    };
    char made[] = "/tmp/cabinetos-ps4-XXXXXX";
    if (!mkdtemp(made)) {
        std::fprintf(stderr, "[ps4] could not make a scratch root\n");
        return 1;
    }
    const std::string root = made;
    setenv("CABINETOS_DRIVES", (root + "/drives").c_str(), 1);
    storage::setRoot(root);
    std::string err;
    if (!storage::ensureTree(&err)) {
        std::fprintf(stderr, "[ps4] scratch root unusable: %s\n", err.c_str());
        return 1;
    }
    const Emulator& e = *find("shadps4");
    const std::string ann = root + "/saves/ann", ben = root + "/saves/ben";
    storage::makeDirs(ann);
    storage::makeDirs(ben);
    const std::string play = home(e) + "/play", addons = home(e) + "/addons";

    std::printf("the game, its update and its add-ons\n");
    const std::string d = root + "/cache/1 - Game (Europe) v1.0";
    const std::string rom = d + "/Game (v1.0).zar";
    put(rom, package("gd", "CUSA00001", "01.00"));
    put(d + "/update/b.zar", package("gp", "CUSA00001", "01.09"));
    put(d + "/update/a.zar", package("gp", "CUSA00001", "01.10"));
    put(d + "/update/other.zar", package("gp", "CUSA00002", "09.00"));
    put(d + "/update/broken.zar", "not a zar\n");
    put(d + "/dlc/one.zar", package("ac", "CUSA00001", "01.00"));
    put(d + "/dlc/two.zar", package("ac", "CUSA00001", "01.00"));
    put(d + "/dlc/other.zar", package("ac", "CUSA00002", "01.00"));
    put(d + "/dlc/an update.zar", package("gp", "CUSA00001", "09.00"));
    check(prepareShadps4(e, d, rom, ann, "Ann", &err) && leadsTo(play + "/game.zar") == rom,
          "the game goes by a name of the console's own, as a link");
    check(leadsTo(play + "/game-UPDATE.zar") == d + "/update/a.zar",
          "with the newest update made for it, beside it");
    check(listDir(addons + "/CUSA00001") == std::vector<std::string>{"one.zar", "two.zar"} &&
              listDir(addons) == std::vector<std::string>{"CUSA00001"},
          "and every add-on of its own, and nobody else's");
    check(text(ann + "/.cabinetos-update").find("update version 01.10 (a.zar)") !=
              std::string::npos,
          "the update the saves are made on is noted");
    const std::string merged = root + "/cache/2 - Merged";
    put(merged + "/Merged.zar", package("gd", "CUSA00003", "01.05"));
    put(merged + "/update/old.zar", package("gp", "CUSA00003", "01.05"));
    check(prepareShadps4(e, merged, merged + "/Merged.zar", ann, "Ann", &err) &&
              leadsTo(play + "/game-UPDATE.zar").empty() &&
              listDir(addons + "/CUSA00001").empty(),
          "a game with its update already in it plays as it is, the last game's links gone");
    const std::string lone = root + "/cache/3 - Lone.zar";
    put(lone, package("gd", "CUSA00004", "01.00"));
    check(prepareShadps4(e, lone, lone, ann, "Ann", &err) && leadsTo(play + "/game.zar") == lone,
          "a game of one file with nothing beside it plays");
    const std::string bad = root + "/cache/4 - Damaged.zar";
    put(bad, package("gd", "CUSA00005", "01.00").substr(0, 100));
    check(!prepareShadps4(e, bad, bad, ann, "Ann", &err) && !err.empty(),
          "a damaged one is refused before shadPS4 is started on it");

    std::printf("the PS4's own files\n");
    put(storage::biosDir() + "/libSceUlt.sprx", "module\n");
    put(storage::biosDir() + "/SST-Roman.otf", "font\n");
    put(storage::biosDir() + "/scph5501.bin", "another system's\n");
    check(prepareShadps4(e, d, rom, ann, "Ann", &err) &&
              listDir(home(e) + "/sys_modules") == std::vector<std::string>{"libSceUlt.sprx"} &&
              text(home(e) + "/fonts/font/SST-Roman.otf") == "font\n" &&
              text(home(e) + "/fonts/font2/SST-Roman.otf") == "font\n",
          "its modules and fonts are linked out of bios/, and no other system's file");
    ::unlink((storage::biosDir() + "/libSceUlt.sprx").c_str());
    check(prepareShadps4(e, d, rom, ann, "Ann", &err) &&
              listDir(home(e) + "/sys_modules").empty(),
          "and one that has gone from bios/ is gone there too");

    std::printf("who is playing\n");
    const std::string data = home(e) + "/shadPS4";
    check(text(data + "/config.json").find("\"home_dir\": \"" + ann + "/home\"") !=
                  std::string::npos &&
              isDir(ann + "/home/1000/savedata") && isDir(ann + "/home/1003/savedata"),
          "Ann's game reads and writes Ann's folder, whose four people are there first");
    check(prepareShadps4(e, d, rom, ben, "Benedict \"B\" the Third", &err) &&
              text(data + "/config.json").find(ann) == std::string::npos &&
              text(data + "/config.json").find(ben + "/home") != std::string::npos,
          "Ben's reads Ben's, with nothing of Ann's left in the settings");
    check(text(data + "/users.json").find("\"Benedict \\\"B\\\" the\"") != std::string::npos,
          "a name goes in at the sixteen bytes a PS4's has, its quotes kept");

    std::printf("a game that starts another of its programs\n");
    using Args = std::vector<std::string>;
    check(shadps4NextArgs("[Loader] <Info> a line\n;#IPC_ENABLED\n;#IPC_END\n").empty(),
          "one that asks for nothing is left alone");
    check(shadps4NextArgs("a line\n;RESTART\n;4\n;--game\na line\n;/a b/game.zar/two.elf\n"
                          ";--wait-for-pid\n;77\n") == Args{"--game", "/a b/game.zar/two.elf"},
          "it is started with what shadPS4 says, but for the wait on the one that is gone");
    check(shadps4NextArgs(";RESTART\n;4\n;--game\n;/a b/game.zar/two.elf\n").empty(),
          "and not before shadPS4 has said it all");

    std::printf("what of it is a save\n");
    auto saved = [](const char* p) { return catalog::inDirectorySave("shadps4", "ps4", "", p); };
    check(saveRoot(e, ann) == ann + "/home/1000/savedata" &&
              saved("CUSA00001/SLOT0/data.bin") && saved("CUSA00001/SLOT0/sce_sys/param.sfo"),
          "the files in the game's folder, with no user number in their names");
    check(!saved("1000/savedata/CUSA00001/SLOT0/data.bin") && !saved("CUSA00001") &&
              !saved("cusa00001/SLOT0/data.bin") && !saved("notes.txt"),
          "and nothing that is in no game's folder");
    check(!saved("CUSA00001/SLOT0/sce_sys/corrupted") &&
              !saved("CUSA00001/sce_bu_tmp_SLOT0/data.bin"),
          "nor the mark of one left open, or a backup half made");

    std::printf("a save cut off as it was written\n");
    const std::string slot = "/1000/savedata/CUSA00001/SLOT0";
    const std::string save = ann + "/home" + slot, mark = save + "/sce_sys/corrupted";
    put(save + "/data.bin", "level 1\n");
    put(save + "/sce_sys/param.sfo", "sfo\n");
    check(beforeStart(e, d, ann, "Ann", "note\n", "ps4", &err) &&
              text(ann + "/last-good" + slot + "/data.bin") == "level 1\n",
          "a start keeps a whole copy of the save it starts from");
    put(save + "/data.bin", "level 2\n");
    shadps4KeepSaves(ann);
    check(text(ann + "/last-good" + slot + "/data.bin") == "level 2\n",
          "and a save closed as the game plays takes its place");
    put(mark, "");
    put(save + "/data.bin", "lev");
    shadps4KeepSaves(ann);
    check(text(ann + "/last-good" + slot + "/data.bin") == "level 2\n",
          "one still open never does");
    check(afterEnd(e, d, ann, &err) && text(save + "/data.bin") == "level 2\n" && !isFile(mark),
          "killed there, the save goes back to its last whole copy");
    check(text(ann + "/cut-off" + slot + "/data.bin") == "lev",
          "with what was cut off kept aside");
    const time_t now = ::time(nullptr);
    put(save + "/data.bin", "level 3\n");
    put(mark, "");
    setTime(mark, now - 600);
    mendSaves(e, ann);
    check(text(save + "/data.bin") == "level 3\n" && !isFile(mark),
          "a game that holds its save open as it plays loses nothing");
    put(mark, "");
    setTime(save + "/data.bin", now - 600);
    setTime(save + "/sce_sys/param.sfo", now - 600);
    mendSaves(e, ann);
    check(text(save + "/data.bin") == "level 3\n" && !isFile(mark),
          "nor does one opened and not yet written to");
    const std::string first = ben + "/home" + slot;
    put(first + "/data.bin", "lev");
    put(first + "/sce_sys/corrupted", "");
    mendSaves(e, ben);
    check(text(first + "/data.bin") == "lev" && !isFile(first + "/sce_sys/corrupted"),
          "a first save cut off, with no copy of it, is left as it is");
    removeTree(save);
    shadps4KeepSaves(ann);
    check(!isDir(ann + "/last-good" + slot), "a save the game deleted is not brought back");

    std::printf("\n%s\n", failures ? "FAILED" : "all of it holds");
    removeTree(root);
    return failures ? 1 : 0;
}

}  // namespace cab::standalone
