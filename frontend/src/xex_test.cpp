// `--xbox-kinect-mark-test` (#890, xex.h): which Xbox 360 games go to Xenia's
// Kinect build, by the mark in the game's own program, with made-up programs
// in memory and nothing else. No game file is needed: the layouts are XEX2's,
// XDVDFS's and STFS's, a few KB of each.

#include "xex.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace cab::xex {
namespace {

void be32At(std::vector<uint8_t>& v, size_t at, uint32_t x) {
    for (int i = 0; i < 4; ++i) v[at + i] = static_cast<uint8_t>(x >> (24 - 8 * i));
}
void le32At(std::vector<uint8_t>& v, size_t at, uint32_t x) {
    for (int i = 0; i < 4; ++i) v[at + i] = static_cast<uint8_t>(x >> (8 * i));
}

// A program with this title and these system flags, its title `far` from the
// start as a long header puts it.
std::vector<uint8_t> program(uint32_t title, uint32_t system, size_t far = 0x200) {
    std::vector<uint8_t> v(far + 0x100, 0);
    std::memcpy(v.data(), "XEX2", 4);
    be32At(v, 0x14, 2);
    be32At(v, 0x18, 0x30100);
    be32At(v, 0x1C, system);
    be32At(v, 0x20, 0x40006);
    be32At(v, 0x24, static_cast<uint32_t>(far));
    be32At(v, far, 0x11223344);
    be32At(v, far + 12, title);
    return v;
}

// A disc image with that program as its default.xex, behind another file.
std::vector<uint8_t> disc(const std::vector<uint8_t>& xex) {
    std::vector<uint8_t> v(0x10000 + 8 * 2048, 0);
    std::memcpy(&v[0x10000], "MICROSOFT*XBOX*MEDIA", 20);
    le32At(v, 0x10014, 33);   // the folder's sector and size
    le32At(v, 0x10018, 64);
    const size_t dir = 33 * 2048;
    v[dir + 2] = 8;           // the first file's right-hand neighbour, at 32
    v[dir + 13] = 7;
    std::memcpy(&v[dir + 14], "aaa.bin", 7);
    le32At(v, dir + 32 + 4, 35);
    le32At(v, dir + 32 + 8, static_cast<uint32_t>(xex.size()));
    v[dir + 32 + 13] = 11;
    std::memcpy(&v[dir + 32 + 14], "Default.xex", 11);
    std::memcpy(&v[35 * 2048], xex.data(), xex.size());
    return v;
}

// A downloaded game's package with that program as its default.xex, its first
// block the last before a hash table, so its second is past one.
std::vector<uint8_t> packaged(const std::vector<uint8_t>& xex, bool writable) {
    const uint32_t per = writable ? 2 : 1;
    auto at = [&](uint32_t n) {
        return 0xB000 + (n + (n / 0xAA + 1) * per + (n >= 0xAA ? per : 0)) * size_t{4096};
    };
    std::vector<uint8_t> v(at(0xAC), 0);
    std::memcpy(v.data(), writable ? "CON " : "LIVE", 4);
    be32At(v, 0x340, 0xAD0E);
    be32At(v, 0x344, 0xD0000);
    v[0x379] = 0x24;
    v[0x37B] = writable ? 0 : 1;
    v[0x37C] = 1;
    const size_t t = at(0);
    std::memcpy(&v[t], "data", 4);
    v[t + 0x28] = 0x80 | 4;
    v[t + 0x32] = v[t + 0x33] = 0xFF;
    std::memcpy(&v[t + 0x40], "default.xex", 11);   // one in a folder is not the game's
    v[t + 0x40 + 0x28] = 11;
    std::memcpy(&v[t + 0x80], "Default.xex", 11);
    v[t + 0x80 + 0x28] = 0x40 | 11;
    v[t + 0x80 + 0x2F] = 0xA9;
    v[t + 0x80 + 0x32] = v[t + 0x80 + 0x33] = 0xFF;
    be32At(v, t + 0x80 + 0x34, static_cast<uint32_t>(xex.size()));
    std::memcpy(&v[at(0xA9)], xex.data(), std::min<size_t>(4096, xex.size()));
    if (xex.size() > 4096) std::memcpy(&v[at(0xAA)], &xex[4096], xex.size() - 4096);
    return v;
}

}  // namespace

int test() {
    int failures = 0;
    auto check = [&](bool ok, const char* what) {
        std::printf("  %s  %s\n", ok ? "ok  " : "FAIL", what);
        if (!ok) ++failures;
    };
    int reads = 0;
    auto titleOf = [&](const std::vector<uint8_t>& file, bool* read360) {
        reads = 0;
        Header h;
        const ReadFn read = [&](uint64_t at, size_t n) {
            ++reads;
            if (at + n > file.size()) return std::vector<uint8_t>();
            return std::vector<uint8_t>(file.begin() + static_cast<std::ptrdiff_t>(at),
                                        file.begin() + static_cast<std::ptrdiff_t>(at + n));
        };
        *read360 = gameHeader(file.size(), read, &h);
        return *read360 ? kinectTitle(h) : std::string();   // as its callers ask
    };
    bool ok = false;

    check(titleOf(program(0x373307D2, 0x40), &ok) == "373307D2" && ok && reads == 1,
          "a game marked as requiring a Kinect goes to the Kinect build, told in one read");
    check(titleOf(program(0x4D5309C9, 0x80), &ok).empty() && ok,
          "one that can also be played with a Kinect stays in the ordinary one");
    check(titleOf(program(0x4D5307E6, 0x400), &ok).empty() && ok,
          "and so does one with neither mark");
    check(titleOf(program(0x584D07D1, 0), &ok) == "584D07D1" &&
              titleOf(program(0x584D07D7, 0), &ok) == "584D07D7",
          "the Avatar Editor and Kinect ID setup go by title, marked or not");
    check(titleOf(program(0x373307D9, 0xC0, 0x3000), &ok) == "373307D9" && ok,
          "a title further into a long header is read there");
    check(titleOf(disc(program(0x373307D2, 0x40)), &ok) == "373307D2" && ok,
          "a disc image: its default.xex, whatever its case");
    check(titleOf(disc(program(0x4D530AA4, 0x80)), &ok).empty() && ok,
          "a disc image of an ordinary game");
    check(titleOf(packaged(program(0x58410B79, 0x40), false), &ok) == "58410B79" && ok &&
              titleOf(packaged(program(0x58410B79, 0x40, 0x1200), false), &ok) == "58410B79" && ok,
          "a downloaded game's package: its own default.xex, on past a hash table");
    check(titleOf(packaged(program(0x58410B79, 0x40, 0x1200), true), &ok) == "58410B79" && ok,
          "and one of the kind with two of each table");
    std::vector<uint8_t> cut = program(0x373307D2, 0x40);
    cut.resize(0x20);
    check(titleOf(cut, &ok).empty() && !ok, "a file cut short is no answer");
    check(titleOf(std::vector<uint8_t>(4096, 0x55), &ok).empty() && !ok,
          "a file that is neither is no answer");

    std::printf("%s\n", failures ? "Kinect mark test FAILED" : "Kinect mark test passed");
    return failures ? 1 : 0;
}

}  // namespace cab::xex
