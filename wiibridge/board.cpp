// SPDX-License-Identifier: GPL-2.0-or-later
//
// cabinetos-wii-bridge: what is a Wii Balance Board's own. Everything else it
// shares with the Remotes: its stand-in, in bridge.cpp, and a Remote's rules
// (coming back to it, what Linux's driver undoes), in remote.cpp: a board
// speaks a Remote's reports, with the board as its extension.
//
// IT IS KNOWN BY ITS NAME, the test Dolphin and Wii software use: its Bluetooth
// id is a Remote's, 057E:0306.
//
// ITS STAND-IN HAS ANOTHER ID, 057E:0000, which nothing real has. Cemu takes
// every 057E:0306 for a Remote without asking its name (HidapiWiimote.cpp,
// get_devices), so with a Remote's id a board would be a Wii U player's Remote
// that answers nothing. Dolphin takes a board by its name alone (IOhidapi.cpp).
//
// NO MIIS: they are kept on a Remote, by its player light, and a board shows
// player 1's light, so its reads would be answered with player 1's Miis.
//
// OFF, ITS STAND-IN GOES, unless a game has it open. A Remote's always stays
// (remote.cpp, detach), and a game started then takes the silent stand-in, asks
// it one question, gets no answer and never asks again. Nothing greys a board
// game while its board is off, so that is met: with no stand-in the game has
// nothing to give up on, and takes the board whenever it comes on. Measured with
// a stand-in board in Wii Fit Plus, 2026-12-21: on 40 seconds into the game it
// was set up within a second; behind a silent stand-in, never. While a game has
// it open it stays, as a Remote's does: libretro's Dolphin crashes without it.

//
// ITS LIGHT IS ON WHILE IT IS CONNECTED, as on a Wii. It has one, in its front
// button, and it is a Remote's first (0x10 in a light report, 0x11), the one
// Linux's driver gives it. A game asks for its own pattern, and on the A9
// 2026-12-21 a board in play sat dark: so whatever a game asks for, the board's
// light stays on, and it is put on when the board comes on.
//
// IT STAYS ON WHEN A GAME LETS IT GO. A Remote is switched off then, as a Wii
// does (remote.cpp, checkDropped), but a game lets the board go at every quit to
// Home too, and switched off there it was not taken by the next board game until
// someone pressed its front button. So the bridge never switches a board off:
// the console does, after five minutes on with no Wii game
// (frontend/src/wiiboard.cpp, follow). MMagTech, 2026-12-22.

#include "bridge.h"

namespace wiibridge {

bool isBoardName(const std::string& name) { return name.rfind("Nintendo RVL-WBC", 0) == 0; }

bool boardLetsGo(const Remote& r) { return r.board && r.real < 0 && !r.open; }

bool boardStaysOn(const Remote& r) { return r.board; }

uint8_t boardLight(uint8_t asked) { return static_cast<uint8_t>((asked & 0x0f) | 0x10); }

// A board's light on, as it comes on (boardLight).
void lightBoard(Remote& r) {
    const uint8_t on[2] = {0x11, boardLight(0x00)};
    toReal(r, on, sizeof on);
    sentOurs(r, on, sizeof on);
}

}  // namespace wiibridge
