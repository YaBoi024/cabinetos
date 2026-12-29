#include "players.h"

#include "battery.h"
#include "dancemat.h"
#include "fightstick.h"
#include "guitar.h"
#include "lightgun.h"
#include "wiiremote.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <mutex>

namespace players {

// ---- The rules --------------------------------------------------------------

int Seats::seatOf(uint32_t id) const {
    if (id == 0) return -1;
    for (size_t i = 0; i < seats_.size(); ++i)
        if (seats_[i].id == id) return static_cast<int>(i);
    return -1;
}

int Seats::playerOf(uint32_t id) const {
    if (!friend_) return seatOf(id);
    if (id == friend_) return 1;
    return seatOf(id) == 0 ? 0 : -1;
}

uint32_t Seats::idOf(int player) const {
    if (friend_) {
        if (player == 1) return friend_;
        if (player != 0) return 0;
    }
    if (player < 0 || player >= static_cast<int>(seats_.size())) return 0;
    return seats_[player].id;
}

int Seats::add(uint32_t id, const std::string& key) {
    if (id == 0) return -1;
    if (const int p = seatOf(id); p >= 0) return p;
    // A pad coming back to the game it left takes its own number back. Known
    // by its key, never by position: two people's pads can both be away.
    if (!key.empty())
        for (size_t i = 0; i < seats_.size(); ++i)
            if (seats_[i].id == 0 && seats_[i].key == key) {
                seats_[i].id = id;
                return static_cast<int>(i);
            }
    if (seats_.size() < static_cast<size_t>(max_)) {
        seats_.push_back({id, key});
        return static_cast<int>(seats_.size()) - 1;
    }
    // Every seat taken and one held for a pad that has not come back: a
    // fifth pad takes it rather than being left out of the game.
    for (size_t i = 0; i < seats_.size(); ++i)
        if (seats_[i].id == 0) {
            seats_[i] = {id, key};
            return static_cast<int>(i);
        }
    return -1;
}

void Seats::remove(uint32_t id) {
    const int p = playerOf(id);
    if (p < 0) return;
    if (!inGame_) {
        seats_.erase(seats_.begin() + p);
        return;
    }
    seats_[p].id = 0;
    const bool anyOn = std::any_of(seats_.begin(), seats_.end(),
                                   [](const Seat& s) { return s.id != 0; });
    if (!anyOn) seats_.clear();
}

void Seats::closeUp() {
    seats_.erase(std::remove_if(seats_.begin(), seats_.end(),
                                [](const Seat& s) { return s.id == 0; }),
                 seats_.end());
}

void Seats::setInGame(bool on) {
    if (on && !inGame_)
        for (Seat& s : seats_) s.used = false;
    inGame_ = on;
    if (on) return;
    closeUp();
    // THE NUMBERS AS THEY WERE before the game's start, by each pad's place
    // then; a pad that came during the game after them, in its order.
    if (before_.empty()) return;
    auto rank = [&](const Seat& s) {
        for (size_t i = 0; i < before_.size(); ++i)
            if (s.id == before_[i].id || (!s.key.empty() && s.key == before_[i].key)) return i;
        return before_.size();
    };
    std::stable_sort(seats_.begin(), seats_.end(),
                     [&](const Seat& a, const Seat& b) { return rank(a) < rank(b); });
    before_.clear();
}

bool Seats::startedBy(uint32_t starter, const std::function<bool(uint32_t)>& isGuitar) {
    const int first = seatOf(starter);
    if (first < 0) return false;
    std::vector<Seat> order;
    if (isGuitar(starter)) {
        order.push_back(seats_[static_cast<size_t>(first)]);
        for (int pass = 0; pass < 2; ++pass)
            for (size_t i = 0; i < seats_.size(); ++i) {
                const Seat& s = seats_[i];
                const bool guitar = s.id != 0 && isGuitar(s.id);
                if (static_cast<int>(i) != first && guitar == (pass == 0)) order.push_back(s);
            }
    } else {
        order = seats_;
        std::swap(order[0], order[static_cast<size_t>(first)]);
    }
    const bool moved = !std::equal(order.begin(), order.end(), seats_.begin(),
                                   [](const Seat& a, const Seat& b) { return a.id == b.id; });
    if (!moved) return false;
    if (before_.empty()) before_ = seats_;
    seats_ = std::move(order);
    return true;
}

void Seats::use(uint32_t id) {
    if (const int s = seatOf(id); s >= 0) seats_[s].used = true;
}

bool Seats::used(uint32_t id) const {
    const int s = seatOf(id);
    return s >= 0 && seats_[s].used;
}

bool Seats::swap(int a, int b) {
    if (inGame_) return false;
    const int n = static_cast<int>(seats_.size());
    if (a < 0 || b < 0 || a >= n || b >= n) return false;
    if (seats_[a].id == 0 || seats_[b].id == 0) return false;
    std::swap(seats_[a], seats_[b]);
    return true;
}

// ---- The console's pads -----------------------------------------------------

namespace {

Seats gSeats;     // the console's own pads
Seats gRemote;    // pads that came through a stream (setStreaming)
std::atomic<bool> gStreaming{false};   // read by setAside, on that thread too
std::map<SDL_JoystickID, bool> gIsRemote;
// gIsRemote IS READ ON ANOTHER THREAD (#483, EMU-11): SDL runs the event
// filter, and so setAside, on the thread that pushes the event, which for
// a Wii Remote is its reader. Held only around the map, never an SDL call.
std::mutex gIsRemoteLock;
std::map<SDL_JoystickID, SDL_Gamepad*> gOpen;
std::map<SDL_JoystickID, std::string> gDir;   // its HID device, for its battery
std::map<SDL_JoystickID, const fightstick::Stick*> gStick;   // the open fight sticks
std::map<SDL_JoystickID, const ::guitar::Layout*> gGuitar;   // the open guitars
std::map<SDL_JoystickID, ::dancemat::Mat> gMat;               // the open dance mats
std::atomic<SDL_JoystickID> gFriend{0};   // LinkUp's, read by setAside on that thread too
// FORK (iOS): the phone's on-screen buttons, made by the platform as a virtual gamepad called
// "On-screen buttons". They take no seat: they are player one's extra hand (onScreen()).
SDL_JoystickID gTouch = 0;
bool isOnScreenPad(SDL_JoystickID id) {
    const char* n = SDL_GetJoystickNameForID(id);
    return SDL_IsJoystickVirtual(id) && n && std::strcmp(n, "On-screen buttons") == 0;
}
bool gHoldTwo = false;                    // a friend has left, and the game they left runs on

// The seats a game hears now.
Seats& active() { return gStreaming ? gRemote : gSeats; }
int gGeneration = 0;

// WHAT A PAD IS, ACROSS A RECONNECT. The joystick id is new every time a pad
// connects, so it cannot say "this is the pad that was player one". The
// serial can: over Bluetooth it is the pad's own address. The device path is
// the fallback for a pad with no serial, which holds for a wired pad put back
// in the same socket.
std::string addressOf(SDL_Gamepad* gp);

std::string keyOf(SDL_Gamepad* gp) {
    if (std::string a = addressOf(gp); !a.empty()) return "bt:" + a;
    if (const char* s = SDL_GetGamepadSerial(gp); s && *s) return std::string("serial:") + s;
    if (const char* p = SDL_GetGamepadPath(gp); p && *p) return std::string("path:") + p;
    return {};
}

// "AA:BB:CC:DD:EE:01" from "aa-bb-cc-dd-ee-01" or "aa:bb:cc:dd:ee:01"; empty
// for anything that is not an address (a wired pad's "000000000003").
std::string asAddress(const std::string& s) {
    if (s.size() != 17) return {};
    std::string out;
    for (int i = 0; i < 17; ++i) {
        const char c = s[static_cast<size_t>(i)];
        if (i % 3 == 2) {
            if (c != '-' && c != ':') return {};
            out += ':';
        } else {
            if (!std::isxdigit(static_cast<unsigned char>(c))) return {};
            out += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        }
    }
    return out;
}

std::string firstLine(const std::string& path, const char* prefix = nullptr) {
    std::ifstream f(path);
    for (std::string line; std::getline(f, line);) {
        if (!prefix) return line;
        if (line.rfind(prefix, 0) == 0) return line.substr(std::strlen(prefix));
    }
    return {};
}

// A PAD'S BLUETOOTH ADDRESS. SDL's serial has it when SDL drives the pad
// itself (a Switch pad through hidraw: "aa-bb-cc-dd-ee-01"), and not when the
// kernel does: an Xbox pad and an 8BitDo Lite 2 came through with no serial,
// so their rows had no Forget (MMagTech, 2026-09-26). The kernel always keeps
// it, as the device's "uniq", so that is asked second.
std::string addressOf(SDL_Gamepad* gp) {
    if (const char* s = SDL_GetGamepadSerial(gp); s)
        if (std::string a = asAddress(s); !a.empty()) return a;
    const char* p = SDL_GetGamepadPath(gp);
    if (!p) return {};
    const std::string path = p;
    std::string uniq;
    if (path.rfind("/dev/input/", 0) == 0)
        uniq = firstLine("/sys/class/input/" + path.substr(11) + "/device/uniq");
    else if (path.rfind("/dev/hidraw", 0) == 0)
        uniq = firstLine("/sys/class/hidraw/" + path.substr(5) + "/device/uevent", "HID_UNIQ=");
    return asAddress(uniq);
}

// The name the kernel gives the device at `path`, which SDL does not pass on:
// an input device's name, or a HID device's HID_NAME.
std::string deviceNameAt(const std::string& path) {
    if (path.rfind("/dev/input/", 0) == 0)
        return firstLine("/sys/class/input/" + path.substr(11) + "/device/name");
    if (path.rfind("/dev/hidraw", 0) == 0)
        return firstLine("/sys/class/hidraw/" + path.substr(5) + "/device/uevent", "HID_NAME=");
    return {};
}

// Where the HID device under the pad says it is plugged in, its
// HID_PHYS ("usb-0000:c8:00.0-1.1/input0"); empty for a pad that is no HID
// device, such as one made through uinput.
std::string hidPhysOf(SDL_Gamepad* gp) {
    const char* p = SDL_GetGamepadPath(gp);
    if (!p) return {};
    const std::string path = p;
    if (path.rfind("/dev/input/", 0) == 0)
        return firstLine("/sys/class/input/" + path.substr(11) + "/device/device/uevent", "HID_PHYS=");
    if (path.rfind("/dev/hidraw", 0) == 0)
        return firstLine("/sys/class/hidraw/" + path.substr(5) + "/device/uevent", "HID_PHYS=");
    return {};
}

std::string deviceName(SDL_Gamepad* gp) {
    const char* p = SDL_GetGamepadPath(gp);
    return p ? deviceNameAt(p) : std::string();
}

// THE CONSOLE'S OWN STAND-INS (vpad.h) are real controllers to this SDL too,
// and a console that seated them would pass each press back to itself. The
// plain ones are kept from SDL by their id (startup.cpp); the stand-in
// DualSense carries Sony's id (vdualsense.h), so it is told apart by the name
// the console gives both kinds, read before the pad is opened.
bool isConsoleStandIn(const std::string& deviceName) {
    return deviceName.rfind("CabinetOS player", 0) == 0;
}

// A SINDEN LIGHT GUN IS NEVER A PLAYER'S PAD (#575 rule 3): the console reads
// the guns itself (lightgun.h). Its own joystick mode makes it a joystick to
// SDL, which 72-cabinetos-light-gun.rules keeps from SDL by udev; told here by
// the name its devices carry ("Unknown SindenLightgun ..."), whatever its id.
bool isLightGun(const std::string& deviceName) {
    return deviceName.find("SindenLightgun") != std::string::npos;
}

// A PAD THAT CAME THROUGH A STREAM: Sunshine's virtual controller. Its Xbox
// pad's device is named "Sunshine (libvirtualhid) X-Box Series Controller"
// (read on the A9, 2026-10-07); SDL names it "Xbox Series X Controller", like
// a real one, so the device's own name is read. Its PlayStation pad, which
// Sunshine makes for a device whose controller says it is a PlayStation one,
// or has motion sensors or a touchpad, is named "Wireless Controller", as
// Sony's own pad is (libvirtualhid's uhid_backend.cpp, uhid_gamepad_name, at
// Sunshine's pin), so it is known by its HID_PHYS, which that file makes
// "libvirtualhid/uhid/054c:0ce6/0".
bool streamPad(const std::string& deviceName, const std::string& hidPhys) {
    return deviceName.find("Sunshine") != std::string::npos ||
           deviceName.find("libvirtualhid") != std::string::npos ||
           hidPhys.rfind("libvirtualhid/", 0) == 0;
}

bool isRemote(SDL_Gamepad* gp) { return streamPad(deviceName(gp), hidPhysOf(gp)); }

// The name the pad gives. A pad in its Switch mode says it is a Switch Pro
// Controller, and that is what is shown: an attempt to name such a pad after
// its maker (from its Bluetooth address) was built and taken back out the
// same day. MMagTech, 2026-09-26: in Switch mode, that is what it should show.
std::string nameOf(SDL_Gamepad* gp) {
    const char* n = SDL_GetGamepadName(gp);
    return n ? n : "";
}

// The player lights on pads that have them (a Switch Pro Controller's four
// dots, a DualSense's bar) show the number the console gave it.
void light() {
    for (const auto& [id, gp] : gOpen) {
        const int p = active().playerOf(id);
        SDL_SetGamepadPlayerIndex(gp, p >= 0 ? p : -1);
    }
}

// FORK (handheld): the handheld's own controls (the Deck's).
bool isBuiltIn(SDL_Gamepad* gp) {
    if (SDL_GetGamepadVendor(gp) == 0x28de && SDL_GetGamepadProduct(gp) == 0x1205)
        return true;
    const char* n = SDL_GetGamepadName(gp);
    return n && std::strcmp(n, "Steam Deck Controller") == 0;
}

// FORK (handheld): WHO IS PLAYER ONE ON A HANDHELD. The handheld's own controls
// take the first seat, as the first pad on. When a game starts, if the two
// first seats are the handheld's own controls and one other pad, whichever of
// the two was pressed last is player one: pick up the 8BitDo and play with it,
// and it is player one; leave it on the table and the Deck is.
std::mutex gPressLock;
std::map<SDL_JoystickID, Uint64> gPressedAt;   // SDL_GetTicks of a pad's last button press

void putLastPressedFirst() {
    if (gStreaming) return;
    const uint32_t first = gSeats.idOf(0), second = gSeats.idOf(1);
    if (!first || !second) return;
    auto a = gOpen.find(first), b = gOpen.find(second);
    if (a == gOpen.end() || b == gOpen.end()) return;
    {
        // A pad through a stream (sharing the game) never takes player 1 from
        // the console's own, whoever pressed last.
        std::lock_guard<std::mutex> lk(gIsRemoteLock);
        if (gIsRemote[first] || gIsRemote[second]) return;
    }
    if (isBuiltIn(a->second) == isBuiltIn(b->second)) return;
    Uint64 at1 = 0, at2 = 0;
    {
        std::lock_guard<std::mutex> lk(gPressLock);
        if (auto it = gPressedAt.find(first); it != gPressedAt.end()) at1 = it->second;
        if (auto it = gPressedAt.find(second); it != gPressedAt.end()) at2 = it->second;
    }
    if (at2 > at1) gSeats.swap(0, 1);
}
// FORK (handheld): A FRIEND'S PAD NEVER LANDS PAST THE GAME'S PORTS BECAUSE THE
// DECK'S OWN CONTROLS ARE IN THE WAY. With an 8BitDo, the Deck and a friend's
// phone, the seats came out 8BitDo, Deck, friend: player 3, and a PlayStation
// 2 game has two ports, so the friend's pad did nothing (2026-10-29). A pad
// through a stream is seated ahead of the handheld's own controls instead,
// unless those are player 1: the Deck alone with a friend stays Deck, friend.
// Asked as a game starts, which is when the numbers are kept.
void putGuestsBeforeBuiltIn() {
    for (int pass = 0; pass < 4; ++pass) {
        bool moved = false;
        const int n = static_cast<int>(gSeats.seats().size());
        for (int i = 1; i + 1 < n; ++i) {
            const uint32_t here = gSeats.idOf(i), next = gSeats.idOf(i + 1);
            auto a = gOpen.find(here);
            if (here == 0 || next == 0 || a == gOpen.end() || !isBuiltIn(a->second)) continue;
            bool guest;
            {
                std::lock_guard<std::mutex> lk(gIsRemoteLock);
                guest = gIsRemote[next];
            }
            if (guest && gSeats.swap(i, i + 1)) moved = true;
        }
        if (!moved) break;
    }
}

void changed(const char* what, SDL_JoystickID id) {
    ++gGeneration;
    light();
    std::string order = gStreaming ? "streaming: " : "";
    for (size_t i = 0; i < active().seats().size(); ++i) {
        const Seat& s = active().seats()[i];
        char buf[48];
        std::snprintf(buf, sizeof buf, "%s%zu=%s", i ? " " : "", i + 1,
                      s.id ? std::to_string(s.id).c_str() : "held");
        order += buf;
    }
    if (id)
        std::fprintf(stderr, "[players] %s pad %u; players: %s\n", what,
                     static_cast<unsigned>(id), order.empty() ? "none" : order.c_str());
    else
        std::fprintf(stderr, "[players] %s; players: %s\n", what,
                     order.empty() ? "none" : order.c_str());
}

}  // namespace

void loadMappings() {
    const char* env = std::getenv("CABINETOS_PAD_DB");
    const std::string path = env && *env ? env : "/usr/share/cabinetos/gamecontrollerdb.txt";
    const int n = SDL_AddGamepadMappingsFromFile(path.c_str());
    if (n < 0)
        std::fprintf(stderr, "[players] no controller list at %s: %s\n", path.c_str(),
                     SDL_GetError());
    else
        std::fprintf(stderr, "[players] %d controller mappings from %s\n", n, path.c_str());
    ::dancemat::addMapping();
}

void added(SDL_JoystickID id) {
    if (gOpen.count(id) || id == gFriend.load()) return;
    if (const char* path = SDL_GetGamepadPathForID(id); path && isConsoleStandIn(deviceNameAt(path))) {
        std::fprintf(stderr, "[players] pad %u is the console's own stand-in, \"%s\" at %s: not seated\n",
                     static_cast<unsigned>(id), deviceNameAt(path).c_str(), path);
        return;
    }
    if (const char* path = SDL_GetGamepadPathForID(id); path && isLightGun(deviceNameAt(path))) {
        std::fprintf(stderr, "[players] pad %u is a light gun, \"%s\" at %s: not seated\n",
                     static_cast<unsigned>(id), deviceNameAt(path).c_str(), path);
        return;
    }
    SDL_Gamepad* gp = SDL_OpenGamepad(id);
    if (!gp) {
        std::fprintf(stderr, "[players] could not open pad %u: %s\n",
                     static_cast<unsigned>(id), SDL_GetError());
        return;
    }
    gOpen[id] = gp;
    if (isOnScreenPad(id)) {   // FORK (iOS): not a player, see onScreen()
        gTouch = id;
        std::fprintf(stderr, "[players] pad %u is the on-screen buttons: they join player one\n",
                     static_cast<unsigned>(id));
        return;
    }
    const bool remote = isRemote(gp);
    {
        std::lock_guard<std::mutex> lk(gIsRemoteLock);
        gIsRemote[id] = remote;
    }
    gDir[id] = battery::deviceDir(SDL_GetGamepadPath(gp));
    if (isBuiltIn(gp)) gDir[id] = battery::systemDir();   // FORK: the handheld's own battery
    (remote && !sharing() ? gRemote : gSeats).add(id, keyOf(gp));
    std::fprintf(stderr, "[players] pad %u is %s%s%s%s\n", static_cast<unsigned>(id),
                 nameOf(gp).c_str(), addressOf(gp).empty() ? "" : " over Bluetooth ",
                 addressOf(gp).c_str(), remote ? ", through a stream" : "");
    if (const fightstick::Stick* s = fightstick::match(SDL_GetGamepadVendor(gp),
                                                       SDL_GetGamepadProduct(gp), deviceName(gp))) {
        gStick[id] = s;
        std::fprintf(stderr, "[players] pad %u is a fight stick on the table: %s\n",
                     static_cast<unsigned>(id), s->name);
    }
    std::fprintf(stderr, "[players] pad %u gyro: %s\n", static_cast<unsigned>(id),
                 SDL_GamepadHasSensor(gp, SDL_SENSOR_GYRO) ? "yes" : "no");
    const ::guitar::Identity who = ::guitar::identify(SDL_GetGamepadVendor(gp), SDL_GetGamepadProduct(gp),
                                                      deviceName(gp), SDL_GetGamepadPath(gp));
    if (const ::guitar::Layout* g = ::guitar::match(who)) {
        gGuitar[id] = g;
        std::fprintf(stderr, "[players] pad %u is a guitar (\"%s\", USB \"%s\", subtype %d): %s\n",
                     static_cast<unsigned>(id), who.device.c_str(), who.usbProduct.c_str(), who.subtype,
                     g->name);
    }
    if (::dancemat::isMat(who)) {
        const ::dancemat::Mat m{::dancemat::rawNode("/sys", SDL_GetGamepadPath(gp))};
        gMat[id] = m;
        std::fprintf(stderr, "[players] pad %u is a dance mat (\"%s\", USB \"%s\"), arrows %s%s\n",
                     static_cast<unsigned>(id), who.device.c_str(), who.usbProduct.c_str(),
                     m.raw.empty() ? "as SDL reads them" : "from ", m.raw.c_str());
    }
    changed("connected", id);
}

void removed(SDL_JoystickID id) {
    auto it = gOpen.find(id);
    if (it == gOpen.end()) return;
    SDL_CloseGamepad(it->second);
    gOpen.erase(it);
    if (id == gTouch) gTouch = 0;
    gSeats.remove(id);
    gRemote.remove(id);
    {
        std::lock_guard<std::mutex> lk(gIsRemoteLock);
        gIsRemote.erase(id);
    }
    gDir.erase(id);
    gStick.erase(id);
    gGuitar.erase(id);
    gMat.erase(id);
    changed("disconnected", id);
}

void setInGame(bool on) {
    if (!on) gHoldTwo = false;
    // A start's order is put back even for a game that never got going.
    const bool putBack = !on && (gSeats.reordered() || gRemote.reordered());
    if (gSeats.inGame() == on && !putBack) return;
    if (on) {   // FORK (handheld): before the game keeps the numbers
        putLastPressedFirst();
        putGuestsBeforeBuiltIn();
    }
    gSeats.setInGame(on);
    gRemote.setInGame(on);
    changed(on ? "game started" : "game ended", 0);
}

void startedBy(SDL_JoystickID starter) {
    if (!starter) return;
    const bool isGuitar = guitar(starter) != nullptr;
    if (active().startedBy(starter, [](uint32_t id) { return guitar(id) != nullptr; })) {
        changed(isGuitar ? "a guitar started the game, guitars first:" : "started the game, player 1 for it:",
                starter);
        return;
    }
    const int p = active().playerOf(starter);
    if (p < 0)
        std::fprintf(stderr, "[players] pad %u started the game, not a player's: nothing moved\n",
                     static_cast<unsigned>(starter));
    else
        std::fprintf(stderr, "[players] pad %u started the game as player %d: nothing moved\n",
                     static_cast<unsigned>(starter), p + 1);
}

bool countsAsUse(int button) { return button != SDL_GAMEPAD_BUTTON_GUIDE; }

void used(SDL_JoystickID id) { active().use(id); }

bool usedInGame(SDL_JoystickID id) { return active().used(id); }

void setStreaming(bool on) {
    if (gStreaming == on) return;
    gStreaming = on;
    changed(on ? "stream started" : "stream ended", 0);
}

bool streaming() { return gStreaming; }

void pressed(SDL_JoystickID id) {   // FORK (handheld): the event filter's thread
    std::lock_guard<std::mutex> lk(gPressLock);
    gPressedAt[id] = SDL_GetTicks();
}

bool sharing() {
    static const bool on = [] {
        const char* e = std::getenv("CABINETOS_STREAM_SHARE");
        const bool v = !(e && std::strcmp(e, "0") == 0);
        std::fprintf(stderr, v ? "[players] sharing the game with a stream: the console's "
                                 "pads stay, a device's pad is the next player\n"
                               : "[players] a stream takes over: the console's pads are set "
                                 "aside (CABINETOS_STREAM_SHARE=0)\n");
        return v;
    }();
    return on;
}

void seatFriend(SDL_JoystickID id) {
    gFriend = id;
    if (!gOpen.count(id))
        if (SDL_Gamepad* gp = SDL_OpenGamepad(id)) gOpen[id] = gp;
    gSeats.setFriend(id);
    gHoldTwo = false;
    changed("a friend joined as player 2,", id);
}

void unseatFriend() {
    const SDL_JoystickID id = gFriend.exchange(0);
    if (!id) return;
    gSeats.setFriend(0);
    auto it = gOpen.find(id);
    if (it != gOpen.end()) {
        SDL_CloseGamepad(it->second);
        gOpen.erase(it);
    }
    gHoldTwo = gSeats.inGame();
    changed("the friend left,", id);
}

bool setAside(SDL_JoystickID id) {
    if (id == gFriend.load()) return true;
    // A Wii Remote's and a light gun's presses come under ids of their own,
    // never in gIsRemote, and both are always the room's.
    if (wiiremote::isRemote(id) || lightgun::isGun(id)) return gStreaming;
    if (sharing()) return false;   // FORK (handheld): a streamed pad plays, not set aside
    std::lock_guard<std::mutex> lk(gIsRemoteLock);
    auto it = gIsRemote.find(id);
    return it != gIsRemote.end() && it->second != gStreaming;
}

SDL_Gamepad* onScreen() {
    auto it = gOpen.find(gTouch);
    return gTouch && it != gOpen.end() ? it->second : nullptr;
}

SDL_Gamepad* gamepad(int player) {
    const uint32_t id = active().idOf(player);
    if (!id) return player == 0 ? onScreen() : nullptr;   // FORK (iOS): with no pad, the buttons are player one
    auto it = gOpen.find(id);
    return it == gOpen.end() ? nullptr : it->second;
}

const fightstick::Stick* stick(SDL_JoystickID id) {
    auto it = gStick.find(id);
    return it == gStick.end() ? nullptr : it->second;
}

const ::guitar::Layout* guitar(SDL_JoystickID id) {
    auto it = gGuitar.find(id);
    return it == gGuitar.end() ? nullptr : it->second;
}

const ::dancemat::Mat* danceMat(SDL_JoystickID id) {
    auto it = gMat.find(id);
    return it == gMat.end() ? nullptr : &it->second;
}

int playerOf(SDL_JoystickID id) { return active().playerOf(id); }

int count() {
    const int n = active().count();
    return gHoldTwo ? std::max(n, 2) : n;
}

std::vector<Pad> connected() {
    std::vector<Pad> out;
    for (size_t i = 0; i < active().seats().size(); ++i) {
        const uint32_t id = active().seats()[i].id;
        auto it = id ? gOpen.find(id) : gOpen.end();
        if (it == gOpen.end()) continue;
        Pad p;
        p.player = static_cast<int>(i);
        p.id = id;
        // A GUITAR IS NAMED "Guitar", AND A DANCE MAT "Dance mat": what
        // they give is a pad's name ("Xbox 360 Controller", "Ipega PG 9069")
        // or a model's, by link.
        p.name = gGuitar.count(id) ? "Guitar" : gMat.count(id) ? "Dance mat" : nameOf(it->second);
        p.address = addressOf(it->second);
        out.push_back(std::move(p));
    }
    return out;
}

std::vector<Held> held() {
    std::vector<Held> out;
    for (size_t i = 0; i < active().seats().size(); ++i) {
        const Seat& s = active().seats()[i];
        auto it = s.id ? gOpen.find(s.id) : gOpen.end();
        if (it == gOpen.end()) continue;
        Held h;
        h.player = static_cast<int>(i);
        h.key = s.key;
        if (s.key.rfind("bt:", 0) == 0) h.address = s.key.substr(3);
        h.dir = gDir[s.id];
        h.gp = it->second;
        {
            std::lock_guard<std::mutex> lk(gIsRemoteLock);
            h.stream = gIsRemote[s.id];
        }
        out.push_back(std::move(h));
    }
    return out;
}

int generation() { return gGeneration; }

// ---- --players-test ---------------------------------------------------------

int test() {
    int failures = 0;
    auto check = [&](bool ok, const char* what) {
        std::printf("  %s  %s\n", ok ? "ok  " : "FAIL", what);
        if (!ok) ++failures;
    };

    {
        Seats s;
        check(s.add(10, "a") == 0, "the first pad is player 1");
        check(s.add(11, "b") == 1, "the second is player 2");
        check(s.add(10, "a") == 0, "a pad already seated keeps its seat");
        s.remove(10);
        check(s.playerOf(11) == 0, "outside a game, player 1 going off makes player 2 player 1");
        s.remove(11);
        check(s.add(12, "b") == 0,
              "both off, and the pad that was player 2 is picked up: it is player 1");
    }
    {
        Seats s;
        s.add(10, "a");
        s.add(11, "b");
        s.setInGame(true);
        s.remove(10);
        check(s.playerOf(11) == 1, "in a game, player 1 going off leaves player 2 as player 2");
        check(s.idOf(0) == 0, "and player 1's seat is held empty");
        check(s.add(20, "a") == 0, "player 1's pad comes back, under a new id, as player 1");
        s.remove(11);
        check(s.add(21, "c") == 2, "a different pad does not take a held seat");
        s.setInGame(false);
        check(s.seats().size() == 2 && s.playerOf(21) == 1,
              "leaving the game closes up the held seat");
    }
    {
        Seats s;
        s.add(10, "a");
        s.add(11, "b");
        s.setInGame(true);
        s.remove(10);
        s.remove(11);
        check(s.seats().empty(), "in a game, every pad off frees every seat");
        check(s.add(22, "b") == 0, "and the first pad back is player 1, whichever it was");
        check(s.add(23, "a") == 1, "and the other is player 2");
    }
    {
        Seats s;
        s.add(10, "a");
        s.add(11, "b");
        s.add(12, "c");
        s.setFriend(99);
        check(s.playerOf(99) == 1 && s.idOf(1) == 99, "a friend is player two");
        check(s.playerOf(10) == 0 && s.idOf(0) == 10, "and player one stays whoever had it");
        check(s.playerOf(11) == -1 && s.playerOf(12) == -1, "and a game hears no other controller of the TV's");
        check(s.idOf(2) == 0 && s.count() == 2, "and there is no third seat, whatever the game allows");
        check(s.add(11, "b") == 1 && s.seats().size() == 3, "a pad of the TV's keeps its own seat underneath");
        s.setFriend(0);
        check(s.playerOf(11) == 1 && s.playerOf(12) == 2 && s.count() == 3, "and the TV's numbers come back as they were");
    }
    {
        Seats s;
        s.setFriend(99);
        check(s.count() == 2 && s.idOf(0) == 0, "with no pad on at the TV, the friend is still player two");
        check(s.add(10, "a") == 0 && s.playerOf(10) == 0, "and the first pad on is player one");
    }
    {
        Seats s;
        s.add(10, "");
        s.setInGame(true);
        s.add(11, "");
        s.remove(10);
        check(s.add(12, "") == 2, "a pad with no key never claims a held seat");
    }
    {
        Seats s;
        for (uint32_t i = 1; i <= 4; ++i) s.add(i, "k" + std::to_string(i));
        check(s.add(5, "k5") == -1, "a fifth pad has no player");
        s.setInGame(true);
        s.remove(2);
        check(s.add(5, "k5") == 1, "but takes a held seat when all four are taken");
    }
    {
        // The light guns' Make player N (lightgun.cpp).
        Seats s(2);
        s.add(10, "a");
        s.add(11, "b");
        check(s.swap(0, 1) && s.playerOf(11) == 0 && s.playerOf(10) == 1,
              "a gun's Make player 1 swaps the two seats");
        check(!s.swap(0, 5), "a number with no gun is refused");
        s.setInGame(true);
        check(!s.swap(0, 1), "a swap during a game is refused");
    }
    // A PAD GOING OFF PAUSES A GAME ONLY IF IT WAS USED IN IT (2026-11-28),
    // and holding its Home button to switch it off is not using it.
    check(!countsAsUse(SDL_GAMEPAD_BUTTON_GUIDE),
          "the Home button held to switch a controller off is not using it");
    check(countsAsUse(SDL_GAMEPAD_BUTTON_SOUTH) && countsAsUse(SDL_GAMEPAD_BUTTON_START) &&
              countsAsUse(SDL_GAMEPAD_BUTTON_BACK),
          "every other button is");
    {
        Seats s;
        s.add(10, "a");
        s.add(11, "b");
        s.use(10);   // pressed in the menus, before the game
        s.setInGame(true);
        check(!s.used(10) && !s.used(11), "a game starts with no pad used in it");
        s.use(11);
        check(s.used(11) && !s.used(10), "a pad that pressed or moved in the game is used");
        s.remove(11);
        check(s.add(21, "b") == 1 && s.used(21),
              "and it keeps that when it comes back to its seat under a new id");
        s.add(12, "c");
        check(!s.used(12), "a pad that came during the game and did nothing is not");
        s.use(99);
        check(!s.used(99), "a pad with no seat is never used");
        s.setInGame(false);
        s.setInGame(true);
        check(!s.used(21), "and the next game starts with none used again");
    }
    {
        Seats s;
        for (uint32_t i = 1; i <= 4; ++i) s.add(i, "k" + std::to_string(i));
        s.setInGame(true);
        s.use(2);
        s.remove(2);
        check(s.add(5, "k5") == 1 && !s.used(5),
              "a fifth pad taking a used pad's held seat is not used");
    }
    // WHOEVER PRESSES PLAY LEADS THE GAME (2026-12-05): the starter trades
    // with player 1, nobody else moves, and the numbers go back after. A
    // guitar's start (#782) puts every guitar first instead.
    auto isGuitar = [](uint32_t id) { return id >= 50 && id < 60; };
    {
        Seats s;
        s.add(10, "a");
        check(!s.startedBy(10, isGuitar) && s.playerOf(10) == 0 && !s.reordered(),
              "one controller on: its start changes nothing");
        s.add(11, "b");
        check(!s.startedBy(10, isGuitar) && s.playerOf(10) == 0 && s.playerOf(11) == 1 && !s.reordered(),
              "two controllers, player 1 presses Play: nothing changes");
        check(s.startedBy(11, isGuitar) && s.playerOf(11) == 0 && s.playerOf(10) == 1,
              "two controllers, player 2 presses Play: it is player 1, the old player 1 player 2");
        s.setInGame(true);
        s.setInGame(false);
        check(s.playerOf(10) == 0 && s.playerOf(11) == 1 && !s.reordered(),
              "and when the game ends the numbers are back as they were");
    }
    {
        Seats s;
        for (uint32_t i = 1; i <= 4; ++i) s.add(i, "k" + std::to_string(i));
        check(s.startedBy(3, isGuitar) && s.idOf(0) == 3 && s.idOf(1) == 2 && s.idOf(2) == 1 && s.idOf(3) == 4,
              "four players, player 3 presses Play: 3 and 1 trade, 2 and 4 stay");
        s.setInGame(true);
        s.setInGame(false);
        check(s.idOf(0) == 1 && s.idOf(1) == 2 && s.idOf(2) == 3 && s.idOf(3) == 4,
              "and all four numbers back after");
    }
    {
        Seats s;
        s.add(10, "a");
        s.add(11, "b");
        s.add(12, "c");
        s.startedBy(12, isGuitar);
        s.setInGame(true);
        s.remove(12);
        check(s.idOf(0) == 0 && s.playerOf(11) == 1 && s.playerOf(10) == 2,
              "in that game the starter going off keeps player 1 held, nobody moves up");
        check(s.add(22, "c") == 0, "and it comes back, under a new id, as player 1");
        s.remove(10);
        s.setInGame(false);
        check(s.playerOf(22) == 1 && s.playerOf(11) == 0 && s.seats().size() == 2,
              "the game ends with the old player 1 off: the others are back in their order, closed up");
    }
    {
        Seats s;
        s.add(10, "a");
        s.add(11, "b");
        s.startedBy(11, isGuitar);
        s.setInGame(true);
        s.remove(10);
        s.remove(11);
        check(s.seats().empty(), "in that game, every pad off frees every seat");
        s.add(20, "a");
        s.add(21, "b");
        s.setInGame(false);
        check(s.playerOf(20) == 0 && s.playerOf(21) == 1, "and after the game the numbers are back as they were");
    }
    {
        Seats s;
        s.add(10, "a");
        s.add(11, "b");
        s.startedBy(11, isGuitar);
        s.setInGame(false);
        check(s.playerOf(10) == 0 && !s.reordered(), "a game that never got going puts the numbers back too");
    }
    {
        Seats s;
        s.add(10, "a");
        s.add(11, "b");
        check(!s.startedBy(900, isGuitar) && s.playerOf(10) == 0 && !s.reordered(),
              "a start by a light gun or a Wii Remote, which have no seat, changes no pad's number");
        check(!s.startedBy(0, isGuitar) && s.playerOf(10) == 0, "nor does a key or a click's");
        s.add(12, "c");
        s.add(13, "d");
        check(s.add(14, "e") == -1 && !s.startedBy(14, isGuitar) && s.idOf(0) == 10,
              "nor a fifth controller's, which has no number");
    }
    {
        // 3DO's Start over on disc N ends the game and starts it again, by
        // the player 1 it had.
        Seats s;
        s.add(10, "a");
        s.add(11, "b");
        s.startedBy(11, isGuitar);
        s.setInGame(true);
        const uint32_t lead = s.idOf(0);
        s.setInGame(false);
        s.startedBy(lead, isGuitar);
        s.setInGame(true);
        check(s.playerOf(11) == 0 && s.playerOf(10) == 1, "started over on another disc, the same player 1 carries on");
        s.setInGame(false);
        check(s.playerOf(10) == 0 && s.playerOf(11) == 1, "and the numbers are back as they were after");
    }
    {
        // LinkUp, the person who invites: the controller that picked the game
        // leads, and the friend is player 2 whatever happens underneath.
        Seats s;
        s.add(10, "a");
        s.add(11, "b");
        s.setFriend(99);
        check(s.startedBy(11, isGuitar) && s.playerOf(11) == 0 && s.idOf(1) == 99 && s.playerOf(10) == -1,
              "LinkUp: the TV's player 2 picks the game, it is player 1, the friend player 2");
        s.setInGame(true);
        s.setInGame(false);
        s.setFriend(0);
        check(s.playerOf(10) == 0 && s.playerOf(11) == 1, "and the TV's numbers come back as they were");
    }
    {
        // A guitar's start: every guitar first.
        Seats s;
        s.add(10, "pad");
        s.add(50, "guitar");
        check(s.startedBy(50, isGuitar) && s.playerOf(50) == 0 && s.playerOf(10) == 1,
              "a controller then a guitar, started with the guitar: the guitar is player 1");
        s.setInGame(true);
        s.remove(10);
        check(s.add(20, "pad") == 1, "in that game the controller going off comes back as player 2");
        s.setInGame(false);
        check(s.playerOf(20) == 0 && s.playerOf(50) == 1 && !s.reordered(),
              "and when the game ends the numbers are back as they were");
    }
    {
        Seats s;
        s.add(50, "guitar");
        check(!s.startedBy(50, isGuitar) && s.playerOf(50) == 0, "a guitar alone is player 1, nothing moved");
        s.add(10, "pad");
        check(s.startedBy(10, isGuitar) && s.playerOf(10) == 0 && s.playerOf(50) == 1,
              "a guitar then a controller, started with the controller: they trade, the guitar is player 2");
        s.setInGame(false);
        check(s.playerOf(50) == 0, "and the guitar is player 1 again after");
    }
    {
        Seats s;
        s.add(10, "pad");
        s.add(51, "g1");
        s.add(11, "pad2");
        s.add(52, "g2");
        check(s.startedBy(52, isGuitar) && s.idOf(0) == 52 && s.idOf(1) == 51 && s.idOf(2) == 10 &&
                  s.idOf(3) == 11,
              "two guitars and two controllers, started with the second guitar: it, the other guitar, then the "
              "controllers in their order");
        s.setInGame(true);
        s.setInGame(false);
        check(s.idOf(0) == 10 && s.idOf(1) == 51 && s.idOf(2) == 11 && s.idOf(3) == 52,
              "and all four numbers back after");
        check(s.startedBy(11, isGuitar) && s.idOf(0) == 11 && s.idOf(1) == 51 && s.idOf(2) == 10 &&
                  s.idOf(3) == 52,
              "started there with the second controller: it trades with player 1, the guitars stay");
    }
    {
        // Remote Play's controllers are a Seats of their own (setStreaming),
        // with the same rule.
        Seats stream;
        stream.add(70, "s1");
        stream.add(71, "s2");
        check(stream.startedBy(71, isGuitar) && stream.playerOf(71) == 0 && stream.playerOf(70) == 1,
              "Remote Play: the stream's player 2 presses Play and is player 1");
    }
    {
        // Which pads came through a stream (isRemote), by the kernel's name
        // for the device and its HID_PHYS.
        check(streamPad("Sunshine (libvirtualhid) X-Box Series Controller", ""),
              "a stream's pad: Sunshine's Xbox pad, by its name");
        check(streamPad("Wireless Controller", "libvirtualhid/uhid/054c:0ce6/0"),
              "a stream's pad: Sunshine's PlayStation pad, named as Sony's, by its HID_PHYS");
        check(!streamPad("Wireless Controller", "usb-0000:c8:00.0-1.4/input3"),
              "a room's pad: a DualSense plugged in by USB");
        check(!streamPad("Wireless Controller", "a0:b1:c2:d3:e4:f5"),
              "a room's pad: a DualSense over Bluetooth");
        check(!streamPad("Konami Digital Entertainment DDR Mat for PlayStation(R)3",
                         "usb-0000:c8:00.0-1.1/input0"),
              "a room's pad: a dance mat");
        check(!streamPad("Microsoft Xbox Series S|X Controller", ""),
              "a room's pad: an Xbox pad, no HID device");
        check(!streamPad("8BitDo Lite 2", "e4:17:d8:00:00:01"),
              "a room's pad: an 8BitDo pad over Bluetooth");
    }
    {
        // The room's Wii Remotes and light guns during a stream (#897), by
        // the ids their presses carry, and HOME held, which is no press.
        constexpr SDL_JoystickID kWiiRemote = 0x57494900;
        const SDL_JoystickID gun1 = lightgun::padId(0), gun2 = lightgun::padId(1);
        auto heard = [&] { return !setAside(kWiiRemote) && !setAside(gun1) && !setAside(gun2); };
        auto homeHeld = [] {
            wiiremote::pretendHomeHold();
            return wiiremote::takeHomeHold();
        };
        const bool before = heard(), homeBefore = homeHeld();
        setStreaming(true);
        const bool aside = setAside(kWiiRemote) && setAside(gun1) && setAside(gun2);
        const bool homeDuring = homeHeld();
        setStreaming(false);
        const bool homeKept = wiiremote::takeHomeHold();
        check(wiiremote::isRemote(kWiiRemote) && before && heard(),
              "with no stream, a Wii Remote's and both light guns' presses are heard, before one and after");
        check(aside, "while a device streams, a Wii Remote's and both light guns' presses are set aside");
        check(homeBefore && homeHeld(), "with no stream, HOME held on a Wii Remote opens the pause menu");
        check(!homeDuring && !homeKept,
              "while a device streams it does nothing, and is not kept for when the stream ends");
    }

    std::printf("\n%s\n", failures ? "FAILED" : "all passed");
    return failures ? 1 : 0;
}

// ---- --pads -----------------------------------------------------------------

int report(int seconds) {
    if (!SDL_Init(SDL_INIT_GAMEPAD)) {
        std::fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
    loadMappings();
    auto describe = [](SDL_JoystickID id) {
        const bool known = SDL_IsGamepad(id);
        std::printf("pad %u  %s\n", static_cast<unsigned>(id),
                    known ? "known to SDL" : "NOT KNOWN TO SDL (joystick only)");
        std::printf("  name     %s\n", SDL_GetJoystickNameForID(id) ? SDL_GetJoystickNameForID(id) : "");
        std::printf("  path     %s\n", SDL_GetJoystickPathForID(id) ? SDL_GetJoystickPathForID(id) : "");
        char guid[64];
        SDL_GUIDToString(SDL_GetJoystickGUIDForID(id), guid, sizeof guid);
        std::printf("  guid     %s\n  vid:pid  %04x:%04x\n", guid,
                    SDL_GetJoystickVendorForID(id), SDL_GetJoystickProductForID(id));
        if (known) {
            if (SDL_Gamepad* gp = SDL_OpenGamepad(id)) {
                const char* serial = SDL_GetGamepadSerial(gp);
                const SDL_JoystickConnectionState cs = SDL_GetGamepadConnectionState(gp);
                std::printf("  serial   %s\n  link     %s\n  type     %d\n", serial ? serial : "(none)",
                            cs == SDL_JOYSTICK_CONNECTION_WIRELESS ? "wireless"
                            : cs == SDL_JOYSTICK_CONNECTION_WIRED  ? "wired"
                                                                   : "unknown",
                            static_cast<int>(SDL_GetGamepadType(gp)));
                // Whether SDL can drive its motors, which is all rumble.h
                // can use (#149): a pad that has motors but whose driver
                // SDL does not know how to talk to reads "no" here.
                std::printf("  rumble   %s\n",
                            SDL_GetBooleanProperty(SDL_GetGamepadProperties(gp),
                                                   SDL_PROP_GAMEPAD_CAP_RUMBLE_BOOLEAN, false)
                                ? "yes"
                                : "no");
                char* m = SDL_GetGamepadMapping(gp);
                std::printf("  mapping  %s\n", m ? m : "(none)");
                SDL_free(m);
            }
        } else {
            SDL_OpenJoystick(id);
        }
    };
    const Uint64 end = SDL_GetTicks() + static_cast<Uint64>(seconds) * 1000;
    while (SDL_GetTicks() < end) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            switch (e.type) {
                case SDL_EVENT_JOYSTICK_ADDED: describe(e.jdevice.which); break;
                case SDL_EVENT_JOYSTICK_REMOVED:
                    std::printf("pad %u gone\n", static_cast<unsigned>(e.jdevice.which));
                    break;
                case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
                    std::printf("pad %u pressed %s\n", static_cast<unsigned>(e.gbutton.which),
                                SDL_GetGamepadStringForButton(
                                    static_cast<SDL_GamepadButton>(e.gbutton.button)));
                    break;
                case SDL_EVENT_JOYSTICK_BUTTON_DOWN:
                    if (!SDL_IsGamepad(e.jbutton.which))
                        std::printf("pad %u raw button %d\n", static_cast<unsigned>(e.jbutton.which),
                                    e.jbutton.button);
                    break;
                default: break;
            }
            std::fflush(stdout);
        }
        SDL_Delay(10);
    }
    SDL_Quit();
    return 0;
}

}  // namespace players
