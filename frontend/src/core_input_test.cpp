// --stick-lever-test: the left stick as a Naomi or Atomiswave board's lever in
// Flycast (#675, core_state.h's gLeverOnStick), with no core and no pad: what
// a game declares, set as Flycast declares it at our pin, and the joypad
// answered for a stick pushed this way or that.
//
// --wii-remote-leads-test: who has which port of a Wii game when a Wii Remote
// pressed Play and when a pad did (#873), with no core, no pad and no Remote.

#include "core.h"
#include "core_state.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>

#include <unistd.h>

#include "libretro.h"
#include "lightgun.h"
#include "wii.h"

namespace cab {

using namespace corestate;

int Core::stickLeverTest() {
    int failures = 0;
    auto check = [&](bool ok, const char* what) {
        std::printf("  %s  %s\n", ok ? "ok  " : "FAIL", what);
        if (!ok) ++failures;
    };
    constexpr auto b = [](unsigned id) { return static_cast<uint16_t>(1u << id); };
    const uint16_t up = b(RETRO_DEVICE_ID_JOYPAD_UP), down = b(RETRO_DEVICE_ID_JOYPAD_DOWN),
                   left = b(RETRO_DEVICE_ID_JOYPAD_LEFT), right = b(RETRO_DEVICE_ID_JOYPAD_RIGHT);
    // Player `port`'s pad: its stick where it is, and its buttons.
    auto stick = [](unsigned port, float x, float y, uint32_t buttons = 0) {
        for (PadState& p : gPads) p = {};
        gPads[port].leftX = x;
        gPads[port].leftY = y;
        gPads[port].buttons = buttons;
        return static_cast<uint16_t>(
            inputState(port, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_MASK));
    };
    // What Flycast declares for a port, as set_input_descriptors does at our
    // pin: a lever game's pad (Trigger Heart Exelica: a d-pad and buttons, no
    // axis), a driving game's (Crazy Taxi: the wheel on the left stick's X),
    // a light gun, and a Dreamcast pad (Analog X and Y).
    using Descs = std::vector<retro_input_descriptor>;
    auto declare = [](Descs v) {
        v.push_back({0, 0, 0, 0, nullptr});
        keepDescriptors(v.data());
    };
    auto lever = [](unsigned port) {
        return Descs{{port, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_UP, "UP"},
                     {port, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_LEFT, "LEFT"},
                     {port, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_B, "Shot"}};
    };
    forgetGuns();
    for (unsigned& d : gPortDevice) d = RETRO_DEVICE_JOYPAD;
    gLeverOnStick = true;

    declare(lever(0));
    check(stick(0, 0.8f, 0.0f) == right && stick(0, -0.8f, 0.0f) == left &&
              stick(0, 0.0f, -0.8f) == up && stick(0, 0.0f, 0.8f) == down,
          "a lever game: the stick pushed past half travel presses that direction");
    check(stick(0, 0.71f, -0.71f) == (right | up) && stick(0, -0.71f, 0.71f) == (left | down),
          "a lever game: a diagonal pushed all the way presses both directions");
    check(stick(0, 0.4f, -0.4f) == 0 && stick(0, 0.02f, -0.03f) == 0,
          "a lever game: the stick under half travel, or at rest, presses nothing");
    check(stick(0, 0.0f, 0.0f, right) == right && stick(0, -0.8f, 0.0f, right) == (left | right),
          "a lever game: the d-pad still presses as before, with the stick or without");
    check(inputState(0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_LEFT) == 1 &&
              inputState(0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_UP) == 0,
          "a lever game: asked one direction at a time, the same answer");

    declare(Descs{{0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_UP, "UP"},
             {0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_B, "Shift"},
             {0, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_LEFT, RETRO_DEVICE_ID_ANALOG_X,
              "Handle"}});
    check(stick(0, 0.8f, -0.8f) == 0 &&
              inputState(0, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_LEFT,
                         RETRO_DEVICE_ID_ANALOG_X) > 26000,
          "a game with an axis on the left stick: the stick steers and presses no direction");

    declare(Descs{{0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_UP, "D-Pad Up"},
             {0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_B, "A"},
             {0, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_LEFT, RETRO_DEVICE_ID_ANALOG_X,
              "Analog X"},
             {0, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_LEFT, RETRO_DEVICE_ID_ANALOG_Y,
              "Analog Y"}});
    check(stick(0, 0.8f, 0.0f) == 0, "a Dreamcast pad: the stick is its own, no direction");

    declare(Descs{{0, RETRO_DEVICE_LIGHTGUN, 0, RETRO_DEVICE_ID_LIGHTGUN_TRIGGER, "Trigger"},
             {0, RETRO_DEVICE_LIGHTGUN, 0, RETRO_DEVICE_ID_LIGHTGUN_DPAD_UP, "D-Pad Up"}});
    check(stick(0, 0.8f, 0.0f) == 0, "a port holding a light gun: no direction");

    {
        Descs v = lever(1);
        v.push_back({0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_UP, "UP"});
        v.push_back({0, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_LEFT,
                     RETRO_DEVICE_ID_ANALOG_X, "Handle"});
        declare(v);
        check(stick(1, 0.8f, 0.0f) == right && stick(0, 0.8f, 0.0f) == 0,
              "each port by what the game declares there: player 2's lever moves, player 1's "
              "wheel does not");
    }

    declare(lever(0));
    shared().setGuns(lightgun::takes("flycast", "arcade", true, lightgun::Kind::Gun), true, 0b01u,
                     false, true, false);
    check(stick(0, 0.0f, 0.0f, right) == right && stick(0, 0.8f, 0.0f) == 0,
          "a light-gun game: the pad's d-pad presses, its stick aims and presses no direction");
    forgetGuns();
    check(stick(0, 0.8f, 0.0f) == right, "and once the guns are gone, the lever again");

    gLeverOnStick = false;
    check(stick(0, 0.8f, 0.0f) == 0, "any other core: the stick presses no direction");
    gLeverOnStick = true;
    clearInputDescriptors();
    check(stick(0, 0.8f, 0.0f) == 0, "a game that declared nothing: no direction");

    gLeverOnStick = false;
    for (unsigned& d : gPortDevice) d = RETRO_DEVICE_NONE;
    for (PadState& p : gPads) p = {};
    std::printf("%s\n", failures ? "stick lever test FAILED" : "stick lever test passed");
    return failures ? 1 : 0;
}

int Core::remoteLeadsTest() {
    int failures = 0;
    auto check = [&](bool ok, const char* what) {
        std::printf("  %s  %s\n", ok ? "ok  " : "FAIL", what);
        if (!ok) ++failures;
    };
    // Dolphin's four ports, and its ids as wii.h and core_input.cpp have them.
    constexpr unsigned kPorts = 4, kClassic = 1025, kRemote = 1536;
    static unsigned told[kPorts];
    static int tells;
    auto start = [&](int pads, bool remoteLeads) {
        shared().setPadDevice(kClassic);
        shared().setRealRemotes(pads, remoteLeads);
        const unsigned players = static_cast<unsigned>(std::clamp(pads, 1, 4));
        tellRemotePorts(kPorts, players, [](unsigned p, unsigned device) {
            told[p] = device;
            gPortDevice[p] = device;
        });
    };
    // The ports pad `n`'s A button reaches, one bit each, as a game reads them.
    auto reaches = [&](int n) {
        for (PadState& p : gPads) p = {};
        gPads[n].buttons = 1u << RETRO_DEVICE_ID_JOYPAD_A;
        unsigned ports = 0;
        for (unsigned p = 0; p < kPorts; ++p)
            if (told[p] == kClassic && inputState(p, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_A))
                ports |= 1u << p;
        return ports;
    };
    forgetGuns();

    // STARTED BY A PAD, with none to five on: the pads have the first ports in
    // their order and a Remote every other, as before #873.
    bool same = true, sameHears = true;
    for (int pads = 0; pads <= 5; ++pads) {
        start(pads, false);
        for (int p = 0; p < 4; ++p) {
            same = same && told[p] == (p < pads ? kClassic : kRemote);
            sameHears = sameHears && reaches(p) == (p < pads ? 1u << p : 0u) &&
                        playerAt(static_cast<unsigned>(p)) == p;
        }
    }
    check(same, "started by a pad: pads in the first ports, Remotes in the rest, for 0 to 5 pads");
    check(sameHears, "started by a pad: each pad is heard, and rumbles, in its own port and no other");

    // STARTED BY A REMOTE, the same: port 1 a Remote's, each pad one port on.
    bool leads = true, hears = true;
    for (int pads = 0; pads <= 5; ++pads) {
        start(pads, true);
        leads = leads && told[0] == kRemote && playerAt(0) == -1;
        for (int p = 1; p < 4; ++p) {
            leads = leads && told[p] == (p <= pads ? kClassic : kRemote);
            hears = hears && playerAt(static_cast<unsigned>(p)) == p - 1;
        }
        for (int n = 0; n < 4; ++n)
            hears = hears && reaches(n) == (n < pads && n < 3 ? 1u << (n + 1) : 0u);
    }
    check(leads, "started by a Remote: a Remote in port 1, pads after it, Remotes in the rest, "
                 "for 0 to 5 pads");
    check(hears, "started by a Remote: each pad is heard, and rumbles, one port on, a fourth pad "
                 "in none");

    // A PAD TURNED ON DURING THE GAME takes no Remote's port, whoever started.
    const auto device = g.set_controller_port_device;
    const unsigned ports = gCorePorts;
    const int players = gPlayers;
    const bool loaded = shared().gameLoaded_;
    g.set_controller_port_device = [](unsigned, unsigned) { ++tells; };
    gCorePorts = kPorts;
    shared().gameLoaded_ = true;
    tells = 0;
    for (const bool remoteLeads : {false, true}) {
        start(1, remoteLeads);
        for (int n = 1; n <= 4; ++n) shared().setPlayers(n);
    }
    check(tells == 0, "a pad turned on during the game changes no port, whoever started it");
    shared().gameLoaded_ = loaded;
    shared().setPlayers(players);
    gCorePorts = ports;
    g.set_controller_port_device = device;

    // AND THE NEXT GAME, of any system: what setGuns does before every game
    // and forgetGuns after it, with nothing of the Remote's start left.
    start(2, true);
    shared().setGuns({}, false, 0, false, false, false);
    check(playerAt(0) == 0 && playerAt(3) == 3 && reaches(0) == 0,
          "the next game: every player in their own port again");

    // WHICH GAMES A REMOTE CAN LEAD, off a list of our own: the console's says
    // `c` or `g` for a pad, `w` for a Remote and `n` for its Nunchuk.
    char list[] = "/tmp/cabinetos-wii-controls-XXXXXX";
    const int fd = ::mkstemp(list);
    const char games[] = "BOTH cnw\nPADS cg\nNUNC cgn\nREMO nw\n";
    const bool wrote = fd >= 0 && ::write(fd, games, sizeof games - 1) == sizeof games - 1;
    if (fd >= 0) ::close(fd);
    ::setenv("CABINETOS_WII_CONTROLS", list, 1);
    check(wrote && wii::takesRemote("BOTH") && wii::takesRemote("NUNC") &&
              wii::takesRemote("REMO") && wii::takesRemote("NONE"),
          "a Remote leads a game that takes one, with a Nunchuk or not, or that no list names");
    check(!wii::takesRemote("PADS"), "and never one that takes only pads: pad 1 stays player 1");
    ::unlink(list);

    gRemotePads = -1;
    gRemoteLeads = false;
    forgetGuns();
    gPadDevice = RETRO_DEVICE_JOYPAD;
    for (unsigned& d : gPortDevice) d = RETRO_DEVICE_NONE;
    for (PadState& p : gPads) p = {};
    std::printf("%s\n", failures ? "Wii Remote leads test FAILED" : "Wii Remote leads test passed");
    return failures ? 1 : 0;
}

}  // namespace cab
