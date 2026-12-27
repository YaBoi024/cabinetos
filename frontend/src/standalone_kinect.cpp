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
// EVERYBODY WITH AN ACCOUNT ON THE CONSOLE IS IN THE GAME'S LIST OF NAMES
// (kinectpeople.h), and each one's profile is in their own save folder for the
// game. So the emulator's content folder is one of the console's, in its home,
// that holds nothing but links to those (kinectContent): the game writes
// straight into each person's own folder.
//
// THE SAVED FACES STAY ON THE CONSOLE. The emulator keeps them in `nui` in its
// content folder, which is a link too, to a folder in its home: no save folder
// holds them, and catalog::inDirectorySave leaves the name out as well.

#include "standalone_internal.h"

#include "storage.h"
#include "x360profile.h"
#include "xex.h"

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

bool kinectContent(const Emulator& e, const std::vector<KinectProfile>& profiles,
                   const std::string& shared, std::string* err) {
    const std::string root = home(e) + "/content", faces = home(e) + "/nui";
    // Its links go and never what they point at. A profile somebody made by
    // hand in the emulator's own menu goes with them: it is nobody's here.
    detail::removeTree(root);
    storage::makeDirs(root);
    storage::makeDirs(faces);
    storage::makeDirs(shared);
    bool ok = storage::pointAt(root + "/nui", faces) &&
              storage::pointAt(root + "/0000000000000000", shared);
    for (const KinectProfile& p : profiles)
        ok = ok && storage::pointAt(root + "/" + p.xuid, p.folder);
    if (!ok) *err = "could not put the players' folders together in " + root;
    return ok;
}

std::string titleKeysBeside(const std::string& romPath) {
    const std::string keys = romPath.substr(0, romPath.find_last_of('/') + 1) + "title_keys.toml";
    return detail::isFile(keys) ? keys : std::string();
}

bool wantsTitleKeys(const std::string& kinectTitle) {
    return kinectTitle == "373307D2" || kinectTitle == "373307D9";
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

// Whoever pressed Play.
std::string personXuid() { return x360profile::personXuid(storage::currentUser()); }

std::string contentRoot(const std::string& home) { return home + "/content"; }

// The console's own Kinect ID setup, which saves a person's face for the games
// to know them by: a game in the Xbox 360 folder, as the Avatar Editor is.
bool isKinectId(const std::string& romPath) {
    uint64_t size = 0;
    ReadFn read;
    xex::Header h;
    return xex::openFile(romPath, &size, &read) && xex::gameHeader(size, read, &h) &&
           xex::kinectTitle(h) == "584D07D7";
}

}  // namespace

bool prepareKinect(const Emulator& e, const std::string& saveDir, bool* missingUpdate,
                   std::string* err) {
    if (systemUpdate().empty()) {
        *missingUpdate = true;
        *err = "no Xbox 360 system update in " + storage::biosDir();
        return false;
    }
    return prepareXenia(e, saveDir, err);
}

bool kinectBeforeStart(const std::string& entryPath, const std::string& saveDir,
                       const std::string& player, std::string* err) {
    return xeniaBeforeStart(entryPath, saveDir, player, personXuid(), err);
}

void kinectArgs(std::vector<std::string>& full, const std::string& dir,
                const std::string& logPath, quality::Level level, const std::string& romPath) {
    std::vector<std::string> own = {
        "--system_update_file=" + systemUpdate(),
        "--allow_nui_initialization=true",
        "--allow_avatar_initialization=true",
        // Left from inside the game, it closes, and the console is back: no
        // dashboard and no game list of its own.
        "--quit_on_title_exit=true",
        "--check_for_updates=false",
        // No words in the corner while a game's graphics are prepared. The
        // ordinary build's pin has no such setting.
        "--shader_status_overlay=false",
        "--network_live_local_only=true",
    };
    const bool kinectId = isKinectId(romPath);
    // Whoever pressed Play is the first player the game asks about, with no
    // list of names. Not in the Kinect ID setup, which may ask whose face it is.
    if (!kinectId) own.push_back("--kinect_first_player_signed_in=true");
    // FOR NOW: the setup draws as fast as it can and loses half the Kinect's
    // pictures doing it. Take this line out once the build the image pins has
    // its own fix, https://github.com/MMagTech/xenia-edge/issues/15.
    if (kinectId) own.push_back("--framerate_limit=60");
    if (const std::string keys = titleKeysBeside(romPath); !keys.empty())
        own.push_back("--title_keys_path=" + keys);
    edgeArgs(full, dir, contentRoot(dir), logPath, level, romPath, personXuid(), own);
}

// sysexits.h's numbers, as the emulator's own guide for front ends gives them.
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
