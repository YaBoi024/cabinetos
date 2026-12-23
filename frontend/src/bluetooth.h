// Pairing a controller, which is the last step of first run and the one that
// makes the whole thing worth doing.
//
// THE REQUIREMENT, from docs/PROJECT.md open question 15b: a keyboard is needed
// exactly once, ever. Setup runs on a keyboard and PAIRS A PAD as its last act,
// and from then on the console is driven from a sofa. Without this step the
// guarantee is not kept — somebody finishes setup owning a games console they
// cannot play.
//
// THE CHICKEN AND EGG THIS AVOIDS. The instinct is to build setup around a
// wired controller, because a console owner owns controllers. But owning a
// Bluetooth pad and having its cable to hand at setup time are different
// things, and most pads sold now are Bluetooth. With a keyboard underneath,
// pairing is simply another step INSIDE setup, driven by our own UI rather than
// by a Linux utility.
//
// --- Why bluetoothctl, and not sd-bus onto bluez ---------------------------
//
// The same reasoning as net.cpp, and it is worth being consistent about: bluez
// is a D-Bus API whose pairing flow involves registering an agent object and
// answering method calls on it, which is a lot of machinery to get subtly wrong
// for one screen. `bluetoothctl` ships with bluez, is already in the image, and
// its non-interactive form does exactly what is needed. Any fault reproduces at
// a shell in one line.
//
// Everything goes through `proc::run`, so a device NAME — which is chosen by
// whoever owns the device, not by us — is an argument and never part of a
// command line. A scan puts strangers' strings into this process.
//
// --- What it deliberately does NOT do --------------------------------------
//
// No passkey entry, no numeric comparison, no PIN. Game controllers pair with
// "just works" association and nothing in this product should be teaching
// somebody to type a passkey with a d-pad. A device that demands one is
// reported as having failed, with its own reason, rather than half-handled.
// The one piece of agent machinery it does carry is for "just works" itself:
// a Bluetooth LE pad cannot pair while no agent exists at all (btagent.h,
// PairAgent).

#pragma once

#include <atomic>
#include <functional>
#include <string>
#include <vector>

namespace bt {

// --- The adapter ------------------------------------------------------------

struct Adapter {
    bool present = false;    // there is a radio at all
    bool powered = false;    // and it is switched on
    std::string name;        // "cabinetos", from the hostname
    std::string address;
};

// THREE STATES AND NOT TWO, which Phase 6 already demands and open question 15b
// repeats one level up: searching, found, and *no adapter — plug something in*.
// A machine with no Bluetooth that is shown a spinner has been lied to, and the
// person is left waiting for something that will never arrive.
Adapter adapter();

// THE RADIO BY ITS KERNEL NAME, "hci0", or empty with none (#303): for what
// talks to it by name, bluez's object path and btmgmt's index. Linux numbers
// adapters as they come, so the name is not fixed: the A9's own came back as
// hci1 after its Bluetooth reset at boot (2026-10-09), and Wii Remotes,
// looked for at hci0, could not be reached. The lowest number: with the one
// onboard radio the console supports, that radio, whatever it is called.
// cabinetos-wii-search picks the same way.
std::string adapterName();

// Switches the radio on. A console has no reason to have it off, but it may
// well find it off, and a scan that silently returns nothing on a powered-down
// adapter is the failure this prevents.
bool powerOn(std::string* err);

// --- What is in range -------------------------------------------------------

struct Device {
    std::string address;      // "AA:BB:CC:DD:EE:01" — the identity
    std::string name;         // "Pro Controller" — decoration, and untrusted
    bool paired = false;
    bool connected = false;
    // Bluetooth says what KIND of thing it is, and for this screen that is the
    // whole difference between a useful list and a list of everybody's
    // headphones, televisions and phones. Judged from the device's icon and its
    // class of device, both of which bluez reports.
    bool gamepad = false;
};

// Asks the adapter to look for `seconds`, then reports everything it knows
// about. THIS BLOCKS FOR THE WHOLE SCAN — ten seconds is the sensible floor for
// a pad somebody has just put into pairing mode, and it belongs on a worker.
//
// It returns devices that are already paired as well as ones just discovered,
// because "this pad is already set up" is an answer the screen has to be able
// to give rather than a reason to hide the row.
bool scan(int seconds, std::vector<Device>* out, std::string* err,
          const std::atomic<bool>* cancel = nullptr);

// ONLY WHAT IS IN RANGE NOW: a scan of `seconds`, returning just the devices
// heard during it, described. `bt::scan` returns everything bluez has ever
// seen, and on the A9 that listed an 8BitDo under the identity of a mode it
// was no longer in, which could never answer (2026-09-26). Stopped early by
// `cancel`, it returns at once with `out` empty: what was heard until then
// was told to `onHeard`, and describing it would cost a `bluetoothctl info`
// per device while somebody waits on the cut (#481). `onHeard`, if given, is told
// about each device the moment it is heard (and again when its name
// arrives), so a list can fill while the round is still running: a window
// that showed nothing for ten seconds looked stalled (MMagTech, 2026-09-26). False only when there is no
// Bluetooth to listen with.
bool listen(int seconds, std::vector<Device>* out, std::string* err,
            const std::atomic<bool>* cancel = nullptr,
            const std::function<void(const Device&)>& onHeard = {});

// What the adapter already knows, without looking again. For drawing something
// immediately while `scan` runs.
bool known(std::vector<Device>* out, std::string* err);

// --- Pairing ----------------------------------------------------------------

// Pair, trust, connect — in that order, and all three matter.
//
// PAIR exchanges the keys. TRUST is what lets the pad reconnect on its own
// afterwards, and it is the step whose absence looks exactly like a pad that
// "keeps disconnecting": without it bluez will refuse the incoming connection
// every time the controller wakes up, forever. CONNECT brings it up now, so the
// setup screen can say the thing that actually matters — press a button and
// watch it respond.
//
// Blocks. Pairing a controller is normally two or three seconds and can be
// thirty when a pad has dropped out of pairing mode.
bool pair(const std::string& address, std::string* err, int timeoutSeconds = 40,
          const std::atomic<bool>* cancel = nullptr);

// Drops a device entirely, so a half-finished pairing can be retried cleanly.
// A device bluez has seen but failed to pair with will otherwise sit in its
// cache refusing to pair again.
bool forget(const std::string& address, std::string* err);

// Is there a bluetoothctl to talk to. False means nothing else here will work
// and the console should say so rather than reporting an empty list.
bool available();

// --- A pad's battery, as bluez holds it (#815) -------------------------------

// A Bluetooth LE pad (an Xbox Series pad, 045e:0b13) sends its battery on the
// GATT Battery Service, which bluez reads and keeps, and never in its HID
// reports, so the kernel has no battery entry for it. bluez reads the level
// once as the pad connects and is then told each change by the pad
// (profiles/battery/battery.c at 5.87), so asking here never reaches the pad.
struct Battery {
    bool service = false;   // the pad offers the Battery Service at all
    int percent = -1;       // bluez's latest, 0-100; -1 while it has none yet
};

// `bluetoothctl info <address>`. Blocks on a process: a worker's only.
Battery battery(const std::string& address);

// The same, from that command's text, for --battery-test.
Battery batteryOf(const std::string& info);

}  // namespace bt
