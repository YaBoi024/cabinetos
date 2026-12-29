// The worker a launch runs, off the frame thread: the firmware step every
// launch runs first, then one of seven routes in a fixed order: a game on
// several discs, a game installed before it runs (PS3, Vita, original Xbox), a
// Lindbergh game's whole folder, a Windows arcade game's whole folder, a
// pinball table's whole folder, a folder of files, one file. The disc route
// falls through to the others below two discs; the other six always end the
// worker, by fetching the game's saves from RomM (finish) before the job is
// Ready. beginLaunch (launch.cpp) starts it.
// Moved out of main.cpp in the restructure (#398).

#include "launch.h"

#include <dirent.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <optional>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "app.h"
#include "arcadematch.h"
#include "cache.h"
#include "catalog.h"
#include "convert.h"
#include "dirsave.h"
#include "disc.h"
#include "fileio.h"
#include "kinect.h"
#include "library.h"
#include "lightgun.h"
#include "lindberghprograms.h"
#include "multitap.h"
#include "ncch.h"
#include "romfile.h"
#include "romm.h"
#include "saves.h"
#include "standalone.h"
#include "storage.h"
#include "unsettled.h"
#include "updates.h"
#include "wii.h"
#include "wiimii.h"
#include "xex.h"

// How many things are in a directory. Used once, to decide whether a download
// left anything behind it when the core turned out to read its own archive.
static int countEntries(const std::string& dir) {
    DIR* d = ::opendir(dir.c_str());
    if (!d) return -1;
    int n = 0;
    while (struct dirent* e = ::readdir(d)) {
        if (e->d_name[0] == '.') continue;
        ++n;
    }
    ::closedir(d);
    return n;
}

// WHAT IS HERE AND IS NOT THE GAME: a file RomM lists for it that is not one of
// the game's own (disc::plan), an update, DLC or the rest, downloaded before
// the console left those on the server. Removed by its name in RomM's own list,
// and only when no file of the game's shares the name. What was installed from
// one is a folder, and stays.
static void removeNotTheGame(const std::string& entry, const std::vector<romm::RomFile>& files,
                             const std::vector<romm::RomFile>& game) {
    for (const romm::RomFile& f : files) {
        const std::string n = storage::safeSegment(f.fileName);
        bool mine = false;
        for (const romm::RomFile& g : game) mine = mine || storage::safeSegment(g.fileName) == n;
        struct stat st;
        const std::string d = entry + "/" + n;
        if (!mine && ::lstat(d.c_str(), &st) == 0 && S_ISREG(st.st_mode) &&
            ::unlink(d.c_str()) == 0)
            std::fprintf(stderr, "[launch] removed %s, not the game (%s)\n", d.c_str(),
                         f.category.empty() ? "no category" : f.category.c_str());
    }
}

// A CANCEL IS ANSWERED AT EVERY STEP, not only inside a transfer (#472):
// Escape on a keyboard, an Eject of the drive the game goes to, or a new
// launch. It was seen only by the transfers, so a cancelled job went on
// listing, evicting other games and unpacking, and one cancelled while it
// unpacked still ended Ready and started. A cancelled job ends Failed, and
// takeFinishedJob says nothing for it.
static bool cancelled(LaunchJob& job) {
    if (!job.cancel.load()) return false;
    job.message = "cancelled";
    job.stage = LaunchJob::Stage::Failed;
    return true;
}

// A game's save as RomM holds it, fetched for a start (saves.h, fetchSaves).
// The files the game's save channels can be on are the ones its record
// remembers, so the channels are asked for without asking for the game
// first; RomM is asked when the record has none or one no longer answers,
// and the record then keeps what it said (library.h).
void fetchSavesOf(int romId, romm::Client& client, const storage::User& user, const char* tag,
                  const OwnForm* own, const std::atomic<bool>* cancel, SaveFetch* out) {
    const romm::ChannelFiles known = rememberedChannelFiles(romId);
    fetchSaves(client, user, romId, known, tag, own, cancel, out);
    rememberChannelFiles(romId, out->channelFiles);
}

// THE GAME'S SAVES COME DOWN HERE, ON THE WORKER (#481, LAUNCH-17), once the
// game is on the disk: what RomM holds of its save, in its save channels and
// from before them, which of it the start continues from, and that save's
// bytes (saves.h, fetchSaves); and for a Wii game the Mii Channel's, found as
// its own launch would find it. The stages behind the curtain (launch.cpp,
// pumpLaunch) restore from these and ask the server nothing, so a slow or
// hanging server holds this job's busy clock, with the screen alive, and
// never a black curtain. Each fetch asks only with a token and a tag the
// core's saves travel under, as the restores did.
static void fetchLaunchSaves(LaunchJob& job, romm::Client& client, const storage::User& user) {
    job.saves = job.miiSaves = SaveFetch{};
    job.kinectPeople = {};
    const char* tag = catalog::saveTag(job.coreName.c_str());
    // Where a Wii game keeps its save, and a stray copy from before out of
    // the way, before anything owed is sent.
    job.wiiKind.clear();
    if (job.platformSlug == "wii" && job.coreName == "dolphin" && !wii::isMiiChannel(job.titleId)) {
        const std::string saveDir =
            storage::savesDir(user, job.platformFsSlug, job.romId, job.coreName);
        const std::string titles =
            saveDir + "/" +
            catalog::directorySaveRoot(job.coreName.c_str(), job.platformSlug, job.titleId);
        job.wiiKind = wii::saveKind(job.titleId, job.romPath, titles);
        setStrayWiiSaveAside(user, job.romId, saveDir, titles, job.titleId, job.wiiKind);
    }
    // The form this core reads its save in, for another emulator's save
    // asked of RomM (saves.h, OwnForm): the files it writes, named after the
    // file it is handed, as restoreBeforeLoad finds them.
    OwnForm own;
    own.form = catalog::saveForm(job.coreName.c_str(), job.platformSlug);
    own.tag = tag ? tag : "";
    own.platform = job.platformSlug;
    own.arcade = job.arcade;
    own.folder = cab::standalone::find(job.coreName) != nullptr ||
                 catalog::directorySaveRoot(job.coreName.c_str(), job.platformSlug,
                                            job.titleId) != nullptr;
    if (!own.folder)
        own.files = catalog::saveFiles(job.platformSlug, job.coreName,
                                       job.romPath.substr(job.romPath.find_last_of('/') + 1),
                                       job.arcade);
    if (own.form.sigil == "eden") own.switchDump = job.romPath;
    // A KINECT GAME'S ARE EVERYBODY'S, for a start only, whoever pressed Play:
    // Guest too.
    if (job.coreName == "xenia-kinect" && job.playWhenReady)
        kinectpeople::fetch(client, user, job.romId, job.platformId, tag, own, &job.cancel,
                            &job.kinectPeople);
    // GUEST'S ARE ONLY HERE (guest.h), so RomM is asked for none and the start
    // is from what this console has, as for a core whose saves never travel.
    if (user.guest() || job.cancel.load()) return;
    fetchSavesOf(job.romId, client, user, tag, &own, &job.cancel, &job.saves);
    if (job.cancel.load() || job.platformSlug != "wii" || job.coreName != "dolphin" ||
        wii::isMiiChannel(job.titleId))
        return;
    int miiRom = 0;
    std::string miiTitle;
    if (!findMiiChannel(client, job.platformId, &miiRom, &miiTitle)) return;
    fetchSavesOf(miiRom, client, user, tag, nullptr, &job.cancel, &job.miiSaves);
    job.miiSaves.title = miiTitle;
}

static std::string baseName(const std::string& path) {
    const size_t slash = path.find_last_of('/');
    return slash == std::string::npos ? path : path.substr(slash + 1);
}

static bool endsWithNoCase(const std::string& s, const char* tail) {
    const size_t n = std::strlen(tail);
    return s.size() > n && strcasecmp(s.c_str() + s.size() - n, tail) == 0;
}

// The CHDs at the top of a folder game, with the SHA1 each one's header
// gives: an arcade disc, beside its zip (docs/decisions/
// 2026-10-28-arcade-discs-one-folder.md). Nothing deeper is looked at.
static std::vector<arcadematch::Disc> topLevelDiscs(const std::string& dir) {
    std::vector<arcadematch::Disc> out;
    DIR* d = ::opendir(dir.c_str());
    if (!d) return out;
    while (struct dirent* e = ::readdir(d)) {
        const std::string n = e->d_name;
        struct stat st;
        if (!endsWithNoCase(n, ".chd") || ::stat((dir + "/" + n).c_str(), &st) != 0 ||
            !S_ISREG(st.st_mode))
            continue;
        out.push_back({n.substr(0, n.size() - 4), arcadematch::chdSha1(dir + "/" + n)});
    }
    ::closedir(d);
    return out;
}

// AN ARCADE GAME'S EMULATOR, FROM ITS FILES (arcadematch.h): what its archive
// holds and the CHDs beside it, or the ID a converted Chihiro image carries.
// The press named one by the file's name; when the files name another, the
// job carries that one and the frame thread loads it behind the curtain
// (pumpLaunch). A set whose files fit none ends the job with the reason, which
// the game's page shows.
static bool pickArcade(LaunchJob& job, const std::string& fileName, const arcadematch::Answer& a,
                       const std::string& by) {
    if (a.verdict != arcadematch::Verdict::Plays) {
        std::fprintf(stderr, "[arcade] %s: %s\n", fileName.c_str(), a.why.c_str());
        job.message = a.why;
        job.stage = LaunchJob::Stage::Failed;
        return false;
    }
    job.arcadePicked = true;
    job.lightGunGame = a.gun;
    std::fprintf(stderr, "[arcade] %s: %s, by %s%s\n", fileName.c_str(), a.core, by.c_str(),
                 a.gun ? ", a light-gun game" : "");
    if (job.coreName != a.core) {
        job.coreName = a.core;
        job.corePath = job.corePath.substr(0, job.corePath.find_last_of('/') + 1) +
                       catalog::coreFileName(a.core);
        job.coreChanged = true;
    }
    return true;
}

// WHICH OF XENIA'S TWO BUILDS AN XBOX 360 GAME PLAYS IN, asked again of the
// file itself now it is on the disk (xex.h, #890): one RomM could not be asked
// about, or whose packed file only shows what it is once unpacked, was taken
// for an ordinary game. False when the job has ended: it needs a Kinect and
// none that works is here, or keys it has not got.
static bool pickKinect(LaunchJob& job) {
    uint64_t size = 0;
    cab::ReadFn read;
    cab::xex::Header h;
    if (!cab::xex::openFile(job.romPath, &size, &read) || !cab::xex::gameHeader(size, read, &h))
        return true;
    const std::string title = cab::xex::kinectTitle(h);
    bool known = false;
    if (cab::xex::rememberedKinectTitle(job.romId, &known) != title || !known)
        cab::xex::rememberKinectTitle(job.romId, title);
    const char* core = title.empty() ? "xenia" : "xenia-kinect";
    if (job.coreName != core) {
        std::fprintf(stderr, "[xbox360] %s plays on %s, by its own mark\n", job.title.c_str(), core);
        job.coreName = core;
    }
    if (title.empty() || !job.playWhenReady) return true;
    // THE TWO GAMES THAT CANNOT READ THEIR OWN DATA WITHOUT A FILE OF KEYS
    // (standalone.h, titleKeysBeside) say so before they start, as a PS3 game
    // with no licence does.
    const bool here = cab::kinect::here() == cab::kinect::Here::Ready;
    if (here && (!cab::standalone::wantsTitleKeys(title) ||
                 !cab::standalone::titleKeysBeside(job.romPath).empty()))
        return true;
    job.message = here ? "No keys for this game on the server" : "Needs a Kinect";
    job.stage = LaunchJob::Stage::Failed;
    return false;
}

// THE KINECT READY FOR THE GAME, the last thing before it starts: the light
// guns' software gone and the camera on, which App::followKinect asks for once
// it sees `wantsKinect`, set before everybody's saves are fetched so that it
// wakes meanwhile. At once or in a second or two when nothing was going on;
// longest when a Kinect was plugged in or a gun's software started in the
// seconds before (kinect.cpp, kBounceMs; gunaim.cpp, kSettingsWithinMs). False
// when the job has ended.
static bool waitForKinect(LaunchJob& job) {
    for (int i = 0; i < 450; ++i) {
        if (cancelled(job)) return false;
        if (cab::kinect::readyForGame()) return true;
        if (cab::kinect::here() != cab::kinect::Here::Ready) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    const bool gone = cab::kinect::here() != cab::kinect::Here::Ready;
    std::fprintf(stderr, "[kinect] %s: %s\n", job.title.c_str(),
                 gone ? "the Kinect was unplugged before it started"
                      : "the Kinect's camera did not come on");
    job.message = gone ? "Needs a Kinect" : "Couldn't start this game";
    job.stage = LaunchJob::Stage::Failed;
    return false;
}

// The end of every route: the saves fetched, then Ready, unless a cancel
// came during either.
//
// A 3DS FILE AZAHAR CANNOT PLAY ENDS HERE, with the reason, before the core
// is handed it (ncch.h): an encrypted dump or a .cia. The file stays, as for
// any launch that fails after its download.
//
// AN OPENBOR GAME'S ZIP asks room here for what AnyBOR will unpack in the
// save folder (#819), "Not enough space" when there is none.
//
// AN ARCADE GAME NOT YET PICKED BY ITS FILES is picked here, from the archive
// on the disk: one inside a folder game, which RomM does not open, or a loose
// one RomM listed nothing for. Its list is kept in the game's record, so a 7z
// is decompressed once (rememberArchive). A CONVERTED CHIHIRO IMAGE, which
// RomM lists nothing inside, by the ID its boot.id carries; one with none is
// no image at all.
//
// A HOME GAME THAT TAKES A LIGHT GUN is known here, by what the file it is
// handed holds (#575, lightgun_games.h), and a Genesis game that takes four
// players through an adapter (multitap.h, listed).
static void finish(LaunchJob& job, romm::Client& client, const storage::User& user) {
    if (cancelled(job)) return;
    if (!job.arcade) {
        job.homeGun = lightgun::homeGame(job.platformSlug, job.romPath, job.romId);
        job.lightGunGame = job.homeGun.listed();
        job.fourPlayerAdapter = multitap::listed(job.platformSlug, job.romPath);
    }
    if (job.arcade && !job.arcadePicked && endsWithNoCase(job.romPath, ".bin")) {
        const std::string file = baseName(job.romPath);
        const std::string id = arcadematch::chihiroId(job.romPath);
        if (id.empty()) {
            std::fprintf(stderr, "[arcade] %s: no boot.id, not a converted Chihiro image\n",
                         job.romPath.c_str());
            job.message = "Couldn't open this game's file";
            job.stage = LaunchJob::Stage::Failed;
            return;
        }
        if (!pickArcade(job, file, arcadematch::byImage(file, id), "its ID, " + id)) return;
    } else if (job.arcade && !job.arcadePicked) {
        const std::string file = baseName(job.romPath);
        struct stat st;
        const int64_t size = ::stat(job.romPath.c_str(), &st) == 0 ? st.st_size : 0;
        std::vector<romm::ArchiveMember> members = rememberedArchive(job.romId, file, size);
        if (members.empty()) {
            std::string err;
            if (!arcadematch::readMembers(job.romPath, &members, &err)) {
                std::fprintf(stderr, "[arcade] %s: %s\n", job.romPath.c_str(), err.c_str());
                job.message = "Couldn't open this game's file";
                job.stage = LaunchJob::Stage::Failed;
                return;
            }
            rememberArchive(job.romId, file, size, members);
        }
        const size_t slash = job.romPath.find_last_of('/');
        const std::vector<arcadematch::Disc> discs =
            topLevelDiscs(job.romPath.substr(0, slash == std::string::npos ? 0 : slash));
        if (!pickArcade(job, file,
                        arcadematch::byFiles(file, members, discs, job.platformSlug == "dc"),
                        "its " + std::to_string(members.size()) + " files and " +
                            std::to_string(discs.size()) + " discs"))
            return;
    }
    if (job.coreName == "azahar") {
        if (std::string why = ncch::refusal(job.romPath); !why.empty()) {
            job.message = std::move(why);
            job.stage = LaunchJob::Stage::Failed;
            return;
        }
    }
    // AN OPENBOR GAME'S ZIP IS UNPACKED BY ANYBOR, NOT HERE (#819): it opens
    // the zip itself (block_extract), so no route above asked room for what
    // comes out, and it writes the game out into its own cache in the save
    // folder (`AnyBOR-cache/`, emptied as each game loads and leaves), on the
    // console's own drive: up to 280 MB measured on the A9 (Final Fight and
    // Cadillacs). Asked here by the zip's own index, before AnyBOR starts. A
    // lone .pak is played where it is.
    if (job.coreName == "anybor" && romfile::sniffFile(job.romPath) == romfile::Kind::Zip) {
        const int64_t unpacked = romfile::unpackedSize(job.romPath, "", false);
        const int64_t need =
            unpacked + static_cast<int64_t>(static_cast<double>(unpacked) * cache::kOverheadFraction);
        if (need > 0 && !cache::makeRoom(storage::root(), need, job.romId)) {
            job.message = "Not enough space";
            job.stage = LaunchJob::Stage::Failed;
            return;
        }
    }
    if (job.platformSlug == "xbox360" && !pickKinect(job)) return;
    const bool kinectGame = job.coreName == "xenia-kinect" && job.playWhenReady;
    job.wantsKinect = kinectGame;
    fetchLaunchSaves(job, client, user);
    if (cancelled(job)) return;
    if (kinectGame && !waitForKinect(job)) return;
    job.stage = LaunchJob::Stage::Ready;
}

// What a Windows game's setup answered, said on the page: true when it is
// ready, else the job failed with the words for what is missing.
static bool windowsSetupSays(LaunchJob& job, const cab::standalone::WindowsSetup setup,
                             const std::string& gameId, const std::string& detail) {
    if (!detail.empty())
        std::fprintf(stderr, "[windows] setup for %s: %s\n", gameId.c_str(), detail.c_str());
    switch (setup) {
        case cab::standalone::WindowsSetup::Ready:
            return true;
        case cab::standalone::WindowsSetup::NoFiles:
            job.message = "No Windows files on the server";
            break;
        case cab::standalone::WindowsSetup::FilesMissing:
            job.message = "The Windows files on the server are out of date";
            break;
        case cab::standalone::WindowsSetup::Failed:
            job.message = "Couldn't set up Windows";
            break;
    }
    job.stage = LaunchJob::Stage::Failed;
    return false;
}

// A LINDBERGH GAME, A WINDOWS ARCADE GAME OR A PINBALL TABLE, FETCHED WHOLE
// (#620, #762, #812): its folder, subfolders and all (a Lindbergh game's hard
// drive, a Windows game's folder with its .windowsloader file, a table's
// folder), kept in RomM as that folder, or as a
// zip or 7z of it. Either way one file comes down, the zip RomM makes of a
// folder game or the archive it keeps, unpacked here in the folders it gives
// (romfile::prepareFile) and then deleted. Not file by file,
// as other folder games come: RomM lists every file of the folder, and Hummer
// Extreme's TeknoParrot copy holds 124,777, which made its entry from RomM
// 104 MB and 25 s on the write-test server (2026-11-26), against one zip of
// 3.04 GB in 116 s. Once it is all on the drive, a note in the folder says so
// with the size RomM gave the game, and a start with that note asks RomM
// nothing about the folder; one RomM gives a new size comes down again.
//
// What the emulator and the games write into the folder later (converted
// shaders, the games' own files) stays in it and goes when the cache evicts
// it (cache.h).
static constexpr const char* kWholeNote = ".cabinetos-whole";

// The whole folder on the drive, for an arcade kind or a pinball table (no
// kind). A GUN GAME OR A PANEL'S IS SAID FIRST, before any download, by the
// name RomM's list of its files gives (lindberghprograms.h), asked here when
// no read has asked yet; the folder on the disk confirms it after. A pinball
// table has no such list. False when the job has ended, Failed.
static bool wholeFolder(LaunchJob& job, romm::Client& client,
                        const std::optional<lindberghprograms::Kind> arcade, const int id,
                        const std::string& fsName, const std::string& entryPath,
                        const std::string& location, const int64_t expectedSize) {
    struct stat est;
    if (::lstat(entryPath.c_str(), &est) == 0 && !S_ISDIR(est.st_mode))
        storage::removeEntry(entryPath);
    storage::makeDirs(entryPath);
    if (arcade) {
        const lindberghprograms::Kind kind = *arcade;
        const bool windows = kind == lindberghprograms::Kind::Windows;
        std::string name, lerr;
        // Kept on the disk, else asked of RomM, so a game RomM listed nothing
        // inside earlier in this run starts once RomM has read it; else what
        // this run already knows.
        bool knownNow = lindberghprograms::kept(kind, id, expectedSize, &name);
        if (!knownNow && !romm::serverAway())
            knownNow = lindberghprograms::learn(client, kind, id, expectedSize, &name, &lerr);
        if (!knownNow) knownNow = lindberghprograms::known(kind, id, expectedSize, &name);
        if (knownNow) {
            // A TEKNOPARROT GAME is windowsarcadeloader's by its
            // .windowsloader file, else Linux Loader's (arcadematch.h).
            const bool linuxLoader = !windows || arcadematch::isLinuxLoaderName(name);
            const arcadematch::Answer a =
                windows ? arcadematch::byTeknoParrot(name) : arcadematch::byProgram(name);
            const std::string by =
                std::string(linuxLoader ? "its program, " : "its .windowsloader file, ") +
                (name.empty() ? "none" : name);
            if (!pickArcade(job, fsName, a, by)) return false;
            job.arcadePicked = false;
            // A WINDOWS GAME WHOSE WINDOWS SETUP IS NEITHER THERE NOR ABLE TO
            // BE BUILT says so now, before the game comes down: the firmware
            // step above has already fetched whatever file RomM has.
            if (!linuxLoader) {
                std::string detail;
                if (!windowsSetupSays(job, cab::standalone::windowsSetupReady(name, &detail),
                                      name, detail))
                    return false;
            }
        }
    }
    const std::string note = entryPath + "/" + kWholeNote;
    const std::vector<uint8_t> had = cab::readBytes(note);
    const std::string size = std::to_string(expectedSize);
    const bool whole = !had.empty() && std::string(had.begin(), had.end()) == size + "\n";
    if (whole) {
        std::fprintf(stderr, "[launch] already here whole, %s bytes on RomM\n", size.c_str());
    } else if (romm::serverAway() || expectedSize <= 0) {
        std::fprintf(stderr, "[launch] %s is not here whole and RomM cannot be asked\n",
                     entryPath.c_str());
        job.message = "Couldn't download this game";
        job.stage = LaunchJob::Stage::Failed;
        return false;
    } else {
        ::unlink(note.c_str());
        // WHAT AN UNPACKING THAT FAILED LEFT goes first, from a cache folder
        // that is not whole, so it never holds the room asked next, nor has
        // other games evicted for it (lindberghprograms.h, emptiesBeforeRoom).
        if (lindberghprograms::emptiesBeforeRoom(
                entryPath, storage::cacheDir(location), whole,
                cache::holdsSavesInPlay(entryPath),
                cab::standalone::gameFolderMounted(entryPath))) {
            const int64_t left = storage::treeBytes(entryPath);
            if (left > 0) {
                storage::removeEntry(entryPath);
                storage::makeDirs(entryPath);
                cab::syncDrive(location);
                std::fprintf(stderr, "[launch] emptied %s of %lld bytes an earlier try left\n",
                             entryPath.c_str(), static_cast<long long>(left));
            }
        }
        // ROOM FOR THE ZIP AND THE FOLDER AT ONCE, while it unpacks: what the
        // zip or 7z holds unpacked when RomM listed its members, which is far
        // more than the archive (Wangan Midnight Maximum Tune 6: 10.0 GB
        // zipped, 17.6 GB unpacked), else the download's own size again
        // (cache::roomToUnpack).
        const int64_t need = cache::roomToUnpack(
            expectedSize, arcade ? lindberghprograms::unpackedKept(*arcade, id, expectedSize) : 0);
        std::fprintf(stderr, "[launch] room for the download and its unpacking: %lld bytes\n",
                     static_cast<long long>(need));
        if (!cache::makeRoom(location, need, id)) {
            job.message = "Not enough space";
            job.stage = LaunchJob::Stage::Failed;
            return false;
        }
        if (cancelled(job)) return false;
        // The folder as RomM zips it, or the zip or 7z RomM keeps: one file
        // either way, unpacked by what it is (romfile.h).
        const std::string zip = entryPath + "/.cabinetos-download";
        std::string err;
        job.stage = LaunchJob::Stage::Downloading;
        if (bool noRoom = false; !client.fetchToFile(
                "/api/roms/" + std::to_string(id) + "/content/" + romm::encodeSegment(fsName), zip,
                [&job](int64_t got, int64_t total) {
                    job.got = got;
                    job.total = total;
                    return !job.cancel.load();
                },
                &err, &noRoom)) {
            std::fprintf(stderr, "[launch] download %s: %s\n", fsName.c_str(), err.c_str());
            ::unlink(zip.c_str());
            job.message = noRoom ? "Not enough space" : "Couldn't download this game";
            job.stage = LaunchJob::Stage::Failed;
            return false;
        }
        job.got = 0;
        job.total = 0;
        if (cancelled(job)) return false;
        // THE SECOND CHECK, by the archive's own index, as for one file: what
        // it unpacks to beside it, which RomM may not have listed (an archive
        // it gave up reading inside).
        const int64_t holds = romfile::unpackedSize(zip, "", false);
        const int64_t room =
            holds + static_cast<int64_t>(static_cast<double>(holds) * cache::kOverheadFraction);
        if (room > 0 && !cache::makeRoom(location, room, id)) {
            ::unlink(zip.c_str());
            job.message = "Not enough space";
            job.stage = LaunchJob::Stage::Failed;
            return false;
        }
        job.stage = LaunchJob::Stage::Unpacking;
        std::string primary;
        romfile::Kind unpackedAs = romfile::Kind::Plain;
        bool noRoom = false;
        bool unpacked = romfile::prepareFile(zip, entryPath, "", false, &primary,
                                             &unpackedAs, &err, job.cancel, &noRoom);
        // A FOLDER OF ONE FILE comes from RomM as that file, not zipped, and
        // is handed over as it is: kept under its own name from RomM's list,
        // never thrown away with the download (#812, John Wick Legend's one
        // `.vpx`, the A9 2026-12-08).
        if (unpacked && primary == zip) {
            std::vector<romm::RomFile> files;
            std::string ferr;
            const std::string name =
                client.fetchRomFiles(id, &files, &ferr) && files.size() == 1 &&
                        !files.front().fileName.empty() &&
                        files.front().fileName.find('/') == std::string::npos
                    ? files.front().fileName
                    : fsName;
            if (::rename(zip.c_str(), (entryPath + "/" + name).c_str()) != 0) {
                err = "cannot keep " + name + ": " + std::strerror(errno);
                unpacked = false;
            }
        }
        ::unlink(zip.c_str());
        // A PINBALL TABLE'S OWN MACHINE MEMORY IS SET ASIDE NOW, while its
        // folder is still as RomM sent it and before the note says it is
        // whole: a start clears the place it came in for the player's own
        // (standalone.h, keepTableMemory).
        if (unpacked && !arcade && !cab::standalone::keepTableMemory(entryPath, &err))
            unpacked = false;
        if (!unpacked) {
            std::fprintf(stderr, "[launch] unpack %s: %s\n", fsName.c_str(), err.c_str());
            job.message = noRoom ? "Not enough space" : "Couldn't open this game's file";
            job.stage = LaunchJob::Stage::Failed;
            return false;
        }
        // THE NOTE ONLY ONCE THE DRIVE HAS IT ALL, so a power cut before
        // that unpacks it again at the next start (unsettled.h).
        const std::string text = size + "\n";
        if (!cab::syncDrive(entryPath) ||
            !cab::writeBytes(note, std::vector<uint8_t>(text.begin(), text.end()))) {
            std::fprintf(stderr, "[launch] could not note %s as whole\n", entryPath.c_str());
        }
        std::fprintf(stderr, "[launch] fetched and unpacked %s whole\n", fsName.c_str());
    }
    return !cancelled(job);
}

// EVERY PROGRAM IN A FOLDER EXECUTABLE: a zip carries no such bit.
static void programsExecutable(const std::string& dir) {
    if (DIR* d = ::opendir(dir.c_str())) {
        while (struct dirent* e = ::readdir(d)) {
            const std::string p = dir + "/" + e->d_name;
            struct stat st;
            unsigned char magic[4] = {};
            FILE* f = e->d_name[0] == '.' ? nullptr : std::fopen(p.c_str(), "rb");
            if (!f) continue;
            const bool elf = std::fread(magic, 1, 4, f) == 4 && std::memcmp(magic, "\x7f" "ELF", 4) == 0;
            std::fclose(f);
            if (elf && ::stat(p.c_str(), &st) == 0 && S_ISREG(st.st_mode) && !(st.st_mode & S_IXUSR))
                ::chmod(p.c_str(), st.st_mode | S_IXUSR | S_IXGRP | S_IXOTH);
        }
        ::closedir(d);
    }
}

// A GAME LINUX LOADER PLAYS, in its whole folder on the disk (#620, #840):
// what the loader will start in it (arcadematch.h, linuxLoaderGame), a
// program then named to the loader (standalone_lindbergh.cpp, lindberghArgs). A Unity game is checked by its data
// folder's name, and handed as that folder, its game's folder being the one
// it is in; a program by its version, its code's fingerprint or its whole
// file's (linuxLoaderVersion). Every program beside either is made
// executable, and a Unity game's players too.
static void linuxLoaderFolder(LaunchJob& job, romm::Client& client,
                              const std::string& entryPath, const storage::User& user) {
    const std::string program = arcadematch::linuxLoaderGame(entryPath);
    const std::string dir = program.substr(0, program.find_last_of('/'));
    struct stat pst;
    if (!program.empty() && ::stat(program.c_str(), &pst) == 0 && S_ISDIR(pst.st_mode)) {
        if (!pickArcade(job, baseName(program), arcadematch::byProgram(baseName(program)),
                        "its Unity data folder, " + baseName(program)))
            return;
        programsExecutable(dir);
        programsExecutable(dir + "/unity");
        if (DIR* d = ::opendir((dir + "/unity").c_str())) {
            while (struct dirent* e = ::readdir(d))
                if (e->d_name[0] != '.') programsExecutable(dir + "/unity/" + e->d_name);
            ::closedir(d);
        }
        job.romPath = program;
        finish(job, client, user);
        return;
    }
    uint32_t crc = 0;
    bool byFile = false;
    if (program.empty() || !arcadematch::linuxLoaderVersion(program, &crc, &byFile)) {
        std::fprintf(stderr, "[arcade] %s: %s\n", entryPath.c_str(),
                     program.empty() ? "no program or Unity game Linux Loader starts"
                                     : "a version Linux Loader does not know");
        job.message = "Not supported";
        job.stage = LaunchJob::Stage::Failed;
        return;
    }
    char print[9];
    std::snprintf(print, sizeof print, "%08x", crc);
    if (!pickArcade(job, baseName(program), arcadematch::byFingerprint(crc),
                    std::string(byFile ? "its file's fingerprint, " : "its fingerprint, ") + print))
        return;
    // PHYSX AND FMOD, which only the library's owner can give (standalone.h,
    // linuxArcadeFiles): their file named on the page when there is none.
    if (std::string lacking; cab::standalone::linuxArcadeFiles(program, &lacking) ==
                             cab::standalone::LinuxFiles::NoFile) {
        std::fprintf(stderr, "[arcade] %s asks for %s: no linux-arcade-files.tar\n",
                     program.c_str(), lacking.c_str());
        job.message = "Needs linux-arcade-files.tar on the server";
        job.stage = LaunchJob::Stage::Failed;
        return;
    }
    programsExecutable(dir);
    job.romPath = program;
    finish(job, client, user);
}

// A LINDBERGH GAME (#620), its whole folder (wholeFolder), then what Linux
// Loader starts in it (linuxLoaderFolder).
static void lindberghFolder(LaunchJob& job, romm::Client& client, const int id,
                            const std::string& fsName, const std::string& entryPath,
                            const std::string& location, const int64_t expectedSize,
                            const storage::User& user) {
    if (wholeFolder(job, client, lindberghprograms::Kind::Lindbergh, id, fsName, entryPath,
                    location, expectedSize))
        linuxLoaderFolder(job, client, entryPath, user);
}

// A PINBALL TABLE (#812), its whole folder (wholeFolder): the table's one
// `.vpx` at the top of the folder or one folder down, which Visual Pinball X
// is handed. None, or more than one, is a game that cannot start, the files
// named in the log; nothing is guessed (#812, choice 11).
static void pinballFolder(LaunchJob& job, romm::Client& client, const int id,
                          const std::string& fsName, const std::string& entryPath,
                          const std::string& location, const int64_t expectedSize,
                          const storage::User& user) {
    if (!wholeFolder(job, client, std::nullopt, id, fsName, entryPath, location, expectedSize))
        return;
    const std::vector<std::string> tables = cab::standalone::vpxTables(entryPath);
    if (tables.size() != 1) {
        std::fprintf(stderr, "[pinball] %s: %zu table files, one is needed%s\n", entryPath.c_str(),
                     tables.size(), tables.empty() ? "" : ":");
        for (const std::string& t : tables) std::fprintf(stderr, "[pinball]   %s\n", t.c_str());
        job.message = "Couldn't start this game";
        job.stage = LaunchJob::Stage::Failed;
        return;
    }
    job.romPath = tables.front();
    finish(job, client, user);
}

// A TEKNOPARROT GAME (#762, #840), its whole folder (wholeFolder). A Windows
// arcade game is the `<gameid>.windowsloader` file at the top of the folder
// or one folder down (arcadematch::windowsLoaderFile), which
// windowsarcadeloader is handed, confirmed by its id against the loader's
// lists; a game with no such file is Linux Loader's, or none
// (linuxLoaderFolder). Then a Windows game's Windows
// setup is built, once, from the Windows files the firmware step brought
// down (standalone.h, windowsSetup), with words of its own on the page while
// it is.
static void windowsFolder(LaunchJob& job, romm::Client& client, const int id,
                          const std::string& fsName, const std::string& entryPath,
                          const std::string& location, const int64_t expectedSize,
                          const storage::User& user) {
    if (!wholeFolder(job, client, lindberghprograms::Kind::Windows, id, fsName, entryPath,
                     location, expectedSize))
        return;
    const std::string file = arcadematch::windowsLoaderFile(entryPath);
    if (file.empty()) {
        std::fprintf(stderr, "[arcade] %s: no .windowsloader file; asking Linux Loader\n",
                     entryPath.c_str());
        linuxLoaderFolder(job, client, entryPath, user);
        return;
    }
    const std::string gameId = arcadematch::windowsGameId(file);
    if (!pickArcade(job, baseName(file), arcadematch::byWindowsId(gameId),
                    "its .windowsloader file, " + gameId))
        return;
    job.romPath = file;
    // ROOM FOR THE WINDOWS SETUP, on the console's own storage where it is
    // built, asked as every fetch asks: other games out of the cache there
    // first, this one kept.
    const int64_t setupRoom = cab::standalone::windowsSetupRoom(gameId);
    if (setupRoom > 0 && !cache::makeRoom(storage::root(), setupRoom, id)) {
        std::fprintf(stderr, "[windows] no room for the setup: %lld bytes asked\n",
                     static_cast<long long>(setupRoom));
        job.message = "Not enough space";
        job.stage = LaunchJob::Stage::Failed;
        return;
    }
    job.stage = LaunchJob::Stage::SettingUpWindows;
    std::string detail;
    const cab::standalone::WindowsSetup setup =
        cab::standalone::windowsSetup(gameId, job.cancel, &detail);
    if (cancelled(job)) return;
    if (windowsSetupSays(job, setup, gameId, detail)) finish(job, client, user);
}

// A GAME'S FILE FETCHED CONVERTED (convert.h, #877), to `dest`, and noted in
// the game's record. `path` is the file's own content path; `more` is what the
// game's other files still to come weigh. False when the job has ended, Failed
// with its words or cancelled.
//
// THE ROOM IS ASKED WHEN RomM SAYS HOW BIG THE CONVERTED FILE IS, which it
// knows only once it has made it: a 0.6 GB CIA comes down as 1.07 GB. A
// Download is asked again whether it may be kept, at that size.
static bool fetchConverted(LaunchJob& job, romm::Client& client, const int id,
                           const std::string& path, const std::string& format,
                           const romm::ConvertedFile& from, const std::string& dest,
                           const std::string& location, const int64_t more) {
    job.converts = true;
    job.got = 0;
    job.total = 0;
    job.stage = LaunchJob::Stage::Converting;
    std::fprintf(stderr, "[convert] asking RomM for %s as %s\n", from.file.c_str(),
                 format.c_str());
    bool roomAsked = false;
    std::string noRoom, err;
    const std::string asked =
        path + (path.find('?') == std::string::npos ? "?" : "&") + "format=" + format;
    const convert::Fetched got = convert::fetch(
        client, asked, dest,
        [&](int64_t have, int64_t total) {
            if (total > 0 && !roomAsked) {
                roomAsked = true;
                const int64_t all = total + more;
                if (job.keepWhenReady)
                    if (const cache::KeepVerdict v = cache::mayKeep(location, id, all); !v.allowed)
                        noRoom = "Needs " + App::gigabytes(v.shortfallBytes) + " more space";
                if (noRoom.empty() &&
                    !cache::makeRoom(location,
                                     all + static_cast<int64_t>(static_cast<double>(all) *
                                                                cache::kOverheadFraction),
                                     id))
                    noRoom = "Not enough space";
                if (noRoom.empty()) job.stage = LaunchJob::Stage::Downloading;
            }
            if (total > 0 && noRoom.empty()) {
                job.got = have;
                job.total = total + more;
            }
            return !job.cancel.load() && noRoom.empty();
        },
        &err);
    if (got == convert::Fetched::Done) {
        struct stat st;
        const int64_t size = ::stat(dest.c_str(), &st) == 0 ? st.st_size : 0;
        convert::keep(id, {from.file, from.from, size});
        std::fprintf(stderr, "[convert] %s came as %s, %lld bytes from %lld\n", from.file.c_str(),
                     format.c_str(), static_cast<long long>(size),
                     static_cast<long long>(from.from));
        return true;
    }
    if (cancelled(job)) return false;
    std::fprintf(stderr, "[convert] %s as %s: %s\n", from.file.c_str(), format.c_str(),
                 noRoom.empty() ? err.c_str() : noRoom.c_str());
    job.message = !noRoom.empty()                          ? noRoom
                  : got == convert::Fetched::NoRoom        ? "Not enough space"
                  : got == convert::Fetched::Refused       ? convert::kCouldNotConvert
                                                           : "Couldn't download this game";
    job.stage = LaunchJob::Stage::Failed;
    return false;
}

// The copies are const, as the lambda's were.
// WHAT A FOLDER GAME STARTS, of its files `mine` (name, size) in `entry`: a
// disc's sheet (.cue, .gdi) over its tracks, then a file the emulator lists,
// then the largest. AN ARCADE GAME ITS FILES PICK FOR (`arcade`) STARTS ITS
// ZIP, never the largest file, which is its CHD: the archive named after the
// game first, then the first by name; or a Chihiro game's converted image,
// which is all of it. A Triforce game is a disc like any other. Empty
// when there is none. Known from RomM's list before a byte comes down, so the
// room asked first counts what it unpacks to (#767).
static std::string bootIn(const std::vector<std::pair<std::string, int64_t>>& mine,
                          const std::string& entry, const bool arcade, const std::string& fsName,
                          const std::string& validExts) {
    std::string boot;
    if (arcade) {
        std::string first;
        for (const auto& [n, size] : mine) {
            if (!endsWithNoCase(n, ".zip") && !endsWithNoCase(n, ".7z") &&
                !endsWithNoCase(n, ".bin"))
                continue;
            const std::string stem = n.substr(0, n.find_last_of('.'));
            if (strcasecmp(stem.c_str(), fsName.c_str()) == 0) boot = entry + "/" + n;
            if (first.empty() || n < first) first = n;
        }
        if (boot.empty() && !first.empty()) boot = entry + "/" + first;
        return boot;
    }
    int rank = -1;
    int64_t bootSize = -1;
    for (const auto& [n, size] : mine) {
        std::string ext = n.substr(n.find_last_of('.') == std::string::npos
                                       ? n.size() : n.find_last_of('.') + 1);
        for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        const bool sheet = ext == "cue" || ext == "gdi" || ext == "ccd" ||
                           ext == "toc" || ext == "mds";
        const int r = sheet && romfile::accepts(validExts, n) ? 2
                      : romfile::accepts(validExts, n)        ? 1
                                                               : 0;
        if (r > rank || (r == rank && size > bootSize)) {
            boot = entry + "/" + n;
            rank = r;
            bootSize = size;
        }
    }
    return boot;
}

void launchWorker(LaunchJob& job, romm::Client& client, const int id, const int platformId,
                  const std::string slug, const std::string fsSlug, const std::string fsName,
                  const cab::standalone::Emulator* const emu, const std::string entryPath,
                  const std::string location, const std::string validExts,
                  const bool blockExtract, const int64_t expectedSize, const bool multiFile,
                  const storage::User user) {
    // FIRMWARE FIRST, and EVERY file the platform lists rather than
    // whichever one this game looks like it needs. A core looks BIOS up by
    // name in the system directory and ignores what it does not want, so
    // extra files cost a little disk and a missing one costs the launch.
    // Cabinet's rule (docs/history/CABINET.md).
    //
    // Shared by every game on the platform and by every person on the
    // console, so it lives at the root in `bios/` rather than inside one
    // game's directory, and a file already present at the right size is not
    // fetched again.
    {
        job.stage = LaunchJob::Stage::Firmware;
        const std::string biosDir = storage::biosDir();
        storage::makeDirs(biosDir);
        std::vector<romm::Firmware> firmware;
        std::string ferr;
        // THIS PLATFORM'S OWN FILES, and only these, are candidates for
        // the aliasing below. `bios/` is shared by the whole console, so a
        // scan of it by size would reach across platforms — and it very
        // nearly did: the PlayStation BIOS is 524288 bytes, exactly the
        // size of Saturn's, and the first version of this picked between
        // them on alphabetical order. It happened to choose correctly and
        // that is not a property anyone should rely on.
        std::vector<std::string> platformFirmware;
        // NOT ASKED WHEN THE SERVER IS AWAY (#88): what an earlier
        // launch fetched is in bios/ and the core finds it there; asking
        // would only hold the launch for a timeout.
        const bool away = romm::serverAway();
        if (away) ferr = "the server is away; using what is in bios/";
        const bool listed = !away && client.fetchFirmware(platformId, &firmware, &ferr);
        // AN ORDINARY XBOX 360 GAME IS NOT GIVEN THE SYSTEM UPDATE, 116 MB
        // that only the Kinect build takes. One not read yet is.
        if (bool known = false; job.platformSlug == "xbox360" &&
                                cab::xex::rememberedKinectTitle(id, &known).empty() && known)
            firmware.erase(std::remove_if(firmware.begin(), firmware.end(),
                                          [](const romm::Firmware& f) {
                                              return cab::standalone::isSystemUpdate(f.fileName,
                                                                                     f.sizeBytes);
                                          }),
                           firmware.end());
        if (listed) {
            // ROOM FOR WHAT IS MISSING FIRST, asked as every fetch asks, on the
            // console's own drive where bios/ is: other games out of the cache
            // there, this one kept. Without it a full drive failed the fetch
            // with no word, and the game then said its files were not on the
            // server (cache::roomForMissing).
            std::vector<std::pair<int64_t, int64_t>> wantHave;
            for (const auto& f : firmware) {
                struct stat fst;
                const std::string fdest = biosDir + "/" + storage::safeSegment(f.fileName);
                wantHave.push_back({f.sizeBytes, ::stat(fdest.c_str(), &fst) == 0
                                                     ? static_cast<int64_t>(fst.st_size)
                                                     : -1});
            }
            const int64_t need = cache::roomForMissing(wantHave);
            if (need > 0 && !cache::makeRoom(storage::root(), need, id)) {
                std::fprintf(stderr, "[firmware] no room: %lld bytes asked\n",
                             static_cast<long long>(need));
                job.message = "Not enough space";
                job.stage = LaunchJob::Stage::Failed;
                return;
            }
            for (const auto& f : firmware) {
                if (job.cancel.load()) break;
                const std::string fdest = biosDir + "/" + storage::safeSegment(f.fileName);
                platformFirmware.push_back(fdest);
                struct stat fst;
                if (f.sizeBytes > 0 && ::stat(fdest.c_str(), &fst) == 0 &&
                    fst.st_size == f.sizeBytes) {
                    std::fprintf(stderr, "[firmware] %s already here\n",
                                 f.fileName.c_str());
                    continue;
                }
                const std::string fpath = "/api/firmware/" + std::to_string(f.id) +
                                          "/content/" + romm::encodeSegment(f.fileName);
                std::string derr;
                bool noRoom = false;
                if (client.fetchToFile(fpath, fdest,
                        [&job](int64_t got, int64_t total) {
                            job.got = got;
                            job.total = total;
                            return !job.cancel.load();
                        }, &derr, &noRoom)) {
                    std::fprintf(stderr, "[firmware] %s (%lld bytes)\n",
                                 f.fileName.c_str(),
                                 static_cast<long long>(f.sizeBytes));
                } else if (noRoom) {
                    std::fprintf(stderr, "[firmware] %s: %s\n", f.fileName.c_str(),
                                 derr.c_str());
                    job.message = "Not enough space";
                    job.stage = LaunchJob::Stage::Failed;
                    return;
                } else {
                    // Not fatal here. WHICH BIOS a core needs is the core's
                    // business and most platforms need none, so a refusal
                    // to launch is the honest place to find out.
                    std::fprintf(stderr, "[firmware] %s: %s\n",
                                 f.fileName.c_str(), derr.c_str());
                }
            }
        } else {
            std::fprintf(stderr, "[firmware] none listed: %s\n", ferr.c_str());
        }
        // FLYCAST READS A NAOMI OR ATOMISWAVE BOARD'S BIOS FROM `bios/dc/`
        // (naomi.zip, awbios.zip and the rest its catalogue names,
        // arcadematch::flycastBios), so an arcade folder's are linked there
        // too, whichever emulator this game turns out to need.
        if (job.arcade) {
            const std::string dc = biosDir + "/dc";
            for (const std::string& f : platformFirmware) {
                struct stat st;
                const std::string name = baseName(f);
                if (!arcadematch::flycastBios(name) || ::stat(f.c_str(), &st) != 0) continue;
                storage::makeDirs(dc);
                storage::pointAt(dc + "/" + name, "../" + name);
            }
        }

        // AND THEN UNDER THE NAME THE CORE WILL ACTUALLY OPEN.
        //
        // Downloading the file is only half of it. A core looks its BIOS
        // up by a fixed name and RomM serves it under whatever name
        // somebody chose, so the file can be sitting right there and the
        // core still say it has no BIOS — which is what stopped every
        // Saturn game on this console from starting. See
        // catalog::firmwareAliases for why the match is on SIZE and why
        // the copy goes under every name rather than the likeliest one.
        // Only from a list the server gave: offline, the copies an earlier
        // launch placed are already there.
        if (const catalog::FirmwareAliases fa = catalog::firmwareAliases(slug, fsSlug);
            fa.sizeBytes > 0 && listed) {
            // The source is whichever of THIS PLATFORM's firmware files
            // is exactly the right length — never just whatever in `bios/`
            // happens to match, which would reach into another platform's
            // BIOS of the same size. Checked on the disk rather than
            // against what RomM said, so a file already present from an
            // earlier launch counts and a failed download does not.
            std::string source;
            for (const std::string& cand : platformFirmware) {
                struct stat st;
                if (::lstat(cand.c_str(), &st) != 0 || !S_ISREG(st.st_mode)) continue;
                if (st.st_size != fa.sizeBytes) continue;
                if (source.empty() || cand < source) source = cand;
            }
            if (source.empty()) {
                // Not fatal, and not silent either: the core is about to
                // say the same thing less clearly.
                std::fprintf(stderr,
                             "[firmware] this platform lists no file of %lld bytes — "
                             "its core will not find a BIOS\n",
                             static_cast<long long>(fa.sizeBytes));
            } else {
                std::vector<std::string> targets;
                for (const char* n : fa.names) targets.push_back(biosDir + "/" + n);
                if (fa.subDir) {
                    const std::string sub = biosDir + "/" + fa.subDir;
                    storage::makeDirs(sub);
                    for (const char* n : fa.names) targets.push_back(sub + "/" + n);
                }
                const std::vector<uint8_t> bytes = cab::readBytes(source);
                for (const std::string& t : targets) {
                    if (t == source) continue;
                    struct stat st;
                    if (::stat(t.c_str(), &st) == 0 && st.st_size == fa.sizeBytes) continue;
                    if (bytes.empty() || !cab::writeBytes(t, bytes)) {
                        std::fprintf(stderr, "[firmware] could not place %s\n", t.c_str());
                        continue;
                    }
                    std::fprintf(stderr, "[firmware] %s also placed as %s\n",
                                 source.c_str(), t.c_str());
                }
            }
        }
        // A SYSTEM THAT CANNOT START WITHOUT ITS BIOS, AND NONE CAME (#90).
        // Only when the server ANSWERED: offline, the list is unknown and
        // whatever is already on the console may be enough. "None" means
        // no file this platform lists is on the disk after the fetch, or,
        // where the core wants a known size, none of that size.
        if (listed && catalog::needsBios(slug)) {
            const catalog::FirmwareAliases fa = catalog::firmwareAliases(slug, fsSlug);
            bool have = false;
            for (const std::string& cand : platformFirmware) {
                struct stat st;
                if (::stat(cand.c_str(), &st) != 0 || st.st_size <= 0) continue;
                if (fa.sizeBytes > 0 && st.st_size != fa.sizeBytes) continue;
                have = true;
            }
            job.biosMissing = !have;
            if (!have)
                std::fprintf(stderr, "[firmware] no BIOS for %s on the server\n",
                             slug.c_str());
        }
        job.got = 0;
        job.total = 0;
    }
    if (cancelled(job)) return;

    // A TRIFORCE GAME WITH NO SEGABOOT ENDS HERE (#618), before it comes
    // down, as a Chihiro board with none does: the Dolphin core starts the
    // game anyway, and the Mario Karts then stop at "CAMERA ERROR" for ever.
    // By the name and size the core opens, which the firmware step placed
    // (catalog::firmwareAliases), from the server or from an earlier start.
    if (slug == "triforce") {
        const catalog::FirmwareAliases fa = catalog::firmwareAliases(slug, fsSlug);
        const std::string boot = storage::biosDir() + "/" + fa.names.front();
        struct stat st;
        if (::stat(boot.c_str(), &st) != 0 || st.st_size != fa.sizeBytes) {
            std::fprintf(stderr, "[firmware] no %s of %lld bytes in bios/\n", fa.names.front(),
                         static_cast<long long>(fa.sizeBytes));
            job.message = job.biosMissing.load() ? "No " + job.systemName + " BIOS on the server"
                                                 : std::string("Couldn't start this game");
            job.stage = LaunchJob::Stage::Failed;
            return;
        }
    }

    // A GAME ON SEVERAL DISCS (#162): every disc fetched by its file id,
    // not as the zip RomM makes of the folder (which carries manuals,
    // soundtracks and DLC, and a list that may name them), into the
    // game's one folder, with one list the console writes. Only on the
    // systems disc.h takes, and only when the folder holds two discs or
    // more: one disc and its tracks is the ordinary path below.
    if (!emu && disc::handles(slug)) {
        std::vector<romm::RomFile> files;
        std::string lerr;
        if (romm::serverAway()) lerr = "the server is away";
        const bool listed =
            !romm::serverAway() && client.fetchRomFiles(id, &files, &lerr);
        std::vector<disc::Disc> discs;
        std::vector<std::pair<romm::RomFile, std::string>> fetch;
        int64_t fetchBytes = 0;
        if (listed) {
            const disc::Plan plan = disc::plan(files);
            if (plan.discNames.size() >= 2) {
                std::vector<std::string> names, listedNames;
                for (const std::string& n : plan.discNames)
                    names.push_back(storage::safeSegment(n));
                // THE LIBRARY'S OWN LIST, read for the order and nothing
                // else: it is never handed to a core.
                if (plan.listFileId) {
                    romm::RomFile lf;
                    lf.id = plan.listFileId;
                    lf.fileName = plan.listFileName;
                    const std::vector<uint8_t> b =
                        client.fetchBytes(romm::Client::romFilePath(id, lf));
                    for (std::string l : disc::readList(std::string(b.begin(), b.end()))) {
                        if (const size_t sl = l.find_last_of("/\\"); sl != std::string::npos)
                            l.erase(0, sl + 1);
                        listedNames.push_back(storage::safeSegment(l));
                    }
                }
                discs = disc::fromNames(names, listedNames);
                // EVERY DISC THERE AT ITS SIZE, each checked on its own,
                // so one missing or cut short is the only one fetched.
                for (const romm::RomFile& f : plan.fetch) {
                    const std::string d = entryPath + "/" + storage::safeSegment(f.fileName);
                    struct stat st;
                    if (::stat(d.c_str(), &st) == 0 && st.st_size == f.sizeBytes) continue;
                    fetch.emplace_back(f, d);
                    fetchBytes += f.sizeBytes;
                }
            }
        } else {
            // NO SERVER: the discs as this console last wrote them, and
            // every one of them must be here.
            discs = disc::readRecord(entryPath);
            if (discs.size() < 2) discs.clear();
            if (discs.empty() && multiFile) {
                // Or, with no record, as the folder holds them (disc::inFolder).
                // Never a loose disc, a game of its own whatever its name says,
                // which is a folder here too once its archive is unpacked.
                std::vector<std::pair<std::string, int64_t>> here;
                for (const cab::DirEntry& e : cab::listTree(entryPath))
                    if (e.relPath.find('/') == std::string::npos)
                        here.emplace_back(e.relPath, e.size);
                const disc::Folder folder = disc::inFolder(here, expectedSize);
                if (!folder.whole) {
                    std::fprintf(stderr, "[disc] not every disc is in %s and the server cannot "
                                         "be asked: %s\n", entryPath.c_str(), lerr.c_str());
                    job.message = "Couldn't download this game";
                    job.stage = LaunchJob::Stage::Failed;
                    return;
                }
                discs = folder.discs;
            }
            for (const disc::Disc& d : discs) {
                if (storage::exists(entryPath + "/" + d.file)) continue;
                std::fprintf(stderr, "[disc] %s is not here and the server cannot be asked: %s\n",
                             d.file.c_str(), lerr.c_str());
                job.message = "Couldn't download this game";
                job.stage = LaunchJob::Stage::Failed;
                return;
            }
            if (!discs.empty())
                std::fprintf(stderr, "[disc] no server (%s): the %zu discs as last written\n",
                             lerr.c_str(), discs.size());
        }
        if (!discs.empty()) {
            // ONE FOLDER. A one-file entry left by a download from before
            // this (the folder as RomM's zip) goes; the folder replaces it.
            struct stat est;
            if (::lstat(entryPath.c_str(), &est) == 0 && !S_ISDIR(est.st_mode))
                storage::removeEntry(entryPath);
            storage::makeDirs(entryPath);
            if (cancelled(job)) return;
            const int64_t need =
                fetchBytes +
                static_cast<int64_t>(static_cast<double>(fetchBytes) * cache::kOverheadFraction);
            if (need > 0 && !cache::makeRoom(location, need, id)) {
                job.message = "Not enough space";
                job.stage = LaunchJob::Stage::Failed;
                return;
            }
            job.stage = LaunchJob::Stage::Downloading;
            int64_t done = 0;
            for (const auto& [f, d] : fetch) {
                std::string derr;
                const int64_t before = done;
                if (bool noRoom = false;
                    !client.fetchToFile(romm::Client::romFilePath(id, f), d,
                        [&job, before, fetchBytes](int64_t got, int64_t) {
                            job.got = before + got;
                            job.total = fetchBytes;
                            return !job.cancel.load();
                        }, &derr, &noRoom)) {
                    std::fprintf(stderr, "[launch] download %s: %s\n", f.fileName.c_str(),
                                 derr.c_str());
                    job.message = noRoom ? "Not enough space" : "Couldn't download this game";
                    job.stage = LaunchJob::Stage::Failed;
                    return;
                }
                done += f.sizeBytes;
                std::fprintf(stderr, "[disc] fetched %s (%lld bytes)\n", f.fileName.c_str(),
                             static_cast<long long>(f.sizeBytes));
            }
            if (fetch.empty())
                std::fprintf(stderr, "[launch] already downloaded, %zu discs\n", discs.size());
            const std::string list = entryPath + "/" + disc::listFileName(fsName);
            const std::string text = disc::listText(discs);
            if (!disc::writeRecord(entryPath, discs) ||
                !cab::writeBytes(list, std::vector<uint8_t>(text.begin(), text.end()))) {
                std::fprintf(stderr, "[disc] could not write the list in %s\n",
                             entryPath.c_str());
                job.message = "Couldn't download this game";
                job.stage = LaunchJob::Stage::Failed;
                return;
            }
            for (const disc::Disc& d : discs)
                std::fprintf(stderr, "[disc] %s: %s\n", d.label.c_str(), d.file.c_str());
            job.discs = discs;
            job.romPath = list;
            job.got = 0;
            job.total = 0;
            finish(job, client, user);
            return;
        }
    }

    // A GAME THAT IS INSTALLED BEFORE IT RUNS (a PS3 PKG or a Vita zip; the
    // row's `installs`). Its folder is fetched FILE BY FILE rather than as the
    // zip RomM makes of a folder, because the zip route would hold the
    // zip, the PKG out of it and the installed game at once: three times
    // a 20 GB game. This way it is twice, and only while the install
    // runs; the PKG is deleted once the game it became is in place
    // (measured: the installed game is the PKG's size, open question
    // 19). The folder is never collapsed to one file, because the
    // emulator keeps its compile cache in it, so removing the game
    // removes both.
    // The game's own files, the top of the folder (disc::plan), and for a PS3
    // game its updates and DLC too, into `update/` and `dlc/` (updates.h,
    // #181); anything else beside it stays on the server. An unlock key is
    // one of the game's own.
    if (emu && emu->installs) {
        storage::makeDirs(entryPath);
        std::vector<romm::RomFile> files;
        std::string lerr;
        if (romm::serverAway()) lerr = "the server is away";
        const bool listed =
            !romm::serverAway() && client.fetchRomFiles(id, &files, &lerr);
        if (!listed) {
            // OFFLINE, OR THE SERVER SAID NOTHING: a game already installed
            // here still plays, which is all the list was for.
            std::fprintf(stderr, "[launch] files of %d: %s\n", id, lerr.c_str());
            if (cab::standalone::bootPath(entryPath).empty()) {
                job.message = "Couldn't download this game";
                job.stage = LaunchJob::Stage::Failed;
                return;
            }
        }
        const disc::Plan plan = disc::plan(files);
        removeNotTheGame(entryPath, files, plan.fetch);
        const std::vector<romm::RomFile> extras = updates::of(files, job.platformSlug);
        if (listed) {
            cab::standalone::reinstallIfGone(*emu, entryPath, updates::noteLines(extras));
            updates::dropGone(entryPath, extras);
        } else if (updates::handles(job.platformSlug)) {
            updates::say(entryPath, "", "played offline: the updates and DLC installed before, "
                                        "unchecked against the server");
        }
        std::vector<std::pair<const romm::RomFile*, std::string>> wanted;   // file, name here
        for (const romm::RomFile& f : plan.fetch)
            wanted.emplace_back(&f, storage::safeSegment(f.fileName));
        for (const romm::RomFile& f : extras) {
            wanted.emplace_back(&f, updates::place(f));
            storage::makeDirs(entryPath + "/" + f.category);
        }
        // What is missing, and what the install will need on top: each
        // file not yet installed may cost its size again while it goes
        // in. Counted for every large file rather than by a `.pkg` name,
        // which a PKG does not always have (standalone_rpcs3.cpp, isPkg).
        std::vector<std::pair<const romm::RomFile*, std::string>> fetch;
        int64_t fetchBytes = 0, installBytes = 0;
        for (const auto& [fp, name] : wanted) {
            const romm::RomFile& f = *fp;
            if (cab::standalone::installedFile(*emu, entryPath, name, f.sizeBytes)) continue;
            const bool iso = name.size() > 4 &&
                             strcasecmp(name.c_str() + name.size() - 4, ".iso") == 0;
            if (!iso) installBytes += f.sizeBytes;
            struct stat st;
            const std::string d = entryPath + "/" + name;
            if (::stat(d.c_str(), &st) == 0 && st.st_size == f.sizeBytes) continue;
            fetch.emplace_back(&f, d);
            fetchBytes += f.sizeBytes;
        }
        if (cancelled(job)) return;
        const int64_t need =
            fetchBytes + installBytes +
            static_cast<int64_t>(static_cast<double>(fetchBytes + installBytes) *
                                 cache::kOverheadFraction);
        if (need > 0 && !cache::makeRoom(location, need, id)) {
            job.message = "Not enough space";
            job.stage = LaunchJob::Stage::Failed;
            return;
        }
        job.stage = LaunchJob::Stage::Downloading;
        int64_t done = 0;
        for (const auto& [f, d] : fetch) {
            std::string derr;
            const int64_t before = done;
            if (bool noRoom = false;
                !client.fetchToFile(romm::Client::romFilePath(id, *f), d,
                    [&job, before, fetchBytes](int64_t got, int64_t) {
                        job.got = before + got;
                        job.total = fetchBytes;
                        return !job.cancel.load();
                    }, &derr, &noRoom)) {
                std::fprintf(stderr, "[launch] download %s: %s\n", f->fileName.c_str(),
                             derr.c_str());
                job.message = noRoom ? "Not enough space" : "Couldn't download this game";
                job.stage = LaunchJob::Stage::Failed;
                return;
            }
            done += f->sizeBytes;
        }
        job.got = 0;
        job.total = 0;
        if (cancelled(job)) return;
        // AND WHAT THE INSTALL WRITES THAT ONLY THE FILES CAN SAY, asked once
        // they are down and before it starts (#768): an Xbox full disc dump
        // cut to its game partition, a second copy of nearly its size while
        // it is cut (standalone::installRoom). A cut that failed leaves the
        // dump as it came, so the next start asks again.
        const int64_t installRoom = cab::standalone::installRoom(*emu, entryPath);
        const int64_t installNeed =
            installRoom +
            static_cast<int64_t>(static_cast<double>(installRoom) * cache::kOverheadFraction);
        if (installNeed > 0 && !cache::makeRoom(location, installNeed, id)) {
            std::fprintf(stderr, "[launch] no room to install: %lld bytes asked\n",
                         static_cast<long long>(installNeed));
            job.message = "Not enough space";
            job.stage = LaunchJob::Stage::Failed;
            return;
        }
        job.stage = LaunchJob::Stage::Installing;
        std::string rom, why;
        if (!cab::standalone::installGame(*emu, entryPath, job.cancel, &rom, &why)) {
            job.message = why;
            job.stage = LaunchJob::Stage::Failed;
            return;
        }
        job.romPath = rom;
        finish(job, client, user);
        return;
    }

    // A LINDBERGH GAME (Linux Loader's), its whole folder (lindberghFolder).
    if (emu && std::strcmp(emu->core, "linuxloader") == 0 &&
        !arcadematch::isWindowsSlug(job.platformSlug)) {
        lindberghFolder(job, client, id, fsName, entryPath, location, expectedSize, user);
        return;
    }
    // A TEKNOPARROT GAME (windowsarcadeloader's or Linux Loader's), its whole
    // folder too (windowsFolder).
    if (emu && (std::strcmp(emu->core, "windowsarcadeloader") == 0 ||
                std::strcmp(emu->core, "linuxloader") == 0)) {
        windowsFolder(job, client, id, fsName, entryPath, location, expectedSize, user);
        return;
    }
    // A PINBALL TABLE (Visual Pinball X's), its whole folder too (pinballFolder).
    if (emu && std::strcmp(emu->core, "vpinball") == 0) {
        pinballFolder(job, client, id, fsName, entryPath, location, expectedSize, user);
        return;
    }

    // A GAME KEPT AS A FOLDER, FETCHED FILE BY FILE: several files, or one
    // game file with media beside it or alone (romm_types.h, multiFile).
    // RomM serves such a folder as a zip it makes, a little larger than
    // the game's `fs_size_bytes` (Star Ocean: 7,832,230,048 against
    // 7,832,229,235), so the size check below never matched and the whole
    // game was fetched again at every launch: a player's Switch game with
    // `update/` and `dlc/` folders, 2026-10-12. The zip was also kept
    // beside what came out of it, and its subfolders flattened, so an
    // update could be what booted. Now each of the game's own files is
    // fetched by its id and checked by its own size, as games on several
    // discs and PS3 games already are. The game's files, the top of the
    // folder (disc::plan), and a Switch or Xbox 360 game's `update/` and
    // `dlc/` (below, #181); `manual/` and the rest stay on the server.
    if (multiFile) {
        std::vector<romm::RomFile> files;
        std::string lerr;
        if (romm::serverAway()) lerr = "the server is away";
        const bool listed =
            !romm::serverAway() && client.fetchRomFiles(id, &files, &lerr);
        // A GAME THAT WAS ONE FILE AND IS NOW A FOLDER: somebody added an
        // `update/` beside it on the server after it was downloaded, or it
        // was one file in a folder, downloaded before such a game counted
        // as a folder (#416). Its entry here is still that one file.
        // Offline it still plays as it is; online the file moves into the
        // game's new folder under the name of the game file its size
        // matches, rather than coming down again, and the folder takes the
        // name a new download would (storage::entryName), which the entry's
        // own name, cut at its last dot, was not when that name had no
        // ending: `.00)` from "(v2.00)".
        std::string entry = entryPath;
        struct stat est;
        if (::lstat(entry.c_str(), &est) == 0 && S_ISREG(est.st_mode)) {
            if (!listed) {
                std::fprintf(stderr, "[launch] files of %d: %s; playing the one file "
                                     "here\n", id, lerr.c_str());
                job.romPath = entry;
                finish(job, client, user);
                return;
            }
            const size_t slash = entry.find_last_of('/');
            const std::string folder =
                entry.substr(0, slash == std::string::npos ? 0 : slash + 1) +
                storage::entryName(id, job.title);
            std::string as;
            for (const romm::RomFile& f : disc::plan(files).fetch) {
                if (f.sizeBytes == est.st_size) { as = storage::safeSegment(f.fileName); break; }
                // Or the copy RomM converted of it (convert.h).
                const std::string format = convert::formatFor(slug, f.fileName);
                if (format.empty() ||
                    !convert::isHere(entry, convert::kept(id, f.fileName), f.sizeBytes))
                    continue;
                as = storage::safeSegment(convert::nameAs(f.fileName, format));
                break;
            }
            // An entry collapsed from a name with no ending already has the
            // folder's name, so the file steps aside first.
            std::string from = entry;
            if (folder == entry && ::rename(entry.c_str(), (entry + ".moving").c_str()) == 0)
                from = entry + ".moving";
            storage::makeDirs(folder);
            if (!as.empty() && ::rename(from.c_str(), (folder + "/" + as).c_str()) == 0)
                std::fprintf(stderr, "[launch] %s is a folder on the server now; moved "
                                     "into %s\n", entry.c_str(), folder.c_str());
            else if (::unlink(from.c_str()) == 0)
                std::fprintf(stderr, "[launch] %s is a folder on the server now and "
                                     "matches none of its files; removed\n", entry.c_str());
            entry = folder;
            job.entryPath = folder;
        }
        storage::makeDirs(entry);
        std::vector<std::pair<std::string, int64_t>> mine;   // on the disk, size
        std::string online;   // what starts, picked from RomM's list (bootIn)
        if (listed) {
            const disc::Plan plan = disc::plan(files);
            std::vector<std::pair<const romm::RomFile*, std::string>> fetch;
            int64_t fetchBytes = 0;
            // THE FILE RomM CONVERTS (convert.h, #877), when the emulator opens
            // none of the game's files as they are. The others on the list
            // stay on the server, since nothing here opens them. One that
            // cannot be converted ends the job before anything comes down.
            const romm::RomFile* convertedOf = convert::pick(plan.fetch, slug, validExts);
            std::string convertedTo;
            if (convertedOf) {
                const std::string format = convert::formatFor(slug, convertedOf->fileName);
                const std::string name =
                    storage::safeSegment(convert::nameAs(convertedOf->fileName, format));
                const romm::ConvertedFile was = convert::kept(id, convertedOf->fileName);
                const bool here =
                    convert::isHere(entry + "/" + name, was, convertedOf->sizeBytes);
                if (!here) {
                    convertedTo = entry + "/" + name;
                    if (const char* why = convert::refusal(slug, convertedOf->fileName)) {
                        std::fprintf(stderr, "[convert] %s: %s\n",
                                     convertedOf->fileName.c_str(), why);
                        job.message = why;
                        job.stage = LaunchJob::Stage::Failed;
                        return;
                    }
                }
                mine.emplace_back(name, here ? was.size : convertedOf->sizeBytes);
            } else if (plan.fetch.size() == 1) {
                if (const char* why = convert::refusal(slug, plan.fetch[0].fileName)) {
                    std::fprintf(stderr, "[convert] %s: %s\n",
                                 plan.fetch[0].fileName.c_str(), why);
                    job.message = why;
                    job.stage = LaunchJob::Stage::Failed;
                    return;
                }
            }
            for (const romm::RomFile& f : plan.fetch) {
                if (convertedOf && !convert::formatFor(slug, f.fileName).empty()) continue;
                const std::string name = storage::safeSegment(f.fileName);
                mine.emplace_back(name, f.sizeBytes);
                const std::string d = entry + "/" + name;
                struct stat st;
                if (::stat(d.c_str(), &st) == 0 && st.st_size == f.sizeBytes) continue;
                fetch.emplace_back(&f, d);
                fetchBytes += f.sizeBytes;
            }
            // A Switch or Xbox 360 game's updates and DLC, into `update/` and
            // `dlc/`, where its emulator is pointed at them (updates.h,
            // #181); one the server no longer lists goes.
            const std::vector<romm::RomFile> extras = updates::of(files, job.platformSlug);
            updates::dropGone(entry, extras);
            for (const romm::RomFile& f : extras) {
                storage::makeDirs(entry + "/" + f.category);
                const std::string d = entry + "/" + updates::place(f);
                struct stat st;
                if (::stat(d.c_str(), &st) == 0 && st.st_size == f.sizeBytes) continue;
                fetch.emplace_back(&f, d);
                fetchBytes += f.sizeBytes;
            }
            if (cancelled(job)) return;
            // ROOM FOR THE FILES AND FOR WHAT THE ONE THAT STARTS UNPACKS TO,
            // at once (#767): a zip or 7z the core does not open itself. RomM
            // lists nothing inside an archive in a folder, so what it holds
            // is taken as its own size again (cache::roomToUnpack), and asked
            // once more by its own index once it is down, below.
            online = bootIn(mine, entry, job.arcade && !job.arcadePicked, fsName, validExts);
            int64_t unpacks = 0;
            for (const auto& [n, size] : mine) {
                std::string here;
                if (!online.empty() && entry + "/" + n == online &&
                    romfile::unpacksByName(n, validExts, blockExtract) &&
                    !romfile::alreadyUnpacked(online, entry, validExts, blockExtract, &here))
                    unpacks = size;
            }
            const int64_t need =
                unpacks > 0 ? cache::roomToUnpack(fetchBytes, unpacks)
                            : fetchBytes + static_cast<int64_t>(static_cast<double>(fetchBytes) *
                                                                cache::kOverheadFraction);
            std::fprintf(stderr, "[launch] room for %zu files and their unpacking: %lld bytes\n",
                         fetch.size(), static_cast<long long>(need));
            if (need > 0 && !cache::makeRoom(location, need, id)) {
                job.message = "Not enough space";
                job.stage = LaunchJob::Stage::Failed;
                return;
            }
            int64_t done = 0;
            if (!convertedTo.empty()) {
                if (!fetchConverted(job, client, id, romm::Client::romFilePath(id, *convertedOf),
                                    convert::formatFor(slug, convertedOf->fileName),
                                    {convertedOf->fileName, convertedOf->sizeBytes, 0},
                                    convertedTo, location, fetchBytes))
                    return;
                struct stat st;
                done = ::stat(convertedTo.c_str(), &st) == 0 ? st.st_size : 0;
                fetchBytes += done;
            }
            // The file it came from, down before the console asked for it
            // converted: nothing here opens it.
            if (convertedOf &&
                ::unlink((entry + "/" + storage::safeSegment(convertedOf->fileName)).c_str()) == 0)
                std::fprintf(stderr, "[convert] removed %s, which nothing here opens\n",
                             convertedOf->fileName.c_str());
            for (const auto& [f, d] : fetch) {
                std::string derr;
                const int64_t before = done;
                if (bool noRoom = false;
                    !client.fetchToFile(romm::Client::romFilePath(id, *f), d,
                        [&job, before, fetchBytes](int64_t got, int64_t) {
                            job.got = before + got;
                            job.total = fetchBytes;
                            return !job.cancel.load();
                        }, &derr, &noRoom)) {
                    std::fprintf(stderr, "[launch] download %s: %s\n",
                                 f->fileName.c_str(), derr.c_str());
                    job.message = noRoom ? "Not enough space" : "Couldn't download this game";
                    job.stage = LaunchJob::Stage::Failed;
                    return;
                }
                done += f->sizeBytes;
            }
            job.got = 0;
            job.total = 0;
            if (fetch.empty() && convertedTo.empty())
                std::fprintf(stderr, "[launch] already downloaded, %zu files\n", mine.size());
            else
                std::fprintf(stderr, "[launch] fetched %zu of the game's %zu files\n",
                             fetch.size() + (convertedTo.empty() ? 0 : 1), mine.size());
            // THE ZIP THE OLD ROUTE KEPT, named after the folder, once
            // every file it held is here on its own. Only a zip.
            const std::string old = entry + "/" + storage::safeSegment(fsName);
            bool ours = false;
            for (const auto& m : mine) ours = ours || m.first == storage::safeSegment(fsName);
            if (!ours && romfile::sniffFile(old) == romfile::Kind::Zip &&
                ::unlink(old.c_str()) == 0)
                std::fprintf(stderr, "[launch] removed %s, the folder's zip from before\n",
                             old.c_str());
            // And what came out of it that is not the game: the zip route
            // unpacked `update/`, `dlc/` and the rest flat into the folder.
            removeNotTheGame(entry, files, plan.fetch);
        } else {
            // OFFLINE, OR THE SERVER SAID NOTHING: the files already here.
            std::fprintf(stderr, "[launch] files of %d: %s\n", id, lerr.c_str());
            if (updates::handles(job.platformSlug))
                updates::say(entry, "", "played offline: the updates and DLC downloaded before, "
                                        "unchecked against the server");
            if (DIR* dir = ::opendir(entry.c_str())) {
                while (struct dirent* e = ::readdir(dir)) {
                    const std::string n = e->d_name;
                    if (n[0] == '.' || (n.size() > 5 && n.compare(n.size() - 5, 5, ".part") == 0))
                        continue;
                    struct stat st;
                    const std::string d = entry + "/" + n;
                    if (::stat(d.c_str(), &st) == 0 && S_ISREG(st.st_mode))
                        mine.emplace_back(n, st.st_size);
                }
                ::closedir(dir);
            }
        }
        // WHAT TO START (bootIn), and an arcade game's CHDs where MAME and
        // Flycast look, `<game>/<set>/`, linked to the copies at the top,
        // which are what the cache keeps and counts.
        const std::string boot =
            online.empty() ? bootIn(mine, entry, job.arcade && !job.arcadePicked, fsName,
                                   validExts)
                           : online;
        if (job.arcade && !boot.empty()) {
            const std::string set = baseName(boot).substr(0, baseName(boot).find_last_of('.'));
            for (const auto& [n, size] : mine) {
                if (!endsWithNoCase(n, ".chd")) continue;
                storage::makeDirs(entry + "/" + set);
                storage::pointAt(entry + "/" + set + "/" + n, "../" + n);
            }
        }
        if (boot.empty()) {
            job.message = "Couldn't download this game";
            job.stage = LaunchJob::Stage::Failed;
            return;
        }
        std::string primary, err;
        romfile::Kind kind = romfile::Kind::Plain;
        if (cancelled(job)) return;
        job.stage = LaunchJob::Stage::Unpacking;
        // A boot file that is an archive an earlier start unpacked is not
        // unpacked again (#530), as for a game of one file below. One that
        // is to be unpacked asks for what its own index says it holds, as a
        // game of one file does (#767): an unpacking cut short, which never
        // counts as unpacked, asks again at the next start.
        const auto noRoomToUnpack = [&]() {
            const int64_t holds = romfile::unpackedSize(boot, validExts, blockExtract);
            const int64_t room =
                holds + static_cast<int64_t>(static_cast<double>(holds) * cache::kOverheadFraction);
            if (room <= 0 || cache::makeRoom(location, room, id)) return false;
            std::fprintf(stderr, "[launch] no room to unpack %s: %lld bytes asked\n",
                         boot.c_str(), static_cast<long long>(room));
            return true;
        };
        if (romfile::alreadyUnpacked(boot, entry, validExts, blockExtract, &primary)) {
            std::fprintf(stderr, "[launch] already unpacked\n");
        } else if (noRoomToUnpack()) {
            job.message = "Not enough space";
            job.stage = LaunchJob::Stage::Failed;
            return;
        } else if (bool noRoom = false;
                   !romfile::prepareFile(boot, entry, validExts, blockExtract, &primary, &kind,
                                         &err, job.cancel, &noRoom)) {
            std::fprintf(stderr, "[launch] file: %s\n", err.c_str());
            job.message = noRoom ? "Not enough space" : "Couldn't open this game's file";
            job.stage = LaunchJob::Stage::Failed;
            return;
        }
        job.romPath = primary;
        finish(job, client, user);
        return;
    }

    // AN ARCADE ZIP IS CHECKED BEFORE IT COMES DOWN (arcadematch.h): RomM
    // lists what a loose zip or 7z holds, and the game's record keeps that
    // list for a launch with no server, so a set whose files fit no emulator
    // says so before any download. With neither, finish reads the archive.
    // Not a game its folder already picked for (arcadematch::playsByFolder).
    if (job.arcade && !job.arcadePicked) {
        std::vector<romm::ArchiveMember> members;
        std::vector<romm::RomFile> files;
        std::string lerr;
        if (!romm::serverAway() && client.fetchRomFiles(id, &files, &lerr) &&
            files.size() == 1 && !files[0].members.empty()) {
            members = files[0].members;
            rememberArchive(id, fsName, expectedSize, members);
        } else {
            members = rememberedArchive(id, fsName, expectedSize);
        }
        if (!members.empty() &&
            !pickArcade(job, fsName,
                        arcadematch::byFiles(fsName, members, {}, job.platformSlug == "dc"),
                        "its " + std::to_string(members.size()) + " files"))
            return;
    }

    // A GAME IS ONE ENTRY, AND THE ENTRY IS A FILE WHEN THE GAME IS ONE
    // FILE. `cache/Sony Playstation/321 - Crash Bandicoot.chd` is what 18
    // asked for and what somebody browsing over SFTP wants to find. An
    // archive that unpacks into a .cue and its .bin cannot be one file, so
    // it becomes a directory of the same name — and because the two are
    // renamed identically, keeping and releasing do not care which it is.
    //
    // The download always builds the directory form first, because whether
    // it collapses is not knowable until the core has been asked whether it
    // opens its own archives.
    //
    // A FILE RomM CONVERTS (convert.h, #877) is kept under its converted name.
    // One down before the console asked for it converted, which nothing here
    // opens, goes first: a file entry with another ending, or the file itself
    // in the game's folder.
    const std::string format = convert::formatFor(slug, fsName);
    const std::string gameFile = format.empty() ? fsName : convert::nameAs(fsName, format);
    std::string entry = entryPath;
    struct stat est;
    bool entryIsFile = ::lstat(entry.c_str(), &est) == 0 && !S_ISDIR(est.st_mode);
    if (!format.empty() && entryIsFile && !endsWithNoCase(entry, ("." + format).c_str())) {
        std::fprintf(stderr, "[convert] removed %s, which nothing here opens\n", entry.c_str());
        storage::removeEntry(entry);
        entry = entry.substr(0, entry.find_last_of('/') + 1) + storage::entryName(id, job.title);
        job.entryPath = entry;
        entryIsFile = false;
    }
    std::string dest = entry;
    if (!entryIsFile) {
        storage::makeDirs(entry);
        dest = entry + "/" + storage::safeSegment(gameFile);
        if (!format.empty()) ::unlink((entry + "/" + storage::safeSegment(fsName)).c_str());
    }

    // Already here and the right size? Then it is the same ROM: RomM told
    // us how big it is, and a partial download was never renamed into
    // place. Re-fetching 112 MB to play the same game twice is not a
    // caching subtlety, it is just wrong.
    bool haveIt = false;
    if (struct stat st; !format.empty())
        haveIt = convert::isHere(dest, convert::kept(id, fsName), expectedSize);
    else if (expectedSize > 0 && ::stat(dest.c_str(), &st) == 0)
        haveIt = st.st_size == expectedSize;

    std::string err;
    if (cancelled(job)) return;
    if (!haveIt && !format.empty()) {
        if (const char* why = convert::refusal(slug, fsName)) {
            std::fprintf(stderr, "[convert] %s: %s\n", fsName.c_str(), why);
            job.message = why;
            job.stage = LaunchJob::Stage::Failed;
            return;
        }
        if (!fetchConverted(job, client, id,
                            "/api/roms/" + std::to_string(id) + "/content/" +
                                romm::encodeSegment(fsName),
                            format, {fsName, expectedSize, 0}, dest, location, 0))
            return;
    } else if (!haveIt) {
        // ROOM FOR IT FIRST, which until the cache existed nothing checked:
        // the disk filled and stayed full. See cache.h for the policy.
        //
        // expectedSize is RomM's `fs_size_bytes`, so for an archived game
        // it is the COMPRESSED size and this is only the first of two
        // checks. What it unpacks to cannot be known until the archive is
        // here and its own index has been read — see the second check
        // below, after the download.
        if (expectedSize > 0) {
            const int64_t want =
                expectedSize +
                static_cast<int64_t>(static_cast<double>(expectedSize) *
                                     cache::kOverheadFraction);
            if (!cache::makeRoom(location, want, id)) {
                // THE CONSTRAINT, NOT WHAT TO DO ABOUT IT (#110,
                // MMagTech, 2026-10-06). It said "Remove downloads or
                // add a drive" from 2026-09-26.
                job.message = "Not enough space";
                job.stage = LaunchJob::Stage::Failed;
                return;
            }
        }
        // Escaped whole (#402): a name beginning with # or ? was cut before the
        // server saw it, and the download answered 404.
        const std::string path =
            "/api/roms/" + std::to_string(id) + "/content/" + romm::encodeSegment(fsName);
        // NO SIZE FROM RomM, NO ROOM CHECK ABOVE (#484, LAUNCH-11's other
        // half): the same check, once, when the server declares the length.
        // `noRoom` when the room the declared length needs is not there;
        // `wroteNoRoom` when the drive refused a write for want of room.
        bool roomAsked = expectedSize > 0, noRoom = false, wroteNoRoom = false;
        const bool ok = client.fetchToFile(path, dest,
            [&job, &roomAsked, &noRoom, &location, id](int64_t got, int64_t total) {
                job.got = got;
                job.total = total;
                if (!roomAsked && total > 0) {
                    roomAsked = true;
                    const int64_t want =
                        total + static_cast<int64_t>(static_cast<double>(total) *
                                                     cache::kOverheadFraction);
                    noRoom = !cache::makeRoom(location, want, id);
                }
                return !job.cancel.load() && !noRoom;
            }, &err, &wroteNoRoom);
        if (!ok) {
            std::fprintf(stderr, "[launch] download: %s\n", err.c_str());
            job.message =
                noRoom || wroteNoRoom ? "Not enough space" : "Couldn't download this game";
            job.stage = LaunchJob::Stage::Failed;
            return;
        }
        // SAID, so a game downloaded again at every launch shows in the
        // log and the diagnostic report as a line, not as a missing one.
        struct stat dst;
        std::fprintf(stderr, "[launch] downloaded %lld bytes\n",
                     ::stat(dest.c_str(), &dst) == 0 ? static_cast<long long>(dst.st_size)
                                                     : -1LL);
    } else {
        std::fprintf(stderr, "[launch] already downloaded, %lld bytes%s\n",
                     static_cast<long long>(expectedSize),
                     format.empty() ? "" : " on RomM, converted here");
    }

    // IS IT A GAME AT ALL? Asked of the bytes, before a core is ever
    // handed them, because the alternative is what this console did until
    // now: pass a web page to an emulator, watch it accept it, report
    // correct geometry, run, and draw black for as long as anyone cares to
    // wait. See romfile.h, Kind::NotAGame, for the three real files that
    // do this on the reference library.
    //
    // AND THE BAD FILE IS DELETED. Without that the size check above
    // matches it on every later launch — "already downloaded" — and the
    // game is permanently broken with no way back from inside the product.
    // A download that is not a game is not a download.
    {
        std::string serr;
        if (romfile::sniffFile(dest, &serr) == romfile::Kind::NotAGame) {
            ::unlink(dest.c_str());
            if (!entryIsFile) ::rmdir(entry.c_str());
            job.message =
                "this game's file is a web page, not a game. It needs "
                "replacing on the server";
            std::fprintf(stderr,
                         "[launch] %s is a web page, not a game; deleted rather than "
                         "kept, because a cached one would fail the same way for "
                         "ever\n", dest.c_str());
            job.stage = LaunchJob::Stage::Failed;
            return;
        }
    }

    if (cancelled(job)) return;
    job.stage = LaunchJob::Stage::Unpacking;
    std::string primary;
    romfile::Kind kind = romfile::Kind::Plain;

    if (entryIsFile) {
        // A file entry is one the console already collapsed, which only
        // happens for a payload no core wanted unpacked. Nothing to do.
        job.romPath = dest;
        finish(job, client, user);
        return;
    }

    // ALREADY UNPACKED BY AN EARLIER START (#530): every file the archive
    // holds is beside it as that unpacking left it. Before #530 each start
    // wrote it all again, 37 s for Super Smash Bros. on the 3DS, and the room
    // check below asked for its whole size again, which on a nearly full
    // drive could evict other games or say "Not enough space" for a game
    // already on it. Neither happens now. Anything the check is unsure of
    // unpacks, as before.
    if (romfile::alreadyUnpacked(dest, entry, validExts, blockExtract, &primary)) {
        std::fprintf(stderr, "[launch] already unpacked\n");
        job.romPath = primary;
        finish(job, client, user);
        return;
    }

    // THE SECOND CHECK, and the compression ratio is why it exists: 868 KB
    // of Space Harrier becomes 2 MB, and a DS ROM padded with empty space
    // compresses far harder than that. No multiplier is safe, so the
    // archive is asked what it holds rather than guessed at.
    //
    // Both files exist at once during extraction, so the room needed is
    // what comes out, on top of the archive already on disk. Nothing to do
    // for a .chd or an arcade set handed over unextracted, which is most of
    // the large files in a library.
    const int64_t unpacked = romfile::unpackedSize(dest, validExts, blockExtract);
    const int64_t need =
        unpacked + static_cast<int64_t>(static_cast<double>(unpacked) * cache::kOverheadFraction);
    if (cancelled(job)) return;
    if (need > 0 && !cache::makeRoom(location, need, id)) {
        job.message = "Not enough space";
        job.stage = LaunchJob::Stage::Failed;
        return;
    }

    if (bool noRoom = false; !romfile::prepareFile(dest, entry, validExts, blockExtract,
                                                   &primary, &kind, &err, job.cancel, &noRoom)) {
        std::fprintf(stderr, "[launch] file: %s\n", err.c_str());
        job.message = noRoom ? "Not enough space" : "Couldn't open this game's file";
        job.stage = LaunchJob::Stage::Failed;
        return;
    }

    // Nothing came out of it, so the directory holds one file and the
    // layout says it should not be a directory at all. Two renames inside
    // one filesystem, whatever the game weighs.
    //
    // EXCEPT WHEN THE CORE OPENS THE ARCHIVE ITSELF, and this cost every
    // arcade game on the console. A core that answers `block_extract` is
    // handed the file whole, and for MAME 2003-Plus and FBNeo the file's
    // own NAME is how the machine is chosen — `lethalen.zip` is the Lethal
    // Enforcers driver. Collapsing renames it to `3022 - Lethal
    // Enforcers.zip`, the core looks that up in its driver table, finds
    // nothing, and the launch ends at "Game driver not found". That has
    // been true of all 223 arcade games since the folder layout landed on
    // 2026-09-18 and nobody ran one; found by running one, 2026-09-19.
    //
    // So the entry stays a directory and the file inside keeps the name
    // the server gave it. The layout already allows either shape and
    // renames both identically, so keeping and releasing do not care —
    // and the save filed under `nvram/lethalen.nv` now matches what every
    // other MAME frontend, and the reference implementation, already
    // writes.
    if (primary == dest && countEntries(entry) == 1 && !blockExtract) {
        const size_t dot = gameFile.find_last_of('.');
        const std::string ext = dot == std::string::npos ? "" : gameFile.substr(dot);
        const std::string tmp = entry + ".collapsing";
        const std::string flat = entry + ext;
        // The flat name is a mark too (unsettled.h), as the download's was.
        if (!cab::keepsSizeWithBytes(entry) && !unsettled::note({flat}))
            cab::syncDrive(entry);
        if (::rename(dest.c_str(), tmp.c_str()) == 0 &&
            ::rmdir(entry.c_str()) == 0 &&
            ::rename(tmp.c_str(), flat.c_str()) == 0) {
            primary = flat;
            job.entryPath = flat;
        } else {
            // Not worth failing a launch over: the game is playable exactly
            // where it is, it is simply a directory holding one file. Said
            // out loud because a layout that quietly does not hold is worse
            // than one that does not hold.
            std::fprintf(stderr, "[storage] could not flatten %s; leaving it a "
                                 "directory\n", entry.c_str());
            ::rename(tmp.c_str(), dest.c_str());
        }
    }

    job.romPath = primary;
    finish(job, client, user);
}
