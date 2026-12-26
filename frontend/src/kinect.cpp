// The Kinect for Xbox 360 as a device (kinect.h).

#include "kinect.h"

#include "gunaim.h"

#include <dirent.h>
#include <fcntl.h>
#include <linux/usbdevice_fs.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include <atomic>
#include <cerrno>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <mutex>
#include <thread>
#include <vector>

namespace cab::kinect {
namespace {

// How long the camera has been on before it is switched off (NEVER QUICKLY).
constexpr int64_t kSettleMs = 3500;
// A camera switched off drops off the bus and comes back within this long, so
// it is not switched on for a game before it has passed.
constexpr int64_t kBounceMs = 8000;
// The camera on for this long before the emulator is given it: the kernel's
// driver and the sound service have opened it by then.
constexpr int64_t kSteadyMs = 1000;
// A camera with no motor beside it for this long is the slim Kinect's; and one
// gone, switched off, is still plugged in for as long as it takes to come back.
constexpr int64_t kSlimAfterMs = 3000;
constexpr int64_t kSlimGoneMs = 10000;
// The guns wait no longer than this for a camera that will not go off.
constexpr int64_t kSettlingMaxMs = 15000;
// A switch that failed is tried again this often: a device just plugged in is
// the user's only once udev has said so.
constexpr int64_t kRetryMs = 1000;

constexpr auto kLookEvery = std::chrono::milliseconds(500);

std::string firstLine(const std::string& path) {
    std::ifstream in(path);
    std::string s;
    std::getline(in, s);
    return s;
}

// A device as the rule names it: its folder in /sys, a space and its number.
std::string folderOf(const std::string& device) { return device.substr(0, device.find(' ')); }

// --- The USB device, through usbfs --------------------------------------------

// Where the bus lists its devices, or CABINETOS_KINECT's folder in its place:
// an empty one keeps a test run off a real Kinect (CONTRIBUTING.md, "Running
// and testing").
std::string usbDevices() {
    const char* env = std::getenv("CABINETOS_KINECT");
    return env && *env ? env : "/sys/bus/usb/devices";
}

std::string findDevice(const char* product) {
    std::string found;
    const std::string bus = usbDevices();
    DIR* d = ::opendir(bus.c_str());
    if (!d) return {};
    while (dirent* e = ::readdir(d)) {
        const std::string name = e->d_name;
        if (name[0] == '.' || name.find(':') != std::string::npos) continue;
        const std::string at = bus + "/" + name;
        if (firstLine(at + "/idVendor") != "045e" || firstLine(at + "/idProduct") != product)
            continue;
        found = at + " " + firstLine(at + "/devnum");
        break;
    }
    ::closedir(d);
    return found;
}

int openDevice(const std::string& device) {
    const std::string at = folderOf(device);
    char node[64];
    std::snprintf(node, sizeof node, "/dev/bus/usb/%03d/%03d",
                  std::atoi(firstLine(at + "/busnum").c_str()),
                  std::atoi(firstLine(at + "/devnum").c_str()));
    const int fd = ::open(node, O_RDWR | O_CLOEXEC);
    if (fd < 0)
        std::fprintf(stderr, "[kinect] could not open %s: %s\n", node, std::strerror(errno));
    return fd;
}

int control(int fd, uint8_t type, uint8_t request, uint16_t value, void* data, uint16_t length) {
    usbdevfs_ctrltransfer t{};
    t.bRequestType = type;
    t.bRequest = request;
    t.wValue = value;
    t.wLength = length;
    t.timeout = 500;
    t.data = data;
    return ::ioctl(fd, USBDEVFS_CONTROL, &t);
}

bool cameraIsOn(const std::string& camera) {
    return !firstLine(folderOf(camera) + "/bConfigurationValue").empty();
}

bool switchCameraTo(const std::string& camera, bool on) {
    const int fd = openDevice(camera);
    if (fd < 0) return false;
    // The kernel's driver lets go of each interface first, or the
    // configuration is refused as in use; then the reset, or off does not hold
    // (RESET FIRST, kinect.h).
    if (!on) {
        for (int i = 0; i < 2; ++i) {
            usbdevfs_ioctl let{};
            let.ifno = i;
            let.ioctl_code = USBDEVFS_DISCONNECT;
            ::ioctl(fd, USBDEVFS_IOCTL, &let);
        }
        if (::ioctl(fd, USBDEVFS_RESET) < 0)
            std::fprintf(stderr, "[kinect] the camera was not reset: %s\n", std::strerror(errno));
    }
    int config = on ? 1 : -1;
    const bool ok = ::ioctl(fd, USBDEVFS_SETCONFIGURATION, &config) >= 0;
    if (!ok)
        std::fprintf(stderr, "[kinect] could not switch the camera %s: %s\n", on ? "on" : "off",
                     std::strerror(errno));
    ::close(fd);
    return ok;
}

// THE CAMERAS AND THE PROJECTOR STOPPED, as the emulator does when it is
// closed: the depth stream's register, 6, which the projector goes with, and
// the color stream's, 5, set to 0. A command is "GM", its length in words, its
// number (3, write a register), a tag, then the register and its value, all
// little-endian; the camera answers "RB" with the same tag (libfreenect's
// protocol, as the emulator's kinect_camera.cc has it).
void stopCameraStreams(const std::string& camera) {
    const int fd = openDevice(camera);
    if (fd < 0) return;
    uint8_t in[0x200];
    // Answers a killed emulator left unread.
    for (int i = 0; i < 16 && control(fd, 0xC0, 0, 0, in, sizeof in) > 0; ++i) {}
    uint8_t tag = 0;
    for (const uint8_t reg : {uint8_t{6}, uint8_t{5}}) {
        uint8_t out[12] = {'G', 'M', 2, 0, 3, 0, ++tag, 0, reg, 0, 0, 0};
        if (control(fd, 0x40, 0, 0, out, sizeof out) < 0) {
            std::fprintf(stderr, "[kinect] the camera did not take a stop: %s\n",
                         std::strerror(errno));
            break;
        }
        for (int i = 0; i < 100; ++i) {
            const int n = control(fd, 0xC0, 0, 0, in, sizeof in);
            if (n < 0 || (n >= 8 && in[0] == 'R' && in[1] == 'B' && in[6] == tag)) break;
            ::usleep(1000);
        }
    }
    ::close(fd);
}

bool lightOffAt(const std::string& motor) {
    const int fd = openDevice(motor);
    if (fd < 0) return false;
    const bool ok = control(fd, 0x40, 0x06, 0, nullptr, 0) >= 0;
    ::close(fd);
    return ok;
}

Machine theMachine() {
    Machine m;
    m.motor = [] { return findDevice("02b0"); };
    m.camera = [] { return findDevice("02ae"); };
    m.cameraOn = cameraIsOn;
    m.switchCamera = switchCameraTo;
    m.stopStreams = stopCameraStreams;
    m.lightOff = lightOffAt;
    m.holdGuns = gunaim::setHeld;
    m.gunsQuiet = gunaim::quiet;
    return m;
}

// Never destroyed: the thread waits on them until the process has gone
// (gunaim.cpp says why).
std::mutex& gLock = *new std::mutex;
std::condition_variable& gWake = *new std::condition_variable;
bool gWanted = false;   // under gLock
std::atomic<Here> gHere{Here::None};
std::atomic<bool> gReady{false};
std::once_flag gStarted;

void run() {
    const Machine m = theMachine();
    Rule rule;
    bool was = false;
    for (;;) {
        bool wanted = false;
        {
            std::unique_lock<std::mutex> lk(gLock);
            gWake.wait_for(lk, kLookEvery, [&] { return gWanted != was; });
            wanted = gWanted;
        }
        was = wanted;
        const Here before = rule.here();
        rule.look(m, wanted,
                  std::chrono::duration_cast<std::chrono::milliseconds>(
                      std::chrono::steady_clock::now().time_since_epoch())
                      .count());
        if (rule.here() != before)
            std::fprintf(stderr, "[kinect] %s\n",
                         rule.here() == Here::Ready         ? "a Kinect is here"
                         : rule.here() == Here::Unsupported ? "a slim Kinect is here, which the "
                                                              "emulator does not drive yet"
                                                            : "no Kinect is here");
        gHere = rule.here();
        std::lock_guard<std::mutex> lk(gLock);
        gReady = gWanted && wanted && rule.ready();
    }
}

}  // namespace

void Rule::look(const Machine& m, bool wanted, int64_t now) {
    const std::string motor = m.motor(), camera = m.camera();
    if (camera != camera_) {
        cameraSince_ = now;
        on_ = false;
        triedAt_ = -1;
    }
    if (motor != motor_) litUp_ = !motor.empty();   // it blinks green from its power on
    camera_ = camera;
    motor_ = motor;

    // WHICH KINECT.
    if (!motor.empty()) {
        here_ = Here::Ready;
        slimSeen_ = -1;
    } else {
        if (!camera.empty() && now - cameraSince_ >= kSlimAfterMs) slimSeen_ = now;
        here_ = slimSeen_ >= 0 && now - slimSeen_ < kSlimGoneMs ? Here::Unsupported : Here::None;
    }

    const bool on = !camera.empty() && m.cameraOn(camera);
    if (on && !on_) onSince_ = now;
    on_ = on;
    const bool mayTry = triedAt_ < 0 || now - triedAt_ >= kRetryMs;

    // A KINECT GAME: the guns' software gone, then the camera on.
    ready_ = false;
    if (wanted) {
        if (!wanted_) std::fprintf(stderr, "[kinect] a Kinect game has the console\n");
        wanted_ = true;
        settling_ = false;
        m.holdGuns(true);
        if (!m.gunsQuiet() || camera.empty()) return;
        if (on) {
            ready_ = now - onSince_ >= kSteadyMs;
        } else if (mayTry && (offAt_ < 0 || now - offAt_ >= kBounceMs)) {
            triedAt_ = now;
            if (m.switchCamera(camera, true))
                std::fprintf(stderr, "[kinect] the camera is switched on\n");
        }
        return;
    }

    // NO KINECT GAME: dark, then the camera off, then the guns free.
    if (wanted_) {
        std::fprintf(stderr, "[kinect] the Kinect game has ended: the Kinect goes dark\n");
        wanted_ = false;
        settling_ = true;
        settlingSince_ = now;
        litUp_ = true;
        if (!camera.empty()) m.stopStreams(camera);
    }
    if (settlingSince_ < 0) settlingSince_ = now;
    if (litUp_ && !motor.empty() && m.lightOff(motor)) litUp_ = false;
    if (on && now - onSince_ >= kSettleMs && mayTry) {
        if (m.switchCamera(camera, false)) {
            offAt_ = now;
            on_ = false;
            std::fprintf(stderr, "[kinect] the camera is switched off\n");
        } else {
            triedAt_ = now;
        }
    }
    if (settling_) {
        const bool off = !on_;
        if (!off && now - settlingSince_ >= kSettlingMaxMs)
            std::fprintf(stderr, "[kinect] the camera would not go off; the light guns wait no "
                                 "longer for it\n");
        settling_ = !off && now - settlingSince_ < kSettlingMaxMs;
        m.holdGuns(settling_);
    }
}

void start() {
    std::call_once(gStarted, [] {
        gunaim::setHeld(true);   // until the first look finds the camera off
        std::thread(run).detach();
    });
}

Here here() { return gHere.load(); }

void setWanted(bool wanted) {
    std::lock_guard<std::mutex> lk(gLock);
    if (gWanted == wanted) return;
    gWanted = wanted;
    gReady = false;
    gWake.notify_one();
}

bool readyForGame() { return gReady.load(); }

}  // namespace cab::kinect
