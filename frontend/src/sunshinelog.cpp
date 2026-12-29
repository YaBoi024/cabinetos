// Sunshine's log, read as it grows (sunshinelog.h): how many devices are
// streaming, from the lines the pinned Sunshine writes (remoteplay.h names
// them). Moved out of remoteplay.cpp in the restructure (#398).

#include "sunshinelog.h"

#include <sys/stat.h>

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>

#include "remoteplay.h"

namespace remoteplay {
namespace {

constexpr const char* kLogFile = "/var/lib/cabinetos/remoteplay/.config/sunshine/sunshine.log";

// Where readLog reads: kLogFile, or test()'s made-up log.
const char* gLogFile = kLogFile;

// HOW MANY DEVICES ARE CONNECTED, not whether one is. Sunshine streams to
// several at once, each in a session of its own (at the pin, nvhttp.cpp's
// launch and resume set the screen up only for the first, and rtsp.cpp has
// no cap), and players.cpp seats each device's controllers as it comes. With
// one on/off, the first of three devices to leave ended the stream for all:
// the room's seats took over, and the other two lost their controllers until
// somebody joined again.
std::atomic<int> gDevices{0};

// THE LOG AS IT GROWS. Sunshine starts a new file each time it starts (the
// old one becomes sunshine.log.1), so a file that is a different one, or
// shorter than what was read, is read from its start.
struct Tail {
    ino_t inode = 0;
    off_t at = 0;
} gTail;

// WHAT ONE LINE DOES TO THE COUNT, read in Sunshine's source at the pin
// (stream.cpp, control_server_t::iterate and controlBroadcastThread).
// A device's session writes "CLIENT CONNECTED" once, when its controls
// connect; nothing on the line says which device. The session then ends
// with one of two lines, never both: "CLIENT DISCONNECTED" when the device
// leaves or the network layer gives up on it (ENet, about 5 s after a device
// drops off the Wi-Fi), or "<address>: Ping Timeout" when Sunshine's own 10 s
// comes first, which it does on a round trip over about 300 ms. A device that
// drops and comes back within those seconds is a new session, so its
// "CLIENT CONNECTED" comes before the old session's end: counted per session,
// the count is right on both sides of it.
// ": Ping Timeout" is matched with its colon, so "Initial Ping Timeout", a
// different line, is not.
// SUNSHINE'S OWN COUNT IS A CEILING. Each new session writes "New streaming
// session started [active sessions: N]", N counting itself and every session
// Sunshine still holds (rtsp.cpp, insert; its loop drops stopped ones every
// half second, each after its ending above was written). So the others are
// at most N - 1, and the count is cut to that. It is what catches a session
// Sunshine stops on an error of its own ("Initial Ping Timeout", "Failed to
// verify tag"), which writes neither ending: counted too high until the next
// device joins, rather than until the session ends for everyone (below),
// which kept the TV's controllers set aside in #304.
// ONE WAY IT GOES WRONG, rare. A session whose controls never connect
// (Moonlight failing to start) times out with no "CLIENT CONNECTED" first,
// and takes one device away that is still there.
// A SESSION ENDED FOR EVERYONE sets the count to nothing. Closed at
// Sunshine's end (the console's screen going out, #294: POST
// /api/apps/close), every stream ends with "Process terminated" and no
// "CLIENT DISCONNECTED". Missed, the console still counted the phone as
// there, so the phone joining again was no change: no press counted, and it
// streamed the console's black layer (A9, 2026-10-09 06:31).
// AND "Executing Undo Cmd", the session's end step, which Sunshine runs
// whenever the app ends, however that happens. The console's idle closed one
// at 19:38:57 the same day, Sunshine wrote the Undo line and neither of the
// other two, and the console counted a phone for an hour after it had gone:
// the TV's controllers stayed set aside (#304).
int afterLine(int devices, const std::string& line) {
    constexpr const char* kStarted = "New streaming session started [active sessions: ";
    if (const size_t at = line.find(kStarted); at != std::string::npos) {
        const int others = std::atoi(line.c_str() + at + std::strlen(kStarted)) - 1;
        return others < 0 ? 0 : std::min(devices, others);
    }
    if (line.find("CLIENT CONNECTED") != std::string::npos) return devices + 1;
    if (line.find("CLIENT DISCONNECTED") != std::string::npos ||
        line.find(": Ping Timeout") != std::string::npos)
        return devices > 0 ? devices - 1 : 0;
    if (line.find("Process terminated") != std::string::npos ||
        line.find("Executing Undo Cmd") != std::string::npos)
        return 0;
    return devices;
}

void say(int was, int now) {
    if (now == 0)
        std::fprintf(stderr, "[remoteplay] the stream ended\n");
    else if (was == 0)
        std::fprintf(stderr, "[remoteplay] a device is streaming (%d)\n", now);
    else if (now > was)
        std::fprintf(stderr, "[remoteplay] a device joined, %d streaming\n", now);
    else
        std::fprintf(stderr, "[remoteplay] a device left, %d still streaming\n", now);
}

}  // namespace

void readLog() {
    struct stat st{};
    if (::stat(gLogFile, &st) != 0) {
        gDevices = 0;
        return;
    }
    if (st.st_ino != gTail.inode || st.st_size < gTail.at) {
        // A NEW FILE IS A NEW SUNSHINE, and a new Sunshine has nobody
        // streaming: the last one may have been stopped mid-stream, without
        // writing "CLIENT DISCONNECTED".
        if (gTail.inode != 0 && gDevices > 0) {
            gDevices = 0;
            std::fprintf(stderr, "[remoteplay] the stream ended (Sunshine started again)\n");
        }
        gTail = {st.st_ino, 0};
    }
    if (st.st_size == gTail.at) return;
    std::ifstream f(gLogFile);
    f.seekg(gTail.at);
    std::string line;
    int devices = gDevices;
    while (std::getline(f, line)) {
        if (f.eof()) break;   // a line still being written is read next time
        gTail.at += static_cast<off_t>(line.size()) + 1;
        const int was = devices;
        devices = afterLine(devices, line);
        if (devices != was) say(was, devices);
    }
    gDevices = devices;
}

void startReadingLog(bool fresh) {
    // Fresh: what the log holds now was written before this Sunshine
    // could have taken a device, so it is skipped, whichever Sunshine's
    // file it is; a newer file is read from its start (readLog).
    if (fresh) {
        struct stat st{};
        gTail = ::stat(gLogFile, &st) == 0 ? Tail{st.st_ino, st.st_size} : Tail{};
        gDevices = 0;
    }
}

void stopReadingLog() {
    gDevices = 0;
    gTail = {};
}

bool streaming() { return gDevices > 0; }

// ---- --sunshine-log-test -----------------------------------------------------

int logTest() {
    int failures = 0;
    auto check = [&](bool ok, const std::string& what) {
        std::printf("  %s  %s\n", ok ? "ok  " : "FAIL", what.c_str());
        if (!ok) ++failures;
    };
    char tmpl[] = "/tmp/cabinetos-sunshinelog-XXXXXX";
    const char* root = ::mkdtemp(tmpl);
    check(root != nullptr, "a scratch folder");
    if (!root) return 1;
    const std::string path = std::string(root) + "/sunshine.log";
    gLogFile = path.c_str();
    auto put = [&](const std::string& text) { std::ofstream(path, std::ios::app) << text; };
    // Lines as the pinned Sunshine writes them (the A9's log, 2026-12-18).
    auto line = [&](const std::string& what) { put("[2026-12-18 22:29:55.644]: Info: " + what + "\n"); };
    auto now = [&](int want, const std::string& what) {
        readLog();
        check(gDevices == want && streaming() == (want > 0),
              what + ": " + std::to_string(want) + (want == 1 ? " device" : " devices") +
                  (gDevices == want ? "" : " (read " + std::to_string(gDevices.load()) + ")"));
    };
    const std::string joins = "CLIENT CONNECTED", leaves = "CLIENT DISCONNECTED";

    // THE LAST SUNSHINE'S LINES are skipped on a fresh start.
    line("New streaming session started [active sessions: 1]");
    line(joins);
    startReadingLog(true);
    now(0, "a fresh start skips what the log already holds");

    // FOUR DEVICES, joining one by one and leaving in another order.
    for (int i = 1; i <= 4; ++i) {
        line("New streaming session started [active sessions: " + std::to_string(i) + "]");
        line(joins);
        now(i, "device " + std::to_string(i) + " joins");
    }
    line(leaves);
    now(3, "the second leaves while three stay");
    line("192.168.77.20: Ping Timeout");   // selftests.cpp's made-up address
    now(2, "the fourth drops off the Wi-Fi past Sunshine's 10 s (Ping Timeout)");
    line(leaves);
    now(1, "the third leaves");
    line(leaves);
    now(0, "the last leaves");

    // JOINS AND LEAVES MIXED, several in one read.
    line(joins);
    line(joins);
    line(leaves);
    line(joins);
    now(2, "two join, one leaves, one more joins, all in one read");
    line(joins);
    line(joins);
    now(4, "two more join");
    line(leaves);
    line(leaves);
    line(leaves);
    now(1, "three leave together, one stays");

    // A DROP AND A REJOIN inside ENet's 5 s: the new session's join comes
    // before the old session's end.
    line(joins);
    now(2, "a device that dropped joins again before its old session ends");
    line(leaves);
    now(1, "then its old session ends, and it still counts once");
    put("[2026-12-18 22:30:01.020]: Error: Initial Ping Timeout\n");
    now(1, "an Initial Ping Timeout is not a device leaving");

    // A DEVICE THAT VANISHES (Moonlight closed without quitting, the phone
    // off, the Wi-Fi gone): ENet gives up on it about 5 s later and Sunshine
    // writes "CLIENT DISCONNECTED", as for a device that leaves.
    line(joins);
    now(2, "a second device joins");
    line(leaves);
    now(1, "it vanishes, and ENet's leave line comes 5 s later");
    // A SESSION SUNSHINE STOPS ON AN ERROR writes no ending: counted too high
    // only until the next device joins.
    line(joins);
    now(2, "a device joins");
    put("[2026-12-18 22:31:40.020]: Error: Initial Ping Timeout\n");
    now(2, "Sunshine stops its session on an error, with no leave line");
    line("New streaming session started [active sessions: 2]");
    now(1, "the next session's own count leaves one other");
    line(joins);
    now(2, "and its join makes two");
    line("New streaming session started [active sessions: 3]");
    now(2, "a new session whose controls never connect changes nothing");
    line(leaves);
    now(1, "a device leaves");

    // NEVER BELOW NOTHING.
    line(leaves);
    line(leaves);
    now(0, "a leave with nobody there stays at none");
    line(joins);
    now(1, "and the next join is one");

    // A SESSION ENDED FOR EVERYONE.
    line(joins);
    line(joins);
    line("Process terminated");
    now(0, "Process terminated with three streaming ends all three");
    line(joins);
    line(joins);
    line("Executing Undo Cmd: [/usr/libexec/cabinetos-remoteplay ended]");
    now(0, "Executing Undo Cmd with two streaming ends both, as the console's idle close writes it");

    // A LINE STILL BEING WRITTEN is read once it is whole.
    line(joins);
    put("[2026-12-18 22:31:02.100]: Info: CLIENT DISCONNEC");
    now(1, "half a leave is not read yet");
    put("TED\n");
    now(0, "the whole leave is");

    // A NEW SUNSHINE, a new file: nobody is streaming, and the new file is
    // read from its start.
    line(joins);
    line(joins);
    now(2, "two stream");
    std::filesystem::rename(path, path + ".1");
    line("Sunshine version: v2026.1.0");
    now(0, "a new Sunshine's log ends both");
    line(joins);
    now(1, "and its first join is read from the new file's start");

    std::filesystem::remove(path);
    now(0, "with no log, nobody streams");
    gLogFile = kLogFile;
    stopReadingLog();
    std::filesystem::remove_all(root);
    std::printf("%s\n", failures ? "sunshine log: FAILED" : "sunshine log: all passed");
    return failures ? 1 : 0;
}

}  // namespace remoteplay
