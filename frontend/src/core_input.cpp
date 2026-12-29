// The pads as the core sees them: the players and their ports, the answer to
// inputState (a pad's, and a light gun's, #575), the keys held on the core's
// keyboard, the rumble and sensor interfaces, the ports and the devices a core
// offers on each, and the button names it declares, kept per port
// (environmentInput), and the Core calls that set and read them. Moved
// out of core.cpp in the restructure (#398). Telling the core what is plugged
// in stays in Core::loadGame (core.cpp), after retro_load_game, because that
// is when the core has said how many ports it has.

#include "core.h"
#include "core_state.h"

#include <SDL3/SDL_sensor.h>

#include <algorithm>
#include <bitset>
#include <cstdio>
#include <optional>
#include <string>

#include "libretro.h"
#include "guitar.h"
#include "lightgun.h"
#include "multitap.h"
#include "ps2.h"
#include "rumble.h"
#include "tilt.h"

namespace cab {
namespace corestate {

// Four players (players.h). PlayStation 2's own host takes two of them.
constexpr int kMaxPorts = 4;
PadState gPads[kMaxPorts];
// How many players the app says there are.
int gPlayers = 1;
// WHAT EACH PORT HAS BEEN TOLD IT HOLDS, since the game loaded: a pad's
// device, a light gun's, a real Wii Remote, or nothing (Core::loadGame,
// setPlayers, plugGun); and in a port past the ones the core names, which is
// told nothing, the light gun the console put there (unnamedPort).
unsigned gPortDevice[kMaxPorts] = {};
// What goes into each player's port. See Core::setPadDevice.
unsigned gPadDevice = RETRO_DEVICE_JOYPAD;
bool gSwapAAndY = false;

uint32_t swapAAndY(uint32_t buttons) {
    constexpr uint32_t a = 1u << RETRO_DEVICE_ID_JOYPAD_A, y = 1u << RETRO_DEVICE_ID_JOYPAD_Y;
    return (buttons & ~(a | y)) | ((buttons & a) ? y : 0) | ((buttons & y) ? a : 0);
}

// The left stick as the lever (core_state.h): for Flycast, and per port,
// from what the core last declared there (keepDescriptors), a d-pad
// direction and no axis of the left stick.
bool gLeverOnStick = false;
static bool gStickIsLever[kMaxPorts] = {};

static uint32_t leverFromStick(float x, float y) {
    // Half travel, as play.cpp's reader takes a trigger as pressed. A
    // diagonal pushed all the way is past it on both axes (0.7 of travel).
    constexpr float kHalf = 0.5f;
    uint32_t dirs = 0;
    if (x < -kHalf) dirs |= 1u << RETRO_DEVICE_ID_JOYPAD_LEFT;
    if (x > kHalf) dirs |= 1u << RETRO_DEVICE_ID_JOYPAD_RIGHT;
    if (y < -kHalf) dirs |= 1u << RETRO_DEVICE_ID_JOYPAD_UP;
    if (y > kHalf) dirs |= 1u << RETRO_DEVICE_ID_JOYPAD_DOWN;
    return dirs;
}

// HOW THIS CORE TAKES ITS LIGHT GUNS (Core::setGuns, lightgun::Takes): in a
// light-gun game the lists name, for gun 1 and gun 2, the device the console
// puts in its port and that port, and the guns plugged in as the game loads,
// one bit each; whether whoever started the game orders the ports, whether a
// gun started it, and the first port of the controllers and of the guns
// (Core::loadGame, lightgun::portsFor); whether the gun's Start and coin are
// its port's pad's too
// (MAME 0.289), and its Start its B (the GunCon); the ports left to the core,
// which puts its guns in itself, and what they are told; the pad beside gun
// 1; whether the gun has only a trigger, and then whether its second button
// is the pad's A; whether gun 2's device hangs from gun 1's. And which guns
// wait for their trigger, one bit each: every gun in a home game a gun did
// not start, and a gun whose port is the pad beside gun 1's (the Master
// System's gun 2) however it started; and which have pulled it since
// (Core::gunWaits, lightgun::gunsWaitForTrigger).
unsigned gGunDevice[lightgun::kMaxGuns] = {};
unsigned gGunPort[lightgun::kMaxGuns] = {0, 1};
unsigned gGunsAtLoad = 0;
bool gGunOrderByStarter = false;
bool gGunStartedByGun = false;
unsigned gGunsWait = 0;
unsigned gGunsLetIn = 0;
int gPadFirstPort = 0;
int gGunFirstPort = 0;
bool gGunStartOnPad = false;
bool gGunStartIsB = false;
unsigned gGunCorePorts = 0;
unsigned gGunAutoDevice = 0;
int gGunPadPort = -1;
bool gGunTriggerOnly = false;
bool gGunSecondIsA = false;
bool gGunSecondAfterFirst = false;
int gGunSecondOnPad = -1;
// The ports the core has read a light gun from since the game loaded
// (Core::gunPortsRead).
unsigned gGunsRead = 0;
// Gun 1 and gun 2, as App::readGameInput last set them (Core::setGun).
GunState gGuns[lightgun::kMaxGuns];
// How many pads play beside real Wii Remotes, or -1 in a game with no Remote's
// port, and whether a Remote has the port before them. See Core::setRealRemotes.
int gRemotePads = -1;
bool gRemoteLeads = false;

// How many controller ports the CORE says it has, from
// RETRO_ENVIRONMENT_SET_CONTROLLER_INFO. Four for Flycast, and it matters that
// the answer comes from the core rather than from a number chosen here — see
// the note in loadGame about telling a core what is plugged in.
unsigned gCorePorts = 0;
// AND THE DEVICES IT OFFERS ON EACH, from the same call, so a light gun is put
// only in a port whose core says a gun goes there (#575). Emptied when a core
// loads, replaced whole each time the core says it again.
std::vector<unsigned> gPortOffers[kMaxPorts];

void forgetPortOffers() {
    for (auto& o : gPortOffers) o.clear();
}

unsigned padDeviceAt(unsigned port) {
    const unsigned adapter = multitap::portDevice(port);
    return adapter ? adapter : gPadDevice;
}

bool offers(unsigned port, unsigned device) {
    return port < kMaxPorts && std::find(gPortOffers[port].begin(), gPortOffers[port].end(),
                                         device) != gPortOffers[port].end();
}

// A PORT PAST THE ONES THE CORE NAMES takes no word, and Core::loadGame tells
// it nothing; but a core can read every player's port all the same. MAME
// 0.289 names one port and reads each player's pad and light gun on that
// player's port (lightgun::takes), so its player 2's gun is in port 2. A
// light gun the console puts in such a port is in it: noted as the port's
// device (gPortDevice), the core told nothing. Not on a core that names no
// port, which offers a gun nowhere.
bool unnamedPort(unsigned port) {
    return gCorePorts > 0 && port >= gCorePorts && port < kMaxPorts;
}

void forgetGuns() {
    for (int n = 0; n < lightgun::kMaxGuns; ++n) {
        gGunDevice[n] = 0;
        gGunPort[n] = static_cast<unsigned>(n);
        gGuns[n] = {};
    }
    gGunsAtLoad = 0;
    gGunOrderByStarter = false;
    gGunStartedByGun = false;
    gGunsWait = 0;
    gGunsLetIn = 0;
    gPadFirstPort = 0;
    gGunFirstPort = 0;
    gGunStartOnPad = false;
    gGunStartIsB = false;
    gGunCorePorts = 0;
    gGunAutoDevice = 0;
    gGunPadPort = -1;
    gGunTriggerOnly = false;
    gGunSecondIsA = false;
    gGunSecondAfterFirst = false;
    gGunSecondOnPad = -1;
    gGunsRead = 0;
}

bool consoleGuns() {
    for (const unsigned d : gGunDevice)
        if (d) return true;
    return false;
}

// The port gun `n` goes into, where the console puts the guns in: its own,
// after the controllers or before them as whoever started the game decides
// (lightgun::portsFor).
int gunPortOf(int n) { return gGunFirstPort + static_cast<int>(gGunPort[n]); }

// THE PAD A PORT HOLDS: player p's controller is in port gPadFirstPort + p,
// so every player's own unless a gun started a game whose guns then go first
// (lightgun::portsFor) or a Wii Remote started a Wii game (tellRemotePorts).
// None for a port before the controllers.
const PadState& padAt(unsigned port) {
    static const PadState kNone{};
    const int p = static_cast<int>(port) - gPadFirstPort;
    return p >= 0 && p < kMaxPorts ? gPads[p] : kNone;
}

// Dolphin's id for a real Wii Remote: a subclass of NONE, so never mask it to
// its base type (DolphinLibretro/Input.cpp, RETRO_DEVICE_REAL_WIIMOTE).
constexpr unsigned kRealWiiRemote = (6u << 8) | RETRO_DEVICE_NONE;

// WHOEVER PRESSED PLAY LEADS, a Wii Remote too (#873): port 1 is a Remote's
// when one started the game, and the pads' ports begin after it (padAt), in the
// console's order. A pad with no port left sits the game out. Every other port
// is a Remote's: one that connects mid-game takes the first that is free.
void tellRemotePorts(unsigned ports, unsigned players,
                     const std::function<void(unsigned, unsigned)>& tell) {
    const unsigned first = gRemoteLeads ? 1 : 0;
    const unsigned pads =
        std::min({players, static_cast<unsigned>(gRemotePads), ports - std::min(first, ports)});
    gPadFirstPort = static_cast<int>(first);
    for (unsigned p = 0; p < ports; ++p)
        tell(p, p >= first && p < first + pads ? gPadDevice : kRealWiiRemote);
    std::fprintf(stderr,
                 "[input] %s%u pad port(s) holding device %u, %u real Wii Remote port(s)\n",
                 first ? "started by a Wii Remote, which has port 1: " : "", pads, gPadDevice,
                 ports - pads);
}

// The port of the pad beside gun 1 (lightgun::Takes::padPort), counted from
// player 1's controller's port, or -1.
int padBesidePort() { return gGunPadPort < 0 ? -1 : gPadFirstPort + gGunPadPort; }

// Whether gun `n`'s port is told its device as the game loads: the gun is
// plugged in, or gun 1's port where gun 2's device hangs from it and gun 2 is.
bool gunWantedAtLoad(int n) {
    if ((gGunsAtLoad >> n) & 1u) return true;
    return n == 0 && gGunSecondAfterFirst && (gGunsAtLoad >> 1) & 1u;
}

unsigned gunDeviceAtLoad(unsigned port) {
    for (int n = 0; n < lightgun::kMaxGuns; ++n)
        if (gGunDevice[n] && gunPortOf(n) == static_cast<int>(port) && gunWantedAtLoad(n) &&
            (offers(port, gGunDevice[n]) || unnamedPort(port)))
            return gGunDevice[n];
    return 0;
}

bool gunsAtLoad() {
    for (int n = 0; n < lightgun::kMaxGuns; ++n)
        if (gGunDevice[n] && (gGunsAtLoad >> n) & 1u) return true;
    return false;
}

// Whether gun `n` waits for its trigger, in a home game a gun did not start
// or in the port of the pad beside gun 1, and has not pulled it yet
// (Core::gunWaits).
bool gunWaiting(int n) { return ((gGunsWait & ~gGunsLetIn) >> n) & 1u; }

// THE PORT GUN `n` ANSWERS ON, or -1: where the console put the guns in, the
// gun's own port (gunPortOf: on the 3DO where whoever started the game put
// it), while that port holds the gun's device; where the core did,
// the n-th of the ports the core reads a light gun from, counted from port 1,
// so gun 1 is Duck Hunt's Zapper in port 2. None while the gun waits for its
// trigger.
int portOfGun(int n) {
    if (n < 0 || n >= lightgun::kMaxGuns || gunWaiting(n)) return -1;
    if (consoleGuns()) {
        const int p = gunPortOf(n);
        return gGunDevice[n] && p >= 0 && p < kMaxPorts && gPortDevice[p] == gGunDevice[n] ? p
                                                                                           : -1;
    }
    if (!gGunCorePorts) return -1;
    for (int p = 0; p < kMaxPorts; ++p)
        if ((gGunsRead >> p) & 1u && n-- == 0) return p;
    return -1;
}

// And the other way: which gun answers on `port`, or -1.
int gunAt(unsigned port) {
    for (int n = 0; n < lightgun::kMaxGuns; ++n)
        if (portOfGun(n) == static_cast<int>(port)) return n;
    return -1;
}

// THE PLAYER WHOSE CONTROLLER `port` HOLDS, for the rumble and the motion
// sensors a core asks of a port (#149, #670): player p's is in port
// gPadFirstPort + p (padAt), and a port a light gun answers on holds no
// controller, so what the core asks of it reaches no pad. -1 for none. Every
// player's own port in a game with no gun in it.
int playerAt(unsigned port) {
    if (gunAt(port) >= 0) return -1;
    const int p = static_cast<int>(port) - gPadFirstPort;
    return p >= 0 && p < kMaxPorts ? p : -1;
}

// GUN 1 ALSO PRESSES THE PAD BESIDE IT (#575 rule 4): in a gun game whose
// gun 1 answers on another port than the pad its game reads beside the gun,
// that pad is pressed by gun 1's buttons (lightgun::padPresses) as well as
// by its own player's; and where that pad is not in player 1's port (a
// Master System's, in port 2), by player 1's own pad too, which has no port
// of its own then, so a real pad keeps working. Gun 2 presses no pad, and a
// pad port holding a gun is no pad: the Master System's port 2 is gun 2's
// once its own trigger brings it in, and the pad's until then
// (lightgun::gunsWaitForTrigger). Nothing in a game whose core read no
// gun, nor while gun 1's port holds no gun: there a gun does nothing (rule
// 3).
uint32_t gunPresses(unsigned port) {
    const int beside = padBesidePort();
    if (beside < 0 || port != static_cast<unsigned>(beside) || gunAt(port) >= 0) return 0;
    if (portOfGun(0) < 0) return 0;
    uint32_t pressed = port != static_cast<unsigned>(gPadFirstPort) ? gPads[0].buttons : 0;
    if (gGuns[0].present)
        pressed |= lightgun::padPresses(gGuns[0].buttons, gGunTriggerOnly, gGunSecondIsA);
    return pressed;
}

// Once per game, like the rotation line. Cleared in loadGame.
bool gInputDescriptorsLogged = false;

// EACH PORT'S BUTTONS AS THE CORE LAST DECLARED THEM (Core::inputDescriptors),
// copied, since the core's array and its strings are its own. A core may
// declare the same again mid-game (MAME 2003-Plus does when a port is
// plugged in), which leaves the version where it was.
std::vector<InputDescriptor> gDescriptors[kMaxPorts];
unsigned gDescriptorsVersion = 0;

// THE KEYS HELD ON THE CORE'S KEYBOARD (Core::setKey), port 0 only. No real
// keyboard reaches a core: the console's keyboard is player 1's pad
// (play.cpp), and the one key ever pressed here is a MAME's menu key
// (arcadesettings.h).
std::bitset<RETROK_LAST> gKeys;

// AND THE CORE'S OWN KEYBOARD CALLBACK, for a core that is told of keys as
// they go down and up (RETRO_ENVIRONMENT_SET_KEYBOARD_CALLBACK) rather than
// asking whether one is held: MAME 0.289 hears keys only this way
// (retro_keyboard_event in its libretro.cpp at our pin), MAME 2003-Plus only
// by asking. Told of each change Core::setKey makes. The core's, so it goes
// when the core does.
retro_keyboard_event_t gKeyboardEvent = nullptr;

// FORK (phones): the finger on the picture (Core::setPointer), port 0 only, in
// libretro's pointer units: -0x7fff at the left or top of the frame, 0x7fff at the
// right or bottom.
bool gPointerDown = false;
int16_t gPointerX = 0, gPointerY = 0;

void releaseKeys() {
    gKeys.reset();
    gPointerDown = false;
}

void forgetKeyboard() { gKeyboardEvent = nullptr; }

void setDescriptors(std::vector<InputDescriptor> (&now)[kMaxPorts]) {
    if (std::equal(std::begin(now), std::end(now), std::begin(gDescriptors))) return;
    for (int p = 0; p < kMaxPorts; ++p) gDescriptors[p] = std::move(now[p]);
    ++gDescriptorsVersion;
}

void keepDescriptors(const retro_input_descriptor* d) {
    std::vector<InputDescriptor> now[kMaxPorts];
    bool lever[kMaxPorts] = {}, leftAxis[kMaxPorts] = {};
    for (const auto* e = d; e && e->description; ++e) {
        if (e->port >= kMaxPorts) continue;
        if (e->device == RETRO_DEVICE_JOYPAD && e->id >= RETRO_DEVICE_ID_JOYPAD_UP &&
            e->id <= RETRO_DEVICE_ID_JOYPAD_RIGHT)
            lever[e->port] = true;
        if (e->device == RETRO_DEVICE_ANALOG && e->index == RETRO_DEVICE_INDEX_ANALOG_LEFT)
            leftAxis[e->port] = true;
    }
    for (int p = 0; p < kMaxPorts; ++p) gStickIsLever[p] = lever[p] && !leftAxis[p];
    for (; d && d->description; ++d) {
        if (d->port >= kMaxPorts || d->device != RETRO_DEVICE_JOYPAD || d->index != 0 ||
            d->id > RETRO_DEVICE_ID_JOYPAD_R3)
            continue;
        now[d->port].push_back({d->id, d->description});
    }
    setDescriptors(now);
}

void clearInputDescriptors() { keepDescriptors(nullptr); }

// RetroPad ids as a person says them, for the input descriptor log. The order
// is libretro's own and matches cab::Button.
const char* padIdName(unsigned id) {
    switch (id) {
        case RETRO_DEVICE_ID_JOYPAD_B: return "B";
        case RETRO_DEVICE_ID_JOYPAD_Y: return "Y";
        case RETRO_DEVICE_ID_JOYPAD_SELECT: return "Select";
        case RETRO_DEVICE_ID_JOYPAD_START: return "Start";
        case RETRO_DEVICE_ID_JOYPAD_UP: return "Up";
        case RETRO_DEVICE_ID_JOYPAD_DOWN: return "Down";
        case RETRO_DEVICE_ID_JOYPAD_LEFT: return "Left";
        case RETRO_DEVICE_ID_JOYPAD_RIGHT: return "Right";
        case RETRO_DEVICE_ID_JOYPAD_A: return "A";
        case RETRO_DEVICE_ID_JOYPAD_X: return "X";
        case RETRO_DEVICE_ID_JOYPAD_L: return "L (shoulder)";
        case RETRO_DEVICE_ID_JOYPAD_R: return "R (shoulder)";
        case RETRO_DEVICE_ID_JOYPAD_L2: return "L2 (trigger)";
        case RETRO_DEVICE_ID_JOYPAD_R2: return "R2 (trigger)";
        case RETRO_DEVICE_ID_JOYPAD_L3: return "L3 (stick click)";
        case RETRO_DEVICE_ID_JOYPAD_R3: return "R3 (stick click)";
        default: return nullptr;
    }
}

void inputPoll(void) {}

int16_t inputState(unsigned port, unsigned device, unsigned index, unsigned id) {
    // The console's second socket with the adapter in, player 2's copy
    // (multitap.h); any other port is itself.
    if (const int copy = multitap::copyOf(port); copy >= 0) port = static_cast<unsigned>(copy);
    if (port >= kMaxPorts) return 0;
    multitap::read(port);
    const PadState& pad = padAt(port);
    if (device == RETRO_DEVICE_JOYPAD) {
        // A LIGHT GUN'S PRESSES ON A PAD: gun 1's on the pad beside it
        // (gunPresses, rule 4), and in a light-gun game a gun's Start and coin
        // on its player's pad, the rear left and rear right buttons, for a
        // core that takes them from nowhere else (Core::setGuns, MAME 0.289).
        // A pad's own A and Y the other way round where the core reads them
        // so (gSwapAAndY: OpenCDi). And the left stick as the lever, where
        // the core leaves it idle (gLeverOnStick: Flycast's arcade boards),
        // never in a light-gun game, where Flycast aims with it.
        uint32_t own = gSwapAAndY ? swapAAndY(pad.buttons) : pad.buttons;
        if (gLeverOnStick && gStickIsLever[port] && !consoleGuns())
            own |= leverFromStick(pad.leftX, pad.leftY);
        uint32_t buttons = own | gunPresses(port);
        if (gGunStartOnPad) {
            if (const int n = gunAt(port); n >= 0) {
                if (gGuns[n].buttons & lightgun::kStart)
                    buttons |= 1u << RETRO_DEVICE_ID_JOYPAD_START;
                if (gGuns[n].buttons & lightgun::kCoin)
                    buttons |= 1u << RETRO_DEVICE_ID_JOYPAD_SELECT;
            }
        }
        // And the gun in this port's second button, as this pad's button the
        // core takes it from (lightgun::Takes::secondOnPad): OpenCDi's button
        // 2. Only while the gun is in (gunAt).
        if (gGunSecondOnPad >= 0)
            if (const int n = gunAt(port); n >= 0 && (gGuns[n].buttons & lightgun::kSecond))
                buttons |= 1u << gGunSecondOnPad;
        if (id == RETRO_DEVICE_ID_JOYPAD_MASK) return static_cast<int16_t>(buttons);
        return (buttons >> id) & 1;
    }
    if (device == RETRO_DEVICE_ANALOG) {
        // HOW FAR A TRIGGER IS PRESSED. A third index, and it is NOT a stick:
        // its `id` is a joypad button id rather than an axis, so L2 is 12 and
        // R2 is 13. Flycast asks for exactly these two, because the
        // Dreamcast's triggers are analogue.
        //
        // THIS USED TO RETURN THE RIGHT STICK'S Y AXIS. The old line tested
        // only for the LEFT index and treated everything else as the right
        // stick, so "how far is the left trigger pressed" was answered with
        // where the right stick was sitting. Two faults in one: the triggers
        // could not be pressed, and the right stick drove them.
        //
        // AND IT WAS WORSE THAN RETURNING NOTHING, which is the part worth
        // remembering. Flycast reads the analogue value FIRST and only falls
        // back to the digital L2/R2 bit when that value is zero — so the
        // reference implementation, which answers this index with a plain 0,
        // works by taking the fallback. A real pad's right stick rests a few
        // hundred counts off centre, that is not zero, and a non-zero answer
        // means "the trigger is very slightly pressed" and suppresses the
        // fallback entirely. Found 2026-09-19 by MMagTech, who said the
        // shoulder buttons did not work and was right.
        if (index == RETRO_DEVICE_INDEX_ANALOG_BUTTON) {
            const float t = id == RETRO_DEVICE_ID_JOYPAD_L2   ? pad.leftTrigger
                            : id == RETRO_DEVICE_ID_JOYPAD_R2 ? pad.rightTrigger
                                                              : 0.0f;
            // Anything else the core asks about here is an ordinary button,
            // which is pressed or it is not.
            if (id != RETRO_DEVICE_ID_JOYPAD_L2 && id != RETRO_DEVICE_ID_JOYPAD_R2)
                return ((pad.buttons >> id) & 1u) ? 32767 : 0;
            return static_cast<int16_t>(std::clamp(t, 0.0f, 1.0f) * 32767.0f);
        }
        // Sticks. Only the two indices that ARE sticks, and only the two ids
        // that are axes — the old fall-through is what caused the above.
        if (index != RETRO_DEVICE_INDEX_ANALOG_LEFT &&
            index != RETRO_DEVICE_INDEX_ANALOG_RIGHT)
            return 0;
        if (id != RETRO_DEVICE_ID_ANALOG_X && id != RETRO_DEVICE_ID_ANALOG_Y) return 0;
        const float v = (index == RETRO_DEVICE_INDEX_ANALOG_LEFT)
                            ? (id == RETRO_DEVICE_ID_ANALOG_X ? pad.leftX : pad.leftY)
                            : (id == RETRO_DEVICE_ID_ANALOG_X ? pad.rightX : pad.rightY);
        return static_cast<int16_t>(std::clamp(v, -1.0f, 1.0f) * 32767.0f);
    }
    if (device == RETRO_DEVICE_KEYBOARD)
        return port == 0 && id < gKeys.size() && gKeys[id] ? 1 : 0;
    if (device == RETRO_DEVICE_POINTER && gunAt(port) >= 0) {
        // A LIGHT GUN AS LIBRETRO'S POINTER (#821), in a port the core has
        // been told holds one (OpenCDi's): where it aims on the picture, as
        // the light gun's aim is answered, off it the pointer's own "none",
        // and the trigger as the pointer pressed. Its second button is the
        // pad's in the same port (the JOYPAD answer above). One pointer, the
        // gun: no other count.
        const GunState& gun = gGuns[gunAt(port)];
        switch (id) {
            case RETRO_DEVICE_ID_POINTER_X: return gun.onPicture ? gun.x : -0x8000;
            case RETRO_DEVICE_ID_POINTER_Y: return gun.onPicture ? gun.y : -0x8000;
            case RETRO_DEVICE_ID_POINTER_PRESSED:
                return (index == 0 && (gun.buttons & lightgun::kTrigger)) ? 1 : 0;
            case RETRO_DEVICE_ID_POINTER_COUNT: return gun.present ? 1 : 0;
            default: return 0;
        }
    }
    if (device == RETRO_DEVICE_POINTER && port == 0 && index == 0) {
        // FORK (phones): the finger on the picture (Core::setPointer), on
        // port 0 where no light gun aims there (#821 gives the gun the port).
        switch (id) {
            case RETRO_DEVICE_ID_POINTER_X: return gPointerX;
            case RETRO_DEVICE_ID_POINTER_Y: return gPointerY;
            case RETRO_DEVICE_ID_POINTER_PRESSED: return gPointerDown ? 1 : 0;
            case RETRO_DEVICE_ID_POINTER_COUNT: return gPointerDown ? 1 : 0;
            default: return 0;
        }
    }
    if (device == RETRO_DEVICE_LIGHTGUN && (gunAt(port) >= 0 || gGunCorePorts)) {
        // A LIGHT GUN (#575 rule 10), in a port the core has been told holds
        // one (Core::loadGame, Core::plugGun), or on a core that puts its own
        // gun in (lightgun::Takes::corePorts), wherever it reads one: the aim
        // on the picture or off it, and its buttons as the rule's table gives
        // them in a game; on a gun with only a trigger, its second and third
        // buttons are the pad's beside it instead (gunPresses). Where the
        // console put the gun in its own player's port, a pad in that port
        // keeps its Start, Select and D-pad, so a player who also holds a pad
        // can coin up and start with it (rule 4); where whoever started the
        // game orders the ports, a gun holds no player's port, so no pad
        // presses it. A gun that is away answers
        // off the picture with nothing pressed. Any other port, and every port
        // in a game that is no light-gun game on a core that puts no gun in
        // itself, answers nothing, as before there were guns.
        //
        // THE PORT IS NOTED as the core reads it: where the core puts its
        // guns in itself, that is how the console learns where they are
        // (portOfGun) and that the game is a gun game (Core::gunPortsRead).
        if (!((gGunsRead >> port) & 1u)) {
            gGunsRead |= 1u << port;
            std::fprintf(stderr, "[input] the core reads a light gun on port %u\n", port + 1);
        }
        static const GunState kAway{};
        const int n = gunAt(port);
        const GunState& gun = n >= 0 ? gGuns[n] : kAway;
        const uint16_t mine = gGunTriggerOnly
                                  ? static_cast<uint16_t>(gun.buttons & ~(lightgun::kSecond |
                                                                          lightgun::kThird))
                                  : gun.buttons;
        auto has = [&](uint16_t b) -> int16_t { return (mine & b) ? 1 : 0; };
        const bool ownPort = n >= 0 && gGunDevice[n] && !gGunOrderByStarter &&
                             port == static_cast<unsigned>(n);
        const uint32_t ownPad = ownPort ? pad.buttons : 0;
        auto padHas = [&](unsigned id) -> int16_t { return (ownPad >> id) & 1u; };
        switch (id) {
            case RETRO_DEVICE_ID_LIGHTGUN_SCREEN_X: return gun.onPicture ? gun.x : -0x8000;
            case RETRO_DEVICE_ID_LIGHTGUN_SCREEN_Y: return gun.onPicture ? gun.y : -0x8000;
            case RETRO_DEVICE_ID_LIGHTGUN_IS_OFFSCREEN: return gun.onPicture ? 0 : 1;
            case RETRO_DEVICE_ID_LIGHTGUN_TRIGGER: return has(lightgun::kTrigger);
            // The pump is the second button, and only that: never libretro's
            // RELOAD, a shot off the screen, which both MAMEs make a trigger
            // pull (docs/decisions/2026-11-28-light-gun-pump-is-the-second-
            // button.md). A game reloads as on the cabinet, by the trigger
            // aimed off the picture.
            case RETRO_DEVICE_ID_LIGHTGUN_AUX_A: return has(lightgun::kSecond);
            // The GunCon's B is its Start too, which it has none of
            // (lightgun::Takes::startIsB).
            case RETRO_DEVICE_ID_LIGHTGUN_AUX_B:
                return has(lightgun::kThird) | (gGunStartIsB ? has(lightgun::kStart) : 0);
            case RETRO_DEVICE_ID_LIGHTGUN_START:
                return has(lightgun::kStart) | padHas(RETRO_DEVICE_ID_JOYPAD_START);
            case RETRO_DEVICE_ID_LIGHTGUN_SELECT:
                return has(lightgun::kCoin) | padHas(RETRO_DEVICE_ID_JOYPAD_SELECT);
            case RETRO_DEVICE_ID_LIGHTGUN_DPAD_UP:
                return has(lightgun::kUp) | padHas(RETRO_DEVICE_ID_JOYPAD_UP);
            case RETRO_DEVICE_ID_LIGHTGUN_DPAD_DOWN:
                return has(lightgun::kDown) | padHas(RETRO_DEVICE_ID_JOYPAD_DOWN);
            case RETRO_DEVICE_ID_LIGHTGUN_DPAD_LEFT:
                return has(lightgun::kLeft) | padHas(RETRO_DEVICE_ID_JOYPAD_LEFT);
            case RETRO_DEVICE_ID_LIGHTGUN_DPAD_RIGHT:
                return has(lightgun::kRight) | padHas(RETRO_DEVICE_ID_JOYPAD_RIGHT);
            // The fourth button (AUX_C) is none of the gun's, RELOAD is the
            // pump's no longer (above), and the relative X and Y and Pause
            // are libretro's old names, which no gun here answers.
            default: return 0;
        }
    }
    return 0;
}

namespace {

// A PAD'S TILT, FOR A CORE THAT ASKS (#670): mGBA for a Game Boy Advance
// cartridge with a tilt or gyro sensor, Azahar for a 3DS game's motion. The
// sensors of the pad in that port (playerAt, tilt.h), with RetroArch's answers
// (its SDL3 driver, sdl3_joypad.c), so a core behaves as it does there: on
// is yes only when that pad has the sensor; the accelerometer in g, SDL's y
// and z swapped; the gyroscope in rad/s, y and z swapped and y negated. A pad
// with none answers no, and each core then keeps what it did before.
bool setSensorState(unsigned port, retro_sensor_action action, unsigned /*rate*/) {
    const int player = playerAt(port);
    switch (action) {
        case RETRO_SENSOR_ACCELEROMETER_ENABLE:
        case RETRO_SENSOR_GYROSCOPE_ENABLE: {
            const bool gyro = action == RETRO_SENSOR_GYROSCOPE_ENABLE;
            const bool on = tilt::set(player, gyro ? tilt::Sensor::Gyro : tilt::Sensor::Accel, true);
            std::fprintf(stderr, "[input] port %u asked for the %s: %s\n", port,
                         gyro ? "gyroscope" : "accelerometer",
                         on ? "on, from the pad there" : "no pad there has one");
            return on;
        }
        case RETRO_SENSOR_ACCELEROMETER_DISABLE: return tilt::set(player, tilt::Sensor::Accel, false);
        case RETRO_SENSOR_GYROSCOPE_DISABLE: return tilt::set(player, tilt::Sensor::Gyro, false);
        // No pad has a light sensor (mGBA asks, for a cartridge's solar sensor).
        case RETRO_SENSOR_ILLUMINANCE_DISABLE: return true;
        default: return false;
    }
}

float sensorInput(unsigned port, unsigned id) {
    const int player = playerAt(port);
    float v[3];
    if (id <= RETRO_SENSOR_ACCELEROMETER_Z) {
        if (!tilt::read(player, tilt::Sensor::Accel, v)) return 0.0f;
        const float g[3] = {v[0], v[2], v[1]};
        return g[id - RETRO_SENSOR_ACCELEROMETER_X] / SDL_STANDARD_GRAVITY;
    }
    if (id <= RETRO_SENSOR_GYROSCOPE_Z) {
        if (!tilt::read(player, tilt::Sensor::Gyro, v)) return 0.0f;
        const float r[3] = {v[0], -v[2], v[1]};
        return r[id - RETRO_SENSOR_GYROSCOPE_X];
    }
    return 0.0f;
}

}  // namespace

// The input calls of the environment callback. core.cpp's environment asks
// here before its own switch; nothing for any other call.
std::optional<bool> environmentInput(unsigned cmd, void* data) {
    switch (cmd) {
        case RETRO_ENVIRONMENT_GET_SENSOR_INTERFACE: {
            auto* sensors = static_cast<retro_sensor_interface*>(data);
            if (!sensors) return false;
            sensors->set_sensor_state = setSensorState;
            sensors->get_sensor_input = sensorInput;
            return true;
        }
        case RETRO_ENVIRONMENT_SET_KEYBOARD_CALLBACK:
            gKeyboardEvent = data ? static_cast<const retro_keyboard_callback*>(data)->callback
                                  : nullptr;
            return true;
        case RETRO_ENVIRONMENT_GET_RUMBLE_INTERFACE:
            // Every core that has motors, as RetroArch does (#149). Answered
            // even with the Settings switch off: the switch is applied at the
            // pad (rumble.cpp), so turning it on mid-game works at once. To
            // the pad in that port (playerAt), and to none in a light gun's.
            static_cast<retro_rumble_interface*>(data)->set_rumble_state =
                [](unsigned port, enum retro_rumble_effect effect, uint16_t strength) {
                    if (const int copy = multitap::copyOf(port); copy >= 0)
                        port = static_cast<unsigned>(copy);
                    const int player = playerAt(port);
                    if (player >= 0)
                        rumble::set(static_cast<unsigned>(player),
                                    effect == RETRO_RUMBLE_STRONG ? 0 : 1, strength);
                    return true;
                };
            return true;

        case RETRO_ENVIRONMENT_SET_CONTROLLER_INFO: {
            // It is the only place a core says how many ports it has, and
            // loadGame has to know: a core that is told about some of its
            // ports and not the rest can sit waiting for the rest forever.
            // The array is terminated by an entry with no types. The devices
            // each port offers are kept too, for a light gun (gunDeviceAtLoad).
            gCorePorts = 0;
            forgetPortOffers();
            if (const auto* info = static_cast<const retro_controller_info*>(data))
                for (; info[gCorePorts].types || info[gCorePorts].num_types; ++gCorePorts) {
                    if (gCorePorts >= kMaxPorts || !info[gCorePorts].types) continue;
                    for (unsigned t = 0; t < info[gCorePorts].num_types; ++t)
                        gPortOffers[gCorePorts].push_back(info[gCorePorts].types[t].id);
                }
            return true;
        }

        case RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS: {
            // WHAT EACH BUTTON ACTUALLY DOES IN THIS GAME, IN THE CORE'S OWN
            // WORDS. Accepted and thrown away until 2026-09-19, and throwing
            // it away is what made "the shoulder buttons do not work" an
            // unanswerable question: a RetroPad has sixteen ids, a real
            // machine has fewer, and the ones a core does not use are silent
            // by design rather than broken. The Dreamcast pad, for one, has no
            // shoulder BUTTONS at all — its L and R are analogue triggers —
            // so a press that does nothing is the correct behaviour and looks
            // identical to a bug.
            //
            // Printed once per game, port 0 only, and only for the joypad:
            // Flycast declares four ports and a mouse and a lightgun besides,
            // and a wall of those is not a diagnostic. Kept, every port and
            // every time, for a fight stick's layout (fightstick.h).
            keepDescriptors(static_cast<const retro_input_descriptor*>(data));
            if (gInputDescriptorsLogged) return true;
            const auto* d = static_cast<const retro_input_descriptor*>(data);
            if (!d) return true;
            std::string line;
            for (; d->description; ++d) {
                if (d->port != 0 || d->device != RETRO_DEVICE_JOYPAD) continue;
                if (d->index != 0) continue;
                const char* name = padIdName(d->id);
                if (!name) continue;
                if (!line.empty()) line += ", ";
                line += name;
                line += "=";
                line += d->description;
            }
            // The flag is set only once something was actually printed. A core
            // is free to call this more than once and to describe other ports
            // first, and latching on a call that said nothing about port 0
            // would silently throw away the one that does.
            if (line.empty()) return true;
            gInputDescriptorsLogged = true;
            std::fprintf(stderr, "[input] port 0: %s\n", line.c_str());
            // Say the silent ones too, because that is the half that answers
            // the question somebody actually asked.
            std::string unused;
            for (unsigned id = 0; id <= RETRO_DEVICE_ID_JOYPAD_R3; ++id) {
                const char* name = padIdName(id);
                if (!name) continue;
                bool found = false;
                for (const auto* e = static_cast<const retro_input_descriptor*>(data);
                     e->description; ++e) {
                    if (e->port == 0 && e->device == RETRO_DEVICE_JOYPAD &&
                        e->index == 0 && e->id == id) {
                        found = true;
                        break;
                    }
                }
                if (found) continue;
                if (!unused.empty()) unused += ", ";
                unused += name;
            }
            if (!unused.empty())
                std::fprintf(stderr, "[input] port 0 does nothing in this game: %s\n",
                             unused.c_str());
            return true;
        }

        default:
            return std::nullopt;
    }
}

}  // namespace corestate

using namespace corestate;

void Core::setPlayers(int n) {
    gPlayers = std::clamp(n, 1, kMaxPorts);
    if (gameLoaded_) multitap::joined(gPlayers);
    // A player who arrived mid-game: plug their port in now. libretro allows
    // it at any time, and it is what a person plugging a pad into the real
    // machine did. A port that already holds something (a light gun, a real
    // Wii Remote), or that is left to the core for its own gun, keeps it.
    if (!gameLoaded_ || !g.set_controller_port_device || gIsPs2) return;
    const unsigned ports = std::min(std::max(gCorePorts, 1u), static_cast<unsigned>(kMaxPorts));
    const unsigned want = std::min(static_cast<unsigned>(gPlayers), ports);
    for (unsigned n = 0; n < want; ++n) {
        // Player n's port: their own, or after the guns (lightgun::portsFor).
        const unsigned p = static_cast<unsigned>(gPadFirstPort) + n;
        if (p >= ports) break;
        if (gPortDevice[p] != RETRO_DEVICE_NONE || (gGunCorePorts >> p) & 1u) continue;
        g.set_controller_port_device(p, padDeviceAt(p));
        gPortDevice[p] = padDeviceAt(p);
        std::fprintf(stderr, "[input] controller plugged into port %u\n", p + 1);
    }
}

void Core::setPadDevice(unsigned device) {
    gPadDevice = device ? device : RETRO_DEVICE_JOYPAD;
}

void Core::setGuns(const lightgun::Takes& takes, bool gunGame, unsigned gunsPlugged,
                   bool startAndCoinOnPad, bool startedByGun, bool homeGame) {
    forgetGuns();
    if (gunGame)
        for (int n = 0; n < lightgun::kMaxGuns; ++n) {
            gGunDevice[n] = takes.port[n] < kMaxPorts ? takes.device[n] : 0;
            gGunPort[n] = takes.port[n];
        }
    const bool console = consoleGuns();
    gGunsWait = (console || takes.corePorts)
                    ? lightgun::gunsWaitForTrigger(takes, homeGame, startedByGun)
                    : 0;
    gGunsAtLoad = console ? gunsPlugged & ~gGunsWait : 0;
    gGunOrderByStarter = console && takes.orderByStarter;
    gGunStartedByGun = startedByGun;
    gGunStartOnPad = console && startAndCoinOnPad;
    gGunStartIsB = console && takes.startIsB;
    gGunSecondAfterFirst = console && takes.secondAfterFirst;
    gGunSecondOnPad = console ? takes.secondOnPad : -1;
    gGunCorePorts = takes.corePorts;
    gGunAutoDevice = takes.autoDevice;
    if (console || gGunCorePorts) {
        gGunPadPort = takes.padPort;
        gGunTriggerOnly = takes.triggerOnly;
        gGunSecondIsA = takes.secondIsA;
    }
}

unsigned Core::gunPortsRead() const { return gGunsRead; }

bool Core::gunWaits(int n) const { return n >= 0 && n < lightgun::kMaxGuns && gunWaiting(n); }

bool Core::letGunIn(int n) {
    if (!gunWaits(n)) return false;
    gGunsLetIn |= 1u << n;
    return true;
}

bool Core::gunsIn() const {
    constexpr unsigned kEvery = (1u << lightgun::kMaxGuns) - 1;
    return (gGunsWait & kEvery) != kEvery || gGunsLetIn != 0;
}

void Core::plugGun(int n) {
    if (!gameLoaded_ || n < 0 || n >= lightgun::kMaxGuns || !gGunDevice[n]) return;
    if (gunPortOf(n) < 0 || gunPortOf(n) >= kMaxPorts) return;
    // A gun waiting for its trigger is not in (gunWaits); but gun 1's port
    // holds its device as soon as gun 2's, hanging from it, is in, gun 1
    // answering nothing there until its own trigger (portOfGun).
    if (gunWaiting(n) && !(n == 0 && gGunSecondAfterFirst && !gunWaiting(1))) return;
    const unsigned p = static_cast<unsigned>(gunPortOf(n)), device = gGunDevice[n];
    // PLAYSTATION 2: a GunCon 2 into the gun's USB port, once (ps2.h).
    if (gIsPs2) {
        if (p > 1 || gPortDevice[p] == device) return;
        ps2::plugGun(static_cast<int>(p));
        gPortDevice[p] = device;
        return;
    }
    // A port past the ones the core names is told nothing, and the gun is in
    // it all the same (unnamedPort: MAME 0.289's player 2).
    const bool told = !unnamedPort(p);
    if (told && !g.set_controller_port_device) return;
    if (gPortDevice[p] == device || (told && !offers(p, device))) return;
    // Where whoever started the game orders the ports, never in place of a
    // controller: a pad that came mid-game into that port keeps it.
    if (gGunOrderByStarter && gPortDevice[p] != RETRO_DEVICE_NONE) return;
    // Gun 2's device hanging from gun 1's: gun 1's port first, as the core
    // needs, and gun 2's again after a new gun 1.
    if (n == 1 && gGunSecondAfterFirst) plugGun(0);
    // The controller that was in the port feels nothing more of the game's
    // rumble, which goes to no pad while a gun is there (playerAt).
    if (const int player = playerAt(p); player >= 0) {
        rumble::set(static_cast<unsigned>(player), 0, 0);
        rumble::set(static_cast<unsigned>(player), 1, 0);
    }
    if (told) g.set_controller_port_device(p, device);
    gPortDevice[p] = device;
    std::fprintf(stderr, "[input] light gun %d plugged into port %u%s\n", n + 1, p + 1,
                 told ? "" : ", told nothing: the core names no such port");
    if (n == 0 && gGunSecondAfterFirst && gPortDevice[gunPortOf(1)] == gGunDevice[1] &&
        !unnamedPort(static_cast<unsigned>(gunPortOf(1)))) {
        g.set_controller_port_device(static_cast<unsigned>(gunPortOf(1)), gGunDevice[1]);
        std::fprintf(stderr, "[input] light gun 2 told again, after gun 1\n");
    }
}

void Core::setGun(int n, const GunState& gun) {
    if (n < 0 || n >= lightgun::kMaxGuns) return;
    gGuns[n] = gun;
    // PLAYSTATION 2's GUNCON 2, gun n in USB port n, takes the aim as a share
    // of PCSX2's picture, 0 to 1, where libretro's numbers run -32767 to 32767
    // across it.
    if (gIsPs2) {
        auto share = [](int16_t v) { return (static_cast<float>(v) + 32767.0f) / 65534.0f; };
        ps2::setGun(n, gun.present, gun.onPicture, share(gun.x), share(gun.y), gun.buttons);
    }
}

int Core::gunAnswersTest() {
    int failures = 0;
    auto check = [&](bool ok, const char* what) {
        std::printf("  %s  %s\n", ok ? "ok  " : "FAIL", what);
        if (!ok) ++failures;
    };
    // A game of `core` and `kind` a gun started, loaded with both guns in,
    // each gun's port holding its device as loadGame leaves it, and no pad
    // pressed.
    auto load = [](const char* core, const char* slug, lightgun::Kind kind) {
        const lightgun::Takes t = lightgun::takes(core, slug, true, kind);
        shared().setGuns(t, true, 0b11u, lightgun::startAndCoinOnPad(core), true,
                         std::string(slug) != "arcade");
        for (unsigned& d : gPortDevice) d = RETRO_DEVICE_JOYPAD;
        for (int n = 0; n < lightgun::kMaxGuns; ++n)
            if (t.device[n]) gPortDevice[t.port[n]] = t.device[n];
        for (PadState& p : gPads) p = {};
        for (GunState& g : gGuns) g = {};
    };
    auto gun = [](int n, uint16_t buttons, int16_t x = 0, int16_t y = 0) {
        GunState g;
        g.present = g.onPicture = true;
        g.x = x;
        g.y = y;
        g.buttons = buttons;
        gGuns[n] = g;
    };
    auto pad = [](int port, unsigned id) { gPads[port].buttons = 1u << id; };
    auto lg = [](unsigned port, unsigned id) {
        return inputState(port, RETRO_DEVICE_LIGHTGUN, 0, id);
    };
    auto joy = [](unsigned port) {
        return static_cast<uint16_t>(
            inputState(port, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_MASK));
    };
    constexpr auto b = [](unsigned id) { return static_cast<uint16_t>(1u << id); };
    using lightgun::Kind;

    // FinalBurn Neo: each gun in its player's own port, with that pad's Start.
    load("fbneo_libretro", "arcade", Kind::Gun);
    gun(0, lightgun::kTrigger, -100, 200);
    gun(1, lightgun::kSecond);
    pad(0, RETRO_DEVICE_ID_JOYPAD_START);
    check(lg(0, RETRO_DEVICE_ID_LIGHTGUN_TRIGGER) && lg(0, RETRO_DEVICE_ID_LIGHTGUN_SCREEN_X) == -100 &&
              lg(0, RETRO_DEVICE_ID_LIGHTGUN_SCREEN_Y) == 200 &&
              lg(1, RETRO_DEVICE_ID_LIGHTGUN_AUX_A) && !lg(1, RETRO_DEVICE_ID_LIGHTGUN_RELOAD) &&
              !lg(1, RETRO_DEVICE_ID_LIGHTGUN_TRIGGER) && lg(0, RETRO_DEVICE_ID_LIGHTGUN_START) &&
              joy(0) == b(RETRO_DEVICE_ID_JOYPAD_START),
          "FinalBurn Neo: gun n answers on port n, its pump the second button and never the "
          "reload, player 1's pad's Start its Start, and the pad presses nothing more");

    // MAME 0.289: the gun in the pad's own port, its Start and coin the pad's too.
    load("mame_libretro", "arcade", Kind::Gun);
    gun(0, lightgun::kTrigger | lightgun::kStart | lightgun::kCoin);
    check(lg(0, RETRO_DEVICE_ID_LIGHTGUN_TRIGGER) &&
              joy(0) == (b(RETRO_DEVICE_ID_JOYPAD_START) | b(RETRO_DEVICE_ID_JOYPAD_SELECT)) &&
              joy(1) == 0,
          "MAME 0.289: the gun answers in its pad's port, and its Start and coin are that pad's "
          "Start and Select, and no other pad's");

    // MAME 0.289 NAMES ONE PORT, a pad (retro_set_inputs at our pin), and
    // reads player 2's gun on port 2 all the same: port 2 holds gun 2 as the
    // game loads, told nothing, and a gun 2 plugged in mid-game goes in there
    // the same way (Virtua Cop on the A9, 2026-11-29, where gun 2 coined and
    // started nothing). Each port laid out as loadGame lays it, one player.
    {
        const lightgun::Takes t = lightgun::takes("mame_libretro", "arcade", true, Kind::Gun);
        const unsigned corePortsBefore = gCorePorts;
        auto loadMame = [&](unsigned plugged) {
            gCorePorts = 1;
            gPortOffers[0] = {RETRO_DEVICE_JOYPAD, RETRO_DEVICE_KEYBOARD, RETRO_DEVICE_NONE};
            shared().setGuns(t, true, plugged, lightgun::startAndCoinOnPad("mame_libretro"), true,
                             false);
            for (unsigned port = 0; port < kMaxPorts; ++port)
                gPortDevice[port] = gunDeviceAtLoad(port);
            for (PadState& p : gPads) p = {};
            for (GunState& g : gGuns) g = {};
        };
        loadMame(0b11u);
        gun(1, lightgun::kTrigger | lightgun::kStart | lightgun::kCoin);
        check(gunDeviceAtLoad(1) == RETRO_DEVICE_JOYPAD &&
                  lg(1, RETRO_DEVICE_ID_LIGHTGUN_TRIGGER) &&
                  joy(1) == (b(RETRO_DEVICE_ID_JOYPAD_START) | b(RETRO_DEVICE_ID_JOYPAD_SELECT)) &&
                  !lg(0, RETRO_DEVICE_ID_LIGHTGUN_TRIGGER) && joy(0) == 0,
              "MAME 0.289, both guns in as the game loads: gun 2 answers on port 2, which the "
              "core does not name, its Start and coin player 2's, and nothing of it on port 1");
        loadMame(0b01u);
        const bool notAtLoad = gPortDevice[1] == RETRO_DEVICE_NONE;
        shared().gameLoaded_ = true;
        shared().plugGun(1);
        shared().gameLoaded_ = false;
        gun(1, lightgun::kTrigger | lightgun::kStart);
        check(notAtLoad && gPortDevice[1] == RETRO_DEVICE_JOYPAD &&
                  lg(1, RETRO_DEVICE_ID_LIGHTGUN_TRIGGER) &&
                  joy(1) == b(RETRO_DEVICE_ID_JOYPAD_START),
              "and gun 2 plugged in mid-game goes into port 2 the same way, told nothing");
        gCorePorts = corePortsBefore;
        forgetPortOffers();
    }

    // The GunCon: the pump A alone, Start and the front right B.
    load("pcsx_rearmed", "psx", Kind::Gun);
    gun(0, lightgun::kSecond);
    const bool pumpA = lg(0, RETRO_DEVICE_ID_LIGHTGUN_AUX_A) && !lg(0, RETRO_DEVICE_ID_LIGHTGUN_RELOAD);
    gun(0, lightgun::kStart);
    const bool startB = lg(0, RETRO_DEVICE_ID_LIGHTGUN_AUX_B) && !lg(0, RETRO_DEVICE_ID_LIGHTGUN_AUX_A);
    gun(0, lightgun::kThird);
    const bool thirdB = lg(0, RETRO_DEVICE_ID_LIGHTGUN_AUX_B);
    check(pumpA && startB && thirdB && joy(0) == 0,
          "the GunCon: the pump is A and never the reload, Start and the front right are B, and "
          "no pad is pressed");
    load("pcsx_rearmed", "psx", Kind::Justifier);
    gun(0, lightgun::kStart | lightgun::kSecond);
    check(lg(0, RETRO_DEVICE_ID_LIGHTGUN_START) && lg(0, RETRO_DEVICE_ID_LIGHTGUN_AUX_A) &&
              !lg(0, RETRO_DEVICE_ID_LIGHTGUN_RELOAD) && !lg(0, RETRO_DEVICE_ID_LIGHTGUN_AUX_B),
          "Konami's gun: Start is Start, the pump its side button and never the reload");

    // The Super Scope in port 2, beside player 1's pad in port 1.
    load("snes9x", "snes", Kind::Gun);
    gun(0, lightgun::kTrigger | lightgun::kStart | lightgun::kLeft, 300, -300);
    gun(1, lightgun::kStart | lightgun::kCoin);
    pad(1, RETRO_DEVICE_ID_JOYPAD_SELECT);
    check(lg(1, RETRO_DEVICE_ID_LIGHTGUN_TRIGGER) && lg(1, RETRO_DEVICE_ID_LIGHTGUN_SCREEN_X) == 300 &&
              lg(1, RETRO_DEVICE_ID_LIGHTGUN_START) && !lg(0, RETRO_DEVICE_ID_LIGHTGUN_TRIGGER) &&
              !lg(1, RETRO_DEVICE_ID_LIGHTGUN_SELECT),
          "the Super Scope: gun 1 answers on port 2, and player 2's pad presses nothing of it");
    check(joy(0) == (b(RETRO_DEVICE_ID_JOYPAD_START) | b(RETRO_DEVICE_ID_JOYPAD_LEFT)) &&
              !lg(2, RETRO_DEVICE_ID_LIGHTGUN_START),
          "gun 1's Start and D-pad press player 1's pad in port 1, and never its trigger; gun 2 "
          "presses nothing and plays no Super Scope");
    pad(0, RETRO_DEVICE_ID_JOYPAD_B);
    gGuns[0].present = false;
    check(joy(0) == b(RETRO_DEVICE_ID_JOYPAD_B),
          "a real pad in port 1 keeps working, and a gun 1 that went presses nothing");

    // Two Justifiers, in ports 2 and 3; the pump the second button alone.
    load("snes9x", "snes", Kind::Justifier);
    gun(0, lightgun::kTrigger);
    gun(1, lightgun::kSecond);
    check(lg(1, RETRO_DEVICE_ID_LIGHTGUN_TRIGGER) && lg(2, RETRO_DEVICE_ID_LIGHTGUN_AUX_A) &&
              !lg(2, RETRO_DEVICE_ID_LIGHTGUN_RELOAD) && !lg(2, RETRO_DEVICE_ID_LIGHTGUN_TRIGGER),
          "the Justifiers: gun 1 in port 2, gun 2 in port 3, the pump the second button and "
          "never the reload, a shot off the picture reloading");

    // The rifle has only a trigger: the pump and front right are the pad's.
    load("snes9x", "snes", Kind::MacsRifle);
    gun(0, lightgun::kSecond | lightgun::kThird);
    check(joy(0) == (b(RETRO_DEVICE_ID_JOYPAD_A) | b(RETRO_DEVICE_ID_JOYPAD_B)) &&
              !lg(1, RETRO_DEVICE_ID_LIGHTGUN_AUX_A) && !lg(1, RETRO_DEVICE_ID_LIGHTGUN_RELOAD),
          "the M.A.C.S. rifle: the pump and front right press the pad's A and B, not the rifle");
    gun(0, lightgun::kSecond);
    check(joy(0) == b(RETRO_DEVICE_ID_JOYPAD_A), "and the pump alone is the pad's A");

    // THE LIGHT PHASER, a Master System game a gun started with both guns
    // plugged in, Genesis Plus GX offering the Phaser on ports 1 and 2: gun 1
    // in port 1, and port 2 the pad beside it until gun 2's own trigger
    // (lightgun::gunsWaitForTrigger). Ports as loadGame lays them out, then
    // plugGun each frame as followGunsInGame calls it, the core's
    // retro_set_controller_port_device a stand-in noting each port it is told.
    {
        const lightgun::Takes t = lightgun::takes("genesis_plus_gx", "sms", true, Kind::Gun);
        const unsigned corePortsBefore = gCorePorts;
        gCorePorts = 2;
        for (unsigned port = 0; port < 2; ++port)
            gPortOffers[port] = {RETRO_DEVICE_JOYPAD, t.device[0]};
        shared().setGuns(t, true, 0b11u, false, true, true);
        const bool atLoad = gunDeviceAtLoad(0) == t.device[0] && gunDeviceAtLoad(1) == 0 &&
                            padBesidePort() == 1;
        for (unsigned& d : gPortDevice) d = RETRO_DEVICE_NONE;
        gPortDevice[0] = t.device[0];
        gPortDevice[1] = RETRO_DEVICE_JOYPAD;   // the pad beside the light gun
        for (PadState& p : gPads) p = {};
        gun(0, lightgun::kTrigger | lightgun::kSecond);
        gun(1, lightgun::kTrigger);
        pad(0, RETRO_DEVICE_ID_JOYPAD_A);
        static unsigned told;
        told = 0;
        g.set_controller_port_device = [](unsigned port, unsigned) { told |= 1u << port; };
        shared().gameLoaded_ = true;
        shared().plugGun(1);
        check(atLoad && told == 0 && gPortDevice[1] == RETRO_DEVICE_JOYPAD &&
                  shared().gunWaits(1) && !shared().gunWaits(0) && shared().gunsIn() &&
                  lg(0, RETRO_DEVICE_ID_LIGHTGUN_TRIGGER) &&
                  !lg(0, RETRO_DEVICE_ID_LIGHTGUN_AUX_A) &&
                  !lg(1, RETRO_DEVICE_ID_LIGHTGUN_TRIGGER) &&
                  joy(1) == (b(RETRO_DEVICE_ID_JOYPAD_B) | b(RETRO_DEVICE_ID_JOYPAD_A)),
              "the Light Phaser, both guns plugged in: gun 1 in port 1, port 2 the pad beside "
              "it, its pump that pad's B, which player 1's own pad presses too, and gun 2 "
              "waiting for its own trigger, in no port and answering nothing");
        const bool came = shared().letGunIn(1);
        shared().plugGun(1);
        check(came && told == 0b10u && gPortDevice[1] == t.device[1] &&
                  lg(1, RETRO_DEVICE_ID_LIGHTGUN_TRIGGER) &&
                  lg(0, RETRO_DEVICE_ID_LIGHTGUN_TRIGGER) && joy(1) == 0,
              "gun 2's trigger brings it into port 2 for the rest of the game, answering "
              "there, and from then neither gun nor player 1 presses a pad there");
        shared().gameLoaded_ = false;
        g.set_controller_port_device = nullptr;
        gCorePorts = corePortsBefore;
        forgetPortOffers();
    }

    // The Zapper, put in by FCEUmm itself: gun 1 answers where the core reads one.
    {
        const lightgun::Takes t = lightgun::takes("fceumm", "nes", true, Kind::Gun);
        shared().setGuns(t, true, 0b11u, false, true, true);
        for (unsigned& d : gPortDevice) d = RETRO_DEVICE_JOYPAD;
        for (PadState& p : gPads) p = {};
        gun(0, lightgun::kTrigger | lightgun::kSecond);
        const bool trigger = lg(1, RETRO_DEVICE_ID_LIGHTGUN_TRIGGER);
        check(trigger && !lg(1, RETRO_DEVICE_ID_LIGHTGUN_AUX_A) && shared().gunPortsRead() == 0b10u &&
                  joy(0) == b(RETRO_DEVICE_ID_JOYPAD_B),
              "the Zapper: gun 1 answers on port 2, where FCEUmm reads it, and its pump is "
              "player 1's pad's B");
    }

    // The 3DO started by a gun: gun 1 in port 1, player 1's controller in
    // port 2, as loadGame lays them out (lightgun::portsFor).
    {
        const lightgun::Takes t = lightgun::takes("opera", "3do", true, Kind::Gun);
        shared().setGuns(t, true, 0b01u, false, true, true);
        const lightgun::Ports at = lightgun::portsFor(gGunOrderByStarter, gGunStartedByGun, 1, 0b01u);
        gPadFirstPort = at.firstPad;
        gGunFirstPort = at.firstGun;
        for (unsigned& d : gPortDevice) d = RETRO_DEVICE_NONE;
        gPortDevice[0] = t.device[0];
        gPortDevice[1] = RETRO_DEVICE_JOYPAD;
        for (PadState& p : gPads) p = {};
        gun(0, lightgun::kTrigger | lightgun::kSecond);
        pad(0, RETRO_DEVICE_ID_JOYPAD_START);
        check(lg(0, RETRO_DEVICE_ID_LIGHTGUN_TRIGGER) && !lg(0, RETRO_DEVICE_ID_LIGHTGUN_START) &&
                  joy(1) == (b(RETRO_DEVICE_ID_JOYPAD_START) | b(RETRO_DEVICE_ID_JOYPAD_B)) &&
                  joy(0) == 0 && !shared().gunWaits(0),
              "the 3DO started by a gun: gun 1 in port 1, player 1's controller in port 2 with "
              "the gun's pump its B, and no controller pressing the gun");
        check(playerAt(0) == -1 && playerAt(1) == 0,
              "and the rumble and sensors a core asks of port 2 are player 1's controller's, "
              "and of the gun's port nobody's");
    }

    // WHOEVER STARTS A HOME GAME DECIDES (lightgun::gunsWaitForTrigger): a
    // PlayStation gun game loaded with gun 1 plugged in, the core offering
    // the GunCon in ports 1 and 2.
    {
        const lightgun::Takes t = lightgun::takes("pcsx_rearmed", "psx", false, Kind::Gun);
        for (unsigned port = 0; port < 2; ++port) gPortOffers[port] = {RETRO_DEVICE_JOYPAD, t.device[0]};
        shared().setGuns(t, true, 0b01u, false, false, true);
        const bool noGunAtLoad = gunDeviceAtLoad(0) == 0 && gunDeviceAtLoad(1) == 0 &&
                                 shared().gunWaits(0) && shared().gunWaits(1) && !shared().gunsIn();
        for (unsigned& d : gPortDevice) d = RETRO_DEVICE_JOYPAD;
        for (PadState& p : gPads) p = {};
        gun(0, lightgun::kTrigger | lightgun::kStart);
        pad(0, RETRO_DEVICE_ID_JOYPAD_B);
        check(noGunAtLoad && joy(0) == b(RETRO_DEVICE_ID_JOYPAD_B) &&
                  !lg(0, RETRO_DEVICE_ID_LIGHTGUN_TRIGGER) && playerAt(0) == 0,
              "started by a pad: every port holds its controller as it loads, player 1's pad "
              "answers in port 1 with its own rumble, and the gun is in no port and presses "
              "nothing");
        const bool came = shared().letGunIn(0);
        gPortDevice[0] = t.device[0];   // as plugGun then tells port 1
        check(came && !shared().gunWaits(0) && shared().gunWaits(1) && shared().gunsIn() &&
                  !shared().letGunIn(0) && lg(0, RETRO_DEVICE_ID_LIGHTGUN_TRIGGER) &&
                  playerAt(0) == -1 && joy(1) == 0,
              "gun 1's trigger brings it in, the GunCon answering in port 1 and its rumble "
              "nobody's, while gun 2 still waits for its own");
        shared().setGuns(t, true, 0b01u, false, true, true);
        check(gunDeviceAtLoad(0) == t.device[0] && !shared().gunWaits(0) && shared().gunsIn(),
              "started by a gun: the GunCon is in port 1 as the game loads");
        const lightgun::Takes arcade = lightgun::takes("fbneo_libretro", "arcade", false, Kind::Gun);
        for (unsigned port = 0; port < 2; ++port) gPortOffers[port] = {RETRO_DEVICE_JOYPAD, arcade.device[0]};
        shared().setGuns(arcade, true, 0b01u, false, false, false);
        check(gunDeviceAtLoad(0) == arcade.device[0] && !shared().gunWaits(0),
              "an arcade game has its gun in from the start, whoever started it");
        forgetPortOffers();
        const lightgun::Takes zapper = lightgun::takes("fceumm", "nes", false, Kind::Gun);
        shared().setGuns(zapper, true, 0b01u, false, false, true);
        for (unsigned& d : gPortDevice) d = RETRO_DEVICE_JOYPAD;
        for (PadState& p : gPads) p = {};
        gun(0, lightgun::kTrigger | lightgun::kSecond);
        const bool zapperWaits = !lg(1, RETRO_DEVICE_ID_LIGHTGUN_TRIGGER) && joy(0) == 0;
        shared().letGunIn(0);
        check(zapperWaits && lg(1, RETRO_DEVICE_ID_LIGHTGUN_TRIGGER) &&
                  joy(0) == b(RETRO_DEVICE_ID_JOYPAD_B),
              "Duck Hunt started by a pad: the Zapper FCEUmm put in answers nothing of gun 1, "
              "nor does gun 1 press the pad, until gun 1's trigger brings it in");
    }

    // PHILIPS CD-I (#821): OpenCDi's pointer in port 1, beside player 1's
    // own pad, which it reads too; button 2 that pad's Y. A and Y swapped,
    // as Core::load swaps them for OpenCDi.
    {
        load("opencdi", "philips-cd-i", Kind::Gun);
        gSwapAAndY = true;
        auto ptr = [](unsigned port, unsigned id) {
            return inputState(port, RETRO_DEVICE_POINTER, 0, id);
        };
        auto pressed = [&](unsigned id) { return inputState(0, RETRO_DEVICE_JOYPAD, 0, id); };
        gun(0, lightgun::kTrigger, -1200, 3400);
        check(gPortDevice[0] == RETRO_DEVICE_POINTER && ptr(0, RETRO_DEVICE_ID_POINTER_X) == -1200 &&
                  ptr(0, RETRO_DEVICE_ID_POINTER_Y) == 3400 &&
                  ptr(0, RETRO_DEVICE_ID_POINTER_PRESSED) == 1 && joy(0) == 0,
              "CD-i: gun 1 is the pointer in port 1, its aim on the picture, its trigger the "
              "pointer pressed (button 1), and no pad button");
        gun(0, lightgun::kSecond);
        check(ptr(0, RETRO_DEVICE_ID_POINTER_PRESSED) == 0 &&
                  pressed(RETRO_DEVICE_ID_JOYPAD_Y) == 1 && joy(0) == b(RETRO_DEVICE_ID_JOYPAD_Y),
              "CD-i: its pump is button 2, the Y of the pad in its own port, and nothing more");
        gun(0, lightgun::kThird | lightgun::kStart | lightgun::kUp);
        check(joy(0) == 0 && ptr(0, RETRO_DEVICE_ID_POINTER_PRESSED) == 0,
              "CD-i: its front right, Start and D-pad press nothing");
        gun(0, lightgun::kTrigger);
        gGuns[0].onPicture = false;
        check(ptr(0, RETRO_DEVICE_ID_POINTER_X) == -0x8000 &&
                  ptr(0, RETRO_DEVICE_ID_POINTER_Y) == -0x8000 &&
                  ptr(0, RETRO_DEVICE_ID_POINTER_PRESSED) == 1,
              "CD-i: off the picture the pointer is nowhere, its trigger still pressed");
        gun(0, 0);
        gun(1, lightgun::kTrigger | lightgun::kSecond);
        pad(0, RETRO_DEVICE_ID_JOYPAD_B);
        check(pressed(RETRO_DEVICE_ID_JOYPAD_B) == 1 && ptr(1, RETRO_DEVICE_ID_POINTER_PRESSED) == 0 &&
                  !lg(1, RETRO_DEVICE_ID_LIGHTGUN_TRIGGER) && joy(1) == 0,
              "CD-i: player 1's pad keeps working beside the gun, and gun 2 is in no port");
        gGuns[0].buttons = lightgun::kSecond;
        gPortDevice[0] = RETRO_DEVICE_JOYPAD;
        check(ptr(0, RETRO_DEVICE_ID_POINTER_PRESSED) == 0 && pressed(RETRO_DEVICE_ID_JOYPAD_Y) == 0,
              "CD-i: a gun not in its port, waiting for its trigger, is no pointer and presses "
              "no button 2");
        // THE CD-I's BUTTONS ON A PAD: a pad's south button (the RetroPad's
        // B) is OpenCDi's button 1, its east (A) button 2, OpenCDi's Y, and
        // its west (Y) both, OpenCDi's A.
        forgetGuns();
        auto only = [&](unsigned id) {
            pad(0, id);
            return static_cast<uint16_t>(joy(0));
        };
        check(only(RETRO_DEVICE_ID_JOYPAD_A) == b(RETRO_DEVICE_ID_JOYPAD_Y) &&
                  pressed(RETRO_DEVICE_ID_JOYPAD_Y) == 1 && pressed(RETRO_DEVICE_ID_JOYPAD_A) == 0,
              "CD-i: B on the pad (the RetroPad's A) reaches OpenCDi as button 2, its Y");
        check(only(RETRO_DEVICE_ID_JOYPAD_Y) == b(RETRO_DEVICE_ID_JOYPAD_A) &&
                  only(RETRO_DEVICE_ID_JOYPAD_B) == b(RETRO_DEVICE_ID_JOYPAD_B),
              "CD-i: X on the pad is both buttons, OpenCDi's A, and A button 1, its B");
        gSwapAAndY = false;
        check(only(RETRO_DEVICE_ID_JOYPAD_A) == b(RETRO_DEVICE_ID_JOYPAD_A),
              "and every other core reads A as A");
    }

    // A port whose device is no longer the gun's answers nothing of it.
    load("snes9x", "snes", Kind::Gun);
    gun(0, lightgun::kTrigger | lightgun::kStart);
    gPortDevice[1] = RETRO_DEVICE_JOYPAD;
    check(!lg(1, RETRO_DEVICE_ID_LIGHTGUN_TRIGGER) && joy(0) == 0,
          "a gun whose port holds no gun answers nothing, and presses no pad");

    forgetGuns();
    for (unsigned& d : gPortDevice) d = RETRO_DEVICE_NONE;
    for (PadState& p : gPads) p = {};
    std::printf("%s\n", failures ? "light-gun answers test FAILED" : "light-gun answers test passed");
    return failures ? 1 : 0;
}

void Core::setRealRemotes(int pads, bool remoteLeads) {
    gRemotePads = pads;
    gRemoteLeads = remoteLeads;
}

const std::vector<InputDescriptor>& Core::inputDescriptors(int port) const {
    static const std::vector<InputDescriptor> none;
    return port >= 0 && port < kMaxPorts ? gDescriptors[port] : none;
}

unsigned Core::inputDescriptorsVersion() const { return gDescriptorsVersion; }

void Core::setPointer(bool down, float x, float y) {
    gPointerDown = down;
    gPointerX = static_cast<int16_t>(std::clamp(x * 2.0f - 1.0f, -1.0f, 1.0f) * 32767.0f);
    gPointerY = static_cast<int16_t>(std::clamp(y * 2.0f - 1.0f, -1.0f, 1.0f) * 32767.0f);
}

void Core::setKey(unsigned retrok, bool down) {
    if (retrok >= gKeys.size() || gKeys[retrok] == down) return;
    gKeys[retrok] = down;
    if (gKeyboardEvent) gKeyboardEvent(down, retrok, 0, 0);
}

void Core::declareButtons(const std::vector<InputDescriptor>& buttons) {
    std::vector<InputDescriptor> now[kMaxPorts];
    for (auto& port : now) port = buttons;
    setDescriptors(now);
}

void Core::setPad(int port, const PadState& pad) {
    if (port < 0 || port >= kMaxPorts) return;
    gPads[port] = pad;
    if (gIsPs2) {
        // A guitar's port is handed the guitar's state (guitar.h).
        const PadState s = ps2::guitar(port) ? guitar::ps2(port, pad) : pad;
        ps2::setPad(port, s.buttons, s.leftX, s.leftY, s.rightX, s.rightY, s.leftTrigger,
                    s.rightTrigger);
    }
}

}  // namespace cab
