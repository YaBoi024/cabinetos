#include "lightgun.h"

#include "fileio.h"
#include "gunaim.h"
#include "lightgun_games.h"
#include "libretro.h"
#include "players.h"
#include "prefs.h"
#include "settings.h"
#include "storage.h"

#include <SDL3/SDL.h>

#include <dirent.h>
#include <fcntl.h>
#include <linux/input.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <climits>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <set>
#include <sstream>
#include <thread>
#include <vector>

namespace lightgun {
namespace {

using Clock = std::chrono::steady_clock;

constexpr const char* kProduct = "SindenLightgun";
// Not any real pad's id, nor a Wii Remote's (wiiremote.cpp): SDL's start at 1
// and count up. One per gun, so two guns in the menus are two controllers.
constexpr SDL_JoystickID kGunId = 0x47554E00;
constexpr int64_t kPauseHoldMs = 1000;
// How long a tap of the rear right button is held for the game, from the
// moment it is let go: six frames, which every board's coin input takes.
constexpr int64_t kCoinPulseMs = 100;

// HOW OFTEN THE GUNS ARE LOOKED FOR: every half second, and every 50 ms for
// three seconds after one of a gun's nodes could not be opened. A node udev
// has just made is refused for a moment, until udev's rule grants the console
// access (72-cabinetos-light-gun.rules): on the reference console on
// 2026-11-28 a gun's mouse node was refused at the first look after it came
// back, six times in one morning, and the one left in long enough opened at a
// later look. A node refused for longer is still tried at every look, for as
// long as it is there.
constexpr int64_t kScanMs = 500;
constexpr int64_t kRetryMs = 50;
constexpr int64_t kRetryForMs = 3000;

int64_t nowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now().time_since_epoch())
        .count();
}

// --- What the rules decide, with no device -----------------------------------

// THE REAR RIGHT BUTTON (#575 rule 10): coin or Select in a game, and held a
// second the pause menu, in every game. A tap reaches the game as it is let
// go, held for kCoinPulseMs; a hold opens the menu and gives the game nothing,
// so a pause never spends a credit. Out of a game it does nothing at all.
struct RearRight {
    bool down = false;
    int64_t since = 0;
    bool fired = false;          // this hold has opened the menu
    int64_t pulseUntil = 0;      // the coin the game sees, after a tap
};

// `toGame`: a game is playing, not under the pause menu, so a tap is its coin.
void rearRightPress(RearRight& r, bool down, int64_t t, bool toGame) {
    if (down == r.down) return;
    r.down = down;
    if (down) {
        r.since = t;
        r.fired = false;
        return;
    }
    if (toGame && !r.fired) r.pulseUntil = t + kCoinPulseMs;
}

// True once, as a hold reaches a second while a game runs (`inGame`), under
// the pause menu too, where the hold closes it as a Wii Remote's HOME does.
bool rearRightHeld(RearRight& r, int64_t t, bool inGame) {
    if (!r.down || r.fired || !inGame || t - r.since < kPauseHoldMs) return false;
    r.fired = true;
    return true;
}

bool coinOn(const RearRight& r, int64_t t) { return t < r.pulseUntil; }

// THE NEXT LOOK FOR GUNS, in ms from the last: soon while a node refused in
// the last kRetryForMs is still waiting, else at the usual pace. `refused`
// holds each waiting node and when it was first refused.
int64_t scanEvery(const std::map<std::string, int64_t>& refused, int64_t t) {
    for (const auto& [node, since] : refused)
        if (t - since < kRetryForMs) return kRetryMs;
    return kScanMs;
}

// A GUN'S PORT, the key that tells guns apart and gives a gun back at it its
// number (Numbering): its controller's PCI address and the chain of hub
// ports it hangs from, from its USB device's place in sysfs.
// "/sys/devices/pci0000:00/0000:00:08.3/0000:c8:00.0/usb3/3-1/3-1.2/3-1.2.2"
// is "0000:c8:00.0-1.2.2". Not the bus number, which the order controllers
// are found in can change; a path with no `usbN` in it is itself.
std::string portKey(const std::string& usbPath) {
    std::vector<std::string> parts;
    std::stringstream ss(usbPath);
    for (std::string p; std::getline(ss, p, '/');)
        if (!p.empty()) parts.push_back(p);
    for (size_t i = 1; i + 1 < parts.size(); ++i) {
        if (parts[i].rfind("usb", 0) != 0) continue;
        const std::string& last = parts.back();
        const size_t dash = last.find('-');
        return parts[i - 1] + "-" + (dash == std::string::npos ? last : last.substr(dash + 1));
    }
    return usbPath;
}

// WHICH GUN IS GUN 1 (#575 rule 11): the controllers' rule, with the
// controllers' own class, players::Seats, holding two seats (players.h), each
// gun known by its port. OUTSIDE A GAME THE NUMBERS CLOSE UP: the guns in are
// 1 and 2 in the order they came, so a lone gun is gun 1. DURING A GAME a gun
// that goes keeps its number while the other is in, and gets it back when it
// is back; with both gone, the first back is gun 1. A swap is refused in a
// game and holds while both stay in. NOTHING IS KEPT ACROSS A RESTART, as
// nothing of the pads' is: guns found together are numbered by their ports,
// as pads found together are numbered in the order the system lists them,
// so a swap lasts as long as a pad's does.
//
// A DROP IS NOT A GUN GOING. A gun's own USB hub can leave the bus and come
// back 0.35 s later, as a plug moved in another front port does (measured on
// the reference console on 2026-11-28), and its nodes are back within half a
// second. A gun back at its port within kDropMs is the same gun in its own
// seat, in a game or not, so a drop never swaps two players; only one away
// longer has gone, for the rule above. A game starting settles the guns
// still away, so a gun unplugged just before it does not hold its number
// through it, and the gun left is gun 1 for the game.
constexpr int64_t kDropMs = 3000;

struct Numbering {
    players::Seats seats{kMaxGuns};
    struct Away {
        std::string port;
        uint32_t id = 0;
        int64_t since = 0;
    };
    std::vector<Away> away;
    uint32_t last = 0;

    // A gun found at `port`: the id it had when it is back from a drop, a new
    // one otherwise. Seats::add then gives its number.
    uint32_t found(const std::string& port) {
        for (auto a = away.begin(); a != away.end(); ++a)
            if (a->port == port) {
                const uint32_t id = a->id;
                away.erase(a);
                return id;
            }
        return ++last;
    }
    void gone(uint32_t id, const std::string& port, int64_t t) { away.push_back({port, id, t}); }
    // The guns away longer than a drop, or every gun away (`all`), have gone.
    void settle(int64_t t, bool all) {
        std::erase_if(away, [&](const Away& a) {
            if (!all && t - a.since < kDropMs) return false;
            seats.remove(a.id);
            return true;
        });
    }
    void setInGame(bool on, int64_t t) {
        if (on && !seats.inGame()) settle(t, true);
        seats.setInGame(on);
    }
};

// THE GUNS IN THEIR SEATS (seated, playable), as of `t`: bit n for gun n + 1
// plugged in, or gone for less than a drop's kDropMs and still in its seat.
// Called with gLock held.
template <typename Devices>
unsigned seatedBits(const Devices& devices, const Numbering& numbers, int64_t t) {
    unsigned bits = 0;
    for (const auto& d : devices)
        if (d.slot >= 0 && d.slot < kMaxGuns && d.aimFd >= 0) bits |= 1u << d.slot;
    for (const Numbering::Away& a : numbers.away)
        if (const int p = numbers.seats.playerOf(a.id); t - a.since < kDropMs && p >= 0 && p < kMaxGuns)
            bits |= 1u << p;
    return bits;
}

// GUN `n`'S PORT IN ITS SEAT (seatPort), as of `t`: plugged in, or gone for
// less than a drop's kDropMs and still seated; empty otherwise. Called with
// gLock held.
template <typename Devices>
std::string seatPortOf(const Devices& devices, const Numbering& numbers, int n, int64_t t) {
    for (const auto& d : devices)
        if (d.slot == n && d.aimFd >= 0) return d.port;
    for (const Numbering::Away& a : numbers.away)
        if (t - a.since < kDropMs && numbers.seats.playerOf(a.id) == n) return a.port;
    return {};
}

// IN THE MENUS a gun is a small controller (#575 rule 4 and rule 10): the
// trigger selects, the pump goes back, the rear left button is Start and the
// D-pad moves. The front right and rear right buttons do nothing there.
struct MenuPress {
    uint16_t bit;
    SDL_GamepadButton button;
};
constexpr MenuPress kMenu[] = {
    {kTrigger, SDL_GAMEPAD_BUTTON_SOUTH},    {kSecond, SDL_GAMEPAD_BUTTON_EAST},
    {kStart, SDL_GAMEPAD_BUTTON_START},      {kUp, SDL_GAMEPAD_BUTTON_DPAD_UP},
    {kDown, SDL_GAMEPAD_BUTTON_DPAD_DOWN},   {kLeft, SDL_GAMEPAD_BUTTON_DPAD_LEFT},
    {kRight, SDL_GAMEPAD_BUTTON_DPAD_RIGHT},
};

// A key code of the gun's to its button; 0 for one that is none of them.
// kCoin stands for the rear right button as pressed, before the rule above.
// THE REAR BUTTONS IN EITHER OF SINDEN'S TWO SETS: its software gives the gun
// it numbers 1 the keys 1 and 5 (MAME's player 1 Start and coin) and the gun
// it numbers 2 the keys 2 and 6 (its config file's ButtonRearLeftP2 and
// ButtonRearRightP2), and the gun keeps what it was given. In the image every
// gun's own copy numbers it 1 (system_files/usr/libexec/cabinetos-sinden), but
// a gun may still hold 2's keys from a copy that drove two guns, so both sets
// are read from every gun: each gun's own nodes already say which gun pressed.
uint16_t buttonOf(unsigned code) {
    switch (code) {
        case BTN_LEFT: return kTrigger;
        case BTN_RIGHT: return kSecond;
        case BTN_MIDDLE: return kThird;
        case KEY_1:
        case KEY_2: return kStart;
        case KEY_5:
        case KEY_6: return kCoin;
        case KEY_UP: return kUp;
        case KEY_DOWN: return kDown;
        case KEY_LEFT: return kLeft;
        case KEY_RIGHT: return kRight;
        default: return 0;
    }
}

// --- The guns plugged in --------------------------------------------------------

struct Device {
    std::string usb;       // its USB device in sysfs
    std::string port;      // portKey
    std::string id;        // its USB id, "16c0:0f01"
    uint32_t seat = 0;     // its id in the seats (Numbering)
    int slot = -1;         // its number from them, 0 for gun 1; -1 for none
    // The node with the aim (ABS_X, ABS_Y) and the one with the keys; the
    // trigger and the pump are on the first.
    std::string aimNode, keysNode;   // "event15"
    int aimFd = -1, keysFd = -1;
    int minX = 0, maxX = 32767, minY = 0, maxY = 32767;
    int rawX = 16384, rawY = 16384;
    // SINDEN'S SOFTWARE AIMS IT NOW (setAimed): until told otherwise, yes.
    bool aimed = true;
    uint16_t held = 0;               // as pressed now
    uint16_t pushed = 0;             // what the menus were told is down
    // HELD ACROSS THE CHANGE between the menus and a game, kept from the
    // side it was not pressed on until it is let go (as a pad's are, #103):
    // the trigger held as the pause menu opens is no Select, and the one
    // that pressed Resume is no shot.
    uint16_t keptFromMenus = 0, keptFromGame = 0;
    RearRight rear;
    // THE SIGHT (lightgun.h, Sight): each change between a reading on the
    // screen and one at its edge, oldest first, as (when, on the screen); the
    // latest is how it is now. And each trigger pull, with how it was then.
    // Kept for kSightKeepMs, with the change before them.
    std::deque<std::pair<int64_t, bool>> seen, shots;
    // The D-pad held left since then, -1 while it is not; and whether this
    // hold has been told (takeCalibrateHold).
    int64_t leftSince = -1;
    bool leftTold = false;
    // The aim at the middle as of the latest reading, and when it last left
    // it (parkedLately); -1 for never.
    bool atMid = false;
    int64_t leftMidAt = -1;
};

// ON THE SCREEN: in between on both axes. Sinden's readings off the border's
// frame, or with the border not seen, are exactly the ends of an axis.
bool onScreen(int x, int y, int minX, int maxX, int minY, int maxY) {
    return x > minX && x < maxX && y > minY && y < maxY;
}
bool onScreen(const Device& d) {
    return d.aimed && onScreen(d.rawX, d.rawY, d.minX, d.maxX, d.minY, d.maxY);
}

// AT THE MIDDLE to within one step on both axes: 16383 or 16384 of 0..32767.
bool atMiddle(int x, int y, int minX, int maxX, int minY, int maxY) {
    return std::abs(2 * x - (minX + maxX)) <= 2 && std::abs(2 * y - (minY + maxY)) <= 2;
}

// The latest reading's class into the time line, and what is older than
// kSightKeepMs out of it (but the change the window starts in). Nothing while
// the gun is not aimed: its time line is empty then (setAimed).
void noteSight(Device& d, int64_t t) {
    if (!d.aimed) return;
    const bool mid = atMiddle(d.rawX, d.rawY, d.minX, d.maxX, d.minY, d.maxY);
    if (d.atMid && !mid) d.leftMidAt = t;
    d.atMid = mid;
    const bool on = onScreen(d);
    if (d.seen.empty() || d.seen.back().second != on) d.seen.emplace_back(t, on);
    while (d.seen.size() > 1 && d.seen[1].first <= t - kSightKeepMs) d.seen.pop_front();
    while (!d.shots.empty() && d.shots.front().first <= t - kSightKeepMs) d.shots.pop_front();
}

// A gun's sight from `from` to `now`, out of its time line: before its first
// reading nothing is counted, either way.
Sight sightOf(const std::deque<std::pair<int64_t, bool>>& seen,
              const std::deque<std::pair<int64_t, bool>>& shots, int64_t from, int64_t now) {
    Sight s;
    for (size_t i = 0; i < seen.size(); ++i) {
        const int64_t a = std::max(seen[i].first, from);
        const int64_t b = i + 1 < seen.size() ? std::min(seen[i + 1].first, now) : now;
        if (b > a) (seen[i].second ? s.onMs : s.offMs) += b - a;
        if (i > 0 && !seen[i].second && seen[i - 1].second && seen[i].first >= from &&
            seen[i].first <= now)
            ++s.flips;
    }
    for (const auto& [t, on] : shots) {
        if (t < from || t > now) continue;
        ++s.shots;
        if (!on) ++s.shotsOff;
    }
    return s;
}

std::mutex gLock;
std::vector<Device> gDevices;
Numbering gNumbers;
std::atomic<int> gCount{0};
std::atomic<bool> gInMenus{true};
std::atomic<bool> gInGame{false};
std::atomic<bool> gPauseHold{false};
std::atomic<bool> gPressInGame{false};
std::atomic<Follower> gFollower{nullptr};
// The gun whose D-pad was held left long enough, not yet taken; -1 for none.
// Kept only while the screen takes it (setCalibrateHere).
std::atomic<int> gCalibrateHold{-1};
std::atomic<bool> gCalibrateHere{false};
// The guns a capture says are in (pretendForCapture); 0 for the real ones.
std::atomic<unsigned> gPretend{0};
std::once_flag gStarted;
// Each gun's node that could not be opened yet, and when it was first
// refused, while it is there (scanEvery). Under gLock.
std::map<std::string, int64_t> gRefused;
// Where the guns are looked for; the self-test points them at a tree of its own.
std::string gSysInput = "/sys/class/input";
std::string gDevInput = "/dev/input";

std::string readFile(const std::string& path) {
    std::ifstream in(path);
    std::stringstream ss;
    ss << in.rdbuf();
    std::string s = ss.str();
    while (!s.empty() && (s.back() == '\n' || s.back() == ' ')) s.pop_back();
    return s;
}

// The USB device an input node hangs from: the nearest folder above it in
// sysfs with an idVendor of its own. Empty when there is none.
std::string usbDeviceOf(const std::string& eventNode) {
    char real[PATH_MAX];
    if (!::realpath((gSysInput + "/" + eventNode).c_str(), real)) return {};
    std::string p = real;
    while (p.size() > 1) {
        const size_t slash = p.find_last_of('/');
        if (slash == std::string::npos || slash == 0) break;
        p.erase(slash);
        if (::access((p + "/idVendor").c_str(), F_OK) == 0) return p;
    }
    return {};
}

void pushButton(int slot, SDL_GamepadButton b, bool down) {
    SDL_Event ev{};
    ev.type = down ? SDL_EVENT_GAMEPAD_BUTTON_DOWN : SDL_EVENT_GAMEPAD_BUTTON_UP;
    ev.gbutton.timestamp = SDL_GetTicksNS();
    ev.gbutton.which = kGunId + static_cast<SDL_JoystickID>(slot);
    ev.gbutton.button = static_cast<Uint8>(b);
    ev.gbutton.down = down;
    SDL_PushEvent(&ev);
}

// The menus are told what is held, and only in the menus: a button that went
// down in a game is never a menu press, and one the menus were told is down
// is let go as the game takes the gun back.
void tellMenus(Device& d) {
    const uint16_t want = gInMenus ? static_cast<uint16_t>(d.held & ~d.keptFromMenus) : 0;
    for (const MenuPress& m : kMenu) {
        const bool now = (want & m.bit) != 0, was = (d.pushed & m.bit) != 0;
        if (now && !was && gInMenus) {
            pushButton(d.slot, m.button, true);
            d.pushed |= m.bit;
        } else if (!now && was) {
            pushButton(d.slot, m.button, false);
            d.pushed &= static_cast<uint16_t>(~m.bit);
        }
    }
}

void closeNode(int& fd, std::string& node) {
    if (fd >= 0) {
        ::ioctl(fd, EVIOCGRAB, 0);
        ::close(fd);
    }
    fd = -1;
    node.clear();
}

void readRanges(Device& d) {
    input_absinfo a{};
    if (::ioctl(d.aimFd, EVIOCGABS(ABS_X), &a) == 0 && a.maximum > a.minimum) {
        d.minX = a.minimum;
        d.maxX = a.maximum;
        d.rawX = a.value;
    }
    if (::ioctl(d.aimFd, EVIOCGABS(ABS_Y), &a) == 0 && a.maximum > a.minimum) {
        d.minY = a.minimum;
        d.maxY = a.maximum;
        d.rawY = a.value;
    }
}

// EACH GUN'S NUMBER FROM THE SEATS, after any change to them; a gun with no
// seat takes one if there is one now (a third gun, once another has gone).
// What the menus were told a gun holds is let go under the number it was
// pressed with, and kept from them until it is let go: the trigger that chose
// Make player 2 is not pressed again as the other gun. Called with gLock held.
void renumber() {
    for (const Device& d : gDevices)
        if (gNumbers.seats.playerOf(d.seat) < 0) gNumbers.seats.add(d.seat, d.port);
    int n = 0;
    for (Device& d : gDevices) {
        const int now = gNumbers.seats.playerOf(d.seat);
        if (now != d.slot) {
            if (d.slot >= 0) {
                d.keptFromMenus |= d.held;
                tellMenus(d);
                std::fprintf(stderr, "[lightgun] gun %d is gun %d now (%s)\n", d.slot + 1,
                             now + 1, d.port.c_str());
            } else if (now >= 0) {
                std::fprintf(stderr, "[lightgun] gun %d is in at %s (%s, %s)\n", now + 1,
                             d.port.c_str(), d.aimNode.empty() ? "no aim yet" : d.aimNode.c_str(),
                             d.keysNode.empty() ? "no keys yet" : d.keysNode.c_str());
            }
            d.slot = now;
        }
        n += d.slot >= 0 && d.aimFd >= 0;
    }
    gCount = n;
}

// Guns in, guns out, as of `t` (the self-test looks later than now). Called
// with gLock held.
void rescan(int64_t t = nowMs()) {
    // GONE: a node no longer there, or no longer the same device.
    for (Device& d : gDevices) {
        for (auto [fd, node] : {std::pair<int*, std::string*>{&d.aimFd, &d.aimNode},
                                std::pair<int*, std::string*>{&d.keysFd, &d.keysNode}}) {
            if (*fd < 0) continue;
            if (usbDeviceOf(*node) != d.usb) closeNode(*fd, *node);
        }
    }
    for (auto it = gDevices.begin(); it != gDevices.end();) {
        if (it->aimFd < 0 && it->keysFd < 0) {
            std::fprintf(stderr, "[lightgun] gun %d left (%s)\n", it->slot + 1, it->port.c_str());
            for (const MenuPress& m : kMenu)
                if (it->pushed & m.bit) pushButton(it->slot, m.button, false);
            gNumbers.gone(it->seat, it->port, t);
            it = gDevices.erase(it);
        } else {
            ++it;
        }
    }
    // NEW: every event node whose USB device says it is a Sinden gun. One
    // that cannot be opened yet (udev has not granted it, or anything else)
    // is said once and tried again at every look until it opens or goes, so
    // a gun that is in without its aim keeps looking for it; once it opens
    // it is grabbed, read and handed on as if it had opened at once.
    std::vector<std::string> arrived;
    std::set<std::string> waiting;
    gNumbers.settle(t, false);
    DIR* dir = ::opendir(gSysInput.c_str());
    if (!dir) {
        renumber();
        return;
    }
    while (dirent* e = ::readdir(dir)) {
        const std::string node = e->d_name;
        if (node.rfind("event", 0) != 0) continue;
        bool open = false;
        for (const Device& d : gDevices) open = open || d.aimNode == node || d.keysNode == node;
        if (open) continue;
        const std::string usb = usbDeviceOf(node);
        if (usb.empty() || readFile(usb + "/product") != kProduct) continue;
        // Its mouse has the aim and the trigger, its keyboard the rest. Any
        // other device it makes (Sinden's joystick mode) is none of ours.
        const std::string name = readFile(gSysInput + "/" + node + "/device/name");
        const bool aim = name.size() > 6 && name.compare(name.size() - 6, 6, " Mouse") == 0;
        const bool keys = name.size() > 9 && name.compare(name.size() - 9, 9, " Keyboard") == 0;
        if (!aim && !keys) continue;
        auto d = std::find_if(gDevices.begin(), gDevices.end(),
                              [&](const Device& x) { return x.usb == usb; });
        // A second of the same kind under one gun: the first stays.
        if (d != gDevices.end() && (aim ? d->aimFd : d->keysFd) >= 0) continue;
        const std::string path = gDevInput + "/" + node;
        const int fd = ::open(path.c_str(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        if (fd < 0) {
            const int err = errno;
            waiting.insert(node);
            if (gRefused.emplace(node, nowMs()).second)
                std::fprintf(stderr, "[lightgun] cannot open %s yet: %s; trying again\n",
                             path.c_str(), std::strerror(err));
            continue;
        }
        if (::ioctl(fd, EVIOCGRAB, 1) != 0)
            std::fprintf(stderr, "[lightgun] could not keep %s to itself: %s\n", path.c_str(),
                         std::strerror(errno));
        if (const auto r = gRefused.find(node); r != gRefused.end()) {
            if (d != gDevices.end() && d->slot >= 0)
                std::fprintf(stderr,
                             "[lightgun] gun %d's %s is in (%s), %lld ms after it was refused\n",
                             d->slot + 1, aim ? "aim" : "keys", node.c_str(),
                             static_cast<long long>(nowMs() - r->second));
            gRefused.erase(r);
        }
        if (d == gDevices.end()) {
            Device n;
            n.usb = usb;
            n.port = portKey(usb);
            n.id = readFile(usb + "/idVendor") + ":" + readFile(usb + "/idProduct");
            n.seat = gNumbers.found(n.port);
            gDevices.push_back(std::move(n));
            d = gDevices.end() - 1;
            arrived.push_back(d->port);
        }
        (aim ? d->aimFd : d->keysFd) = fd;
        (aim ? d->aimNode : d->keysNode) = node;
        if (aim) {
            readRanges(*d);
            noteSight(*d, nowMs());
        }
    }
    ::closedir(dir);
    // A refused node that has gone is forgotten: if its name comes again, it
    // is a new node, said again.
    for (auto it = gRefused.begin(); it != gRefused.end();)
        it = waiting.count(it->first) ? std::next(it) : gRefused.erase(it);
    // Seats for the guns that came, by their ports when more than one came
    // at once, then every gun's number from them.
    std::sort(arrived.begin(), arrived.end());
    for (const std::string& port : arrived)
        for (const Device& d : gDevices)
            if (d.port == port) gNumbers.seats.add(d.seat, port);
    renumber();
    for (const std::string& port : arrived)
        for (const Device& d : gDevices)
            if (d.port == port && d.slot < 0)
                std::fprintf(stderr, "[lightgun] a third gun at %s: not used\n", port.c_str());
}

void handle(Device& d, const input_event& ev, int64_t t) {
    if (ev.type == EV_SYN) {
        if (ev.code == SYN_REPORT) noteSight(d, t);
        return;
    }
    if (ev.type == EV_ABS) {
        if (ev.code == ABS_X) d.rawX = ev.value;
        if (ev.code == ABS_Y) d.rawY = ev.value;
        return;
    }
    if (ev.type != EV_KEY || ev.value == 2) return;
    const uint16_t b = buttonOf(ev.code);
    if (!b) return;
    const bool down = ev.value != 0;
    if (down && !gInMenus) gPressInGame = true;
    if (b == kCoin) rearRightPress(d.rear, down, t, gInGame && !gInMenus);
    if (b == kTrigger && down && d.aimed) d.shots.emplace_back(t, onScreen(d));
    if (b == kLeft) {
        d.leftSince = down ? t : -1;
        d.leftTold = false;
    }
    if (down) {
        d.held |= b;
    } else {
        d.held &= static_cast<uint16_t>(~b);
        d.keptFromMenus &= static_cast<uint16_t>(~b);
        d.keptFromGame &= static_cast<uint16_t>(~b);
    }
}

// True once per hold, as the D-pad has been held left kCalibrateHoldMs.
bool heldLeft(Device& d, int64_t t) {
    if (d.leftSince < 0 || d.leftTold || t - d.leftSince < kCalibrateHoldMs) return false;
    d.leftTold = true;
    return true;
}

// A hold on gun `slot`, kept for takeCalibrateHold where the screen takes it,
// and dropped anywhere else.
void tellCalibrateHold(int slot) {
    if (gCalibrateHere) {
        gCalibrateHold = slot;
        std::fprintf(stderr, "[lightgun] D-pad held left %lld ms on gun %d\n",
                     static_cast<long long>(kCalibrateHoldMs), slot + 1);
    } else {
        std::fprintf(stderr, "[lightgun] D-pad held left %lld ms on gun %d: dropped, no "
                             "calibration here\n",
                     static_cast<long long>(kCalibrateHoldMs), slot + 1);
    }
}

// A node that dropped events (SYN_DROPPED) is read whole again.
void resync(Device& d, int fd) {
    unsigned char keys[KEY_MAX / 8 + 1] = {};
    if (::ioctl(fd, EVIOCGKEY(sizeof keys), keys) >= 0) {
        // Both of a pair (KEY_1 and KEY_2 are one button) down if either is.
        uint16_t now = 0;
        for (unsigned code : {BTN_LEFT, BTN_RIGHT, BTN_MIDDLE, KEY_1, KEY_2, KEY_5, KEY_6, KEY_UP,
                              KEY_DOWN, KEY_LEFT, KEY_RIGHT}) {
            const bool onThisNode = fd == d.aimFd ? code >= BTN_LEFT : code < BTN_LEFT;
            if (onThisNode && ((keys[code / 8] >> (code % 8)) & 1)) now |= buttonOf(code);
        }
        const uint16_t mine = fd == d.aimFd ? static_cast<uint16_t>(kTrigger | kSecond | kThird)
                                            : static_cast<uint16_t>(~(kTrigger | kSecond | kThird));
        d.held = static_cast<uint16_t>((d.held & ~mine) | (now & mine));
        rearRightPress(d.rear, (d.held & kCoin) != 0, nowMs(), gInGame && !gInMenus);
        // A button let go while events were dropped is no longer kept.
        d.keptFromMenus &= d.held;
        d.keptFromGame &= d.held;
    }
    if (fd == d.aimFd) {
        readRanges(d);
        noteSight(d, nowMs());
    }
    // The D-pad let go of while events were dropped is no longer held.
    if (!(d.held & kLeft)) d.leftSince = -1;
}

// Reads what is waiting; false when the node has gone (unplugged).
bool drain(Device& d, int fd, int64_t t) {
    input_event evs[64];
    bool dropped = false;
    for (;;) {
        const ssize_t n = ::read(fd, evs, sizeof evs);
        if (n < 0) {
            if (errno == EAGAIN || errno == EINTR) break;
            return false;   // ENODEV: it went
        }
        if (n == 0) return false;
        const size_t count = static_cast<size_t>(n) / sizeof(input_event);
        for (size_t i = 0; i < count; ++i) {
            if (evs[i].type == EV_SYN && evs[i].code == SYN_DROPPED) dropped = true;
            else if (!dropped) handle(d, evs[i], t);
            else if (evs[i].type == EV_SYN && evs[i].code == SYN_REPORT) {
                dropped = false;
                resync(d, fd);
            }
        }
    }
    return true;
}

// THE NODES THE READER WAITS ON: a numbered gun's only. A third gun's are
// grabbed (EVIOCGRAB), so nothing else reads them, and never read: waited on,
// what it sends would wake the reader at once, every time, with nothing to
// take it. Called with gLock held.
std::vector<pollfd> watched() {
    std::vector<pollfd> fds;
    for (const Device& d : gDevices) {
        if (d.slot < 0) continue;
        if (d.aimFd >= 0) fds.push_back({d.aimFd, POLLIN, 0});
        if (d.keysFd >= 0) fds.push_back({d.keysFd, POLLIN, 0});
    }
    return fds;
}

// Gun `n` as a game sees it at `t`, under gLock (gun()).
Gun viewOf(int n, int64_t t) {
    Gun g;
    for (const Device& d : gDevices) {
        if (d.slot != n || d.aimFd < 0) continue;
        g.present = true;
        g.x = std::clamp(static_cast<float>(d.rawX - d.minX) / static_cast<float>(d.maxX - d.minX),
                         0.0f, 1.0f);
        g.y = std::clamp(static_cast<float>(d.rawY - d.minY) / static_cast<float>(d.maxY - d.minY),
                         0.0f, 1.0f);
        g.seen = onScreen(d);
        // While a menu is up its buttons are the menus' (tellMenus), and the
        // game hears none, as it hears none of a pad's (#103): the frames the
        // pause menu runs to redraw the game under it would take them as
        // shots.
        if (gInMenus) continue;
        g.buttons = static_cast<uint16_t>(d.held & ~d.keptFromGame & ~kCoin);
        if (coinOn(d.rear, t)) g.buttons |= kCoin;
    }
    return g;
}

// Tells the follower (setFollower) where both guns are now, under gLock: as
// the game hears each, and while a menu has the guns, no gun at all, so an
// emulator of its own hears neither a shot nor an aim at the calibration
// screen's target, nor at the pause menu.
void follow(int64_t t) {
    const Follower f = gFollower.load();
    if (!f) return;
    for (int n = 0; n < kMaxGuns; ++n) f(n, gInMenus ? Gun{} : viewOf(n, t));
}

void run() {
    int64_t lastScan = 0;
    for (;;) {
        std::vector<pollfd> fds;
        int64_t every = kScanMs;
        {
            std::lock_guard<std::mutex> lk(gLock);
            if (nowMs() - lastScan >= scanEvery(gRefused, nowMs())) {
                rescan();
                lastScan = nowMs();
            }
            every = scanEvery(gRefused, nowMs());
            fds = watched();
        }
        if (fds.empty()) {
            {
                std::lock_guard<std::mutex> lk(gLock);
                follow(nowMs());
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(std::min<int64_t>(every, 250)));
            continue;
        }
        ::poll(fds.data(), fds.size(), 50);
        std::lock_guard<std::mutex> lk(gLock);
        const int64_t t = nowMs();
        for (Device& d : gDevices) {
            if (d.slot < 0) continue;
            if (d.aimFd >= 0 && !drain(d, d.aimFd, t)) closeNode(d.aimFd, d.aimNode);
            if (d.keysFd >= 0 && !drain(d, d.keysFd, t)) closeNode(d.keysFd, d.keysNode);
            if (rearRightHeld(d.rear, t, gInGame)) {
                gPauseHold = true;
                std::fprintf(stderr, "[lightgun] rear right held on gun %d\n", d.slot + 1);
            }
            if (heldLeft(d, t)) tellCalibrateHold(d.slot);
            tellMenus(d);
        }
        follow(t);
    }
}

}  // namespace

// --- Public ------------------------------------------------------------------------

void start() {
    std::call_once(gStarted, [] {
        if (const char* env = std::getenv("CABINETOS_LIGHT_GUNS"); env && *env) {
            gSysInput = std::string(env) + "/class/input";
            gDevInput = std::string(env) + "/dev";
            std::fprintf(stderr, "[lightgun] looking for guns in %s\n", env);
        }
        std::thread(run).detach();
    });
}

int count() {
    if (const unsigned p = gPretend) return __builtin_popcount(p);
    return gCount;
}

unsigned plugged() {
    if (const unsigned p = gPretend) return p;
    unsigned bits = 0;
    std::lock_guard<std::mutex> lk(gLock);
    for (const Device& d : gDevices)
        if (d.slot >= 0 && d.aimFd >= 0) bits |= 1u << d.slot;
    return bits;
}

bool swap() {
    std::lock_guard<std::mutex> lk(gLock);
    bool here[kMaxGuns] = {};
    for (const Device& d : gDevices)
        if (d.slot >= 0 && d.aimFd >= 0) here[d.slot] = true;
    if (!here[0] || !here[1] || !gNumbers.seats.swap(0, 1)) return false;
    renumber();
    for (const Device& d : gDevices)
        if (d.slot == 0)
            std::fprintf(stderr, "[lightgun] gun 1 and gun 2 swapped: gun 1 is at %s\n",
                         d.port.c_str());
    return true;
}

Gun gun(int n) {
    std::lock_guard<std::mutex> lk(gLock);
    return viewOf(n, nowMs());
}

void setFollower(Follower f) { gFollower = f; }

void setInMenus(bool inMenus) {
    // Only the frame's thread changes it, here, so a look without the lock
    // tells whether it changes; the change itself is made under gLock with
    // the buttons kept from each side, so the reader never sees the new side
    // with the buttons kept as they were for the old one.
    if (gInMenus == inMenus) return;
    std::lock_guard<std::mutex> lk(gLock);
    gInMenus = inMenus;
    for (Device& d : gDevices) {
        if (d.slot < 0) continue;
        if (inMenus) d.keptFromMenus = d.held;
        else d.keptFromGame = d.held;
        tellMenus(d);
        // A hold that began in the menus or in the game is over for the
        // other: nothing it started carries across.
        d.rear.fired = true;
        d.rear.pulseUntil = 0;
    }
}

void setInGame(bool inGame) {
    if (gInGame.exchange(inGame) == inGame) return;
    gPauseHold = false;
    std::lock_guard<std::mutex> lk(gLock);
    gNumbers.setInGame(inGame, nowMs());
    renumber();
}

bool takePauseHold() { return gPauseHold.exchange(false) && !players::streaming(); }

bool takePressInGame() { return gPressInGame.exchange(false) && !players::streaming(); }

bool isGun(uint32_t padId) { return gunOf(padId) >= 0; }

int gunOf(uint32_t padId) {
    return padId >= kGunId && padId < kGunId + kMaxGuns ? static_cast<int>(padId - kGunId) : -1;
}

unsigned seated() {
    if (const unsigned p = gPretend) return p;
    std::lock_guard<std::mutex> lk(gLock);
    return seatedBits(gDevices, gNumbers, nowMs());
}

bool playable() { return !players::streaming() && seated() != 0; }

std::string seatPort(int n) {
    std::lock_guard<std::mutex> lk(gLock);
    return seatPortOf(gDevices, gNumbers, n, nowMs());
}

bool readyFor(const char* core) {
    return core && playable() && takes(core, "", true, Kind::Gun).device[0] != 0;
}

void pretendForCapture(unsigned plugged) { gPretend = plugged & ((1u << kMaxGuns) - 1); }

int64_t clockMs() { return nowMs(); }

Sight sight(int n, int64_t fromMs) {
    std::lock_guard<std::mutex> lk(gLock);
    for (const Device& d : gDevices) {
        if (d.slot != n || d.aimFd < 0) continue;
        Sight s = sightOf(d.seen, d.shots, fromMs, nowMs());
        s.present = true;
        return s;
    }
    return {};
}

bool takeCalibrateHold(int* n) {
    const int g = gCalibrateHold.exchange(-1);
    if (g < 0 || players::streaming()) return false;
    *n = g;
    return true;
}

bool calibrateHere(bool gunGame, bool screenOpen) { return gunGame || screenOpen; }

void setCalibrateHere(bool here) {
    gCalibrateHere = here;
    if (!here) gCalibrateHold = -1;
}

bool parked(int n) {
    std::lock_guard<std::mutex> lk(gLock);
    for (const Device& d : gDevices)
        if (d.slot == n && d.aimFd >= 0)
            return atMiddle(d.rawX, d.rawY, d.minX, d.maxX, d.minY, d.maxY);
    return false;
}

int64_t leftHeldMs(int n) {
    std::lock_guard<std::mutex> lk(gLock);
    for (const Device& d : gDevices)
        if (d.slot == n && d.keysFd >= 0 && d.leftSince >= 0) return nowMs() - d.leftSince;
    return 0;
}

bool parkedLately(int n, int64_t withinMs) {
    std::lock_guard<std::mutex> lk(gLock);
    for (const Device& d : gDevices)
        if (d.slot == n && d.aimFd >= 0)
            return d.atMid || (d.leftMidAt >= 0 && nowMs() - d.leftMidAt <= withinMs);
    return false;
}

Where where(int n) {
    std::lock_guard<std::mutex> lk(gLock);
    for (const Device& d : gDevices)
        if (d.slot == n && d.aimFd >= 0) return {d.usb, d.port, d.id};
    return {};
}

void setAimed(const std::string& usb, bool aimed) {
    std::lock_guard<std::mutex> lk(gLock);
    for (Device& d : gDevices) {
        if (d.usb != usb || d.aimed == aimed) continue;
        d.aimed = aimed;
        if (aimed) {
            noteSight(d, nowMs());
            continue;
        }
        // At the edge, where Sinden puts a gun whose camera sees nothing, so
        // a game is given a gun off its picture; and nothing kept from when
        // it was aimed.
        d.rawX = d.minX;
        d.rawY = d.minY;
        d.seen.clear();
        d.shots.clear();
        d.atMid = false;
        d.leftMidAt = -1;
    }
}

bool recoil() { return prefs::get("lightgun_recoil", "off") == "on"; }

// Written down first: each gun's copy that starts for it reads the file.
void setRecoil(bool on) {
    prefs::set("lightgun_recoil", on ? "on" : "off");
    gunaim::settingsChanged();
}

uint32_t padId(int n) { return kGunId + static_cast<SDL_JoystickID>(n); }

bool onPicture(float x, float y, float picX, float picY, float picW, float picH, int16_t* outX,
               int16_t* outY) {
    if (picW <= 0.0f || picH <= 0.0f) return false;
    // A hair of slack at the edges, for the float sums that put them there.
    constexpr float kSlack = 1e-5f;
    const float u = (x - picX) / picW, v = (y - picY) / picH;
    if (u < -kSlack || u > 1.0f + kSlack || v < -kSlack || v > 1.0f + kSlack) return false;
    *outX = static_cast<int16_t>(std::lround(std::clamp(u, 0.0f, 1.0f) * 65534.0f) - 32767);
    *outY = static_cast<int16_t>(std::lround(std::clamp(v, 0.0f, 1.0f) * 65534.0f) - 32767);
    return true;
}

Takes takes(const std::string& core, const std::string& platformSlug, bool startedByGun, Kind kind) {
    Takes t;
    // FinalBurn Neo offers a "Lightgun" on every player port (its
    // SetControllerInfo at our pin), and with it reads the aim as libretro's
    // screen position and fire 1, fire 2, fire 3, fire 4, Start, coin and the
    // D-pad from the light gun (retro_input.cpp, GameInpSpecialOne).
    if (core == "fbneo_libretro") t.device[0] = t.device[1] = RETRO_DEVICE_LIGHTGUN;
    // MAME 2003-Plus offers only its pads on a port, and reads each player's
    // light gun beside the pad of that player's port once its X-Y device is
    // a light gun (coreOptions): osd_xy_device_read and osd_is_joy_pressed in
    // src/mame2003/mame2003.c at our pin. So a gun's port holds the plain
    // pad, which is what a player's port is told there in every game.
    //
    // MAME 0.289 names one port, offering a pad (retro_set_inputs), and does
    // nothing when told what a port holds (retro_set_controller_port_device
    // is empty at our pin); once its light-gun mode is on (coreOptions) it
    // reads every player's gun on that player's port (process_lightgun_state
    // in src/osd/modules/input/input_retro.cpp). The pad's device all the
    // same, so its one port is told what it is told in every game, and gun
    // 2's port 2, which it does not name, is told nothing and holds gun 2
    // all the same (core_input.cpp, unnamedPort).
    if (core == "mame2003_plus" || core == "mame_libretro")
        t.device[0] = t.device[1] = RETRO_DEVICE_JOYPAD;
    // PCSX2 is no libretro core: its gun is the GunCon 2 in a USB port of the
    // PlayStation 2's (ps2.h, frontend/ps2/CabinetPS2Gun.cpp), gun 1 in port
    // 1 and gun 2 in port 2, told the same aim and buttons through
    // Core::setGun. Libretro's light gun stands for it here only as "this
    // emulator takes a gun".
    if (core == "pcsx2") t.device[0] = t.device[1] = RETRO_DEVICE_LIGHTGUN;
    // BEETLE SATURN offers the Virtua Gun, RETRO_DEVICE_SUBCLASS(LIGHTGUN, 0),
    // and the Stunner, its American name, on both ports, and makes the same
    // gun of either (input.c at our pin, ed549bda: input_device_types,
    // retro_set_controller_port_device). It reads the aim, the trigger, Start,
    // off the screen, and RELOAD as a shot off the screen, which the console
    // never sends; nothing else of a gun. Which games: the home list
    // (lightgun_games.h).
    if (core == "beetle_saturn")
        t.device[0] = t.device[1] = RETRO_DEVICE_SUBCLASS(RETRO_DEVICE_LIGHTGUN, 0);
    // FLYCAST offers its "Light Gun", libretro's own, on all four ports, for
    // the Dreamcast and for Naomi and Atomiswave alike (shell/libretro/
    // libretro.cpp at our pin, a172e000: ports_default,
    // retro_set_controller_port_device). With it a Dreamcast game gets the
    // Sega gun, the trigger as A, the second button as B, Start and the D-pad;
    // an arcade board gets the gun's aim and trigger, its buttons, Start, coin
    // and the D-pad, and a shot off the screen. The four Atomiswave games
    // whose guns sit on the board's third and fourth buses (Extreme Hunting 1
    // and 2, Ranger Mission, Sports Shooting USA, core/hw/maple/maple_cfg.cpp)
    // read the aim and trigger of the same player's port, so they take the
    // gun by the same rule. Which Dreamcast games: the home list.
    if (core == "flycast") t.device[0] = t.device[1] = RETRO_DEVICE_LIGHTGUN;
    // OPERA offers the "3DO Lightgun", libretro's own, on all eight ports
    // (libretro.c at our pin, a501a278: retro_environment_set_controller_info),
    // and reads its aim, its trigger, Select as its Option button, and a shot
    // off the screen as its reload; nothing else of a gun (lr_input.c,
    // lr_input_poll_lightgun). Its "Arcade Lightgun" is for the arcade boards
    // built on the 3DO, which this console does not play. Opera lays the
    // ports on the 3DO's chain of controllers in port order, passing over an
    // empty one (lr_input_update), and a game reads the chain from its start:
    // Demolition Man takes a pad only first on it, and its title ignores a
    // pad behind a gun, while the American Laser Games titles find their gun
    // anywhere on it (Crime Patrol aimed the same from port 2; measured on
    // the A9, 2026-11-29), but each takes player 1 from the first device on
    // the chain, and two players only from the first two (Crime Patrol's
    // manual; its "1 PLAYER" never became "2 PLAYER" for guns behind a
    // pad). So whoever starts the game decides (orderByStarter): a gun's
    // press on Play puts the guns first, a controller's the controllers
    // first, and a controller never moves for a gun nobody started with.
    // Gun 1's Start, D-pad, pump and front right press player 1's
    // controller, which a game that also wants a pad (Demolition Man's
    // fights) reads. Which games: the home list.
    if (core == "opera") {
        t.device[0] = t.device[1] = RETRO_DEVICE_LIGHTGUN;
        t.orderByStarter = true;
        t.padPort = 0;
        t.triggerOnly = true;
    }
    // PCSX ReARMed offers the GunCon and the Konami gun on every port
    // (frontend/libretro.c at our pin, `pads[]`), and plugs a pad unless told
    // otherwise: which one a game takes is its list's. The GunCon is a
    // trigger, A and B, read from the trigger, AUX_A and AUX_B, the
    // PlayStation reading A as Start and B as Cross; the Konami gun a
    // trigger, a side button and Start, from the trigger, AUX_A and Start
    // (update_input_guncon, update_input_justifier). The pump is the second
    // button, A or the side button: Time Crisis's cover, Crypt Killer's bomb.
    // The GunCon has no Start; its games start and pause with B, so the rear
    // left button is B too. Gun 1 in port 1 and gun 2 in port 2, as
    // two-player games take them (Point Blank's and Ghoul Panic's manuals: a
    // gun in each port).
    if (core == "pcsx_rearmed" && kind != Kind::None) {
        constexpr unsigned kGunCon = (1u << 8) | RETRO_DEVICE_LIGHTGUN;      // 260
        constexpr unsigned kKonamiGun = (2u << 8) | RETRO_DEVICE_LIGHTGUN;   // 516
        t.device[0] = t.device[1] = kind == Kind::Justifier ? kKonamiGun : kGunCon;
        t.startIsB = kind != Kind::Justifier;
    }
    // Snes9x offers the Super Scope, the Justifier and the M.A.C.S. rifle on
    // port 2 alone, and the Justifier (2P), the second gun plugged into the
    // first, on port 3 alone (its retro_set_controller_info at our pin), and
    // reads the second Justifier only while port 2 holds the first: told the
    // 2P one, it makes port 2's Justifier two, and told port 2's again after
    // that, one (retro_set_controller_port_device, report_buttons). Every
    // game's manual puts its pad in port 1 (Yoshi's Safari and Metal Combat
    // for their second player, Lethal Enforcers for its menus), which gun 1
    // presses. The Super Scope is fire, cursor, turbo and pause, from the
    // trigger, AUX_A, AUX_B and Start; the Justifier a trigger and Start; the
    // rifle a trigger, its pump and front right the pad's A and B.
    if (core == "snes9x" && kind != Kind::None) {
        constexpr unsigned kSuperScope = (1u << 8) | RETRO_DEVICE_LIGHTGUN;   // 260
        constexpr unsigned kJustifier = (2u << 8) | RETRO_DEVICE_LIGHTGUN;    // 516
        constexpr unsigned kJustifier2 = (3u << 8) | RETRO_DEVICE_LIGHTGUN;   // 772
        constexpr unsigned kMacsRifle = (4u << 8) | RETRO_DEVICE_LIGHTGUN;    // 1028
        t.port[0] = 1;
        t.port[1] = 2;
        t.padPort = 0;
        if (kind == Kind::Justifier) {
            t.device[0] = kJustifier;
            t.device[1] = kJustifier2;
            t.secondAfterFirst = true;
        } else {
            t.device[0] = kind == Kind::MacsRifle ? kMacsRifle : kSuperScope;
            t.triggerOnly = t.secondIsA = kind == Kind::MacsRifle;
        }
    }
    // FCEUmm puts the Zapper in itself, from its own list of games by CRC
    // (src/ines.c; Duck Hunt's in port 2), but only on a port it is told is
    // RETRO_DEVICE_JOYPAD, its "Auto", after the game loads: it loads every
    // game with two pads, and a port told nothing has no Zapper
    // (retro_set_controller_port_device in src/drivers/libretro/libretro.c
    // at our pin). Ports 1 and 2 are the two with a Zapper. The Zapper is a
    // trigger and an aim, read as the light gun's trigger, its aim and its
    // being off the picture; the game's own pad, in port 1, has its Start,
    // Select and buttons (each game's manual: Duck Hunt's Start and Select,
    // Operation Wolf's grenade on B, Mechanized Attack's on A).
    if (core == "fceumm") {
        t.corePorts = 0b11u;
        t.autoDevice = RETRO_DEVICE_JOYPAD;
        t.padPort = 0;
        t.triggerOnly = true;
    }
    // Genesis Plus GX (libretro/libretro.c and core/loadrom.c at our pin).
    // On a GENESIS OR SEGA CD it puts the Menacer, or two Justifiers, in port
    // 2 itself, by the game's header (Menacer 6-Game, Body Count, T2, the Mad
    // Dog games, Crime Patrol, Who Shot Johnny Rock?, Corpse Killer; Lethal
    // Enforcers and Snatcher take the Justifiers), with its own aim offsets
    // for each, as the game loads; any later word on port 2 replaces it with
    // what it says, and nothing can bring it back. So port 2 is told nothing,
    // but only in a game a gun's press on Play started (gunsWaitForTrigger):
    // Body Count and Lethal Enforcers also play with two pads, and a game
    // started any other way keeps player 2's pad, guns plugged in or not. The
    // pad stays in port 1, which those games read for Start and their menus.
    // The gun's own buttons are the Menacer's and Justifier's: the trigger, B,
    // C and Start.
    // On a MASTER SYSTEM the core puts the Light Phaser in port 1 itself as a
    // game on its own list loads (sms_cart_init in core/cart_hw/sms_cart.c),
    // and the word the console then gives every port (Core::loadGame)
    // replaces that: the console's home list decides (lightgun_games.h), and
    // the Phaser goes in the gun's player's port, port 1 for gun 1, where
    // every Phaser game reads it. A Phaser is a trigger only; Operation
    // Wolf's grenades and Laser Ghost's special weapon are a pad's buttons,
    // the pad in port 2 (reviews of both games; no manual of either was
    // found), which is gun 2's port: so gun 2 waits for its own trigger
    // (gunsWaitForTrigger), and until then port 2 holds that pad.
    // OPENCDI (#821) reads one port, port 1, as a pad, a mouse or libretro's
    // pointer (crates/opencdi-libretro/src/input.rs at our pin: Input::apply,
    // CONTROLLER_INFO), and with the pointer the pad of the same port too. So
    // gun 1 goes into player 1's own port as the pointer: its aim on the
    // picture and its trigger as the pointer pressed, the CD-i's button 1;
    // its pump or front left the pad's Y there, button 2 (secondOnPad).
    // Player 1's pad keeps working beside it. One gun: the CD-i's Peacekeeper
    // was for one player, and OpenCDi has no second port. Which games: the
    // home list.
    if (core == "opencdi") {
        t.device[0] = RETRO_DEVICE_POINTER;
        t.secondOnPad = RETRO_DEVICE_ID_JOYPAD_Y;
    }
    if (core == "genesis_plus_gx") {
        if (platformSlug == "sms") {
            t.device[0] = t.device[1] = RETRO_DEVICE_SUBCLASS(RETRO_DEVICE_LIGHTGUN, 0);
            t.padPort = 1;
            t.triggerOnly = true;
        } else if ((platformSlug == "genesis" || platformSlug == "segacd") && startedByGun) {
            t.corePorts = 0b10u;
            t.padPort = 0;
        }
    }
    return t;
}

Ports portsFor(bool orderByStarter, bool startedByGun, int pads, unsigned gunsPlugged) {
    Ports at;
    if (!orderByStarter) return at;
    int guns = 0;
    for (int n = 0; n < kMaxGuns; ++n)
        if ((gunsPlugged >> n) & 1u) guns = n + 1;
    if (startedByGun && guns) at.firstPad = guns;
    else at.firstGun = pads;
    return at;
}

unsigned gunsWaitForTrigger(const Takes& t, bool homeGame, bool startedByGun) {
    const bool takesGun = t.device[0] || t.device[1] || t.corePorts;
    if (!takesGun || t.orderByStarter) return 0;
    if (homeGame && !startedByGun) return (1u << kMaxGuns) - 1;
    unsigned besidePad = 0;
    for (int n = 0; n < kMaxGuns; ++n)
        if (t.device[n] && static_cast<int>(t.port[n]) == t.padPort) besidePad |= 1u << n;
    return besidePad;
}

uint32_t padPresses(uint16_t buttons, bool triggerOnly, bool secondIsA) {
    uint32_t pad = 0;
    auto press = [&](uint16_t b, unsigned id) {
        if (buttons & b) pad |= 1u << id;
    };
    press(kStart, RETRO_DEVICE_ID_JOYPAD_START);
    press(kCoin, RETRO_DEVICE_ID_JOYPAD_SELECT);
    press(kUp, RETRO_DEVICE_ID_JOYPAD_UP);
    press(kDown, RETRO_DEVICE_ID_JOYPAD_DOWN);
    press(kLeft, RETRO_DEVICE_ID_JOYPAD_LEFT);
    press(kRight, RETRO_DEVICE_ID_JOYPAD_RIGHT);
    if (triggerOnly) {
        press(kSecond, secondIsA ? RETRO_DEVICE_ID_JOYPAD_A : RETRO_DEVICE_ID_JOYPAD_B);
        press(kThird, secondIsA ? RETRO_DEVICE_ID_JOYPAD_B : RETRO_DEVICE_ID_JOYPAD_A);
    }
    return pad;
}

// MAME 0.289 gives a gun's Start and Select to MAME's per-player Start and
// Select (input_retro.cpp, configure), which home systems read and arcade
// games do not: their 1 Player Start and Coin 1 are the keyboard's or the
// pad's of that player (JOYCODE_START_INDEXED, JOYCODE_SELECT_INDEXED in
// src/emu/inpttype.ipp at our pin).
bool startAndCoinOnPad(const std::string& core) { return core == "mame_libretro"; }

// MAME 2003-PLUS: its X-Y device a light gun, not the mouse it reads by
// default, so the gun aims, shoots and has Start and coin (JOYCODE_GUN_n_*,
// the gun's own buttons in src/inptport.c's defaults at our pin); and no
// crosshair, which it draws for every player of a gun game unless told not
// to. It declares that option only with a gun game loaded (set_variables in
// src/mame2003/core_options.c), so cores/check-options.sh lists its options
// with one loaded too.
//
// MAME 0.289: its light-gun mode, which it reads as the game loads and which
// starts MAME with its light guns on (`-lightgun`, Set_Default_Option in
// retro_init.cpp at our pin). Off the picture its default, `free`, puts the
// aim in the bottom right corner, where a reload is shot. It has no option
// for MAME's own crosshair: the game's settings file turns that off
// (mamehome::crosshairsOff).
//
// SNES9X: snes9x_superscope_reverse_buttons, as Batocera sets it for the
// games its list marks (batocera_launch_libretro's snes9x.py), read as the
// game loads.
//
// BEETLE SATURN LAYS THE AIM RIGHT ONLY ON A WHOLE PICTURE: it moves the aim
// down by the picture's height less 240 lines (input.c at our pin, offset_y,
// "empirical-guesswork"), where the picture begins at the first line it
// shows. Right for a PAL picture from line 16, its default, and for an NTSC
// one of all 240 lines; its own NTSC default shows lines 8 to 231, and put
// every shot 24 lines high, a tenth of the picture, in Virtua Cop 2 and The
// House of the Dead (measured on the A9 with the core's crosshair,
// 2026-11-28). Shown whole, the aim landed within 0.2% of the screen at four
// points. The cost is the eight lines above and below a 224-line game, black
// on the Saturn, in its gun games only.
std::map<std::string, std::string> coreOptions(const std::string& core, const GunGame& game) {
    if (core == "mame2003_plus")
        return {
            {"mame2003-plus_xy_device", "lightgun"},
            {"mame2003-plus_crosshair_enabled", "disabled"},
        };
    if (core == "mame_libretro") return {{"mame_lightgun_mode", "lightgun"}};
    if (core == "snes9x" && game.kind == Kind::Gun && game.reversed)
        return {{"snes9x_superscope_reverse_buttons", "enabled"}};
    if (core == "beetle_saturn")
        return {{"beetle_saturn_initial_scanline", "0"}, {"beetle_saturn_last_scanline", "239"}};
    return {};
}

int test() {
    int failures = 0;
    auto check = [&](bool ok, const char* what) {
        std::printf("  %s  %s\n", ok ? "ok  " : "FAIL", what);
        if (!ok) ++failures;
    };

    // ---- The rear right button
    {
        RearRight r;
        rearRightPress(r, true, 1000, true);
        const bool earlyHold = rearRightHeld(r, 1500, true);
        const bool whileHeld = coinOn(r, 1500);
        rearRightPress(r, false, 1600, true);
        check(!earlyHold && !whileHeld && coinOn(r, 1600) && coinOn(r, 1699) && !coinOn(r, 1700),
              "a tap of the rear right button gives the game a coin as it is let go, for 100 ms, "
              "and nothing while it is held");
        RearRight h;
        rearRightPress(h, true, 1000, true);
        const bool at999 = rearRightHeld(h, 1999, true);
        const bool at1000 = rearRightHeld(h, 2000, true);
        const bool again = rearRightHeld(h, 2500, true);
        rearRightPress(h, false, 2600, true);
        check(!at999 && at1000 && !again && !coinOn(h, 2600),
              "held a second it opens the pause menu once, and spends no coin");
        RearRight m;
        rearRightPress(m, true, 1000, false);
        const bool menuHold = rearRightHeld(m, 3000, false);
        rearRightPress(m, false, 3100, false);
        check(!menuHold && !coinOn(m, 3100), "out of a game it does nothing, held or tapped");
    }

    // ---- Which gun is which
    {
        check(portKey("/sys/devices/pci0000:00/0000:00:08.3/0000:c8:00.0/usb3/3-1/3-1.2/3-1.2.2") ==
                  "0000:c8:00.0-1.2.2",
              "a gun's port is its controller's PCI address and its hub ports, not the bus number");
        check(portKey("/sys/devices/pci0000:00/0000:00:14.0/usb1/1-4") == "0000:00:14.0-4",
              "and a gun in a port of the PC itself is that port");
    }

    // ---- Gun 1 and gun 2: the controllers' rule (players.h), --players-test's
    // cases with guns, each known by its port ("A", "B", "C"). A gun is
    // unplugged at t0 and has gone once a drop's kDropMs have passed.
    {
        const int64_t t0 = 1000000, later = t0 + kDropMs;
        auto in = [](Numbering& g, const std::string& port) {
            const uint32_t id = g.found(port);
            g.seats.add(id, port);
            return id;
        };
        auto out = [](Numbering& g, uint32_t id, const std::string& port, int64_t t) {
            g.gone(id, port, t);
            g.settle(t + kDropMs, false);
        };
        auto gunOf = [](const Numbering& g, uint32_t id) { return g.seats.playerOf(id); };
        {
            // THERE TO PLAY WITH through a drop, and gone after it.
            struct Plugged {
                int slot, aimFd;
                std::string port;
            };
            Numbering g;
            const uint32_t a = in(g, "A");
            in(g, "B");
            const std::vector<Plugged> both = {{0, 7, "A"}, {1, 9, "B"}}, two = {{1, 9, "B"}}, none;
            const bool plugged = seatedBits(both, g, t0) == 3u;
            g.gone(a, "A", t0);
            const bool dropping = seatedBits(two, g, t0 + kDropMs - 1) == 3u;
            const bool ports = seatPortOf(both, g, 0, t0) == "A" &&
                               seatPortOf(two, g, 0, t0 + kDropMs - 1) == "A" &&
                               seatPortOf(two, g, 1, t0 + kDropMs - 1) == "B" &&
                               seatPortOf(two, g, 0, t0 + kDropMs).empty();
            const bool after = seatedBits(two, g, t0 + kDropMs) == 2u;
            const bool alone = seatedBits(none, g, t0 + kDropMs - 1) == 1u;
            g.settle(t0 + kDropMs, false);
            const bool settled = seatedBits(none, g, t0 + kDropMs) == 0u;
            const bool aimless = seatedBits(std::vector<Plugged>{{0, -1, "A"}}, Numbering{}, t0) == 0u;
            check(plugged && dropping && after && alone && settled && aimless,
                  "a gun is in its seat, and there to play with, while plugged in and for a "
                  "drop's three seconds after it goes, so a drop never takes a gun game off a "
                  "list nor a gun off Settings; not after, nor with no aim");
            check(ports, "and its port with it, so the top bar keeps its mark through a drop");
        }
        {
            Numbering g;
            const uint32_t a = in(g, "A"), b = in(g, "B");
            check(gunOf(g, a) == 0 && gunOf(g, b) == 1,
                  "the first gun plugged in is gun 1 and the next gun 2");
            out(g, a, "A", t0);
            check(gunOf(g, b) == 0, "outside a game, gun 1 unplugged makes gun 2 gun 1");
            out(g, b, "B", t0);
            check(gunOf(g, in(g, "B")) == 0,
                  "both unplugged, and the gun that was gun 2 plugged in again is gun 1");
        }
        {
            Numbering g;
            const uint32_t a = in(g, "A"), b = in(g, "B");
            const bool swapped = g.seats.swap(0, 1);
            check(swapped && gunOf(g, b) == 0 && gunOf(g, a) == 1,
                  "giving gun 2 the number 1 swaps the two");
            out(g, b, "B", t0);
            check(gunOf(g, a) == 0,
                  "and after a swap, with the other gun unplugged, the gun left alone outside a "
                  "game is gun 1, never gun 2");
        }
        {
            Numbering g;
            const uint32_t a = in(g, "A"), b = in(g, "B");
            g.setInGame(true, t0);
            out(g, a, "A", t0);
            check(gunOf(g, b) == 1 && g.seats.idOf(0) == 0,
                  "in a game, gun 1 unplugged leaves gun 2 as gun 2, and gun 1's number is held");
            const uint32_t back = in(g, "A");
            check(back != a && gunOf(g, back) == 0,
                  "gun 1 plugged in again at its port, under a new id, is gun 1");
            out(g, b, "B", t0);
            const uint32_t c = in(g, "C");
            check(gunOf(g, c) == 1,
                  "a gun at another port takes the number held, two being all there are");
            out(g, c, "C", t0);
            g.setInGame(false, later);
            check(g.seats.seats().size() == 1 && gunOf(g, back) == 0,
                  "leaving the game closes up the number held");
        }
        {
            Numbering g;
            const uint32_t a = in(g, "A"), b = in(g, "B");
            g.setInGame(true, t0);
            out(g, a, "A", t0);
            out(g, b, "B", t0);
            check(g.seats.seats().empty(), "in a game, both guns unplugged frees both numbers");
            const uint32_t first = in(g, "B"), second = in(g, "A");
            check(gunOf(g, first) == 0 && gunOf(g, second) == 1,
                  "and the first gun back is gun 1, whichever it was, and the other gun 2");
        }
        {
            Numbering g;
            in(g, "A");
            in(g, "B");
            const uint32_t c = in(g, "C");
            check(gunOf(g, c) == -1, "a third gun has no number");
            g.setInGame(true, t0);
            const uint32_t b = g.seats.idOf(1);
            out(g, b, "B", t0);
            check(g.seats.add(c, "C") == 1, "but takes a number held in a game, both being taken");
        }
        {
            Numbering g;
            const uint32_t a = in(g, "A"), b = in(g, "B");
            g.seats.swap(0, 1);
            const uint32_t c = in(g, "C");
            out(g, c, "C", t0);
            check(gunOf(g, b) == 0 && gunOf(g, a) == 1,
                  "the swap holds while both stay plugged in, a third gun coming and going");
            g.setInGame(true, t0);
            check(!g.seats.swap(0, 1), "a swap during a game is refused");
        }
        {
            // A DROP: gone and back within kDropMs, as a gun's hub leaving
            // the bus for 0.35 s.
            Numbering g;
            const uint32_t a = in(g, "A"), b = in(g, "B");
            g.gone(a, "A", t0);
            g.settle(later - 1, false);
            check(gunOf(g, b) == 1, "for a drop's three seconds, out of a game, gun 2 stays gun 2");
            const uint32_t back = in(g, "A");
            check(back == a && gunOf(g, back) == 0 && gunOf(g, b) == 1,
                  "and gun 1 back from a drop is the same gun, gun 1: a drop never swaps two "
                  "players");
            g.gone(a, "A", t0);
            g.gone(b, "B", t0);
            const uint32_t two = in(g, "B");
            check(two == b && gunOf(g, two) == 1 && g.seats.idOf(0) == a,
                  "both dropped at once and gun 2 back first: still gun 2, gun 1's number kept "
                  "for it");
        }
        {
            Numbering g;
            const uint32_t a = in(g, "A"), b = in(g, "B");
            g.gone(a, "A", t0);
            g.setInGame(true, t0 + 100);
            check(gunOf(g, b) == 0,
                  "a game starting a moment after gun 1 is unplugged starts with the gun left as "
                  "gun 1");
        }
    }

    // ---- The aim on the picture
    {
        // A 4:3 picture inside the border on a 16:9 screen: 1382.4 by 1036.8
        // canvas points of 1920x1080, in the middle.
        const float h = 1.0f - 2.0f * kBorderShare;
        const float w = h * (4.0f / 3.0f) * (1080.0f / 1920.0f);
        const float px = (1.0f - w) / 2.0f, py = kBorderShare;
        int16_t x = 0, y = 0;
        const bool mid = onPicture(0.5f, 0.5f, px, py, w, h, &x, &y);
        check(mid && x == 0 && y == 0, "the middle of the screen is the middle of the picture");
        const bool tl = onPicture(px, py, px, py, w, h, &x, &y);
        const bool tlOk = tl && x == -32767 && y == -32767;
        const bool br = onPicture(px + w, py + h, px, py, w, h, &x, &y);
        check(tlOk && br && x == 32767 && y == 32767,
              "the picture's corners are -32767 and 32767, whatever its shape and place");
        check(!onPicture(0.1f, 0.5f, px, py, w, h, &x, &y),
              "aiming at the bar beside a 4:3 picture is off the picture: a reload where a game "
              "takes one");
        check(!onPicture(0.5f, 0.005f, px, py, w, h, &x, &y),
              "and so is aiming at the border");
        check(!onPicture(0.5f, 0.5f, 0, 0, 0, 0, &x, &y), "no picture drawn is off the picture");
    }

    // ---- The sight: a reading on the screen or at its edge (#575 rule 12)
    {
        check(onScreen(1, 1, 0, 32767, 0, 32767) && onScreen(32766, 16000, 0, 32767, 0, 32767) &&
                  !onScreen(0, 16000, 0, 32767, 0, 32767) &&
                  !onScreen(16000, 32767, 0, 32767, 0, 32767) &&
                  !onScreen(32767, 0, 0, 32767, 0, 32767),
              "a reading at either end of an axis is at the screen's edge, one in between on it");
        check(atMiddle(16383, 16384, 0, 32767, 0, 32767) &&
                  atMiddle(16384, 16383, 0, 32767, 0, 32767) &&
                  !atMiddle(16385, 16384, 0, 32767, 0, 32767) &&
                  !atMiddle(16383, 16381, 0, 32767, 0, 32767),
              "the middle Sinden holds the aim at while it calibrates is 16383 or 16384 on both "
              "axes, and nothing further");
        using Line = std::deque<std::pair<int64_t, bool>>;
        // On from 1000, lost at 1500, back at 1600, lost at 1700, back at 1900;
        // shots at 1550 (lost), 1650 and 2100.
        const Line seen = {{1000, true}, {1500, false}, {1600, true}, {1700, false}, {1900, true}};
        const Line shots = {{1550, false}, {1650, true}, {2100, true}};
        const Sight s = sightOf(seen, shots, 1200, 2200);
        check(s.onMs == 700 && s.offMs == 300 && s.flips == 2 && s.shots == 3 && s.shotsOff == 1,
              "a window's time on the screen and at its edge, its flips from one to the other and "
              "its shots, from the changes the gun reported");
        const Sight early = sightOf(seen, shots, 0, 900);
        check(early.onMs == 0 && early.offMs == 0 && early.flips == 0 && early.shots == 0,
              "before the gun's first reading nothing is counted either way");
        const Sight still = sightOf(Line{{1000, true}}, Line{}, 2000, 9000);
        check(still.onMs == 7000 && still.offMs == 0 && still.flips == 0,
              "a gun held still on the screen reports nothing and is on it all the while");
        Device d;
        d.rawX = 16000;
        d.rawY = 9000;
        noteSight(d, 0);
        d.rawX = 0;
        noteSight(d, 4000);
        noteSight(d, 4100);   // the same class: no new change
        d.rawX = 20000;
        noteSight(d, 12000);
        const size_t at12 = d.seen.size();   // the window from 2000 starts in the first
        noteSight(d, 15000);                 // from 5000: in the second
        Device m;
        m.rawX = 16384;
        m.rawY = 16383;
        noteSight(m, 100);
        const bool heldThere = m.atMid && m.leftMidAt == -1;
        m.rawX = 16500;
        noteSight(m, 900);
        check(heldThere && !m.atMid && m.leftMidAt == 900,
              "the aim held at the middle, and when it leaves it, kept for the shot that let it "
              "go");
        check(at12 == 3 && d.seen.size() == 2 && d.seen[0].first == 4000 && !d.seen[0].second &&
                  d.seen[1].first == 12000 && d.seen[1].second,
              "only changes are kept, and what is older than ten seconds goes but for the change "
              "the window starts in");
    }

    // ---- The D-pad held left: Sinden's calibration (#575 rule 13)
    {
        Device d;
        d.slot = 0;
        input_event left{};
        left.type = EV_KEY;
        left.code = KEY_LEFT;
        left.value = 1;
        handle(d, left, 1000);
        const bool early = heldLeft(d, 3999);
        const bool on = heldLeft(d, 4000);
        const bool again = heldLeft(d, 6000);
        left.value = 0;
        handle(d, left, 6100);
        left.value = 1;
        handle(d, left, 7000);
        const bool tap = heldLeft(d, 7500);
        left.value = 0;
        handle(d, left, 7600);
        const bool after = heldLeft(d, 11000);
        check(!early && on && !again && !tap && !after,
              "the D-pad held left three seconds is told once per hold, and a shorter press "
              "never");
        check(!calibrateHere(false, false) && calibrateHere(true, false) &&
                  calibrateHere(false, true),
              "the hold opens calibration only in a light-gun game, never in the menus nor in "
              "any other game, and counts on the calibration screen opened from Settings, "
              "whose step 2 asks for it");
        int n = -1;
        takeCalibrateHold(&n);
        tellCalibrateHold(0);
        const bool beforeTold = takeCalibrateHold(&n);
        setCalibrateHere(true);
        tellCalibrateHold(1);
        const bool taken = takeCalibrateHold(&n) && n == 1;
        const bool once = !takeCalibrateHold(&n);
        tellCalibrateHold(0);
        setCalibrateHere(false);
        const bool kept = takeCalibrateHold(&n);
        setCalibrateHere(true);
        const bool stillGone = !takeCalibrateHold(&n);
        setCalibrateHere(false);
        check(!beforeTold && taken && once && !kept && stillGone,
              "a hold made before the frame loop says where it opens (first run, the server "
              "wait) or where it does not is dropped, never kept for later; one made where it "
              "opens is taken once, and goes if not taken before it stops opening there");
        input_event pull{};
        pull.type = EV_KEY;
        pull.code = BTN_LEFT;
        pull.value = 1;
        d.rawX = 0;
        handle(d, pull, 8000);
        check(d.shots.size() == 1 && d.shots[0].first == 8000 && !d.shots[0].second,
              "a trigger pull is kept with where the aim was: at the edge here");
    }

    // ---- The keys Sinden gives each of its two guns
    check(buttonOf(KEY_1) == kStart && buttonOf(KEY_2) == kStart && buttonOf(KEY_5) == kCoin &&
              buttonOf(KEY_6) == kCoin,
          "the rear buttons are read in Sinden's player 1 and player 2 keys alike, so a gun "
          "Sinden numbered 2 still has its Start and coin");
    check(buttonOf(BTN_LEFT) == kTrigger && buttonOf(BTN_RIGHT) == kSecond &&
              buttonOf(BTN_MIDDLE) == kThird && buttonOf(KEY_UP) == kUp &&
              buttonOf(KEY_LEFT) == kLeft && buttonOf(KEY_3) == 0,
          "the trigger, the pump, the front right button and the D-pad as Sinden sets them, and "
          "no other key");

    // ---- A node that cannot be opened yet (2026-11-28), on a gun laid out
    // in a scratch folder as sysfs has one: its USB device, its keyboard's
    // and its mouse's input devices, and a stand-in node for each, a pipe the
    // test writes events into (a pipe cannot be grabbed: the console says so
    // and reads it all the same). The mouse's node is missing at first, which
    // refuses it for root too, as udev's grant not yet given refuses the
    // console.
    {
        char tmpl[] = "/tmp/cabinetos-gun-XXXXXX";
        const char* made = ::mkdtemp(tmpl);
        check(made != nullptr, "a scratch folder");
        if (made) {
            const std::string root = made;
            storage::setRoot(root);   // where the gun's order is written
            const std::string usb =
                root + "/devices/pci0000:00/0000:c8:00.0/usb3/3-1/3-1.2/3-1.2.2";
            const std::string input = usb + "/3-1.2.2:1.2/0003:16C0:0F01.0012/input";
            cab::writeBytes(usb + "/idVendor", std::string("16c0\n"));
            cab::writeBytes(usb + "/product", std::string(kProduct) + "\n");
            cab::writeBytes(input + "/input47/name",
                            std::string("Unknown SindenLightgun Keyboard\n"));
            cab::writeBytes(input + "/input48/name",
                            std::string("Unknown SindenLightgun Mouse\n"));
            std::error_code ec;
            std::filesystem::create_directories(root + "/class/input", ec);
            std::filesystem::create_directories(root + "/dev", ec);
            auto sysNode = [&](const std::string& node, const std::string& dev) {
                const std::string at = input + "/" + dev + "/" + node;
                std::filesystem::create_directories(at, ec);
                std::filesystem::create_directory_symlink("..", at + "/device", ec);
                std::filesystem::create_directory_symlink(at, root + "/class/input/" + node, ec);
            };
            // The write end, held so that the console's read finds nothing
            // waiting rather than the end.
            auto devNode = [&](const std::string& node) {
                const std::string p = root + "/dev/" + node;
                if (::mkfifo(p.c_str(), 0600) != 0) return -1;
                return ::open(p.c_str(), O_RDWR | O_NONBLOCK | O_CLOEXEC);
            };
            // A look for guns now, or `ms` from now.
            auto look = [](int64_t ms = 0) {
                std::lock_guard<std::mutex> lk(gLock);
                rescan(nowMs() + ms);
            };
            gSysInput = root + "/class/input";
            gDevInput = root + "/dev";
            sysNode("event13", "input47");
            sysNode("event14", "input48");
            const int keys = devNode("event13");

            look();
            const auto first = gRefused.find("event14");
            const int64_t since = first == gRefused.end() ? -1 : first->second;
            check(keys >= 0 && first != gRefused.end() && count() == 0 && plugged() == 0 &&
                      gDevices.size() == 1 && gDevices[0].slot == 0 && gDevices[0].keysFd >= 0,
                  "a gun whose mouse cannot be opened yet is gun 1 with its keys, and not yet "
                  "a gun a game is given");
            check(scanEvery(gRefused, since) == kRetryMs &&
                      scanEvery(gRefused, since + kRetryForMs - 1) == kRetryMs,
                  "and the guns are looked for every 50 ms for three seconds after");
            look();
            check(gRefused.size() == 1 && gRefused.begin()->second == since && count() == 0,
                  "still refused at the next look: tried again, and said only the first time");
            check(scanEvery(gRefused, since + kRetryForMs) == kScanMs &&
                      scanEvery({}, since) == kScanMs,
                  "after three seconds, or with nothing refused, every half second, the "
                  "refused node still tried at each look");

            const int aim = devNode("event14");
            look();
            input_event press[2] = {};
            press[0].type = EV_KEY;
            press[0].code = BTN_LEFT;
            press[0].value = 1;
            press[1].type = EV_SYN;
            press[1].code = SYN_REPORT;
            auto send = [&](int value) {
                press[0].value = value;
                const bool sent = aim >= 0 && ::write(aim, press, sizeof press) == sizeof press;
                std::lock_guard<std::mutex> lk(gLock);
                for (Device& d : gDevices)
                    if (d.aimFd >= 0) drain(d, d.aimFd, nowMs());
                return sent;
            };
            setInMenus(false);   // in a game
            const bool pressed = send(1);
            const Gun g = gun(0);
            check(pressed && count() == 1 && plugged() == 1u && g.present &&
                      (g.buttons & kTrigger) && gRefused.empty() &&
                      scanEvery(gRefused, nowMs()) == kScanMs,
                  "once it opens, gun 1 has its aim and its trigger, as if it had opened at once");
            setInMenus(true);   // the pause menu, the trigger still held
            const Gun inMenu = gun(0);
            setInMenus(false);  // and closed with it
            const Gun closed = gun(0);
            const bool letGo = send(0);
            const bool again = send(1);
            const Gun shot = gun(0);
            const bool done = send(0);
            setInMenus(true);
            check(inMenu.present && inMenu.buttons == 0 && closed.present &&
                      !(closed.buttons & kTrigger) && letGo && again && done &&
                      (shot.buttons & kTrigger),
                  "while a menu is up the game hears none of its buttons, the trigger held as the "
                  "menu closes not until it is let go, and the next pull again");

            // NOT AIMED (setAimed): what it last reported is old. It reads at
            // the edge and its sight counts nothing, a shot included; what it
            // reports meanwhile is taken as its aim, and once it is aimed
            // again its sight counts from then.
            auto aimAt = [&](int x, int y) {
                input_event ev[3] = {};
                ev[0].type = ev[1].type = EV_ABS;
                ev[0].code = ABS_X;
                ev[0].value = x;
                ev[1].code = ABS_Y;
                ev[1].value = y;
                ev[2].type = EV_SYN;
                ev[2].code = SYN_REPORT;
                const bool sent = aim >= 0 && ::write(aim, ev, sizeof ev) == sizeof ev;
                std::lock_guard<std::mutex> lk(gLock);
                for (Device& d : gDevices)
                    if (d.aimFd >= 0) drain(d, d.aimFd, nowMs());
                return sent;
            };
            setInMenus(false);
            const std::string gunUsb = where(0).usb;
            const bool aimedSent = aimAt(16000, 12000);
            const Gun aimedGun = gun(0);
            setAimed(gunUsb, false);
            const Gun old = gun(0);
            const int64_t from = nowMs() - kSightKeepMs;
            const Sight none = sight(0, from);
            const bool pulled = send(1) && send(0);
            const Sight noShot = sight(0, from);
            const bool startingSent = aimAt(8000, 9000);
            const Gun starting = gun(0);
            const Sight stillNone = sight(0, from);
            setAimed(gunUsb, true);
            const Gun aimedAgain = gun(0);
            const bool shotSent = send(1) && send(0);
            const Sight counted = sight(0, from);
            setInMenus(true);
            check(aimedSent && aimedGun.seen && !gunUsb.empty() && old.present && !old.seen &&
                      old.x == 0.0f && old.y == 0.0f && none.onMs == 0 && none.offMs == 0 &&
                      pulled && noShot.shots == 0 && startingSent && !starting.seen &&
                      starting.x > 0.2f && stillNone.onMs == 0 && stillNone.offMs == 0 &&
                      aimedAgain.seen && shotSent && counted.shots == 1 && counted.shotsOff == 0,
                  "a gun Sinden's software does not aim reads at the edge and counts nothing, "
                  "its shots included, and counts again once it is aimed");

            // THE FOLLOWER, an emulator of its own's virtual guns (vgun.h),
            // told the gun as the game hears it, and while a menu has the
            // guns (the pause menu, the calibration screen over the game) no
            // gun at all: the program keeps the aim it had, nothing pressed.
            {
                static Gun told[kMaxGuns];
                setFollower([](int n, const Gun& f) {
                    if (n >= 0 && n < kMaxGuns) told[n] = f;
                });
                auto tell = [] {
                    std::lock_guard<std::mutex> lk(gLock);
                    follow(nowMs());
                };
                setInMenus(false);
                const bool pulled = send(1);
                tell();
                const Gun inGame = told[0];
                setInMenus(true);   // the calibration screen opens, the trigger held
                tell();
                const Gun underMenu = told[0];
                const bool shotAtTarget = send(0) && send(1);
                tell();
                const Gun atTarget = told[0];
                const bool released = send(0);
                setFollower(nullptr);
                check(pulled && shotAtTarget && released && inGame.present &&
                          (inGame.buttons & kTrigger) && !underMenu.present &&
                          underMenu.buttons == 0 && !atTarget.present && atTarget.buttons == 0,
                      "an emulator of its own is told the gun's aim and trigger in its game, and "
                      "while a menu is up no gun, so a shot at the calibration screen's target "
                      "reaches it neither as a shot nor as an aim");
            }

            // Unplugged: both go, and a mouse node left refused when it goes
            // is forgotten, not looked for every 50 ms.
            std::filesystem::remove(root + "/class/input/event13", ec);
            std::filesystem::remove(root + "/class/input/event14", ec);
            look();
            const bool left = gDevices.empty() && count() == 0;
            std::filesystem::remove(root + "/dev/event14", ec);
            sysNode("event14", "input48");
            look();
            const bool refusedAlone = gRefused.count("event14") == 1 && gDevices.empty();
            std::filesystem::remove(root + "/class/input/event14", ec);
            look();
            check(left && refusedAlone && gRefused.empty() &&
                      scanEvery(gRefused, nowMs()) == kScanMs,
                  "a gun unplugged is gone, and a node refused that goes is no longer tried");

            // ---- Two guns swapped in the Light guns panel (#575 rule 11), as
            // the console starts: gun A back in port 1.2.2 and gun B in 2.2.2,
            // each with its keyboard and its mouse.
            {
                std::lock_guard<std::mutex> lk(gLock);
                gNumbers = Numbering{};
            }
            const std::string usbB =
                root + "/devices/pci0000:00/0000:c8:00.0/usb3/3-2/3-2.2/3-2.2.2";
            const std::string inputB = usbB + "/3-2.2.2:1.2/0003:16C0:0F02.0013/input";
            cab::writeBytes(usbB + "/idVendor", std::string("16c0\n"));
            cab::writeBytes(usbB + "/product", std::string(kProduct) + "\n");
            cab::writeBytes(inputB + "/input49/name",
                            std::string("Unknown SindenLightgun Keyboard\n"));
            cab::writeBytes(inputB + "/input50/name",
                            std::string("Unknown SindenLightgun Mouse\n"));
            auto sysNodeB = [&](const std::string& node, const std::string& dev) {
                const std::string at = inputB + "/" + dev + "/" + node;
                std::filesystem::create_directories(at, ec);
                std::filesystem::create_directory_symlink("..", at + "/device", ec);
                std::filesystem::create_directory_symlink(at, root + "/class/input/" + node, ec);
            };
            sysNode("event13", "input47");
            sysNode("event14", "input48");
            sysNodeB("event15", "input49");
            sysNodeB("event16", "input50");
            const int aimA = devNode("event14");
            const int keysB = devNode("event15");
            const int aimB = devNode("event16");
            auto slotOf = [](const std::string& port) {
                std::lock_guard<std::mutex> lk(gLock);
                for (const Device& d : gDevices)
                    if (d.port == port) return d.slot;
                return -1;
            };
            const std::string portA = "0000:c8:00.0-1.2.2", portB = "0000:c8:00.0-2.2.2";
            look();
            check(aimA >= 0 && keysB >= 0 && aimB >= 0 && plugged() == 3u && slotOf(portA) == 0 &&
                      slotOf(portB) == 1,
                  "two guns found at once: gun 1 and gun 2 by port");
            setInGame(true);
            const bool inGameSwap = swap();
            setInGame(false);
            check(!inGameSwap && slotOf(portA) == 0, "no swap in a game");
            const bool swapped = swap();
            check(swapped && slotOf(portA) == 1 && slotOf(portB) == 0 && plugged() == 3u,
                  "swapped, gun A is gun 2 and gun B gun 1");
            // The next start: nothing open, no numbers, the guns in.
            {
                std::lock_guard<std::mutex> lk(gLock);
                for (Device& d : gDevices) {
                    closeNode(d.aimFd, d.aimNode);
                    closeNode(d.keysFd, d.keysNode);
                }
                gDevices.clear();
                gNumbers = Numbering{};
            }
            look();
            check(slotOf(portA) == 0 && slotOf(portB) == 1,
                  "and at the next start nothing is kept, as for two pads: by port again, gun A "
                  "gun 1");
            const bool swappedAgain = swap();
            std::filesystem::remove(root + "/class/input/event15", ec);
            std::filesystem::remove(root + "/class/input/event16", ec);
            look();
            const unsigned twoAlone = plugged();
            const bool loneSwap = swap();
            look(kDropMs);
            check(swappedAgain && twoAlone == 2u && !loneSwap && slotOf(portA) == 0 && plugged() == 1u,
                  "swapped again and gun B unplugged: gun A is gun 2 for a drop's three seconds, "
                  "with nothing to swap with, then gun 1, the one gun in");
            check(!swap() && slotOf(portA) == 0, "and a gun 1 alone has nothing to swap with");
            std::filesystem::remove(root + "/class/input/event13", ec);
            std::filesystem::remove(root + "/class/input/event14", ec);
            look();
            check(gDevices.empty() && plugged() == 0, "both unplugged");
            {
                // Three guns' nodes, the third with no number.
                std::lock_guard<std::mutex> lk(gLock);
                for (int slot : {0, 1, -1}) {
                    Device d;
                    d.slot = slot;
                    d.aimFd = 100 + 2 * (slot + 1);
                    d.keysFd = 101 + 2 * (slot + 1);
                    gDevices.push_back(d);
                }
                const std::vector<pollfd> fds = watched();
                bool third = false;
                for (const pollfd& p : fds) third = third || p.fd == 100 || p.fd == 101;
                check(fds.size() == 4 && !third,
                      "a third gun's nodes are never waited on: what it sends costs nothing");
                gDevices.clear();
            }
            for (int fd : {aimA, keysB, aimB})
                if (fd >= 0) ::close(fd);

            if (keys >= 0) ::close(keys);
            if (aim >= 0) ::close(aim);
            gSysInput = "/sys/class/input";
            gDevInput = "/dev/input";
            std::filesystem::remove_all(root, ec);
        }
    }

    // ---- Settings, Controllers' Light guns row going with focus on it (the
    // light guns' audit, finding 12): focus to the row that takes its place,
    // or the one above it when none follows; never to the top.
    {
        using Kind = screens::SettingsRow::Kind;
        auto controllers = [](bool guns, bool after) {
            screens::SettingsCategory c;
            c.name = "Controllers";
            c.rows = {{Kind::Action, 1, "Controllers", "", ""}, {Kind::Action, 2, "Wii controllers", "", ""}};
            if (guns) c.rows.push_back({Kind::Action, 3, "Light guns", "", "1 connected"});
            if (after) c.rows.push_back({Kind::Action, 4, "Rumble", "", "On"});
            return std::vector<screens::SettingsCategory>{c};
        };
        auto focused = [](screens::SettingsScreen& s) { return s.key(screens::Nav::Activate).value; };
        screens::SettingsScreen s;
        s.setCategories(controllers(true, true));
        s.focusSetting(3, true);
        const bool onRow = focused(s) == 3;
        s.setCategories(controllers(false, true));
        const bool toBelow = focused(s) == 4;
        s.setCategories(controllers(true, true));
        const bool stays = focused(s) == 4;
        screens::SettingsScreen last;
        last.setCategories(controllers(true, false));
        last.focusSetting(3, true);
        last.setCategories(controllers(false, false));
        const bool toAbove = focused(last) == 2;
        check(onRow && toBelow && stays && toAbove,
              "Settings' Light guns row going with focus on it gives focus to the row that takes "
              "its place, or the one above when none follows, never the top; and the row coming "
              "back leaves focus where it is");
    }

    // ---- Which emulators get a gun
    {
        const Kind G = Kind::Gun;
        const Takes fbneo = takes("fbneo_libretro", "arcade", true, G);
        check(fbneo.device[0] == RETRO_DEVICE_LIGHTGUN && fbneo.device[1] == RETRO_DEVICE_LIGHTGUN &&
                  fbneo.port[0] == 0 && fbneo.port[1] == 1 && fbneo.corePorts == 0 &&
                  fbneo.padPort < 0 && !fbneo.triggerOnly,
              "FinalBurn Neo is given libretro's light gun, gun 1 in port 1 and gun 2 in port 2");
        const Takes nes = takes("fceumm", "nes", false, Kind::None);
        check(nes.device[0] == 0 && nes.corePorts == 0b11u &&
                  nes.autoDevice == RETRO_DEVICE_JOYPAD && nes.padPort == 0 && nes.triggerOnly &&
                  !nes.secondIsA,
              "FCEUmm puts its Zapper in itself, in port 1 or 2 told Auto, beside player 1's "
              "pad, a gun with only a trigger, gun or no gun");
        const Takes md = takes("genesis_plus_gx", "genesis", true, G);
        const Takes cd = takes("genesis_plus_gx", "segacd", true, G);
        check(md.device[0] == 0 && md.corePorts == 0b10u && md.autoDevice == 0 &&
                  md.padPort == 0 && !md.triggerOnly && cd.corePorts == 0b10u,
              "Genesis Plus GX on a Genesis or Sega CD, in a game a gun started, keeps its own "
              "gun in port 2, told nothing, beside player 1's pad, with the gun's own buttons");
        check(takes("genesis_plus_gx", "genesis", false, G).corePorts == 0 &&
                  takes("genesis_plus_gx", "segacd", false, G).corePorts == 0,
              "and in one started any other way, guns plugged in or not, player 2's port is "
              "told as in any game");
        const Takes sms = takes("genesis_plus_gx", "sms", false, G);
        check(sms.device[0] == RETRO_DEVICE_SUBCLASS(RETRO_DEVICE_LIGHTGUN, 0) &&
                  sms.device[1] == sms.device[0] && sms.corePorts == 0 && sms.padPort == 1 &&
                  sms.triggerOnly && !sms.secondIsA,
              "on a Master System it is given the Light Phaser in the gun's player's port, a "
              "trigger only, the pad in port 2");
        const Takes ps2 = takes("pcsx2", "ps2", true, G);
        check(ps2.device[0] == RETRO_DEVICE_LIGHTGUN && ps2.corePorts == 0 && ps2.padPort < 0,
              "PCSX2 takes a gun, as its GunCon 2, in the gun's player's port");
        check(takes("genesis_plus_gx", "gamegear", true, G).device[0] == 0 &&
                  takes("genesis_plus_gx", "gamegear", true, G).corePorts == 0,
              "and nothing on a Game Gear");
        const Takes guncon = takes("pcsx_rearmed", "psx", true, G);
        const Takes konami = takes("pcsx_rearmed", "psx", true, Kind::Justifier);
        check(guncon.device[0] == 260 && guncon.device[1] == 260 && konami.device[0] == 516 &&
                  konami.device[1] == 516 && guncon.port[1] == 1 && guncon.startIsB &&
                  !konami.startIsB && guncon.padPort < 0 && !fbneo.startIsB,
              "a PlayStation game is given the GunCon, or the Konami gun where its list says "
              "Justifier, in both players' ports, and the GunCon's Start its B");
        check(takes("pcsx_rearmed", "psx", true, Kind::None).device[0] == 0 &&
                  takes("snes9x", "snes", true, Kind::None).device[0] == 0,
              "a PlayStation or SNES game no list names is given no gun");
        const Takes scope = takes("snes9x", "snes", true, G);
        const Takes justifiers = takes("snes9x", "snes", true, Kind::Justifier);
        const Takes rifle = takes("snes9x", "snes", true, Kind::MacsRifle);
        check(scope.device[0] == 260 && scope.device[1] == 0 && scope.port[0] == 1 &&
                  scope.padPort == 0 && !scope.triggerOnly && !scope.secondAfterFirst,
              "a SNES game is given the Super Scope in port 2, beside player 1's pad, and gun 2 "
              "nothing");
        check(justifiers.device[0] == 516 && justifiers.device[1] == 772 &&
                  justifiers.port[0] == 1 && justifiers.port[1] == 2 &&
                  justifiers.secondAfterFirst,
              "a Justifier game the Justifier in port 2 and the second in port 3, the first told "
              "before the second");
        check(rifle.device[0] == 1028 && rifle.device[1] == 0 && rifle.triggerOnly &&
                  rifle.secondIsA,
              "and the M.A.C.S. game the rifle, a gun with only a trigger whose pump is the "
              "pad's A");
        check(coreOptions("snes9x", {G, true}) ==
                      std::map<std::string, std::string>{
                          {"snes9x_superscope_reverse_buttons", "enabled"}} &&
                  coreOptions("snes9x", {G, false}).empty() &&
                  coreOptions("snes9x", {Kind::None, true}).empty() &&
                  coreOptions("pcsx_rearmed", {G, true}).empty(),
              "a Super Scope game its list marks reversed fires with the cursor button, and no "
              "other");
        const Takes saturn = takes("beetle_saturn", "saturn", true, G);
        check(saturn.device[0] == 260 && saturn.device[1] == 260 && saturn.port[1] == 1 &&
                  saturn.padPort < 0,
              "Beetle Saturn is given the Virtua Gun, gun 1 in port 1 and gun 2 in port 2");
        const Takes fly = takes("flycast", "dc", true, G);
        check(fly.device[0] == RETRO_DEVICE_LIGHTGUN && fly.device[1] == RETRO_DEVICE_LIGHTGUN &&
                  takes("flycast", "arcade", false, G).device[0] == RETRO_DEVICE_LIGHTGUN,
              "Flycast is given libretro's light gun, for the Dreamcast and the arcade boards "
              "alike");
        const auto saturnOpts = coreOptions("beetle_saturn", {G, false});
        check(saturnOpts.size() == 2 && saturnOpts.at("beetle_saturn_initial_scanline") == "0" &&
                  saturnOpts.at("beetle_saturn_last_scanline") == "239" &&
                  coreOptions("flycast", {G, false}).empty(),
              "a Saturn gun game shows all 240 lines, where Beetle Saturn's aim lands right, and "
              "Flycast gets no option of the gun's");
        const Takes opera = takes("opera", "3do", true, G);
        check(opera.device[0] == RETRO_DEVICE_LIGHTGUN && opera.orderByStarter &&
                  opera.padPort == 0 && opera.triggerOnly && !opera.secondIsA,
              "Opera is given the 3DO's light gun where whoever started the game puts it, gun 1 "
              "pressing player 1's controller, a gun with only a trigger and its Option button");
        auto at = [&](bool byGun, int pads, unsigned guns, int firstPad, int firstGun) {
            const Ports p = portsFor(opera.orderByStarter, byGun, pads, guns);
            return p.firstPad == firstPad && p.firstGun == firstGun;
        };
        check(at(true, 1, 0b11u, 2, 0) && at(true, 1, 0b01u, 1, 0) && at(true, 2, 0b11u, 2, 0),
              "on the 3DO a game a gun started has the guns in ports 1 and 2 and every "
              "controller after them, none dropped");
        check(at(false, 1, 0b11u, 0, 1) && at(false, 2, 0b01u, 0, 2) && at(false, 2, 0b11u, 0, 2),
              "a game started any other way keeps every controller in its port and has the guns "
              "after them, ports 2 and 3 beside one controller, 3 and 4 beside two");
        check(at(true, 1, 0u, 0, 1) && at(false, 1, 0u, 0, 1),
              "with no gun plugged in the controllers are where they always are, whoever started "
              "the game, and a gun that comes later goes after them");
        const Ports saturnAt = portsFor(saturn.orderByStarter, true, 2, 0b11u);
        check(!fbneo.orderByStarter && !fly.orderByStarter &&
                  !takes("genesis_plus_gx", "sms", true, G).orderByStarter &&
                  !scope.orderByStarter && saturnAt.firstPad == 0 && saturnAt.firstGun == 0,
              "every other emulator's gun goes into its own port, whoever started the game");
        // Whoever starts a home game decides whether its guns are in, and a
        // gun never takes the port of the pad beside gun 1 until its own
        // trigger: which guns wait, one bit each.
        bool padStartWaits = true, gunStartIn = true;
        for (const Takes& home : {guncon, scope, sms, saturn, fly, ps2, nes}) {
            const unsigned byPad = gunsWaitForTrigger(home, true, false);
            padStartWaits = padStartWaits && byPad == 0b11u;
        }
        for (const Takes& home : {guncon, konami, scope, justifiers, rifle, saturn, fly, ps2, nes,
                                  md, cd}) {
            const unsigned byGun = gunsWaitForTrigger(home, true, true);
            gunStartIn = gunStartIn && byGun == 0;
        }
        check(padStartWaits,
              "a home gun game started any other way than by a gun has both guns wait for "
              "their trigger, on the PlayStation, SNES, Master System, Saturn, Dreamcast, PS2 "
              "and NES alike");
        check(gunStartIn,
              "one a gun started has its guns in from the start on the PlayStation, SNES, "
              "Saturn, Dreamcast, PS2, NES, Genesis and Sega CD, no gun there in the port of the "
              "pad beside gun 1");
        const unsigned smsByGun = gunsWaitForTrigger(sms, true, true);
        check(smsByGun == 0b10u,
              "on a Master System one a gun started has gun 1 in from the start and gun 2, whose "
              "port 2 holds the pad beside gun 1, waiting for its own trigger");
        bool arcadeIn = true;
        for (const Takes& arcade :
             {fbneo, takes("flycast", "arcade", true, G), takes("mame2003_plus", "arcade", true, G),
              takes("mame_libretro", "arcade", true, G)}) {
            const unsigned byAnyone = gunsWaitForTrigger(arcade, false, false);
            arcadeIn = arcadeIn && byAnyone == 0;
        }
        check(arcadeIn,
              "an arcade game has every gun in from the start, none in the port of a pad beside "
              "gun 1");
        check(!gunsWaitForTrigger(fbneo, false, false) && !gunsWaitForTrigger(fly, false, false) &&
                  !gunsWaitForTrigger(opera, true, false) &&
                  !gunsWaitForTrigger(takes("genesis_plus_gx", "genesis", false, G), true, false) &&
                  !gunsWaitForTrigger(takes("pcsx_rearmed", "psx", false, Kind::None), true, false),
              "never in an arcade game, nor on the 3DO, whose guns go after the controllers, nor "
              "on a Genesis a gun did not start, nor in a game no list names");
        const Takes none = takes("mupen64plus_next", "n64", true, G);
        check(none.device[0] == 0 && none.corePorts == 0 && takes("", "", true, G).device[0] == 0 &&
                  coreOptions("fceumm", {G, false}).empty() &&
                  coreOptions("mupen64plus_next", {G, false}).empty() &&
                  !startAndCoinOnPad("fceumm"),
              "no other emulator is given a gun yet, nor an option for one");
    }
    check(coreOptions("fbneo_libretro", {Kind::Gun, false}).empty(),
          "FinalBurn Neo is given no option for its gun");
    {
        const std::map<std::string, std::string> o = coreOptions("mame2003_plus", {Kind::Gun, false});
        const Takes t = takes("mame2003_plus", "arcade", true, Kind::Gun);
        check(t.device[0] == RETRO_DEVICE_JOYPAD && t.device[1] == RETRO_DEVICE_JOYPAD &&
                  t.corePorts == 0 && t.padPort < 0 && o.size() == 2 &&
                  o.count("mame2003-plus_xy_device") &&
                  o.at("mame2003-plus_xy_device") == "lightgun" &&
                  o.count("mame2003-plus_crosshair_enabled") &&
                  o.at("mame2003-plus_crosshair_enabled") == "disabled",
              "MAME 2003-Plus keeps the pad in a gun's port, reads the gun beside it, and draws "
              "no crosshair");
    }
    {
        const std::map<std::string, std::string> o = coreOptions("mame_libretro", {Kind::Gun, false});
        const Takes t = takes("mame_libretro", "arcade", true, Kind::Gun);
        check(t.device[0] == RETRO_DEVICE_JOYPAD && t.corePorts == 0 && t.padPort < 0 &&
                  o.size() == 1 && o.count("mame_lightgun_mode") &&
                  o.at("mame_lightgun_mode") == "lightgun" && startAndCoinOnPad("mame_libretro"),
              "MAME 0.289 keeps the pad in a gun's port, turns its light guns on, and takes a "
              "gun's Start and coin as that pad's");
    }
    check(!startAndCoinOnPad("fbneo_libretro") && !startAndCoinOnPad("mame2003_plus"),
          "FinalBurn Neo and MAME 2003-Plus take a gun's Start and coin from the gun");
    {
        constexpr auto b = [](unsigned id) { return 1u << id; };
        const uint32_t dpad = b(RETRO_DEVICE_ID_JOYPAD_UP) | b(RETRO_DEVICE_ID_JOYPAD_DOWN) |
                              b(RETRO_DEVICE_ID_JOYPAD_LEFT) | b(RETRO_DEVICE_ID_JOYPAD_RIGHT);
        const uint16_t all = kTrigger | kSecond | kThird | kStart | kCoin | kUp | kDown | kLeft |
                             kRight;
        check(padPresses(all, false, false) ==
                  (b(RETRO_DEVICE_ID_JOYPAD_START) | b(RETRO_DEVICE_ID_JOYPAD_SELECT) | dpad),
              "gun 1 presses the pad beside it with Start, the coin as Select and the D-pad");
        check(padPresses(all, true, false) ==
                      (padPresses(all, false, false) | b(RETRO_DEVICE_ID_JOYPAD_A) |
                       b(RETRO_DEVICE_ID_JOYPAD_B)) &&
                  padPresses(kSecond, true, false) == b(RETRO_DEVICE_ID_JOYPAD_B) &&
                  padPresses(kThird, true, false) == b(RETRO_DEVICE_ID_JOYPAD_A) &&
                  padPresses(kSecond | kThird, false, false) == 0,
              "and a gun with only a trigger with its second button, the pump, as B, where "
              "Operation Wolf's grenade is, and its third as A");
        check(padPresses(kSecond, true, true) == b(RETRO_DEVICE_ID_JOYPAD_A) &&
                  padPresses(kThird, true, true) == b(RETRO_DEVICE_ID_JOYPAD_B),
              "and on the M.A.C.S. rifle the pump as A and the third as B");
        check(padPresses(kTrigger, true, false) == 0 && padPresses(kTrigger, true, true) == 0,
              "never with its trigger");
    }

    // ---- Which home games take a gun (lightgun_games.h)
    failures += gamesTest();
    {
        // The guns the tests above unplugged are not away for a drop's three
        // seconds here.
        {
            std::lock_guard<std::mutex> lk(gLock);
            gNumbers = Numbering{};
        }
        const bool none = !playable() && !readyFor("fbneo_libretro");
        pretendForCapture(1);
        const bool in = playable() && readyFor("fbneo_libretro") && !readyFor("mupen64plus_next") &&
                        !readyFor(nullptr);
        players::setStreaming(true);
        const bool streamed = !playable() && !readyFor("fbneo_libretro");
        players::setStreaming(false);
        const bool back = playable() && readyFor("fbneo_libretro");
        pretendForCapture(0);
        check(none && in && streamed && back,
              "a light-gun game plays while a gun is in, on an emulator handed one, and not "
              "while someone streams (Remote Play), as a Wii Remote game: the guns are by the "
              "TV");
    }
    {
        // What the guns do in a game that is no press in the menus: all of it
        // dropped while someone streams, and not kept for after (#897).
        auto hold = [] {
            gPauseHold = true;
            gPressInGame = true;
            gCalibrateHold = 0;
        };
        int n = -1;
        hold();
        const bool home = takePauseHold() && takePressInGame() && takeCalibrateHold(&n) && n == 0;
        players::setStreaming(true);
        hold();
        const bool pause = takePauseHold(), press = takePressInGame(), aim = takeCalibrateHold(&n);
        players::setStreaming(false);
        const bool kept = takePauseHold() || takePressInGame() || takeCalibrateHold(&n);
        check(home, "with no stream, a gun's pause hold, its press in a game and its calibration hold count");
        check(!pause && !press && !aim && !kept,
              "while someone streams none of the three does, and none is kept for after");
    }
    check(isGun(kGunId) && isGun(kGunId + 1) && !isGun(kGunId + 2) && !isGun(1) &&
              !isGun(0x57494900) && gunOf(kGunId) == 0 && gunOf(kGunId + 1) == 1 &&
              gunOf(kGunId + 2) == -1 && gunOf(1) == -1,
          "a gun's presses in the menus are told from a pad's and a Wii Remote's, and gun 1's "
          "from gun 2's");

    std::printf("%s\n", failures ? "light-gun test FAILED" : "light-gun test passed");
    return failures ? 1 : 0;
}

}  // namespace lightgun
