// SPDX-License-Identifier: GPL-2.0-or-later
//
// cabinetos-wii-bridge: a Wii Remote's rules, what the bridge does with its
// reports both ways: the Nunchuk's encryption kept from it, the game's setup
// remembered and sent again when it comes back, what Linux's driver undoes put
// back, the game letting it go, and its stand-in kept when it goes off. A
// Balance Board follows them too, but where board.cpp says otherwise: a board
// speaks a Remote's reports. bridge.cpp finds each real one, makes its
// stand-in and runs the loop that calls these. Moved out of bridge.cpp,
// unchanged, 2026-12-22.

#include "bridge.h"

#include <fcntl.h>
#include <unistd.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace wiibridge {
namespace {

constexpr size_t kSetupMax = 96;
// These copies drop commands sent too fast: the setup goes out again this far
// apart (see reattach).
constexpr auto kSetupGap = std::chrono::milliseconds(15);

// Whether the Remote answers a command with an acknowledgement (0x22): every
// memory write, and anything with the acknowledge bit set (WiiBrew, "Wiimote",
// Output Reports). A report mode without that bit is not answered.
bool answered(const uint8_t* d, size_t n) {
    return n >= 2 && (d[0] == 0x16 || (d[1] & 0x02));
}

// NOT THE SPEAKER (0x14, 0x19, registers 0xA2..). A game sets the speaker up
// again before every sound, so there is nothing to put back. Remembered, its
// writes filled the whole list: Wii Sports sends a dozen per sound, each with
// different leftover bytes after the data, so none matched an earlier one, and
// the camera and Nunchuk setup was pushed out. A Remote that came back then
// had its motion half set up, and the player swung on his own (A9 2026-10-06,
// #276). Dolphin passes these with its speaker setting off too; only the sound
// itself (0x18) is turned into rumble.
bool isSetup(const uint8_t* d, size_t n) {
    if (n < 2) return false;
    switch (d[0]) {
        case 0x13: case 0x1a: return true;
        case 0x16: {
            if (n < 7 || !(d[1] & 0x04)) return false;
            const uint8_t space = d[2];
            return space == 0xa4 || space == 0xa6 || space == 0xb0;
        }
        default: return false;
    }
}

// The bytes that mean something: a memory write's are its header and its
// data, not the leftovers in the rest of its 16-byte field.
size_t meaningful(const std::vector<uint8_t>& c) {
    if (c.size() >= 6 && c[0] == 0x16) return std::min(c.size(), size_t{6} + c[5]);
    return c.size();
}

void remember(Remote& r, const uint8_t* d, size_t n) {
    std::vector<uint8_t> cmd(d, d + n);
    const size_t m = meaningful(cmd);
    for (auto it = r.setup.begin(); it != r.setup.end(); ++it)
        if (meaningful(*it) == m && std::equal(it->begin(), it->begin() + m, cmd.begin())) {
            r.setup.erase(it);   // the same command again: keep only its latest place
            break;
        }
    r.setup.push_back(std::move(cmd));
    if (r.setup.size() > kSetupMax) r.setup.erase(r.setup.begin());
}

// The real extension in plain mode, if the game never put it there (an old
// game's setup writes the key without 0x55/0x00 first).
void ensurePlain(Remote& r) {
    if (r.plain) return;
    uint8_t w1[22] = {0x16, 0x04, 0xa4, 0x00, 0xf0, 0x01, 0x55};
    uint8_t w2[22] = {0x16, 0x04, 0xa4, 0x00, 0xfb, 0x01, 0x00};
    toReal(r, w1, sizeof w1);
    sentOurs(r, w1, sizeof w1);
    toReal(r, w2, sizeof w2);
    sentOurs(r, w2, sizeof w2);
    r.plain = true;
    std::fprintf(stderr, "[wiibridge] %s: extension put in plain mode\n", r.uniq.c_str());
}

void updateKey(Remote& r) {
    if (!r.keyDirty) return;
    r.key = WiimoteEmu::KeyGen1stParty().GenerateFromExtensionKeyData(r.keyData);
    r.keyDirty = false;
}

// Where a data report carries extension bytes (WiiBrew, "Wiimote", Data
// Reporting): offset after the report id, and how many. Encrypted from
// extension register 0x00, as Dolphin reads them (ExtensionPort::REPORT_I2C_ADDR).
bool extensionBytes(uint8_t id, size_t* off, size_t* len) {
    switch (id) {
        case 0x32: *off = 3; *len = 8; return true;
        case 0x34: *off = 3; *len = 19; return true;
        case 0x35: *off = 6; *len = 16; return true;
        case 0x36: *off = 13; *len = 9; return true;
        case 0x37: *off = 16; *len = 6; return true;
        case 0x3d: *off = 1; *len = 21; return true;
        default: return false;
    }
}

}  // namespace

// Sent by the bridge, not the game: its answer is the bridge's.
void sentOurs(Remote& r, const uint8_t* d, size_t n) {
    if (!answered(d, n)) return;
    ++r.swallowAcks;
    r.swallowUntil = std::chrono::steady_clock::now() + std::chrono::seconds(1);
}

// THE GAME'S KEY WRITES ARE ANSWERED NO SOONER THAN A REAL ONE ANSWERS THEM
// (#866). The bridge keeps them (fromGame), and an answer at once let Skate It's
// one read of a Balance Board's calibration in between two of them: it was then
// scrambled with half a key, and the game never knew anybody's weight. Measured on
// the VM, 2026-12-22: at once, 17 of 30 starts lost it (1 of 9 with the machine
// quiet, 16 of 21 with it busy); after 12 ms, none of 30.
constexpr auto kKeyAnswer = std::chrono::milliseconds(12);

void keyAnswer(Remote& r) {
    r.answers.left.push_back({0x22, r.btn1, r.btn2, 0x16, 0x00});
    r.answers.due = std::chrono::steady_clock::now() + kKeyAnswer;
}

// From the game (Dolphin, Cemu) to the Remote.
void fromGame(Remote& r, const uint8_t* d, size_t n) {
    if (n < 1) return;
    const uint8_t id = d[0];
    std::vector<uint8_t> lit;   // a board's light stays on (board.cpp, boardLight)
    if (r.board && id == 0x11 && n >= 2) {
        lit.assign(d, d + n);
        lit[1] = boardLight(lit[1]);
        d = lit.data();
    }
    if (n >= 2) r.rumble = (d[1] & 0x01) != 0;   // every report carries it
    if (id == 0x11 && n >= 2) r.lastLed.assign(d, d + n);
    if (id == 0x12 && n >= 3) r.lastMode.assign(d, d + n);
    // Dolphin's once-a-second rumble-off (10 00) while it holds a Remote it is
    // not using says nothing about the game, so it is not counted.
    const bool keepAlive = id == 0x10 && n >= 2 && (d[1] & 0x01) == 0;
    if (!keepAlive) {
        r.lastOut = std::chrono::steady_clock::now();
        // Dolphin's ResetDataReporting: core buttons, not continuous, no rumble.
        // The console's own setup asks for continuous (0x04), and retail games
        // always do, so this is only ever Dolphin.
        r.lastOutWasReset = n >= 3 && id == 0x12 && d[1] == 0x00 && d[2] == 0x30;
    }
    if (id == 0x12 && n >= 3 && d[2] > 0x30) r.driven = true;
    const bool encryptionWrite = id == 0x16 && n >= 7 && (d[1] & 0x04) && d[2] == 0xa4 &&
                                 ((d[4] == 0xf0 && d[5] >= 1 && d[6] == 0xaa) ||
                                  (d[4] < 0x50 && d[4] + d[5] > 0x40));
    if (isSetup(d, n) && !encryptionWrite) remember(r, d, n);
    // The Miis, on or off: they are the console's, not the Remote's.
    if (!r.board && (miiRead(r, d, n) || miiWrite(r, d, n))) return;
    if (r.real < 0) {
        // The Remote is off. Writes are answered so nothing waits on them;
        // the rest goes nowhere until it is back, EXCEPT THE TWO QUESTIONS
        // DOLPHIN ASKS A REMOTE IT HAS JUST FOUND: its status, and whether it
        // is a Balance Board (a read of 0xA400FE). Dolphin waits for those
        // answers with no time limit (WiimoteReal.cpp, IsBalanceBoard), on the
        // thread it joins when the game ends, so a game started while a
        // Remote was off and its stand-in stayed could never be left: A9
        // 2026-10-03 21:54, Geometry Wars hung on Exit. The status is the
        // Remote's last, with no buttons held; the read is refused, which
        // Dolphin takes as "not a Balance Board".
        if (id == 0x16) ackToGame(r, 0x16);
        if (id == 0x15) {
            uint8_t st[7] = {0x20, 0x00, 0x00, static_cast<uint8_t>(r.ext ? 0x02 : 0x00), 0x00, 0x00, 0x00};
            if (r.lastStatus.size() >= 7) {
                st[3] = r.lastStatus[3];
                st[6] = r.lastStatus[6];
            }
            toGame(r, st, sizeof st);
        }
        if (id == 0x17 && n >= 7 && (d[1] & 0x04) && d[2] == 0xa4 && d[3] == 0x00 && d[4] == 0xfe) {
            uint8_t rd[22] = {0x21, 0x00, 0x00, 0x08, 0x00, 0xfe};   // error 8: nothing to read
            toGame(r, rd, sizeof rd);
            std::fprintf(stderr, "[wiibridge] %s is off; answered a new player's check for it\n",
                         r.uniq.c_str());
        }
        return;
    }
    if (id == 0x16 && n >= 7 && (d[1] & 0x04) && d[2] == 0xa4) {
        const unsigned reg = d[4];
        const unsigned count = d[5];
        const uint8_t* p = d + 6;
        if (reg == 0xf0 && count >= 1 && p[0] == 0xaa) {
            // ENCRYPTION ON: kept from the Remote, answered here.
            ensurePlain(r);
            r.enc = true;
            r.keyDirty = true;
            keyAnswer(r);
            std::fprintf(stderr, "[wiibridge] %s: game turned encryption on (kept from the Remote)\n",
                         r.uniq.c_str());
            return;
        }
        if (reg < 0x50 && reg + count > 0x40) {
            // THE KEY: kept, and answered here.
            ensurePlain(r);
            for (unsigned i = 0; i < count && i < 16; ++i) {
                const unsigned at = reg + i;
                if (at >= 0x40 && at < 0x50) r.keyData[at - 0x40] = p[i];
            }
            r.keyDirty = true;
            keyAnswer(r);
            return;
        }
        if (reg == 0xf0 && count >= 1 && p[0] == 0x55) r.enc = false;
        if (reg == 0xfb && count >= 1 && p[0] == 0x00) r.plain = true;
    }
    if (id == 0x17 && n >= 7) {
        PendingRead pr;
        pr.reg = (d[1] & 0x04) != 0;
        pr.addr = (unsigned(d[2]) << 16) | (unsigned(d[3]) << 8) | d[4];
        pr.size = (unsigned(d[5]) << 8) | d[6];
        r.reads.push_back(pr);
    }
    toReal(r, d, n);
}

// WHAT LINUX'S DRIVER UNDOES, PUT BACK (#548; PROJECT.md question 35). Linux's
// own Wii Remote driver (hid-wiimote) takes a Remote with Nintendo's id beside
// the bridge. After every status report the Remote sends, a game's request
// included, it sets its own report mode, buttons only (handler_status_K), and
// every command it sends carries its own rumble bit, off. Measured on the A9,
// 2026-10-22, with a fake Remote. So a moment later (the driver's command
// goes out as the report arrives) the game's last report mode goes back, with
// the game's rumble; after any other answer while the game's rumble is on,
// the rumble alone. Neither asks for an acknowledgement, so nothing comes
// back. The TechKens report Samsung's id: the driver never takes them, and
// none of this runs for them.
constexpr auto kPutBackGap = std::chrono::milliseconds(10);

void putBack(Remote& r) {
    if (r.putBackAt == std::chrono::steady_clock::time_point{} ||
        std::chrono::steady_clock::now() < r.putBackAt)
        return;
    r.putBackAt = {};
    const bool mode = r.putBackMode;
    r.putBackMode = false;
    if (r.real < 0 || r.replaying) return;   // a replay ends with the mode itself
    if (mode && !r.lastMode.empty()) {
        std::vector<uint8_t> m = r.lastMode;
        m[1] = static_cast<uint8_t>((m[1] & ~0x03) | (r.rumble ? 0x01 : 0x00));
        toReal(r, m.data(), m.size());
        if (!r.putBackSaid)
            std::fprintf(stderr, "[wiibridge] %s: Linux's driver reset its report mode; the game's is put back, "
                                 "after every status report\n", r.uniq.c_str());
        r.putBackSaid = true;
    } else if (r.rumble) {
        const uint8_t on[2] = {0x10, 0x01};
        toReal(r, on, sizeof on);
    }
}

// From the Remote to the game.
void fromReal(Remote& r, uint8_t* d, size_t n) {
    if (n < 1) return;
    const uint8_t id = d[0];
    const bool hasButtons = (id >= 0x20 && id <= 0x22) || (id >= 0x30 && id <= 0x37) ||
                            id == 0x3e || id == 0x3f;
    if (hasButtons && n >= 3) {
        r.btn1 = d[1];
        r.btn2 = d[2];
        if (r.offering) d[2] |= kBoardButton;
    }
    if (id == 0x22 && n >= 5 && r.swallowAcks > 0 &&
        std::chrono::steady_clock::now() < r.swallowUntil) {
        --r.swallowAcks;   // an answer to something the bridge sent, not the game
        ++r.swallowed;
        return;
    }
    if (id == 0x20 && n >= 7) r.lastStatus.assign(d, d + n);
    // Linux's driver has just answered this with its own report mode, or, for
    // an answer the game's rumble rides through, sent a command of its own.
    if (r.linuxDriver && (id == 0x20 || (r.rumble && (id == 0x21 || id == 0x22)))) {
        r.putBackAt = std::chrono::steady_clock::now() + kPutBackGap;
        r.putBackMode = r.putBackMode || id == 0x20;
    }
    if (id == 0x20 && n >= 4) {
        const bool ext = (d[3] & 0x02) != 0;
        if (ext != r.ext) {
            // A new extension (or none): its state starts again, as the game's will.
            r.enc = false;
            r.plain = false;
            r.keyDirty = true;
            r.ext = ext;
            // The game sets a new extension up from scratch; the old one's setup
            // (and MotionPlus') is not replayed onto it.
            std::erase_if(r.setup, [](const std::vector<uint8_t>& c) {
                return c[0] == 0x16 && (c[2] == 0xa4 || c[2] == 0xa6);
            });
        }
    }
    if (id == 0x21 && n >= 6 && !r.reads.empty()) {
        PendingRead& pr = r.reads.front();
        const unsigned size = (d[3] >> 4) + 1;
        const unsigned err = d[3] & 0x0f;
        if (!err && r.enc && pr.reg && (pr.addr >> 16) == 0xa4 && n >= 6 + size) {
            updateKey(r);
            r.key.Encrypt(d + 6, d[5], size);
        }
        pr.done += size;
        if (err || pr.done >= pr.size) r.reads.pop_front();
    }
    size_t off = 0, len = 0;
    if (r.enc && extensionBytes(id, &off, &len) && n >= off + len) {
        updateKey(r);
        r.key.Encrypt(d + off, 0, static_cast<u32>(len));
    }
    toGame(r, d, n);
}

// THE GAME LET THE REMOTE GO, so switch it off, as a Wii does.
//
// A Wii game disconnects a Remote left alone for about five minutes ("Communication
// with the Wii Remote was interrupted"); on a Wii that turns the Remote off and any
// button connects it again. Through hidraw Dolphin cannot turn it off: it stops
// listening (WiimoteReal.cpp, EmuStop: reports are dropped while unlinked), so the
// button press that should bring it back is never seen, and the game waits forever.
// Measured on the A9 2026-10-03, Geometry Wars.
//
// The sign: Dolphin's reset (12 00 30) after a game has driven the Remote, then
// nothing for two seconds but Dolphin's once-a-second rumble-off. Dolphin sends the
// same reset when it takes a Remote, but the game's own commands follow at once;
// and when a game ends the console sets the Remote up again within a frame. Then
// bluetoothd is asked to disconnect, and the Remote turns off; its stand-in stays
// (see detach), and a button brings it back to the same stand-in.
//
// A BUTTON BRINGS IT BACK TO THE GAME, as on a Wii, through our patch to Dolphin
// (#866, cores/build-core.sh, its dolphin block): without it Dolphin hears nothing
// from a Remote once a game has let it go.
//
// NOT A BALANCE BOARD: it stays on (board.cpp, boardStaysOn).
void checkDropped(Remote& r) {
    if (r.real < 0 || !r.driven || !r.lastOutWasReset || boardStaysOn(r)) return;
    if (std::chrono::steady_clock::now() - r.lastOut < std::chrono::seconds(2)) return;
    r.driven = false;
    std::string address = r.uniq;
    for (char& c : address) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    std::fprintf(stderr, "[wiibridge] %s: the game let it go; switching it off, as a Wii would\n",
                 r.uniq.c_str());
    const pid_t pid = ::fork();
    if (pid == 0) {
        const int null = ::open("/dev/null", O_RDWR);
        if (null >= 0) {
            ::dup2(null, 0);
            ::dup2(null, 1);
        }
        ::execlp("bluetoothctl", "bluetoothctl", "disconnect", address.c_str(),
                 static_cast<char*>(nullptr));
        std::_Exit(127);
    }
}

// A SECOND AFTER THE BRIDGE'S LAST COMMAND every answer is the game's again,
// whatever the count says.
void settleAnswers(Remote& r) {
    if (r.swallowAcks == 0 && r.swallowed == 0) return;
    if (std::chrono::steady_clock::now() < r.swallowUntil) return;
    std::fprintf(stderr, "[wiibridge] %s: %d answer(s) to the bridge's commands kept from the game, %d never came\n",
                 r.uniq.c_str(), r.swallowed, r.swallowAcks);
    r.swallowAcks = 0;
    r.swallowed = 0;
}

// THE REMOTE WENT AWAY (switched off, batteries, out of reach): its stand-in
// STAYS. libretro's Dolphin crashes when a Remote it holds disappears mid-game:
// its SetSource returns early on a null source (#ifdef __LIBRETRO__, commit
// ae98a5fa9e), so the slot keeps the freed Remote and the next frame calls into
// it. Measured on the A9 2026-10-03 09:10:04, SIGSEGV, Geometry Wars, the Remote
// switched off by hand. Upstream Dolphin does not have that line. So Dolphin never
// sees a Remote vanish: the stand-in goes quiet, and the Remote, when it comes
// back, is joined to the same stand-in. A Balance Board's goes when nothing has
// it open (board.cpp, boardLetsGo).
void detach(Remote& r) {
    if (r.real >= 0) ::close(r.real);
    r.real = -1;
    r.node.clear();
    r.reads.clear();
    r.swallowAcks = 0;
    r.swallowed = 0;
    r.replay = {};
    r.replaying = false;
    r.putBackAt = {};
    r.putBackMode = false;
    r.putBackSaid = false;
    // The real extension forgets its setup when the Remote goes off; what the
    // GAME believes (extension in, encryption on, its key) is kept, because the
    // game never saw the Remote go.
    r.plain = false;
    std::fprintf(stderr, "[wiibridge] %s went away; its stand-in %s\n", r.uniq.c_str(),
                 boardLetsGo(r) ? "goes too" : "stays");
}

// BACK, AND TO THE GAME NOTHING HAPPENED: the real extension is set up again
// (plain), and the light and report mode it had are put back, all answered here.
// Measured on the A9 2026-10-03: a Remote switched off and on mid-game came back
// with its Nunchuk unset while the game still expected it encrypted, and the
// stick read wrong; the game does not set the extension up again by itself.
//
// The game's setup again, in its order, gently: these copies drop commands
// sent too fast, so one every kSetupGap, sent by the loop (replayNext), and
// the light and report mode a gap after the last. The Remote is held until
// then (see held), as it was when the bridge slept between them; the other
// Remotes are not (#480). Every write is acknowledged by the Remote; those
// answers are the bridge's, not the game's.
void reattach(Remote& r, const std::string& node, int fd) {
    r.real = fd;
    r.node = node;
    r.replay.left.assign(r.setup.begin(), r.setup.end());
    r.replay.due = std::chrono::steady_clock::now();
    r.replaying = true;
}

// One step of reattach's replay, when it is due: the next setup command, or,
// a gap after the last, the rest.
void replayNext(Remote& r) {
    if (!r.replaying || std::chrono::steady_clock::now() < r.replay.due) return;
    if (!r.replay.left.empty()) {
        const std::vector<uint8_t> c = std::move(r.replay.left.front());
        r.replay.left.pop_front();
        toReal(r, c.data(), c.size());
        sentOurs(r, c.data(), c.size());
        if (c[0] == 0x16 && c[2] == 0xa4 && c[4] == 0xfb) r.plain = true;
        r.replay.due = std::chrono::steady_clock::now() + kSetupGap;
        return;
    }
    r.replaying = false;
    if (r.ext) ensurePlain(r);   // a game that skipped the plain setup
    if (!r.lastMode.empty()) {
        toReal(r, r.lastMode.data(), r.lastMode.size());
        sentOurs(r, r.lastMode.data(), r.lastMode.size());
    }
    if (!r.lastLed.empty()) {
        toReal(r, r.lastLed.data(), r.lastLed.size());
        sentOurs(r, r.lastLed.data(), r.lastLed.size());
    } else if (r.board) {
        lightBoard(r);
    }
    std::fprintf(stderr, "[wiibridge] %s back on %s, to the same stand-in; %zu setup command(s) sent again\n",
                 r.uniq.c_str(), r.node.c_str(), r.setup.size());
}

}  // namespace wiibridge
