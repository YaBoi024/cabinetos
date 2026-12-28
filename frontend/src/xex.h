// What an Xbox 360 game says of itself in its own program, its XEX: its title
// and edition, a patch's versions, and whether it needs a Kinect. Read off the
// disk, or off RomM by a few HTTP ranges before anything is downloaded
// (romm_codes.cpp), out of a disc image, a loose .xex, a packed .zar or
// a downloaded game's package.
//
// WHICH GAMES GO TO THE KINECT BUILD (#890). A game marked as requiring a
// Kinect, by Microsoft's own mark in its system flags, plays in Xenia's Kinect
// build (standalone_kinect.cpp); one that can also be played without stays in
// the ordinary one. The mark was right on six games read on 2026-12-25: Dance
// Central 2 and 3, Fruit Ninja Kinect, The Gunstringer, Joy Ride and Kinect
// Sports. The console's own Avatar Editor and Kinect ID setup need the Kinect
// build and do not carry it, so they go by title.

#pragma once

#include <cstdint>
#include <string>

#include "zarchive.h"

namespace cab::xex {

struct Header {
    uint32_t title = 0, media = 0;
    uint32_t to = 0, from = 0;   // a patch's versions
    uint32_t system = 0;         // the system flags; the marks below are in them
};

// The file at `path` through `read`, and its size; false when it is not there.
bool openFile(const std::string& path, uint64_t* size, ReadFn* read);

// The header of the XEX at `at`; true when it says a title or a patch's
// versions. Fields it lacks are left as they were.
bool headerAt(uint64_t size, const ReadFn& read, uint64_t at, Header* out);

// An Xbox 360 package (CON, LIVE, PIRS): its kind (0xD0000 an Xbox Live Arcade
// game, 0xB0000 an update, 0x2 DLC) and title, and for an update the patch's
// own IDs and versions, read from the `.xexp` in it. False when it is no
// package, or an update whose patch could not be read.
struct Package {
    uint32_t kind = 0;
    Header ids;
};
bool package(uint64_t size, const ReadFn& read, Package* out);

// A game's own header: a loose XEX, or the default.xex of a disc image, of a
// packed game folder or of a downloaded game's package. False when there is
// none, or it could not be read: a game bought on demand is one, whose package
// holds no files itself (its disc is in the files beside it).
bool gameHeader(uint64_t size, const ReadFn& read, Header* out);

// Whether a game with this header plays in the Kinect build (above).
bool needsKinect(const Header& h);

// What the console has already read, per RomM rom id, so a file is read once:
// the title ID (`373307D2`) of a game for the Kinect build, "" for any other.
std::string rememberedKinectTitle(int romId, bool* known);
void rememberKinectTitle(int romId, const std::string& title);
// The answer for a header, as it is remembered.
std::string kinectTitle(const Header& h);

// A title or media ID as Xenia names its folders: eight hex digits.
std::string hex8(uint32_t v);

// --xbox-kinect-mark-test (xex_test.cpp).
int test();

}  // namespace cab::xex
