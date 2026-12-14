// The virtual light guns: how an emulator of its own that reads light guns
// itself is handed the Sinden guns (#575). Its own job beside vpad.h, the
// virtual controllers, and vtouch.h, the virtual touch screen.
//
// WHY NOT THE REAL GUNS. The console reads each real gun and keeps it from
// everything else (lightgun.h, an EVIOCGRAB on its nodes), so its rear right
// button can open the pause menu in every game. Handed over, the guns would
// be numbered by whatever order the emulator finds them in (sm2-emu by USB
// path, windowsarcadeloader by event node, xemu-chihiro by serial number,
// and both of our guns carry the same one), not the console's gun 1 and gun
// 2. So, as with pads, the emulator is given one of these per player, whose
// name, place and layout are fixed here, and the console writes each gun's
// aim and buttons into its player's, as the game would see them (a tap of the
// rear right button as the coin it is let go as; under the pause menu and the
// calibration screen, the aim kept where it was and nothing pressed). No
// change to any emulator
// (docs/decisions/2026-11-28-light-guns-for-emulators-of-their-own.md).
//
// WHAT ONE IS: a uinput absolute pointer, "CabinetOS light gun N", its phys
// "cabinetos-light-gun-N", pid.codes 1209 with a product of its own per gun
// (cab2, cab3), so xemu-chihiro, which names a pointer by its ids before its
// place, tells the two apart and can be told which is which. ABS_X and
// ABS_Y 0 to 32767 across the whole screen, as the Sinden's own: an emulator
// lays that onto its picture itself, and a gun at either end of either axis
// is off the screen, as every one of them takes it. The buttons are the
// layout Batocera gives its Sinden, which windowsarcadeloader's defaults and
// its games' profiles are written for:
//
//   Trigger       BTN_LEFT     Start        BTN_MIDDLE
//   Pump          BTN_RIGHT    Coin         BTN_1
//   Front right   BTN_2        D-pad        BTN_5 up, BTN_6 down, BTN_7 left,
//                                           BTN_8 right
//
// RPCS3 IS THE ONE THAT READS OTHER CODES (Layout::Ps3Move). Its Move as a gun
// (`Move: Gun`, standalone_rpcs3.cpp) makes each gun a PlayStation Move whose
// buttons are fixed codes, with no setting (gun_input_to_pad in
// rpcs3/Emu/Cell/Modules/cellGem.cpp at our pin): BTN_LEFT the T trigger,
// BTN_RIGHT the Move button, BTN_MIDDLE Start, BTN_1 Cross, BTN_2 Circle,
// BTN_3 Select, BTN_5 Triangle, BTN_6 Square, and nothing else. So its guns
// send the PS3 gun Batocera gives its Sinden (gem_gun.yml in its RPCS3
// launcher), in those codes:
//
//   Trigger       BTN_LEFT  T          Rear left    BTN_MIDDLE  Start
//   Pump          BTN_RIGHT Move       Rear right   BTN_3       Select
//   Front right   BTN_1     Cross      D-pad        up BTN_5 Triangle, down
//                                                   BTN_1 Cross, left BTN_6
//                                                   Square, right BTN_2 Circle
//
// The front right is Cross as well as the D-pad's down, so the gun's third
// button (#575 rule 10) is the Move's main face button; Batocera leaves it
// unused. A code two buttons share is held while either is.
//
// WHO MAY READ ONE: the console's user, and only the emulator: a line in
// system_files/usr/lib/udev/rules.d/72-cabinetos-light-gun.rules gives the
// seat's user access, keeps gamescope's libinput from it (or its aim would
// move the pointer), marks it a gun (ID_INPUT_GUN, by which
// windowsarcadeloader takes a virtual device for a gun at all, and sm2-emu
// finds one at all: udev gives a uinput node no name or model it would know
// a gun by, seen on the test VM on 2026-11-28), and gives it an ID_PATH that
// sorts gun 1 first (sm2-emu orders guns by it, seen the same day).
//
// BOTH ARE MADE in a light-gun game, whichever guns are plugged in, before
// the emulator starts (a home one, PS3, once any gun is: App::startStandalone):
// sm2-emu and RPCS3 look for guns once, so a gun plugged in later finds its
// player's waiting. One with no gun behind it stays in the middle with
// nothing pressed.

#pragma once

#include "lightgun.h"

#include <string>

namespace cab::vgun {

constexpr int kGuns = lightgun::kMaxGuns;

// Which codes a gun's buttons go out on (above).
enum class Layout : uint8_t { Batocera, Ps3Move };

// Creates both, in `layout`, and keeps them until close(). False when
// /dev/uinput cannot be opened; the game then plays with pads alone, and the
// caller says so.
bool open(Layout layout);
void close();

// Gun `n` (0 or 1) as the game sees it now. Safe from any thread: the gun
// reader's own calls it as each gun changes (lightgun::setFollower), so
// nothing waits on a frame. Only a change is written.
void set(int n, const lightgun::Gun& g);
// Everything let go, the aim left where it is: under the pause menu.
void releaseAll();

// What the emulators' settings name them by.
std::string name(int n);       // "CabinetOS light gun 1"
std::string phys(int n);       // "cabinetos-light-gun-1"
unsigned product(int n);       // 0xcab2, 0xcab3
// Gun `n`'s event node (`/dev/input/eventN`) while it is open, else empty.
std::string eventNode(int n);
constexpr unsigned kVendor = 0x1209;
// The evdev code each of a gun's buttons is on (lightgun::Button), in
// `layout`; 0 for one it has none for.
unsigned code(lightgun::Button b, Layout layout = Layout::Batocera);

// --virtual-gun-test: makes both, and reads back their shape and what is
// written into them. REAL DEVICES, so never while a light-gun game of an
// emulator of its own runs on the same console.
int test();

}  // namespace cab::vgun
