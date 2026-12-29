// Each controller's battery, for the row on Home and the low-battery notice
// (issue #293, decided with MMagTech 2026-10-08; which reading a pad shows,
// docs/decisions/2026-12-12-a-pads-battery-from-the-first-place-that-knows.md).
//
// ONE RULE FOR EVERY PAD, first answer wins:
//   1. The kernel's battery entry for the pad (/sys/class/power_supply, scope
//      Device, whose device is the pad's HID device). Every Linux driver that
//      knows a pad's battery fills one in: Xbox over classic Bluetooth,
//      Switch-type, PlayStation, Steam and the rest. A percentage or a level
//      word, and charging.
//   2. SDL's own reading, for a pad the kernel has nothing for and one of
//      SDL's own drivers does (some 8BitDo models in their own mode).
//   3. Bluetooth's own reading, for a Bluetooth LE pad that sends its battery
//      on the Battery Service, which bluez keeps and the kernel never sees
//      (#815; an Xbox Series pad, 045e:0b13). Asked of bluez once a minute
//      on the worker, only for a pad the two above have nothing for, and
//      never again for one that has no Battery Service (bluetooth.h).
//      bluez says no charging, so such a pad never shows the bolt.
//   4. Nothing: the pad shows its label only.
// Measured on the A9: an Xbox One S read 52% from the kernel and nothing from
// SDL in twenty minutes; an 8BitDo in Switch mode read a level and charging
// from the kernel and nothing from SDL. SDL's Linux path for pads the kernel
// drives has no battery code at all (3.4.16).
//
// A stream's pad is label only whatever its entry says: Sunshine's stand-in
// carries a battery entry that stays at 100% (A9, 2026-10-08, with the real
// pad's light amber). Wii Remotes are read by the console itself
// (wiiremote.cpp), because the bridge hides them from the kernel.
//
// EVERY READING BECOMES FOUR SEGMENTS. Exact is not the point: the last
// segment is the warning, and every pad reaches it before it is empty,
// whatever steps it reports in (some step 100/75/50/25/0 and never show 10%).

#pragma once

#include <SDL3/SDL.h>

#include <cstdint>
#include <string>

namespace battery {

struct Reading {
    int segments = 0;        // 1-4; 0 is no reading, the label alone
    bool charging = false;   // a bolt; a pad that says full has none
    bool low() const { return segments == 1; }
};

// Starts the thread that keeps the readings: the kernel's, one look at start,
// then again whenever the kernel says a battery changed (a uevent), never on
// a timer; and bluez's for rule 3, which tells nobody, once a minute while a
// pad wants it. Reading a HID battery can ask the pad over the air, and
// asking bluez is a process, so neither is ever done on the frame thread.
// Idempotent.
void start();

// The HID device a pad's SDL path belongs to ("/dev/hidraw0" or
// "/dev/input/event14"), as a sysfs directory; empty when there is none.
// Cheap (two symlinks): called once as a pad connects.
std::string deviceDir(const char* sdlPath);
// FORK (handheld): the key for the machine's own battery, which kernel() can
// answer for a handheld's built-in controls. Empty reading when there is none.
std::string systemDir();

// A pad's battery by the rules above: its HID device (deviceDir), the pad,
// and its Bluetooth address ("AA:BB:...", empty for a wired pad). The top
// bar and the low-battery notice both ask this, every frame if they like:
// it reads only what the worker last found, and never blocks.
Reading pad(const std::string& dir, SDL_Gamepad* gp, const std::string& address);

// A Wii Balance Board's, by its Bluetooth address (wiiboard.h): what Linux's
// Wii driver last read of it, or no reading. That driver's battery entry is
// the one never read for a Remote (#548): each read asks the board for a status
// report, which a Wii game would get too, so it is read only while no Wii game
// runs (wiiremote::gameRunning), as it comes on and once a minute after.
Reading board(const std::string& address);

// --- The rules, pure, for --battery-test ----------------------------------------

// A percentage as segments, sticky by a few percent at each line so a pad at
// 50-51% does not flicker between two and three. `was` is the last answer, 0
// for none.
int segmentsOf(int percent, int was);
// "Full", "High", "Normal", "Low", "Critical"; anything else is 0.
int segmentsOfLevel(const std::string& level);
// A Wii Remote's battery byte, on the Wii's own scale (RVL SDK, WPADHIDParser.c,
// __a1_20_status_report): 0x55 and up 4, 0x44 3, 0x33 2, else 1.
int segmentsOfWii(uint8_t byte);

// A board's, from the percentage Linux's driver gives (its byte * 100 / 255),
// on the Wii's own scale for the board (WiiBrew, "Wii Balance Board"): 0x82
// and up 4, 0x7D 3, 0x78 2, else 1. A fresh set reads about 70%.
int segmentsOfBoard(int percent);

// --battery-test: every rule above. 0 when all pass.
int test();

}  // namespace battery
