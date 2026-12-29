// MAME 0.289's home folder; what each part is for is in mamehome.h.

#include "mamehome.h"

#include <cstdio>
#include <string>
#include <vector>

#include "fileio.h"
#include "storage.h"

namespace mamehome {

void prepare(const std::string& saveDir, const std::string& coreDir, const std::string& biosDir) {
    const std::string home = biosDir + "/mame";
    storage::makeDirs(home + "/ini");
    const std::string plugins = coreDir + "/mame/plugins";
    if (!storage::exists(plugins + "/hiscore/init.lua"))
        std::fprintf(stderr, "[mame] no high-score plugin at %s\n", plugins.c_str());
    storage::pointAt(home + "/plugins", plugins);

    const std::string ini = home + "/ini/mame.ini";
    static const std::string kIni = "plugin hiscore\n";
    const std::vector<uint8_t> now = cab::readBytes(ini);
    if (std::string(now.begin(), now.end()) != kIni && !cab::writeBytes(ini, kIni))
        std::fprintf(stderr, "[mame] could not write %s\n", ini.c_str());

    const std::string scores = saveDir + "/mame/hiscore";
    storage::makeDirs(scores);
    if (storage::pointAt(home + "/hiscore", scores))
        std::fprintf(stderr, "[mame] high scores in %s\n", scores.c_str());
}

// MAME's own form for the file (configuration_manager::save_xml, config.cpp
// at our pin): `<mameconfig version="10">`, one `<system name="<set>">`, and
// in it, for the crosshairs (crosshair_manager::config_save, crsshair.cpp),
// one `<crosshair player="n" mode="m" />` a player, mode 0 off. Every one of
// MAME's ten players, as config_load passes over a player the game has no gun
// for. cores/fetch-mame.sh asserts the version and the names at our pin.
namespace {

constexpr const char* kVersion = "<mameconfig version=\"10\">";
constexpr int kPlayers = 10;  // MAX_PLAYERS in src/emu/ioport.h

std::string crosshairsBlock() {
    std::string b = "\t\t<crosshairs>\n";
    for (int p = 0; p < kPlayers; ++p)
        b += "\t\t\t<crosshair player=\"" + std::to_string(p) + "\" mode=\"0\" />\n";
    return b + "\t\t</crosshairs>\n";
}

}  // namespace

std::string withCrosshairsOff(const std::string& cfg, const std::string& set) {
    const std::string open = "<system name=\"" + set + "\"";
    const std::string fresh = std::string("<?xml version=\"1.0\"?>\n") + kVersion + "\n\t" +
                              open + ">\n" + crosshairsBlock() + "\t</system>\n</mameconfig>\n";
    const size_t root = cfg.find(kVersion);
    const size_t rootEnd = cfg.find("</mameconfig>");
    if (root == std::string::npos || rootEnd == std::string::npos || rootEnd < root) return fresh;
    std::string out = cfg;
    // The set's own system; MAME writes one, and reads only the one named
    // after the game.
    size_t sys = out.find(open + ">", root);
    if (sys == std::string::npos) {
        // `<system name="set" />`: MAME's form for one with nothing kept.
        const size_t empty = out.find(open, root);
        if (empty != std::string::npos && empty < rootEnd) {
            const size_t close = out.find("/>", empty);
            if (close != std::string::npos && close < rootEnd &&
                out.find('>', empty) == close + 1) {
                out.replace(empty, close + 2 - empty,
                            open + ">\n" + crosshairsBlock() + "\t</system>");
                return out;
            }
        }
        out.insert(rootEnd, "\t" + open + ">\n" + crosshairsBlock() + "\t</system>\n");
        return out;
    }
    const size_t body = sys + open.size() + 1;
    size_t end = out.find("</system>", body);
    if (end == std::string::npos) return fresh;
    // ONE THAT ALREADY SAYS SO IS LEFT AS MAME WROTE IT. MAME writes back the
    // crosshair of each player its game has, every one off once they were set
    // off (crosshair_manager::config_save), and nothing else in the element.
    {
        const size_t at = out.find("<crosshairs>", body);
        const size_t stop = at == std::string::npos ? at : out.find("</crosshairs>", at);
        if (at < end && stop != std::string::npos && stop < end) {
            const std::string kept = out.substr(at, stop - at);
            int players = 0, off = 0;
            for (size_t p = kept.find("<crosshair "); p != std::string::npos;
                 p = kept.find("<crosshair ", p + 1))
                ++players;
            for (size_t p = kept.find("mode=\"0\""); p != std::string::npos;
                 p = kept.find("mode=\"0\"", p + 1))
                ++off;
            if (players > 0 && players == off && kept.find("pic=") == std::string::npos &&
                kept.find("<autotime") == std::string::npos)
                return out;
        }
    }
    // Whatever crosshairs it says now go, the whole element with its players
    // and its auto time, as an element or an empty one.
    for (size_t at = out.find("<crosshairs", body); at != std::string::npos && at < end;
         at = out.find("<crosshairs", body)) {
        const size_t gt = out.find('>', at);
        if (gt == std::string::npos || gt > end) return fresh;
        size_t stop = out[gt - 1] == '/' ? gt + 1 : out.find("</crosshairs>", gt);
        if (stop == std::string::npos || stop > end) return fresh;
        if (out[gt - 1] != '/') stop += std::string("</crosshairs>").size();
        // And the indent before it and the line end after it.
        size_t from = at;
        while (from > body && (out[from - 1] == ' ' || out[from - 1] == '\t')) --from;
        if (stop < out.size() && out[stop] == '\n') ++stop;
        out.erase(from, stop - from);
        end = out.find("</system>", body);
    }
    // Before the system's closing tag, on a line of its own.
    size_t lineStart = end;
    while (lineStart > body && (out[lineStart - 1] == ' ' || out[lineStart - 1] == '\t'))
        --lineStart;
    out.insert(lineStart, crosshairsBlock());
    return out;
}

void crosshairsOff(const std::string& saveDir, const std::string& set) {
    const std::string dir = saveDir + "/mame/cfg";
    const std::string path = dir + "/" + set + ".cfg";
    const std::vector<uint8_t> now = cab::readBytes(path);
    const std::string text(now.begin(), now.end());
    const std::string want = withCrosshairsOff(text, set);
    if (want == text) return;
    storage::makeDirs(dir);
    if (cab::writeBytes(path, want))
        std::fprintf(stderr, "[mame] crosshairs off in %s\n", path.c_str());
    else
        std::fprintf(stderr, "[mame] could not write %s\n", path.c_str());
}

int test() {
    int failures = 0;
    auto check = [&](bool ok, const char* what) {
        std::printf("  %s  %s\n", ok ? "ok  " : "FAIL", what);
        if (!ok) ++failures;
    };
    auto count = [](const std::string& s, const std::string& what) {
        int n = 0;
        for (size_t at = s.find(what); at != std::string::npos; at = s.find(what, at + 1)) ++n;
        return n;
    };
    const std::string block = crosshairsBlock();

    const std::string fresh = withCrosshairsOff("", "ptblank2");
    check(fresh.find(kVersion) != std::string::npos &&
              fresh.find("<system name=\"ptblank2\">\n" + block + "\t</system>") !=
                  std::string::npos &&
              count(fresh, "mode=\"0\"") == kPlayers &&
              fresh.find("player=\"0\"") != std::string::npos &&
              fresh.find("player=\"9\"") != std::string::npos,
          "with no file, a new one in MAME's form says all ten players' crosshairs are off");

    // As MAME 0.289 writes one, with a DIP switch a person set and the
    // crosshairs a person turned on in its menu.
    const std::string mame =
        "<?xml version=\"1.0\"?>\n"
        "<!-- This file is autogenerated; comments and unknown tags will be stripped -->\n"
        "<mameconfig version=\"10\">\n"
        "\t<system name=\"timecris\">\n"
        "\t\t<input>\n"
        "\t\t\t<port tag=\":DSW\" type=\"DIPSWITCH\" mask=\"3\" defvalue=\"0\" value=\"2\" />\n"
        "\t\t</input>\n"
        "\t\t<crosshairs>\n"
        "\t\t\t<crosshair player=\"0\" mode=\"1\" />\n"
        "\t\t\t<autotime val=\"30\" />\n"
        "\t\t</crosshairs>\n"
        "\t\t<counters>\n"
        "\t\t\t<coins index=\"0\" number=\"4\" />\n"
        "\t\t</counters>\n"
        "\t</system>\n"
        "</mameconfig>\n";
    const std::string kept = withCrosshairsOff(mame, "timecris");
    check(kept.find("value=\"2\"") != std::string::npos &&
              kept.find("<coins index=\"0\" number=\"4\" />") != std::string::npos &&
              kept.find("<!-- This file") != std::string::npos,
          "in MAME's own file, a DIP switch a person set and the coin counter stay");
    check(count(kept, "<crosshairs>") == 1 && kept.find("mode=\"1\"") == std::string::npos &&
              kept.find("autotime") == std::string::npos && count(kept, "mode=\"0\"") == kPlayers &&
              kept.find(block + "\t</system>") != std::string::npos,
          "and the crosshairs it had are replaced by all ten off, once, before the system closes");
    check(withCrosshairsOff(kept, "timecris") == kept,
          "a file that already says so is left as it is, so it is not written again");
    // As MAME 0.289 wrote Point Blank 2's back on the reference console
    // (2026-11-28), after a start with ours: its two players, each off.
    const std::string back =
        "\xEF\xBB\xBF<?xml version=\"1.0\"?>\n"
        "<!-- This file is autogenerated; comments and unknown tags will be stripped -->\n"
        "<mameconfig version=\"10\">\n"
        "    <system name=\"ptblank2\">\n"
        "        <crosshairs>\n"
        "            <crosshair player=\"0\" mode=\"0\" />\n"
        "            <crosshair player=\"1\" mode=\"0\" />\n"
        "        </crosshairs>\n"
        "        <video>\n"
        "            <target index=\"0\" view=\"Screen 0 Standard (4:3)\" />\n"
        "        </video>\n"
        "    </system>\n"
        "</mameconfig>\n";
    check(withCrosshairsOff(back, "ptblank2") == back,
          "and so is the file MAME writes back, every player its game has off");
    const std::string oneOn = [&] {
        std::string s = back;
        const std::string was = "player=\"1\" mode=\"0\"";
        s.replace(s.find(was), was.size(), "player=\"1\" mode=\"2\"");
        return s;
    }();
    const std::string fixedOn = withCrosshairsOff(oneOn, "ptblank2");
    check(fixedOn.find("mode=\"2\"") == std::string::npos &&
              count(fixedOn, "<crosshairs>") == 1 && count(fixedOn, "mode=\"0\"") == kPlayers &&
              fixedOn.find("view=\"Screen 0 Standard (4:3)\"") != std::string::npos,
          "but one player's crosshair back on is turned off again, the rest of the file kept");

    const std::string emptySystem =
        "<?xml version=\"1.0\"?>\n<mameconfig version=\"10\">\n"
        "\t<system name=\"le2\" />\n</mameconfig>\n";
    const std::string filled = withCrosshairsOff(emptySystem, "le2");
    check(filled.find("<system name=\"le2\">\n" + block + "\t</system>\n</mameconfig>") !=
              std::string::npos,
          "a system MAME wrote empty gets the crosshairs inside it");

    const std::string other = withCrosshairsOff(
        "<?xml version=\"1.0\"?>\n<mameconfig version=\"10\">\n\t<system name=\"le2u\">\n"
        "\t\t<crosshairs />\n\t</system>\n</mameconfig>\n",
        "le2");
    check(other.find("<system name=\"le2u\">\n\t\t<crosshairs />") != std::string::npos &&
              other.find("<system name=\"le2\">\n" + block + "\t</system>\n</mameconfig>") !=
                  std::string::npos,
          "another set's system is left alone, and the set's own is added beside it");

    check(withCrosshairsOff("<mameconfig version=\"9\"><system name=\"area51\"></system>"
                            "</mameconfig>",
                            "area51") == withCrosshairsOff("", "area51") &&
              withCrosshairsOff("not a file MAME wrote", "area51") ==
                  withCrosshairsOff("", "area51"),
          "a file of another version, or no MAME file at all, is replaced whole");

    std::printf("%s\n", failures ? "MAME home test FAILED" : "MAME home test passed");
    return failures ? 1 : 0;
}

}  // namespace mamehome
