// Everybody in a Kinect game (#890): the names it lists, and each one's own
// save and avatar, there before it starts and sent to their own RomM account
// after it.
//
// WHO. Everyone with an account on the console, one with a PIN too: any of
// them can step in front of the Kinect and pick their name, and the game asks
// no PIN. Whoever pressed Play is signed in from the start. Anybody else is a
// guest of the game's own, and nothing is kept for them.
// docs/decisions/2026-12-25-everyone-in-a-kinect-game.md.
//
// BEFORE THE START, on the launch worker (fetch): each person's save of this
// game and of the Avatar Editor are asked of RomM with their own sign-in. One
// that cannot be asked for leaves that person's as it is on this console, the
// rule every start follows (saves.h), and holds up nobody else.
//
// THEN ON THE FRAME THREAD (Others::begin): each save put back in its owner's
// own folder; each avatar copied from the Avatar Editor's save into the game's
// (x360avatar.h); and the folder the emulator is handed, links to all of those
// (standalone::kinectContent), so whatever a person does in the game is
// written straight into their own folder.
//
// THE SAVE OF WHOEVER PRESSED PLAY goes the way every game's does (launch.cpp,
// standalone_play.cpp); only their avatar is from here. THE OTHERS' ARE LOOKED
// AT WHEN THE GAME ENDS (Others::end), against what was there as it started:
// who did not play has nothing changed and nothing sent. Each has a note in
// their folder meanwhile, with when it was written, so a power cut loses
// nothing: the console's next start looks in everybody's (saves.cpp,
// finishInterruptedPlays).

#pragma once

#include <atomic>
#include <string>
#include <vector>

#include "gamesession.h"
#include "saves.h"
#include "standalone.h"
#include "users.h"

class Uploader;

namespace romm { class Client; }

namespace kinectpeople {

// One of them, as the worker leaves them. `save` is empty for whoever pressed
// Play, whose is LaunchJob::saves; `avatar` is the Avatar Editor's save.
struct Person {
    storage::User who;
    SaveFetch save;
    SaveFetch avatar;
};
struct Fetched {
    int editorRom = 0;           // the Avatar Editor on this server; 0 for none
    std::string editorTitle;
    std::vector<Person> people;  // whoever pressed Play first
};

// The worker's half. `own` as for the save of whoever pressed Play.
void fetch(romm::Client& client, const storage::User& presser, int romId, int platformId,
           const char* tag, const OwnForm& own, const std::atomic<bool>* cancel, Fetched* out);

// The game being started, for the sessions the others' saves go up by.
struct Game {
    int romId = 0;
    std::string title;
    std::string core;
    std::string platformSlug;
    std::string platformFsSlug;
    std::string fsStem;
    std::string saveTag;
};

class Others {
public:
    // Everything above, once the save of whoever pressed Play is in place in
    // `presserDir`, their folder for the game. False, with why, only when the
    // emulator's folder could not be put together. Somebody whose folder could
    // not be made ready is left off the game's list, and the rest play.
    bool begin(const cab::standalone::Emulator& emu, const Game& game, Fetched fetched,
               const std::string& presserDir, Uploader& up, std::string* err);
    // The game has ended, or never started.
    void end(Uploader& up);

private:
    struct Playing {
        storage::User who;
        GameSession session;
        // Their dashboard file as it was before the avatar went in, put back
        // when they did not play, so their folder stays what RomM holds.
        bool avatarPut = false;
        std::vector<uint8_t> gpdBefore;
    };
    std::vector<Playing> playing_;
};

// --kinect-people-test (kinectpeople_test.cpp).
int test();

}  // namespace kinectpeople
