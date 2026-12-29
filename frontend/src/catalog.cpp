#include "catalog.h"
#include "arcadematch.h"
#include "convert.h"
#include "kinect.h"
#include "lindberghprograms.h"
#include "catalog_internal.h"
#include "ncch.h"
#include "platform.h"
#include "players.h"

#include "standalone.h"
#include "wii.h"
#include "wiiremote.h"
#include "wiiu.h"

#include <sys/stat.h>

#include <algorithm>
#include <map>
#include <vector>

#include <cstring>
#include <string>

namespace catalog {
namespace {

// EVERY ROW BELOW IS POSITIONAL, so a field inserted in the middle would
// silently re-assign the ones that follow it.
struct Entry {
    const char* slug;
    Support support;
    const char* core;
    const char* reason;
};

// Started from Cabinet's core-manifest.json, 2026-09-14. Since 2026-10-11
// Cabinet is a reference, not a constraint: this table is this console's
// own, and a core's pin moves by docs/PROJECT.md, "Constraints and
// principles", 8 (only for something a player gets).
const Entry kTable[] = {
    {"3do",                  Support::Playable, "opera",           nullptr},
    // Nintendo 3DS in Azahar's own core (docs/PROJECT.md, open question 50).
    // Decrypted cartridge dumps play: .3ds, .cci, .cxi and .3dsx, and the
    // compressed .zcci, .zcxi and .z3dsx, which the core reads as they are
    // (it reports them as its own extensions). An encrypted dump or a .cia
    // is refused before the core sees it, with the reason (ncch.h).
    {"3ds",                  Support::Playable, "azahar",          nullptr},
    // THE ARCADE EMULATORS, in the order a game is asked of them. Which one
    // plays a game is decided by its zip, never by its folder
    // (arcadematch.h); these rows say only that they are arcade emulators,
    // for every slug arcadematch::isArcadeSlug names. Flycast's own row is
    // Dreamcast's, below.
    {"arcade",               Support::Playable, "flycast",         nullptr},
    {"arcade",               Support::Playable, "fbneo_libretro",  nullptr},
    {"arcade",               Support::Playable, "mame2003_plus",   nullptr},
    // sm2-emu, a program of its own (standalone.cpp), for every Model 2 game
    // its list marks working (docs/decisions/2026-10-28-model-2-and-model-3.md).
    {"arcade",               Support::Playable, "sm2emu",          nullptr},
    // Supermodel, a program of its own (standalone.cpp), for every Model 3
    // game (docs/decisions/2026-10-28-model-2-and-model-3.md).
    {"arcade",               Support::Playable, "supermodel",      nullptr},
    // xemu-chihiro, a program of its own (standalone.cpp), for every Chihiro
    // game, each a converted image (docs/decisions/
    // 2026-11-26-chihiro-in-the-xemu-fork.md).
    {"arcade",               Support::Playable, "xemu-chihiro",    nullptr},
    // Linux Loader, a program of its own (standalone.cpp), for every
    // Lindbergh game, each its hard drive's folder, known by its program
    // (docs/decisions/2026-11-26-lindbergh-in-linux-loader.md).
    {"arcade",               Support::Playable, "linuxloader",     nullptr},
    // windowsarcadeloader, a program of its own (standalone.cpp), for every
    // Windows arcade game, each its folder, known by its .windowsloader
    // file (#762).
    {"arcade",               Support::Playable, "windowsarcadeloader", nullptr},
    // MAME 0.289, libretro's own build, for what nothing else plays
    // (docs/decisions/2026-10-28-prebuilt-mame-core.md).
    {"arcade",               Support::Playable, "mame_libretro",   nullptr},
    {"atari2600",            Support::Playable, "stella2014",      nullptr},
    {"atari7800",            Support::Playable, "prosystem",       nullptr},
    {"dc",                   Support::Playable, "flycast",         nullptr},
    {"gamegear",             Support::Playable, "genesis_plus_gx", nullptr},
    {"gb",                   Support::Playable, "gambatte",        nullptr},
    {"gba",                  Support::Playable, "mgba",            nullptr},
    {"gbc",                  Support::Playable, "gambatte",        nullptr},
    {"genesis",              Support::Playable, "genesis_plus_gx", nullptr},
    {"n64",                  Support::Playable, "mupen64plus",     nullptr},
    {"nds",                  Support::Playable, "melonds",         nullptr},
    {"neo-geo-pocket-color", Support::Playable, "beetle_ngp",      nullptr},
    {"nes",                  Support::Playable, "fceumm",          nullptr},
    {"ngc",                  Support::Playable, "dolphin",         nullptr},
    // Triforce, the arcade board made from a GameCube, in the same Dolphin
    // core (#618): an arcade folder (arcadematch::isArcadeSlug) whose games
    // are discs, all of them Dolphin's by this row and never by a file
    // (arcadematch::playsByFolder). Its BIOS, segaboot.gcm, comes from the
    // platform's firmware (needsBios; dolphinprep.cpp, prepareTriforce).
    {"triforce",             Support::Playable, "dolphin",         nullptr},
    // Philips CD-i in OpenCDi (#821): a disc's .chd or .cue, several as the
    // console's own .m3u, changed through the pause menu (disc.cpp). The
    // firmware is the CD-i's own, cdimono1.zip, or cdi220b.rom with
    // vmpega.rom, which a player puts on RomM. RomM's slug is `philips-cd-i`.
    {"philips-cd-i",         Support::Playable, "opencdi",         nullptr},
    // OpenBOR games in AnyBOR (#819), which picks the engine a game was made
    // for from the game itself. A zip of the game's whole download, its exe
    // with it, or its lone .pak; AnyBOR opens both itself (block_extract), so
    // the console unpacks nothing, and a game it refuses is closed with
    // "Couldn't start this game" (play.cpp, watchCoreRefusal).
    {"openbor",              Support::Playable, "anybor",          nullptr},
    {"ps2",                  Support::Playable, "pcsx2",           nullptr},
    {"psp",                  Support::Playable, "ppsspp",          nullptr},
    {"psx",                  Support::Playable, "pcsx_rearmed",    nullptr},
    {"saturn",               Support::Playable, "beetle_saturn",   nullptr},
    {"segacd",               Support::Playable, "genesis_plus_gx", nullptr},
    {"sega32",               Support::Playable, "picodrive",       nullptr},
    {"sms",                  Support::Playable, "genesis_plus_gx", nullptr},
    {"snes",                 Support::Playable, "snes9x",          nullptr},
    {"tg16",                 Support::Playable, "beetle_pce_fast", nullptr},
    {"turbografx-cd",        Support::Playable, "beetle_pce_fast", nullptr},
    {"vectrex",              Support::Playable, "vecx",            nullptr},
    {"virtualboy",           Support::Playable, "beetle_vb",       nullptr},
    // Wii on the same Dolphin as GameCube, which plays both from one core.
    // Which games play on a pad is per game, in coverageFor below (wii.h).
    {"wii",                  Support::Playable, "dolphin",         nullptr},

    // NOT A LIBRETRO CORE: a whole emulator, from Flathub or in the image, run
    // as a separate program. The name is a row in standalone.cpp rather than
    // a file in the core directory, and `answer` asks standalone::installed
    // rather than stat'ing a .so. docs/PROJECT.md, open questions 19 and 32.
    {"switch",               Support::Playable, "eden",            nullptr},
    {"ps3",                  Support::Playable, "rpcs3",           nullptr},
    {"xbox",                 Support::Playable, "xemu",            nullptr},
    {"xbox360",              Support::Playable, "xenia",           nullptr},
    // And a game that needs a Kinect, by its own mark (xex.h), in Xenia's
    // Kinect build: per game, in coverageFor below (#890).
    {"xbox360",              Support::Playable, "xenia-kinect",    nullptr},
    // PlayStation 4 in shadPS4 (#710), games as `.zar` only (docs/decisions/
    // 2026-12-28-ps4-games-are-zar-only.md): every game shows, with no greying.
    {"ps4",                  Support::Playable, "shadps4",         nullptr},
    // PlayStation Vita in Vita3K, played as a PlayStation TV (docs/PROJECT.md,
    // open question 49): every game shows, with no greying.
    {"psvita",               Support::Playable, "vita3k",          nullptr},
    // Wii U in Cemu. Which games play on a pad is per game, in coverageFor
    // below (wiiu.h), as for Wii.
    {"wiiu",                 Support::Playable, "cemu",            nullptr},
    // Pinball tables in Visual Pinball X (#812): a table is a folder, or one
    // zip or 7z of it, with one .vpx in it, fetched whole (launch_routes.cpp).
    // RomM's slug for the platform is `pinball`.
    {"pinball",              Support::Playable, "vpinball",        nullptr},

    // A core exists and Cabinet did not ship it. The manifest says so in as
    // many words, "iOS-only by decision", and there was no tvOS build, which
    // was the platform CabinetOS most resembles. Not carried over without a
    // deliberate decision, because whatever made it wrong for a television
    // has not changed.
    // NOT A GAP, A DECISION — MMagTech, 2026-09-20: this console will not build
    // it, "as the games are too small on a tv". The reason a person reads has
    // to be about THIS console, not about what Cabinet chose on a phone: 171
    // games is the largest excluded row in the reference library, so it is the
    // tile most likely to be asked about.
    {"Game & Watch",         Support::Excluded, "gw",
     "Not built here. These games are too small to play on a television"},
};

bool eq(const char* a, const std::string& b) { return b == a; }

}  // namespace

namespace {

// The table's row for a platform. An arcade slug has several, one per arcade
// emulator, and is answered before it gets here (coverageFor), but Triforce's,
// whose one row is asked here (arcadeGame).
const Entry* lookup(const std::string& slug) {
    for (const Entry& e : kTable)
        if (eq(e.slug, slug)) return &e;
    return nullptr;
}

// A system's row for one of its emulators, by manifest name.
const Entry* rowOf(const char* slug, const char* core) {
    for (const Entry& e : kTable)
        if (eq(e.slug, slug) && std::strcmp(e.core, core) == 0) return &e;
    return nullptr;
}

// The arcade row for one of the arcade emulators.
const Entry* arcadeRow(const char* core) { return rowOf("arcade", core); }

}  // namespace

// Shared with coreoptions.cpp and savetable.cpp through catalog_internal.h.
//
// The manifest's name for a core, given either that name or the file it was
// built into. Resolved against the table, so the answer is a name the table
// actually uses rather than one produced by trimming a string and hoping.
//
// Unrecognised input comes back unchanged. That is the honest answer: a caller
// holding a name this table has never heard of has a problem no normalisation
// can fix.
std::string manifestName(const std::string& core) {
    std::string stem = core;
    // A path is one of the things a caller may hold — --core takes one — and a
    // directory prefix would defeat every comparison below.
    if (const size_t slash = stem.find_last_of('/'); slash != std::string::npos)
        stem.erase(0, slash + 1);
    const std::string dotSo = ".so";
    if (stem.size() > dotSo.size() &&
        stem.compare(stem.size() - dotSo.size(), dotSo.size(), dotSo) == 0)
        stem.erase(stem.size() - dotSo.size());

    auto known = [](const std::string& name) {
        for (const Entry& e : kTable)
            if (e.core && name == e.core) return true;
        return false;
    };
    if (known(stem)) return stem;

    const std::string suffix = "_libretro";
    if (stem.size() > suffix.size() &&
        stem.compare(stem.size() - suffix.size(), suffix.size(), suffix) == 0) {
        const std::string shorter = stem.substr(0, stem.size() - suffix.size());
        if (known(shorter)) return shorter;
    }
    return stem;
}

namespace {
std::string gCoreDir = "cores/build";
}  // namespace

std::string coreFileName(const std::string& manifestCoreName) {
    // PLAYSTATION 2 IS NOT A LIBRETRO CORE AND ITS FILE IS NOT NAMED LIKE ONE.
    //
    // PCSX2 is a whole emulator, embedded from upstream and built by
    // cores/build-pcsx2.sh rather than cores/build-core.sh. The name says so
    // deliberately: a file called `pcsx2_libretro.so` would be the libretro
    // core, which this console DELIBERATELY DOES NOT SHIP — its source
    // repository does not exist, so it can never be pinned, built in CI or
    // audited. Seeing the two names side by side is how somebody tells at a
    // glance which one a console is running. docs/PROJECT.md, open question 12b.
    if (manifestCoreName == "pcsx2") return "cabinetos-ps2.so";

    // See the header. cores/build-core.sh has the same three lines and the
    // same comment; the two must agree.
    std::string stem = manifestCoreName;
    const std::string suffix = "_libretro";
    if (stem.size() > suffix.size() &&
        stem.compare(stem.size() - suffix.size(), suffix.size(), suffix) == 0)
        stem.erase(stem.size() - suffix.size());
    return stem + "_libretro.so";
}

std::map<std::string, std::vector<std::string>> libretroCores() {
    static const std::string kLibretro = "_libretro.so";
    std::map<std::string, std::vector<std::string>> out;
    for (const Entry& e : kTable) {
        if (e.support != Support::Playable || !e.core || cab::standalone::find(e.core)) continue;
        const std::string file = coreFileName(e.core);
        if (file.size() <= kLibretro.size() ||
            file.compare(file.size() - kLibretro.size(), kLibretro.size(), kLibretro) != 0)
            continue;
        std::vector<std::string>& slugs = out[e.core];
        if (std::find(slugs.begin(), slugs.end(), e.slug) == slugs.end()) slugs.push_back(e.slug);
    }
    return out;
}

namespace {

// Turns a table row into the answer for THIS console. The table is a fact about
// the emulators; everything here is a fact about the machine it is running
// on, which is why the two are kept apart.
//
// Two ways a Playable row stops being playable, and they are different work:
// the core has not been built, or it has been built and cannot be driven.
Coverage answer(const Entry* e) {
    if (!e) return {Support::NoCore, nullptr, "No core for this system"};

    Coverage c{e->support, e->core, e->reason};
    if (c.support != Support::Playable || !c.core) return c;

    // FORK (handheld): A SYSTEM WHOSE EMULATOR IS ANOTHER ANDROID APP BUT WHOSE
    // CATALOG ROW NAMES A LIBRETRO CORE (GameCube and Wii: Dolphin). The phone
    // plays it in that app when that app is installed (platform.h), so the
    // missing core file below is not the question. The console never gets here.
    if (!cab::standalone::find(c.core) && platform::runsInAnotherApp(c.core)) return c;

    // Two emulators that are their own application, xemu and Eden, are
    // installed by first boot from Flathub, not shipped in the image, so
    // "not here" is an ordinary state for a while on a new machine, and a
    // permanent one on a console that has never reached the internet (open
    // question 21). RPCS3, Xenia and Cemu are in the image.
    if (const cab::standalone::Emulator* emu = cab::standalone::find(c.core)) {
        // FORK (handheld): on a phone the emulator may be an app of its own (platform.h).
        if (platform::runsInAnotherApp(c.core)) return c;
        if (!cab::standalone::installed(*emu)) {
            c.support = Support::NotInstalled;
            c.reason = "Its emulator is not installed on this console yet";
        }
        return c;
    }

    const std::string path = gCoreDir + "/" + coreFileName(c.core);
    struct stat st;
    if (::stat(path.c_str(), &st) != 0 || st.st_size == 0) {
        c.support = Support::NotInstalled;
        c.reason = "The core for this system is not built on this console yet";
        return c;
    }

    // A core that draws through a graphics context rather than handing back
    // pixels (Flycast, Mupen64Plus, PPSSPP, Dolphin) plays like any other: the
    // host serves it (core_hwrender.cpp). One asking for a context this
    // machine cannot serve is refused as it loads, and the launch says so as
    // for any core that will not load.
    return c;
}

// A LIGHT-GUN GAME WITH NO GUN TO PLAY IT (#575 rule 8): greyed, "Needs a
// light gun", naming the emulator that plays it once a gun is in, as
// arcadematch's answer does, so its save is fetched for offline
// (offline_sync.cpp) and its page asks for its states and save, as a Wii
// game's that needs a Remote does. It named none, and a gun game offline
// started from an older save than RomM held.
Coverage needsGun(const char* core) {
    const Entry* e = core ? arcadeRow(core) : nullptr;
    Coverage c{Support::NeedsController, e ? e->core : nullptr, "Needs a light gun"};
    c.arcade = true;
    c.lightGun = true;
    return c;
}

// AN ARCADE GAME, by its zip's name (arcadematch.h): the emulator the
// first catalogue that has the set working names, a light-gun game for the
// light gun it needs, or not supported here, which is also a game made for
// anything but a controller. Which emulator
// really plays it is asked again of its files at Play (launch_routes.cpp).
//
// A GAME WHOSE RECORD KNOWS WHAT ITS ZIP HOLDS (Game::members, a loose zip a
// launch read) is asked of its files when they fit, so a game offline names
// the emulator it plays on, and the save tags it is mirrored under.
Coverage arcadeGame(const romm::Game& g, bool dreamcast) {
    // A TRIFORCE GAME by its folder's row, the Dolphin core, whatever its
    // file (arcadematch::playsByFolder).
    if (arcadematch::playsByFolder(g.platformSlug)) {
        Coverage c = answer(lookup(g.platformSlug));
        c.arcade = true;
        return c;
    }
    // A LINDBERGH GAME by the program its files name, and A TEKNOPARROT GAME
    // by the id of the .windowsloader file among them, else by what Linux
    // Loader starts in it (arcadematch.h, teknoParrotNamed), as RomM listed
    // them once (lindberghprograms.h), never by its folder's name. One not
    // asked yet plays in its emulator as far as anything here knows: Play
    // asks before anything is downloaded (launch_routes.cpp).
    const bool windows = arcadematch::isWindowsSlug(g.platformSlug);
    if (g.platformSlug == "lindbergh" || windows) {
        const lindberghprograms::Kind kind =
            windows ? lindberghprograms::Kind::Windows : lindberghprograms::Kind::Lindbergh;
        std::string name;
        if (!lindberghprograms::known(kind, g.id, g.sizeBytes, &name)) {
            Coverage c = answer(arcadeRow(windows ? "windowsarcadeloader" : "linuxloader"));
            c.arcade = true;
            return c;
        }
        const arcadematch::Answer l =
            windows ? arcadematch::byTeknoParrot(name) : arcadematch::byProgram(name);
        if (l.verdict == arcadematch::Verdict::Plays) {
            Coverage c = answer(arcadeRow(l.core));
            c.arcade = true;
            c.lightGun = l.gun;
            return c;
        }
        if (l.verdict == arcadematch::Verdict::NeedsGun) return needsGun(l.core);
        return {Support::UnsupportedGame, nullptr, "Not supported"};
    }
    arcadematch::Answer a = arcadematch::byName(g.fsName, dreamcast);
    if (a.verdict == arcadematch::Verdict::Plays && !g.members.empty() &&
        g.membersFile == g.fsName && g.membersSize == g.sizeBytes) {
        const arcadematch::Answer f = arcadematch::byFiles(g.fsName, g.members, {}, dreamcast);
        if (f.verdict == arcadematch::Verdict::Plays) a = f;
    }
    switch (a.verdict) {
        case arcadematch::Verdict::Plays: {
            Coverage c = answer(arcadeRow(a.core));
            c.arcade = true;
            c.lightGun = a.gun;
            return c;
        }
        case arcadematch::Verdict::NeedsGun: return needsGun(a.core);
        default:
            return {Support::UnsupportedGame, nullptr, "Not supported"};
    }
}
}  // namespace

void setCoreDirectory(const char* dir) {
    if (!dir) return;
    gCoreDir = dir;
    arcadematch::setDirectory(dir);
}

Coverage coverageFor(const romm::Platform& p) {
    // An arcade folder is enterable when any arcade emulator is here; which
    // one a game needs is answered per game.
    if (arcadematch::isArcadeSlug(p.slug)) {
        Coverage first;
        for (const Entry& e : kTable) {
            if (!eq(e.slug, "arcade")) continue;
            const Coverage c = answer(&e);
            if (c.support == Support::Playable) return c;
            if (!first.core) first = c;
        }
        return first;
    }
    return answer(lookup(p.slug));
}
bool judgesEachGame(const std::string& slug) {
    return arcadematch::isArcadeSlug(slug) || slug == "dc" || slug == "wii" || slug == "wiiu" ||
           slug == "xbox360" || convert::handles(slug);
}

Coverage coverageFor(const romm::Game& g) {
    if (!judgesEachGame(g.platformSlug)) return answer(lookup(g.platformSlug));
    // AN ARCADE GAME'S EMULATOR COMES FROM ITS ZIP, in every arcade folder
    // and for a zip in Dreamcast's (arcadematch.h).
    const bool dreamcastZip =
        g.platformSlug == "dc" && !g.multiFile && arcadematch::asksDreamcast(g.fsName);
    Coverage c = arcadematch::isArcadeSlug(g.platformSlug) || dreamcastZip
                     ? arcadeGame(g, dreamcastZip)
                     : answer(lookup(g.platformSlug));
    // A Wii game that takes neither a Classic Controller nor a GameCube pad
    // needs a real Wii Remote, and plays while one is on (#781; #200,
    // PROJECT.md question 35): a Remote turned on after the game starts is
    // not seen (#590), so it greys while none is on and lights as one comes
    // on (App::followWhatPlaysOnScreen). It says which: "Needs a Wii
    // Remote" with none paired, "Turn on a Wii Remote" with one paired. AND
    // NOT WHILE A STREAM PLAYS (#286): the Remote is by the TV, and the
    // person streaming is not. ONE THAT REQUIRES MOTIONPLUS plays only while
    // a Remote whose MotionPlus works here is on, never one of Nintendo's own
    // (wiiremote.h; MMagTech, 2026-10-22).
    if (c.support == Support::Playable && g.platformSlug == "wii") {
        const std::string code = wii::codeFromTitleId(g.titleId);
        if (wii::padDevice(code) == 0) {
            const bool motionPlus = wii::needsMotionPlus(code);
            if (!wiiremote::anyPaired() || players::streaming()) {
                c.support = Support::NeedsController;
                c.reason = "Needs a Wii Remote";
            } else if (motionPlus && !wiiremote::anyWithMotionPlus()) {
                c.support = Support::NeedsController;
                c.reason = "Needs MotionPlus";
            } else if (!(motionPlus ? wiiremote::anyOnWithMotionPlus() : wiiremote::anyOn())) {
                c.support = Support::NeedsController;
                c.reason = "Turn on a Wii Remote";
            }
        }
    }
    // A Wii U game that takes neither a Pro nor a Classic Controller was made
    // for the GamePad or the Wii Remote (wiiu.h).
    if (c.support == Support::Playable && g.platformSlug == "wiiu") {
        switch (wiiu::needs(g.productCode)) {
            case wiiu::Needs::Nothing: break;
            case wiiu::Needs::WiiRemote:
                c.support = Support::NeedsController;
                c.reason = "Needs a Wii Remote";
                break;
            case wiiu::Needs::GamePad:
                c.support = Support::NeedsController;
                c.reason = "Needs a Wii U GamePad";
                break;
        }
    }
    // An Xbox 360 game that needs a Kinect plays in Xenia's Kinect build, while
    // one that works here is plugged in (kinect.h, #890): greyed otherwise, and
    // lit as it comes. Not while a stream plays, as for a Wii Remote: the
    // Kinect is by the TV.
    if (g.platformSlug == "xbox360" && !g.kinectTitle.empty()) {
        c = answer(rowOf("xbox360", "xenia-kinect"));
        const cab::kinect::Here here = cab::kinect::here();
        if (c.support == Support::Playable &&
            (here != cab::kinect::Here::Ready || players::streaming())) {
            c.support = Support::NeedsController;
            c.reason = here == cab::kinect::Here::Unsupported ? "Slim Kinect not supported yet"
                                                              : "Needs a Kinect";
        }
    }
    // A FORMAT ITS EMULATOR CANNOT OPEN plays when RomM converts it, and is
    // greyed saying why when it does not (convert.h, #877). By the name RomM
    // gives the game in every list, since a list carries no file's bytes. A
    // folder game's files are not in RomM's lists, so it shows as it is and
    // Play judges it (launch_routes.cpp); a file whose name hides what it is
    // is refused after its download (ncch.h).
    if (c.support == Support::Playable) {
        if (const char* why = convert::refusal(g)) {
            c.support = Support::UnsupportedGame;
            c.reason = why;
        }
    }
    return c;
}

bool needsAccessory(const romm::Game& g) {
    if (g.platformSlug == "wii") return wii::padDevice(wii::codeFromTitleId(g.titleId)) == 0;
    if (g.platformSlug == "xbox360") return !g.kinectTitle.empty();
    return coverageFor(g).lightGun;
}

const char* shortReason(Support s) {
    switch (s) {
        case Support::Playable: return "";
        // Measured against the tile that shows them, not guessed: a library
        // tile's second line holds about twenty-three characters at Footnote,
        // and anything longer comes back as an ellipsis where the explanation
        // was meant to be.
        case Support::NoCore: return "No core for this system";
        case Support::Excluded: return "Not shipped here";
        case Support::NotInstalled: return "Core not built yet";
        case Support::NeedsController: return "Needs a Wii Remote";
        case Support::UnsupportedGame: return "Not supported";
    }
    return "Not playable here";
}

bool shownGreyed(Support s) {
    // FORK (handheld): a system whose core is not here yet, on a machine that
    // is given its emulators one at a time (platform.h).
    return s == Support::NeedsController || s == Support::UnsupportedGame ||
           (s == Support::NotInstalled && platform::showsGamesWithoutACore());
}

const char* shortReason(const Coverage& c) {
    if (c.support == Support::NotInstalled && c.core && cab::standalone::find(c.core))
        return "Emulator not installed";
    // Which controller: every one of these reasons fits the tile.
    if (c.support == Support::NeedsController && c.reason) return c.reason;
    return shortReason(c.support);
}

std::string displayName(const romm::Platform& p) {
    // EVERY ARCADE FOLDER IS ONE SYSTEM, "Arcade" (#611): its games share one
    // tile, as they share one look and one achievements system (looks.cpp,
    // achievements.cpp). RomM calls MAME's, FinalBurn Neo's, Naomi's and
    // Atomiswave's folders "Arcade" and CPS1's "Capcom Play System"; the
    // folder itself is named only inside that tile (folderName).
    if (arcadematch::isArcadeSlug(p.slug)) return "Arcade";
    return p.name.empty() ? p.slug : p.name;
}

std::string systemName(const romm::Game& g) {
    if (arcadematch::isArcadeSlug(g.platformSlug)) return "Arcade";
    return g.platformName;
}

std::string folderName(const romm::Game& g) {
    return g.platformFsSlug.empty() ? g.platformName : g.platformFsSlug;
}

}  // namespace catalog
