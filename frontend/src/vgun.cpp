// The virtual light guns; the rule is in vgun.h.

#include "vgun.h"

#include <dirent.h>
#include <fcntl.h>
#include <linux/input.h>
#include <linux/uinput.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include <SDL3/SDL.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

namespace cab::vgun {
namespace {

constexpr int kRange = 32767;
constexpr uint16_t kVersion = 1;

// A gun's buttons and the codes they go out on, in each layout (vgun.h).
struct Key {
    lightgun::Button button;
    unsigned code;
};
constexpr Key kBatocera[] = {
    {lightgun::kTrigger, BTN_LEFT}, {lightgun::kSecond, BTN_RIGHT}, {lightgun::kStart, BTN_MIDDLE},
    {lightgun::kCoin, BTN_1},       {lightgun::kThird, BTN_2},      {lightgun::kUp, BTN_5},
    {lightgun::kDown, BTN_6},       {lightgun::kLeft, BTN_7},       {lightgun::kRight, BTN_8},
};
constexpr Key kPs3Move[] = {
    {lightgun::kTrigger, BTN_LEFT}, {lightgun::kSecond, BTN_RIGHT}, {lightgun::kStart, BTN_MIDDLE},
    {lightgun::kCoin, BTN_3},       {lightgun::kThird, BTN_1},      {lightgun::kUp, BTN_5},
    {lightgun::kDown, BTN_1},       {lightgun::kLeft, BTN_6},       {lightgun::kRight, BTN_2},
};
constexpr size_t kKeyCount = sizeof kBatocera / sizeof kBatocera[0];
static_assert(sizeof kPs3Move / sizeof kPs3Move[0] == kKeyCount, "one code per button in each");

const Key* keysOf(Layout layout) { return layout == Layout::Ps3Move ? kPs3Move : kBatocera; }

// What a gun holding `held` holds on `code`: any of the buttons sent on it.
bool codeHeld(const Key* keys, uint16_t held, unsigned code) {
    for (size_t i = 0; i < kKeyCount; ++i)
        if (keys[i].code == code && (held & keys[i].button)) return true;
    return false;
}

std::mutex gLock;
int gFd[kGuns] = {-1, -1};
// The layout the guns open now were made in.
const Key* gKeys = kBatocera;
// What each was last told, so only a change is written.
int gX[kGuns] = {kRange / 2, kRange / 2}, gY[kGuns] = {kRange / 2, kRange / 2};
uint16_t gHeld[kGuns] = {0, 0};

void emit(int fd, int type, int code, int value) {
    input_event ev{};
    ev.type = static_cast<uint16_t>(type);
    ev.code = static_cast<uint16_t>(code);
    ev.value = value;
    if (::write(fd, &ev, sizeof ev) < 0) {
        // Nothing useful to do mid-game; open() already said whether it worked.
    }
}

int create(int n, const Key* keys) {
    const int fd = ::open("/dev/uinput", O_WRONLY | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0) return -1;
    bool ok = ioctl(fd, UI_SET_EVBIT, EV_KEY) == 0 && ioctl(fd, UI_SET_EVBIT, EV_ABS) == 0 &&
              ioctl(fd, UI_SET_ABSBIT, ABS_X) == 0 && ioctl(fd, UI_SET_ABSBIT, ABS_Y) == 0;
    for (size_t i = 0; i < kKeyCount; ++i) ok = ok && ioctl(fd, UI_SET_KEYBIT, keys[i].code) == 0;
    const std::string where = phys(n);
    ok = ok && ioctl(fd, UI_SET_PHYS, where.c_str()) == 0;
    uinput_setup setup{};
    setup.id.bustype = BUS_VIRTUAL;
    setup.id.vendor = kVendor;
    setup.id.product = static_cast<uint16_t>(product(n));
    setup.id.version = kVersion;
    std::snprintf(setup.name, sizeof setup.name, "%s", name(n).c_str());
    ok = ok && ioctl(fd, UI_DEV_SETUP, &setup) == 0;
    for (const int axis : {ABS_X, ABS_Y}) {
        uinput_abs_setup a{};
        a.code = static_cast<uint16_t>(axis);
        a.absinfo.minimum = 0;
        a.absinfo.maximum = kRange;
        a.absinfo.value = kRange / 2;
        ok = ok && ioctl(fd, UI_ABS_SETUP, &a) == 0;
    }
    ok = ok && ioctl(fd, UI_DEV_CREATE) == 0;
    if (!ok) {
        ::close(fd);
        return -1;
    }
    return fd;
}

// Writes what changed for gun `n`, under gLock.
void send(int n, int x, int y, uint16_t held) {
    const int fd = gFd[n];
    if (fd < 0) return;
    bool any = false;
    if (x != gX[n]) {
        emit(fd, EV_ABS, ABS_X, gX[n] = x);
        any = true;
    }
    if (y != gY[n]) {
        emit(fd, EV_ABS, ABS_Y, gY[n] = y);
        any = true;
    }
    for (size_t i = 0; i < kKeyCount; ++i) {
        const unsigned code = gKeys[i].code;
        bool first = true;   // each code once, where it first comes
        for (size_t j = 0; j < i; ++j) first = first && gKeys[j].code != code;
        if (!first) continue;
        const bool now = codeHeld(gKeys, held, code);
        if (now == codeHeld(gKeys, gHeld[n], code)) continue;
        emit(fd, EV_KEY, static_cast<int>(code), now ? 1 : 0);
        any = true;
    }
    gHeld[n] = held;
    if (any) emit(fd, EV_SYN, SYN_REPORT, 0);
}

int toRange(float share) {
    return static_cast<int>(std::lround(std::fmin(std::fmax(share, 0.0f), 1.0f) * kRange));
}

// The input device the uinput device `fd` made (`/sys/class/input/inputN`).
std::string sysPathOf(int fd) {
    char sys[64] = {};
    if (fd < 0 || ioctl(fd, UI_GET_SYSNAME(sizeof sys - 1), sys) < 0) return "";
    return std::string("/sys/class/input/") + sys;
}

// The event node of the input device at `sys` (`/dev/input/eventN`), or empty.
std::string eventNodeAt(const std::string& sys) {
    std::string node;
    if (DIR* d = sys.empty() ? nullptr : opendir(sys.c_str())) {
        while (const dirent* e = readdir(d))
            if (std::strncmp(e->d_name, "event", 5) == 0) node = std::string("/dev/input/") + e->d_name;
        closedir(d);
    }
    return node;
}

}  // namespace

std::string name(int n) { return "CabinetOS light gun " + std::to_string(n + 1); }
std::string phys(int n) { return "cabinetos-light-gun-" + std::to_string(n + 1); }
unsigned product(int n) { return 0xcab2u + static_cast<unsigned>(n); }

std::string eventNode(int n) {
    if (n < 0 || n >= kGuns) return "";
    std::lock_guard<std::mutex> lk(gLock);
    return eventNodeAt(sysPathOf(gFd[n]));
}

unsigned code(lightgun::Button b, Layout layout) {
    const Key* keys = keysOf(layout);
    for (size_t i = 0; i < kKeyCount; ++i)
        if (keys[i].button == b) return keys[i].code;
    return 0;
}

bool open(Layout layout) {
    std::lock_guard<std::mutex> lk(gLock);
    const Key* keys = keysOf(layout);
    // Guns made in another layout are made again in this one.
    for (int& fd : gFd) {
        if (fd < 0 || gKeys == keys) continue;
        ioctl(fd, UI_DEV_DESTROY);
        ::close(fd);
        fd = -1;
    }
    gKeys = keys;
    bool ok = true;
    for (int n = 0; n < kGuns; ++n) {
        if (gFd[n] >= 0) continue;
        gFd[n] = create(n, keys);
        gX[n] = gY[n] = kRange / 2;
        gHeld[n] = 0;
        ok = ok && gFd[n] >= 0;
    }
    if (!ok) {
        for (int& fd : gFd) {
            if (fd >= 0) ::close(fd);
            fd = -1;
        }
        std::fprintf(stderr, "[lightgun] no virtual guns: /dev/uinput would not make them\n");
        return false;
    }
    std::fprintf(stderr, "[lightgun] virtual guns 1 and 2 made, in %s layout\n",
                 layout == Layout::Ps3Move ? "RPCS3's Move's" : "Batocera's");
    return true;
}

void close() {
    std::lock_guard<std::mutex> lk(gLock);
    for (int n = 0; n < kGuns; ++n) {
        if (gFd[n] < 0) continue;
        send(n, gX[n], gY[n], 0);
        ioctl(gFd[n], UI_DEV_DESTROY);
        ::close(gFd[n]);
        gFd[n] = -1;
    }
}

void set(int n, const lightgun::Gun& g) {
    if (n < 0 || n >= kGuns) return;
    std::lock_guard<std::mutex> lk(gLock);
    // A gun that has gone keeps its aim and lets go of everything.
    if (!g.present) send(n, gX[n], gY[n], 0);
    else send(n, toRange(g.x), toRange(g.y), g.buttons);
}

void releaseAll() {
    std::lock_guard<std::mutex> lk(gLock);
    for (int n = 0; n < kGuns; ++n) send(n, gX[n], gY[n], 0);
}

// ---- --virtual-gun-test ------------------------------------------------------

namespace {

std::string readLine(const std::string& path) {
    char buf[512] = {};
    FILE* f = std::fopen(path.c_str(), "r");
    if (!f) return "";
    if (!std::fgets(buf, sizeof buf, f)) buf[0] = 0;
    std::fclose(f);
    std::string s(buf);
    while (!s.empty() && (s.back() == '\n' || s.back() == ' ')) s.pop_back();
    return s;
}

// Bit `bit` of a sysfs capabilities line: hex words, the highest first.
bool capability(const std::string& line, unsigned bit) {
    std::vector<unsigned long long> words;
    size_t at = 0;
    while (at < line.size()) {
        const size_t sp = line.find(' ', at);
        words.push_back(std::strtoull(line.substr(at, sp - at).c_str(), nullptr, 16));
        if (sp == std::string::npos) break;
        at = sp + 1;
    }
    const size_t word = bit / 64;
    if (word >= words.size()) return false;
    return (words[words.size() - 1 - word] >> (bit % 64)) & 1ull;
}

// Its event node, opened as an emulator opens it, or -1 (no access yet:
// udev's rule gives it, up to three seconds after it is made).
int openNode(const std::string& sys) {
    const std::string node = eventNodeAt(sys);
    for (int tries = 0; !node.empty() && tries < 60; ++tries) {
        const int fd = ::open(node.c_str(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        if (fd >= 0) return fd;
        SDL_Delay(50);
    }
    return -1;
}

// What udev's database says of the device at `sys`, once udev has taken it
// in (up to three seconds after it is made): its entry's lines, or empty.
std::string udevEntry(const std::string& sys) {
    std::string node;
    if (DIR* d = opendir(sys.c_str())) {
        while (const dirent* e = readdir(d))
            if (std::strncmp(e->d_name, "event", 5) == 0) node = e->d_name;
        closedir(d);
    }
    const std::string dev = readLine(sys + "/" + node + "/dev");
    for (int tries = 0; !node.empty() && !dev.empty() && tries < 60; ++tries) {
        std::string all;
        if (FILE* f = std::fopen(("/run/udev/data/c" + dev).c_str(), "r")) {
            char buf[256];
            while (std::fgets(buf, sizeof buf, f)) all += buf;
            std::fclose(f);
        }
        if (all.find("E:ID_INPUT=1\n") != std::string::npos) return "\n" + all;
        SDL_Delay(50);
    }
    return "";
}

bool keyDown(int fd, unsigned code) {
    unsigned char keys[KEY_MAX / 8 + 1] = {};
    return ioctl(fd, EVIOCGKEY(sizeof keys), keys) >= 0 && ((keys[code / 8] >> (code % 8)) & 1);
}

int absNow(int fd, int axis) {
    input_absinfo a{};
    return ioctl(fd, EVIOCGABS(axis), &a) >= 0 ? a.value : -1;
}

}  // namespace

int test() {
    int failures = 0;
    auto check = [&](bool ok, const char* what) {
        std::printf("  %s  %s\n", ok ? "ok  " : "FAIL", what);
        if (!ok) ++failures;
    };
    check(code(lightgun::kTrigger) == BTN_LEFT && code(lightgun::kSecond) == BTN_RIGHT &&
              code(lightgun::kStart) == BTN_MIDDLE && code(lightgun::kCoin) == BTN_1 &&
              code(lightgun::kThird) == BTN_2 && code(lightgun::kUp) == BTN_5 &&
              code(lightgun::kRight) == BTN_8,
          "a gun's buttons go out in the layout windowsarcadeloader's profiles are written for");
    constexpr Layout kMove = Layout::Ps3Move;
    check(code(lightgun::kTrigger, kMove) == BTN_LEFT && code(lightgun::kSecond, kMove) == BTN_RIGHT &&
              code(lightgun::kStart, kMove) == BTN_MIDDLE && code(lightgun::kCoin, kMove) == BTN_3 &&
              code(lightgun::kThird, kMove) == BTN_1 && code(lightgun::kUp, kMove) == BTN_5 &&
              code(lightgun::kDown, kMove) == BTN_1 && code(lightgun::kLeft, kMove) == BTN_6 &&
              code(lightgun::kRight, kMove) == BTN_2,
          "and RPCS3's in its Move's codes: T, Move, Start, Select, Cross, and the D-pad on "
          "Triangle, Cross, Square and Circle");
    check(name(0) == "CabinetOS light gun 1" && phys(1) == "cabinetos-light-gun-2" &&
              product(0) == 0xcab2 && product(1) == 0xcab3,
          "each gun has a name, a place and a product id of its own");
    for (const Layout layout : {Layout::Batocera, Layout::Ps3Move}) {
        const bool move = layout == Layout::Ps3Move;
        if (!open(layout)) {
            check(false, "both virtual guns are made (is /dev/uinput open to this user?)");
            std::printf("virtual-gun test FAILED\n");
            return 1;
        }
        int fds[kGuns] = {-1, -1};
        for (int n = 0; n < kGuns; ++n) {
            std::string sys;
            {
                std::lock_guard<std::mutex> lk(gLock);
                sys = sysPathOf(gFd[n]);
            }
            const std::string abs = readLine(sys + "/capabilities/abs");
            const std::string key = readLine(sys + "/capabilities/key");
            const Key* keys = keysOf(layout);
            bool all = true;
            for (size_t i = 0; i < kKeyCount; ++i) all = all && capability(key, keys[i].code);
            // In RPCS3's layout, no code its Move does not read.
            const bool onlyMove = !move || (!capability(key, BTN_4) && !capability(key, BTN_7) &&
                                            !capability(key, BTN_8));
            check(readLine(sys + "/name") == name(n) && readLine(sys + "/phys") == phys(n) &&
                      readLine(sys + "/id/vendor") == "1209" &&
                      readLine(sys + "/id/product") == (n == 0 ? "cab2" : "cab3"),
                  n == 0 ? "gun 1 is named, placed and numbered as the emulators' settings say"
                         : "and gun 2");
            check(capability(abs, ABS_X) && capability(abs, ABS_Y) && !capability(abs, ABS_Z) &&
                      all && onlyMove && !capability(key, BTN_0) && !capability(key, BTN_TOUCH) &&
                      !capability(key, BTN_SOUTH) && !capability(key, BTN_JOYSTICK),
                  move ? "in RPCS3's layout, an absolute pointer with its Move's codes and no "
                         "other, no pad's, tablet's or touch screen's"
                       : "an absolute pointer with the gun's buttons, and no pad's, tablet's or "
                         "touch screen's");
            // RPCS3's Move takes a gun by udev's mouse mark alone
            // (evdev_gun_handler.cpp at our pin).
            if (move) {
                const std::string entry = udevEntry(sys);
                if (entry.empty())
                    std::printf("  --    udev has no entry for gun %d: not running here\n", n + 1);
                else
                    check(entry.find("\nE:ID_INPUT_MOUSE=1\n") != std::string::npos &&
                              entry.find("ID_INPUT_TABLET") == std::string::npos &&
                              entry.find("ID_INPUT_JOYSTICK=1") == std::string::npos,
                          n == 0 ? "udev marks gun 1 a mouse, which RPCS3's Move takes a gun by"
                                 : "and gun 2");
            }
            fds[n] = openNode(sys);
        }
        if (fds[0] < 0 || fds[1] < 0) {
            std::printf("  --    their event nodes are not readable by this user: udev's rule "
                        "(72-cabinetos-light-gun.rules) is not on this console, so what is "
                        "written into them is not read back\n");
        } else if (!move) {
            lightgun::Gun g;
            g.present = true;
            g.x = 0.25f;
            g.y = 1.0f;
            g.buttons = lightgun::kTrigger | lightgun::kCoin;
            set(0, g);
            lightgun::Gun h = g;
            h.x = 0.0f;
            h.y = 0.5f;
            h.buttons = lightgun::kStart;
            set(1, h);
            check(absNow(fds[0], ABS_X) == 8192 && absNow(fds[0], ABS_Y) == kRange &&
                      keyDown(fds[0], BTN_LEFT) && keyDown(fds[0], BTN_1) &&
                      !keyDown(fds[0], BTN_MIDDLE),
                  "gun 1's aim and buttons reach its device");
            check(absNow(fds[1], ABS_X) == 0 && keyDown(fds[1], BTN_MIDDLE) &&
                      !keyDown(fds[1], BTN_LEFT),
                  "and gun 2's reach its own, not gun 1's");
            releaseAll();
            check(!keyDown(fds[0], BTN_LEFT) && !keyDown(fds[1], BTN_MIDDLE) &&
                      absNow(fds[0], ABS_X) == 8192,
                  "under the pause menu everything is let go and the aim stays");
            lightgun::Gun gone;
            set(0, g);
            set(0, gone);
            check(!keyDown(fds[0], BTN_LEFT) && absNow(fds[0], ABS_X) == 8192,
                  "a gun unplugged lets go of everything where it was aimed");
        } else {
            lightgun::Gun g;
            g.present = true;
            g.buttons = lightgun::kCoin | lightgun::kThird | lightgun::kDown;
            set(0, g);
            const bool both = keyDown(fds[0], BTN_3) && keyDown(fds[0], BTN_1);
            g.buttons = lightgun::kCoin | lightgun::kDown;
            set(0, g);
            const bool oneLeft = keyDown(fds[0], BTN_1);
            g.buttons = lightgun::kCoin;
            set(0, g);
            check(both && oneLeft && !keyDown(fds[0], BTN_1) && keyDown(fds[0], BTN_3),
                  "in RPCS3's layout the coin is Select, and Cross, which the front right and "
                  "the D-pad's down share, is held while either is");
            releaseAll();
            check(!keyDown(fds[0], BTN_3), "and everything is let go under the pause menu");
        }
        for (int fd : fds)
            if (fd >= 0) ::close(fd);
        close();
    }
    std::printf("%s\n", failures ? "virtual-gun test FAILED" : "virtual-gun test passed");
    return failures ? 1 : 0;
}

}  // namespace cab::vgun
