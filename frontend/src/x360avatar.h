// A person's Xbox 360 avatar, read out of the Avatar Editor's save and put
// into a Kinect game's (#890).
//
// WHERE IT IS. A profile's settings are entries of its dashboard file,
// `FFFE07D1.gpd` in the profile's folder, and the avatar is one of them:
// 0x63E80044, always 1000 bytes. The file is an XDBF, big-endian: a header of
// six numbers, a table of entries (section, id, where, how long), a table of
// free places, then the entries' bytes, each `where` counted from the end of
// the two tables. As Xenia Edge reads and writes it
// (src/xenia/kernel/xam/xdbf/xdbf_io.h, gpd_info.cc).
//
// EVERY OTHER ENTRY STAYS AS IT IS: the same file lists the games the profile
// has played, and Edge empties a game's own file when it is not on that list
// (standalone_xenia.cpp).

#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace cab::x360avatar {

// Where the dashboard file of the profile `xuid` is under a content folder.
std::string gpdPath(const std::string& contentRoot, const std::string& xuid);

// The avatar in a dashboard file, as its entry holds it: the setting's own 24
// bytes and the avatar's 1000. Empty when the file is none, or holds none.
std::vector<uint8_t> read(const std::vector<uint8_t>& gpd);

// `gpd` with `avatar` (read's answer) in it, replaced or added; an empty `gpd`
// makes a new file that holds only that. False, `out` left alone, when either
// is not what it should be: a file this cannot read whole is never written.
bool put(const std::vector<uint8_t>& gpd, const std::vector<uint8_t>& avatar,
         std::vector<uint8_t>* out);

}  // namespace cab::x360avatar
