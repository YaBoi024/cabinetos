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
// AND IT WAITS WHILE A WII GAME STARTS (#866). Dolphin connects a board that is
// already on about a second before some games are ready to hear of it, and a game
// that asks for the board's calibration only as it connects (Skate It) then never
// asks: it sees the board and never its weight. So the console says when a Wii game
// is starting and when it is well up (SIGUSR1 and SIGUSR2, wiiremote.cpp,
// holdBoards), and between the two no board has a stand-in. Measured on the VM with
// a stand-in board, 2026-12-22: on at the start, no weight in 8 of 8; on 4 to 11
// seconds in, weight in 7 of 7.
//
// THEN IT IS OFFERED UNTIL THE GAME TAKES IT (#866). A game may refuse a board for
// a while: Rayman Raving Rabbids TV Party does until its first screen is passed,
// and Dolphin asks a game only once. On a Wii the player presses the board's button
// when the game asks for it, and it connects then; Dolphin does the same with our
// patch (cores/build-core.sh, its dolphin block). So a board no game has taken yet
// has its button pressed for it every five seconds, for five minutes. Taken is the
// game asking it for more than its button (Remote::driven), which Dolphin never
// does itself; a game that refuses it may still read a byte of it first. After that
// only the player's press counts: a game that lets the board go does not want it.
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

volatile sig_atomic_t gHoldBoards = 0;

bool boardLetsGo(const Remote& r) { return r.board && !r.open && (r.real < 0 || gHoldBoards); }

bool boardStaysOn(const Remote& r) { return r.board; }

constexpr auto kOfferEvery = std::chrono::seconds(5);
constexpr auto kOfferPress = std::chrono::milliseconds(100);
constexpr int kOffers = 60;

void boardOpened(Remote& r) {
    r.offers = 0;
    r.offering = r.driven = false;
    r.offerAt = std::chrono::steady_clock::now() + kOfferEvery;
}

void offerBoard(Remote& r) {
    if (!r.board || !r.open || r.real < 0 || std::chrono::steady_clock::now() < r.offerAt) return;
    if (!r.offering && (r.driven || r.offers >= kOffers)) return;
    r.offering = !r.offering;
    if (r.offering) ++r.offers;
    r.offerAt = std::chrono::steady_clock::now() + (r.offering ? kOfferPress : kOfferEvery);
    const uint8_t rep[3] = {0x30, r.btn1, static_cast<uint8_t>(r.offering ? r.btn2 | kBoardButton : r.btn2)};
    toGame(r, rep, sizeof rep);
}

uint8_t boardLight(uint8_t asked) { return static_cast<uint8_t>((asked & 0x0f) | 0x10); }

// A board's light on, as it comes on (boardLight).
void lightBoard(Remote& r) {
    const uint8_t on[2] = {0x11, boardLight(0x00)};
    toReal(r, on, sizeof on);
    sentOurs(r, on, sizeof on);
}

}  // namespace wiibridge
