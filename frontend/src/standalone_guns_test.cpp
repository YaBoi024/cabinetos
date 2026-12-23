// --program-gun-test: what an emulator of its own is told of the light guns
// (#575) in a light-gun game and in any other, and the arithmetic of a gun on
// a stick, with no gun, no program and no screen (standalone.h, gunTest).

#include "standalone.h"
#include "standalone_internal.h"

#include "fileio.h"
#include "libretro.h"
#include "lightgun.h"
#include "quality.h"

#include <stdlib.h>
#include <unistd.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

namespace cab::standalone {

int gunTest() {
    using namespace detail;
    int failures = 0;
    auto check = [&](bool ok, const char* what) {
        std::printf("  %s  %s\n", ok ? "ok  " : "FAIL", what);
        if (!ok) ++failures;
    };
    auto has = [](const std::string& text, const char* line) {
        return text.find(std::string(line) + "\n") != std::string::npos;
    };
    auto near = [](float a, float b) { return std::fabs(a - b) < 1e-4f; };

    // ---- Which programs take the guns, and how
    check(takesGuns("sm2emu") && find("sm2emu")->guns == Guns::Virtual,
          "sm2-emu is handed the virtual guns");
    check(takesGuns("supermodel") && find("supermodel")->guns == Guns::Stick,
          "Supermodel takes each gun on its player's stick");
    check(takesGuns("rpcs3") && find("rpcs3")->guns == Guns::Virtual &&
              gunLayout(*find("rpcs3")) == vgun::Layout::Ps3Move &&
              gunLayout(*find("sm2emu")) == vgun::Layout::Batocera,
          "RPCS3 is handed the virtual guns, in its Move's codes; every other in Batocera's");
    check(!takesGuns("eden") && !takesGuns("fbneo_libretro") && !takesGuns(""),
          "no other program is handed a gun, nor is a core by this rule");

    // ---- PlayStation 3: RPCS3's Move as a gun
    check(rpcs3GunLines(false).empty(), "RPCS3's settings say nothing of guns in any other game");
    {
        const std::string on = rpcs3GunLines(true);
        check(on.rfind("Input/Output:\n", 0) == 0 && has(on, "  Move: Gun") &&
                  has(on, "  Camera: Fake") && has(on, "  Camera type: PS Eye") &&
                  has(on, "  Show move cursor: false"),
              "in a light-gun game its Move is the guns, its camera a fake PS Eye, and it draws "
              "no cursor");
    }
    {
        // The reference console's mice as udev has them (2026-11-28), laid
        // out in a scratch folder: Sunshine's absolute mouse, a Sinden's
        // mouse, a plain mouse with no entry, a virtual pad, and the two
        // virtual guns, gun 2's node before none of the others.
        char tmpl[] = "/tmp/cabinetos-ps3-guns-XXXXXX";
        const char* made = ::mkdtemp(tmpl);
        check(made != nullptr, "a scratch folder");
        if (made) {
            const std::string root = made, sys = root + "/class/input", db = root + "/data";
            auto node = [&](const char* event, const char* dev, const char* vendor,
                            const char* product, const char* entry) {
                const std::string at = sys + "/" + event;
                cab::writeBytes(at + "/dev", std::string(dev) + "\n");
                cab::writeBytes(at + "/device/id/vendor", std::string(vendor) + "\n");
                cab::writeBytes(at + "/device/id/product", std::string(product) + "\n");
                if (entry) cab::writeBytes(db + "/c" + dev, std::string(entry));
            };
            const char* mouse = "I:1\nE:ID_INPUT=1\nE:ID_INPUT_MOUSE=1\nG:seat\n";
            node("event12", "13:76", "beef", "dead", mouse);
            node("event14", "13:78", "16c0", "0f01", "E:ID_INPUT=1\nE:ID_INPUT_MOUSE=1\n");
            node("event3", "13:67", "046d", "c077", nullptr);
            node("event5", "13:69", "1209", "cab0", "E:ID_INPUT=1\nE:ID_INPUT_JOYSTICK=1\n");
            node("event20", "13:84", "1209", "cab2", mouse);
            node("event21", "13:85", "1209", "cab3", mouse);
            std::vector<std::string> guns;
            const std::vector<std::string> hidden = rpcs3HiddenMice(sys, db, &guns);
            check(hidden == std::vector<std::string>({db + "/c13:76", db + "/c13:78"}),
                  "RPCS3's world hides every mouse udev marks but the virtual guns: Sunshine's "
                  "and the Sinden's own, not a pad nor a device udev marks no mouse");
            check(guns == std::vector<std::string>({"event20", "event21"}),
                  "and finds gun 1 and gun 2 by their ids");
            ::unlink((db + "/c13:85").c_str());
            rpcs3HiddenMice(sys, db, &guns);
            check(guns.empty(), "a virtual gun udev has not marked yet is not counted");
            std::error_code ec;
            std::filesystem::remove_all(root, ec);
        }
    }
    {
        // The reference console on 2026-11-29, where RPCS3 took gun 1 alone:
        // each mouse udev marks has a mouse node beside its event node, and
        // Sunshine's absolute mouse and each virtual gun a joystick node too.
        // RPCS3 counts every one of those nodes toward its eight
        // (evdev_gun_handler.cpp, max_devices), so only the guns' event nodes
        // may be left marked in its world.
        char tmpl[] = "/tmp/cabinetos-ps3-gun-nodes-XXXXXX";
        const char* made = ::mkdtemp(tmpl);
        check(made != nullptr, "a scratch folder");
        if (made) {
            const std::string root = made, sys = root + "/class/input", db = root + "/data";
            const std::string mouse = "I:1\nE:ID_INPUT=1\nE:ID_INPUT_MOUSE=1\nG:seat\n";
            auto node = [&](const char* name, const char* dev, const char* vendor,
                            const char* product) {
                const std::string at = sys + "/" + name;
                cab::writeBytes(at + "/dev", std::string(dev) + "\n");
                cab::writeBytes(at + "/device/id/vendor", std::string(vendor) + "\n");
                cab::writeBytes(at + "/device/id/product", std::string(product) + "\n");
                cab::writeBytes(db + "/c" + dev, mouse);
            };
            node("event4", "13:68", "16c0", "0f01");    // Sinden 1's own mouse
            node("mouse0", "13:32", "16c0", "0f01");
            node("event6", "13:70", "16c0", "0f02");    // Sinden 2's
            node("mouse1", "13:33", "16c0", "0f02");
            node("event14", "13:78", "1209", "0002");   // Sunshine's keyboard
            node("event15", "13:79", "1209", "0003");   // Sunshine's mouse
            node("mouse2", "13:34", "1209", "0003");
            node("event16", "13:80", "1209", "0003");   // Sunshine's absolute mouse
            node("js0", "13:0", "1209", "0003");
            node("mouse3", "13:35", "1209", "0003");
            node("event22", "13:86", "1209", "cab2");   // gun 1
            node("js5", "13:5", "1209", "cab2");
            node("mouse5", "13:37", "1209", "cab2");
            node("event23", "13:87", "1209", "cab3");   // gun 2
            node("js6", "13:6", "1209", "cab3");
            node("mouse6", "13:38", "1209", "cab3");
            // Gun 1's input device itself, which udev marks too, has no node.
            cab::writeBytes(sys + "/input40/name", std::string("CabinetOS light gun 1\n"));
            cab::writeBytes(db + "/+input:input40", mouse);
            std::vector<std::string> guns;
            const std::vector<std::string> hidden = rpcs3HiddenMice(sys, db, &guns);
            // What RPCS3's udev then lists: every node whose entry marks it
            // a mouse and is not the empty one in its world.
            std::vector<std::string> listed;
            for (const std::string& name : listDir(sys)) {
                std::string dev = readFile(sys + "/" + name + "/dev");
                while (!dev.empty() && dev.back() == '\n') dev.pop_back();
                const std::string entry = db + "/c" + dev;
                const bool marked = readFile(entry).find("E:ID_INPUT_MOUSE=1\n") != std::string::npos;
                if (!dev.empty() && marked &&
                    std::find(hidden.begin(), hidden.end(), entry) == hidden.end())
                    listed.push_back(name);
            }
            std::sort(listed.begin(), listed.end());
            check(listed == std::vector<std::string>({"event22", "event23"}),
                  "RPCS3's world marks only the two virtual guns' event nodes a mouse: every "
                  "other mouse's event, mouse and joystick nodes are hidden, and the guns' own "
                  "mouse and joystick nodes, so gun 2 is inside its eight");
            check(hidden.size() == 14 && guns == std::vector<std::string>({"event22", "event23"}),
                  "fourteen nodes hidden, and gun 1 and gun 2 found by their event nodes' ids");
            ::unlink((db + "/c13:6").c_str());
            ::unlink((db + "/c13:38").c_str());
            ::unlink((db + "/c13:87").c_str());
            const std::vector<std::string> early = rpcs3HiddenMice(sys, db, &guns);
            check(guns.empty() && early.size() == 12 &&
                      std::find(early.begin(), early.end(), db + "/c13:87") == early.end(),
                  "gun 2 udev has not marked yet: not counted, and its nodes, unmarked, are not "
                  "hidden, which leaves six at most in RPCS3's list once udev marks them");
            std::error_code ec;
            std::filesystem::remove_all(root, ec);
        }
    }
    {
        std::vector<std::string> args = {"bwrap", "--dev-bind", "/", "/", "--", "env", "rpcs3"};
        rpcs3Args(args, *find("rpcs3"), "/games/eboot", false);
        check(args == std::vector<std::string>({"bwrap", "--dev-bind", "/", "/", "--", "env",
                                                "rpcs3", "--no-gui", "--fullscreen",
                                                "/games/eboot"}),
              "any other game starts as before, with nothing hidden from it");
    }
    {
        // RPCS3's own boxes (save data, "press X") read a pad and never a
        // Move, so a player with only guns answers them on player 1's virtual
        // controller: its controls named in RPCS3's, its Cross the south
        // button, which the RetroPad's B presses (App::gunsOnPads).
        using namespace lightgun;
        const Emulator& ps3 = *find("rpcs3");
        auto player1 = [](const std::string& t) {
            const size_t from = t.find("Player 1 Input:\n"), to = t.find("Player 2 Input:\n");
            if (from == std::string::npos || to == std::string::npos) return std::string();
            return t.substr(from, to - from);
        };
        const std::string alone = player1(rpcs3Controls(controllersFor(ps3, true, 0), "A Game"));
        check(has(alone, "  Handler: Evdev") && has(alone, "  Device: \"CabinetOS player 1\"") &&
                  has(alone, "    Cross: \"A\""),
              "in a PS3 light-gun game with no pad on, player 1's controls are still their virtual "
              "controller, its Cross the south button");
        const uint32_t cross = 1u << RETRO_DEVICE_ID_JOYPAD_B;
        const uint32_t start = 1u << RETRO_DEVICE_ID_JOYPAD_START;
        check(gunPadPresses(ps3, kThird, false) == cross &&
                  gunPadPresses(ps3, kStart | kThird, false) == (start | cross) &&
                  gunPadPresses(ps3, kTrigger | kSecond, false) == 0,
              "and gun 1's front right presses that Cross, beside its Start, Select and D-pad, its "
              "trigger and pump nothing there");
        const uint16_t pressed =
            kTrigger | kSecond | kThird | kStart | kCoin | kUp | kDown | kLeft | kRight;
        check(gunPadPresses(ps3, pressed, true) == padPresses(pressed, false, false) &&
                  controllersFor(ps3, true, 1) == 1 && controllersFor(ps3, true, 3) == 3 &&
                  controllersFor(ps3, false, 0) == 1,
              "with a pad on, as before: gun 1 presses player 1's Start, Select and D-pad alone, "
              "and every seated player has a controller");
        for (const char* other : {"sm2emu", "xemu-chihiro", "windowsarcadeloader"})
            check(gunPadPresses(*find(other), pressed, false) == padPresses(pressed, false, false),
                  "and on every other program handed the virtual guns, with no pad on too");
        check(controllersFor(*find("linuxloader"), true, 0) == kMaxGuns &&
                  controllersFor(*find("linuxloader"), true, 3) == 3 &&
                  controllersFor(*find("linuxloader"), false, 0) == 1,
              "a program that takes each gun on a stick has a controller for each gun's player "
              "in a light-gun game, and one at least in any other");
    }

    // ---- Model 2: sm2-emu's gun mode
    const std::string off = sm2emuGunLines(false);
    check(off == "lightgun = false\n", "sm2-emu's gun mode is off in a game no list calls a gun game");
    const std::string on = sm2emuGunLines(true);
    check(has(on, "lightgun = true") && has(on, "lightgun_crosshair = false") &&
              has(on, "lightgun_recoil = false") && has(on, "sinden_border = false") &&
              has(on, "lightgun_hide_flash = false"),
          "in a light-gun game it is on, with no crosshair, recoil or border of its own");
    check(has(on, "gun1_button_trigger = 272") && has(on, "gun1_button_reload = 273") &&
              has(on, "gun1_button_start = 274") && has(on, "gun1_button_coin = 257") &&
              has(on, "gun1_button_hat_up = 261") && has(on, "gun1_button_hat_right = 264") &&
              has(on, "gun2_button_trigger = 272") && has(on, "gun2_button_coin = 257"),
          "each gun's buttons by the virtual gun's codes, for both players");

    // ---- Chihiro: xemu-chihiro's pointers
    check(takesGuns("xemu-chihiro") && find("xemu-chihiro")->guns == Guns::Virtual,
          "xemu-chihiro is handed the virtual guns");
    check(gunButton(lightgun::kTrigger) == "1001" && gunButton(lightgun::kStart) == "1002" &&
              gunButton(lightgun::kSecond) == "1003" && gunButton(lightgun::kCoin) == "1006" &&
              gunButton(lightgun::kThird) == "1007",
          "each of a gun's buttons by the fork's number for that pointer button");
    check(chihiroGunIdentity(0) == "vidpid:1209:cab2" && chihiroGunIdentity(1) == "vidpid:1209:cab3",
          "and each player's gun named by the virtual gun's own ids, as the fork names it");
    {
        // Player 2's table in xemu.toml as it is written, its `key = value`
        // lines.
        const Emulator& chihiro = *find("xemu-chihiro");
        auto player2 = [&](bool guns) {
            const std::string t =
                chihiroSettings(chihiro, home(chihiro) + "/gun-test-save", quality::Level{}, guns);
            const std::string head = "[chihiro.jvs_p2]\n";
            const size_t at = t.find(head);
            if (at == std::string::npos) return std::string();
            const size_t from = at + head.size(), to = t.find("\n[", from);
            return t.substr(from, to == std::string::npos ? std::string::npos : to + 1 - from);
        };
        const std::string with = player2(true);
        check(has(with, "pointer_device = \"vidpid:1209:cab3\"") && has(with, "start = 1002") &&
                  has(with, "coin = 1006") && has(with, "vc3_trigger = 1001") &&
                  has(with, "gs_change = 1007") && has(with, "card_in = 0"),
              "in a light-gun game player 2 aims with gun 2 and plays its buttons, Start and Coin "
              "on its rear ones, with no Card In");
        const std::string without = player2(false);
        bool nothing = !without.empty();
        for (size_t at = 0; at < without.size();) {
            const size_t end = std::min(without.find('\n', at), without.size());
            const std::string line = without.substr(at, end - at);
            at = end + 1;
            const size_t eq = line.find(" = ");
            if (eq != std::string::npos && line.substr(eq + 3) != "0" && line.substr(eq + 3) != "\"\"")
                nothing = false;
        }
        check(nothing, "and in any other game player 2 plays nothing");
    }

    // ---- Windows arcade boards: windowsarcadeloader's layer
    check(takesGuns("windowsarcadeloader") && find("windowsarcadeloader")->guns == Guns::Virtual &&
              find("windowsarcadeloader")->ownGunBorder,
          "windowsarcadeloader is handed the virtual guns and draws their border itself");
    const std::string walOn = windowsGunInput(true), walOff = windowsGunInput(false);
    check(has(walOn, "  guns_enabled: true") && has(walOn, "  guns_grab: false") &&
              has(walOn, "  guns_mouse: false") && has(walOff, "  guns_enabled: false"),
          "its gun reader on in a light-gun game, taking no mouse and grabbing nothing, and off "
          "in any other");
    const std::string envOn = windowsGunEnv(true, 3840, 2160);
    check(has(envOn, "  WAL_SINDEN_BORDER: \"1\"") &&
              has(envOn, "  WAL_SINDEN_BORDER_SIZE: \"1.1250\"") &&
              has(envOn, "  WAL_SINDEN_BORDER_COLOR: \"white\"") &&
              has(envOn, "  WAL_CROSSHAIR: \"0\""),
          "its border white and, on a 16:9 screen, 1.125% of the width, the console's 2% of the "
          "height; no crosshair");
    check(has(windowsGunEnv(true, 1920, 1200), "  WAL_SINDEN_BORDER_SIZE: \"1.2500\""),
          "on a 16:10 screen 1.25% of the width, still 2% of the height");
    const std::string envOff = windowsGunEnv(false, 3840, 2160);
    check(has(envOff, "  WAL_SINDEN_BORDER: \"0\"") && has(envOff, "  WAL_CROSSHAIR: \"0\"") &&
              envOff.find("BORDER_SIZE") == std::string::npos,
          "and in any other game no border and no crosshair");
    for (const Emulator* e : all())
        if (e->ownGunBorder && e->guns == Guns::None)
            check(false, "a program that draws the gun's border is one handed the guns");

    // ---- Model 3: where Supermodel draws, for the stick
    const GunPicture uhd = supermodelGunPictureIn(3840, 2160);
    check(near(uhd.x, 525.0f / 3840.0f) && near(uhd.w, 2790.0f / 3840.0f) && near(uhd.y, 0.0f) &&
              near(uhd.h, 1.0f) && !uhd.reloadsOff,
          "Supermodel's picture at 4K is the board's 496:384, 2790 pixels wide and centred");
    const GunPicture small = supermodelGunPictureIn(1280, 720);
    check(near(small.x, 175.0f / 1280.0f) && near(small.w, 930.0f / 1280.0f),
          "and in a smaller window the same share, in its own whole pixels");
    {
        const Emulator& m3 = *find("supermodel");
        const std::string save = home(m3) + "/gun-test-save";
        std::string err;
        auto written = [&](bool guns) {
            if (!prepareSupermodel(m3, "/nowhere/lostwsga.zip", save, 1, quality::Level{}, guns,
                                   &err))
                return std::string();
            const std::vector<uint8_t> b = cab::readBytes(home(m3) + "/Config/Supermodel.ini");
            return std::string(b.begin(), b.end());
        };
        const std::string with = written(true);
        check(has(with, "InputAnalogGunX = \"JOY1_RXAXIS,JOY1_XAXIS\"") &&
                  has(with, "InputAnalogGunY2 = \"JOY2_RYAXIS,JOY2_YAXIS\"") &&
                  has(with, "InputJoy1RXDeadZone = 0") && has(with, "InputJoy2RYDeadZone = 0") &&
                  has(with, "Crosshairs = 0"),
              "in a light-gun game each gun aims first on its player's right stick, read as it is, "
              "and a pad's left stick after it, with no crosshair");
        const std::string without = written(false);
        check(has(without, "InputAnalogGunX = \"JOY1_XAXIS\"") &&
                  without.find("DeadZone") == std::string::npos,
              "in any other game the mounted guns aim on the left stick alone, as before");
    }

    // ---- Gun 1 beside player 1's controller (rule 4)
    {
        using namespace lightgun;
        const uint32_t p = padPresses(kStart | kCoin | kUp | kTrigger | kSecond | kThird, false, false);
        check(p == ((1u << RETRO_DEVICE_ID_JOYPAD_START) | (1u << RETRO_DEVICE_ID_JOYPAD_SELECT) |
                    (1u << RETRO_DEVICE_ID_JOYPAD_UP)),
              "gun 1 presses player 1's Start, Select for its coin and the D-pad, never a button a "
              "program reads from the gun itself");
    }

    // ---- Lindbergh: where Linux Loader draws, for the stick
    check(takesGuns("linuxloader") && find("linuxloader")->guns == Guns::Stick,
          "Linux Loader takes each gun on its player's stick");
    // Within a pixel: the loader's own float sums can land a pixel short.
    auto px = [](float a, float b, float size) { return std::fabs(a - b) * size <= 1.01f; };
    const GunPicture hod4 = lindberghGunPictureOf(1280, 768, 2160, 3840, 2160);
    check(px(hod4.x, 120.0f / 3840.0f, 3840) && px(hod4.w, 3600.0f / 3840.0f, 3840) &&
              near(hod4.y, 0.0f) && near(hod4.h, 1.0f) && hod4.reloadsOff,
          "a 1280x768 game at 2160 lines on a 4K screen is 3600 wide and centred, and reloads off "
          "its picture");
    const GunPicture gsevo = lindberghGunPictureOf(640, 480, 0, 3840, 2160);
    check(px(gsevo.x, 480.0f / 3840.0f, 3840) && px(gsevo.w, 2880.0f / 3840.0f, 3840),
          "a 640x480 game at its own size is 4:3 across the screen's height");
    const GunPicture tall = lindberghGunPictureOf(1360, 768, 1080, 1280, 1024);
    check(near(tall.x, 0.0f) && near(tall.w, 1.0f) && px(tall.y, 150.0f / 1024.0f, 1024) &&
              px(tall.h, 723.0f / 1024.0f, 1024),
          "and on a screen narrower than the game, as wide as the screen with bars above and below");

    // ---- Lindbergh: each gun's Start its player's Action too
    {
        // A section of the controls file, its `key = value` lines.
        auto section = [](const std::string& t, const std::string& name) {
            const std::string head = "\n[" + name + "]\n";
            const size_t at = t.find(head);
            if (at == std::string::npos) return std::string();
            const size_t from = at + head.size(), to = t.find("\n[", from);
            return t.substr(from, to == std::string::npos ? std::string::npos : to + 1 - from);
        };
        const std::string with = lindberghControls(true), without = lindberghControls(false);
        const std::string common = section(with, "Common"), shooting = section(with, "Shooting");
        check(has(common, "P1_Start = KEY_1, JOY0_BUTTON_11, GC0_BUTTON_START") &&
                  has(common, "P2_Start = KEY_2, GC1_BUTTON_START") &&
                  has(shooting, "P1_ActionButton = KEY_R, GC0_BUTTON_START") &&
                  has(shooting, "P2_ActionButton = GC1_BUTTON_START"),
              "in a Lindbergh light-gun game each gun's Start, on its player's controller, is "
              "that player's Start and Action both");
        check(has(section(without, "Shooting"), "P1_ActionButton = KEY_R, GC0_BUTTON_START") &&
                  without.find("P2_ActionButton") == std::string::npos,
              "and in any other game player 1's Action as in a light-gun game and player 2 none, "
              "as player 2's Start is not on their controller there");
    }

    // ---- A gun on a stick
    check(stickOf(0.0f) == -32767 && stickOf(1.0f) == 32767 && stickOf(0.5f) == 0,
          "the picture's left edge is the stick full left, its right full right, its middle the "
          "middle");
    check(stickOf(-0.3f) == -32767 && stickOf(1.7f) == 32767,
          "a gun aimed past the picture holds the stick at that edge");
    check(offPicture(0.005f, 0.5f) && offPicture(0.5f, 0.995f) && !offPicture(0.02f, 0.98f) &&
              offPicture(-0.2f, 0.5f),
          "off the picture is within 1% of an edge or past it");

    std::printf("%s\n", failures ? "program-gun test FAILED" : "program-gun test passed");
    return failures ? 1 : 0;
}

}  // namespace cab::standalone
