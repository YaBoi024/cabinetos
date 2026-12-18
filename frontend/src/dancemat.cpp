#include "dancemat.h"

#include <dirent.h>
#include <fcntl.h>
#include <sys/socket.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <iterator>

#include "core.h"
#include "fileio.h"
#include "guitar.h"
#include "players.h"

namespace dancemat {

namespace {

// Konami's PS3 mat, by its id: its name says "DDR Mat", not "dance".
constexpr uint16_t kKonamiVendor = 0x1ccf;
constexpr uint16_t kKonamiMat = 0x1010;

// THE REPORT WHOSE ARROWS ARE READ: Konami's PS3 mat's HID report descriptor,
// read from sysfs on the A9 (2026-12-17), a PS3 pad's. One report of 27 bytes
// with no report id: 13 buttons and 3 bits of padding (bytes 0 and 1), the
// hat and 4 bits of padding (byte 2), four 8-bit axes (3 to 6), twelve vendor
// bytes, usages 0x20 to 0x2B (7 to 18), of which the first four are the
// arrows, then four 10-bit axes in 16 bits each (19 to 26).
constexpr uint8_t kReport[] = {
    0x05, 0x01, 0x09, 0x05, 0xa1, 0x01, 0x15, 0x00, 0x25, 0x01, 0x35, 0x00,
    0x45, 0x01, 0x75, 0x01, 0x95, 0x0d, 0x05, 0x09, 0x19, 0x01, 0x29, 0x0d,
    0x81, 0x02, 0x95, 0x03, 0x81, 0x01, 0x05, 0x01, 0x25, 0x07, 0x46, 0x3b,
    0x01, 0x75, 0x04, 0x95, 0x01, 0x65, 0x14, 0x09, 0x39, 0x81, 0x42, 0x65,
    0x00, 0x95, 0x01, 0x81, 0x01, 0x26, 0xff, 0x00, 0x46, 0xff, 0x00, 0x09,
    0x30, 0x09, 0x31, 0x09, 0x32, 0x09, 0x35, 0x75, 0x08, 0x95, 0x04, 0x81,
    0x02, 0x06, 0x00, 0xff, 0x09, 0x20, 0x09, 0x21, 0x09, 0x22, 0x09, 0x23,
    0x09, 0x24, 0x09, 0x25, 0x09, 0x26, 0x09, 0x27, 0x09, 0x28, 0x09, 0x29,
    0x09, 0x2a, 0x09, 0x2b, 0x95, 0x0c, 0x81, 0x02, 0x0a, 0x21, 0x26, 0x95,
    0x08, 0xb1, 0x02, 0x0a, 0x21, 0x26, 0x91, 0x02, 0x26, 0xff, 0x03, 0x46,
    0xff, 0x03, 0x09, 0x2c, 0x09, 0x2d, 0x09, 0x2e, 0x09, 0x2f, 0x75, 0x10,
    0x95, 0x04, 0x81, 0x02, 0xc0,
};
// Where its arrows are: right, left, up, down.
constexpr size_t kRight = 7, kLeft = 8, kUp = 9, kDown = 10;
// Stepped on: 0xff measured; anything past half counts.
constexpr uint8_t kStepped = 0x80;

// THE MAT'S BUTTONS, which SDL's controller list (gamecontrollerdb.txt) does
// not have: left to guess from the kernel's names, SDL took Square for Cross
// and Select for L2 (on the A9, 2026-12-17). Its pads are a PS3 pad's buttons
// in a PS3 pad's order, measured from the raw report on the A9: Square 1,
// Cross 2, Circle 3, Triangle 4, Select 9, Start 10. SDL numbers them from 0
// in the kernel's key order, which keeps the report's. Only the measured
// buttons are named; the arrows are the hat, as SDL found them.
std::string mapping() {
    char line[256];
    std::snprintf(line, sizeof line,
                  "03000000%02x%02x0000%02x%02x000010010000,Konami DDR Mat for PlayStation 3,"
                  "a:b1,b:b2,x:b0,y:b3,back:b8,start:b9,"
                  "dpup:h0.1,dpright:h0.2,dpdown:h0.4,dpleft:h0.8,platform:Linux,",
                  kKonamiVendor & 0xff, kKonamiVendor >> 8, kKonamiMat & 0xff, kKonamiMat >> 8);
    return line;
}

std::string realDir(const std::string& path) {
    std::error_code ec;
    const std::filesystem::path p = std::filesystem::canonical(path, ec);
    return ec ? std::string() : p.string();
}

// One seat's raw node while a game plays.
struct Reader {
    SDL_JoystickID pad = 0;   // whose node it is; 0 for none
    int fd = -1;
    bool heard = false;       // a report has come since it was opened
    uint32_t arrows = 0;      // the arrows in the last report
};
Reader gReaders[players::kMax];

void shut(Reader& r) {
    if (r.fd >= 0) ::close(r.fd);
    r = Reader{};
}

// Every report waiting, the last one kept; the node closed, and SDL's d-pad
// back, when the mat is gone.
uint32_t poll(Reader& r, uint32_t fromSdl) {
    if (r.fd < 0) return fromSdl;
    uint8_t buf[64];
    for (;;) {
        const ssize_t n = ::read(r.fd, buf, sizeof buf);
        if (n > 0) {
            uint32_t a = 0;
            if (arrows(buf, static_cast<size_t>(n), a)) {
                r.arrows = a;
                r.heard = true;
            }
            continue;
        }
        if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) break;
        if (n < 0 && errno == EINTR) continue;
        std::fprintf(stderr, "[dancemat] the mat's raw node went: the d-pad as SDL reads it\n");
        ::close(r.fd);
        r.fd = -1;
        r.heard = false;
        break;
    }
    return r.heard ? r.arrows : fromSdl;
}

}  // namespace

bool isMat(const guitar::Identity& id) {
    if (id.vendor == kKonamiVendor && id.product == kKonamiMat) return true;
    return guitar::says(id, "dance");
}

void addMapping() {
    if (SDL_AddGamepadMapping(mapping().c_str()) < 0)
        std::fprintf(stderr, "[dancemat] Konami's mat's buttons not given to SDL: %s\n", SDL_GetError());
}

bool knownReport(const std::vector<uint8_t>& d) {
    return d.size() == sizeof kReport && std::equal(d.begin(), d.end(), std::begin(kReport));
}

std::string rawNode(const std::string& sys, const char* path) {
    const std::string p = path ? path : "";
    std::string dir;
    if (p.rfind("/dev/input/", 0) == 0)
        dir = realDir(sys + "/class/input/" + p.substr(11) + "/device");
    else if (p.rfind("/dev/hidraw", 0) == 0)
        dir = realDir(sys + "/class/hidraw/" + p.substr(5) + "/device");
    // Up to the HID device: the one with a report descriptor.
    for (int up = 0; up < 4 && !dir.empty() && dir != "/"; ++up) {
        if (::access((dir + "/report_descriptor").c_str(), F_OK) == 0) break;
        dir = dir.substr(0, dir.find_last_of('/'));
    }
    if (dir.empty() || !knownReport(cab::readToEnd(dir + "/report_descriptor"))) return {};
    DIR* d = ::opendir((dir + "/hidraw").c_str());
    if (!d) return {};
    std::string node;
    while (dirent* e = ::readdir(d))
        if (std::string(e->d_name).rfind("hidraw", 0) == 0) {
            node = std::string("/dev/") + e->d_name;
            break;
        }
    ::closedir(d);
    return node;
}

bool arrows(const uint8_t* report, size_t n, uint32_t& out) {
    if (!report || n <= kDown) return false;
    using cab::bit;
    out = 0;
    if (report[kRight] >= kStepped) out |= bit(cab::Right);
    if (report[kLeft] >= kStepped) out |= bit(cab::Left);
    if (report[kUp] >= kStepped) out |= bit(cab::Up);
    if (report[kDown] >= kStepped) out |= bit(cab::Down);
    return true;
}

uint32_t dpad(int player, SDL_JoystickID pad, const Mat* mat, uint32_t fromSdl) {
    if (!mat || mat->raw.empty() || player < 0 || player >= players::kMax) return fromSdl;
    Reader& r = gReaders[player];
    if (r.pad != pad) {
        shut(r);
        r.pad = pad;
        r.fd = ::open(mat->raw.c_str(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        if (r.fd < 0)
            std::fprintf(stderr, "[dancemat] could not open %s: %s; the d-pad as SDL reads it\n",
                         mat->raw.c_str(), std::strerror(errno));
        else
            std::fprintf(stderr, "[dancemat] player %d's arrows from %s\n", player + 1, mat->raw.c_str());
    }
    return poll(r, fromSdl);
}

void close() {
    for (Reader& r : gReaders) shut(r);
}

SelectHold::Step SelectHold::step(SDL_JoystickID pad, bool down, uint64_t nowMs) {
    if (pad != pad_) *this = SelectHold{};
    pad_ = pad;
    Step s;
    if (down && !down_) {
        since_ = nowMs;
        fired_ = false;
    } else if (!down && down_ && !fired_) {
        tapUntil_ = nowMs + kTapMs;
    }
    down_ = down;
    if (down && !fired_ && nowMs - since_ >= kPauseHoldMs) {
        fired_ = true;
        s.pause = true;
    }
    s.select = !down && nowMs < tapUntil_;
    return s;
}

// ---- --dance-mat-test ------------------------------------------------------------

int test() {
    int failures = 0;
    auto check = [&](bool ok, const char* what) {
        std::printf("  %s  %s\n", ok ? "ok  " : "FAIL", what);
        if (!ok) ++failures;
    };
    using cab::bit;
    const uint32_t kU = bit(cab::Up), kD = bit(cab::Down), kL = bit(cab::Left), kR = bit(cab::Right);

    // ---- The rule
    {
        guitar::Identity konami;
        konami.vendor = kKonamiVendor;
        konami.product = kKonamiMat;
        konami.device = "Konami Digital Entertainment DDR Mat for PlayStation(R)3";
        check(isMat(konami), "Konami's PS3 mat, 1CCF:1010, is a mat by its id");
        guitar::Identity named;
        named.vendor = 0x0079;
        named.product = 0x0011;
        named.device = "USB Dance Pad";
        check(isMat(named), "a pad the kernel names \"USB Dance Pad\" is a mat by the word");
        named.device = "";
        named.usbProduct = "DANCE MAT";
        check(isMat(named), "and one whose USB product string says \"DANCE MAT\"");
        bool none = true;
        for (const char* n : {"Sony PLAYSTATION(R)3 Controller", "Xbox 360 Controller",
                              "Konami Digital Entertainment Guitar", "Generic X-Box pad",
                              "Logitech Dual Action", ""}) {
            guitar::Identity pad;
            pad.vendor = 0x054c;
            pad.product = 0x0268;
            pad.device = n;
            none = none && !isMat(pad);
        }
        check(none, "NOT A MAT: a DualShock 3, an Xbox 360 pad, a Konami guitar, a generic pad, a "
                    "Logitech and a nameless pad");
        guitar::Identity other = konami;
        other.product = 0x1011;
        other.device = "Konami Digital Entertainment Controller";
        check(!isMat(other), "NOT A MAT: another Konami product with no \"dance\" in its name");
    }

    // ---- The report and its four bytes
    {
        // At rest, then each arrow, then both jumps, as raw-mat.txt has them
        // (2026-12-16): the hat at byte 2 says 8, nothing, on a jump.
        auto report = [](uint8_t hat, uint8_t r, uint8_t l, uint8_t u, uint8_t d) {
            std::vector<uint8_t> v = {0x00, 0x00, hat, 0x80, 0x80, 0x80, 0x80, r, l, u, d};
            v.resize(27, 0x00);
            return v;
        };
        auto read = [](const std::vector<uint8_t>& v) {
            uint32_t a = 0xffffffffu;
            return arrows(v.data(), v.size(), a) ? a : 0xffffffffu;
        };
        check(read(report(8, 0, 0, 0, 0)) == 0, "at rest: no arrow");
        check(read(report(2, 0xff, 0, 0, 0)) == kR, "byte 7 stepped on: right");
        check(read(report(6, 0, 0xff, 0, 0)) == kL, "byte 8: left");
        check(read(report(0, 0, 0, 0xff, 0)) == kU, "byte 9: up");
        check(read(report(4, 0, 0, 0, 0xff)) == kD, "byte 10: down");
        check(read(report(8, 0xff, 0xff, 0, 0)) == (kL | kR),
              "A JUMP ON LEFT AND RIGHT: both, though the hat says nothing");
        check(read(report(8, 0, 0, 0xff, 0xff)) == (kU | kD), "A JUMP ON UP AND DOWN: both");
        check(read(report(8, 0xff, 0xff, 0xff, 0xff)) == (kU | kD | kL | kR), "all four at once: all four");
        const std::vector<uint8_t> shortReport = {0x00, 0x00, 0x08, 0x80, 0x80, 0x80, 0x80, 0xff, 0xff, 0xff};
        check(read(shortReport) == 0xffffffffu, "a report too short to hold byte 10 is not read");
        check(knownReport(std::vector<uint8_t>(std::begin(kReport), std::end(kReport))),
              "Konami's descriptor is the known report");
        std::vector<uint8_t> changed(std::begin(kReport), std::end(kReport));
        changed[17] = 0x0c;   // 12 buttons, not 13
        check(!knownReport(changed), "a descriptor one byte different is not");
        check(!knownReport({}), "nor an empty one");

        // The node read as play.cpp reads it, from a socket that keeps each
        // report whole as hidraw does.
        int sv[2];
        if (::socketpair(AF_UNIX, SOCK_SEQPACKET | SOCK_NONBLOCK, 0, sv) != 0) {
            check(false, "a socket pair for the reports");
        } else {
            Reader r;
            r.pad = 1;
            r.fd = sv[0];
            check(poll(r, kL) == kL, "no report yet: the d-pad as SDL reads it");
            auto send = [&](const std::vector<uint8_t>& v) { return ::write(sv[1], v.data(), v.size()); };
            send(report(6, 0, 0xff, 0, 0));
            send(report(8, 0xff, 0xff, 0, 0));
            check(poll(r, 0) == (kL | kR), "two reports waiting: the last, left and right, though SDL "
                                           "reads nothing");
            check(poll(r, kU) == (kL | kR), "no new report: the last one still holds");
            send(report(8, 0, 0, 0, 0));
            check(poll(r, kL) == 0, "stepped off: nothing, whatever SDL says");
            ::close(sv[1]);
            check(poll(r, kD) == kD && r.fd < 0, "the mat gone: the node closed, SDL's d-pad back");
            shut(r);
        }
    }

    // ---- A pad that is not a mat
    {
        bool same = true;
        for (uint32_t bits : {0u, kU, kL | kR, kU | kD | kL | kR})
            same = same && dpad(0, 7, nullptr, bits) == bits;
        check(same, "A PAD THAT IS NOT A MAT keeps its d-pad as SDL reads it, every arrow and pair");
        const Mat noRaw;
        check(dpad(0, 7, &noRaw, kL) == kL, "a mat whose report is not the known one plays as SDL reads it");
    }

    // ---- Finding the node, in a sysfs laid out as the kernel's
    {
        namespace fs = std::filesystem;
        std::error_code ec;
        const fs::path sys = fs::temp_directory_path() / ("dance-mat-test-" + std::to_string(::getpid()));
        fs::remove_all(sys, ec);
        const fs::path hid = sys / "devices/pci0000:00/usb3/3-2/3-2:1.0/0003:1CCF:1010.0001";
        fs::create_directories(hid / "input/input3", ec);
        fs::create_directories(hid / "hidraw/hidraw0", ec);
        fs::create_directories(sys / "class/input/event3", ec);
        fs::create_directories(sys / "class/hidraw/hidraw0", ec);
        fs::create_directory_symlink(hid / "input/input3", sys / "class/input/event3/device", ec);
        fs::create_directory_symlink(hid, sys / "class/hidraw/hidraw0/device", ec);
        cab::writeBytes((hid / "report_descriptor").string(), kReport, sizeof kReport);
        check(rawNode(sys.string(), "/dev/input/event3") == "/dev/hidraw0",
              "the mat's event node leads to its raw node, hidraw0, through its HID device");
        check(rawNode(sys.string(), "/dev/hidraw0") == "/dev/hidraw0", "and a raw node to itself");
        const uint8_t pad[] = {0x05, 0x01, 0x09, 0x05, 0xa1, 0x01, 0xc0};
        cab::writeBytes((hid / "report_descriptor").string(), pad, sizeof pad);
        check(rawNode(sys.string(), "/dev/input/event3").empty(),
              "another report descriptor: no node, the d-pad stays SDL's");
        check(rawNode(sys.string(), "/dev/input/event9").empty(), "a node with no device: none");
        fs::remove_all(sys, ec);
    }

    // ---- Select held
    {
        SelectHold h;
        uint64_t t = 1000;
        bool heard = false, paused = false;
        auto run = [&](bool down, uint64_t untilMs) {
            heard = paused = false;
            for (; t <= untilMs; t += 16) {
                const SelectHold::Step s = h.step(5, down, t);
                heard = heard || s.select;
                paused = paused || s.pause;
            }
        };
        run(true, 1500);
        check(!heard && !paused, "Select held half a second: the game hears nothing yet");
        run(false, 1700);
        check(heard && !paused, "let go before two seconds: the game hears it as a tap");
        check(!h.step(5, false, t + 200).select, "and the tap ends");
        t += 400;
        const uint64_t start = t;
        run(true, start + 1984);
        check(!paused && !heard, "held just under two seconds: nothing yet");
        run(true, start + 2100);
        check(paused && !heard, "TWO SECONDS: the pause menu, and the game hears no Select");
        run(true, start + 4500);
        check(!paused, "held on: once only");
        run(false, start + 4800);
        check(!heard && !paused, "let go after the pause: no tap");
        h.step(5, true, t);
        const SelectHold::Step other = h.step(6, false, t + 50);
        check(!other.select && !other.pause, "another pad in the seat drops the hold: no tap");
    }

    // ---- Konami's mat's buttons, as measured on the A9: each pad's number in
    // the report, and the button it is on a PS3 pad
    {
        const std::string line = mapping();
        check(line.rfind("03000000cf1c00001010000010010000,", 0) == 0,
              "the mapping is for Konami's mat: USB, 1CCF:1010, version 0110");
        const struct {
            int report;
            const char* sdl;
            const char* what;
        } pads[] = {
            {1, "x", "Square is Square"},     {2, "a", "Cross is Cross"},
            {3, "b", "Circle is Circle"},     {4, "y", "Triangle is Triangle"},
            {9, "back", "Select is Select"},  {10, "start", "Start is Start"},
        };
        for (const auto& p : pads) {
            const std::string want = std::string(",") + p.sdl + ":b" + std::to_string(p.report - 1) + ",";
            check(line.find(want) != std::string::npos, p.what);
        }
        check(line.find("platform:Linux,") != std::string::npos, "for Linux, where SDL reads it");
    }

    std::printf("\n%s\n", failures ? "FAILED" : "all passed");
    return failures ? 1 : 0;
}

}  // namespace dancemat
