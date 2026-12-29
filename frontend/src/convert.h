// GAMES IN FORMATS THIS CONSOLE CANNOT PLAY, THROUGH RomM'S CONVERTER (#877).
// One list for every system (kList in convert.cpp): the format its emulator
// cannot open, and what to ask RomM for in its place. A format that is not on
// it is none of this file's business and shows as it always did. Only what
// cannot play otherwise is converted, never to save space, and never a file
// in the library on the server: RomM converts a copy as it is downloaded.
//
// Asked by the catalogue (which games are greyed, and why), a game's page and
// the launch worker, which fetches (launch_routes.cpp).
//
// RomM CONVERTS ONLY WHEN TWO SETTINGS SAY SO, and both are read whenever the
// console hears from it (romm::heardServerConverts). What was last heard is
// kept for a start with no server.
//
// A CONVERTED GAME'S SIZE IS ITS OWN, not RomM's `fs_size_bytes`, which is the
// file it came from. Both are kept in the game's record (romm::ConvertedFile),
// and "already downloaded" goes by them: without them the game would come down
// again at every Play. A file changed on the server has another size, so it is
// converted again.

#pragma once

#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

#include "romm.h"

namespace convert {

// What a greyed game or a refused Play says. Judged on the TV (#877).
inline constexpr const char* kNeedsConversion = "Needs conversion turned on in RomM";
inline constexpr const char* kCouldNotConvert = "The server couldn't convert this game";

// The format to ask RomM for, `nsp` for a Switch game's `.nsz`; empty for a
// file this console opens as it is, or one that is not on the list.
std::string formatFor(const std::string& platformSlug, const std::string& fileName);

// The converted file's name: the same name with the format's ending.
std::string nameAs(const std::string& fileName, const std::string& format);

// Whether the list has anything for this system, so its games are judged one
// by one (catalog::judgesEachGame).
bool handles(const std::string& platformSlug);

// Whether RomM converts: as it last said, else as the console last kept it,
// else no.
bool on();
// Keeps what RomM says for the next start, when it changed. The frame thread's.
void remember();

// Why a game's file does not play, or nullptr: RomM's conversion is off and no
// converted copy is here, or nothing converts it (a 3DS CIA in an archive, or
// `.zcia`). A folder game's files are not in RomM's lists, so it answers
// nullptr and Play judges it.
const char* refusal(const romm::Game& g);
// The same of one file of a folder game, once RomM has listed them.
const char* refusal(const std::string& platformSlug, const std::string& fileName);

// WHICH OF A FOLDER GAME'S FILES IS CONVERTED: none when the emulator opens
// one of them as it is (`validExts`), else the largest on the list. nullptr
// for none.
const romm::RomFile* pick(const std::vector<romm::RomFile>& files,
                          const std::string& platformSlug, const std::string& validExts);

// What the game's record says of a converted file; all zero when nothing.
romm::ConvertedFile kept(int romId, const std::string& fileName);
void keep(int romId, const romm::ConvertedFile& file);
// Whether `path` holds the converted copy of a file RomM now gives as `from`
// bytes. With no server, or one that no longer converts, the copy here is
// played whatever RomM's file has become since.
bool isHere(const std::string& path, const romm::ConvertedFile& kept, int64_t from);

// What the game's files come to on this console: RomM's size, with each
// converted file at its converted size. For cache::dedupe and what a keep
// takes (launch.cpp).
int64_t sizeHere(const romm::Game& g);

// FETCHES ONE FILE CONVERTED. `path` is the content path with `format=` on
// it. RomM holds its first answer for up to 15 seconds and then answers 202
// for "still converting", when it is asked again every `askAgainMs`: RomM
// suggests 30 seconds, which made a 20 second conversion a 45 second wait.
// `onProgress` is called throughout, with a total of 0 until the converted
// file is on its way, and ends it by answering false.
enum class Fetched {
    Done,
    Refused,   // RomM would not convert it (406)
    NoRoom,    // the drive refused a write for want of room
    Stopped,   // onProgress said so
    Failed,
};
Fetched fetch(const romm::Client& client, const std::string& path, const std::string& dest,
              const romm::Client::ProgressFn& onProgress, std::string* err,
              int askAgainMs = 5000);

// `--convert-test` (convert_test.cpp). 0 when it passes.
int test();

}  // namespace convert
