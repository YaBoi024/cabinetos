// Which controller is which player (issue #64).
//
// UNTIL THIS EXISTED, ONE PAD PLAYED. Every pad could walk the menus, but a
// game read only the first pad SDL listed, as player one, and a second person
// holding a second pad pressed buttons that went nowhere.
//
// THE RULES, decided with MMagTech 2026-09-26 (docs/SETTINGS.md, Controllers):
//
// - Each pad that connects takes the next player, up to four. A system with
//   fewer ports uses the first ones.
// - OUTSIDE A GAME THE NUMBERS CLOSE UP: the pads that are on are 1, 2, 3 in
//   the order they connected, with no gaps. Two people finish, both pads go
//   to sleep, and whichever one is picked up next is player one.
// - DURING A GAME a pad that goes off keeps its number while any other pad is
//   still on, so player one's pad dying mid-race does not hand player two the
//   first car. It gets its number back when it returns.
// - DURING A GAME, IF EVERY PAD GOES OFF, the first one back is player one.
//   The two people put the pads down and picked up the wrong ones.
// - WHOEVER PRESSES PLAY LEADS THE GAME (MMagTech 2026-12-05,
//   docs/decisions/2026-12-05-whoever-presses-play-leads.md): the controller
//   that started it is player 1 for that game, and trades places with the
//   old player 1; nobody else moves. A GUITAR'S START (#782) puts every
//   guitar first instead: the one that pressed player 1, the other guitars
//   after it, then the other controllers. Guitar Hero listens only to port 1
//   in a song. A start by anything with no seat (a light gun, a Wii Remote,
//   a key, a fifth controller) changes nothing here; a Remote's start puts it
//   before the pads in the game's ports (Core::setRealRemotes, #873). Play, a
//   save on a game's page, Home's Resume, a 3DO's Start over on disc N (by the
//   player 1 it had) and the game a LinkUp host picks all count; so does the
//   Join of a LinkUp friend, whose session is its game on that console. The
//   numbers go back as they were when the game ends, also when it never got going.
//
// Every pad still drives the menus. This decides only who a game hears.
//
// THE RULES ARE A CLASS WITH NO SDL IN IT, `Seats`, so `--players-test` can
// walk every case headless. The functions below it are the SDL side. The
// Sinden light guns are numbered by the same class, two seats of their own
// (lightgun.cpp, #575).

#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include <SDL3/SDL.h>

namespace fightstick {
struct Stick;
}
namespace guitar {
struct Layout;
}
namespace dancemat {
struct Mat;
}

namespace players {

constexpr int kMax = 4;

struct Seat {
    uint32_t id = 0;     // the pad in it now, 0 while held for one that went off
    std::string key;     // what the pad is, across a reconnect (its serial)
    bool used = false;   // used in this game (Seats::use)
};

class Seats {
public:
    // At most `max` seats: the four players, or the two light guns.
    explicit Seats(int max = kMax) : max_(max) {}
    // Seats a pad that just connected and returns its player, 0-based, or -1
    // when every seat is taken. A pad already seated keeps its seat.
    int add(uint32_t id, const std::string& key);
    void remove(uint32_t id);
    // Leaving a game closes up the seats held for pads that went off, and
    // puts back the order its start changed (startedBy), also when the game
    // never got going.
    void setInGame(bool on);
    // A GAME STARTED BY `starter` (players.h, the rules): it trades seats
    // with seat 1; when it is a guitar, it takes seat 1, the other guitars
    // the seats after it and every other pad the rest, each kind in its
    // order. A starter with no seat changes nothing. True when the order
    // changed.
    bool startedBy(uint32_t starter, const std::function<bool(uint32_t)>& isGuitar);
    // The order is a start's until the game ends.
    bool reordered() const { return !before_.empty(); }
    // Gives the pad in seat `a` the number `b` and the other pad `a`. Refused
    // during a game, and for a seat with nobody in it. The light guns' Make
    // player N (lightgun.cpp); the controllers have none.
    bool swap(int a, int b);
    // A PAD USED IN THIS GAME: one that pressed a button, or moved a stick or
    // a trigger past the dead zone, since the game started. Marked on its
    // seat, so a pad that goes off and comes back to it keeps it, and cleared
    // for every seat as a game starts (setInGame).
    void use(uint32_t id);
    bool used(uint32_t id) const;

    int playerOf(uint32_t id) const;
    uint32_t idOf(int player) const;
    bool inGame() const { return inGame_; }
    const std::vector<Seat>& seats() const { return seats_; }

    // A FRIEND IN LINKUP (#654) IS ALWAYS PLAYER TWO. While one is seated a game hears player one and
    // the friend and no other controller of the TV's, whatever the game allows, and the TV's own
    // numbers stay underneath, untouched, for when the friend has gone. 0 takes the friend out.
    void setFriend(uint32_t id) { friend_ = id; }
    uint32_t friendId() const { return friend_; }
    // How many players a game has now.
    int count() const { return friend_ ? 2 : static_cast<int>(seats_.size()); }

private:
    void closeUp();
    int seatOf(uint32_t id) const;
    std::vector<Seat> seats_;
    std::vector<Seat> before_;   // the order before startedBy changed it
    int max_;
    bool inGame_ = false;
    uint32_t friend_ = 0;
};

// ---- The console's pads ----------------------------------------------------

// THE COMMUNITY'S CONTROLLER LIST, on top of SDL's own: SDL_GameControllerDB,
// in the image at /usr/share/cabinetos/gamecontrollerdb.txt (CABINETOS_PAD_DB
// overrides it). Call once, after SDL_Init and before any pad is opened.
//
// THIS IS INSTEAD OF A BUTTON-MAPPING SCREEN (issue #66, decided with
// MMagTech 2026-09-26). A pad SDL does not know arrives with meaningless
// buttons; rather than hand the person a screen to fix it, the console
// carries the larger list, and a pad reported missing is added to it. The
// mapping stays ours, as docs/PROJECT.md has always said.
void loadMappings();

// A pad SDL just reported, or one found at start. Opens it and seats it.
void added(SDL_JoystickID id);
void removed(SDL_JoystickID id);
void setInGame(bool on);
// A game is starting, started by the pad `starter` (0 for none): it is player
// 1 for the game, or a guitar's start puts the guitars first
// (Seats::startedBy). Called as the launch starts the game, before an
// emulator is told its ports, and as a LinkUp friend joins.
void startedBy(SDL_JoystickID starter);

// A PAD GOING OFF PAUSES A GAME ONLY IF IT WAS USED IN IT (MMagTech,
// 2026-11-28): a controller lying unused that went to sleep paused a two-gun
// game nobody had touched it in. `used` marks the pad as it presses a button
// or moves a stick or trigger past the dead zone (input.cpp, and
// standalone_play.cpp while an emulator of its own has the controllers);
// `usedInGame` is asked as it goes off, before `removed`. THE HOME BUTTON IS
// NOT PLAY (2026-11-28): switching a controller off by hand is holding its
// Home button (Xbox, PS, Switch alike), so counting that press made every
// controller switched off by hand pause the game; `countsAsUse` says which
// presses mark the pad, asked by both callers before `used`.
bool countsAsUse(int button);
void used(SDL_JoystickID id);
bool usedInGame(SDL_JoystickID id);

// REMOTE PLAY'S CONTROLLERS (issue #286, decided with MMagTech 2026-10-07).
// A pad that arrives through a stream (Sunshine's virtual controller, known
// by the name Sunshine gives it or, for its PlayStation pad, by where it says
// it is plugged in) is seated apart from the console's own. While
// a stream is on, a game hears the stream's pads, players 1, 2... in the order
// they came, and the console's own pads are set aside; when it ends, the
// console's pads have their numbers back exactly as they were, and the
// stream's are set aside (Sunshine keeps them after a dropped connection, so
// they cannot be waited on to leave). A set-aside pad is ignored everywhere,
// menus included (setAside, read by the app's event filter). The room's Wii
// Remotes and light guns have no seat here; while a stream is on their presses
// in the menus are set aside the same way (#897), and their holds in a game
// too (wiiremote::takeHomeHold, lightgun::takePauseHold).
void setStreaming(bool on);
bool streaming();
bool setAside(SDL_JoystickID id);
// FORK (handheld): SHARING THE GAME WITH A STREAM, on unless the console is
// started with CABINETOS_STREAM_SHARE=0 (a friend playing player 2 from
// Moonlight while the Deck's own controls stay player 1). A pad that
// arrives through a stream is seated after the console's own, like any
// other pad, and nothing is set aside: no takeover, and the game is not
// paused when a device connects (pausemenu.cpp, remotePlayHandover). Off, a
// stream takes over, as upstream has it.
bool sharing();
// FORK (handheld): a pad's button went down. Called from the event filter; a
// game starting makes the last-pressed of the Deck and one other pad player one.
void pressed(SDL_JoystickID id);

// LINKUP'S FRIEND (#654): the pad a friend's presses and tilt arrive as (linkup_pad.h). It is player
// two (Seats::setFriend), and a set-aside pad to everything else, so no menu or screen ever hears it.
// Taken out, a game keeps its two players until it ends: an unplugged controller stops some games, and
// an idle one stops none.
void seatFriend(SDL_JoystickID id);
void unseatFriend();

// FORK (iOS): THE PHONE'S ON-SCREEN BUTTONS are a virtual gamepad named "On-screen buttons". It is
// never a player of its own. It is player one's pad when there is no other (gamepad(0) returns it),
// and when there is one it is player one's second hand: the game hears both (play.cpp ORs them), so
// the buttons work with a controller connected, before the game or during it. Null when there are none.
SDL_Gamepad* onScreen();

// The pad a game hears as `player`, or null.
SDL_Gamepad* gamepad(int player);
// The fight stick an open pad is (fightstick.h), or null for any other pad:
// the table is read once, as the pad is opened.
const fightstick::Stick* stick(SDL_JoystickID id);
// The layout an open pad plays with as a guitar (guitar.h), or null for a pad
// that is not one: told once, as the pad is opened, as a fight stick is.
const ::guitar::Layout* guitar(SDL_JoystickID id);
// The dance mat an open pad is (dancemat.h), or null for a pad that is not
// one: told once, as the pad is opened, as a guitar is.
const ::dancemat::Mat* danceMat(SDL_JoystickID id);
int playerOf(SDL_JoystickID id);
// How many players there are, counting a seat held for a pad that went off.
int count();

struct Pad {
    int player = -1;
    SDL_JoystickID id = 0;
    std::string name;      // as the pad gives it; "Guitar" for a guitar, "Dance mat" for a mat
    std::string address;   // "AA:BB:CC:DD:EE:01", Bluetooth only
};
// The seated pads that are on, player one first.
std::vector<Pad> connected();

// THE SEATED PADS THAT ARE ON, for the battery row on Home (#293): no sysfs
// read, so it can be asked every frame. `dir` is the pad's HID device
// (battery::deviceDir), found once as it connected.
struct Held {
    int player = -1;
    std::string key;    // the pad, across a reconnect (its address or serial)
    std::string dir;
    std::string address;   // its Bluetooth address, from the key; empty for a wired pad
    SDL_Gamepad* gp = nullptr;
    bool stream = false;   // a stream's pad: its battery entry is Sunshine's, not the pad's
};
std::vector<Held> held();

// Bumped on every change, so a screen showing the list knows to redraw it.
int generation();

// --players-test: the rules above, every case, no SDL. 0 when all pass.
int test();
// --pads: what SDL says about each pad, for as long as `seconds`, printing
// connections and presses as they happen.
int report(int seconds);

}  // namespace players
