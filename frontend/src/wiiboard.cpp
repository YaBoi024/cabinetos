#include "wiiboard.h"

#include <strings.h>

#include <cstdio>
#include <mutex>
#include <utility>

namespace wiiboard {
namespace {

constexpr auto kIdleOff = std::chrono::minutes(5);
constexpr uint64_t kWaitFrames = 600;   // 10 s at 60 a second, 12 at 50

struct On {
    std::string address;
    std::chrono::steady_clock::time_point since;
    bool switchedOff = false;
};

std::mutex gLock;
std::vector<wiiremote::Paired> gPaired;
std::vector<On> gOn;

bool same(const std::string& a, const std::string& b) { return strcasecmp(a.c_str(), b.c_str()) == 0; }

}  // namespace

bool isName(const std::string& name) { return name.rfind("Nintendo RVL-WBC", 0) == 0; }

void setPaired(std::vector<wiiremote::Paired> boards) {
    std::lock_guard<std::mutex> lk(gLock);
    if (boards.size() != gPaired.size())
        std::fprintf(stderr, "[wiiboard] %zu Balance Board(s) paired\n", boards.size());
    gPaired = std::move(boards);
}

std::vector<wiiremote::Paired> known() {
    std::lock_guard<std::mutex> lk(gLock);
    std::vector<wiiremote::Paired> out = gPaired;
    for (wiiremote::Paired& p : out)
        for (const On& b : gOn) p.connected = p.connected || same(b.address, p.address);
    return out;
}

bool anyPaired() {
    std::lock_guard<std::mutex> lk(gLock);
    return !gPaired.empty();
}

std::vector<std::string> follow(const std::vector<std::string>& on, bool wiiGame,
                                std::chrono::steady_clock::time_point now) {
    std::lock_guard<std::mutex> lk(gLock);
    std::erase_if(gOn, [&](const On& b) {
        for (const std::string& a : on)
            if (same(a, b.address)) return false;
        std::fprintf(stderr, "[wiiboard] %s went off\n", b.address.c_str());
        return true;
    });
    for (const std::string& a : on) {
        bool have = false;
        for (const On& b : gOn) have = have || same(a, b.address);
        if (have) continue;
        std::fprintf(stderr, "[wiiboard] %s is on\n", a.c_str());
        gOn.push_back({a, now});
    }
    std::vector<std::string> off;
    for (On& b : gOn) {
        if (wiiGame) {
            b.since = now;
            b.switchedOff = false;
        } else if (!b.switchedOff && now - b.since >= kIdleOff) {
            b.switchedOff = true;
            std::fprintf(stderr, "[wiiboard] %s on for 5 minutes with no Wii game; switching it off\n",
                         b.address.c_str());
            off.push_back(b.address);
        }
    }
    return off;
}

bool stillWaits(bool playing, uint64_t framesRun) { return playing && framesRun < kWaitFrames; }

}  // namespace wiiboard
