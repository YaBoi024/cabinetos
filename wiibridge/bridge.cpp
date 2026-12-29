// SPDX-License-Identifier: GPL-2.0-or-later
//
// cabinetos-wii-bridge: a stand-in for each real Wii Remote, and for a Balance
// Board. Issue #200. This file finds each and makes its stand-in, and runs the
// loop; a Remote's rules, which a board follows too, are in remote.cpp, and
// what is the board's own in board.cpp.
//
// GPL, NOT MIT, BECAUSE IT CARRIES DOLPHIN'S EXTENSION ENCRYPTION
// (encryption.cpp), and it is its own program for that reason: the console
// app stays MIT and only starts it.
//
// WHY IT EXISTS (measured on the A9, 2026-10-02/03, MMagTech's TechKen copies):
//   * A copy's Nunchuk drops off whenever a 16-byte encryption key is written
//     to it (0xA40040..4F), which every Wii game does when it sets a Nunchuk
//     up. Plain (unencrypted) it is stable. The game then sets it up again,
//     about twice a second, forever. Dolphin passes the game's commands to a
//     real Remote unchanged, so the game never gets a Nunchuk.
//   * The copies report Samsung's id (04E8:7021), so Cemu, which looks only for
//     Nintendo's 057E:0306/0330, cannot see them at all.
//
// WHAT IT DOES: for each real Remote it creates a stand-in through /dev/uhid,
// named as the Remote is, with Nintendo's id, and passes every report both
// ways, except the Nunchuk's encryption: 0xAA to 0xA400F0 and the key are
// answered here and never reach the Remote, which stays plain, and while the
// game has encryption on, extension bytes going to the game (data reports
// and register reads) are encrypted with the game's own key, as Dolphin's
// emulated Remote does. Nothing in Dolphin, Cemu, BlueZ or the kernel changes.
// A stand-in lasts as long as the bridge: a Remote that goes off and comes back
// is joined to the same one (see detach, in remote.cpp).
//
// NINTENDO'S OWN REMOTES (#548): Linux's own Wii Remote driver takes them as
// well, and resets the report mode and the rumble behind the game; the bridge
// puts them back (see putBack, in remote.cpp). Their MotionPlus it cannot keep
// on: only the TechKens are supported (MMagTech, 2026-10-22; PROJECT.md
// question 35).
//
// MIIS ON A REMOTE (#275) are kept on the console, not on the Remote: the
// Remote's memory where a Wii keeps them is answered from one file per player
// light. See miiRead, in mii.cpp.
//
// THE REAL REMOTE IS KEPT FROM EVERYONE ELSE by a udev rule
// (99-cabinetos-wii-remote.rules: cabinet owns its hidraw node, mode 0000);
// this program makes it readable for the moment it opens it, then closes it
// again, so Dolphin and Cemu see only the stand-in.

#include "bridge.h"

#include <linux/hidraw.h>
#include <linux/input.h>
#include <linux/uhid.h>

#include <dirent.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <sys/file.h>
#include <sys/ioctl.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <cerrno>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

namespace wiibridge {
namespace {

constexpr const char* kPhys = "cabinetos-wii-bridge";

constexpr const char* kPrefix = "Nintendo RVL-CNT";
constexpr unsigned kNintendo = 0x057e;
constexpr unsigned kWiiRemote = 0x0306;

volatile sig_atomic_t gStop = 0;

std::string readFile(const std::string& path) {
    std::ifstream in(path);
    std::stringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

std::string field(const std::string& uevent, const char* key) {
    const std::string want = std::string(key) + "=";
    std::istringstream in(uevent);
    std::string line;
    while (std::getline(in, line))
        if (line.rfind(want, 0) == 0) return line.substr(want.size());
    return {};
}

std::vector<std::unique_ptr<Remote>> gRemotes;

}  // namespace

// toReal, toGame and ackToGame are the other files' too (bridge.h).
void toReal(Remote& r, const uint8_t* d, size_t n) {
    if (::write(r.real, d, n) < 0 && errno != EAGAIN)
        std::fprintf(stderr, "[wiibridge] write to %s: %s\n", r.node.c_str(), std::strerror(errno));
}

void toGame(Remote& r, const uint8_t* d, size_t n) {
    uhid_event ev{};
    ev.type = UHID_INPUT2;
    ev.u.input2.size = static_cast<__u16>(n);
    std::memcpy(ev.u.input2.data, d, n);
    if (::write(r.uhid, &ev, sizeof ev) < 0)
        std::fprintf(stderr, "[wiibridge] input to stand-in: %s\n", std::strerror(errno));
}

void ackToGame(Remote& r, uint8_t reportId) {
    const uint8_t ack[5] = {0x22, r.btn1, r.btn2, reportId, 0x00};
    toGame(r, ack, sizeof ack);
}

// A Remote's own reports come over Bluetooth about a millisecond apart.
constexpr auto kAnswerGap = std::chrono::milliseconds(1);

void sendAnswer(Remote& r) {
    Paced& p = r.answers;
    if (p.left.empty() || std::chrono::steady_clock::now() < p.due) return;
    const std::vector<uint8_t> rep = std::move(p.left.front());
    p.left.pop_front();
    toGame(r, rep.data(), rep.size());
    p.due = std::chrono::steady_clock::now() + kAnswerGap;
}

namespace {

void drop(Remote& r) {
    if (r.uhid >= 0) {
        uhid_event ev{};
        ev.type = UHID_DESTROY;
        (void)::write(r.uhid, &ev, sizeof ev);
        ::close(r.uhid);
    }
    if (r.real >= 0) ::close(r.real);
    std::fprintf(stderr, "[wiibridge] %s gone\n", r.uniq.c_str());
}

// Open a real Remote's node. If the udev rule has hidden it (ours, mode 0000),
// open it for the moment it takes, then hide it again.
int openReal(const std::string& path) {
    int fd = ::open(path.c_str(), O_RDWR | O_NONBLOCK | O_CLOEXEC);
    if (fd >= 0) return fd;
    struct stat st {};
    if (errno == EACCES && ::stat(path.c_str(), &st) == 0 && st.st_uid == ::getuid()) {
        ::chmod(path.c_str(), 0600);
        fd = ::open(path.c_str(), O_RDWR | O_NONBLOCK | O_CLOEXEC);
        ::chmod(path.c_str(), 0000);
    }
    return fd;
}

void adopt(const std::string& node, const std::string& uevent) {
    const std::string uniq = field(uevent, "HID_UNIQ");
    // Which kernel driver has it: "wiimote" (hid-wiimote) for Nintendo's own
    // ids, see putBack.
    const bool linuxDriver = field(uevent, "DRIVER") == "wiimote";
    for (auto& old : gRemotes) {
        if (old->real < 0 && strcasecmp(old->uniq.c_str(), uniq.c_str()) == 0) {
            const int fd = openReal("/dev/" + node);
            if (fd < 0) {
                std::fprintf(stderr, "[wiibridge] cannot open /dev/%s: %s\n", node.c_str(),
                             std::strerror(errno));
                return;
            }
            old->linuxDriver = linuxDriver;
            reattach(*old, node, fd);
            return;
        }
    }
    auto r = std::make_unique<Remote>();
    r->node = node;
    r->name = field(uevent, "HID_NAME");
    r->board = isBoardName(r->name);
    r->uniq = uniq;
    r->linuxDriver = linuxDriver;
    const std::string path = "/dev/" + node;
    r->real = openReal(path);
    if (r->real < 0) {
        std::fprintf(stderr, "[wiibridge] cannot open %s: %s\n", path.c_str(), std::strerror(errno));
        return;
    }
    int size = 0;
    hidraw_report_descriptor rd{};
    if (::ioctl(r->real, HIDIOCGRDESCSIZE, &size) < 0 || size <= 0 ||
        size > HID_MAX_DESCRIPTOR_SIZE) {
        std::fprintf(stderr, "[wiibridge] no report descriptor on %s\n", path.c_str());
        ::close(r->real);
        return;
    }
    rd.size = static_cast<__u32>(size);
    if (::ioctl(r->real, HIDIOCGRDESC, &rd) < 0) {
        std::fprintf(stderr, "[wiibridge] report descriptor read failed on %s\n", path.c_str());
        ::close(r->real);
        return;
    }
    r->uhid = ::open("/dev/uhid", O_RDWR | O_NONBLOCK | O_CLOEXEC);
    if (r->uhid < 0) {
        std::fprintf(stderr, "[wiibridge] cannot open /dev/uhid: %s\n", std::strerror(errno));
        ::close(r->real);
        return;
    }
    uhid_event ev{};
    ev.type = UHID_CREATE2;
    std::snprintf(reinterpret_cast<char*>(ev.u.create2.name), sizeof ev.u.create2.name, "%s",
                  r->name.c_str());
    std::snprintf(reinterpret_cast<char*>(ev.u.create2.phys), sizeof ev.u.create2.phys, "%s", kPhys);
    std::snprintf(reinterpret_cast<char*>(ev.u.create2.uniq), sizeof ev.u.create2.uniq, "%s",
                  r->uniq.c_str());
    // USB, not Bluetooth: the kernel's Wii Remote driver binds Bluetooth
    // devices with this id and would start driving the stand-in itself.
    ev.u.create2.bus = BUS_USB;
    ev.u.create2.vendor = kNintendo;
    const unsigned product = r->board ? kBoardStandIn : kWiiRemote;
    ev.u.create2.product = product;
    ev.u.create2.rd_size = static_cast<__u16>(rd.size);
    std::memcpy(ev.u.create2.rd_data, rd.value, rd.size);
    if (::write(r->uhid, &ev, sizeof ev) < 0) {
        std::fprintf(stderr, "[wiibridge] stand-in not created: %s\n", std::strerror(errno));
        ::close(r->uhid);
        ::close(r->real);
        return;
    }
    std::fprintf(stderr, "[wiibridge] %s on %s: stand-in created as %04x:%04x \"%s\"%s\n",
                 r->uniq.c_str(), node.c_str(), kNintendo, product, r->name.c_str(),
                 r->linuxDriver ? "; Linux's Wii Remote driver has it too" : "");
    if (r->board) lightBoard(*r);
    gRemotes.push_back(std::move(r));
}

void rescan() {
    DIR* dir = ::opendir("/sys/class/hidraw");
    if (!dir) return;
    while (dirent* e = ::readdir(dir)) {
        const std::string node = e->d_name;
        if (node.rfind("hidraw", 0) != 0) continue;
        bool have = false;
        for (const auto& r : gRemotes) have = have || r->node == node;
        if (have) continue;
        const std::string uevent = readFile("/sys/class/hidraw/" + node + "/device/uevent");
        const std::string name = field(uevent, "HID_NAME");
        if (name.rfind(kPrefix, 0) != 0 && !isBoardName(name)) continue;
        if (gHoldBoards && isBoardName(name)) continue;                  // a game is starting: board.cpp
        if (field(uevent, "HID_PHYS") == kPhys) continue;                // one of ours
        if (field(uevent, "HID_ID").rfind("0005:", 0) != 0) continue;    // Bluetooth only
        adopt(node, uevent);
    }
    ::closedir(dir);
}

// A REMOTE WITH PACED REPORTS GOING OUT IS HELD, both ways, until the last
// one's gap is over: the game's commands to it and its reports to the game
// wait in the kernel, as they did when the bridge slept between them, so
// nothing lands between two of them or overtakes one. Only the other Remotes
// go on (#480).
bool held(const Remote& r) { return r.replaying || r.answers.busy(); }

// How long poll may wait: until the next paced report is due, or a held
// Remote's gap is over, and never more than 100 ms. To the nanosecond
// (ppoll): whole milliseconds made the gaps up to one longer.
timespec pollWait() {
    const auto now = std::chrono::steady_clock::now();
    std::chrono::nanoseconds wait = std::chrono::milliseconds(100);
    for (const auto& r : gRemotes) {
        if (r->replaying) wait = std::min(wait, std::chrono::nanoseconds(r->replay.due - now));
        if (r->answers.busy()) wait = std::min(wait, std::chrono::nanoseconds(r->answers.due - now));
        if (r->putBackAt != std::chrono::steady_clock::time_point{})
            wait = std::min(wait, std::chrono::nanoseconds(r->putBackAt - now));
    }
    const long long ns = std::max<long long>(wait.count(), 0);
    return {static_cast<time_t>(ns / 1000000000), static_cast<long>(ns % 1000000000)};
}

// ONE PASS OF THE LOOP: wait for a report either way or for a paced one to be
// due, then move what came for every Remote, and its next paced report.
void pass() {
    std::vector<pollfd> fds;
    for (const auto& r : gRemotes) {
        const bool h = held(*r);
        fds.push_back({h ? -1 : r->real, POLLIN, 0});   // -1 while it is off or held: poll skips it
        fds.push_back({h ? -1 : r->uhid, POLLIN, 0});
    }
    const timespec wait = pollWait();
    ::ppoll(fds.data(), fds.size(), &wait, nullptr);
    for (size_t i = 0; i < gRemotes.size();) {
        Remote& r = *gRemotes[i];
        bool gone = false;
        uint8_t buf[64];
        while (r.real >= 0 && !held(r)) {
            const ssize_t n = ::read(r.real, buf, sizeof buf);
            if (n > 0) {
                fromReal(r, buf, static_cast<size_t>(n));
                continue;
            }
            if (n < 0 && errno != EAGAIN && errno != EINTR) gone = true;
            break;
        }
        // A Mii read holds it from the next command on (miiRead).
        while (!held(r)) {
            uhid_event ev{};
            const ssize_t n = ::read(r.uhid, &ev, sizeof ev);
            if (n <= 0) break;
            switch (ev.type) {
                case UHID_OUTPUT:
                    fromGame(r, ev.u.output.data, ev.u.output.size);
                    break;
                case UHID_GET_REPORT: {
                    uhid_event rep{};
                    rep.type = UHID_GET_REPORT_REPLY;
                    rep.u.get_report_reply.id = ev.u.get_report.id;
                    rep.u.get_report_reply.err = EIO;
                    (void)::write(r.uhid, &rep, sizeof rep);
                    break;
                }
                case UHID_SET_REPORT: {
                    fromGame(r, ev.u.set_report.data, ev.u.set_report.size);
                    uhid_event rep{};
                    rep.type = UHID_SET_REPORT_REPLY;
                    rep.u.set_report_reply.id = ev.u.set_report.id;
                    rep.u.set_report_reply.err = 0;
                    (void)::write(r.uhid, &rep, sizeof rep);
                    break;
                }
                case UHID_OPEN:
                    r.open = true;
                    boardOpened(r);
                    break;
                case UHID_CLOSE:
                    r.open = false;
                    break;
                default:
                    break;   // START, STOP: nothing to do
            }
        }
        if (!held(r)) {
            checkDropped(r);
            settleAnswers(r);
        }
        if (r.real >= 0 && (gone || ::access(("/dev/" + r.node).c_str(), F_OK) != 0)) detach(r);
        if (boardLetsGo(r)) {
            drop(r);
            gRemotes.erase(gRemotes.begin() + static_cast<std::ptrdiff_t>(i));
            continue;
        }
        replayNext(r);
        sendAnswer(r);
        putBack(r);
        offerBoard(r);
        ++i;
    }
}

}  // namespace
}  // namespace wiibridge

// main is outside the bridge's namespace and names what it needs from it.
using namespace wiibridge;

int main(int argc, char** argv) {
    if (argc > 1) gMiiDir = argv[1];
    // ONE BRIDGE: a second would give every Remote two stand-ins.
    const char* rt = std::getenv("XDG_RUNTIME_DIR");
    const std::string lock = std::string(rt && *rt ? rt : "/tmp") + "/cabinetos-wii-bridge.lock";
    const int lockFd = ::open(lock.c_str(), O_RDWR | O_CREAT | O_CLOEXEC, 0600);
    if (lockFd < 0 || ::flock(lockFd, LOCK_EX | LOCK_NB) != 0) {
        std::fprintf(stderr, "[wiibridge] already running; leaving it to that one\n");
        return 0;
    }
    ::signal(SIGTERM, [](int) { gStop = 1; });
    ::signal(SIGINT, [](int) { gStop = 1; });
    ::signal(SIGUSR1, [](int) { gHoldBoards = 1; });
    ::signal(SIGUSR2, [](int) { gHoldBoards = 0; });
    ::signal(SIGPIPE, SIG_IGN);
    ::signal(SIGCHLD, SIG_IGN);   // bluetoothctl, reaped by the kernel
    std::fprintf(stderr, "[wiibridge] started\n");
    auto lastScan = std::chrono::steady_clock::time_point{};
    while (!gStop) {
        if (std::chrono::steady_clock::now() - lastScan > std::chrono::milliseconds(500)) {
            rescan();
            lastScan = std::chrono::steady_clock::now();
        }
        if (gRemotes.empty()) {
            ::usleep(250000);
            continue;
        }
        pass();
    }
    for (auto& r : gRemotes) drop(*r);
    return 0;
}
