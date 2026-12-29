// Sinden light guns (#575): finding them, reading them, and what each gun's
// buttons do in the menus and in a game. The console reads the guns itself,
// as wiiremote.cpp reads Wii Remotes. How each emulator takes a gun is
// decided here too: the port and device, the order of the ports and the
// options that turn a gun on (takes, portsFor, coreOptions). core_input.cpp
// only hands each frame's gun to the core (Core::setGun).
//
// WHAT A GUN IS HERE: a USB device whose product string is "SindenLightgun",
// read on the reference console on 2026-11-27. Never its id: our two report
// 16c0:0f01 and 16c0:0f02, another owner's two may share one, and both of
// ours carry the serial HIDLG. Each gun is a small hub (0424:2512) holding its
// camera on port 1 and the gun on port 2. The gun makes two input devices on
// one HID interface: "SindenLightgun Mouse", absolute, ABS_X and ABS_Y 0 to
// 32767 across the screen Sinden's border goes around, with BTN_LEFT, BTN_RIGHT
// and BTN_MIDDLE; and "SindenLightgun Keyboard", with KEY_1, KEY_5 and the
// arrow keys (KEY_2 and KEY_6 in place of KEY_1 and KEY_5 on a gun Sinden's
// software numbered 2; in the image each gun's own copy numbers it 1,
// system_files/usr/libexec/cabinetos-sinden). The two are paired by the USB
// device they hang from, and guns are told apart by the USB port they are in,
// never by device numbers or the order they came in.
//
// THE AIM IS SINDEN'S SOFTWARE'S, written to the gun over its serial port;
// this file only reads what the gun then reports, and it reports only on a
// change: a gun held still sends almost nothing, so no rule here judges
// "aiming" by how often it speaks. Sinden's software aims a gun only while a
// light-gun game plays or the calibration screen is open (gunaim.h), so at
// other times a gun's aim is old, and is taken as none (setAimed). ITS
// BUTTONS ARE KEPT IN THE GUN while it has power, as Sinden's software last
// gave them, its recoil with them; a gun that has lost power, turned off
// with the console or just plugged in, has none until its copy has run, so
// gunaim.h runs each gun's copy as it comes too, until its camera streams.
//
// KEPT FROM EVERYTHING ELSE: each node is grabbed (EVIOCGRAB) as it is opened,
// so gamescope's libinput hears nothing of it while the console runs, and
// 72-cabinetos-light-gun.rules keeps libinput and SDL from it from the start.
// A gun's arrow keys never reach player 1's D-pad as keys (play.cpp) and its
// trigger never clicks anything; in a gun game whose gun 1 sits beside a pad,
// gun 1 presses that pad by its own answer (padPresses, rule 4).
//
// THE BUTTONS (#575 rule 10), as Sinden's own defaults set them, kept in the
// gun once its copy of Sinden's software has run (above), whether or not it
// runs now:
//
//   Trigger                 BTN_LEFT    menus: Select   game: shoot
//   Pump, or front left     BTN_RIGHT   menus: Back     game: second button
//   Front right             BTN_MIDDLE  menus: nothing  game: third button
//   Rear left               KEY_1 or 2  menus: Start    game: Start; gun 1's
//                                       held a second in an arcade game,
//                                       its own settings (arcadesettings.h)
//   Rear right              KEY_5 or 6  menus: nothing  game: coin or Select;
//                                       held a second, the pause menu
//   D-pad                   arrows      menus: moves    game: the D-pad
//
// THE REAR RIGHT BUTTON GOES TO A GAME AS IT IS LET GO: a tap is a coin, and a
// hold of a second opens the pause menu without spending one. In every game,
// a gun game or not, as a Wii Remote's HOME held is (rule 3).
//
// TWO GUNS (#575 rules 6 and 11): gun 1 is player 1's, numbered by the
// controllers' rule with the controllers' own code (players::Seats, two
// seats; lightgun.cpp, Numbering): outside a game the guns in are 1 and 2 in
// the order they came, so a lone gun is gun 1; during a game a gun that goes
// keeps its number while the other is in. A gun back at its USB port within
// three seconds, a drop, was never away. Nothing is kept across a restart:
// guns found together are numbered by their ports
// (docs/decisions/2026-11-28-light-guns-numbered-as-controllers.md).
// Settings, Controllers, Light guns lists each as "Light gun" and swaps the
// two (swap, gunpanel.cpp); the top bar shows each as G1 or G2
// (batteryrow.cpp). A third gun gets no number until one is free and is
// ignored meanwhile: its devices are grabbed, so nothing else reads them,
// and never read.

#pragma once

#include <cstdint>
#include <map>
#include <string>

namespace lightgun {

// At most two guns (#575 rule 11).
constexpr int kMaxGuns = 2;

// A gun's buttons, one bit each.
enum Button : uint16_t {
    kTrigger = 1u << 0,
    kSecond = 1u << 1,   // the pump, and the front left button
    kThird = 1u << 2,    // the front right button
    kStart = 1u << 3,    // the rear left button
    kCoin = 1u << 4,     // the rear right button, as a game is given it
    kUp = 1u << 5,
    kDown = 1u << 6,
    kLeft = 1u << 7,
    kRight = 1u << 8,
};

// One gun as a game sees it this frame.
struct Gun {
    bool present = false;
    // Where it aims, as a share of the screen the border goes around (the
    // console's whole canvas): 0 to 1 across and down. Measured on the first
    // day within 1% of the screen's height everywhere, uncalibrated, with
    // 0..32767 laid over the whole screen. Meaningful only while present.
    float x = 0.5f, y = 0.5f;
    // Its latest reading is on the screen, not at its edge (Sight, below):
    // where it aims is where its camera last saw the border put it.
    bool seen = false;
    uint16_t buttons = 0;
};

// Starts the thread that finds guns, keeps up with them coming and going, and
// reads them. A gun's node that cannot be opened yet, as one udev has just
// made, is tried again until it opens or goes. Idempotent.
//
// CABINETOS_LIGHT_GUNS, when set, is the folder guns are looked for in
// instead of the machine's own: its `class/input` stands for
// /sys/class/input and its `dev` for /dev/input. An empty folder keeps a
// console's own guns out of a headless run; one laid out as the self-test
// lays out its gun puts guns in a capture.
void start();

// How many guns are plugged in now, and which: bit n for gun n + 1. Cheap.
int count();
unsigned plugged();

// WHETHER A GUN IS THERE TO PLAY WITH (#575 rule 8): which games play and
// which say "Needs a light gun" (readyFor), and everything that shows them
// follows it (App::followWhatPlaysOnScreen, App::followWhatPlaysOnDetail). A gun plugged
// in is there, and so is one gone for less than a drop's three seconds, still
// in its seat (lightgun.cpp, Numbering), so a gun dropping off USB for a
// moment never takes a game off a list and puts it back. NONE WHILE SOMEONE
// STREAMS (Remote Play, #286): the guns are by the TV and the person
// streaming is not, as for a Wii Remote (catalog.cpp).
bool playable();
// THE GUNS IN THEIR SEATS: bit n for gun n + 1 plugged in, or gone for less
// than a drop's three seconds, as plugged() but for the drop. Settings'
// Light guns row and its panel count and list these, so a gun that drops off
// USB for a moment moves nothing there (App::gunsPanelRows).
unsigned seated();
// GUN `n`'S USB PORT while it is in its seat (seated), a drop's three seconds
// included, when where() has none; empty for a gun not seated, or a capture's
// made-up one. The top bar keeps each gun's mark by it (batteryrow.cpp).
std::string seatPort(int n);
// Whether a light-gun game on `core` plays now: a gun is there (playable)
// and the console puts one in for `core` (takes). arcadematch asks it of
// every gun game, with an emulator of its own's (startup.cpp, setGunReady).
bool readyFor(const char* core);

// GUN 1 AND GUN 2 SWAP NUMBERS (#575 rule 11), as the Light guns panel asks:
// each takes the other number, and it holds while both stay plugged in, as
// a pad's swap does. Allowed while both guns are plugged in; refused in a
// game. A button held on a gun as they swap is let go under its old number
// and does nothing more until it is let go.
bool swap();

// Gun `n` (0 or 1) now. Cheap: a copy taken under the reader's lock, read
// once a frame by the game's input (App::readGameInput). While the menus have
// the guns (setInMenus) it has no buttons: they are the menus' presses.
Gun gun(int n);

// WHO IS TOLD OF THE GUNS AS THEY CHANGE: an emulator of its own handed them
// (vgun.h), which reads them itself and so must not wait on a frame of ours.
// Called on the reader's own thread, for both guns, after every read and at
// least every 50 ms, with each as gun() gives it in the game, and while the
// menus have the guns (the pause menu, the calibration screen) as no gun at
// all, Gun{}, so the program hears neither aim nor press. nullptr: nobody.
using Follower = void (*)(int n, const Gun& g);
void setFollower(Follower f);

// WHERE THE GUN'S PRESSES GO. In the menus (nothing playing, or the pause
// menu over a game) its buttons are the console's own controller presses, as
// a Wii Remote's are: SDL gamepad events from a pad id no real pad has
// (isGun). In a game they are the game's alone, read by state through gun(),
// and nothing is pushed.
void setInMenus(bool inMenus);
// While any game runs, the console's or an emulator of its own: only then
// does the rear right button's hold open the pause menu (and, under it, close
// it, as a Wii Remote's HOME held does).
void setInGame(bool inGame);

// True once per hold: the rear right button held a second while a game runs.
// While a device streams the guns are set aside (players.h, setStreaming):
// this, takePressInGame and takeCalibrateHold drop what the guns did.
bool takePauseHold();

// True when a gun button went down in a game since the last call: a press,
// for the screen's dim and time played (App::followGunsInGame). In the menus
// the pushed presses count by themselves (App::handleEvent).
bool takePressInGame();

// True for a press a gun made in the menus; and which gun, 0 or 1, -1 for
// any other controller's.
bool isGun(uint32_t padId);
int gunOf(uint32_t padId);

// The pad id gun `n`'s presses in the menus carry (0 or 1): which row of
// the Light guns panel has the dot for the gun last pressed.
uint32_t padId(int n);

// FOR A CAPTURE ON A MACHINE WITH NO GUN (--light-guns-for-capture): count()
// and plugged() say these guns are in, so Settings shows its Light guns row,
// its panel lists them and the top bar shows G1 and G2. Nothing
// else changes: no gun is read, none can be swapped and no camera is touched.
// CABINETOS_LIGHT_GUNS, above, is for a capture of guns that are read.
void pretendForCapture(unsigned plugged);

// WHERE THE AIM LANDS ON THE GAME'S PICTURE. `x`, `y` are the gun's aim as a
// share of the screen (Gun::x, Gun::y); the picture is the rectangle it is
// drawn in, as a share of the same screen. The answer is
// libretro's, -32767 at the picture's left or top edge to 32767 at its right
// or bottom; false when the aim is off the picture, which is where a game's
// reload by shooting off the screen is (the bars beside a 4:3 picture are
// still inside the border, so the gun sees them).
bool onPicture(float x, float y, float picX, float picY, float picW, float picH, int16_t* outX,
               int16_t* outY);

// WHICH GUN A GAME TAKES, by the list that names it a light-gun game: an
// arcade list (arcadematch.h) says only that it is one, the home list
// (lightgun_games.h) also which gun, where its system had more than one.
enum class Kind : uint8_t {
    None,       // not a light-gun game
    Gun,        // its system's own gun: an arcade gun, the GunCon, the Super Scope
    Justifier,  // Konami's Justifier, the "Konami gun" on PlayStation
    MacsRifle,  // the SNES's M.A.C.S. rifle
};

// A LIGHT-GUN GAME AS ITS LIST NAMES IT: the gun, and on a Super Scope game
// whose list says so, the Super Scope's fire and cursor buttons the other way
// round (Batocera's reversedbuttons: Operation Thunderbolt and T2 fire the
// gun with the cursor button, their manuals say).
struct GunGame {
    Kind kind = Kind::None;
    bool reversed = false;
};

// HOW AN EMULATOR TAKES A GUN (#575), read from each core's source at our pin.
// One of two ways, and nothing for a core the console hands no gun yet:
struct Takes {
    // THE CONSOLE PUTS THE GUN IN: in a light-gun game a list names (the
    // arcade lists, or the home list, lightgun_games.h), gun n plugged in
    // goes into `port[n]` as `device[n]`, in place of a pad (Core::setGuns);
    // a device of 0 is a gun that plays nothing in the game. Gun 1 in port 1
    // and gun 2 in port 2: libretro's light gun on FinalBurn Neo; the pad's
    // own on both MAMEs, which read the gun beside the pad of the same port
    // once an option says so (coreOptions); the Light Phaser on Genesis Plus
    // GX on a Master System, whose own pick the console's word on the port
    // replaces (takes); PCSX ReARMed's GunCon or Konami gun, as the game's
    // list says; and PCSX2, no libretro core, whose gun is the GunCon 2 in
    // the gun's USB port (ps2.h), for which libretro's light gun stands only
    // as "this emulator takes a gun".
    // Snes9x's Super Scope or rifle in port 2, or its two Justifiers in
    // ports 2 and 3.
    unsigned device[kMaxGuns] = {0, 0};
    unsigned port[kMaxGuns] = {0, 1};
    // THE CORE PUTS THE GUN IN, per game, from what it knows of the game:
    // these ports, one bit each, are left to it, told `autoDevice`, its own
    // "choose for this game", or nothing at all where it chose as the game
    // loaded (0). Each gun answers on a port the core reads a light gun from,
    // gun 1 on the first (core_input.cpp). FCEUmm; Genesis Plus GX on a
    // Genesis or Sega CD.
    unsigned corePorts = 0;
    unsigned autoDevice = 0;
    // THE GUN'S START IS ITS B TOO (AUX_B), on a device with no Start of its
    // own whose B is what its games start and pause with (the GunCon: Time
    // Crisis, Point Blank and Ghoul Panic's manuals).
    bool startIsB = false;
    // THE PAD BESIDE GUN 1 (#575 rule 4): the port of the pad a gun game of
    // this system reads beside the gun, which gun 1 also presses
    // (padPresses), and player 1's own pad when it is not player 1's port.
    // A gun game the console puts the gun in for has a pad there until a gun
    // whose port it is pulls its own trigger (gunsWaitForTrigger): the
    // Master System's gun 2. -1 where gun 1 is in player 1's own port
    // (FinalBurn Neo).
    int padPort = -1;
    // A GUN WITH ONLY A TRIGGER: its second and third buttons are the pad's,
    // not the gun's: B and A on the Zapper and the Light Phaser (Operation
    // Wolf's grenade is B), A and B on the M.A.C.S. rifle (`secondIsA`).
    bool triggerOnly = false;
    bool secondIsA = false;
    // GUN 2'S DEVICE HANGS FROM GUN 1'S (Snes9x's Justifier (2P), the second
    // gun plugged into the first): gun 1's port is told its device first,
    // whenever gun 2's is, and gun 2's again after it.
    bool secondAfterFirst = false;
    // THE GUN'S SECOND BUTTON PRESSES THE PAD IN ITS OWN PORT: this RetroPad
    // button of it, as the core reads it, or -1. OpenCDi's button 2 (Y): its
    // pointer has only the one button, the trigger, and it reads the pad of
    // the same port beside it.
    int secondOnPad = -1;
    // WHOEVER STARTS THE GAME DECIDES WHERE THE GUNS GO (portsFor): started
    // by a gun's press on Play (LaunchJob::startedByGun), the guns go first,
    // gun 1 in port 1 and gun 2 in port 2, and every controller in the ports
    // after them; started any other way, every controller keeps the port it
    // has with no gun and the guns go after them. A gun never takes a
    // controller's port. Opera, whose 3DO reads its chain of controllers in
    // port order.
    bool orderByStarter = false;
};

// `core` is the manifest's name (launchJob.coreName), `platformSlug` RomM's
// slug, `startedByGun` whether a gun's press on Play started the game
// (LaunchJob::startedByGun): Genesis Plus GX's own gun takes player 2's pad
// port as the game loads and never later, so on a Genesis or Sega CD the
// console leaves that port to the core only then (gunsWaitForTrigger).
// `kind` is the gun the game's list names, which PCSX ReARMed and Snes9x
// need; they take no gun in a game no list names.
Takes takes(const std::string& core, const std::string& platformSlug, bool startedByGun, Kind kind);

// WHERE THE CONTROLLERS AND THE GUNS GO as a game loads, where the console
// puts the guns in, counted from 0: player p's controller into port
// firstPad + p, gun n into port firstGun + its own (Takes::port). Both 0,
// each gun in its own port, unless the emulator's order follows whoever
// started the game (Takes::orderByStarter, `orderByStarter` here): then,
// started by a gun's press with a gun plugged in, the guns first and the
// controllers after them; started any other way, or with no gun plugged in,
// the controllers where they are with no gun and the guns after them. `pads`
// is how many controller ports the game loads with, `gunsPlugged` the guns
// plugged in as it loads, one bit each. One rule for any emulator whose
// order follows the start.
struct Ports {
    int firstPad = 0;
    int firstGun = 0;
};
Ports portsFor(bool orderByStarter, bool startedByGun, int pads, unsigned gunsPlugged);

// WHICH GUNS WAIT FOR THEIR OWN TRIGGER, bit n for gun n + 1
// (docs/decisions/2026-11-29-home-guns-placed-by-who-starts.md). A gun that
// waits is in no port and answers the core nothing until its own first
// trigger pull in the game, which hands it its port as a gun plugged in
// mid-game is handed it, for the rest of the game (App::followGunsInGame,
// Core::letGunIn). Two rules, one wait:
//  - WHOEVER STARTS A HOME GAME DECIDES WHETHER ITS GUNS ARE IN (#575 rule
//    3). A home light-gun game (`homeGame`: not an arcade board's) started
//    any other way than by a gun's press on Play loads with no gun in: every
//    controller keeps its port, and nothing of a gun game shows, no border,
//    no flat picture, no camera and no Sinden software, until a gun comes
//    in; from then the game is a gun game. Every gun waits in such a game on
//    an emulator that takes a gun mid-game, the console putting it in or the
//    core (FCEUmm's Zapper, which answers the core only once its gun is in).
//  - A GUN NEVER TAKES THE PORT OF THE PAD BESIDE GUN 1 until its own
//    trigger (#575 rule 4): a gun whose port is that pad's (Takes::padPort)
//    waits however the game started, so the pad gun 1 presses stays there
//    until the other gun is used. Today only the Master System's gun 2,
//    whose Light Phaser goes in port 2, where its games read the pad
//    (Operation Wolf's grenade); no other system has a gun's port where the
//    pad beside gun 1 is.
// None waits where the guns are in from the start and none takes that pad's
// port: an arcade game, and a gun's start elsewhere; never on the 3DO
// (orderByStarter), whose guns go after the controllers or before them and
// never in a controller's port; nor in a game that takes no gun, Genesis
// Plus GX's on a Genesis or Sega CD that a gun did not start among them
// (takes).
unsigned gunsWaitForTrigger(const Takes& t, bool homeGame, bool startedByGun);

// WHICH OF GUN 1'S BUTTONS PRESS THE PAD BESIDE IT (#575 rule 4), as the
// RetroPad's buttons, one bit per id: Start, the coin as Select and the
// D-pad; on a gun with only a trigger also its second and third buttons, as B
// and A, or as A and B where `secondIsA` (Takes::triggerOnly).
uint32_t padPresses(uint16_t buttons, bool triggerOnly, bool secondIsA);

// WHETHER A CORE TAKES A PLAYER'S START AND COIN ONLY FROM THE PAD IN THAT
// PLAYER'S PORT, never from the gun there, so a gun's Start and coin are
// answered as that pad's Start and Select too (core_input.cpp): MAME 0.289,
// whose gun's Start and Select are a home system's own buttons, which no
// arcade game reads.
bool startAndCoinOnPad(const std::string& core);

// THE OPTIONS A CORE IS GIVEN IN A LIGHT-GUN GAME, on top of all the others
// and only there, set once the launch knows the game is one, before it loads
// (App::restoreBeforeLoad, Core::addOptionOverrides): what turns the core's
// gun on and its crosshair off, and what the game's list says of its gun (the
// Super Scope's buttons the other way round). Empty for a core that needs
// none: FinalBurn Neo's gun is its device, and its crosshair is off in every
// game (coreoptions.cpp).
std::map<std::string, std::string> coreOptions(const std::string& core, const GunGame& game);

// The share of the screen's height the border takes on each side (#575 rule
// 9): white, 2%.
constexpr float kBorderShare = 0.02f;

// --- WHAT THE GUN'S CAMERA MAKES OF THE SCREEN (#575 rule 12) ---------------
//
// THE SIGNAL. Sinden's software reports the aim at exactly 0 or 32767 on an
// axis when its camera does not see the border, and in between when it does
// (measured on the reference console, 2026-11-28). The gun reports every
// change of the aim and nothing else. Those two classes of reading share no
// value, so going from one to the other is always a change, and always
// reported: at every moment, the gun's latest reading says whether its camera
// last saw the border, a gun held still included. What it cannot say is where
// the gun was pointed: a gun put down, or aimed off the screen for a reload,
// reads at the edge too. guncamera.h decides what the readings mean.
struct Sight {
    bool present = false;
    int64_t onMs = 0;    // time in the window the latest reading was on the screen
    int64_t offMs = 0;   // ... at its edge: off it, or the border not seen
    int flips = 0;       // times it went from on the screen to its edge
    int shots = 0;       // trigger pulls
    int shotsOff = 0;    // ... with the latest reading at the edge
};
// Gun `n` from `fromMs` to now, on clockMs()'s clock. The readings of the
// last kSightKeepMs are kept.
Sight sight(int n, int64_t fromMs);
constexpr int64_t kSightKeepMs = 10000;
// The reader's clock, in milliseconds: steady, not the wall's.
int64_t clockMs();

// SINDEN'S CALIBRATION (#575 rule 13). The D-pad held left three seconds puts
// Sinden's software in calibration: the gun's aim then stays at exactly the
// middle of the screen until the trigger sets the calibration or the pump
// cancels it (measured 2026-11-27). The console sees the hold itself, on the
// gun's keys, so the screen opens whether or not Sinden's software saw it;
// Sinden's software sees it only where it runs, in a light-gun game and on
// the calibration screen (gunaim.h).
constexpr int64_t kCalibrateHoldMs = 3000;
// True once per hold, as the D-pad has been held left kCalibrateHoldMs on a
// gun where the hold counts (calibrateHere); `*n` is which.
bool takeCalibrateHold(int* n);
// WHERE THE HOLD COUNTS (rules 3 and 13): in a light-gun game, a core's or an
// emulator of its own's, the pause menu over it included (`gunGame`,
// App::gunGameHasScreen), where it opens the calibration screen; and on that
// screen while it is open (`screenOpen`), opened from Settings too, whose
// step 2 asks for the hold, where it is noted for the log. Never anywhere
// else: in the menus the D-pad only moves through them, as any D-pad does,
// and the screen opens from Settings' Calibrate, at step 1; in any other game
// a gun does nothing but the pause menu's hold
// (docs/decisions/2026-11-28-light-gun-calibration-screen.md).
bool calibrateHere(bool gunGame, bool screenOpen);
// Told once a frame (App::followGunsInGame), false until then. A hold made
// while it is false, in the menus, in another game or while first run or the
// server wait has the screen, is dropped as it is made, and one not yet taken
// goes as it turns false: never kept for later.
void setCalibrateHere(bool here);
// How long gun `n`'s D-pad has been held left now, 0 while it is not: the
// calibration screen counts the hold up to kCalibrateHoldMs.
int64_t leftHeldMs(int n);
// Whether gun `n`'s latest reading is the middle of the screen to within one
// step on both axes, where Sinden's software holds the aim while it
// calibrates.
bool parked(int n);
// Or was, within `withinMs`: the shot that sets Sinden's calibration can
// arrive in the same report as the aim it lets go of.
bool parkedLately(int n, int64_t withinMs);

// WHERE GUN `n` IS: its USB device in sysfs (its camera hangs on the same hub,
// guncamera.h), its port (the key that tells guns apart) and its USB id
// ("16c0:0f01"). Empty while gun n is not plugged in.
struct Where {
    std::string usb, port, id;
};
Where where(int n);

// WHETHER SINDEN'S SOFTWARE AIMS THE GUN whose USB device is `usb` (Where::usb)
// now: a gun's aim is wanted and its copy streams from the gun's camera, as
// gunaim.h finds it; never while no aim is wanted, a copy run to load the
// gun's settings included.
// The gun reports its aim only as Sinden's software writes it, so while
// nothing does, what it last reported is old, from the last game or from
// before the console started. A gun not aimed reads at the screen's edge
// (Gun::seen false, and a game is given it off the picture), and its sight
// counts nothing, its shots included, until it is aimed again; what it
// reports meanwhile is Sinden's, starting, and is taken as its aim. A gun is
// aimed until told otherwise, so a run that starts no copy (the self-tests,
// a capture) reads its guns as they report.
void setAimed(const std::string& usb, bool aimed);

// THE RECOIL SWITCH (#575 rule 14), in Settings: saved as "lightgun_recoil" in
// settings.json, "off" unless it says "on". The console does not kick the gun:
// the gun kicks itself as Sinden's software set it at its start, and keeps
// that until its next copy starts or it loses power. Sinden's
// launcher (system_files/usr/libexec/cabinetos-sinden) reads this word for
// each gun's copy as it starts, and setRecoil has each gun's copy run again
// to load it (gunaim::settingsChanged), so a change reaches the guns in a few
// seconds, in the menus too. On is the same in every game: a tap kicks once
// and a hold keeps kicking.
bool recoil();
void setRecoil(bool on);

// --light-gun-test: the rules here with no gun and no screen.
int test();

}  // namespace lightgun
