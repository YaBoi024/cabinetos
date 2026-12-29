// The systems a person has hidden on this console (#886): who has hidden what,
// what RomM is asked so that their games are left out, and how many games a
// collection has left without them. A hidden system is gone from the Library,
// Home, Search, collections and an invite; Settings > System brings it back.
// What each screen does with it is that screen's: library.cpp (Library::
// hiddenTiles, showPlayable, searchOrder), gridfill.cpp and search.cpp.

#pragma once

#include <map>
#include <set>
#include <string>
#include <vector>

#include "romm_types.h"
#include "users.h"

namespace romm {
class Client;
}
struct Library;

namespace hiddensystems {

// WHAT ONE PERSON HAS HIDDEN: each system's key and the name it had as it was
// hidden, so Settings can name it with no server to ask.
using List = std::map<std::string, std::string>;

// A system by RomM's slug, which is the same on any server and after a folder
// is made again; every arcade folder is one, Arcade, as the Library's tile is.
std::string keyOf(const std::string& slug);
bool hides(const List& hidden, const std::string& slug);

// The list, in the person's own folder on this console, `hidden-systems.json`.
// Nothing for nobody. Guest sees what the owner does and has no list to
// change (MMagTech, 2026-12-25). `keep` says whether it reached the drive.
List of(const storage::User& who);
bool keep(const storage::User& who, const List& hidden);

// ---- What RomM is asked --------------------------------------------------

// Every hidden system this server has, as a query: "platform_ids=6&
// platform_ids=9"; empty while none is hidden.
std::string hiddenQuery(const std::vector<romm::Platform>& platforms, const List& hidden);
// A QUERY THAT CAN REACH A HIDDEN SYSTEM (a collection, a search), with every
// system still shown named after it, so RomM leaves the hidden ones out of the
// pages, the counts and Search's 40 itself. `query` as it is while nothing is
// hidden, and for a system's own list, which names its platforms already. The
// filter is added as RomM is asked and never kept in a tile, whose query is
// what the tile is (screens::Tile::query). Systems this console does not play
// are named too: "4 of 12" counts them as it always has.
std::string ask(const Library& lib, const std::string& query);
std::string ask(const std::vector<romm::Platform>& platforms, const List& hidden,
                const std::string& query);

// THE HIDDEN SYSTEMS' GAMES, so a collection's tile can say how many it has
// left before it is opened: RomM sends every collection's games by id, and
// this is which ids are hidden, one small request for all of the systems.
struct Games {
    std::string of;       // the hiddenQuery it answers
    std::set<int> ids;
};
bool fetchGames(romm::Client& client, const std::string& of, Games* out, std::string* err);
// How many of a collection's games are not hidden. RomM's own count while
// `games` is not of what is hidden now (it could not be asked), or when RomM
// sent the collection without its games.
int left(const romm::Collection& c, const Games& games, const std::string& hiddenNow);

// A library with other systems hidden, from what is in hand and with no read:
// the tiles, Home's rows, and every collection's list to be read again as it
// is next opened. Their counts wait for `Library::hiddenGames` to be of what
// is hidden now (buildCollectionTiles), unless nothing is.
void hide(Library& lib, List hidden);

// `--hidden-systems-test`, hiddensystems_test.cpp. 0 when all pass.
int test();

}  // namespace hiddensystems
