// Pinball tables, through Visual Pinball X in the image (#812): the table's
// file found in its folder (vpxTables), VPX's settings written whole before
// every start with the console's controls, picture and score corner
// (prepareVpx), its command line (vpxArgs), each player's save in and out of
// the table's folder (vpxBeforeStart, vpxAfterEnd), and the machine memory a
// table's folder came with, which starts a new player (keepTableMemory).

#include "standalone_internal.h"

#include "quality.h"
#include "rumble.h"
#include "storage.h"
#include "vpad.h"

#include <json-c/json.h>

#include <SDL3/SDL.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <deque>
#include <optional>
#include <string>
#include <vector>

// --- Pinball (Visual Pinball X) ----------------------------------------------
//
// Decided with MMagTech 2026-12-07 and 2026-12-08 (#812): VPX 10.9's BGFX
// build from its own release (build_files/install-vpinball.sh), run with no
// network like every emulator (Run::start's sandbox). None of VPX's own boxes
// or menus ever shows: its first-start wizard is marked done, and it is told
// every control so it never asks about the controller.
//
// WHERE THINGS ARE. VPX keeps its settings in the folder `-PrefPath` names,
// its home here, where `VPinballX.ini` is written whole before every start.
// A table's own `<table>.ini` beside it may change the table's look, and is
// read here and handed to VPX with the console's own settings over it, as
// `table.ini` in the home (`-TableIni`), so the console never writes in the
// table's folder for settings. VPX runs in the table's folder (Run::start,
// --chdir), where the table's script finds its files, PinMAME its ROM in
// `pinmame/roms/`, and a video pack its videos in `pupvideos/`.
//
// ITS NAMES ARE CHECKED AGAINST THE PROGRAM when the image is built:
// install-vpinball.sh finds each section key this file's checks rely on in
// VPX's own text.

namespace cab::standalone {

std::vector<std::string> vpxTables(const std::string& entryPath) {
    std::vector<std::string> found;
    auto look = [&](const std::string& dir) {
        for (const std::string& name : detail::listDir(dir)) {
            if (name.empty() || name[0] == '.') continue;
            if (detail::endsWithNoCase(name, ".vpx") && detail::isFile(dir + "/" + name))
                found.push_back(dir + "/" + name);
        }
    };
    look(entryPath);
    if (found.empty()) {
        for (const std::string& name : detail::listDir(entryPath)) {
            if (name.empty() || name[0] == '.') continue;
            if (detail::isDir(entryPath + "/" + name)) look(entryPath + "/" + name);
        }
    }
    std::sort(found.begin(), found.end());
    return found;
}

namespace detail {
namespace {

// The folder a table's file is in.
std::string tableDir(const std::string& romPath) {
    const size_t slash = romPath.find_last_of('/');
    return slash == std::string::npos ? "." : romPath.substr(0, slash);
}

std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

std::string trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
    return s.substr(a, b - a);
}

// A machine ROM in the table's folder: PinMAME's `pinmame/roms/<rom>.zip`.
bool hasMachineRom(const std::string& dir) {
    for (const std::string& name : listDir(dir + "/pinmame/roms"))
        if (endsWithNoCase(name, ".zip")) return true;
    return false;
}

// A video pack whose score screen is PinUP's TV-shaped one: a `screens.pup`
// in `pupvideos/<pack>/` with screen 5 (FullDMD) present and not `off`
// (#812, the TV-shaped corner, agreed 2026-12-08). A row is split on commas
// and no field after the number may be `off`: some packs' rows carry an
// extra empty field, which moves Active along.
bool tvShapedScore(const std::string& dir) {
    for (const std::string& pack : listDir(dir + "/pupvideos")) {
        if (pack.empty() || pack[0] == '.') continue;
        const std::string text = readFile(dir + "/pupvideos/" + pack + "/screens.pup");
        size_t at = 0;
        while (at < text.size()) {
            size_t end = text.find('\n', at);
            if (end == std::string::npos) end = text.size();
            const std::string line = text.substr(at, end - at);
            at = end + 1;
            std::vector<std::string> fields;
            size_t f = 0;
            while (true) {
                const size_t comma = line.find(',', f);
                fields.push_back(trim(line.substr(f, comma == std::string::npos ? std::string::npos
                                                                                 : comma - f)));
                if (comma == std::string::npos) break;
                f = comma + 1;
            }
            if (fields.empty() || fields[0] != "5") continue;
            bool off = false;
            for (size_t i = 1; i < fields.size(); ++i) off |= lower(fields[i]) == "off";
            if (!off) return true;
        }
    }
    return false;
}

// VPX writes `key = value`; applyIni matches `key=value`. Every setting line
// of a table's own file put in the second form, so the console's sets
// replace its values rather than sit beside them.
std::string tightened(const std::string& text) {
    std::string out;
    size_t at = 0;
    while (at < text.size()) {
        size_t end = text.find('\n', at);
        if (end == std::string::npos) end = text.size();
        std::string line = text.substr(at, end - at);
        at = end + 1;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const std::string t = trim(line);
        const size_t eq = t.find('=');
        if (!t.empty() && t[0] != '[' && t[0] != ';' && t[0] != '#' && eq != std::string::npos)
            line = trim(t.substr(0, eq)) + "=" + trim(t.substr(eq + 1));
        else
            line = t;
        out += line + "\n";
    }
    return out;
}

// The value a table's own file gives one key in one section, or "".
std::string valueIn(const std::string& tight, const std::string& section, const std::string& key) {
    std::string current;
    size_t at = 0;
    while (at < tight.size()) {
        size_t end = tight.find('\n', at);
        if (end == std::string::npos) end = tight.size();
        const std::string line = tight.substr(at, end - at);
        at = end + 1;
        if (line.size() > 1 && line.front() == '[' && line.back() == ']') {
            current = line.substr(1, line.size() - 2);
        } else if (current == section && line.compare(0, key.size() + 1, key + "=") == 0) {
            return line.substr(key.size() + 1);
        }
    }
    return {};
}

// VPX's name for player `p`'s virtual controller: SDL's GUID as SDL writes
// it, and the count of devices with that GUID before it plus one
// (src/input/SDLInputHandler.h). Each seat's controller has its own name and
// so its own GUID (vpad::sdlGuid), so it is always the first: `_1`.
std::string padId(int p) { return "SDLJoy_" + cab::vpad::sdlGuid(p) + "_1"; }

// VPX's number for an input of a virtual controller: its button, or its
// axis from 0x200 (src/input/SDLInputHandler.h).
std::string button(SDL_GamepadButton b) { return std::to_string(cab::vpad::buttonIndex(b)); }
std::string axis(SDL_GamepadAxis a) { return std::to_string(0x200 + cab::vpad::axisIndex(a)); }

std::string fixed(double v) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "%.6f", v);
    return buf;
}

// THE SAVE (#812, choice 8): what VPX and PinMAME write into the table's
// folder for its player, by the paths they write them under. PinMAME's
// machine memory and its settings for the machine (a ROM table), and the
// table script's own high scores (`user/VPReg.ini`, every table).
const char* const kSaveParts[] = {"pinmame/nvram", "pinmame/cfg", "user/VPReg.ini"};

// A table's own settings file, `<table>.ini` beside its `.vpx`.
std::string ownIni(const std::string& romPath) {
    return romPath.substr(0, romPath.size() - 4) + ".ini";
}

// THE RULE FOR THE SCORE CORNER (#812, choice 4, agreed 2026-12-07): on for a
// table with no machine ROM, off for one with a ROM, which draws its own
// score; a table's own settings file may say otherwise (Evil Dead 2, a
// number-display machine, needs it on).
bool scoreRule(const std::string& table, const std::string& ownTight) {
    const std::string said = valueIn(ownTight, "ScoreView", "ScoreViewOutput");
    if (!said.empty()) return said != "0";
    return !hasMachineRom(table);
}

std::string scorePath() { return storage::configDir() + "/vpinball-score.json"; }

json_object* loadScore() {
    json_object* o = json_object_from_file(scorePath().c_str());
    if (o && json_object_get_type(o) == json_type_object) return o;
    if (o) json_object_put(o);
    return json_object_new_object();
}

// The folder of the one table in a game's folder, or "" (vpxTables).
std::string tableOf(const std::string& entryPath) {
    const std::vector<std::string> tables = vpxTables(entryPath);
    return tables.size() == 1 ? tableDir(tables.front()) : std::string();
}

// Every file under `from` copied to the same place under `to`, folders made
// as needed. False when one could not be written.
bool copyInto(const std::string& from, const std::string& to) {
    if (isFile(from)) {
        storage::makeDirs(to.substr(0, to.find_last_of('/')));
        return writeFile(to, readFile(from));
    }
    bool ok = true;
    for (const std::string& name : listDir(from)) {
        if (name == "." || name == "..") continue;
        ok &= copyInto(from + "/" + name, to + "/" + name);
    }
    return ok;
}

// THE MACHINE MEMORY A TABLE'S FOLDER CAME WITH (#812, decided 2026-12-08,
// docs/decisions/2026-12-08-pinball-a-tables-own-memory-starts-a-new-player.md):
// its `.nv` files, copied here in the table's folder when it was unpacked
// (keepTableMemory), where no player's own memory ever goes.
constexpr const char* kTableMemory = ".cabinetos-memory";

// The names of the `.nv` files in `dir`, sorted.
std::vector<std::string> memoryFiles(const std::string& dir) {
    std::vector<std::string> found;
    for (const std::string& name : listDir(dir))
        if (endsWithNoCase(name, ".nv") && isFile(dir + "/" + name)) found.push_back(name);
    std::sort(found.begin(), found.end());
    return found;
}

}  // namespace

std::optional<bool> vpxScoreChoice(int romId) {
    json_object* o = loadScore();
    json_object* v = nullptr;
    std::optional<bool> on;
    if (json_object_object_get_ex(o, std::to_string(romId).c_str(), &v) &&
        json_object_get_type(v) == json_type_string)
        on = std::strcmp(json_object_get_string(v), "off") != 0;
    json_object_put(o);
    return on;
}

std::string vpxSaveRoot(const std::string& saveDir) { return saveDir + "/table"; }

// Whether this person's save holds machine memory for the table.
bool vpxHasMachineMemory(const std::string& saveDir) {
    return !memoryFiles(vpxSaveRoot(saveDir) + "/pinmame/nvram").empty();
}

// What beforeStart does for VPX: the save parts the table's folder holds from
// whoever played it last (or as RomM shipped it) taken out, this person's put
// in, then the note in the game's folder, as for xemu: from here until
// afterEnd the folder holds this person's save, and nothing evicts it
// (cache.cpp, holdsSavesInPlay). A NEW PLAYER, one whose save has no machine
// memory, STARTS FROM A COPY OF THE TABLE'S OWN when its folder came with
// one (kTableMemory): some machines take no coins on blank memory (Beavis and
// Butt-Head, the A9 2026-12-08), and a Reset does not help them.
bool vpxBeforeStart(const std::string& entryPath, const std::string& saveDir,
                    const std::string& note, std::string* err) {
    const std::string table = tableOf(entryPath);
    if (table.empty()) {
        *err = "no one table in " + entryPath;
        return false;
    }
    const std::string root = vpxSaveRoot(saveDir);
    for (const char* part : kSaveParts) {
        const std::string there = table + "/" + part;
        if ((isFile(there) || isDir(there)) && !removeTree(there)) {
            *err = "could not clear " + there;
            return false;
        }
        const std::string mine = root + "/" + part;
        if ((isFile(mine) || isDir(mine)) && !copyInto(mine, there)) {
            *err = "could not put " + mine + " into " + table;
            return false;
        }
    }
    if (!vpxHasMachineMemory(saveDir)) {
        const std::string kept = table + "/" + kTableMemory;
        for (const std::string& name : memoryFiles(kept)) {
            if (!copyInto(kept + "/" + name, table + "/pinmame/nvram/" + name)) {
                *err = "could not put the table's own " + name + " into " + table;
                return false;
            }
            std::fprintf(stderr, "[pinball] a new player starts from the table's own %s\n",
                         name.c_str());
        }
    }
    if (!writePlayingNote(entryPath, note)) {
        *err = "could not mark " + entryPath + " as playing";
        return false;
    }
    return true;
}

// What afterEnd does for VPX: the save parts out of the table's folder into
// the person's, and only then the note goes. Files are copied over theirs and
// none removed: PinMAME and the script only ever add or rewrite them.
bool vpxAfterEnd(const std::string& entryPath, const std::string& saveDir, std::string* err) {
    const std::string table = tableOf(entryPath);
    if (table.empty()) {
        *err = "no one table in " + entryPath;
        return false;
    }
    const std::string root = vpxSaveRoot(saveDir);
    for (const char* part : kSaveParts) {
        const std::string there = table + "/" + part;
        if ((isFile(there) || isDir(there)) && !copyInto(there, root + "/" + part)) {
            // The note stays: the save is still only in the table's folder.
            *err = "could not copy " + there + " into " + root;
            return false;
        }
    }
    removePlayingNote(entryPath);
    return true;
}

bool prepareVpx(const Emulator& e, const std::string& romPath, int romId, int players,
                quality::Level level, std::string* err) {
    const std::string dir = home(e);
    storage::makeDirs(dir);
    const std::string table = tableDir(romPath);

    // THE PICTURE (#812, choice 5): every effect at every level, drawn at the
    // level's lines and shown full screen at the screen's own size. VPX's
    // AAFactor is the drawing size against the window's, never above 1, so a
    // 1080p television never draws at less than its own size.
    int w = 3840, h = 2160;
    if (const SDL_DisplayMode* dm = SDL_GetCurrentDisplayMode(SDL_GetPrimaryDisplay());
        dm && dm->w > 0 && dm->h > 0) {
        w = dm->w;
        h = dm->h;
    }
    const double aa = std::clamp(static_cast<double>(quality::vpinballLines(level)) / h, 0.5, 1.0);

    // THE SCORE CORNER (#812, choice 4): VPX's score view, top-left, by the
    // player's Score row, else by the rule (scoreRule). The TV-shaped box
    // for a video pack whose score screen is TV-shaped. Its place is
    // measured at 4K and scaled to the screen.
    const std::string own = tightened(readFile(ownIni(romPath)));
    const std::optional<bool> chosen = vpxScoreChoice(romId);
    const std::string scoreOut = chosen.value_or(scoreRule(table, own)) ? "2" : "0";
    const bool tvShaped = tvShapedScore(table);
    auto at4k = [w](int v) { return std::to_string(v * w / 3840); };
    const bool pack = isDir(table + "/pupvideos");

    std::deque<std::string> keep;   // the values IniSet points at
    auto v = [&keep](std::string s) { return keep.emplace_back(std::move(s)).c_str(); };
    std::vector<IniSet> sets = {
        // None of VPX's own boxes: its first-start wizard is done.
        {"Frontend", "SetupDone", "1"},
        {"Player", "PlayfieldFullScreen", "1"},
        {"Player", "PlayfieldWidth", v(std::to_string(w))},
        {"Player", "PlayfieldHeight", v(std::to_string(h))},
        // The table's desktop view, with its author's camera.
        {"Player", "BGSet", "0"},
        {"Player", "AAFactor", v(fixed(aa))},
        // Vertical sync at every level (agreed 2026-12-08).
        {"Player", "SyncMode", "1"},
        // Nudge, no tilt (choice 1): nobody loses a ball for nudging.
        {"Player", "SimulatedPlumb", "0"},
        // Rumble by the console's Rumble switch, else VPX's own strengths.
        {"Player", "RumbleMode", rumble::enabled() ? "3" : "0"},
        // The sound lean (choice 3's sound, agreed as the starting point):
        // table noises at 60%, the machine's sound and music at 150%.
        {"Player", "SoundVolume", "60"},
        {"Player", "AudioSource.PinMAME.Gain", "1.500000"},
        {"Player", "AudioSource.AltSound.Gain", "1.500000"},
        {"Player", "AudioSource.PUP.Gain", "1.500000"},
        {"Player", "AudioSource.WMP.Gain", "1.500000"},
        // A video pack's backglass video top-right, only with a pack: the
        // score corner's mirror, the TV-shaped box. VPX's own place for it
        // is the whole screen from top-left, over the score (#812, the A9
        // 2026-12-08, Terrifier).
        {"Backglass", "BackglassOutput", pack ? "2" : "0"},
        {"Backglass", "BackglassWndX", v(at4k(3840 - 107 - 884))},
        {"Backglass", "BackglassWndY", v(at4k(61))},
        {"Backglass", "BackglassWidth", v(at4k(884))},
        {"Backglass", "BackglassHeight", v(at4k(497))},
        {"ScoreView", "ScoreViewOutput", v(scoreOut)},
        {"ScoreView", "ScoreViewWndX", v(at4k(107))},
        {"ScoreView", "ScoreViewWndY", v(at4k(61))},
        {"ScoreView", "ScoreViewWidth", v(at4k(884))},
        {"ScoreView", "ScoreViewHeight", v(at4k(tvShaped ? 497 : 246))},
    };

    // THE CONTROLS (choice 1), the same on every seated player's controller,
    // so players take turns on their own: L2/R2 and L1/R1 flippers, A
    // launches, the right stick pulls the plunger, Start, Select a coin, Y
    // the extra ball, X and B the magna-saves, the left stick nudges. Guide
    // is VPX's Reset, which only the console presses (a first start). No
    // layout of VPX's own on top. Y only on a table with no machine ROM: on
    // one with a ROM, PinMAME's core.vbs answers the extra ball with a box
    // asking to add a ball to the trough (#812, the A9 2026-12-08). The
    // keyboard's key stays on both: it is VPX's own, and VPX reads an empty
    // mapping as its own again (src/core/LayeredINIPropertyStore.cpp).
    players = std::clamp(players, 1, cab::vpad::kMaxPlayers);
    const bool extraOnPads = !hasMachineRom(table);
    std::string devices = "Key";
    std::string left = "Key;225", right = "Key;229", launch = "Key;40", start = "Key;30",
                coin = "Key;34", extra = "Key;5", lmagna = "Key;224", rmagna = "Key;228",
                reset = "";
    for (int p = 0; p < players; ++p) {
        const std::string g = padId(p);
        devices += ";" + g;
        sets.push_back({"Input", v("Device." + g + ".Type"), "2"});
        sets.push_back({"Input", v("Device." + g + ".NoAutoLayout"), "1"});
        left += " | " + g + ";" + axis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER) + ";o;-0.300000 | " + g +
                ";" + button(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER);
        right += " | " + g + ";" + axis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) + ";o;-0.300000 | " + g +
                 ";" + button(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER);
        launch += " | " + g + ";" + button(SDL_GAMEPAD_BUTTON_SOUTH);
        start += " | " + g + ";" + button(SDL_GAMEPAD_BUTTON_START);
        coin += " | " + g + ";" + button(SDL_GAMEPAD_BUTTON_BACK);
        if (extraOnPads) extra += " | " + g + ";" + button(SDL_GAMEPAD_BUTTON_NORTH);
        lmagna += " | " + g + ";" + button(SDL_GAMEPAD_BUTTON_WEST);
        rmagna += " | " + g + ";" + button(SDL_GAMEPAD_BUTTON_EAST);
        reset += (reset.empty() ? "" : " | ") + g + ";" + button(SDL_GAMEPAD_BUTTON_GUIDE);
        // The plunger and the nudge, as VPX lays them out for a controller
        // itself (src/input/SDLInputHandler.h): position sensors, no dead
        // zone, full scale (src/input/PhysicsSensor.cpp, GetMappingString).
        const std::string n = std::to_string(p);
        sets.push_back({"Input", v("Mapping.Plunger" + n + ".Position"),
                        v(g + ";" + axis(SDL_GAMEPAD_AXIS_RIGHTY) + ";P;0.000000;1.000000;1.000000")});
        sets.push_back({"Input", v("Mapping.Nudge" + n + ".Type"), "0"});
        sets.push_back({"Input", v("Mapping.Nudge" + n + ".Strength"), "1.000000"});
        sets.push_back({"Input", v("Mapping.Nudge" + n + ".X"),
                        v(g + ";" + axis(SDL_GAMEPAD_AXIS_LEFTX) + ";P;0.000000;1.000000;1.000000")});
        sets.push_back({"Input", v("Mapping.Nudge" + n + ".Y"),
                        v(g + ";" + axis(SDL_GAMEPAD_AXIS_LEFTY) + ";P;0.000000;1.000000;1.000000")});
    }
    sets.push_back({"Input", "Devices", v(devices)});
    sets.push_back({"Input", "PlungerSensorCount", v(std::to_string(players))});
    sets.push_back({"Input", "NudgeSensorCount", v(std::to_string(players))});
    sets.push_back({"Input", "Mapping.LeftFlipper", v(left)});
    sets.push_back({"Input", "Mapping.RightFlipper", v(right)});
    sets.push_back({"Input", "Mapping.LaunchBall", v(launch)});
    sets.push_back({"Input", "Mapping.Start", v(start)});
    sets.push_back({"Input", "Mapping.Credit1", v(coin)});
    sets.push_back({"Input", "Mapping.ExtraBall", v(extra)});
    sets.push_back({"Input", "Mapping.LeftMagna", v(lmagna)});
    sets.push_back({"Input", "Mapping.RightMagna", v(rmagna)});
    sets.push_back({"Input", "Mapping.Reset", v(reset)});

    // Written whole each start, so nothing VPX kept from the last table
    // carries over; the table's own file with the same settings over it.
    if (!writeFile(dir + "/VPinballX.ini", applyIni("", sets, false)) ||
        !writeFile(dir + "/table.ini", applyIni(own, sets, false))) {
        *err = "could not write Visual Pinball X's settings in " + dir;
        return false;
    }
    std::fprintf(stderr,
                 "[standalone] Visual Pinball X at %dx%d drawn at %.2f, score corner %s%s, "
                 "%s, %d controller(s)\n",
                 w, h, aa, scoreOut == "0" ? "off" : "on", tvShaped ? " (TV-shaped)" : "",
                 pack ? "video pack" : "no video pack", players);
    return true;
}

// Run::start's arguments for Visual Pinball X, in the order
// standalone_internal.h states.
void vpxArgs(std::vector<std::string>& full, const std::string& dir, const std::string& romPath) {
    // THE TABLE'S FOLDER IS ITS WORKING FOLDER (above).
    full.insert(full.begin() + 1, {"--chdir", tableDir(romPath)});
    // SDL on gamescope's Xwayland, as phase 1 ran it (#812).
    full.insert(full.end() - 1, "SDL_VIDEODRIVER=x11");
    // ONLY THE VIRTUAL CONTROLLERS OPEN (vpad.h), as for every program. A
    // player's own pad seen beside them got VPX's "Apply Device Layout"
    // question and, applied, VPX's own buttons, its menu among them, on
    // top of the console's (#812, the A9 2026-12-08).
    full.insert(full.end() - 1, "SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT=" + cab::vpad::sdlIds());
    full.insert(full.end(), {"-PrefPath", dir, "-Ini", dir + "/VPinballX.ini", "-TableIni",
                             dir + "/table.ini", "-Play", romPath});
}

}  // namespace detail

bool vpxScoreOn(int romId, const std::string& entryPath) {
    if (const std::optional<bool> chosen = detail::vpxScoreChoice(romId)) return *chosen;
    const std::vector<std::string> tables = vpxTables(entryPath);
    if (tables.size() != 1) return false;
    return detail::scoreRule(detail::tableDir(tables.front()),
                             detail::tightened(detail::readFile(detail::ownIni(tables.front()))));
}

void setVpxScoreOn(int romId, bool on) {
    json_object* o = detail::loadScore();
    json_object_object_add(o, std::to_string(romId).c_str(), json_object_new_string(on ? "on" : "off"));
    storage::makeDirs(storage::configDir());
    const std::string tmp = detail::scorePath() + ".part";
    if (json_object_to_file_ext(tmp.c_str(), o, JSON_C_TO_STRING_PRETTY) != 0 ||
        std::rename(tmp.c_str(), detail::scorePath().c_str()) != 0)
        std::fprintf(stderr, "[pinball] could not write %s\n", detail::scorePath().c_str());
    json_object_put(o);
}

bool keepTableMemory(const std::string& entryPath, std::string* err) {
    const std::string table = detail::tableOf(entryPath);
    if (table.empty()) return true;
    // A FOLDER THAT HOLDS A PLAYER'S SAVE IS NOT AS ROMM SENT IT: one fetched
    // again over a game that went down (launch_routes.cpp keeps such a
    // folder's files) has that player's memory where the table's own would
    // be, so what was kept before stays as it is.
    if (hasPlayingNote(entryPath)) return true;
    const std::string kept = table + "/" + detail::kTableMemory;
    if (detail::isDir(kept) && !detail::removeTree(kept)) {
        *err = "could not clear " + kept;
        return false;
    }
    // Where the file is today, then where older packs had it; the first of a
    // name is the one kept.
    for (const char* from : {"pinmame/nvram", "nvram"}) {
        const std::string dir = table + "/" + from;
        for (const std::string& name : detail::memoryFiles(dir)) {
            if (detail::isFile(kept + "/" + name)) continue;
            if (!detail::copyInto(dir + "/" + name, kept + "/" + name)) {
                *err = "could not keep the table's own " + name + " in " + kept;
                return false;
            }
            std::fprintf(stderr, "[pinball] the table came with machine memory, %s/%s: kept\n",
                         from, name.c_str());
        }
    }
    return true;
}

bool pressesResetFirst(const Emulator& e, const std::string& entryPath,
                       const std::string& saveDir) {
    if (std::strcmp(e.core, "vpinball") != 0) return false;
    const std::string table = detail::tableOf(entryPath);
    return !table.empty() && detail::hasMachineRom(table) &&
           !detail::vpxHasMachineMemory(saveDir) &&
           detail::memoryFiles(table + "/" + detail::kTableMemory).empty();
}

}  // namespace cab::standalone
