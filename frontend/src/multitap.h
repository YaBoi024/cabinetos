// Four players through each console's own adapter (multitap), decided with
// MMagTech 2026-12-04 (docs/decisions/2026-12-04-four-player-adapters.md).
//
// THE SIX SYSTEMS whose real console took four players only through an
// adapter: PlayStation, PlayStation 2, Saturn, SNES, NES and Genesis. Every
// other system already takes four players without one, and nothing here
// touches it, nor the Master System, Game Gear or Sega CD on the Genesis's
// core.
//
// ONE RULE, AND ON GENESIS A LIST. The adapter goes in only when, as the
// game starts:
// - someone is in seat 3 or 4;
// - no guitar is seated and the game is no light-gun game;
// - on Genesis, the game is on the list of four-player games (listed).
// Otherwise every port and every option is exactly as before this file.
// Remote Play counts the same way: while a device streams, its controllers
// are the players (players.h), so three on one device bring the adapter in
// (docs/decisions/2026-12-17-four-player-adapters-in-remote-play.md). A
// LinkUp game has two players (players::Seats::count), so it never reaches
// three. A player who joins mid-game is heard once the game is started again.
//
// ONLY EMULATOR SETTINGS CHANGE, never emulator code: a core option for
// PCSX ReARMed and Beetle Saturn, the device the core offers in a port for
// Snes9x and FCEUmm, and PCSX2's own multitap setting (frontend/ps2). Read at
// our pins, 2026-12-04:
// - PlayStation: pcsx_rearmed_multitap "port 1"; players 1 to 4 read ports 1
//   to 4. Memory cards are the two of before.
// - PLAYER 2 IS ALSO IN THE CONSOLE'S SECOND SOCKET there, as on PS2: with
//   the adapter in port 1 the core reads that socket from its 5th port
//   (libretro/pad.c PAD2_startPoll), so a two-player game started with a
//   third controller on still hears player 2 there (secondSocket, copyOf).
// - Saturn: beetle_saturn_multitap_port2 "enabled", the adapter in the
//   second socket; player 1 in port 1, players 2 to 4 in the tap, ports 2 to
//   4, so no copy is needed (why not port 1: the decision file).
// - SNES: the Super Multitap in SNES port 2, as Super Bomberman takes it;
//   player 1 in port 1, players 2 to 4 in the tap, ports 2 to 4.
// - NES: the Four Score, FCEUmm's "Gamepad" in ports 3 and 4. Its "Auto",
//   the plain joypad, is a Four Score player only in a game on FCEUmm's own
//   list.
// - PlayStation 2: PCSX2's multitaps, one in each port, players 2 to 4 in
//   both, since its games differ on the port (frontend/ps2/CabinetPS2Slots.h).
// - GENESIS BY THE LIST, since its games take two adapters, EA's 4 Way Play
//   and Sega's Team Player, and the Team Player in either socket, and the
//   wrong one stalls or freezes a game. /usr/share/cabinetos/four-player-games.txt
//   (frontend/data) names each game by its cartridge's fingerprint, as the
//   light gun list does (lightgun_games.h, cartridgeFingerprint), and which
//   adapter it takes; each line was tried on the console before it went in.
//   A game not on it keeps its two players. Genesis Plus GX's own devices:
//   "4wayplay" its 4 Way Play (0x401) in both ports, "teamplayer1" and
//   "teamplayer2" its Team Player (0x601) in port 1 or port 2. It numbers
//   the players in order through what is plugged in (libretro.c,
//   osd_input_update_internal_bitmasks), so players 1 to 4 are ports 1 to 4
//   with each. The 4 Way Play's and a first-socket Team Player's pads are
//   3-button; with the Team Player in the second socket the core leaves the
//   pads to the cartridge's own header (input.c, input_init). Each game on
//   the list was tried as it runs here.
//
// WHAT A REPORT SAYS. Each start of a game on the six says, in one line
// beginning "[multitap]", whether the adapter went in and why, and where
// players 3 and 4 are; the diagnostic report keeps every line of a game
// (cabinetos-report, section_games). A third player arriving mid-game says
// it is heard after a restart. On PlayStation, the first time the game reads
// player 3's or player 4's port it says so once (read): PCSX ReARMed reads
// the tap's other pads only when the game asks for them (libpcsxcore/pad.c,
// PAD1_startPoll), so a report of "player 3 does nothing" with no such line
// is a game that never looked there, not a controller fault. The other cores
// read every port every frame, and PCSX2 reads its pads inside itself, so
// they have no such line.

#pragma once

#include <map>
#include <string>

namespace multitap {

constexpr int kPorts = 4;

// What the game starts with (launch.cpp, App::loadLaunchedGame).
struct Start {
    std::string core;       // the libretro core's name, or "pcsx2"
    std::string platform;   // RomM's platform slug: "genesis", not "sms" or "segacd"
    std::string listed;     // the list's adapter for the game (listed), or empty
    int players = 1;        // players::count()
    bool guitar = false;    // a guitar is seated as one of them (guitar::seated)
    bool gunGame = false;   // a light-gun game (the lists, or PCSX2's own)
};

// What goes in. `adapter` is empty when nothing does, and then the rest is
// empty too: every port and option as before.
struct Plan {
    std::string adapter;                        // for the log line: "the SNES Super Multitap"
    std::map<std::string, std::string> options; // core options to set
    unsigned portDevice[kPorts] = {};           // per port, 0 for the usual pad
    bool ps2 = false;                           // PCSX2's multitaps, one in each port
    int secondSocket = -1;                      // the port player 2 is copied to, or -1
    std::string core;                           // the core it is for, when one goes in
    std::string line;                           // the "[multitap]" line said
};

// The rule. No SDL, no core: `--multitap-test` walks every case.
Plan decide(const Start& start);

// THE LIST'S ADAPTER FOR A GAME: "4wayplay", "teamplayer1" or "teamplayer2"
// for the cartridge in `path` when the list names it on `platformSlug`, else
// empty. Reads the cartridge, so on the launch's worker (launch_routes.cpp).
// The list is read on first use; CABINETOS_FOUR_PLAYER_GAMES names another.
std::string listed(const std::string& platformSlug, const std::string& path);

// THE GAME NOW PLAYING: decides, says the line, and keeps the plan for
// joined() and portDevice(). `done()` forgets it as the game ends.
const Plan& begin(const Start& start);
void done();

// The device for port `port` of the game now playing, or 0 for the usual pad
// (Core::loadGame, Core::setPlayers).
unsigned portDevice(unsigned port);

// Whether each port must be told again what it holds after a state loads:
// Beetle Saturn puts back the devices a state was made with (input.c at our
// pin, input_StateActionDevices), so a state made before player 4 joined
// would empty player 4's port (Core::loadState).
bool tellPortsAfterState();

// The port whose pad and rumble are player 2's copy (Plan::secondSocket) in
// the game now playing: 1, player 2's own port; or -1 for any other port.
int copyOf(unsigned port);

// Whether PCSX2's multitaps go in for the game now playing
// (Core::startPs2Game).
bool ps2();

// The core read port `port` (Core's inputState): on PlayStation, with the
// adapter in, said once for player 3's and once for player 4's.
void read(unsigned port);

// The players now, each frame of a game: a third or fourth arriving while
// the adapter is out is said once, heard after a restart.
void joined(int players);

int test();

}  // namespace multitap
