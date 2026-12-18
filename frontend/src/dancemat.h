// Dance mats: a dance mat plays every PS1 and PS2 dance game as a mat, jumps
// included, with nothing to set (decided with MMagTech 2026-12-16 and 12-17,
// issue #854, docs/decisions/2026-12-17-dance-mats-told-by-what-they-say.md).
// A pad that is not a mat is never touched here.
//
// A CONTROLLER IS A DANCE MAT WHEN IT SAYS SO, with no list of brands, as a
// guitar is (guitar.h): Konami's PS3 mat by its USB id, 1CCF:1010, since its
// name says "DDR Mat" and not "dance", or the word "dance", in any case, in
// its USB product string or the kernel's name for it. Read once, as
// `players.cpp` opens the pad, from what `guitar::identify` reads.
//
// WHY ITS OWN REPORT. SDL seats a mat as an ordinary pad, but Konami's mat
// sends its arrows as a hat, and a hat cannot say left and right at once:
// a jump on left and right, or up and down, reads as no arrow at all, in the
// mat itself (evtest on the A9, 2026-12-16). Its raw report keeps them: it is
// a PS3 pad's report, with the hat at byte 2 and, at bytes 7, 8, 9 and 10, a
// byte for right, left, up and down, 0x00 at rest and 0xff stepped on, two at
// once together (measured on Konami's mat, 2026-12-16). So for a mat whose HID
// report descriptor is that one, byte for byte, the seat's d-pad comes from
// those four bytes, read from its hidraw node, which udev opens to the seat's
// user for that id only (72-cabinetos-dance-mat.rules). Everything else on the
// mat, and the d-pad of a mat with another report, is read through SDL as any
// pad's is.
//
// THE NODE IS OPENED WHEN THE MAT FIRST PLAYS IN A GAME AND CLOSED WHEN THE
// GAME ENDS (`close`, from play.cpp): an open node keeps the reports nobody
// reads and drops new ones when full, so one kept open across the menus would
// start the next game on old arrows. Until the first report comes, the seat
// plays the d-pad SDL reads.
//
// SELECT HELD TWO SECONDS OPENS THE PAUSE MENU, and closes it, in every game a
// mat plays: a mat has no stick to click and no Home. Longer than a pad's
// holds, since feet land on a mat's buttons by accident. While it is held the
// game hears no Select; let go sooner, the game hears it as a tap, as a light
// gun's rear right button is a coin (lightgun.cpp).
//
// NOT IN THIS STAGE: an emulator of its own (PS3, Xbox, Xbox 360) reads the
// mat through the console's virtual pad, whose d-pad is a hat (vpad.cpp), and
// neither the arrows nor the hold reach it there.

#pragma once

#include <SDL3/SDL.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace guitar {
struct Identity;
}

namespace dancemat {

// A pad that is a dance mat.
struct Mat {
    std::string raw;   // "/dev/hidrawN" when its report is the one read, else empty
};

// The rule: whether a pad, by what it says, is a dance mat.
bool isMat(const guitar::Identity& id);

// Gives SDL Konami's mat's buttons, which its controller list lacks. Called
// once the list is loaded, before any pad opens.
void addMapping();

// Whether a HID report descriptor is the one whose arrows are read.
bool knownReport(const std::vector<uint8_t>& descriptor);

// The hidraw node of the HID device the pad SDL opened at `path` (a
// /dev/input or /dev/hidraw node) belongs to, as "/dev/hidrawN", when its
// report descriptor is the known one; empty otherwise. `sys` is where sysfs
// is, "/sys" but in the test.
std::string rawNode(const std::string& sys, const char* path);

// The arrows in one raw report of the known layout, as cab::Up, Down, Left
// and Right bits. False for a report too short to hold them.
bool arrows(const uint8_t* report, size_t n, uint32_t& out);

// On the frame thread: the d-pad of the pad `pad` seated as `player`, which
// is the mat `mat`, from its raw report when it has one and a report has come
// since the game began, else `fromSdl`, the d-pad as SDL reads it. A pad that
// is not a mat, `mat` null, gets `fromSdl` untouched.
uint32_t dpad(int player, SDL_JoystickID pad, const Mat* mat, uint32_t fromSdl);
// The game ended: every node opened for it is closed.
void close();

// SELECT HELD, per seat.
constexpr uint64_t kPauseHoldMs = 2000;
constexpr uint64_t kTapMs = 100;   // as long as a light gun's coin (lightgun.cpp)
struct SelectHold {
    struct Step {
        bool select = false;   // whether the game hears Select now
        bool pause = false;    // the hold just reached kPauseHoldMs: open or close the pause menu
    };
    // `down` is the mat's Select as it is now. A hold belongs to the pad that
    // pressed it: another pad in the seat drops it unread.
    Step step(SDL_JoystickID pad, bool down, uint64_t nowMs);

private:
    SDL_JoystickID pad_ = 0;
    bool down_ = false;
    bool fired_ = false;
    uint64_t since_ = 0;
    uint64_t tapUntil_ = 0;
};

// --dance-mat-test: the rule, the report and its four bytes, finding the node
// in a sysfs laid out as the kernel's, and the Select hold. No device. 0 when
// all pass.
int test();

}  // namespace dancemat
