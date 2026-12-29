// Rolling back to the version before this one (#862): what root wrote down,
// which version the row offers, and what an older find is worth afterwards.
//
// The work is root's, /usr/libexec/cabinetos-update rollback, started through
// update.h. This side only reads. What it means on screen is the app's
// (rollbackflow.cpp).

#pragma once

#include <cstdint>
#include <string>

namespace rollback {

// The last rollback: `from` is never offered again. Empty when this console
// has never rolled back.
struct Record {
    std::string from;
    std::string to;
    int64_t at = 0;    // epoch seconds
};
Record record();

// The version Roll back would start, or "" when the row is not shown: the one
// bootc has beside the booted one, only when it is OLDER, and only when it
// carries this feature too, since an older version that cannot skip would
// offer the bad one again at its first check. Read from the boot entries and
// the deployments themselves, because `bootc status` answers only root.
std::string offer();

// Whether version `a` is older than `b`: 2026.12.22 than 2026.12.22.1, and
// .9 than .10. False when either is not numbers joined by dots.
bool older(const std::string& a, const std::string& b);

// What the last check's find is to this console, with nothing run since the
// start: an update, the version it rolled back from, or nothing.
enum class Find { Nothing, Update, Skipped };
Find findIs(const std::string& found, const std::string& booted, const Record& r);

// Whether this is a start on the version the record rolled back to that Home
// has not asked about. `asked` is the record's `at` as last asked, "" never.
bool unasked(const Record& r, const std::string& booted, const std::string& asked);

// For --update-dir and the test: the record is this folder's `rolled-back`,
// and, when it has a `root`, the boot entries and versions are the ones under
// that, laid out as the console's own (/boot, /sysroot, /proc/cmdline).
void setDir(const std::string& dir);

// --rollback-test.
int test();

}  // namespace rollback
