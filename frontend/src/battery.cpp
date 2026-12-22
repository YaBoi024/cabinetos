#include "battery.h"

#include <linux/netlink.h>
#include <poll.h>
#include <sys/eventfd.h>
#include <sys/socket.h>
#include <unistd.h>

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <chrono>
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <fstream>
#include <map>
#include <mutex>
#include <thread>
#include <vector>

#include "bluetooth.h"
#include "wiiboard.h"
#include "wiiremote.h"

namespace battery {
namespace {

constexpr const char* kSupplies = "/sys/class/power_supply";
// FORK (handheld): the key under which the machine's own battery is kept, for
// the pad that is a handheld's own controls (players.cpp).
constexpr const char* kSystemKey = "system";

std::string firstLine(const std::string& path) {
    std::ifstream f(path);
    std::string line;
    std::getline(f, line);
    return line;
}

std::string realDir(const std::string& path) {
    char buf[PATH_MAX];
    if (!::realpath(path.c_str(), buf)) return {};
    return buf;
}

struct Entry {
    Reading reading;
    std::string model;
};

using Clock = std::chrono::steady_clock;

// Rule 3's pads, by Bluetooth address: a pad is here while a frame asks for
// it, and goes once none has for kForget (gone, or the kernel answers now).
struct Watched {
    Reading reading;
    bool noService = false;   // bluez said no Battery Service: never asked again
    Clock::time_point wanted;
    Clock::time_point next;   // when to ask bluez; a new pad's is now
    int early = 0;            // asks at kSoon so far
};
constexpr auto kEvery = std::chrono::minutes(1);
constexpr auto kSystemEvery = std::chrono::seconds(10);   // FORK (handheld): the machine's own
// A pad that has only just connected: asked every kSoon, kEarly times, then
// once a minute like the rest. bluez may have no level yet, and an Xbox
// Series pad's first is wrong (50% for about 4 s, then its 100%; the
// reference console, 2026-12-12, #815), so a first answer does not end
// these. A pad bluez never gets a level from costs no more than one it does.
constexpr auto kSoon = std::chrono::seconds(5);
constexpr int kEarly = 6;
constexpr auto kForget = std::chrono::seconds(10);

std::mutex gLock;
std::map<std::string, Entry> gByDevice;   // the HID device's sysfs dir -> its reading
std::map<std::string, Watched> gWatched;  // rule 3: the pad's address -> bluez's reading
std::map<std::string, Reading> gBoards;   // a board's address, lower case -> its reading
int gWake = -1;                           // an eventfd: a new pad for rule 3
std::once_flag gStarted;

// Every battery the kernel has for a device (scope Device: never the machine's
// own), read again. On the worker thread only: a HID battery's capacity can be
// asked of the pad over the air.
void scan() {
    std::map<std::string, Entry> now;
    std::map<std::string, Entry> before;
    {
        std::lock_guard<std::mutex> lk(gLock);
        before = gByDevice;
    }
    if (DIR* d = ::opendir(kSupplies)) {
        while (dirent* e = ::readdir(d)) {
            if (e->d_name[0] == '.') continue;
            // NEVER THE KERNEL WII DRIVER'S HERE (#548): a Remote's battery is
            // the console's own reading (wiiremote.h, W1-W4), and each read of
            // this one asks for a status report, which a Wii game then gets
            // too. A board's is read apart, outside Wii games (readBoards).
            if (std::strncmp(e->d_name, "wiimote_battery", 15) == 0) continue;
            const std::string p = std::string(kSupplies) + "/" + e->d_name;
            // FORK (handheld): also keep the machine's own battery (BAT1 on a
            // Steam Deck: no scope file), under kSystemKey.
            const std::string scope = firstLine(p + "/scope");
            const bool system = scope != "Device" &&
                                firstLine(p + "/type") == "Battery" &&
                                std::strncmp(e->d_name, "BAT", 3) == 0;
            if (scope != "Device" && !system) continue;
            const std::string dev = system ? std::string(kSystemKey) : realDir(p + "/device");
            if (dev.empty()) continue;
            Entry en;
            en.model = firstLine(p + "/model_name");
            if (en.model.empty()) en.model = e->d_name;   // hid-nintendo gives none
            const auto was = before.find(dev);
            const int wasSegments = was == before.end() ? 0 : was->second.reading.segments;
            const std::string cap = firstLine(p + "/capacity");
            char* end = nullptr;
            const long pct = cap.empty() ? -1 : std::strtol(cap.c_str(), &end, 10);
            if (!cap.empty() && end && *end == '\0' && pct >= 0)
                en.reading.segments = segmentsOf(static_cast<int>(pct), wasSegments);
            else
                en.reading.segments = segmentsOfLevel(firstLine(p + "/capacity_level"));
            en.reading.charging = firstLine(p + "/status") == "Charging";
            if (en.reading.segments == 0) en.reading.charging = false;
            if (was == before.end() || was->second.reading.segments != en.reading.segments ||
                was->second.reading.charging != en.reading.charging)
                std::fprintf(stderr, "[battery] %s: %d of 4%s\n", en.model.c_str(),
                             en.reading.segments, en.reading.charging ? ", charging" : "");
            now[dev] = std::move(en);
        }
        ::closedir(d);
    }
    std::lock_guard<std::mutex> lk(gLock);
    gByDevice = std::move(now);
}

// FORK (handheld): whether the machine has a battery of its own.
bool hasSystemBattery() {
    std::lock_guard<std::mutex> lk(gLock);
    return gByDevice.count(kSystemKey) > 0;
}

std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

// THE BOARDS' BATTERIES, from Linux's Wii driver (battery.h, board). Never in a
// Wii game: the last reading stands. Returns when to read them again: in
// kSoon while a board on has none yet (the driver may still be setting it up),
// else in kEvery while one is on, else never.
Clock::duration readBoards() {
    if (wiiremote::gameRunning()) return kEvery;
    std::map<std::string, Reading> now;
    bool missing = false;
    if (DIR* d = ::opendir(kSupplies)) {
        while (dirent* e = ::readdir(d)) {
            if (std::strncmp(e->d_name, "wiimote_battery", 15) != 0) continue;
            const std::string p = std::string(kSupplies) + "/" + e->d_name;
            std::string name, address;
            std::ifstream ev(p + "/device/uevent");
            for (std::string line; std::getline(ev, line);) {
                if (line.rfind("HID_NAME=", 0) == 0) name = line.substr(9);
                if (line.rfind("HID_UNIQ=", 0) == 0) address = lower(line.substr(9));
            }
            if (!wiiboard::isName(name) || address.empty()) continue;
            const std::string cap = firstLine(p + "/capacity");
            char* end = nullptr;
            const long pct = cap.empty() ? -1 : std::strtol(cap.c_str(), &end, 10);
            Reading r;
            if (!cap.empty() && end && *end == '\0' && pct >= 0) r.segments = segmentsOfBoard(static_cast<int>(pct));
            missing = missing || r.segments == 0;
            now[address] = r;
        }
        ::closedir(d);
    }
    std::lock_guard<std::mutex> lk(gLock);
    for (const auto& [address, r] : now) {
        auto was = gBoards.find(address);
        if (was == gBoards.end() || was->second.segments != r.segments)
            std::fprintf(stderr, "[battery] Balance Board %s: %d of 4\n", address.c_str(), r.segments);
    }
    gBoards = std::move(now);
    if (missing) return kSoon;
    return gBoards.empty() ? Clock::duration::max() : kEvery;
}

// Rule 3: asks bluez for every pad that is due, outside the lock, since
// each is a process. A pad no frame has asked for in kForget is dropped
// here. Returns how long until the next one is due.
Clock::duration askBluez() {
    std::vector<std::string> due;
    {
        std::lock_guard<std::mutex> lk(gLock);
        const Clock::time_point now = Clock::now();
        for (auto it = gWatched.begin(); it != gWatched.end();) {
            if (now - it->second.wanted > kForget) {
                it = gWatched.erase(it);
                continue;
            }
            if (!it->second.noService && now >= it->second.next) due.push_back(it->first);
            ++it;
        }
    }
    for (const std::string& address : due) {
        const bt::Battery b = bt::battery(address);
        std::lock_guard<std::mutex> lk(gLock);
        auto it = gWatched.find(address);
        if (it == gWatched.end()) continue;
        Watched& w = it->second;
        const int was = w.reading.segments;
        w.noService = !b.service;
        w.reading.segments = segmentsOf(b.percent, was);
        const bool soon = b.service && w.early < kEarly;
        if (soon) ++w.early;
        w.next = Clock::now() + (soon ? kSoon : kEvery);
        if (w.reading.segments != was || w.noService)
            std::fprintf(stderr, "[battery] %s over Bluetooth: %s\n", address.c_str(),
                         w.noService ? "no Battery Service"
                                     : (std::to_string(w.reading.segments) + " of 4").c_str());
    }
    std::lock_guard<std::mutex> lk(gLock);
    Clock::duration wait = Clock::duration::max();
    const Clock::time_point now = Clock::now();
    for (const auto& [address, w] : gWatched)
        if (!w.noService) wait = std::min(wait, w.next > now ? w.next - now : Clock::duration{});
    return wait;
}

// The kernel's own events, the ones udev hears: a battery added, gone or
// changed says so here, so the kernel's are not read on a timer. Without the
// socket (it cannot fail on a normal system) a minute's re-read stands in.
// The wake is a new pad for rule 3, and the timeout bluez's next ask.
void run() {
    scan();
    Clock::time_point boardsDue = Clock::now();
    int fd = ::socket(AF_NETLINK, SOCK_DGRAM | SOCK_CLOEXEC, NETLINK_KOBJECT_UEVENT);
    sockaddr_nl addr{};
    addr.nl_family = AF_NETLINK;
    addr.nl_groups = 1;
    if (fd < 0 || ::bind(fd, reinterpret_cast<sockaddr*>(&addr), sizeof addr) != 0) {
        std::fprintf(stderr, "[battery] no kernel events (%s); reading every minute\n",
                     std::strerror(errno));
        if (fd >= 0) ::close(fd);
        fd = -1;
    }
    Clock::time_point rescan = Clock::now() + kEvery;
    char buf[8192];
    for (;;) {
        Clock::duration wait = askBluez();
        {
            const Clock::time_point now = Clock::now();
            if (now >= boardsDue) {
                const Clock::duration next = readBoards();
                boardsDue = next == Clock::duration::max() ? Clock::time_point::max() : now + next;
            }
            if (boardsDue != Clock::time_point::max()) wait = std::min(wait, boardsDue - now);
        }
        // FORK (handheld): the Deck's own battery changes its charging state
        // without always telling udev, so with one it is read every ten seconds.
        const Clock::duration every = hasSystemBattery() ? Clock::duration(kSystemEvery) : Clock::duration(kEvery);
        if (fd < 0 || hasSystemBattery()) {
            const Clock::time_point now = Clock::now();
            rescan = std::min(rescan, now + every);
            if (now >= rescan) {
                scan();
                rescan = now + every;
            }
            wait = std::min(wait, rescan - now);
        }
        int timeout = -1;
        if (wait != Clock::duration::max())
            timeout = static_cast<int>(
                std::chrono::duration_cast<std::chrono::milliseconds>(wait).count()) + 1;
        pollfd fds[2] = {{fd, POLLIN, 0}, {gWake, POLLIN, 0}};   // poll skips a -1
        if (::poll(fds, 2, timeout) <= 0) continue;
        if (fds[1].revents & POLLIN) {
            uint64_t n;
            (void)::read(gWake, &n, sizeof n);
        }
        if (!(fds[0].revents & POLLIN)) continue;
        const ssize_t n = ::recv(fd, buf, sizeof buf - 1, 0);
        if (n <= 0) continue;
        buf[n] = '\0';
        // "change@/devices/...\0ACTION=change\0...SUBSYSTEM=power_supply\0..."
        bool battery = false;
        for (ssize_t i = 0; i < n; i += static_cast<ssize_t>(std::strlen(buf + i)) + 1)
            if (std::strcmp(buf + i, "SUBSYSTEM=power_supply") == 0) battery = true;
        if (battery) {
            scan();
            boardsDue = Clock::now();   // a board's entry comes and goes with it
        }
    }
}

// Rule 1, as the worker last found it.
Reading kernel(const std::string& dir) {
    if (dir.empty()) return {};
    std::lock_guard<std::mutex> lk(gLock);
    auto it = gByDevice.find(dir);
    return it == gByDevice.end() ? Reading{} : it->second.reading;
}

// Rule 2.
Reading sdl(SDL_Gamepad* gp) {
    Reading r;
    if (!gp) return r;
    int pct = -1;
    switch (SDL_GetGamepadPowerInfo(gp, &pct)) {
        case SDL_POWERSTATE_ON_BATTERY:
            r.segments = segmentsOf(pct, 0);
            break;
        case SDL_POWERSTATE_CHARGING:
            r.segments = segmentsOf(pct, 0);
            r.charging = r.segments > 0;
            break;
        case SDL_POWERSTATE_CHARGED:
            r.segments = 4;
            break;
        default:
            break;
    }
    return r;
}

// Rule 3's reading, as last found; a pad not watched yet is from now on,
// and the worker is woken to ask at once. So is one nobody asked for in
// kForget: the worker drops such a pad only when it next wakes, which can be
// a minute away, and a pad turned off and on again with new batteries in
// that minute must not show the old ones.
Reading bluetooth(const std::string& address) {
    if (address.empty()) return {};
    bool added = false;
    Reading r;
    {
        std::lock_guard<std::mutex> lk(gLock);
        const Clock::time_point now = Clock::now();
        auto [it, isNew] = gWatched.try_emplace(address);
        if (!isNew && now - it->second.wanted > kForget) {
            it->second = Watched{};
            isNew = true;
        }
        it->second.wanted = now;
        if (isNew) it->second.next = now;
        added = isNew;
        r = it->second.reading;
    }
    if (added && gWake >= 0) {
        const uint64_t one = 1;
        (void)::write(gWake, &one, sizeof one);
    }
    return r;
}

}  // namespace

Reading board(const std::string& address) {
    std::lock_guard<std::mutex> lk(gLock);
    auto it = gBoards.find(lower(address));
    return it == gBoards.end() ? Reading{} : it->second;
}

void start() {
    std::call_once(gStarted, [] {
        gWake = ::eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK);
        std::thread(run).detach();
    });
}

std::string deviceDir(const char* sdlPath) {
    if (!sdlPath) return {};
    const std::string path = sdlPath;
    // The input device's parent and the hidraw node's device are both the HID
    // device, which is what a pad's battery entry hangs from.
    if (path.rfind("/dev/input/", 0) == 0)
        return realDir("/sys/class/input/" + path.substr(11) + "/device/device");
    if (path.rfind("/dev/hidraw", 0) == 0)
        return realDir("/sys/class/hidraw/" + path.substr(5) + "/device");
    return {};
}

std::string systemDir() { return kSystemKey; }

Reading pad(const std::string& dir, SDL_Gamepad* gp, const std::string& address) {
    Reading r = kernel(dir);
    if (r.segments == 0) r = sdl(gp);
    if (r.segments == 0) r = bluetooth(address);
    return r;
}

int segmentsOf(int percent, int was) {
    if (percent < 0) return 0;
    percent = std::min(percent, 100);
    auto raw = [](int p) { return p > 75 ? 4 : p > 50 ? 3 : p > 25 ? 2 : 1; };
    const int r = raw(percent);
    if (was <= 0 || r <= was) return r;
    // Up a segment only once clear of the line by 3%.
    return std::max(was, raw(percent - 3));
}

int segmentsOfLevel(const std::string& level) {
    if (level == "Full") return 4;
    if (level == "High") return 3;
    if (level == "Normal") return 2;
    if (level == "Low" || level == "Critical") return 1;
    return 0;
}

int segmentsOfWii(uint8_t byte) {
    if (byte >= 0x55) return 4;
    if (byte >= 0x44) return 3;
    if (byte >= 0x33) return 2;
    return 1;
}

int segmentsOfBoard(int percent) {
    if (percent < 0) return 0;
    // The thresholds as the driver's percentage of them, rounded down as it is.
    auto pct = [](int byte) { return byte * 100 / 255; };
    if (percent >= pct(0x82)) return 4;
    if (percent >= pct(0x7d)) return 3;
    if (percent >= pct(0x78)) return 2;
    return 1;
}

int test() {
    int failures = 0;
    auto check = [&](bool ok, const char* what) {
        std::printf("  %s  %s\n", ok ? "ok  " : "FAIL", what);
        if (!ok) ++failures;
    };
    check(segmentsOf(100, 0) == 4 && segmentsOf(76, 0) == 4, "above 75% is four");
    check(segmentsOf(75, 0) == 3 && segmentsOf(52, 0) == 3, "51-75% is three (the Xbox's 52%)");
    check(segmentsOf(50, 0) == 2 && segmentsOf(26, 0) == 2, "26-50% is two");
    check(segmentsOf(25, 0) == 1 && segmentsOf(0, 0) == 1, "25% and under is the last, the warning");
    check(segmentsOf(10, 0) == 1 && segmentsOf(40, 0) == 2 && segmentsOf(70, 0) == 3,
          "SDL's Xbox steps 10/40/70/100 come out 1/2/3/4");
    check(segmentsOf(25, 0) == 1 && segmentsOf(50, 0) == 2 && segmentsOf(75, 0) == 3,
          "a pad stepping in 25s reaches the warning before empty");
    check(segmentsOf(-1, 3) == 0, "no percentage is no reading");
    check(segmentsOf(51, 2) == 2, "at 51% from two it stays two (no flicker)");
    check(segmentsOf(53, 2) == 2 && segmentsOf(54, 2) == 3, "and goes to three 3% past the line");
    check(segmentsOf(50, 3) == 2, "going down is at once");
    check(segmentsOf(27, 1) == 1 && segmentsOf(29, 1) == 2,
          "the warning segment lets go only 3% past 25");
    check(segmentsOf(90, 1) == 4, "a big jump up (a pad charged off the console) is not held back");
    check(segmentsOfLevel("Full") == 4 && segmentsOfLevel("High") == 3 &&
              segmentsOfLevel("Normal") == 2,
          "levels: Full 4, High 3, Normal 2");
    check(segmentsOfLevel("Low") == 1 && segmentsOfLevel("Critical") == 1,
          "Low and Critical are the warning");
    check(segmentsOfLevel("Unknown") == 0 && segmentsOfLevel("") == 0, "Unknown is no reading");
    check(segmentsOfWii(0xc8) == 4 && segmentsOfWii(112) == 4 && segmentsOfWii(0x55) == 4,
          "Wii: 0x55 and up is four (the alkalines measured at 112)");
    check(segmentsOfWii(0x54) == 3 && segmentsOfWii(0x44) == 3, "Wii: 0x44-0x54 is three");
    check(segmentsOfWii(0x43) == 2 && segmentsOfWii(0x33) == 2, "Wii: 0x33-0x43 is two");
    check(segmentsOfWii(0x32) == 1 && segmentsOfWii(0) == 1, "Wii: under 0x33 is the last");
    check(segmentsOfBoard(69) == 4 && segmentsOfBoard(100) == 4 && segmentsOfBoard(50) == 4,
          "board: 0x82 and up is four (the reference board read 69%)");
    check(segmentsOfBoard(49) == 3, "board: 0x7D-0x81 is three");
    check(segmentsOfBoard(48) == 2 && segmentsOfBoard(47) == 2, "board: 0x78-0x7C is two");
    check(segmentsOfBoard(46) == 1 && segmentsOfBoard(0) == 1, "board: under 0x78 is the last, the warning");
    check(segmentsOfBoard(-1) == 0, "board: no percentage is no reading");
    // Rule 3: `bluetoothctl info` as bluez 5.87 prints it on the reference
    // console for an Xbox Series pad (2026-12-10) and a DualSense, a classic
    // pad; the addresses made up.
    const std::string xbox =
        "Device AA:BB:CC:DD:EE:01 (public)\n"
        "\tName: Xbox Wireless Controller\n"
        "\tConnected: yes\n"
        "\tUUID: Device Information        (0000180a-0000-1000-8000-00805f9b34fb)\n"
        "\tUUID: Battery Service           (0000180f-0000-1000-8000-00805f9b34fb)\n"
        "\tUUID: Human Interface Device    (00001812-0000-1000-8000-00805f9b34fb)\n"
        "\tModalias: usb:v045Ep0B13d0523\n";
    const bt::Battery low = bt::batteryOf(xbox + "\tBattery Percentage: 0x15 (21)\n");
    check(low.service && low.percent == 21 && segmentsOf(low.percent, 0) == 1,
          "Bluetooth: the Xbox pad's 0x15 (21) is 21%, the warning");
    const bt::Battery full = bt::batteryOf(xbox + "\tBattery Percentage: 0x64 (100)\n");
    check(full.service && full.percent == 100, "Bluetooth: 0x64 (100) is 100%");
    const bt::Battery early = bt::batteryOf(xbox);
    check(early.service && early.percent == -1 && segmentsOf(early.percent, 0) == 0,
          "Bluetooth: a pad bluez has not read yet has the service and no reading");
    const bt::Battery classic = bt::batteryOf(
        "Device AA:BB:CC:DD:EE:02 (public)\n"
        "\tName: DualSense Wireless Controller\n"
        "\tUUID: Human Interface Device... (00001124-0000-1000-8000-00805f9b34fb)\n");
    check(!classic.service && classic.percent == -1,
          "Bluetooth: a classic pad has no Battery Service, so it is never asked again");
    check(bt::batteryOf(xbox + "\tBattery Percentage: 0x15\n").percent == -1 &&
              bt::batteryOf(xbox + "\tBattery Percentage: 0x65 (101)\n").percent == -1 &&
              bt::batteryOf(xbox + "\tBattery Percentage: ()\n").percent == -1,
          "Bluetooth: a line not in bluez's shape, or past 100%, is no reading");
    check(bt::batteryOf("").percent == -1 && !bt::batteryOf("").service,
          "Bluetooth: no answer at all is no reading");
    std::printf("%s\n", failures ? "FAILED" : "all passed");
    return failures ? 1 : 0;
}

}  // namespace battery
