// Whole files read and written. cab::readBytes, writeBytes and removeFile
// came out of filesave; sanitisedStem out of main.cpp, as it was (#398, Part
// 3 section 21).
//
// EVERY FILE THE CONSOLE REPLACES GOES THROUGH writeBytes (#482): a
// temporary beside it, every byte checked, fsync, then a rename. A power cut
// or a full disk halfway through leaves the old file, never an empty or cut
// one. The fsync matters on the console's btrfs, which commits every 30 s: a
// renamed file whose bytes were never synced can come back empty.
//
// AND NOTHING A POWER CUT MAY HAVE LEFT HALF WRITTEN IS TRUSTED AS COMPLETE
// (#559). exFAT and NTFS keep no journal, so after a power cut a download's
// name or an unpacked file's time can be on the drive with the bytes never
// written; on any drive a note is a file of its own and can arrive before
// the files it vouches for. Each such mark in a game's folder is listed
// first, on the console's own drive (unsettled.h), so a power cut before the
// drive has it all means the game downloads, unpacks or installs again, and
// nothing waits; where it cannot be listed, it waits for the drive
// (syncDrive), as a firmware's note always does. btrfs and ext4 put a size
// on the drive only with its bytes (keepsSizeWithBytes), so there a cut
// download or unpacked file comes back short and needs neither.

#pragma once

#include <sys/types.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace cab {

std::vector<uint8_t> readBytes(const std::string& path);
// A file whole, read to its end rather than to the size it gives: a sysfs
// file says it is bigger than what it holds (4096 bytes, or 65553 for a USB
// device's `descriptors`), so readBytes would pad it. Empty when unreadable.
std::vector<uint8_t> readToEnd(const std::string& path);

// Writes `<path>.placing`, checks and syncs it, renames it over `path`, then
// syncs the folder, so the name is on the drive too when it returns: a power
// cut within btrfs's half minute before the next commit otherwise left a
// save's marker only as its temporary (#346, step 9, seen with the power-cut
// kit; 2 to 3 ms more for a small file on the reference console's drive,
// measured). Creates the parent directories. `mode` is the new file's (0600 for a
// credential), less the umask, set before any byte is written. False, with
// the old file untouched and no temporary left, on any failure.
bool writeBytes(const std::string& path, const void* data, size_t size, mode_t mode = 0666);
bool writeBytes(const std::string& path, const std::vector<uint8_t>& data, mode_t mode = 0666);
bool writeBytes(const std::string& path, const std::string& text, mode_t mode = 0666);

// The names in a folder, without . and .., in order; none when it is no folder.
std::vector<std::string> listNames(const std::string& dir);

// When the file was last written, nanoseconds since 1970; 0 when there is
// none.
int64_t modifiedNs(const std::string& path);

// Removes the file, and reports only whether it is gone afterwards. A file
// that was never there is a success.
bool removeFile(const std::string& path);

// Waits until everything written to the drive holding `path` (a file or a
// folder) is on it: syncfs, the one drive rather than every one. False when
// `path` cannot be opened or the drive reports a write that failed.
bool syncDrive(const std::string& path);

// Whether a write that failed with `errnum` failed for want of room: ENOSPC,
// no space left on the drive, or EDQUOT, over a quota. Nothing else is, not
// EFBIG, a file too big for the drive's own format (FAT32's 4 GB), which no
// amount of room cures. What romfile::prepareFile and Client::fetchToFile
// report, from the error their own write got, never from free space after.
bool noRoom(int errnum);

// Whether the drive holding `path` puts a file's size on it only together
// with the file's bytes: true on btrfs and ext4, false on exFAT, NTFS and
// any filesystem it does not know, and when `path` cannot be read.
bool keepsSizeWithBytes(const std::string& path);

}  // namespace cab

std::string sanitisedStem(const std::string& title);

// The stem as RomM keeps an uploaded file's name (sanitize_filename in
// backend/utils/filesystem.py, 5.3.1 and 5.4.0): \ / : | become '-', and
// * ? " < > and control characters go, as do leading spaces. RomM 5.3.1
// also drops '+', 5.4.0 keeps it; dropping it always matches both. A state
// or screenshot named with this is listed on RomM under the name it was
// sent with, which is what state rotation compares (#484, ROMM-02).
std::string rommKeptStem(const std::string& stem);
