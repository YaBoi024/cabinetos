// Four players through each console's own adapter. See multitap.h.

#include "multitap.h"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <mutex>
#include <sstream>

#include "lightgun_games.h"

namespace multitap {

namespace {

// RETRO_DEVICE_SUBCLASS(RETRO_DEVICE_JOYPAD, n), as libretro.h makes it.
constexpr unsigned joypadSubclass(unsigned n) { return ((n + 1) << 8) | 1u; }
// Snes9x's "Multitap" (libretro/libretro.cpp, RETRO_DEVICE_JOYPAD_MULTITAP).
constexpr unsigned kSnesMultitap = joypadSubclass(0);
// FCEUmm's "Gamepad", where its "Auto" is the plain joypad
// (src/drivers/libretro/libretro.c, RETRO_DEVICE_GAMEPAD).
constexpr unsigned kNesGamepad = joypadSubclass(1);
// Genesis Plus GX's 3-button 4 Way Play and Team Player (libretro/libretro.c,
// RETRO_DEVICE_MDPAD_3B_WAYPLAY and _TEAMPLAYER).
constexpr unsigned kWayPlay = joypadSubclass(3);
constexpr unsigned kTeamPlayer = joypadSubclass(5);

constexpr const char* kListEnv = "CABINETOS_FOUR_PLAYER_GAMES";
constexpr const char* kListPath = "/usr/share/cabinetos/four-player-games.txt";

const char* systemName(const Start& s) {
    if (s.core == "pcsx_rearmed") return "PlayStation";
    if (s.core == "beetle_saturn") return "Saturn";
    if (s.core == "snes9x") return "SNES";
    if (s.core == "fceumm") return "NES";
    if (s.core == "pcsx2") return "PlayStation 2";
    if (s.core == "genesis_plus_gx" && s.platform == "genesis") return "Genesis";
    return nullptr;
}

bool adapterWord(const std::string& w) {
    return w == "4wayplay" || w == "teamplayer1" || w == "teamplayer2";
}

// "<slug> crc:<crc32> <adapter> <name>" per line, by "<slug> crc:<crc32>".
using List = std::map<std::string, std::string>;
void parse(std::istream& in, List& l) {
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream words(line);
        std::string slug, key, adapter;
        if (words >> slug >> key >> adapter && adapterWord(adapter)) l[slug + " " + key] = adapter;
    }
}

const List& list() {
    static List l;
    static std::once_flag once;
    std::call_once(once, [] {
        const char* env = std::getenv(kListEnv);
        const std::string path = env && *env ? env : kListPath;
        std::ifstream in(path);
        if (!in) {
            std::fprintf(stderr, "[multitap] no list of four-player games at %s; Genesis keeps two players\n",
                         path.c_str());
            return;
        }
        parse(in, l);
        std::fprintf(stderr, "[multitap] %zu four-player games in the list\n", l.size());
    });
    return l;
}

bool listNames(const List& l, const std::string& slug) {
    const auto it = l.lower_bound(slug + " ");
    return it != l.end() && it->first.rfind(slug + " ", 0) == 0;
}

// Why the adapter stays out, or null when it goes in.
const char* whyNot(const Start& s) {
    if (s.gunGame) return "a light-gun game";
    if (s.guitar) return "a guitar is seated";
    if (s.players < 3) return s.players == 1 ? "1 player" : "2 players";
    return nullptr;
}

Plan gNow;
bool gPlaying = false;
bool gOutForPlayers = false;
bool gJoinSaid = false;
unsigned gReadSaid = 0;  // ports 3 and 4 already said read, one bit each

// Whether the game would take its adapter with four players.
bool takesAdapter(const Start& s) {
    return systemName(s) != nullptr && (s.core != "genesis_plus_gx" || adapterWord(s.listed));
}

}  // namespace

std::string listed(const std::string& platformSlug, const std::string& path) {
    const List& l = list();
    if (!listNames(l, platformSlug)) return {};
    const std::string key = lightgun::cartridgeFingerprint(platformSlug, path);
    const auto it = key.empty() ? l.end() : l.find(platformSlug + " " + key);
    return it == l.end() ? std::string() : it->second;
}

Plan decide(const Start& s) {
    Plan p;
    const char* name = systemName(s);
    if (!name) return p;
    if (const char* why = whyNot(s)) {
        p.line = std::string("[multitap] ") + name + ": no adapter, " + why;
        return p;
    }
    if (!takesAdapter(s)) {
        p.line = std::string("[multitap] ") + name + ": no adapter, not on the list of four-player games";
        return p;
    }
    if (s.core == "pcsx_rearmed") {
        p.adapter = "the PlayStation Multitap in port 1";
        p.options["pcsx_rearmed_multitap"] = "port 1";
        p.secondSocket = 4;
    } else if (s.core == "beetle_saturn") {
        p.adapter = "the Saturn 6 Player adapter in port 2";
        p.options["beetle_saturn_multitap_port2"] = "enabled";
    } else if (s.core == "snes9x") {
        p.adapter = "the SNES Super Multitap in port 2";
        p.portDevice[1] = kSnesMultitap;
    } else if (s.core == "fceumm") {
        p.adapter = "the NES Four Score";
        p.portDevice[2] = p.portDevice[3] = kNesGamepad;
    } else if (s.listed == "4wayplay") {
        p.adapter = "EA's 4 Way Play";
        p.portDevice[0] = p.portDevice[1] = kWayPlay;
    } else if (s.listed == "teamplayer1") {
        p.adapter = "Sega's Team Player in port 1";
        p.portDevice[0] = kTeamPlayer;
    } else if (s.listed == "teamplayer2") {
        p.adapter = "Sega's Team Player in port 2";
        p.portDevice[1] = kTeamPlayer;
    } else {
        p.adapter = "a PlayStation 2 Multitap in each port";
        p.ps2 = true;
    }
    p.core = s.core;
    p.line = std::string("[multitap] ") + name + ": " + std::to_string(s.players) +
             " players, " + p.adapter + "; players 3 and 4 in ports 3 and 4";
    return p;
}

const Plan& begin(const Start& start) {
    gNow = decide(start);
    gPlaying = true;
    gOutForPlayers = takesAdapter(start) && start.players < 3 && !start.gunGame && !start.guitar;
    gJoinSaid = false;
    gReadSaid = 0;
    if (!gNow.line.empty()) std::fprintf(stderr, "%s\n", gNow.line.c_str());
    return gNow;
}

void done() {
    gNow = Plan{};
    gPlaying = false;
    gOutForPlayers = false;
    gJoinSaid = false;
    gReadSaid = 0;
}

unsigned portDevice(unsigned port) {
    return gPlaying && port < kPorts ? gNow.portDevice[port] : 0;
}

int copyOf(unsigned port) {
    return gPlaying && gNow.secondSocket >= 0 && port == static_cast<unsigned>(gNow.secondSocket)
               ? 1
               : -1;
}

bool tellPortsAfterState() { return gPlaying && gNow.core == "beetle_saturn"; }

bool ps2() { return gPlaying && gNow.ps2; }

void read(unsigned port) {
    if (!gPlaying || gNow.core != "pcsx_rearmed" || (port != 2 && port != 3) ||
        (gReadSaid >> port) & 1u)
        return;
    gReadSaid |= 1u << port;
    std::fprintf(stderr, "[multitap] the game reads player %u's port\n", port + 1);
}

void joined(int players) {
    if (!gOutForPlayers || gJoinSaid || players < 3) return;
    gJoinSaid = true;
    std::fprintf(stderr,
                 "[multitap] player %d joined during the game: the adapter goes in when the "
                 "game is started again\n",
                 players);
}

int test() {
    int failures = 0;
    auto check = [&](bool ok, const char* what) {
        std::printf("  %s  %s\n", ok ? "ok  " : "FAIL", what);
        if (!ok) ++failures;
    };
    auto start = [](const char* core, int players) {
        Start s;
        s.core = core;
        s.players = players;
        return s;
    };
    // NOTHING GOES IN: the plan is the plain one, every port the usual pad.
    auto none = [](const Plan& p) {
        if (!p.adapter.empty() || !p.options.empty() || p.ps2 || p.secondSocket >= 0)
            return false;
        for (unsigned d : p.portDevice)
            if (d) return false;
        return true;
    };
    const char* five[] = {"pcsx_rearmed", "beetle_saturn", "snes9x", "fceumm", "pcsx2"};

    std::printf("1 or 2 players, a guitar, a gun: nothing changes\n");
    for (const char* core : five) {
        const std::string c = core;
        check(none(decide(start(core, 1))), (c + ": 1 player, no adapter").c_str());
        check(none(decide(start(core, 2))), (c + ": 2 players, no adapter").c_str());
        Start guitar = start(core, 4);
        guitar.guitar = true;
        check(none(decide(guitar)), (c + ": 4 players with a guitar, no adapter").c_str());
        Start gun = start(core, 3);
        gun.gunGame = true;
        check(none(decide(gun)), (c + ": a light-gun game with 3 players, no adapter").c_str());
    }

    std::printf("LinkUp: two players, whatever the TV has on\n");
    check(none(decide(start("snes9x", 2))), "a LinkUp game counts 2 players, no adapter");

    std::printf("Every other system: nothing, not even a line\n");
    for (const char* core : {"genesis_plus_gx", "flycast", "mupen64plus", "dolphin", "opera",
                             "beetle_pce_fast", "mame_libretro", "fbneo_libretro", "picodrive"}) {
        const Plan p = decide(start(core, 4));
        check(none(p) && p.line.empty(), (std::string(core) + ": 4 players, untouched").c_str());
    }

    std::printf("The Genesis's core on the Master System, Game Gear and Sega CD: untouched\n");
    for (const char* slug : {"sms", "gamegear", "segacd", ""}) {
        Start s = start("genesis_plus_gx", 4);
        s.platform = slug;
        s.listed = "teamplayer2";
        const Plan p = decide(s);
        check(none(p) && p.line.empty(),
              (std::string("genesis_plus_gx on \"") + slug + "\", 4 players: untouched").c_str());
    }

    std::printf("Genesis: only a game on the list, and as the list says\n");
    auto genesis = [&](int players, const char* adapter) {
        Start s = start("genesis_plus_gx", players);
        s.platform = "genesis";
        s.listed = adapter;
        return s;
    };
    for (const char* word : {"4wayplay", "teamplayer1", "teamplayer2"}) {
        const std::string w = word;
        check(none(decide(genesis(1, word))), (w + ", 1 player: no adapter").c_str());
        check(none(decide(genesis(2, word))), (w + ", 2 players: no adapter").c_str());
        Start g = genesis(4, word);
        g.guitar = true;
        check(none(decide(g)), (w + ", 4 players with a guitar: no adapter").c_str());
        g = genesis(3, word);
        g.gunGame = true;
        check(none(decide(g)), (w + ", a light-gun game with 3 players: no adapter").c_str());
    }
    {
        const Plan off = decide(genesis(4, ""));
        check(none(off) && off.line.find("not on the list") != std::string::npos,
              "a Genesis game not on the list, 4 players: no adapter, and the line says why");
        check(none(decide(genesis(4, "teamplayer3"))), "a word the list does not know: no adapter");
        for (int n : {3, 4}) {
            const std::string four = std::to_string(n) + " players";
            const Plan wp = decide(genesis(n, "4wayplay"));
            check(wp.options.empty() && wp.portDevice[0] == 0x401 && wp.portDevice[1] == 0x401 &&
                      !wp.portDevice[2] && !wp.portDevice[3] && wp.secondSocket < 0,
                  ("Genesis 4wayplay, " + four + ": the 4 Way Play (0x401) in ports 1 and 2").c_str());
            const Plan t1 = decide(genesis(n, "teamplayer1"));
            check(t1.options.empty() && t1.portDevice[0] == 0x601 && !t1.portDevice[1] &&
                      !t1.portDevice[2] && !t1.portDevice[3] && t1.secondSocket < 0,
                  ("Genesis teamplayer1, " + four + ": the Team Player (0x601) in port 1").c_str());
            const Plan t2 = decide(genesis(n, "teamplayer2"));
            check(t2.options.empty() && !t2.portDevice[0] && t2.portDevice[1] == 0x601 &&
                      !t2.portDevice[2] && !t2.portDevice[3] && t2.secondSocket < 0,
                  ("Genesis teamplayer2, " + four + ": port 1 a pad, the Team Player in port 2").c_str());
        }
    }
    {
        List l;
        std::istringstream text(
            "# a comment\n"
            "genesis crc:0000aaaa 4wayplay A Game (USA)\n"
            "genesis crc:0000bbbb teamplayer2 Another (Europe)\n"
            "genesis crc:0000cccc sixplayer Not A Word\n"
            "genesis crc:0000dddd\n");
        parse(text, l);
        check(l.size() == 2 && l.at("genesis crc:0000aaaa") == "4wayplay" &&
                  l.at("genesis crc:0000bbbb") == "teamplayer2",
              "the list read: two good lines kept, an unknown word and a short line left out");
        check(listNames(l, "genesis") && !listNames(l, "gen") && !listNames(l, "sms"),
              "the list names Genesis games and no other system's");
    }
    if (std::ifstream shipped("data/four-player-games.txt"); shipped) {
        std::string line;
        int lines = 0;
        bool genesisOnly = true;
        std::stringstream all;
        while (std::getline(shipped, line)) {
            if (line.empty() || line[0] == '#') continue;
            ++lines;
            // As cartridgeFingerprint writes it: eight lower-case hex digits,
            // or the game never matches and silently keeps two players.
            bool written = line.rfind("genesis crc:", 0) == 0 && line.size() > 20 && line[20] == ' ';
            for (size_t i = 12; written && i < 20; ++i)
                written = (line[i] >= '0' && line[i] <= '9') || (line[i] >= 'a' && line[i] <= 'f');
            genesisOnly &= written;
            all << line << "\n";
        }
        List real;
        parse(all, real);
        check(lines > 0 && static_cast<int>(real.size()) == lines && genesisOnly,
              ("the shipped list: " + std::to_string(lines) +
               " Genesis games, each fingerprint as the console writes it, every line read, none twice").c_str());
    } else {
        std::printf("  --    the shipped list is not at data/four-player-games.txt from here\n");
    }

    std::printf("3 or 4 players: the adapter goes in, players 3 and 4 in ports 3 and 4\n");
    for (int n : {3, 4}) {
        const std::string four = std::to_string(n) + " players";
        const Plan ps1 = decide(start("pcsx_rearmed", n));
        check(ps1.secondSocket == 4 && decide(start("beetle_saturn", n)).secondSocket < 0 &&
                  decide(start("snes9x", n)).secondSocket < 0 &&
                  decide(start("fceumm", n)).secondSocket < 0,
              ("PlayStation alone, " + four + ": player 2 also in the second socket (port 5)")
                  .c_str());
        check(ps1.options.size() == 1 && ps1.options.at("pcsx_rearmed_multitap") == "port 1" &&
                  !ps1.portDevice[0] && !ps1.portDevice[1] && !ps1.portDevice[2] &&
                  !ps1.portDevice[3] && !ps1.ps2,
              ("PlayStation, " + four + ": pcsx_rearmed_multitap port 1, the ports as before")
                  .c_str());
        const Plan saturn = decide(start("beetle_saturn", n));
        check(saturn.options.size() == 1 &&
                  saturn.options.count("beetle_saturn_multitap_port2") &&
                  saturn.options.at("beetle_saturn_multitap_port2") == "enabled" &&
                  !saturn.portDevice[0] && !saturn.portDevice[1] && !saturn.portDevice[2] &&
                  !saturn.portDevice[3] && !saturn.ps2,
              ("Saturn, " + four + ": beetle_saturn_multitap_port2 enabled, port 1 a pad").c_str());
        const Plan snes = decide(start("snes9x", n));
        check(snes.options.empty() && snes.portDevice[0] == 0 && snes.portDevice[1] == 0x101 &&
                  snes.portDevice[2] == 0 && snes.portDevice[3] == 0,
              ("SNES, " + four + ": the Super Multitap (0x101) in port 2, port 1 a pad").c_str());
        const Plan nes = decide(start("fceumm", n));
        check(nes.options.empty() && nes.portDevice[0] == 0 && nes.portDevice[1] == 0 &&
                  nes.portDevice[2] == 0x201 && nes.portDevice[3] == 0x201,
              ("NES, " + four + ": the Four Score, Gamepad (0x201) in ports 3 and 4").c_str());
        const Plan ps2 = decide(start("pcsx2", n));
        check(ps2.ps2 && ps2.options.empty(),
              ("PlayStation 2, " + four + ": PCSX2's multitaps").c_str());
    }

    std::printf("The game now playing\n");
    begin(start("snes9x", 4));
    check(portDevice(1) == 0x101 && portDevice(0) == 0 && portDevice(7) == 0,
          "a 4-player SNES game: port 2 is the multitap, no other port changes");
    done();
    check(portDevice(1) == 0, "after the game, no port is the adapter's");
    begin(start("pcsx_rearmed", 4));
    read(2);
    read(2);
    read(3);
    check(gReadSaid == 0b1100u, "PlayStation: player 3's and player 4's ports said read, once each");
    done();
    begin(start("pcsx_rearmed", 2));
    read(2);
    check(gReadSaid == 0, "PlayStation without the adapter: nothing said read");
    done();
    begin(start("snes9x", 4));
    read(2);
    check(gReadSaid == 0, "SNES, whose core reads every port: nothing said read");
    done();
    begin(start("pcsx_rearmed", 3));
    check(copyOf(4) == 1 && copyOf(1) < 0 && copyOf(3) < 0,
          "a 3-player PlayStation game: port 5 answers as player 2's pad");
    done();
    check(copyOf(4) < 0, "after it, port 5 is nobody's");
    begin(start("pcsx_rearmed", 2));
    check(copyOf(4) < 0, "a 2-player PlayStation game: port 5 is nobody's, as before");
    done();
    begin(start("beetle_saturn", 4));
    bool noCopy = true;
    for (unsigned port = 0; port < 8; ++port)
        if (copyOf(port) >= 0) noCopy = false;
    check(noCopy && tellPortsAfterState(),
          "a 4-player Saturn game: no port is a copy of player 2, every port told again after a state");
    done();
    begin(start("beetle_saturn", 2));
    check(!tellPortsAfterState(), "a 2-player Saturn game: nothing told after a state, as before");
    done();
    begin(start("pcsx_rearmed", 4));
    check(!tellPortsAfterState(), "PlayStation: nothing told again after a state");
    done();
    begin(start("fceumm", 2));
    check(gOutForPlayers, "a 2-player NES game: a third player joining is said");
    joined(3);
    check(gJoinSaid && portDevice(2) == 0, "said once, the adapter still out until a restart");
    done();
    begin(genesis(2, ""));
    check(!gOutForPlayers, "a 2-player Genesis game not on the list: a third player joining is not said");
    done();
    begin(genesis(2, "teamplayer1"));
    check(gOutForPlayers, "a 2-player Genesis game on the list: a third player joining is said");
    done();
    Start guitar = start("pcsx2", 2);
    guitar.guitar = true;
    begin(guitar);
    check(!gOutForPlayers, "a guitar game: a third player joining is not said");
    done();

    std::printf("%s\n", failures ? "multitap test: FAILED" : "multitap test: all ok");
    return failures ? 1 : 0;
}

}  // namespace multitap
