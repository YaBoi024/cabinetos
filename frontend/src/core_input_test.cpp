// --stick-lever-test: the left stick as a Naomi or Atomiswave board's lever in
// Flycast (#675, core_state.h's gLeverOnStick), with no core and no pad: what
// a game declares, set as Flycast declares it at our pin, and the joypad
// answered for a stick pushed this way or that.

#include "core.h"
#include "core_state.h"

#include <cstdint>
#include <cstdio>
#include <vector>

#include "libretro.h"
#include "lightgun.h"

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

}  // namespace cab
