// --program-settings-test: every settings file the console writes for an
// emulator of its own holds each table once and each key once in it, in every
// case it is written in. A program that meets a key twice refuses the whole
// file, as xemu-chihiro did ("cannot redefine existing string", #575), or
// keeps one of the two without a word. In a scratch root, with no program, no
// BIOS and no screen (standalone.h, settingsTest).

#include "standalone.h"
#include "standalone_internal.h"

#include "arcadematch.h"
#include "fileio.h"
#include "quality.h"
#include "storage.h"
#include "x360profile.h"

#include <stdlib.h>

#include <algorithm>
#include <cstdio>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace cab::standalone {

namespace {

std::string trimmed(const std::string& s) {
    const size_t a = s.find_first_not_of(" \t");
    if (a == std::string::npos) return {};
    return s.substr(a, s.find_last_not_of(" \t") - a + 1);
}

std::string text(const std::string& path) {
    const std::vector<uint8_t> b = cab::readBytes(path);
    return std::string(b.begin(), b.end());
}

// The first key `t` holds twice in one table, as "<table>.<key>", or the first
// table it opens twice, as "[<table>]"; empty when there is none. An INI or
// TOML file opens a table with `[<table>]` and holds `<key> = <value>` lines
// in it. A YAML file's key is in the table of the keys above it at a smaller
// indent. Blank lines, comments and a YAML list's items are no key.
std::string twice(const std::string& t, bool yaml) {
    std::set<std::string> seen;
    std::vector<std::pair<size_t, std::string>> above;
    std::string table;
    for (size_t at = 0; at < t.size();) {
        size_t end = t.find('\n', at);
        if (end == std::string::npos) end = t.size();
        const std::string raw = t.substr(at, end - at);
        at = end + 1;
        const size_t indent = raw.find_first_not_of(' ');
        if (indent == std::string::npos) continue;
        const std::string line = trimmed(raw.substr(indent));
        if (line.empty() || line[0] == '#' || line[0] == ';') continue;
        if (yaml) {
            if (line == "---" || line == "..." || line.rfind("- ", 0) == 0) continue;
            size_t colon = line.find(": ");
            if (colon == std::string::npos && line.back() == ':') colon = line.size() - 1;
            if (colon == std::string::npos) continue;
            while (!above.empty() && above.back().first >= indent) above.pop_back();
            std::string key;
            for (const auto& a : above) key += a.second + ".";
            key += line.substr(0, colon);
            if (!seen.insert(key).second) return key;
            above.push_back({indent, line.substr(0, colon)});
        } else if (line[0] == '[') {
            table = trimmed(line.substr(1, line.find(']') - 1));
            if (!seen.insert("[" + table + "]").second) return "[" + table + "]";
        } else if (const size_t eq = line.find('='); eq != std::string::npos) {
            const std::string key = table + "." + trimmed(line.substr(0, eq));
            if (!seen.insert(key).second) return key;
        }
    }
    return {};
}

// The first `--<name>=` a command line gives twice; empty when there is none.
std::string givenTwice(const std::vector<std::string>& args) {
    std::set<std::string> seen;
    for (const std::string& a : args) {
        if (a.rfind("--", 0) != 0 || a.find('=') == std::string::npos) continue;
        const std::string name = a.substr(0, a.find('='));
        if (!seen.insert(name).second) return name;
    }
    return {};
}

}  // namespace

int settingsTest() {
    using namespace detail;
    int failures = 0;
    auto check = [&](bool ok, const std::string& what) {
        std::printf("  %s  %s\n", ok ? "ok  " : "FAIL", what.c_str());
        if (!ok) ++failures;
    };
    // A file with nothing twice, or the key or table it holds twice, by name.
    auto once = [&](const std::string& t, bool yaml, const std::string& what) {
        const std::string two = twice(t, yaml);
        check(!t.empty() && two.empty(),
              what + (t.empty() ? " was not written" : two.empty() ? "" : ": " + two + " twice"));
    };

    // ---- The check itself
    check(twice("[a]\nx = 1\n[b]\nx = 2\n", false).empty(),
          "a key in two tables is no key twice");
    check(twice("[a]\nx = 1\ny = 2\nx = 3\n", false) == "a.x",
          "a table holding a key twice is found, as xemu-chihiro's player 2 was");
    check(twice("[a]\nx = 1\n[b]\n[a]\n", false) == "[a]", "and a table opened twice");
    check(twice("A:\n  x: 1\nB:\n  x: 2\n", true).empty() &&
              twice("A:\n  x: 1\nB:\n  y: 2\nA:\n  z: 3\n", true) == "A" &&
              twice("A:\n  x: 1\n  B:\n    x: 2\n  x: 3\n", true) == "A.x",
          "and in YAML by its indent");

    char made[] = "/tmp/cabinetos-program-settings-XXXXXX";
    if (!mkdtemp(made)) {
        std::fprintf(stderr, "[program settings] could not make a scratch root\n");
        return 1;
    }
    const std::string root = made;
    setenv("CABINETOS_DRIVES", (root + "/drives").c_str(), 1);
    storage::setRoot(root);
    std::string serr;
    if (!storage::ensureTree(&serr)) {
        std::fprintf(stderr, "[program settings] scratch root unusable: %s\n", serr.c_str());
        return 1;
    }
    const std::string save = root + "/saves/1 - Test";
    // Every file is written as the console writes it before a start: at each
    // picture quality, for one player and for four, in a light-gun game and in
    // any other. A light-gun game's program is handed both guns whether one
    // gun or two is plugged in (App::startStandalone), and an arcade one does
    // not start with none (#575 rule 8, lightgun.h), so with the guns and
    // without them are every case its settings are written in.
    const quality::Level levels[] = {quality::Level::Performance, quality::Level::Balanced,
                                     quality::Level::Quality};
    for (const quality::Level level : levels) {
        const std::string at = std::string(" at ") + quality::levelWord(level);
        for (const bool guns : {false, true}) {
            const std::string with = guns ? ", with the guns," : ", with no gun,";
            std::string err;

            // ---- Chihiro: xemu-chihiro's xemu.toml
            once(chihiroSettings(*find("xemu-chihiro"), save, level, guns), false,
                 "xemu-chihiro's xemu.toml" + with + at);

            for (const int players : {1, 4}) {
                const std::string who = with + " for " + std::to_string(players) + " player(s)" + at;

                // ---- Lindbergh: Linux Loader's settings and controls
                const Emulator& ll = *find("linuxloader");
                check(prepareLindbergh(ll, save, players, level, guns, true, &err),
                      "Linux Loader's settings are written" + who);
                once(text(home(ll) + "/run/linuxloader.ini"), false,
                     "Linux Loader's linuxloader.ini" + who);
                once(text(home(ll) + "/run/controls.ini"), false,
                     "Linux Loader's controls.ini" + who);
                // A TeknoParrot game's (#840): its inputs by event node, [EVDEV]
                check(prepareLindbergh(ll, save, players, level, guns, false, &err),
                      "Linux Loader's settings for a TeknoParrot game are written" + who);
                const std::string tp = text(home(ll) + "/run/linuxloader.ini");
                once(tp, false, "Linux Loader's linuxloader.ini for a TeknoParrot game" + who);
                check(tp.find("INPUT_MODE = 2") != std::string::npos &&
                          tp.find("\n[EVDEV]\n") != std::string::npos,
                      "and they read its inputs by evdev" + who);
                EvdevNodes nodes;
                nodes.pad[0] = "/dev/input/event7";
                nodes.pad[1] = "/dev/input/event8";
                nodes.gun[0] = "/dev/input/event9";
                nodes.gun[1] = "/dev/input/event10";
                const std::string ev = evdevControls(guns, nodes);
                once(ev, false, "Linux Loader's [EVDEV] lines" + who);
                check(ev.find("\nEXIT_GAME = /dev/input/event7:KEY:316\n") != std::string::npos &&
                          (ev.find("\nANALOGUE_1 = /dev/input/event9:ABS:0\n") !=
                           std::string::npos) == guns,
                      "by the event node, type and code every reader in the loader takes, "
                      "the guns' when there are guns" + who);
                check(ev.find(guns ? "\nPLAYER_1_BUTTON_START = /dev/input/event9:KEY:274,"
                                     "/dev/input/event7:KEY:315\n"
                                   : "\nPLAYER_1_BUTTON_START = /dev/input/event7:KEY:315\n") !=
                          std::string::npos,
                      "a gun's before its player's controller's, as Halo reads only the first" +
                          who);
                check(ev.find("/dev/input/event7:ABS:17:MIN,/dev/input/event7:ABS:1:MIN") !=
                          std::string::npos,
                      "and a player steers with the D-pad or the left stick" + who);
                EvdevNodes onePad;
                onePad.pad[0] = "/dev/input/event7";
                const std::string lone = evdevControls(guns, onePad);
                check(lone.find("PLAYER_2_") == std::string::npos &&
                          lone.find("event9") == std::string::npos,
                      "and a device not open is named nowhere" + who);

                // ---- Model 2 and Model 3: sm2-emu's and Supermodel's settings
                const Emulator& m2 = *find("sm2emu");
                check(prepareSm2emu(m2, save, players, level, guns, &err),
                      "sm2-emu's settings are written" + who);
                once(text(save + "/config/sm2-emu.ini"), false, "sm2-emu's sm2-emu.ini" + who);
                const Emulator& m3 = *find("supermodel");
                check(prepareSupermodel(m3, "/nowhere/lostwsga.zip", save, players, level, guns,
                                        &err),
                      "Supermodel's settings are written" + who);
                once(text(home(m3) + "/Config/Supermodel.ini"), false,
                     "Supermodel's Supermodel.ini" + who);

                // ---- PlayStation 3: RPCS3's settings, its folders and its controls,
                // with its system software installed
                const Emulator& ps3 = *find("rpcs3");
                const std::string config = home(ps3) + "/rpcs3";
                cab::writeBytes(config + "/dev_flash/.cabinetos-firmware", std::string("there\n"));
                storage::makeDirs(root + "/cache/1 - Game");
                bool missing = false;
                check(prepareRpcs3(ps3, root + "/cache/1 - Game", save, "Test", "A Game", players,
                                   level, guns, &missing, &err),
                      "RPCS3's settings are written" + who);
                once(text(config + "/config.yml"), true, "RPCS3's config.yml" + who);
                once(text(config + "/vfs.yml"), true, "RPCS3's vfs.yml" + who);
                once(text(config + "/input_configs/global/Default.yml"), true,
                     "RPCS3's Default.yml" + who);
                once(text(config + "/GuiConfigs/CurrentSettings.ini"), false,
                     "RPCS3's CurrentSettings.ini" + who);
            }

            // ---- Windows arcade boards: windowsarcadeloader's layer, for a game
            // with a size and a scale among its picture options, as the
            // catalogue gives them
            arcadematch::WindowsGame game;
            game.known = true;
            game.prefix = "full";
            game.runner = "GE-Proton10-25-x86_64";
            arcadematch::WindowsOption size, scale;
            size.key = "TP_RESOLUTION";
            size.def = "1280x720";
            size.choices = {"1280x720", "1920x1080", "3840x2160"};
            scale.key = "TP_RENDER_SCALE";
            scale.def = "1";
            scale.min = 1;
            scale.max = 4;
            game.options = {size, scale};
            once(windowsLayer(*find("windowsarcadeloader"), game, level, guns), true,
                 "windowsarcadeloader's layer.yaml" + with + at);
        }

        // ---- Pinball: Visual Pinball X's settings and the table's, for a
        // table whose own settings file sets some of the same keys in VPX's
        // own spaced form, which the console's values replace
        {
            const Emulator& vpx = *find("vpinball");
            const std::string table = root + "/cache/2 - Table";
            storage::makeDirs(table);
            cab::writeBytes(table + "/Table.vpx", std::string("table\n"));
            cab::writeBytes(table + "/Table.ini",
                            std::string("[Player]\nAAFactor = 1.000000\nSoundVolume = 80\n"
                                        "[ScoreView]\nScoreViewOutput = 2\n"));
            for (const int players : {1, 4}) {
                const std::string who = " for " + std::to_string(players) + " player(s)" + at;
                std::string err;
                check(prepareVpx(vpx, table + "/Table.vpx", 2, players, level, &err),
                      "Visual Pinball X's settings are written" + who);
                once(text(home(vpx) + "/VPinballX.ini"), false,
                     "Visual Pinball X's VPinballX.ini" + who);
                const std::string own = text(home(vpx) + "/table.ini");
                once(own, false, "Visual Pinball X's table.ini" + who);
                check(own.find("SoundVolume=60") != std::string::npos &&
                          own.find("SoundVolume = 80") == std::string::npos,
                      "the table's own value gives way to the console's" + who);
            }
        }

        // ---- Xbox 360: Edge's settings, all on its command line
        std::vector<std::string> args = {"xenia_edge"};
        xeniaArgs(args, home(*find("xenia")), save, root + "/xenia.log", level, "/games/game.iso");
        const std::string two = givenTwice(args);
        check(args.size() > 20 && two.empty(),
              "Edge's command line" + at + (two.empty() ? "" : ": " + two + " twice"));

        // ---- And its Kinect build's (#890), which has not four of those
        // settings and would quit on one, and is given its own
        std::vector<std::string> kinect = {"xenia_edge"};
        const std::string kinectHome = home(*find("xenia-kinect"));
        kinectArgs(kinect, kinectHome, root + "/kinect.log", level, "/games/game.iso");
        std::vector<std::string> keyed = {"xenia_edge"};
        cab::writeBytes(root + "/keyed/title_keys.toml", std::string("keys"));
        kinectArgs(keyed, kinectHome, root + "/kinect.log", level, root + "/keyed/game.iso");
        auto given = [](const std::vector<std::string>& in, const std::string& start) {
            return std::any_of(in.begin(), in.end(),
                               [&](const std::string& a) { return a.rfind(start, 0) == 0; });
        };
        // With no update for the game, both are told not to look for one, and
        // so say nothing about it; with one, neither is.
        const std::string noUpdate = "--apply_title_update=false";
        const std::string updated = root + "/updated";
        cab::writeBytes(updated + "/content/0000000000000000/58410B79/000B0000/tu",
                        std::string("update"));
        std::vector<std::string> ordinary = {"xenia_edge"}, own = {"xenia_edge"};
        xeniaArgs(ordinary, home(*find("xenia")), updated, root + "/xenia.log", level,
                  "/games/game.iso");
        kinectArgs(own, updated, root + "/kinect.log", level, "/games/game.iso");
        check(given(args, noUpdate) && given(kinect, noUpdate) && !given(ordinary, noUpdate) &&
                  !given(own, noUpdate),
              "Edge looks for a game's update only when RomM has one" + at);
        // The Kinect ID setup, by the title in a program with nothing else in it.
        std::vector<std::string> faces = {"xenia_edge"};
        std::string setup(0x100, '\0');
        setup.replace(0, 4, "XEX2").replace(0x14, 12, std::string("\0\0\0\1\0\4\0\6\0\0\0\x40", 12));
        setup.replace(0x4C, 4, "\x58\x4D\x07\xD7");
        cab::writeBytes(root + "/faces/BiometricSetup.xex", setup);
        kinectArgs(faces, kinectHome, root + "/kinect.log", level,
                   root + "/faces/BiometricSetup.xex");
        const std::string kinectTwo = givenTwice(kinect) + givenTwice(faces);
        bool lacking = false, same = true;
        for (const char* gone : {"--render_target_path=", "--xenos_sample_positions=",
                                 "--window_offset_in_edram=", "--mount_scratch="}) {
            lacking = lacking || given(kinect, gone);
            same = same && given(args, gone);
        }
        check(kinectTwo.empty() && !lacking && same,
              "the Kinect build's, without the four settings it has not, which the ordinary "
              "one still gets" + at);
        check(given(kinect, "--system_update_file=") &&
                  given(kinect, "--quit_on_title_exit=true") &&
                  given(kinect, "--shader_status_overlay=false") &&
                  !given(args, "--shader_status_overlay") &&
                  given(kinect, "--network_live_local_only=true") &&
                  given(kinect, "--check_for_updates=false") &&
                  given(kinect, "--logged_profile_slot_0_xuid=E03000004B00") &&
                  !given(args, "--system_update_file=") &&
                  given(args, std::string("--logged_profile_slot_0_xuid=") + x360profile::kXuid) &&
                  kinect.back() == "/games/game.iso",
              "the system update, its own ending, no network and the person's own profile, "
              "and none of it to the ordinary one" + at);
        check(given(kinect, "--content_root=" + kinectHome + "/content") &&
                  given(args, "--content_root=" + save) && !given(kinect, "--title_keys_path=") &&
                  given(keyed, "--title_keys_path=" + root + "/keyed/title_keys.toml"),
              "everybody's folders in one for it, the person's own for the ordinary one, and "
              "a file of keys only where there is one" + at);
        check(given(kinect, "--kinect_first_player_signed_in=true") &&
                  !given(kinect, "--framerate_limit=") &&
                  !given(faces, "--kinect_first_player_signed_in=") &&
                  given(faces, "--framerate_limit=60") &&
                  given(faces, "--logged_profile_slot_0_xuid=E03000004B00"),
              "whoever pressed Play is the first player in a game; the Kinect ID setup asks for "
              "itself, at 60 frames a second" + at);
    }

    // ---- Lindbergh: Linux Loader's command line (2026-12-14). Initial D
    // Arcade Stage 5's folder holds the cabinet's start script `drive.elf`, a
    // name the loader's own list has before `id5.elf`: handed the folder
    // alone, it ran the script. It is handed the program by its bare name
    // after the folder; a Unity game, handed as its data folder, is left to
    // the loader.
    {
        const Emulator& ll = *find("linuxloader");
        const std::string id5 = root + "/games/id5";
        storage::makeDirs(id5);
        cab::writeBytes(id5 + "/drive.elf", std::string("#!/bin/sh\n./id5.elf\n"));
        cab::writeBytes(id5 + "/id5.elf", std::string("\x7f" "ELF", 4));
        std::vector<std::string> args = {"bwrap", "--", "linuxloader"};
        lindberghArgs(args, ll, id5 + "/id5.elf", id5);
        const auto g = std::find(args.begin(), args.end(), "-g");
        check(g != args.end() && g + 1 != args.end() && g[1] == id5 && args.back() == "id5.elf" &&
                  std::find(args.begin(), args.end(), "drive.elf") == args.end(),
              "Linux Loader is handed the game's folder and its program by its bare name, "
              "never the start script beside it");
        const std::string nerf = root + "/games/nerf";
        storage::makeDirs(nerf + "/Nerf_Data");
        std::vector<std::string> unity = {"bwrap", "--", "linuxloader"};
        lindberghArgs(unity, ll, nerf + "/Nerf_Data", nerf);
        const auto ug = std::find(unity.begin(), unity.end(), "-g");
        const std::string db = "/gamecontrollerdb.txt";
        check(ug != unity.end() && ug + 1 != unity.end() && ug[1] == nerf &&
                  unity.back().size() > db.size() &&
                  unity.back().compare(unity.back().size() - db.size(), db.size(), db) == 0,
              "and a Unity game, handed as its data folder, its folder alone");
    }

    std::printf("%s\n", failures ? "program-settings test FAILED" : "program-settings test passed");
    return failures ? 1 : 0;
}

}  // namespace cab::standalone
