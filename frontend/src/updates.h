#pragma once
// A GAME'S UPDATES AND DLC (#181): which of its files on RomM they are, where
// they go in the game's folder, and dropping the ones the server no longer
// lists. Only RomM's documented layout counts: the game's folder with
// `update/` and `dlc/` inside, which RomM files as category "update" and
// "dlc" whatever the files are named (MMagTech 2026-11-24). Only the systems
// whose emulator takes them: Switch, PS3, Xbox 360 and PS4. If they are on the
// server, the console uses them, always the newest (MMagTech 2026-12-04).
// What each emulator needs done with them is in its own file
// (standalone_eden.cpp, standalone_rpcs3.cpp, standalone_xenia.cpp,
// standalone_shadps4.cpp).

#include <string>
#include <vector>

#include "romm_types.h"

namespace updates {

// Whether the console fetches updates and DLC for games of this platform
// (RomM's slug: "switch", "ps3", "xbox360", "ps4").
bool handles(const std::string& platformSlug);

// The game's update and DLC files among everything RomM lists for it, or
// none on a platform the console does not handle them for.
std::vector<romm::RomFile> of(const std::vector<romm::RomFile>& files,
                              const std::string& platformSlug);

// Where one goes, relative to the game's folder: "update/<name>" or
// "dlc/<name>", the name made safe as every file the console writes.
std::string place(const romm::RomFile& f);

// THE ONES THE SERVER NO LONGER LISTS, removed from `update/` and `dlc/` in
// the game's folder: the console follows RomM, as it does for games. Only
// regular files are touched (an installed PS3 update is a folder elsewhere
// and stays; a PS3 game whose installed update left is installed again,
// standalone::reinstallIfGone). Returns what it removed, as "update/<name>".
std::vector<std::string> dropGone(const std::string& entry,
                                  const std::vector<romm::RomFile>& listed);

// "<size> update/<name>" for each, the form a PS3 game's installed note
// keeps a file in (standalone_rpcs3.cpp).
std::vector<std::string> noteLines(const std::vector<romm::RomFile>& listed);

// ONE LINE IN THE LOG FOR ONE UPDATE OR DLC FILE AT A PLAY, never on the
// screen (MMagTech 2026-12-05: problems go to the log and the report
// only): "[updates] <the game's folder name> | <file> | <what>" (a bar,
// as a game's name may hold a colon), where
// `what` says it was used, or left out and why. `entry` is the game's
// folder, whose name starts with its RomM id (storage::entryName); the
// diagnostic report gathers these per game (cabinetos-report, "Game
// updates and DLC"). An empty `file` is a line about the game's updates
// as a whole (a reinstall, a Play made offline).
void say(const std::string& entry, const std::string& file, const std::string& what);

// WHICH UPDATE THIS PERSON'S SAVES OF THE GAME WERE MADE ON (#181, MMagTech
// 2026-12-05): a short history kept at the top of their save folder for the
// game, `.cabinetos-update`, beside the playing note. That is outside the
// part of the folder sent to RomM (standalone::saveRoot), so it never leaves
// the console, and outside the cache, so evicting the game keeps it. A line
// is added at a start only when `what` changed since the last one:
// "<local date and time> <what>", such as "update version 01.21" or "no
// update file"; the last 20 are kept, and a game that never had an update
// gets no note. It
// holds no name, address or account. The diagnostic report reads it, so a
// save that will not load after an update left RomM shows the update it was
// made on.
void noteSaveUpdate(const std::string& saveDir, const std::string& what);

}  // namespace updates
