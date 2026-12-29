// The Wii Balance Board, as the console keeps it: which are paired, which are
// on, and switching one off when it is left on. Paired, connected and handed to
// Dolphin the way a Wii Remote is (wiiremote.h, wiibridge/), but NEVER A REMOTE:
// no player, no player light, no presses in the menus, and it un-greys no
// game. Its battery is in the top bar as WB while it is on (battery.h, board).
// A Wii game's board is Dolphin's fifth slot, turned on in its own
// configuration (dolphinprep.h, prepareBalanceBoard).

#pragma once

#include <chrono>
#include <cstdint>
#include <string>
#include <vector>

#include "wiiremote.h"

namespace wiiboard {

// A Bluetooth name that is a board's: it starts "Nintendo RVL-WBC", the test
// Dolphin and Wii software use. Its id is a Remote's, 057E:0306.
bool isName(const std::string& name);

// The paired boards, set by wiiremote::refresh, which reads both.
void setPaired(std::vector<wiiremote::Paired> boards);
std::vector<wiiremote::Paired> known();
bool anyPaired();

// THE BOARDS THAT ARE ON NOW, by address, from wiiremote's reading thread, and
// whether a Wii game runs. Returns the ones to switch off: on for five minutes
// (a Remote's own idle time) with no Wii game running, each named once. The
// time starts when it comes on and again when a Wii game ends; the board is
// not read, so standing on it does not count. This is the only rule that
// switches a board off: the bridge never does (wiibridge/board.cpp,
// boardStaysOn).
std::vector<std::string> follow(const std::vector<std::string>& on, bool wiiGame,
                                std::chrono::steady_clock::time_point now);

// WHETHER A BOARD STILL WAITS for the game that is starting (wiiremote.h,
// holdBoards): until ten seconds of it have run, counted in its own frames, so
// a game held on "Press (A) to continue" or paused does not use them up.
bool stillWaits(bool playing, uint64_t framesRun);

// --wii-board-test
int test();

}  // namespace wiiboard
