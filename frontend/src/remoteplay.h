// Remote Play: Sunshine on the console, Moonlight on a phone, tablet or
// computer to play from. docs/SETTINGS.md, Remote Play; issue #286.
//
// OFF BY DEFAULT, AND OFF MEANS NOTHING RUNS: Sunshine is
// cabinetos-remoteplay.service, started and stopped by the switch, and this
// module asks Sunshine nothing unless watch(true) was called, which the app
// does only while the switch is on.
//
// PAIRING IS ON THE TELEVISION, never on Sunshine's web page (which answers
// the console alone, origin_web_ui_allowed = pc). Moonlight asks to pair and
// shows four digits; Sunshine holds the request for five minutes; the console
// sees it here, asks for the digits with its own PIN pad, and hands them over.
// That is Sunshine's own API (GET and POST /api/pin, /api/clients/list and
// /unpair) on localhost, with a login the console made for itself
// (/usr/libexec/cabinetos-remoteplay).
//
// THE CALLS ARE QUICK BUT NOT FREE, so they are made on a thread of their own
// every two seconds while watching, and the app reads the last answer. The
// app's own calls go there too (later), so a Sunshine that accepts and does
// not answer holds that thread, never the picture (#481, SETTINGS-14).

#pragma once

#include <functional>
#include <string>
#include <vector>

namespace remoteplay {

// A device that is paired, by the name the console gave it.
//
// THE NAMES ARE THE CONSOLE'S. Moonlight sends the same word, "roth", from
// every phone, tablet and computer (left over from its first versions), so
// the name a device asks with says nothing, and Sunshine's API can enable,
// disable or remove a paired device but not rename it. So the console keeps
// its own names, by Sunshine's uuid, in /var/lib/cabinetos/remoteplay/
// names.json, and "roth" is never shown.
struct Device {
    std::string id;     // Sunshine's uuid for it, for rename() and remove()
    std::string name;
};

// A device asking to pair right now. Its own name is "roth" (above), so
// there is nothing to show of it.
struct Request {
    std::string id;     // Sunshine's pairing id, for pair()
};

// Start or stop asking Sunshine. While on, a thread asks every two seconds.
//
// `fresh` when Sunshine has only just been started (the switch turned on):
// nothing is streaming yet, and the log already there is the last Sunshine's.
// Read as current, a stream switched off mid-way (no "CLIENT DISCONNECTED"
// written) looked like a device still streaming, and the console set its own
// controllers aside with nobody playing (A9, 2026-10-08). Without it (the
// console starting under a running Sunshine, back from Steam), the log is read
// from its start, which is how a stream already open is found.
//
// OFF DOES NOT WAIT FOR THE THREAD: it may be inside a call of up to four
// seconds. The next watch(true) waits for it, and join() at exit.
void watch(bool on, bool fresh = false);
void join();

// `work` (pair, decline, remove, rename below, which each block for a call
// and then a refresh) on the watching thread, after what it is doing; `then`,
// if given, with its answer on the frame thread at the next answered(). Not
// watching, `work` runs here at once: Sunshine is stopped, and a refused
// connection fails at once.
void later(std::function<bool()> work, std::function<void(bool)> then);
// The answers of later()'s work: call once a frame.
void answered();

// WHETHER A DEVICE IS STREAMING NOW: any of the devices Sunshine streams to
// at once, counted from its own "CLIENT CONNECTED", "CLIENT DISCONNECTED" and
// "Ping Timeout" lines, capped by each new session's "active sessions", and
// set to none by "Process terminated" or "Executing Undo Cmd" (a session
// closed for everyone), read from its log as they are written
// (sunshinelog.cpp).
// Sunshine has no hook or API call for a connection that drops (a phone locked, out of
// range), and keeps that device's controllers afterwards, so this is the one
// place the console can learn it. The lines are those of the pinned version
// (build_files/install-sunshine.sh); moving the pin means checking them.
bool streaming();

// WHETHER A SESSION IS OPEN: the CabinetOS entry started in Moonlight and not
// quit, whether or not a device is connected to it now. Marked in
// $XDG_RUNTIME_DIR by /usr/libexec/cabinetos-remoteplay, from `started` to
// `ended` (which also runs when Sunshine stops).
bool sessionOpen();

// END THE SESSION, as Quit in Moonlight does (Sunshine's POST
// /api/apps/close): a device still connected is told the stream ended, and
// Sunshine runs `ended`. For the screen going out (#294, startup.cpp, idleFrame):
// a session left open over a sleeping screen streams black to whoever joins
// it next. Blocks for the call, up to four seconds: call it on a worker.
bool endSession();

// The last answers. `generation()` changes when either list does, so the app
// rebuilds its rows only then.
std::vector<Device> paired();
std::vector<Request> waiting();
int generation();

// Hand over the four digits for a request. True when Sunshine took them; a
// wrong code is only known to Moonlight, which then says pairing failed, and
// the request is gone.
bool pair(const std::string& requestId, const std::string& digits, const std::string& name,
          std::string* why);
// Turn a request down.
bool decline(const std::string& requestId);
// Forget a paired device: it has to pair again to play.
bool remove(const std::string& deviceId, std::string* why);
// THE SAME DEVICE PAIRED BEFORE: the other paired entries holding the same
// client certificate as `deviceId`. Moonlight keeps one certificate per
// install, so a phone that pairs again arrives as a second entry with the
// first one's certificate, and Sunshine then refuses that certificate
// outright ("Client certificate identity is not enabled": it must match
// exactly one entry). Read from Sunshine's state file, since its API does
// not show certificates. Found 2026-10-07, MMagTech's iPhone paired twice.
// A STOPGAP: Sunshine fixed it itself in v2026.1007.173111, a pre-release
// (a completed pairing replaces every record with the same certificate,
// LizardByte/Sunshine#5696). When the pin moves to a stable release with
// that fix, delete this and its use in remoteplayflow.cpp. Until then a phone pairing
// again can fail once, if Moonlight checks before the console has tidied.
std::vector<std::string> samePairedDevice(const std::string& deviceId);
// Give a paired device another name. The console's alone (see Device).
void rename(const std::string& deviceId, const std::string& name);
// "Device 1", "Device 2"...: the first not already a paired device's name.
std::string nextName();

}  // namespace remoteplay
