#include "gunaim.h"

#include "guncamera.h"
#include "lightgun.h"
#include "unit.h"

#include <dirent.h>
#include <limits.h>
#include <stdlib.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <functional>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>

namespace gunaim {
namespace {

// NEVER DESTROYED, as powerprofile.cpp's: the worker is detached and waits on
// gWake between looks, and destroying a condition variable somebody waits on
// blocks in glibc, so the console's exit hung on it (2026-11-28, the
// reference console; the light gun reader then woke into freed memory).
std::mutex& gLock = *new std::mutex;
std::condition_variable& gWake = *new std::condition_variable;
bool gWanted = false;            // under gLock
bool gHeld = false;              // under gLock: no copy may run (setHeld)
std::atomic<bool> gQuiet{false};
bool gSettingsChanged = false;   // under gLock
std::once_flag gStarted;

constexpr auto kLookEvery = std::chrono::milliseconds(250);

// HOW LONG A COPY ASKED FOR A GUN'S SETTINGS WAITS TO STREAM before it is
// let go all the same. A copy streamed within 4 s of its start at every one
// of 210 starts (the reference console, 2026-11-28), and the launcher stops
// one that has not streamed 20 s after it started and starts it again a
// second later (THE WATCH, system_files/usr/libexec/cabinetos-sinden): 30 s
// lets that second start stream too, with time to spare.
constexpr int64_t kSettingsWithinMs = 30000;

std::string firstLine(const std::string& path) {
    std::ifstream in(path);
    std::string s;
    std::getline(in, s);
    return s;
}

std::string unitOf(const std::string& tty) { return "cabinetos-sinden@" + tty + ".service"; }

// The gun's serial port, "ttyACM<N>", under one of its USB device's
// interfaces, as the launcher takes it (cabinetos-sinden); empty until the
// kernel has made it, and for a gun with none.
std::string ttyOf(const std::string& usb) {
    std::string found;
    DIR* d = ::opendir(usb.c_str());
    if (!d) return {};
    while (dirent* e = ::readdir(d)) {
        const std::string iface = e->d_name;
        if (iface.find(':') == std::string::npos) continue;
        DIR* t = ::opendir((usb + "/" + iface + "/tty").c_str());
        if (!t) continue;
        while (dirent* p = ::readdir(t)) {
            const std::string name = p->d_name;
            if (name.rfind("ttyACM", 0) == 0) found = name;
        }
        ::closedir(t);
    }
    ::closedir(d);
    return found;
}

// EVERYTHING OF THE CONSOLE'S THAT SINDEN'S LAUNCHER WRITES INTO SINDEN'S
// SETTINGS FOR A GUN, in one word: the Recoil switch, and nothing else (THE
// SETTINGS, system_files/usr/libexec/cabinetos-sinden; the rest of what it
// writes is the gun's own camera and port, which come with the gun, and
// Sinden's own defaults). A setting the launcher comes to write goes in here,
// and its setter calls settingsChanged().
std::string settingsNow() { return lightgun::recoil() ? "recoil on" : "recoil off"; }

// WHAT THE RULE TOUCHES, kept apart from it so the self-test can stand in for
// the guns, the units and the cameras (test()).
struct Machine {
    std::function<std::string(int n)> usbOf;                   // lightgun::where(n).usb
    std::function<std::string(const std::string& usb)> devnum;  // the bus's number for it; empty once gone
    std::function<std::string(const std::string& usb)> ttyOf;
    std::function<bool(const std::string& usb)> streams;        // its camera streams
    std::function<bool(const std::string& tty, std::string* why)> start;
    std::function<void(const std::string& tty)> stop;
    std::function<bool(const std::string& tty)> running;       // its unit has not stopped yet
    std::function<void(const std::string& usb, bool aimed)> setAimed;
};

Machine theMachine() {
    Machine m;
    m.usbOf = [](int n) { return lightgun::where(n).usb; };
    m.devnum = [](const std::string& usb) { return firstLine(usb + "/devnum"); };
    m.ttyOf = ttyOf;
    // A camera the console cannot find streams nothing it can see.
    m.streams = [](const std::string& usb) { return guncamera::streams(usb) == 1; };
    m.start = [](const std::string& tty, std::string* why) {
        return unit::start(unitOf(tty).c_str(), why);
    };
    m.stop = [](const std::string& tty) {
        std::string why;
        unit::stop(unitOf(tty).c_str(), &why);
    };
    // Stopping counts: its copy is still on its way out. A unit systemd
    // cannot be asked about is taken as stopped.
    m.running = [](const std::string& tty) {
        const std::string state = unit::state(unitOf(tty).c_str());
        return state == "active" || state == "activating" || state == "deactivating" ||
               state == "reloading";
    };
    m.setAimed = lightgun::setAimed;
    return m;
}

// One gun as the rule keeps it, from the look it came at until it goes: which
// gun (its USB device, and the number the bus gave it then), on which port;
// whether its copy is asked for now, with which of the console's settings
// (settingsNow), whether it is through its start, and whether the gun has had
// them; whether it is aimed, and since when it has been as it is.
struct Copy {
    std::string usb, devnum, tty;
    std::string settings;   // what its copy was last asked with; empty until its first
    bool asked = false;     // started by this console and not stopped since
    bool through = false;   // its copy is through its start (throughStart)
    bool held = false;      // its stop waits for that, said in the log
    bool stopping = false;  // stopped, its unit not yet gone
    bool given = false;     // its copy streamed since it was asked with them, or was let go
    bool aimed = false;
    bool lost = false;      // it was aimed, and is no longer
    int64_t askedAt = 0;    // when its copy was last asked for
    int64_t since = 0;      // since when it has been aimed, or not
};

// A COPY IS NEVER STOPPED IN THE MIDDLE OF ITS START. Sinden's software talks
// to its gun over the serial port as it starts (its recoil, its calibration,
// its firmware), and a copy stopped in the middle of that leaves the gun
// answering no copy after it until the gun loses power: on the reference
// console, 2026-12-13, three light-gun games that crashed within a second of
// their start had their copies stopped between Sinden's "Found Lightgun" and
// its "Starting", and each time every later copy for that gun stopped at
// "Found Lightgun"; the guns did nothing in the menus or in a game, a
// restart did not help (it leaves the guns powered), and unplugging each gun
// did. Four copies stopped before "Found Lightgun" that day, and every one
// stopped after its camera streamed since 2026-11-28, left their guns well.
// So a copy is through its start, and can be stopped, once its camera
// streams, the last step Sinden's software logs at its start and the first
// the console can see; or once kSettingsWithinMs have passed, when it never
// will, and the launcher has already stopped and started it again.
bool throughStart(const Machine& m, Copy& c, int64_t now) {
    if (c.asked && !c.through && (m.streams(c.usb) || now - c.askedAt >= kSettingsWithinMs))
        c.through = true;
    return !c.asked || c.through;
}

// Stops a copy through its start, and keeps it as stopping until its unit has
// gone, so the next copy for its gun is a fresh one: never one queued behind
// a copy still on its way out.
void stopCopy(const Machine& m, Copy& c) {
    m.stop(c.tty);
    c.asked = false;
    c.held = false;
    c.stopping = true;
}

// Said once a stop waits for its copy's start: the console's log then shows
// why the copy ran on after its game ended.
void sayHeld(Copy& c, int n) {
    if (c.held) return;
    c.held = true;
    std::fprintf(stderr, "[gunaim] gun %d's copy of Sinden's software is still starting: it stops "
                         "once its camera streams, not while it talks to the gun\n",
                 n + 1);
}

// THE RULE, one look of it. A GUN'S SETTINGS ARE GIVEN TO IT BY ITS COPY as
// it starts, its buttons and its recoil among them, and the gun keeps them
// until it loses power (gunaim.h). So: a copy for each numbered gun that has
// not had what the console wants in it, since it came or since that changed,
// and for each while its aim is wanted; a copy running as that changes
// stopped, and asked for again once it has gone, since Sinden's software
// reads its settings only as it starts; each gun aimed while its aim is
// wanted and its camera streams; and each copy stopped once its gun has had
// them and no aim is wanted, never in the middle of its start
// (throughStart), and never asked for again until its unit has gone. HELD
// (setHeld), each copy is stopped the same way and none is asked for.
class Rule {
public:
    void look(const Machine& m, bool wanted, const std::string& settings, int64_t now,
              bool held = false);
    bool quiet() const {
        return std::none_of(copies_.begin(), copies_.end(),
                            [](const Copy& c) { return c.asked || c.stopping; });
    }

private:
    void tend(const Machine& m, Copy& c, int n, bool wanted, bool held,
              const std::string& settings, int64_t now);
    std::vector<Copy> copies_;
};

void Rule::tend(const Machine& m, Copy& c, int n, bool wanted, bool held,
                const std::string& settings, int64_t now) {
    if (c.stopping && m.running(c.tty)) {
        m.setAimed(c.usb, false);
        c.aimed = false;
        return;
    }
    c.stopping = false;
    const bool through = throughStart(m, c, now);
    if (held) {
        if (c.asked && through) stopCopy(m, c);
        else if (c.asked) sayHeld(c, n);
        m.setAimed(c.usb, false);
        c.aimed = false;
        return;
    }
    if (!c.settings.empty() && c.settings != settings) {
        if (!through) {
            sayHeld(c, n);
        } else {
            c.given = false;
            if (c.asked) {
                std::fprintf(stderr, "[gunaim] gun %d's settings are now %s: its copy of Sinden's "
                                     "software stops, to start again with them\n",
                             n + 1, settings.c_str());
                stopCopy(m, c);
                m.setAimed(c.usb, false);
                c.settings = settings;
                c.aimed = false;
                return;
            }
        }
    }
    if ((wanted || !c.given) && !c.asked) {
        const bool came = c.settings.empty();
        c.settings = settings;
        c.asked = true;
        c.through = false;
        c.held = false;
        c.askedAt = now;
        c.since = now;
        c.aimed = false;
        c.lost = false;
        // A start refused (no rule, no unit) is not tried again until the gun
        // comes again, the aim is wanted again or the settings change: said
        // once.
        std::string why;
        if (!m.start(c.tty, &why)) {
            std::fprintf(stderr, "[gunaim] gun %d's copy of Sinden's software did not start: %s\n",
                         n + 1, why.c_str());
            c.given = true;
        } else if (!c.given && came) {
            std::fprintf(stderr, "[gunaim] gun %d came: its copy of Sinden's software starts, to "
                                 "give it its settings (%s)\n",
                         n + 1, settings.c_str());
        } else if (!c.given) {
            std::fprintf(stderr, "[gunaim] gun %d's settings are now %s: its copy of Sinden's "
                                 "software starts, to give it them\n",
                         n + 1, settings.c_str());
        }
    }
    const bool streaming = c.asked && m.streams(c.usb);
    const double s = static_cast<double>(now - c.askedAt) / 1000.0;
    if (!c.given && streaming) {
        c.given = true;
        if (!wanted)
            std::fprintf(stderr, "[gunaim] gun %d has its settings: its camera streams, %.1f s "
                                 "after its copy was asked for; its copy stops\n",
                         n + 1, s);
    } else if (!c.given && !wanted && now - c.askedAt >= kSettingsWithinMs) {
        c.given = true;
        std::fprintf(stderr, "[gunaim] gun %d's copy has not streamed in %.0f s: let go; the gun "
                             "may lack its settings until a light-gun game\n",
                     n + 1, s);
    }
    const bool aimed = wanted && streaming;
    m.setAimed(c.usb, aimed);
    if (wanted && aimed != c.aimed) {
        const double since = static_cast<double>(now - c.since) / 1000.0;
        if (aimed)
            std::fprintf(stderr, "[gunaim] gun %d is aimed: its camera streams, %.1f s after %s\n",
                         n + 1, since, c.lost ? "it stopped" : "its copy was asked for");
        else
            std::fprintf(stderr, "[gunaim] gun %d is not aimed: its camera stopped streaming\n",
                         n + 1);
        c.lost = !aimed;
        c.since = now;
    }
    c.aimed = aimed;
    if (!wanted && c.given && c.asked) {
        if (throughStart(m, c, now))
            stopCopy(m, c);
        else
            sayHeld(c, n);
    }
}

void Rule::look(const Machine& m, bool wanted, const std::string& settings, int64_t now,
                bool held) {
    std::vector<Copy> kept;
    for (int n = 0; n < lightgun::kMaxGuns; ++n) {
        const std::string usb = m.usbOf(n);
        if (usb.empty()) continue;
        const std::string devnum = m.devnum(usb);
        Copy c;
        for (Copy& old : copies_) {
            if (old.tty.empty() || old.usb != usb || old.devnum != devnum) continue;
            c = old;
            old.tty.clear();   // taken
            break;
        }
        if (c.tty.empty()) {
            // A GUN THAT CAME: at the console's start, plugged in, back after
            // a drop (a new number from the bus), or given a number. One with
            // no serial port, as a self-test's or a capture's, is left alone,
            // its aim taken as it reports.
            const std::string tty = m.ttyOf(usb);
            if (tty.empty()) continue;
            c.usb = usb;
            c.devnum = devnum;
            c.tty = tty;
        }
        tend(m, c, n, wanted, held, settings, now);
        kept.push_back(c);
    }
    // A copy whose gun is not numbered just now, its gun still on the bus, is
    // kept, and stopped while no aim is wanted once it is through its start:
    // a gun with no number is never read, and one numbered again is tended
    // above as it was. A gun that left took its copy with it (BindsTo= its
    // port); one that came back is a new gun above.
    for (Copy& old : copies_) {
        if (old.tty.empty() || m.devnum(old.usb) != old.devnum) continue;
        if (old.stopping && !m.running(old.tty)) old.stopping = false;
        if ((!wanted || held) && old.asked && throughStart(m, old, now)) stopCopy(m, old);
        kept.push_back(old);
    }
    copies_ = std::move(kept);
}

// COPIES A CONSOLE BEFORE THIS ONE LEFT RUNNING: one that stopped in a
// light-gun game, or in the seconds a copy gives a gun its settings, started
// them and never stopped them. Every Sinden gun's port, by its USB device's
// product as the launcher checks it. Each is stopped once it is through its
// start, as any copy (throughStart): it may have been left in the middle of
// it. Then each is waited for until it has gone, up to its unit's 5 s stop
// and a second more, so the copy the first look starts for its gun is a
// fresh one that reads the settings as they are.
void stopLeftovers(const Machine& m) {
    std::vector<Copy> left;
    DIR* d = ::opendir("/sys/class/tty");
    if (!d) return;
    while (dirent* e = ::readdir(d)) {
        const std::string tty = e->d_name;
        if (tty.rfind("ttyACM", 0) != 0) continue;
        if (firstLine("/sys/class/tty/" + tty + "/device/../product") != "SindenLightgun") continue;
        const std::string name = unitOf(tty);
        const std::string state = unit::state(name.c_str());
        if (state != "active" && state != "activating" && state != "reloading") continue;
        // The gun's USB device as lightgun.h gives it, its real path: the
        // camera is found beside it.
        char real[PATH_MAX];
        if (!::realpath(("/sys/class/tty/" + tty + "/device/..").c_str(), real)) continue;
        Copy c;
        c.usb = real;
        c.tty = tty;
        c.asked = true;
        left.push_back(c);
        std::fprintf(stderr, "[gunaim] %s was left running (%s); stopping it once it is through "
                             "its start\n",
                     name.c_str(), state.c_str());
    }
    ::closedir(d);
    std::vector<std::string> stopped;
    for (int64_t now = 0; stopped.size() < left.size(); now += 100) {
        for (Copy& c : left) {
            if (!c.asked || !throughStart(m, c, now)) continue;
            stopCopy(m, c);
            stopped.push_back(c.tty);
        }
        if (stopped.size() < left.size())
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    for (int i = 0; i < 60; ++i) {
        if (std::none_of(stopped.begin(), stopped.end(), m.running)) return;
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
}

void run() {
    const Machine m = theMachine();
    stopLeftovers(m);
    Rule rule;
    bool was = false, heldWas = false;
    std::string settings = settingsNow();
    for (;;) {
        bool wanted = false;
        bool held = false;
        bool changed = false;
        {
            std::unique_lock<std::mutex> lk(gLock);
            gWake.wait_for(lk, kLookEvery, [&] {
                return gWanted != was || gHeld != heldWas || gSettingsChanged;
            });
            wanted = gWanted;
            held = gHeld;
            changed = gSettingsChanged;
            gSettingsChanged = false;
        }
        if (changed) settings = settingsNow();
        if (wanted != was)
            std::fprintf(stderr, "[gunaim] %s\n",
                         wanted ? "a gun's aim is wanted: Sinden's software starts"
                                : "no gun's aim is wanted: Sinden's software stops, each copy "
                                  "once its gun has its settings and it is through its start");
        was = wanted;
        if (held != heldWas)
            std::fprintf(stderr, "[gunaim] %s\n",
                         held ? "a Kinect needs the guns' room: no copy of Sinden's software runs"
                              : "the guns have their room back");
        heldWas = held;
        rule.look(m, wanted, settings, lightgun::clockMs(), held);
        gQuiet = held && rule.quiet();
    }
}

}  // namespace

void start() {
    std::call_once(gStarted, [] { std::thread(run).detach(); });
}

void setWanted(bool wanted) {
    std::lock_guard<std::mutex> lk(gLock);
    if (gWanted == wanted) return;
    gWanted = wanted;
    gWake.notify_one();
}

void setHeld(bool held) {
    std::lock_guard<std::mutex> lk(gLock);
    if (gHeld == held) return;
    gHeld = held;
    if (held) gQuiet = false;
    gWake.notify_one();
}

bool quiet() { return gQuiet.load(); }

void settingsChanged() {
    std::lock_guard<std::mutex> lk(gLock);
    gSettingsChanged = true;
    gWake.notify_one();
}

int test() {
    int failures = 0;
    auto check = [&](bool ok, const char* what) {
        std::printf("  %s  %s\n", ok ? "ok  " : "FAIL", what);
        if (!ok) ++failures;
    };

    // THE GUNS, THE UNITS AND THE CAMERAS, made up: which USB device is gun
    // n, the bus's number and the serial port of each, whose camera streams,
    // whose start is refused, which units run and whether a stop leaves its
    // unit on its way out; and what the rule did, in order.
    struct Fake {
        std::string gun[lightgun::kMaxGuns];
        std::map<std::string, std::string> devnum, tty;
        std::set<std::string> streaming, refused, up;
        bool lingering = false;
        std::vector<std::string> did;
        std::map<std::string, bool> aimed;
        Machine machine() {
            Machine m;
            m.usbOf = [this](int n) { return gun[n]; };
            m.devnum = [this](const std::string& usb) {
                const auto it = devnum.find(usb);
                return it == devnum.end() ? std::string() : it->second;
            };
            m.ttyOf = [this](const std::string& usb) {
                const auto it = tty.find(usb);
                return it == tty.end() ? std::string() : it->second;
            };
            m.streams = [this](const std::string& usb) { return streaming.count(usb) > 0; };
            m.start = [this](const std::string& t, std::string* why) {
                did.push_back("start " + t);
                if (refused.count(t)) {
                    *why = "refused";
                    return false;
                }
                up.insert(t);
                return true;
            };
            m.stop = [this](const std::string& t) {
                did.push_back("stop " + t);
                if (!lingering) up.erase(t);
            };
            m.running = [this](const std::string& t) { return up.count(t) > 0; };
            m.setAimed = [this](const std::string& usb, bool a) { aimed[usb] = a; };
            return m;
        }
    };
    using Did = std::vector<std::string>;
    const std::string kGun1 = "/sys/bus/usb/devices/3-2.2";
    const std::string kGun2 = "/sys/bus/usb/devices/3-1.2.2";
    const std::string kOff = "recoil off";
    const std::string kOn = "recoil on";

    // ---- A gun that comes while no aim is wanted
    {
        Fake f;
        const Machine m = f.machine();
        Rule r;
        f.gun[0] = kGun1;
        f.devnum[kGun1] = "5";
        f.tty[kGun1] = "ttyACM0";
        r.look(m, false, kOff, 0);
        r.look(m, false, kOff, 250);
        r.look(m, false, kOff, 2750);
        check(f.did == Did{"start ttyACM0"},
              "a gun that comes while no aim is wanted, as at the console's start, asks for its "
              "copy of Sinden's software once, and keeps it while its camera does not stream");
        f.streaming.insert(kGun1);
        r.look(m, false, kOff, 3000);
        const bool stopped = f.did == Did{"start ttyACM0", "stop ttyACM0"};
        const bool notAimed = f.aimed.count(kGun1) && !f.aimed[kGun1];
        f.streaming.erase(kGun1);
        r.look(m, false, kOff, 3250);
        r.look(m, false, kOff, 60000);
        check(stopped && notAimed && f.did == Did{"start ttyACM0", "stop ttyACM0"},
              "its copy is let go at the look its camera streams, the gun not aimed in the "
              "menus, and not asked for again while the gun stays");
        f.gun[0].clear();
        f.devnum.erase(kGun1);
        r.look(m, false, kOff, 61000);
        check(f.did == Did{"start ttyACM0", "stop ttyACM0"},
              "a gun that goes is not stopped by the console: its unit goes with its port");
        f.gun[0] = kGun1;
        f.devnum[kGun1] = "9";
        f.tty[kGun1] = "ttyACM2";
        r.look(m, false, kOff, 62000);
        check(f.did == Did{"start ttyACM0", "stop ttyACM0", "start ttyACM2"},
              "a gun back after a drop, at the same port with a new number from the bus, asks "
              "for its copy again");
    }

    // ---- A copy that never streams
    {
        Fake f;
        const Machine m = f.machine();
        Rule r;
        f.gun[0] = kGun1;
        f.devnum[kGun1] = "5";
        f.tty[kGun1] = "ttyACM0";
        r.look(m, false, kOff, 1000);
        r.look(m, false, kOff, 1000 + kSettingsWithinMs - 250);
        const bool keptUntil = f.did == Did{"start ttyACM0"};
        r.look(m, false, kOff, 1000 + kSettingsWithinMs);
        const bool letGo = f.did == Did{"start ttyACM0", "stop ttyACM0"};
        r.look(m, false, kOff, 1000 + 3 * kSettingsWithinMs);
        check(keptUntil && letGo && f.did == Did{"start ttyACM0", "stop ttyACM0"},
              "a copy whose camera never streams is let go 30 s after it was asked for, not "
              "before, and not asked for again while its gun stays");
    }

    // ---- An aim wanted
    {
        Fake f;
        const Machine m = f.machine();
        Rule r;
        f.gun[0] = kGun1;
        f.devnum[kGun1] = "5";
        f.tty[kGun1] = "ttyACM0";
        r.look(m, false, kOff, 0);
        r.look(m, true, kOff, 1000);
        f.streaming.insert(kGun1);
        r.look(m, true, kOff, 3000);
        r.look(m, true, kOff, 120000);
        const bool kept = f.did == Did{"start ttyACM0"} && f.aimed[kGun1];
        r.look(m, false, kOff, 120250);
        check(kept && f.did == Did{"start ttyACM0", "stop ttyACM0"} && !f.aimed[kGun1],
              "an aim wanted before the copy streams keeps it, the gun aimed once its camera "
              "streams, until the aim is no longer wanted");
        f.streaming.erase(kGun1);
        r.look(m, true, kOff, 130000);
        check(f.did == Did{"start ttyACM0", "stop ttyACM0", "start ttyACM0"},
              "the next light-gun game asks for the copy again");
    }
    {
        Fake f;
        const Machine m = f.machine();
        Rule r;
        f.gun[0] = kGun1;
        f.devnum[kGun1] = "5";
        f.tty[kGun1] = "ttyACM0";
        r.look(m, true, kOff, 0);
        r.look(m, false, kOff, 1000);
        const bool kept = f.did == Did{"start ttyACM0"};
        f.streaming.insert(kGun1);
        r.look(m, false, kOff, 3000);
        check(kept && f.did == Did{"start ttyACM0", "stop ttyACM0"},
              "a gun's copy asked for by a light-gun game left before its camera streamed is "
              "kept until it streams");
    }

    // ---- A copy is never stopped in the middle of its start (throughStart)
    {
        Fake f;
        const Machine m = f.machine();
        Rule r;
        f.gun[0] = kGun1;
        f.devnum[kGun1] = "5";
        f.tty[kGun1] = "ttyACM0";
        f.streaming.insert(kGun1);
        r.look(m, false, kOff, 0);
        f.streaming.erase(kGun1);
        r.look(m, false, kOff, 250);
        f.did.clear();
        // A light-gun game that crashes a second after its start, the gun's
        // settings given long before.
        r.look(m, true, kOff, 10000);
        r.look(m, false, kOff, 11000);
        r.look(m, false, kOff, 12500);
        const bool kept = f.did == Did{"start ttyACM0"};
        f.streaming.insert(kGun1);
        r.look(m, false, kOff, 13000);
        check(kept && f.did == Did{"start ttyACM0", "stop ttyACM0"},
              "a game that ends a second after its start, its gun's settings given long before, "
              "keeps its gun's copy until its camera streams, never stopped as it talks to the "
              "gun");
        f.streaming.erase(kGun1);
        f.did.clear();
        r.look(m, true, kOff, 20000);
        r.look(m, false, kOff, 21000);
        r.look(m, false, kOff, 20000 + kSettingsWithinMs - 250);
        const bool keptUntil = f.did == Did{"start ttyACM0"};
        r.look(m, false, kOff, 20000 + kSettingsWithinMs);
        check(keptUntil && f.did == Did{"start ttyACM0", "stop ttyACM0"},
              "and one whose camera never streams is stopped 30 s after it was asked for, not "
              "before");
    }
    {
        Fake f;
        const Machine m = f.machine();
        Rule r;
        f.gun[0] = kGun1;
        f.devnum[kGun1] = "5";
        f.tty[kGun1] = "ttyACM0";
        r.look(m, true, kOff, 0);
        f.streaming.insert(kGun1);
        r.look(m, true, kOff, 3000);
        f.lingering = true;
        r.look(m, false, kOff, 60000);
        f.streaming.erase(kGun1);
        r.look(m, true, kOff, 60250);
        const bool waited = f.did == Did{"start ttyACM0", "stop ttyACM0"};
        f.up.erase("ttyACM0");
        f.lingering = false;
        r.look(m, true, kOff, 60500);
        check(waited && f.did == Did{"start ttyACM0", "stop ttyACM0", "start ttyACM0"},
              "a game started while the last one's copy is still on its way out asks for a new "
              "copy only once that unit has gone");
    }
    {
        Fake f;
        const Machine m = f.machine();
        Rule r;
        f.gun[0] = kGun1;
        f.devnum[kGun1] = "5";
        f.tty[kGun1] = "ttyACM0";
        f.streaming.insert(kGun1);
        r.look(m, false, kOff, 0);
        f.streaming.erase(kGun1);
        r.look(m, true, kOff, 1000);
        r.look(m, true, kOn, 1500);
        const bool kept = f.did == Did{"start ttyACM0", "stop ttyACM0", "start ttyACM0"};
        f.streaming.insert(kGun1);
        r.look(m, true, kOn, 4000);
        check(kept && f.did == Did{"start ttyACM0", "stop ttyACM0", "start ttyACM0",
                                   "stop ttyACM0"},
              "the Recoil switch changed while a copy starts stops it only once its camera "
              "streams");
    }
    {
        Fake f;
        const Machine m = f.machine();
        Rule r;
        f.gun[0] = kGun1;
        f.devnum[kGun1] = "5";
        f.tty[kGun1] = "ttyACM0";
        f.streaming.insert(kGun1);
        r.look(m, false, kOff, 0);
        f.streaming.erase(kGun1);
        r.look(m, true, kOff, 1000);
        f.gun[0].clear();
        r.look(m, false, kOff, 1500);
        const bool kept = f.did == Did{"start ttyACM0", "stop ttyACM0", "start ttyACM0"};
        f.streaming.insert(kGun1);
        r.look(m, false, kOff, 4000);
        check(kept && f.did == Did{"start ttyACM0", "stop ttyACM0", "start ttyACM0",
                                   "stop ttyACM0"},
              "a gun that loses its number while its copy starts, still on the bus, has it "
              "stopped only once its camera streams");
    }

    // ---- The console's settings for the guns: the Recoil switch
    {
        Fake f;
        const Machine m = f.machine();
        Rule r;
        f.gun[0] = kGun1;
        f.devnum[kGun1] = "5";
        f.tty[kGun1] = "ttyACM0";
        f.streaming.insert(kGun1);
        r.look(m, false, kOff, 0);
        r.look(m, false, kOff, 250);
        f.streaming.erase(kGun1);
        r.look(m, false, kOff, 10000);
        r.look(m, false, kOn, 10250);
        r.look(m, false, kOn, 10500);
        const bool asked = f.did == Did{"start ttyACM0", "stop ttyACM0", "start ttyACM0"};
        f.streaming.insert(kGun1);
        r.look(m, false, kOn, 13000);
        r.look(m, false, kOn, 20000);
        check(asked && f.did == Did{"start ttyACM0", "stop ttyACM0", "start ttyACM0",
                                    "stop ttyACM0"},
              "the Recoil switch changed while no copy runs asks for each gun's copy again, let "
              "go once its camera streams, and the same setting asks for nothing more");
        f.did.clear();
        f.streaming.erase(kGun1);
        r.look(m, true, kOn, 30000);
        f.streaming.insert(kGun1);
        r.look(m, true, kOn, 33000);
        f.lingering = true;
        r.look(m, true, kOff, 40000);
        const bool stoppedFirst = f.did == Did{"start ttyACM0", "stop ttyACM0"} &&
                                  !f.aimed[kGun1];
        r.look(m, true, kOff, 40250);
        const bool waited = f.did == Did{"start ttyACM0", "stop ttyACM0"} && !f.aimed[kGun1];
        f.up.erase("ttyACM0");
        f.lingering = false;
        f.streaming.erase(kGun1);
        r.look(m, true, kOff, 40500);
        f.streaming.insert(kGun1);
        r.look(m, true, kOff, 43500);
        check(stoppedFirst && waited &&
                  f.did == Did{"start ttyACM0", "stop ttyACM0", "start ttyACM0"} &&
                  f.aimed[kGun1],
              "changed while a copy runs, the copy is stopped, not aimed, and asked for again "
              "only once its unit has gone, then aimed as it streams");
    }

    // ---- Two guns, one with no serial port, and a refused start
    {
        Fake f;
        const Machine m = f.machine();
        Rule r;
        f.gun[0] = kGun1;
        f.devnum[kGun1] = "5";
        f.tty[kGun1] = "ttyACM0";
        f.gun[1] = kGun2;
        f.devnum[kGun2] = "7";
        r.look(m, false, kOff, 0);
        r.look(m, true, kOff, 250);
        check(f.did == Did{"start ttyACM0"} && !f.aimed.count(kGun2),
              "a gun with no serial port, as a self-test's or a capture's, is left alone");
    }
    {
        Fake f;
        const Machine m = f.machine();
        Rule r;
        f.gun[0] = kGun1;
        f.devnum[kGun1] = "5";
        f.tty[kGun1] = "ttyACM0";
        f.refused.insert("ttyACM0");
        r.look(m, false, kOff, 0);
        r.look(m, false, kOff, 250);
        r.look(m, false, kOff, 60000);
        const bool once = std::count(f.did.begin(), f.did.end(), "start ttyACM0") == 1;
        r.look(m, true, kOff, 61000);
        r.look(m, true, kOff, 61250);
        check(once && std::count(f.did.begin(), f.did.end(), "start ttyACM0") == 2,
              "a start refused is said once, and tried again only when the aim is wanted");
    }

    // ---- Held, for a Kinect game (#890)
    {
        Fake f;
        const Machine m = f.machine();
        Rule r;
        f.gun[0] = kGun1;
        f.devnum[kGun1] = "5";
        f.tty[kGun1] = "ttyACM0";
        r.look(m, true, kOff, 0, true);
        check(f.did.empty() && r.quiet(), "held: no copy is started, wanted or not");
        r.look(m, true, kOff, 1000);
        f.streaming.insert(kGun1);
        r.look(m, true, kOff, 4000);
        const bool ran = f.did == Did{"start ttyACM0"} && !r.quiet() && f.aimed[kGun1];
        r.look(m, true, kOff, 5000, true);
        check(ran && f.did == Did{"start ttyACM0", "stop ttyACM0"} && !f.aimed[kGun1],
              "free, its copy runs; held again, it is stopped at once and the gun is not aimed");
        f.streaming.erase(kGun1);
        r.look(m, true, kOff, 8000, true);
        r.look(m, true, kOff, 60000, true);
        const bool still = r.quiet() && f.did.size() == 2;
        r.look(m, true, kOff, 61000);
        check(still && f.did.size() == 3 && f.did.back() == "start ttyACM0",
              "nothing more while held, and a copy again as the hold ends");
    }

    std::printf("%s\n", failures ? "gun aim test FAILED" : "gun aim test passed");
    return failures ? 1 : 0;
}

}  // namespace gunaim
