// Xbox 360 games that need a Kinect, through Xenia's Kinect build in the
// image (#890): MMagTech/xenia-edge's branch `kinect`, dcwestra's Kinect work
// on Xenia Edge and what was added to it. Which games are its, xex.h; the
// Kinect as a device, kinect.h. What it shares with the ordinary Xenia Edge,
// which plays every other Xbox 360 game and is not changed by any of this, is
// standalone_xenia.cpp's.
//
// MICROSOFT'S SYSTEM UPDATE, 17559, holds what these games ask the console
// for: the avatars, and the firmware of the Kinect's microphones. Whoever runs
// the RomM server puts Microsoft's own zip there as Xbox 360 firmware; the
// emulator installs it by itself at the first start, into its home, where it
// stays (half a second on the reference console), and ends with a code of its
// own when it cannot (kinectEnd). It is given at every start, installed or not.
//
// THE SAVED FACES STAY ON THE CONSOLE. The emulator keeps them in `nui` in its
// content folder, which is the game's save (xeniaContent), so that is a link
// to a folder in its home: the save walk skips links (dirsave.cpp).

#include "standalone_internal.h"

#include "storage.h"
#include "x360profile.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <system_error>

namespace cab::standalone {

bool isSystemUpdate(const std::string& fileName, int64_t sizeBytes) {
    // Microsoft's file, by its size or the name it is downloaded under. The
    // emulator checks every byte of it.
    if (sizeBytes == 115992188) return true;
    std::string n = fileName;
    for (char& c : n) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return n.rfind("systemupdate", 0) == 0 && detail::endsWithNoCase(n, ".zip");
}

namespace detail {
namespace {

// The update in bios/, one of Microsoft's own size before any other; empty
// when RomM has given none.
std::string systemUpdate() {
    std::string pick;
    for (const std::string& f : listDir(storage::biosDir())) {
        const std::string p = storage::biosDir() + "/" + f;
        std::error_code ec;
        const auto bytes = std::filesystem::file_size(p, ec);   // an error for a folder
        const int64_t size = ec ? -1 : static_cast<int64_t>(bytes);
        if (size < 0 || !isSystemUpdate(f, size)) continue;
        if (pick.empty() || isSystemUpdate("", size)) pick = p;
    }
    return pick;
}

// Whoever pressed Play, by their number on RomM: Guest is number 0.
std::string personXuid() {
    const storage::User& user = storage::currentUser();
    return x360profile::personXuid(user.guest() ? 0 : user.id);
}

}  // namespace

bool prepareKinect(const Emulator& e, const std::string& saveDir, bool* missingUpdate,
                   std::string* err) {
    if (systemUpdate().empty()) {
        *missingUpdate = true;
        *err = "no Xbox 360 system update in " + storage::biosDir();
        return false;
    }
    if (!prepareXenia(e, saveDir, err)) return false;
    const std::string faces = home(e) + "/nui";
    storage::makeDirs(faces);
    if (!storage::pointAt(xeniaContent(saveDir) + "/nui", faces)) {
        *err = "could not keep the saved faces out of the save in " + saveDir;
        return false;
    }
    return true;
}

bool kinectBeforeStart(const std::string& entryPath, const std::string& saveDir,
                       const std::string& player, std::string* err) {
    return xeniaBeforeStart(entryPath, saveDir, player, personXuid(), err);
}

void kinectArgs(std::vector<std::string>& full, const std::string& dir, const std::string& saveDir,
                const std::string& logPath, quality::Level level, const std::string& romPath) {
    edgeArgs(full, dir, saveDir, logPath, level, romPath, personXuid(),
             {
                 "--system_update_file=" + systemUpdate(),
                 "--allow_nui_initialization=true",
                 "--allow_avatar_initialization=true",
                 // Whoever pressed Play is the first player the game asks
                 // about, with no list of names.
                 "--kinect_first_player_signed_in=true",
                 // Left from inside the game, it closes, and the console is
                 // back: no dashboard and no game list of its own.
                 "--quit_on_title_exit=true",
                 "--check_for_updates=false",
                 "--network_live_local_only=true",
             });
}

// sysexits.h's numbers, as docs/kinect.md, "For front ends", gives them.
bool kinectEnd(int exitCode, Run::End* end) {
    switch (exitCode) {
        case 66: *end = Run::End::NoSystemUpdate; return true;
        case 65: *end = Run::End::WrongSystemUpdate; return true;
        case 73: *end = Run::End::NoRoom; return true;
        default: return false;
    }
}

}  // namespace detail
}  // namespace cab::standalone
