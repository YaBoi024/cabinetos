// The Kinect for Xbox 360 as a device (#890): whether one that works here is
// plugged in, its camera switched on for a Kinect game and off at every other
// time, and its projector and light off when no game runs. The games are
// Xenia's Kinect build's (standalone_kinect.cpp), which drives the Kinect
// itself while it runs.
//
// THE CAMERA AND THE LIGHT GUNS TAKE TURNS. Plugged into the same USB
// controller, a Kinect's camera that is only switched on, with nothing using
// it, leaves the Sinden guns' cameras no room on the bus, and the guns do
// nothing; and with the guns' cameras streaming the Kinect's is refused
// (measured on the reference console, 2026-12-20 and 2026-12-25). So the
// Kinect's camera is off, and before a Kinect game the guns' software is
// stopped and kept stopped (gunaim::setHeld) until the game has ended and the
// camera is off again.
//
// OFF IS THE CAMERA'S USB CONFIGURATION TAKEN AWAY, after the kernel's webcam
// driver has let go of it, and on is the configuration given back. The seat's
// user may do both, by the udev rule 72-cabinetos-kinect.rules.
//
// RESET FIRST. Switched off as it is, a camera that has been on for a few
// seconds stops answering, drops off the bus five seconds later and comes back
// switched on, again and again for one to three minutes, in which the guns
// have no room. After a USB reset it stays off: eleven times of eleven, against
// none of three in 75 s without (the reference console, 2026-12-26). One found
// on at any other time, as a console that starts finds it, is switched off all
// the same.
//
// NEVER QUICKLY. A camera on is a webcam to Linux, which the sound service
// opens as it appears; one gone again within a moment had that service stop
// linking sound (seen on the reference console after a game). It stayed well
// with 3 to 4 s between switches, so the camera has been there that long
// before it is switched off.
//
// WHICH KINECT. Model 1414 has a motor of its own, 045E:02B0, which is how one
// that works is known; the camera cannot say, as it comes and goes. The slim
// model, 1473, has the camera and no such motor, and the emulator does not
// drive it yet.
//
// ON A THREAD OF ITS OWN: a USB request can wait on the device.

#pragma once

#include <functional>
#include <string>

namespace cab::kinect {

enum class Here { None, Ready, Unsupported };

// Starts the thread, which first sees that the camera is off, the guns'
// software held until it is. Idempotent.
void start();

// The Kinect plugged in now. From any thread.
Here here();

// Whether a Kinect game has the console, from the moment its start waits for
// the Kinect until its emulator has gone: told once a frame (App::followKinect).
// As it stops being so the Kinect goes dark, whatever ended the game: the
// emulator stops the cameras itself when it is closed, and cannot when it
// crashes.
void setWanted(bool wanted);
// Wanted, the camera on and the guns' software gone.
bool readyForGame();

// WHAT THE RULE TOUCHES, kept apart from it so the self-test can stand in for
// the bus, the guns and the clock.
struct Machine {
    // The device's folder in /sys and the bus's number for it, which a replug
    // changes; empty when it is not there.
    std::function<std::string()> motor, camera;
    std::function<bool(const std::string& camera)> cameraOn;
    std::function<bool(const std::string& camera, bool on)> switchCamera;
    std::function<void(const std::string& camera)> stopStreams;   // and the projector
    std::function<bool(const std::string& motor)> lightOff;
    std::function<void(bool held)> holdGuns;
    std::function<bool()> gunsQuiet;
};

// The rule, one look of it: everything above, at `now` in milliseconds.
class Rule {
public:
    void look(const Machine& m, bool wanted, int64_t now);
    Here here() const { return here_; }
    bool ready() const { return ready_; }

private:
    Here here_ = Here::None;
    bool ready_ = false;
    bool wanted_ = false;
    bool settling_ = true;       // the guns held until the camera is off
    int64_t settlingSince_ = -1;
    std::string motor_, camera_;
    bool litUp_ = false;         // the light still to be put out
    bool on_ = false;            // the camera was on at the last look
    int64_t cameraSince_ = 0;    // since when it has been there
    int64_t onSince_ = 0;        // since when it has been on
    int64_t slimSeen_ = -1;      // when a camera with no motor was last there
    int64_t offAt_ = -1;         // when it was last switched off
    int64_t triedAt_ = -1;       // when a switch last failed
};

// --kinect-test: the rule with a made-up bus (kinect_test.cpp).
int test();

}  // namespace cab::kinect
