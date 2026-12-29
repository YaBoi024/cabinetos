// --pinball-memory-test: the machine memory a pinball table's folder came
// with starts each new player, and no player's memory ever reaches another
// (standalone_vpx.cpp, #812), through the calls a download and a start make.
// In a scratch root, with no Visual Pinball X, no server and no screen: the
// test writes what PinMAME writes at a quit.

#include "standalone.h"
#include "standalone_internal.h"

#include "fileio.h"
#include "storage.h"

#include <stdlib.h>

#include <cstdio>
#include <string>
#include <vector>

namespace cab::standalone {

namespace {

std::string text(const std::string& path) {
    const std::vector<uint8_t> b = cab::readBytes(path);
    return std::string(b.begin(), b.end());
}

void put(const std::string& path, const char* what) {
    storage::makeDirs(path.substr(0, path.find_last_of('/')));
    cab::writeBytes(path, std::string(what));
}

}  // namespace

int tableMemoryTest() {
    using namespace detail;
    std::printf("a pinball table's own machine memory starts a new player\n\n");
    int failures = 0;
    auto check = [&](bool ok, const char* what) {
        std::printf("  %s  %s\n", ok ? "ok  " : "FAIL", what);
        if (!ok) ++failures;
    };
    char made[] = "/tmp/cabinetos-pinball-memory-XXXXXX";
    if (!mkdtemp(made)) {
        std::fprintf(stderr, "[pinball memory] could not make a scratch root\n");
        return 1;
    }
    const std::string root = made;
    const Emulator& vpx = *find("vpinball");
    const std::string ann = root + "/saves/ann", ben = root + "/saves/ben";
    storage::makeDirs(ann);
    storage::makeDirs(ben);
    std::string err;
    // A table's folder as RomM sends it, with a machine ROM.
    const auto folder = [&](const char* name) {
        const std::string d = root + "/cache/" + name;
        put(d + "/Table.vpx", "table\n");
        put(d + "/pinmame/roms/mach.zip", "rom\n");
        return d;
    };
    const std::string mine = "/pinmame/nvram/mach.nv";

    std::printf("a table whose folder came with its memory\n");
    {
        const std::string d = folder("1 - Shipped");
        put(d + mine, "the table's own\n");
        check(keepTableMemory(d, &err) && text(d + "/.cabinetos-memory/mach.nv") ==
                                              "the table's own\n",
              "unpacked: its memory is kept aside in the folder");
        check(!pressesResetFirst(vpx, d, ann), "a new player's first start presses no Reset");
        check(vpxBeforeStart(d, ann, "note\n", &err) && text(d + mine) == "the table's own\n",
              "and starts from a copy of the table's own");
        put(d + mine, "ann's scores\n");
        check(vpxAfterEnd(d, ann, &err) &&
                  text(vpxSaveRoot(ann) + mine) == "ann's scores\n" && !hasPlayingNote(d),
              "what the machine wrote is Ann's save");
        check(!pressesResetFirst(vpx, d, ben) && vpxBeforeStart(d, ben, "note\n", &err) &&
                  text(d + mine) == "the table's own\n",
              "the next new player starts from the table's own, never from Ann's");
        put(d + mine, "ben's scores\n");
        check(vpxAfterEnd(d, ben, &err), "Ben's game ends");
        check(vpxBeforeStart(d, ann, "note\n", &err) && text(d + mine) == "ann's scores\n" &&
                  vpxAfterEnd(d, ann, &err),
              "Ann comes back to Ann's own");
        check(text(d + "/.cabinetos-memory/mach.nv") == "the table's own\n",
              "the table's own is as it came, after three games");
    }

    std::printf("a folder packed the older way, its memory in nvram/\n");
    {
        const std::string d = folder("2 - Older");
        put(d + "/nvram/mach.nv", "the older place\n");
        const std::string cid = root + "/saves/cid";
        storage::makeDirs(cid);
        check(keepTableMemory(d, &err) && !pressesResetFirst(vpx, d, cid) &&
                  vpxBeforeStart(d, cid, "note\n", &err) &&
                  text(d + mine) == "the older place\n" && vpxAfterEnd(d, cid, &err),
              "a new player starts from it, where PinMAME reads it");
        const std::string both = folder("3 - Both");
        put(both + mine, "today's place\n");
        put(both + "/nvram/mach.nv", "the older place\n");
        check(keepTableMemory(both, &err) &&
                  text(both + "/.cabinetos-memory/mach.nv") == "today's place\n",
              "with one in each place, today's is the one kept");
    }

    std::printf("a table whose folder came with none\n");
    {
        const std::string d = folder("4 - Plain");
        const std::string dee = root + "/saves/dee";
        storage::makeDirs(dee);
        check(keepTableMemory(d, &err) && !isDir(d + "/.cabinetos-memory"),
              "nothing is kept");
        check(pressesResetFirst(vpx, d, dee), "a new player's first start presses Reset, as before");
        check(vpxBeforeStart(d, dee, "note\n", &err) && !isFile(d + mine),
              "on a machine with empty memory");
        put(d + mine, "dee's scores\n");
        check(vpxAfterEnd(d, dee, &err) && !pressesResetFirst(vpx, d, dee),
              "and Dee's second start presses none");
        const std::string eli = root + "/saves/eli";
        storage::makeDirs(eli);
        check(pressesResetFirst(vpx, d, eli) && vpxBeforeStart(d, eli, "note\n", &err) &&
                  !isFile(d + mine) && vpxAfterEnd(d, eli, &err),
              "the next new player gets empty memory and a Reset, never Dee's");
    }

    std::printf("a folder fetched again\n");
    {
        const std::string d = folder("5 - Again");
        put(d + mine, "the first\n");
        check(keepTableMemory(d, &err), "the first time");
        put(d + mine, "the second\n");
        check(keepTableMemory(d, &err) && text(d + "/.cabinetos-memory/mach.nv") == "the second\n",
              "what RomM sends now replaces what was kept");
        const std::string fay = root + "/saves/fay";
        storage::makeDirs(fay);
        check(vpxBeforeStart(d, fay, "note\n", &err), "a game starts and the console goes down");
        put(d + mine, "fay's scores\n");
        check(keepTableMemory(d, &err) && text(d + "/.cabinetos-memory/mach.nv") == "the second\n",
              "a folder holding a player's save is never taken for the table's own");
        const std::string none = root + "/cache/6 - No table";
        storage::makeDirs(none);
        check(keepTableMemory(none, &err), "a folder with no table is left alone");
    }

    removeTree(root);
    std::printf("\n%s\n", failures ? "FAILED" : "all of it as it should be");
    return failures ? 1 : 0;
}

}  // namespace cab::standalone
