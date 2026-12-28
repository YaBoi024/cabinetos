// `--kinect-test` (#890, kinect.h): when the Kinect's camera is switched on
// and off, when the light guns' software is held back for it, and which
// Kinect is which, with a made-up bus, guns and clock. No Kinect is needed or
// touched.

#include "kinect.h"

#include <cstdio>
#include <vector>

namespace cab::kinect {
namespace {

struct Fake {
    std::string motor, camera;
    bool on = false;
    bool refuses = false;      // the camera takes no switch
    bool held = false, gunsRun = false;
    std::vector<std::string> did;

    Machine machine() {
        Machine m;
        m.motor = [this] { return motor; };
        m.camera = [this] { return camera; };
        m.cameraOn = [this](const std::string&) { return on; };
        m.switchCamera = [this](const std::string&, bool want) {
            did.push_back(want ? "on" : "off");
            if (refuses) return false;
            on = want;
            return true;
        };
        m.stopStreams = [this](const std::string&) { did.push_back("dark"); };
        m.lightOff = [this](const std::string&) {
            did.push_back("light");
            return true;
        };
        m.holdGuns = [this](bool h) { held = h; };
        m.gunsQuiet = [this] { return held && !gunsRun; };
        return m;
    }
    int count(const std::string& what) const {
        int n = 0;
        for (const std::string& d : did) n += d == what;
        return n;
    }
};

}  // namespace

int test() {
    int failures = 0;
    auto check = [&](bool ok, const char* what) {
        std::printf("  %s  %s\n", ok ? "ok  " : "FAIL", what);
        if (!ok) ++failures;
    };
    // Looks every half second, as the thread does.
    auto watch = [](Rule& r, Fake& f, bool wanted, int64_t from, int64_t to) {
        const Machine m = f.machine();
        for (int64_t t = from; t <= to; t += 500) r.look(m, wanted, t);
    };

    {
        Fake f;
        Rule r;
        watch(r, f, false, 0, 1000);
        check(r.here() == Here::None && !f.held && f.did.empty(),
              "no Kinect: nothing is touched and the guns are free");
    }
    {
        Fake f;
        f.motor = "m 4";
        f.camera = "c 5";
        f.on = true;
        Rule r;
        watch(r, f, false, 0, 3000);
        check(r.here() == Here::Ready && f.on && f.held && f.count("light") == 1,
              "one there at the start: known at once, its light put out once, the guns held");
        watch(r, f, false, 3500, 4000);
        check(!f.on && f.count("off") == 1 && !f.held,
              "its camera is off once it has been on 3.5 s, never sooner, and the guns are free");
        f.camera.clear();
        watch(r, f, false, 4500, 7000);
        check(r.here() == Here::Ready, "its camera off the bus: the Kinect is still here");
        f.camera = "c 9";
        f.on = true;
        watch(r, f, false, 7500, 10500);
        check(f.on, "back and switched on again: left on while it settles");
        watch(r, f, false, 11000, 60000);
        check(!f.on && f.count("off") == 2, "then off again, and no more");
    }
    {
        Fake f;
        f.motor = "m 4";
        f.camera = "c 5";
        Rule r;
        watch(r, f, false, 0, 20000);
        f.gunsRun = true;
        watch(r, f, true, 20500, 24000);
        check(f.held && !f.on && !r.ready(),
              "a Kinect game: the camera waits for the guns' software to go");
        f.gunsRun = false;
        watch(r, f, true, 24500, 24500);
        check(f.on && !r.ready(), "then it is switched on");
        watch(r, f, true, 25000, 26000);
        check(r.ready() && f.held, "and the game may start a second later, the guns still held");
        watch(r, f, true, 26500, 200000);
        check(f.on && f.held && f.count("off") == 0, "the camera is left alone for the whole game");
        f.did.clear();
        watch(r, f, false, 200500, 200500);
        check(f.did == std::vector<std::string>{"dark", "light", "off"} && !f.held && !r.ready(),
              "the game over, however it ended: dark, its light out, the camera off, the guns "
              "free");
        watch(r, f, true, 201000, 208000);
        check(!f.on, "another at once waits out the camera's own drop off the bus");
        watch(r, f, true, 208500, 210000);
        check(f.on && r.ready(), "and then starts");
    }
    {
        Fake f;
        f.motor = "m 4";
        f.camera = "c 5";
        f.on = f.refuses = true;
        Rule r;
        watch(r, f, false, 0, 14500);
        const bool heldSoFar = f.held;
        watch(r, f, false, 15000, 15500);
        check(heldSoFar && !f.held && f.count("off") <= 13,
              "a camera that will not go off: tried once a second, and the guns wait 15 s at most");
    }
    {
        Fake f;
        f.camera = "c 5";
        f.on = true;
        Rule r;
        watch(r, f, false, 0, 2500);
        const bool unsaid = r.here() == Here::None;
        watch(r, f, false, 3000, 4000);
        check(unsaid && r.here() == Here::Unsupported && !f.on,
              "a camera with no motor for 3 s is the slim Kinect, and its camera goes off too");
        f.camera.clear();
        watch(r, f, false, 4500, 8000);
        const bool still = r.here() == Here::Unsupported;
        watch(r, f, false, 8500, 14500);
        check(still && r.here() == Here::None, "gone 10 s, it is unplugged");
    }

    std::printf("%s\n", failures ? "Kinect test FAILED" : "Kinect test passed");
    return failures ? 1 : 0;
}

}  // namespace cab::kinect
