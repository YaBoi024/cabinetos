// Guest: somebody who plays here without a name on RomM. One of them, off
// until it is added (accountsflow.cpp, Add an account), and named beside the
// accounts wherever somebody is chosen.
//
// WHAT A GUEST IS, IN ONE PLACE. The library, its covers and its games come
// down with the console's own sign-in, the owner's: Guest has no login and no
// approval on RomM. Everything a person has there is refused: a client signed
// in for Guest (accounts::signIn) reads no save, state, favourite or play time
// and sends nothing at all (romm::Client::loadToken). What a guest makes
// stays in a folder of its own, `users/Guest`, and is owed to nobody
// (storage::User::valid is somebody on RomM, which Guest is not).
//
// NOT IN accounts.json, which an older image reads as well: it would take
// Guest for an account with no token. Guest is a file of its own, so that image
// starts as the owner and never knows (accounts.json names the owner while
// Guest is the one playing).

#pragma once

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "users.h"

namespace guest {

// What Guest is called, beside the accounts' names.
constexpr const char* kName = "Guest";
// In place of a picture's key, wherever somebody's is held: a person, nobody
// in particular, where a letter would be somebody's name
// (screens::drawFace).
constexpr const char* kPicture = "guest";
// The user Guest is to everything that asks who is here (storage::kGuestId).
storage::User user();

// Added on this console, and the one the console is acting as.
bool on();
bool signedIn();
std::string bookPath();   // <storage config>/guest.json: there while Guest is added

bool add(std::string* err);
// Who the console acts as, when that is Guest or no longer is
// (accounts::activate). False with none added.
bool setSignedIn(bool in);

// The colour and the sounds Guest chose, as an account's in accounts.json.
std::string colour();
std::string sounds();
bool setColour(const std::string& word);
bool setSounds(const std::string& word);

// Whether the last guest left anything: a save, a state.
bool hasSaves();
// The games they are of, by RomM id, and when each was last written, in
// seconds since 1970: Guest's Recent, which RomM's play history is not.
std::vector<std::pair<int, int64_t>> played();
// All of it deleted but the games they downloaded, which are the console's.
bool startFresh(std::string* err);
// Guest gone, and everything of theirs. A game only they had downloaded drops
// to the cache, as with anybody removed (accountremove.h). Refused while Guest
// is the one signed in.
bool remove(std::string* err);

// `--guest-test`, guest_test.cpp. 0 when all pass.
int test();

}  // namespace guest
