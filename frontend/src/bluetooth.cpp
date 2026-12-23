#include "bluetooth.h"

#include <cstdio>

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <optional>
#include <dirent.h>
#include <unistd.h>

#include "btagent.h"
#include "proc.h"

namespace bt {
namespace {

using proc::lines;
using proc::trimmed;

// A `Key: value` line out of `bluetoothctl info`, which indents everything
// after the first line with a tab.
std::string field(const std::string& body, const char* key) {
    const std::string want = std::string(key) + ":";
    for (const std::string& raw : lines(body)) {
        const std::string line = trimmed(raw);
        if (line.compare(0, want.size(), want) != 0) continue;
        return trimmed(line.substr(want.size()));
    }
    return {};
}

// Is this thing a game controller?
//
// TWO ANSWERS, BECAUSE NEITHER IS ALWAYS THERE. bluez fills `Icon` once it has
// resolved the device, and `input-gaming` is unambiguous when present. A pad
// that has only just been discovered may have no icon yet but will still carry
// its class of device, so the class is the fallback.
//
// The class is 24 bits: bits 8..12 are the MAJOR class and 5 is "peripheral",
// which covers keyboards, mice and gamepads alike. That is deliberately the
// wider test — a peripheral in a list somebody is choosing a controller from is
// worth showing, and a television is not.
bool looksLikeGamepad(const std::string& icon, const std::string& classText) {
    if (icon == "input-gaming" || icon == "input-joystick") return true;
    if (classText.empty()) return false;
    // "0x00002508 (9480)" — take the hex, which is what bluez prints first.
    const size_t x = classText.find("0x");
    if (x == std::string::npos) return false;
    const unsigned long cod = std::strtoul(classText.c_str() + x, nullptr, 16);
    return ((cod >> 8) & 0x1F) == 0x05;
}

// BLUEZ USES THE ADDRESS AS THE NAME WHEN A DEVICE HAS NOT GIVEN ONE, with
// dashes where the address has colons:
//
//     Device 12:34:56:78:9A:BC 12-34-56-78-9A-BC
//
// So a device with no name does not have an EMPTY name, it has a name that
// looks like a name and is not one. Anything deciding whether a row is worth
// showing has to know that, or a scan in a block of flats fills the list a
// person is picking their controller out of with six of the neighbours'
// beacons — which is exactly what it did.
bool nameIsJustTheAddress(const std::string& name, const std::string& address) {
    if (name.size() != address.size()) return false;
    for (size_t i = 0; i < name.size(); ++i) {
        const char a = name[i];
        const char b = address[i];
        if (a == b) continue;
        // The one substitution bluez makes.
        if (b == ':' && a == '-') continue;
        // Addresses are hex; bluez is not consistent about its case.
        if (std::tolower(static_cast<unsigned char>(a)) ==
            std::tolower(static_cast<unsigned char>(b)))
            continue;
        return false;
    }
    return true;
}

bool fill(Device* d) {
    const proc::Result info = proc::run({"bluetoothctl", "info", d->address}, 10);
    if (!info.ok()) return false;
    const std::string name = field(info.out, "Name");
    if (!name.empty()) d->name = name;
    if (nameIsJustTheAddress(d->name, d->address)) d->name.clear();
    d->paired = field(info.out, "Paired") == "yes";
    d->connected = field(info.out, "Connected") == "yes";
    d->gamepad = looksLikeGamepad(field(info.out, "Icon"), field(info.out, "Class"));
    return true;
}

// `Device <MAC> <Name>` lines, from `bluetoothctl devices`.
//
// The name is everything after the address and MAY CONTAIN ANYTHING, including
// spaces and colons, because its owner chose it. It is only ever drawn, never
// parsed, and never passed anywhere but proc::run's argv.
std::vector<Device> parseDeviceList(const std::string& body) {
    std::vector<Device> out;
    for (const std::string& raw : lines(body)) {
        const std::string line = trimmed(raw);
        if (line.compare(0, 7, "Device ") != 0) continue;
        const std::string rest = line.substr(7);
        const size_t sp = rest.find(' ');
        Device d;
        d.address = sp == std::string::npos ? rest : rest.substr(0, sp);
        // A bare MAC with no name is a device bluez has not resolved yet. Keep
        // it: it may be exactly the pad somebody has just woken up, and a row
        // showing an address beats a pad that does not appear at all.
        if (sp != std::string::npos) d.name = trimmed(rest.substr(sp + 1));
        if (d.address.size() != 17) continue;   // not an address; skip the line
        if (nameIsJustTheAddress(d.name, d.address)) d.name.clear();
        out.push_back(std::move(d));
    }
    return out;
}

// Pads sort above headphones, and a pad that is already set up sorts above one
// that is not.
void order(std::vector<Device>* v) {
    std::stable_sort(v->begin(), v->end(), [](const Device& a, const Device& b) {
        if (a.gamepad != b.gamepad) return a.gamepad;
        if (a.connected != b.connected) return a.connected;
        if (a.paired != b.paired) return a.paired;
        return false;
    });
}

// A scan in a block of flats can find dozens of devices and each one costs an
// `info` call. Thirty-two is well past any living room and bounds the worst
// case at a few seconds.
constexpr size_t kMaxDevices = 32;

std::vector<Device> describe(std::vector<Device> found) {
    if (found.size() > kMaxDevices) found.resize(kMaxDevices);
    for (Device& d : found) fill(&d);
    order(&found);
    return found;
}

}  // namespace

bool available() { return proc::run({"bluetoothctl", "--version"}, 5).ok(); }

Battery batteryOf(const std::string& info) {
    Battery b;
    // "UUID: Battery Service (0000180f-0000-1000-8000-00805f9b34fb)": the
    // number, since the name beside it is bluez's own wording.
    b.service = info.find("0000180f-0000-1000-8000-00805f9b34fb") != std::string::npos;
    // "Battery Percentage: 0x15 (21)" (client/print.c at 5.87: a byte is
    // printed in hex, then in decimal in brackets). Only once bluez has
    // read the level, so a pad that has just connected has none yet.
    const std::string value = field(info, "Battery Percentage");
    const size_t open = value.find('(');
    if (open == std::string::npos) return b;
    char* end = nullptr;
    const long pct = std::strtol(value.c_str() + open + 1, &end, 10);
    if (end && *end == ')' && end != value.c_str() + open + 1 && pct >= 0 && pct <= 100)
        b.percent = static_cast<int>(pct);
    return b;
}

Battery battery(const std::string& address) {
    const proc::Result info = proc::run({"bluetoothctl", "info", address}, 5);
    if (!info.ok()) return {};
    return batteryOf(info.out);
}

std::string adapterName() {
    DIR* d = ::opendir("/sys/class/bluetooth");
    if (!d) return {};
    long best = -1;
    while (const dirent* e = ::readdir(d)) {
        // "hci0", not "hci0:256", a connection's entry beside it.
        const char* n = e->d_name;
        if (std::strncmp(n, "hci", 3) != 0 || !std::isdigit(static_cast<unsigned char>(n[3])))
            continue;
        char* end = nullptr;
        const long i = std::strtol(n + 3, &end, 10);
        if (*end == '\0' && (best < 0 || i < best)) best = i;
    }
    ::closedir(d);
    return best < 0 ? std::string() : "hci" + std::to_string(best);
}

Adapter adapter() {
    Adapter a;
    if (!available()) return a;
    const proc::Result r = proc::run({"bluetoothctl", "show"}, 10);
    if (!r.ok()) return a;
    // With no adapter at all, `show` says so rather than printing a controller.
    if (r.out.find("Controller") == std::string::npos) return a;
    a.present = true;
    a.powered = field(r.out, "Powered") == "yes";
    a.name = field(r.out, "Name");
    // "Controller 00:11:22:33:44:55 (public)"
    const size_t at = r.out.find("Controller ");
    if (at != std::string::npos && r.out.size() >= at + 11 + 17)
        a.address = r.out.substr(at + 11, 17);
    return a;
}

bool powerOn(std::string* err) {
    if (!available()) {
        if (err) *err = "bluetoothctl is not installed";
        return false;
    }
    const proc::Result r = proc::run({"bluetoothctl", "power", "on"}, 15);
    if (r.ok()) return true;
    if (err) *err = trimmed(r.err).empty() ? "could not switch the radio on" : trimmed(r.err);
    return false;
}

bool known(std::vector<Device>* out, std::string* err) {
    if (!out) return false;
    out->clear();
    if (!available()) {
        if (err) *err = "bluetoothctl is not installed";
        return false;
    }
    const proc::Result r = proc::run({"bluetoothctl", "devices"}, 10);
    if (!r.ok()) {
        if (err) *err = "could not list devices";
        return false;
    }
    *out = describe(parseDeviceList(r.out));
    return true;
}

bool scan(int seconds, std::vector<Device>* out, std::string* err,
          const std::atomic<bool>* cancel) {
    if (!out) return false;
    out->clear();
    if (!available()) {
        if (err) *err = "bluetoothctl is not installed";
        return false;
    }
    const Adapter a = adapter();
    if (!a.present) {
        // The third state, said plainly. See bluetooth.h.
        if (err) *err = "this console has no Bluetooth";
        return false;
    }
    if (!a.powered && !powerOn(err)) return false;

    if (seconds < 1) seconds = 1;
    // `--timeout` is bluetoothctl's own: it runs the command, waits, and exits.
    // The proc deadline is longer, so a tool that overruns its own timeout is
    // still given the chance to print why.
    proc::run({"bluetoothctl", "--timeout", std::to_string(seconds), "scan", "on"},
              seconds + 15, cancel);
    if (cancel && cancel->load()) return false;
    // The scan's exit status is deliberately ignored. It reports a failure when
    // discovery was already running — which is not a failure, it is two scans
    // overlapping — and the question that matters is what the adapter knows
    // afterwards, which the next call asks directly.
    return known(out, err);
}

bool listen(int seconds, std::vector<Device>* out, std::string* err,
            const std::atomic<bool>* cancel,
            const std::function<void(const Device&)>& onHeard) {
    if (!out) return false;
    out->clear();
    if (!available()) {
        if (err) *err = "bluetoothctl is not installed";
        return false;
    }
    const Adapter a = adapter();
    if (!a.present) {
        if (err) *err = "this console has no Bluetooth";
        return false;
    }
    if (!a.powered && !powerOn(err)) return false;
    if (seconds < 1) seconds = 1;
    // Told as it happens: each address the first time it is heard, and again
    // when a line brings its name.
    std::vector<std::string> told;
    auto onLine = [&](const std::string& line) {
        if (!onHeard || told.size() >= kMaxDevices) return;
        const size_t at = line.find("Device ");
        if (at == std::string::npos || line.size() < at + 7 + 17) return;
        const std::string address = line.substr(at + 7, 17);
        if (address[2] != ':' || address[14] != ':') return;
        const bool seen = std::find(told.begin(), told.end(), address) != told.end();
        const bool named = line.find(" Name: ") != std::string::npos ||
                           line.find(" Alias: ") != std::string::npos;
        if (seen && !named) return;
        if (!seen) told.push_back(address);
        Device d;
        d.address = address;
        if (fill(&d)) onHeard(d);
    };
    const proc::Result r = proc::run(
        {"bluetoothctl", "--timeout", std::to_string(seconds), "scan", "on"}, seconds + 15,
        cancel, onLine);
    // CUT SHORT: whoever cut it is waiting (a window closing, a pairing
    // asked for), and every device heard was told to onHeard already.
    if (cancel && cancel->load()) return true;
    // Every line about a device names it: "[NEW] Device AA:BB:CC:DD:EE:01
    // 8BitDo Lite 2", "[CHG] Device AA:BB:CC:DD:EE:02 RSSI: ...", with
    // colour codes around the tag. The address after "Device " is the thing.
    std::vector<Device> heard;
    for (const std::string& line : lines(r.out)) {
        const size_t at = line.find("Device ");
        if (at == std::string::npos || line.size() < at + 7 + 17) continue;
        const std::string address = line.substr(at + 7, 17);
        if (address[2] != ':' || address[14] != ':') continue;
        if (std::any_of(heard.begin(), heard.end(),
                        [&](const Device& d) { return d.address == address; }))
            continue;
        Device d;
        d.address = address;
        heard.push_back(std::move(d));
    }
    // The names come from what bluez knows, which the scan has just updated.
    std::vector<Device> all;
    const proc::Result list = proc::run({"bluetoothctl", "devices"}, 10);
    if (list.ok()) all = parseDeviceList(list.out);
    for (Device& d : heard)
        for (const Device& k : all)
            if (k.address == d.address) d.name = k.name;
    // Named ones first, before describe() keeps only thirty-two: a flat full
    // of phones is mostly unnamed, and the pad must not be the one cut.
    std::stable_partition(heard.begin(), heard.end(),
                          [](const Device& d) { return !d.name.empty(); });
    *out = describe(std::move(heard));
    return true;
}

bool pair(const std::string& address, std::string* err, int timeoutSeconds,
          const std::atomic<bool>* cancel) {
    if (address.empty()) {
        if (err) *err = "no device";
        return false;
    }
    if (!available()) {
        if (err) *err = "bluetoothctl is not installed";
        return false;
    }

    // PAIRED IS NOT ENOUGH: THE KEYS HAVE TO BE KEPT ("bonded"). bluez takes
    // input only from a bonded pad ("Rejected connection from !bonded
    // device"), and an adapter that is not PAIRABLE pairs without bonding, so
    // the pad pairs, connects, and is ignored. The A9's adapter is not
    // pairable; a Switch pad of MMagTech's kids paired exactly like that,
    // 2026-09-26, while his 8BitDo, paired when the adapter happened to be
    // pairable, worked. So: pairable for the pairing only, and a pad left
    // paired without its keys is forgotten, found again, and paired properly.
    auto info = [&]() { return proc::run({"bluetoothctl", "info", address}, 10).out; };
    {
        const std::string i = info();
        if (i.find("Paired: yes") != std::string::npos &&
            i.find("Bonded: yes") == std::string::npos) {
            std::fprintf(stderr, "[bluetooth] %s paired without keys; pairing it again\n",
                         address.c_str());
            proc::run({"bluetoothctl", "remove", address}, 15);
            // Forgetting drops it from what bluez knows, and a pad has to be
            // known to be paired with. It is still in pairing mode.
            proc::run({"bluetoothctl", "--timeout", "6", "scan", "on"}, 20, cancel);
            if (cancel && cancel->load()) return false;
        }
    }
    proc::run({"bluetoothctl", "pairable", "on"}, 10);
    // Answers until the pairing below is over, retries included.
    std::optional<PairAgent> agent(std::in_place, address);
    proc::Result p = proc::run({"bluetoothctl", "pair", address}, timeoutSeconds, cancel);
    // THE FIRST TRY OFTEN FAILS AND THE SECOND WORKS: an 8BitDo Lite 2 and an
    // Xbox pad each failed with ConnectionAttemptFailed and paired on the
    // next press, three times on the A9 (2026-09-26). Pairing straight after
    // a scan meets the radio still searching. So one more try, a moment
    // later, before a person is asked to do anything. A Bluetooth LE pad
    // fails the same way in other words: the link drops ("Reason.Timeout,
    // Connection timeout") and bluez reports AuthenticationCanceled; the
    // Series pad did that twice and paired on the third press (2026-10-10).
    const auto retryable = [](const proc::Result& r) {
        const std::string all = r.out + r.err;
        return all.find("ConnectionAttemptFailed") != std::string::npos ||
               all.find("Reason.Timeout") != std::string::npos;
    };
    if (!p.ok() && !p.timedOut && !(cancel && cancel->load()) && retryable(p)) {
        std::fprintf(stderr, "[bluetooth] pairing %s: first try failed, trying again\n",
                     address.c_str());
        for (int i = 0; i < 15 && !(cancel && cancel->load()); ++i) usleep(100000);
        p = proc::run({"bluetoothctl", "pair", address}, timeoutSeconds, cancel);
    }
    // KNOWN TO THE CONSOLE, FORGOTTEN BY THE PAD: bluez refuses to pair a
    // device it already holds keys for (org.bluez.Error.AlreadyExists). A pad
    // in this list is in pairing mode, so whatever keys the console holds, the
    // pad has let go of them: paired to a phone in between, or reset. Forget
    // it, find it again and pair it properly, as for a pad paired without
    // keys above. MMagTech paired his 8BitDo to his phone and back, 2026-10-08,
    // and got "Couldn't pair" three times with no way out on screen (Forget is
    // only on a pad that is connected).
    if (!p.ok() && !p.timedOut && !(cancel && cancel->load()) &&
        (p.out + p.err).find("AlreadyExists") != std::string::npos) {
        std::fprintf(stderr, "[bluetooth] %s is known here but not to the pad; pairing it again\n",
                     address.c_str());
        proc::run({"bluetoothctl", "remove", address}, 15);
        proc::run({"bluetoothctl", "--timeout", "6", "scan", "on"}, 20, cancel);
        if (!(cancel && cancel->load()))
            p = proc::run({"bluetoothctl", "pair", address}, timeoutSeconds, cancel);
    }
    agent.reset();
    proc::run({"bluetoothctl", "pairable", "off"}, 10);
    // ALREADY PAIRED IS A SUCCESS, NOT A FAILURE. A pad that was set up before
    // and has been picked out of the list again must not be reported as broken,
    // and that is the common case on a machine being set up a second time.
    const bool alreadyPaired = p.out.find("already") != std::string::npos ||
                               p.err.find("already") != std::string::npos;
    if (!p.ok() && !alreadyPaired) {
        // bluez's own words go to the log, not the television: they read
        // "Attempting to pair with E4:...Failed to pair:
        // org.bluez.Error.ConnectionAttemptFailed", which says nothing a
        // person can act on.
        const std::string why = trimmed(p.err).empty() ? trimmed(p.out) : trimmed(p.err);
        std::string oneLine = why;
        for (char& ch : oneLine) if (ch == '\n') ch = ' ';
        std::fprintf(stderr, "[bluetooth] pairing %s failed: %s\n", address.c_str(),
                     p.timedOut ? "no answer" : oneLine.c_str());
        if (err) *err = "Couldn't pair";
        return false;
    }

    // TRUST IS THE STEP WHOSE ABSENCE LOOKS LIKE A BROKEN PAD. Without it bluez
    // refuses the incoming connection every time the controller wakes up, so
    // the pad pairs perfectly once and then never reconnects — which reads as
    // "it keeps disconnecting" and has nothing to do with pairing.
    if (!proc::run({"bluetoothctl", "trust", address}, 15, cancel).ok()) {
        if (err)
            *err = "Paired, but it may not reconnect on its own";
        return false;
    }

    // Bringing it up now is what lets the screen say the only thing that
    // actually proves it worked: press a button and watch it respond.
    const proc::Result c = proc::run({"bluetoothctl", "connect", address}, timeoutSeconds, cancel);
    if (!c.ok()) {
        if (err)
            *err = "Paired. Press a button on it";
        // Deliberately NOT a failure. The lasting state — paired and trusted —
        // is correct, and a pad that is merely asleep is the commonest reason
        // this last step does not take.
        return true;
    }
    return true;
}

bool forget(const std::string& address, std::string* err) {
    if (!available()) {
        if (err) *err = "bluetoothctl is not installed";
        return false;
    }
    if (proc::run({"bluetoothctl", "remove", address}, 15).ok()) return true;
    if (err) *err = "this console does not know that controller";
    return false;
}

}  // namespace bt
