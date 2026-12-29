#include "kinectpeople.h"

#include <sys/stat.h>
#include <unistd.h>

#include <chrono>
#include <cstdio>
#include <utility>

#include "accounts.h"
#include "fileio.h"
#include "launch.h"
#include "library.h"
#include "romm.h"
#include "savepush.h"
#include "standalone.h"
#include "storage.h"
#include "uploader.h"
#include "x360avatar.h"
#include "x360profile.h"

namespace kinectpeople {
namespace {

constexpr char kAvatarEditor[] = "584D07D1";   // its title ID (xex.h)

// Everyone with an account here, whoever pressed Play first.
std::vector<Person> everyone(const storage::User& presser) {
    std::vector<Person> out(1);
    out[0].who = presser;
    for (const accounts::Account& a : accounts::all()) {
        if (a.id == presser.id) continue;
        Person p;
        p.who.id = a.id;
        p.who.name = a.name;
        p.who.avatar = a.avatar;
        out.push_back(std::move(p));
    }
    return out;
}

// THIS PERSON'S PROFILE FOLDER under a content folder. A save put on RomM by
// hand, or made on a server that was set up again since, holds it under
// another number (x360profile.h): the only one there is theirs, since the save
// is, and is given their own.
std::string profileFolder(const std::string& content, const std::string& xuid) {
    const std::string mine = content + "/" + xuid;
    if (storage::exists(mine)) return mine;
    std::string was;
    int found = 0;
    for (const std::string& name : cab::listNames(content))
        if (cab::x360profile::isPersonXuid(name)) {
            was = name;
            ++found;
        }
    if (found == 1 && ::rename((content + "/" + was).c_str(), mine.c_str()) == 0) {
        ::rename((mine + "/FFFE07D1/00010000/" + was).c_str(),
                 (mine + "/FFFE07D1/00010000/" + xuid).c_str());
        std::fprintf(stderr, "[kinect] %s: the profile %s is now %s\n", content.c_str(),
                     was.c_str(), xuid.c_str());
    }
    return mine;
}

// THE AVATAR EDITOR'S SAVE BROUGHT UP TO DATE for one person, as its own
// launch would, and the avatar in it copied into this game's profile. No
// Editor, or no avatar made in it: nothing is copied, and the emulator makes
// one from the profile's number. True when it wrote, `*before` what was there.
bool giveAvatar(const cab::standalone::Emulator& emu, const Game& game, const Fetched& f,
                const Person& p, const std::string& content, std::vector<uint8_t>* before) {
    if (f.editorRom <= 0 || f.editorRom == game.romId) return false;
    const std::string dir =
        storage::savesDir(p.who, game.platformFsSlug, f.editorRom, game.core);
    const std::string made = cab::standalone::saveRoot(emu, dir);
    // A note there is an Editor that never ended: what it wrote is the newest.
    if (p.avatar.asked && !cab::standalone::hasPlayingNote(dir))
        restoreDirSave(p.avatar, game.saveTag.c_str(), made, f.editorTitle);
    const std::string xuid = cab::x360profile::personXuid(p.who);
    profileFolder(made, xuid);
    const std::vector<uint8_t> avatar =
        cab::x360avatar::read(cab::readBytes(cab::x360avatar::gpdPath(made, xuid)));
    if (avatar.empty()) return false;
    const std::string to = cab::x360avatar::gpdPath(content, xuid);
    std::vector<uint8_t> was = cab::readBytes(to), now;
    if (cab::x360avatar::read(was) == avatar) return false;
    // A file that is there and gave no bytes is no new profile: the games they
    // have played are in it.
    struct stat there;
    const bool unread = was.empty() && ::stat(to.c_str(), &there) == 0 && there.st_size > 0;
    if (unread || !cab::x360avatar::put(was, avatar, &now) || !cab::writeBytes(to, now)) {
        std::fprintf(stderr, "[kinect] the avatar could not be put in %s; it is as it was\n",
                     to.c_str());
        return false;
    }
    std::fprintf(stderr, "[kinect] the avatar from the Avatar Editor (rom %d) is in %s\n",
                 f.editorRom, to.c_str());
    *before = std::move(was);
    return true;
}

}  // namespace

void fetch(romm::Client& client, const storage::User& presser, int romId, int platformId,
           const char* tag, const OwnForm& own, const std::atomic<bool>* cancel, Fetched* out) {
    const auto from = std::chrono::steady_clock::now();
    *out = Fetched{};
    out->people = everyone(presser);
    findGameWithSave(client, platformId, "xbox360_avatar_editor", "kinect",
                     [](const romm::Game& g) { return g.kinectTitle == kAvatarEditor; },
                     &out->editorRom, &out->editorTitle);
    for (Person& p : out->people) {
        // Guest's are only on this console (guest.h).
        if (p.who.guest()) continue;
        if (cancel && cancel->load()) return;
        romm::Client theirs;
        theirs.copySignIn(client);
        if (!accounts::signIn(p.who.id, theirs)) {
            std::fprintf(stderr, "[kinect] account %d's sign-in would not load; their saves stay "
                                 "as they are here\n", p.who.id);
            continue;
        }
        if (p.who.id != presser.id) fetchSavesOf(romId, theirs, p.who, tag, &own, cancel, &p.save);
        if (cancel && cancel->load()) return;
        if (out->editorRom > 0 && out->editorRom != romId)
            fetchSavesOf(out->editorRom, theirs, p.who, tag, nullptr, cancel, &p.avatar);
    }
    std::fprintf(stderr, "[kinect] the saves and avatars of %zu people asked for in %lld ms\n",
                 out->people.size(),
                 static_cast<long long>(std::chrono::duration_cast<std::chrono::milliseconds>(
                                            std::chrono::steady_clock::now() - from)
                                            .count()));
}

bool Others::begin(const cab::standalone::Emulator& emu, const Game& game, Fetched fetched,
                   const std::string& presserDir, Uploader& up, std::string* err) {
    playing_.clear();
    if (fetched.people.empty()) {
        *err = "nobody was looked up for this Kinect game";
        return false;
    }
    std::vector<cab::standalone::KinectProfile> profiles;
    const std::string presserContent = cab::standalone::saveRoot(emu, presserDir);
    for (Person& p : fetched.people) {
        const std::string xuid = cab::x360profile::personXuid(p.who);
        const bool presser = &p == &fetched.people.front();
        if (presser) {
            const std::string mine = profileFolder(presserContent, xuid);
            std::vector<uint8_t> before;
            giveAvatar(emu, game, fetched, p, presserContent, &before);
            storage::makeDirs(mine);
            profiles.push_back({xuid, mine});
            continue;
        }
        Playing one;
        one.who = p.who;
        GameSession& s = one.session;
        s.romId = game.romId;
        s.title = game.title;
        s.core = game.core;
        s.platformSlug = game.platformSlug;
        s.fsStem = game.fsStem;
        s.saveTag = game.saveTag;
        s.saveDir = storage::savesDir(p.who, game.platformFsSlug, game.romId, game.core);
        s.dirSaveRoot = cab::standalone::saveRoot(emu, s.saveDir);
        s.dirSaveCore = game.core;
        s.dirSavePlatform = game.platformSlug;
        storage::makeDirs(s.dirSaveRoot);
        // A LAST GAME THAT NEVER GOT THEIRS LOOKED AT goes first, and what is
        // here then stands: what was fetched was asked for before it.
        if (cab::standalone::hasPlayingNote(s.saveDir)) {
            finishInterruptedSave(emu, s.saveDir, p.who, up);
        } else {
            StartNotes notes;
            notes.asideDir = storage::replacedSaveDir(p.who, game.platformFsSlug, game.romId);
            if (p.save.asked)
                restoreDirSave(p.save, game.saveTag.c_str(), s.dirSaveRoot, game.title,
                               std::string(), &notes);
            bool bringsOldSave = false;
            noteStart(p.save, notes, p.who, &s, &bringsOldSave);
            if (bringsOldSave) up.pushSnapshot(game.romId, p.who);
        }
        const std::string folder = profileFolder(s.dirSaveRoot, xuid);
        std::string why;
        if (!cab::x360profile::writeAccount(
                cab::x360profile::accountPath(s.dirSaveRoot, xuid),
                cab::x360profile::gamertag(p.who.name), &why)) {
            std::fprintf(stderr, "[kinect] account %d is not in this game: %s\n", p.who.id,
                         why.c_str());
            continue;
        }
        one.avatarPut = giveAvatar(emu, game, fetched, p, s.dirSaveRoot, &one.gpdBefore);
        // WHAT THE CONSOLE WROTE ABOVE IS NO PLAY OF THEIRS: the note, which
        // says when, and what is there now, both after it.
        notePlaying(s);
        if (!cab::standalone::hasPlayingNote(s.saveDir)) continue;
        s.dirAtLaunch = listDirSave(s);
        profiles.push_back({xuid, folder});
        playing_.push_back(std::move(one));
    }
    std::fprintf(stderr, "[kinect] %zu names in the game's list\n", profiles.size());
    return cab::standalone::kinectContent(emu, profiles, presserContent + "/0000000000000000",
                                          err);
}

void Others::end(Uploader& up) {
    for (Playing& p : playing_) {
        const bool played = listDirSave(p.session) != p.session.dirAtLaunch;
        bool kept = true;
        if (played) {
            syncDirSave(p.session);
            kept = p.session.saveChanged;
        } else if (p.avatarPut) {
            const std::string gpd = cab::x360avatar::gpdPath(
                p.session.dirSaveRoot, cab::x360profile::personXuid(p.who));
            if (p.gpdBefore.empty())
                cab::removeFile(gpd);
            else
                cab::writeBytes(gpd, p.gpdBefore);
        }
        savepush::leave(p.session, p.who, up);
        // One that could not be put in a zip keeps its note, and the
        // console's next start tries again.
        if (kept) cab::standalone::removePlayingNote(p.session.saveDir);
    }
    playing_.clear();
}

}  // namespace kinectpeople
