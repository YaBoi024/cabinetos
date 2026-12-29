// The save table (savetable.h): what each core writes and where, the tags a
// save and a state travel under on RomM, the directory saves, and the
// firmware a core can find. Moved out of catalog.cpp in the restructure
// (#398).
//
// TWO FACTS HERE ARE HALF OF A PAIR, AND CHANGE WITH THE OTHER HALF IN
// coreoptions.cpp (optionOverrides):
// saveFiles' one fixed 3DO save path (opera/shared/nvram.0.srm) needs
// opera_nvram_storage=shared, and the name firmwareAliases stages the 3DO's
// firmware under (panafz10.bin) is the one opera_bios names. The PS2 card's
// name, `<stem>.ps2`, pairs with core_ps2.cpp's startPs2Game instead.

#include "savetable.h"

#include <cctype>
#include <cstring>

#include "arcadematch.h"
#include "catalog_internal.h"
#include "standalone.h"
#include "wii.h"

namespace catalog {

const char* emulatorTag(const char* core) {
    if (!core) return nullptr;
    // Cabinet's own strings, from RommApp/RommApp/Native/NativeCore.swift.
    // Every core that has states appears here; the last three by decision,
    // whether or not the build matches (below).
    struct { const char* core; const char* tag; } kTags[] = {
        // Pinned at d9d6cd06, no build arguments on any platform, and the
        // save-state portability result was proved with this core.
        {"gambatte", "gambatte-native"},
        // Pinned at a7985a9c. CabinetOS builds HAVE_CDROM=0, which is what
        // Cabinet's Apple builds got by default, and the object-file
        // comparison showed the flag changes nothing under core/.
        {"genesis_plus_gx", "gpgx-native"},
        // Pinned at ba61a4fd. CabinetOS builds DYNAREC=lightrec where Cabinet
        // ran the interpreter on iOS/tvOS and ari64 on the Mac, and sharing
        // the tag across that difference is what Cabinet ALREADY did between
        // its own two. Justified rather than assumed: the state format
        // tolerates either backend, and the dynarec section is block addresses
        // rather than machine state. docs/PROJECT.md, open question 13.
        {"pcsx_rearmed", "pcsx-rearmed-native"},
        // Pinned at 66b5d263. CabinetOS builds JIT_ARCH=x64 where Cabinet ran
        // the interpreter on iOS/tvOS and aarch64 on the Mac, and this one was
        // MEASURED, not argued: both builds run Tetris DS to an identical video
        // and audio digest over 600 frames, write states of identical size, and
        // every cross-load lands on the same digest as the matching control.
        // Upstream intends it — the only JIT-conditional lines in any
        // DoSavestate are guarded `if (!file->Saving)`.
        {"melonds", "melonds-native"},
        // Pinned at 733c711a, and built with use_sh2drc=0, which is exactly
        // what Cabinet's Apple builds got. Same commit, same argument, so the
        // tag needs no argument at all. The states were checked anyway and came
        // out byte-identical to the recompiler build's.
        {"picodrive", "picodrive-native"},
        // Pinned at e31759b2, no CPU backend anywhere in this core, and the
        // feature set was read off Cabinet's own shipping archives with `nm -u`
        // rather than guessed: zlib and nothing else.
        //
        // One caveat, and it is Cabinet's rather than ours: libmgba_mac.a
        // reports its revision as `e31759b24-dirty`, so Cabinet's Mac build
        // carried a modification no script applies: the same class of problem
        // as Flycast's unscripted edits. The iOS and tvOS archives were clean at
        // this commit, and tvOS was the platform states travelled to and from most.
        {"mgba", "mgba-native"},
        // Pinned at c989c255, and the only core in the set where there is no
        // configuration difference left to justify. The commit is identical on
        // every platform Cabinet shipped it to (the manifest's own
        // diverges_across_platforms is false), both of the patches Cabinet's
        // builder applied travel and are asserted, the two CMake levers that
        // the unix build would otherwise decide differently are matched
        // (USING_GLES2, MOBILE_DEVICE). The CPU engine is an OPTION in this
        // core rather than a build flag, and differs on purpose since #147:
        // the recompiler here, Cabinet's "IR JIT" on Apple (optionOverrides).
        // The state is the emulated PSP, not the engine that ran it.
        //
        // What is not proved, stated because it is true of the other five
        // here as well: no state written by this build has been loaded by
        // Cabinet's. The cross-platform load was proved once, on gambatte, and
        // every tag since rests on configuration parity rather than on its own
        // experiment.
        {"ppsspp", "ppsspp-native"},

        // EIGHT MORE LIBRETRO CORES, 2026-09-23. Their states stayed on the
        // console only because nobody had run the check above, and the check
        // took a minute: every one is pinned at Cabinet's own commit, and all
        // but mupen64plus are built with exactly Cabinet's arguments (none at
        // all, or vecx's HAS_GPU=0 on both sides). The ninth of that group,
        // beetle_saturn, is below with the ones that stay local. MMagTech, rightly:
        // states belong on every libretro core, and open question 25 already
        // said so. Their saves ride the same tags, through saveTag.
        {"fceumm", "fceumm-native"},        // 236ccdfc
        {"snes9x", "snes9x-native"},        // 890b5d44
        {"beetle_pce_fast", "pcefast-native"},  // 2f623abd
        {"beetle_vb", "beetle-vb-native"},  // 83ed4260
        {"prosystem", "prosystem-native"},  // 8a880142
        {"stella2014", "stella2014-native"},  // 4a7da825
        {"vecx", "vecx-native"},            // 8f671cc9, HAS_GPU=0 both sides
        // N64, THE ONE WITH A DIFFERENCE, said plainly. Same commit, f275caf4,
        // on every platform Cabinet shipped. But Cabinet's build flags do not
        // link on Linux (see docs/PROJECT.md, *mupen64plus: it builds*), so
        // this build is -O3 -ffast-math with the unix branch's RSP/RDP
        // choices where Cabinet's was -Ofast with its own. A state holds the
        // machine's memory and registers, which neither changes; if a state
        // from here refused to load on Cabinet's Apple TV, this line was why.
        //
        // Its SAVE is safer than its state: mupen64plus packs EEPROM, four
        // controller paks, SRAM and flash into one 296960-byte struct at this
        // commit, and the seven N64 saves on the reference server each hold
        // data exactly where their game's chip is.
        {"mupen64plus", "mupen64plus-native"},

        // AND THREE OF THE FIVE THAT HAD SAVES ONLY, the same day, for the
        // same reason: same commit as Cabinet, no patches, no build arguments
        // on either side. Their saves travelled already through saveTag.
        {"opera", "opera-native"},            // a501a278
        {"fbneo_libretro", "fbneo-native"},   // 2444fbe3
        {"beetle_ngp", "ngp-native"},         // a50d5ac2, Cabinet's iOS commit

        // AND THE LAST THREE, BY DECISION, 2026-09-23. MMagTech: every core
        // that is supposed to have states uploads them under the tag Cabinet
        // recognised, "regardless of if it will actually load". A state that
        // does not load on the other device is refused there and costs
        // nothing else; a state that never leaves the console is lost with
        // it. So the tag says which emulator made it, and loading is the
        // other side's question.
        //
        // What is known about each, so a refusal is not a surprise:
        //   beetle_saturn  An Apple TV state (Daytona USA, 2026-08-07) was
        //                  REFUSED here. Cabinet's Apple TV Saturn build was not
        //                  at the commit its manifest pins, and was replaced
        //                  on 2026-08-20, after that state was made. Which of
        //                  the two refused it is not known.
        //   mame2003_plus  Pinned at Cabinet's Mac commit, 21256d24; its Apple
        //                  TV build was at 93159c0c. Never tested: there are no
        //                  MAME states on the reference server.
        //   flycast        Cabinet's build carried unscripted working-tree
        //                  edits, so there is no revision to match. Never
        //                  tested either.
        {"beetle_saturn", "saturn-native"},        // ed549bda
        {"mame2003_plus", "mame2003plus-native"},  // 21256d24
        {"flycast", "flycast-native"},             // a172e000

        // NINTENDO 3DS, IN AZAHAR, BY DECISION, 2026-10-20 (MMagTech: the 3DS
        // gets states like every other handheld). No Cabinet app plays 3DS,
        // so the tag is the emulator's own name, as the separate emulators'
        // save tags are; its saves keep the same tag through saveTag. A state
        // loads only in the Azahar commit that made it (its core/savestate.cpp
        // refuses any other revision), so an emulator update can strand older
        // 3DS states: accepted, docs/PROJECT.md question 50. A refused one is
        // the console's plain "Couldn't load that state". No rewind
        // (rewindAllowed).
        {"azahar", "azahar"},                      // 219d743a, 2126.2
        // MAME 0.289, libretro's own build (docs/decisions/
        // 2026-10-28-prebuilt-mame-core.md). No Cabinet app plays it, so the
        // tag is the emulator's name, as Azahar's is. A state loads only in
        // the MAME that made it; a pin move is taken to break them
        // (docs/decisions/2026-10-28-emulator-updates-and-saves.md).
        {"mame_libretro", "mame"},                 // 5f5a0774, 0.289
        // OpenBOR, in AnyBOR (#819). No Cabinet app plays OpenBOR, so the
        // tag is the emulator's name, as Azahar's is; its saves keep the
        // same tag through saveTag. A state loads only in the AnyBOR build
        // that made it, with the same game (AnyBOR's docs), so a pin move
        // can strand older states, as for MAME. No rewind (rewindAllowed).
        {"anybor", "anybor"},                      // 4e93b1e9, 0.3.0
        // Philips CD-i, in OpenCDi (#821). No Cabinet app plays CD-i, so the
        // tag is the emulator's name, which is also Sigil's for it; its save
        // keeps the same tag through saveTag. A state is OpenCDi's own whole
        // machine and loads only in the OpenCDi that made it, as for MAME.
        {"opencdi", "opencdi"},                    // 12b4a2b4, 0.4.4
        //
        // GameCube and Wii, under the name their saves already travel by. A
        // state is Dolphin's own, for its build and no other, and Dolphin's
        // port takes a wrong one without a word (retro_unserialize always
        // says yes): the risk the player is told of
        // (docs/decisions/2026-12-23-states-on-gamecube-wii-and-ps2.md).
        //
        // THIS NAME AND PCSX2'S WERE READ OFF THE SAVES ALREADY ON THE SERVER,
        // with no `-native`, because Cabinet for Mac tagged its cards that way:
        // "PCSX2 rather than Cabinet, because the format is PCSX2's and another
        // PCSX2 could read it."
        {"dolphin", "dolphin"},
        // PlayStation 2, the same way. PCSX2 refuses a state of another format
        // by itself, and its format moves less often than its version.
        {"pcsx2", "pcsx2"},
    };
    for (const auto& t : kTags)
        if (std::strcmp(t.core, core) == 0) return t.tag;
    return nullptr;
}

bool snapshotsAllowed(const char* core, const std::string& platformSlug) {
    if (!core) return true;
    // NOT TRIFORCE, in the core that plays GameCube: it keeps a player's card
    // and the board's backup out of a state (#618).
    if (std::strcmp(core, "dolphin") == 0 && platformSlug == "triforce") return false;
    // Nor every emulator run as a program of its own, sm2-emu's Model 2,
    // Supermodel's Model 3 and xemu-chihiro's Chihiro among them, whose pause
    // menu has no Save state or Load latest state (MMagTech, 2026-10-29; Chihiro
    // 2026-11-25, #619), Linux Loader's Lindbergh (2026-11-26, #620) and
    // windowsarcadeloader's Windows arcade boards (2026-11-26, #762: a Windows
    // program under Wine cannot be frozen and put back as an emulated machine
    // can), Visual Pinball X's tables (#812: no save states, no mid-game
    // save), and shadPS4, which has none (#710).
    static const char* const kNoSnapshots[] = {"eden", "rpcs3", "xemu",
                                               "xenia", "cemu", "vita3k", "sm2emu",
                                               "supermodel", "xemu-chihiro", "linuxloader",
                                               "windowsarcadeloader", "vpinball", "shadps4",
                                               "xenia-kinect"};
    for (const char* c : kNoSnapshots)
        if (std::strcmp(c, core) == 0) return false;
    return true;
}

bool rewindAllowed(const char* core, const std::string& platformSlug) {
    if (!snapshotsAllowed(core, platformSlug)) return false;
    if (!core) return true;
    // NO REWIND WHERE A STATE TAKES LONGER THAN A FRAME: rewind takes one
    // every half second of play (pace.cpp), and each one holds the frame
    // thread. Azahar's takes 270 to 850 ms on the A9 (measured 2026-10-20,
    // docs/PROJECT.md question 50), which would play a 3DS game at 37% to 65%
    // of its speed; RetroArch's core info marks it "basic", with no rewind
    // either. A list, because asking a core its cost means making a state.
    //
    // AND NO REWIND WHERE IT WOULD KEEP TOO LITTLE: AnyBOR's states are 64 MiB
    // each, so the big OpenBOR games keep about 4 seconds of rewind inside
    // its 192 MiB (Final Fight and Cadillacs, measured on the A9, #819),
    // which is not the rewind every other game has
    // (docs/decisions/2026-12-09-no-rewind-for-openbor.md).
    // Dolphin's hold all of the console's memory, 24 MB on GameCube and 88 MB
    // on Wii before anything else, so they would keep less still; and PCSX2
    // writes each of its own to a file.
    static const char* const kNoRewind[] = {"azahar", "anybor", "dolphin", "pcsx2"};
    for (const char* c : kNoRewind)
        if (std::strcmp(c, core) == 0) return false;
    return true;
}

bool fastForwardAllowed(const char* core, const std::string& platformSlug) {
    if (!snapshotsAllowed(core, platformSlug)) return false;
    // GameCube, Wii and PS2 had none before they had states, and states change
    // nothing about it; PCSX2 also keeps its own pace, which nothing here sets.
    return !core || (std::strcmp(core, "dolphin") != 0 && std::strcmp(core, "pcsx2") != 0);
}

const char* saveTag(const char* core) {
    if (!core) return nullptr;
    // A state tag is always good enough for a save: it is the stricter test of
    // the two, and every core that passes it writes both.
    if (const char* t = emulatorTag(core)) return t;

    // SINCE 2026-09-23 EVERY LIBRETRO CORE WITH STATES HAS A STATE TAG, so
    // every one of them is answered by the line above, and this table is only
    // for the ones with no state tag, the emulators of their own below. Until
    // that day it also held
    // Flycast, 3DO, FBNeo, MAME 2003-Plus, Beetle NGP and Beetle Saturn as
    // saves-only, when their states stayed local; their history is in git and
    // in docs/PROJECT.md, *The save audit*.
    //
    // Whatever the tag, a save's bytes are the emulated machine's own (a VMU,
    // a board's NVRAM, a cartridge's battery), which is why saves could travel
    // before states did.
    struct { const char* core; const char* tag; } kSaveTags[] = {
        // Switch, in Eden. No Cabinet app plays Switch, so there is no row to
        // match and the name is this console's to choose: the emulator's own,
        // as PCSX2's and Dolphin's are. The save is a zip of the game's save folder
        // and the device's, Sigil's unit for Eden (dirsave.h,
        // ZipShape::Switch), travelling the way PSP's does (open question 32,
        // decision D).
        {"eden", "eden"},
        // PlayStation 3, in RPCS3, the same way and for the same reason: no
        // Cabinet app plays it. A zip of the game's save folders.
        {"rpcs3", "rpcs3"},
        // Original Xbox, in xemu: a zip of UDATA/ and TDATA/ off the drive's
        // E:, which drops onto any xemu drive (xboxhdd.h). No Cabinet app
        // plays Xbox either.
        {"xemu", "xemu"},
        // Xbox 360, in Xenia Edge: a zip of Xenia's own content folder, the
        // profile's folder and the game's saves under the one profile ID
        // (x360profile.h), which drops into any Xenia. No Cabinet app plays
        // Xbox 360 either.
        {"xenia", "xenia"},
        // And a game that needs a Kinect, in Xenia's Kinect build: the same
        // folder in the same layout, each person's under their own profile ID
        // (x360profile.h). The same tag, since a game plays in only one of the
        // two, and one Xenia may come to play both
        // (docs/decisions/2026-12-25-kinect-games-in-a-second-xenia.md).
        {"xenia-kinect", "xenia"},
        // Wii U, in Cemu: a zip of the person's `usr/save/00050000/` for the
        // game, `<title>/user/` and `<title>/meta/` in Cemu's own layout, which
        // drops into any Cemu's mlc01. No Cabinet app plays Wii U either.
        {"cemu", "cemu"},
        // PlayStation Vita, in Vita3K: a zip of the person's
        // `ux0/user/00/savedata/` for the game, one folder per save directory
        // the game names (usually its title ID), which drops into any
        // Vita3K's. A real Vita's saves are sealed to that Vita and do not
        // load. No Cabinet app plays the Vita either (docs/PROJECT.md, open
        // question 49).
        {"vita3k", "vita3k"},
        // PlayStation 4, in shadPS4: a zip of the person's `home/1000/savedata/`
        // for the game, its folder by title ID, which drops into any shadPS4
        // user's. No Cabinet app plays PS4, and Sigil has no row for it yet:
        // the shape is the one it gives PS3 and Vita. The emulator's own name.
        {"shadps4", "shadps4"},
        // Sega Model 2, in sm2-emu: a zip of the person's `nvram/` for the
        // game, the board's `<set>.nv` and `<set>.eeprom` as sm2-emu names
        // them, which drop into any sm2-emu's saves folder. No Cabinet app
        // plays Model 2 either (docs/decisions/2026-10-28-model-2-and-model-3.md).
        {"sm2emu", "sm2emu"},
        // Sega Model 3, in Supermodel: a zip of the person's `nvram/` for the
        // game, the board's `<set>.nv` as Supermodel names it, which drops
        // into any Supermodel's NVRAM folder. No Cabinet app plays Model 3.
        {"supermodel", "supermodel"},
        // Sega Chihiro, in xemu-chihiro: the board's `<game>.sav`, the media
        // board's `<game>.dimm` and a player's card, under the emulator's own
        // names, the only one alone as it is and several as a zip with no
        // folders, as RomM takes an arcade save (docs/decisions/
        // 2026-11-25-arcade-saves-in-romms-form.md;
        // SaveForm::aloneAsItIs). They drop into any xemu-chihiro's saves folder,
        // a card into its cards folder. No Cabinet app plays Chihiro, and
        // Sigil has no row for it. The emulator's own name, as Batocera's.
        {"xemu-chihiro", "xemu-chihiro"},
        // Sega Lindbergh, in Linux Loader: the board's `eeprom.bin` (its
        // settings and coin counts) and `sram.bin` (scores and rankings), and
        // a player's card files where a game uses them, under the loader's
        // own names, in RomM's arcade form as Chihiro's (#620). The loader
        // writes both of the board's files at every start, so the save is
        // always a zip with no folders. They drop into any Linux Loader's
        // folder for them. Sigil has no row for Lindbergh. The loader's own
        // name, as Batocera's.
        {"linuxloader", "linuxloader"},
        // Windows arcade boards, in windowsarcadeloader: what the game wrote
        // into its own folder (`game/`: a board's memory, an Unreal game's
        // saves), into its run folder in the Windows setup and into Wine's
        // user folders (`prefix/drive_c/wal/`, `prefix/drive_c/users/`), as
        // one zip of those folders, the way MAME 0.289's and Model 2's
        // travel (#762; standalone_windows.cpp). Another windowsarcadeloader
        // reads them from the same three places. Sigil has no row for these
        // boards. The loader's own name.
        {"windowsarcadeloader", "windowsarcadeloader"},
        // Pinball tables, in Visual Pinball X: what VPX and PinMAME write
        // into the table's folder, under the same paths, as one zip:
        // PinMAME's `pinmame/nvram/` and `pinmame/cfg/` (a ROM table's
        // machine memory and settings) and the script's `user/VPReg.ini`
        // (every table's high scores) (#812; standalone_vpx.cpp). They drop
        // into any VPX table folder. Sigil has no row for pinball. The
        // program's own name, as every program's is (agreed 2026-12-08).
        {"vpinball", "vpinball"},
        //
        // Nintendo 3DS has states, so its save tag comes from emulatorTag
        // above: a zip of the emulated SD card's `Nintendo 3DS` folder
        // (directorySaveRoot), in Azahar's own layout.
    };
    const std::string name = manifestName(core);
    for (const auto& t : kSaveTags)
        if (name == t.core) return t.tag;
    return nullptr;
}

SaveForm saveForm(const char* core, const std::string& slug) {
    SaveForm f;
    if (!core || !saveTag(core)) return f;
    const std::string name = manifestName(core);
    // Sigil's spelling where it differs from this console's name for the
    // core (the Layouts table of Sigil's platforms page, at the commit RomM
    // 5.5.0-beta.2 and beta.3 build in). Sigil has rows for Xbox (`xemu`) and
    // Xbox 360 (`xenia_edge`) since argosy-sigil#25 to #27; RomM's side,
    // rommapp/romm#5646 and #5647, is not in a release yet. Xenia's Kinect build
    // has a name Sigil has no row for, on purpose: its row for Xbox 360 leaves
    // out FFFE07D1, the folder with the player's avatar and achievements, so
    // these saves are kept as they are sent.
    struct { const char* core; const char* sigil; } kNames[] = {
        {"beetle_saturn", "mednafen_saturn"}, {"beetle_ngp", "mednafen_ngp"},
        {"beetle_pce_fast", "mednafen_pce_fast"}, {"beetle_vb", "mednafen_vb"},
        {"fbneo_libretro", "fbneo"}, {"mupen64plus", "mupen64plus_next"},
        {"mame_libretro", "mame"}, {"xenia", "xenia_edge"},
        {"xenia-kinect", "xenia_kinect"},
    };
    f.sigil = name;
    for (const auto& n : kNames)
        if (name == n.core) f.sigil = n.sigil;

    // Where the save lives, as Sigil reads the core's options: what the
    // console sets (coreoptions.cpp, core_ps2.cpp) or what its folders
    // already are. Sega CD's cartridge is named as one every game shares
    // (`4Mbit_cart.brm`, the core's default), but it sits in this game's own
    // folder, so it is asked for per game and comes back as
    // `<game>_4Mbit_cart.brm` in one answer, which the console reads as its
    // cartridge by the name's end (saveFiles).
    if (name == "flycast" && slug == "dc") f.options = {{"reicast_per_content_vmus", "VMU A1"}};
    if (name == "genesis_plus_gx" && slug == "segacd")
        f.options = {{"genesis_plus_gx_system_bram", "per game"},
                     {"genesis_plus_gx_cart_bram", "per game"}};
    if (name == "pcsx2") f.options = {{"pcsx2_shared_memory_cards", "disabled"}};

    // The one profile each of these emulators keeps on this console. Eden's
    // is the folder of the profile standalone_eden.cpp makes (kProfileId,
    // "CabinetOS player", its bytes backwards in hex, as Eden names it); its
    // saves are converted on this console, where Sigil restores into this
    // profile (switchsave.h).
    if (name == "eden") f.profile = "726579616C7020534F74656E69626143";
    if (name == "cemu") f.profile = "80000001";
    if (name == "vita3k") f.profile = "00";
    if (name == "rpcs3") f.profile = "00000001";

    // Chihiro's and Lindbergh's save folders: one file as it is, several as
    // a zip with no folders (SaveForm::aloneAsItIs); each is the board's own
    // memory, written as the board runs (SaveForm::boardMemory).
    if (name == "xemu-chihiro" || name == "linuxloader") f.aloneAsItIs = f.boardMemory = true;
    // Triforce's in the Dolphin core the same way (#618): the board's backup
    // is written at each byte the game changes (EXI_DeviceBaseboard.cpp at
    // our pin), its credits and settings among them. Sigil has no row for
    // Triforce; the core's name goes as it does for GameCube.
    if (name == "dolphin" && slug == "triforce") f.aloneAsItIs = f.boardMemory = true;
    // A TeknoParrot game's in Linux Loader holds folders (`game/`): a zip,
    // as a Windows arcade game's.
    if (name == "linuxloader" && arcadematch::isWindowsSlug(slug)) f.aloneAsItIs = false;
    // A Windows arcade game's save is what the game writes into its own
    // folders as it runs, its board's memory and backup files among them: a
    // zip of those folders, never one file as it is, and written as the
    // board runs (SaveForm::boardMemory).
    if (name == "windowsarcadeloader") f.boardMemory = true;

    // A folder save's place in Sigil's answer (its restore targets) against
    // this console's root for the same folder.
    if (name == "ppsspp") f.answerRoot = "PSP/SAVEDATA/";
    if (name == "azahar") f.answerRoot = "sdmc/Nintendo 3DS/";
    if (name == "dolphin" && slug == "ngc") f.answerRoot = "User/GC/*/Card A/";
    if (name == "dolphin" && slug == "wii") f.answerRoot = "User/Wii/title/";
    if (name == "cemu") f.answerRoot = "mlc01/usr/save/*/";
    if (name == "vita3k") f.answerRoot = "ux0/user/*/savedata/";
    if (name == "rpcs3") f.answerRoot = "dev_hdd0/home/*/savedata/";

    // Sigil names how these emulators' files differ, and RomM hands them over
    // as stored (MMagTech, 2026-11-17). Genesis Plus GX only for the
    // cartridge systems: RomM converts Sega CD.
    f.sameCoreOnly = name == "melonds" || name == "mgba" || name == "picodrive" ||
                     (name == "genesis_plus_gx" && slug != "segacd");
    // The clock beside the battery, and the battery beside the files (#346,
    // step 11).
    f.clock = name == "gambatte";
    f.batteryFirst = name == "beetle_saturn" && slug == "saturn";
    return f;
}

SaveCheck batteryCheck(const std::string& slug) {
    SaveCheck c;
    // pcsx_rearmed's battery is memory card 1, a raw card: 128 KB, `MC` first
    // (Sigil's psx page, a raw card).
    if (slug == "psx") {
        c.sizes = {131072};
        c.mark = "MC";
    }
    // Beetle Saturn's battery is the internal backup memory, as the libretro
    // save method has it (coreoptions.cpp): 32 KB, formatted with its name.
    if (slug == "saturn") {
        c.sizes = {32768};
        c.mark = "BackUpRam Format";
    }
    // mupen64plus-next's battery is every kind of N64 save in one struct, the
    // same 296960 bytes for every game at our pin (savetable.cpp, emulatorTag).
    if (slug == "n64") c.sizes = {296960};
    // OpenCDi's battery is the CD-i's NVRAM, the MK48T08's 8 KB, one per
    // game (opencdi_nvram_mode per_game, coreoptions.cpp). It ends in the
    // chip's clock, so it carries no mark of its own. 32 KB only on the
    // Mono-IV board, which the console never picks.
    if (slug == "philips-cd-i") c.sizes = {8192};
    return c;
}

const char* gameCubeRegion(const std::string& titleId) {
    const std::string code = wii::codeFromTitleId(titleId);
    if (code.size() != 4) return nullptr;
    switch (code[3]) {
        case 'E': case 'B': case 'N':
            return "USA";
        case 'J': case 'W': case 'K': case 'Q': case 'T':
            return "JAP";
        case 'D': case 'F': case 'H': case 'I': case 'L': case 'M': case 'P': case 'R':
        case 'S': case 'U': case 'V': case 'X': case 'Y': case 'Z':
            return "EUR";
    }
    return nullptr;
}

const char* directorySaveRoot(const char* core, const std::string& platformSlug,
                              const std::string& titleId) {
    if (!core) return nullptr;
    if (manifestName(core) == "ppsspp") return "PSP/SAVEDATA";
    if (manifestName(core) == "azahar") return "Azahar/sdmc/Nintendo 3DS";
    if (manifestName(core) == "mame_libretro") return "mame";
    if (manifestName(core) == "anybor") return "AnyBOR";
    if (manifestName(core) == "dolphin" && platformSlug == "wii")
        return wii::isMiiChannel(titleId) ? "User/Wii" : "User/Wii/title";
    if (manifestName(core) == "dolphin" && platformSlug == "triforce") return "User/Triforce";
    if (manifestName(core) == "dolphin" && platformSlug == "ngc") {
        const char* region = gameCubeRegion(titleId);
        if (!region) return nullptr;
        if (std::strcmp(region, "USA") == 0) return "User/GC/USA/Card A";
        if (std::strcmp(region, "JAP") == 0) return "User/GC/JAP/Card A";
        return "User/GC/EUR/Card A";
    }
    return nullptr;
}

bool inDirectorySave(const char* core, const std::string& platformSlug,
                     const std::string& titleId, const std::string& relPath) {
    // GameCube: the saves Dolphin keeps in the folder, and only those. A save
    // deleted in a game is renamed `.gci.deleted`, not removed
    // (GCMemcardDirectory), and must not travel as if it were still there.
    if (core && manifestName(core) == "dolphin" && platformSlug == "ngc") {
        const std::string ext = ".gci";
        return relPath.find('/') == std::string::npos && relPath.size() > ext.size() &&
               relPath.compare(relPath.size() - ext.size(), ext.size(), ext) == 0;
    }
    // MAME 0.289: the board's memory and the game's high scores. Not `cfg/`,
    // its own settings; not `diff/`, a hard disk's changes; not the high-score
    // plugin's own settings beside the scores (savetable.h).
    if (core && manifestName(core) == "mame_libretro") {
        const std::string hi = ".hi";
        return relPath.compare(0, 6, "nvram/") == 0 ||
               (relPath.compare(0, 8, "hiscore/") == 0 && relPath.size() > hi.size() &&
                relPath.compare(relPath.size() - hi.size(), hi.size(), hi) == 0);
    }
    // An Xbox 360 game that needs a Kinect: never the faces its emulator saves
    // (`nui/`, which no save folder holds; standalone_kinect.cpp), nor the pack
    // of avatar parts some games' discs install into the shared profile, which
    // is Microsoft's and comes off the disc again.
    if (core && manifestName(core) == "xenia-kinect")
        return relPath.compare(0, 4, "nui/") != 0 &&
               relPath.compare(0, 26, "0000000000000000/FFFE07DF/") != 0;
    // OpenBOR: what each game writes in `<game>/<build>/Saves/` (its
    // progress, scores and settings), and not the learned `.obor_peak_*`
    // files AnyBOR keeps there, the game's logs and screenshots beside it,
    // or AnyBOR's unpacking (`AnyBOR-cache/`, beside the root) (#819).
    if (core && manifestName(core) == "anybor") {
        const size_t game = relPath.find('/');
        const size_t build = game == std::string::npos ? game : relPath.find('/', game + 1);
        if (game == 0 || build == std::string::npos || build == game + 1 ||
            relPath.compare(build, 7, "/Saves/") != 0)
            return false;
        const std::string file = relPath.substr(relPath.find_last_of('/') + 1);
        return !file.empty() && file.compare(0, 11, ".obor_peak_") != 0;
    }
    // Triforce (#618): a player's cards, the board's backup and the media
    // board's memory, as the Dolphin core names them after the game's id
    // (`tricard_GNLE82.bin`, `tricard_<id>_slot1.bin`, `tribackup_<id>.bin`,
    // `tridimm_<id>.bin`), at the folder's top. Not the network settings and
    // the media check every game shares (`trinetcfg.bin`, `trinetctrl.bin`,
    // `triextra.bin`), the media board's `backup_<id>.bin`, which it writes
    // and never reads, the stand-in backup it writes when the real one will
    // not open (`tribackup_tmp_<random><id>.bin`), nor the BIOS
    // (dolphinprep.cpp, prepareTriforce). The core's names are checked as it
    // builds (cores/build-core.sh, dolphin).
    if (core && manifestName(core) == "dolphin" && platformSlug == "triforce") {
        auto starts = [&](const char* b) { return relPath.compare(0, std::strlen(b), b) == 0; };
        const std::string bin = ".bin";
        return relPath.find('/') == std::string::npos && relPath.size() > bin.size() &&
               relPath.compare(relPath.size() - bin.size(), bin.size(), bin) == 0 &&
               (starts("tricard_") || (starts("tribackup_") && !starts("tribackup_tmp_")) ||
                starts("tridimm_"));
    }
    // Chihiro: the board's backup, the media board's and a player's card, as
    // xemu-chihiro names them, and not the temporary file it writes each
    // through (standalone_chihiro.cpp).
    if (core && manifestName(core) == "xemu-chihiro") {
        auto ends = [&](const char* e) {
            const size_t n = std::strlen(e);
            return relPath.size() > n && relPath.compare(relPath.size() - n, n, e) == 0;
        };
        return relPath.find('/') == std::string::npos && (ends(".sav") || ends(".dimm") ||
                                                          ends(".bin"));
    }
    // Lindbergh: what the loader writes into the person's folder for the
    // game, the board's two files and a player's cards, all at its top; and
    // a TeknoParrot game's layer over its folder, `game/`, less what is no
    // save, by the Windows arcade games' rule (standalone_lindbergh.cpp).
    if (core && manifestName(core) == "linuxloader")
        return relPath.find('/') == std::string::npos ||
               (relPath.compare(0, 5, "game/") == 0 &&
                cab::standalone::windowsSaveFile(relPath));
    // Windows arcade boards: what the game wrote under this person's two
    // layers, and nothing Wine or the loader wrote there for itself
    // (standalone_windows.cpp).
    if (core && manifestName(core) == "windowsarcadeloader")
        return cab::standalone::windowsSaveFile(relPath);
    // PS4: a game's saves, not the mark of one left open
    // (standalone_shadps4.cpp).
    if (core && manifestName(core) == "shadps4") return cab::standalone::shadps4SaveFile(relPath);
    // Pinball: PinMAME's machine memory and settings, and the script's high
    // scores, and nothing else the table's folder holds (standalone_vpx.cpp).
    if (core && manifestName(core) == "vpinball")
        return relPath.compare(0, 14, "pinmame/nvram/") == 0 ||
               relPath.compare(0, 12, "pinmame/cfg/") == 0 || relPath == "user/VPReg.ini";
    if (!core || manifestName(core) != "dolphin" || platformSlug != "wii") return true;
    // The Mii Channel's root is `User/Wii`: its Mii list, and under `title/`
    // the same rule as every other game.
    std::string rel = relPath;
    if (wii::isMiiChannel(titleId)) {
        if (rel == wii::kMiiDatabase) return true;
        if (rel.compare(0, 6, "title/") != 0) return false;
        rel.erase(0, 6);
    }
    // `<8 hex>/<8 hex>/data/...`, and not the system's own titles.
    auto hex8 = [&](size_t at) {
        if (rel.size() < at + 9 || rel[at + 8] != '/') return false;
        for (size_t i = at; i < at + 8; ++i)
            if (!std::isxdigit(static_cast<unsigned char>(rel[i]))) return false;
        return true;
    };
    return hex8(0) && hex8(9) && rel.compare(0, 9, "00000001/") != 0 &&
           rel.compare(18, 5, "data/") == 0;
}

const SaveFile* bareFile(const std::vector<SaveFile>& files, const std::string& name) {
    auto ending = [](const std::string& path) {
        const std::string file = path.substr(path.find_last_of('/') + 1);
        const size_t dot = file.find_last_of('.');
        return dot == std::string::npos ? std::string() : file.substr(dot);
    };
    const std::string end = ending(name);
    for (const SaveFile& f : files)
        if (!end.empty() && f.region != "cart" && ending(f.path) == end) return &f;
    return files.empty() || files.front().region == "cart" ? nullptr : &files.front();
}

bool needsBios(const std::string& slug) {
    return slug == "3do" || slug == "saturn" || slug == "segacd" || slug == "ps2" ||
           slug == "turbografx-cd" || slug == "triforce";
}

FirmwareAliases firmwareAliases(const std::string& slug, const std::string& fsSlug) {
    // Sizes and names taken from the reference implementation's own table,
    // which was built against real hardware, and checked against what the
    // reference server actually serves.

    // Saturn: Japan and NA/EU, 512 KB. THE ONE THAT WAS BROKEN — the server
    // calls it `saturn_bios.bin` and the core opens `sega_101.bin`. Both names
    // go down because Beetle Saturn chooses between them from the disc's own
    // region code at load time.
    if (slug == "saturn")
        return {524288, {"sega_101.bin", "mpr-17933.bin"}, nullptr};

    // Sega CD: NTSC-U, PAL and NTSC-J, a fixed 128 KB boot ROM. The reference
    // server already uses these names, so this row changes nothing there and
    // exists for the server that does not.
    if (slug == "segacd")
        return {131072, {"bios_CD_U.bin", "bios_CD_E.bin", "bios_CD_J.bin"}, nullptr};

    // TurboGrafx-CD: Beetle PCE Fast defaults to System Card 3, 256 KB.
    if (slug == "turbografx-cd")
        return {262144, {"syscard3.pce"}, nullptr};

    // 3DO: every retail BIOS Opera knows is exactly 1 MB, and one name is
    // enough because Opera does not scan by region — it opens exactly the file
    // `opera_bios` names, and optionOverrides always answers `panafz10.bin`.
    // So whatever 1 MB firmware the platform carries is staged under the one
    // name the core will be told to load, and the weak joint that comment
    // warns about is closed.
    if (slug == "3do")
        return {1048576, {"panafz10.bin"}, nullptr};

    // Dreamcast: the name already matches, and the DIRECTORY does not.
    // Flycast reads the boot ROM from `dc/` inside the system directory, and
    // when it is not there it falls back to its own HLE BIOS silently — so a
    // console can look entirely healthy while running an approximation of the
    // machine. Copied rather than moved: a flat `bios/dc_boot.bin` is what
    // RomM sent and what anyone looking would expect to find.
    if (slug == "dc")
        return {2097152, {"dc_boot.bin"}, "dc"};

    // Triforce: the board's BIOS, `segaboot.gcm`, 2 MB, under the one name
    // the Dolphin core opens (#618). It reads it from the person's own
    // `User/Triforce/`, so the start copies it on from `bios/`
    // (dolphinprep.cpp, prepareTriforce).
    if (slug == "triforce")
        return {2097152, {"segaboot.gcm"}, nullptr};

    return {};
}

std::vector<SaveFile> saveFiles(const std::string& slug, const std::string& core,
                                const std::string& fileName, bool arcade) {
    // Straight out of the audit's per-platform table, and each row was read
    // off the core that writes it rather than guessed. docs/PROJECT.md, *The
    // save audit*, has the evidence for every line.
    //
    // Nothing here is keyed on the core, because a core is not a platform:
    // genesis_plus_gx appears once, for Sega CD, and the same core running a
    // Master System cartridge has a real battery this console already syncs.
    // Arcade is the exception, below.
    const size_t dot = fileName.find_last_of('.');
    const std::string stem = dot == std::string::npos ? fileName : fileName.substr(0, dot);

    // Arcade. The emulators disagree about both the folder and the
    // extension and their contents are not interchangeable, which is exactly
    // why this keeps them apart instead of treating "the arcade save" as one
    // thing. The stem is the set name — `lethalen`, `smashtv` — because that
    // is what the core was handed; see the note in launch_routes.cpp about why an
    // arcade entry keeps the server's own file name.
    //
    // BY THE EMULATOR THE GAME'S ZIP PICKED (arcadematch.h), not by its
    // folder, which says nothing about which file a game writes. First, so a
    // Naomi zip in Dreamcast's folder is a board's save, not a VMU.
    //
    // EVERY FILE OF THE BOARD'S THAT IS THE GAME'S SAVE (#353): its memory, its
    // high scores and a player's card, which is what Sigil's arcade page counts
    // as one, with Sigil's files for FinalBurn Neo and MAME 2003-Plus. An
    // emulator's own settings (`cfg/`) and a hard disk's changes (`diff/`) are
    // not. They travel as RomM has an arcade save travel, the emulator's own
    // files under their own names (docs/decisions/
    // 2026-11-25-arcade-saves-in-romms-form.md). THE FIRST IS THE ONE THAT
    // TRAVELLED ALONE BEFORE, so a save from then is still read as it, and the
    // rest are no row's from before save channels (SaveFile::region).
    if (arcade) {
        std::vector<SaveFile> out;
        auto add = [&out](const std::string& path) {
            SaveFile f;
            f.path = path;
            f.unitName = path.substr(path.find_last_of('/') + 1);
            if (!out.empty()) f.region = "beside";
            f.untouched = Untouched::Uniform;
            // Every arcade board's files are written as the game closes: MAME
            // 2003-Plus in mame_done, FinalBurn Neo in retro_unload_game,
            // Flycast in Emulator::stop (and whenever a state is made).
            f.writtenAtClose = true;
            out.push_back(std::move(f));
        };
        if (core == "mame2003_plus") {
            // ONE DIRECTORY DEEPER THAN THE REFERENCE IMPLEMENTATION SAYS, and
            // this was measured rather than carried across. Cabinet wrote
            // `nvram/<stem>.nv` straight under the save directory; MAME
            // 2003-Plus as this console builds and drives it puts its whole
            // working tree under a `mame2003-plus/` folder first, so the file
            // is `mame2003-plus/nvram/lethalen.nv`. Confirmed twice on the
            // test VM, 2026-09-19: by running Lethal Enforcers and reading the
            // directory afterwards, and by the orphaned NVRAM the old flat
            // save pile left behind, which sits at exactly that path.
            //
            // Placing it at the reference's path is not a harmless miss. The
            // core does not find it, bootstraps a fresh image instead, and
            // writes that — so the restore silently does nothing and a
            // capture aimed at the same wrong path finds nothing either. That
            // is what the first run of this did.
            add("mame2003-plus/nvram/" + stem + ".nv");
            add("mame2003-plus/hi/" + stem + ".hi");
        } else if (core == "fbneo_libretro") {
            // The board's memory, its EEPROM where the board keeps one, and
            // the high scores FinalBurn Neo itself keeps (launch.cpp).
            add("fbneo/" + stem + ".fs");
            add("fbneo/" + stem + ".nv");
            add("fbneo/" + stem + ".hi");
        } else if (core == "flycast") {
            // `reicast/<the zip's own name>` and an ending, named after the
            // whole file it was handed (hostfs::getArcadeFlashPath at our pin;
            // cores/build-core.sh stops when one moves): the board's memory,
            // Atomiswave's second, the I/O board's EEPROM, and a player's card
            // in a game with a card reader or one a player.
            for (const char* end : {".nvmem", ".nvmem2", ".eeprom", ".card", "-p1.card", "-p2.card"})
                add("reicast/" + fileName + end);
        }
        // MAME 0.289's names are the board's to choose, so its save is a
        // folder (directorySaveRoot).
        return out;
    }

    // Dreamcast. Flycast never answers RETRO_MEMORY_SAVE_RAM (its own
    // retro_get_memory_data answers RETRO_MEMORY_SYSTEM_RAM only) and keeps
    // the card as a file. ONE CARD PER GAME, IN THE GAME'S SAVE FOLDER
    // (MMagTech, 2026-11-17; #346, step 8): `reicast_per_content_vmus` =
    // `VMU A1` (coreoptions.cpp), the row Sigil gives a card that holds one
    // game, so RomM hands another app's save back in one answer. Until then
    // the card was the system directory's shared `dc/vmu_save_A1.bin`,
    // copied in for each session. A card is 128 KB of 512-byte blocks whose
    // root, block 255, starts with sixteen 0x55 bytes.
    if (slug == "dc") {
        SaveFile vmu;
        vmu.path = stem + ".A1.bin";
        vmu.captureSuffix = ".A1.bin";
        vmu.untouched = Untouched::VmuDirectory;
        vmu.coreNamesItself = true;
        vmu.fromFormerCopy = true;
        vmu.check = {{131072}, std::string(16, '\x55'), 255 * 512, false};
        return {vmu};
    }

    // Sega CD, and it is TWO regions rather than one. Games prefer the
    // external RAM cartridge when it is present, so a console that treated
    // "the .brm" as one thing would have one of them overwrite the other —
    // which is why the scan excludes `cart.brm` and the cartridge gets its own
    // row. `4Mbit_cart.brm` is fixed by the core's own defaults for cart_bram
    // and cart_size; per-game separation already comes from the save directory.
    if (slug == "segacd") {
        // Genesis Plus GX writes both in retro_unload_game (bram_save).
        SaveFile internal;
        internal.writtenAtClose = true;
        internal.path = stem + ".brm";
        internal.captureSuffix = ".brm";
        internal.captureExclude = "cart.brm";
        internal.untouched = Untouched::SegaCDBackup;
        // Both end in the format's own block: `SEGA_CD_ROM` 32 bytes from
        // the end, `RAM_CARTRIDGE___` the last 16. The internal memory is
        // 8 KB; the cartridge the core's default 4 Mbit, 512 KB.
        const std::string format = std::string("SEGA_CD_ROM\0\1\0\0\0RAM_CARTRIDGE___", 32);
        internal.check = {{8192}, format, 32, true};
        SaveFile cart;
        cart.writtenAtClose = true;
        cart.path = "4Mbit_cart.brm";
        cart.captureSuffix = "cart.brm";
        cart.region = "cart";
        cart.untouched = Untouched::SegaCDBackup;
        cart.check = {{524288}, format, 32, true};
        return {internal, cart};
    }

    // SATURN'S BACKUP CARTRIDGE, beside its own memory, which is the battery
    // Beetle Saturn exposes (#346, step 11; SaveForm::batteryFirst). Beetle
    // Saturn writes `<what it was handed>.bcr` itself (MDFN_MakeFName,
    // MDFNMKF_CART), a 512 KB cartridge, reads it once as the game is built,
    // and writes it again about three seconds after the game writes to it
    // and as the game closes (SS_SaveCartNV, libretro.c's flush at our pin):
    // not only at the close, so the save's picture and a game that never
    // ended both see it. Found by its end, as RomM's answer names it after
    // RomM's file.
    if (slug == "saturn") {
        SaveFile cart;
        cart.path = stem + ".bcr";
        cart.captureSuffix = ".bcr";
        cart.region = "cart";
        cart.untouched = Untouched::SaturnCartridge;
        cart.check = {{524288}, "BackUpRam Format", 0, false};
        cart.unitName = "cart.ram";
        return {cart};
    }

    if (slug == "neo-geo-pocket-color") {
        // Beetle NGP writes it in rom_unload (flash_commit).
        SaveFile f;
        f.writtenAtClose = true;
        f.path = stem + ".flash";
        f.captureSuffix = ".flash";
        // NeoPop's flash file starts with its id, 0x0053 (flash.cpp's
        // FlashFileHeader); its length is the game's.
        f.check = {{}, std::string("\x53\x00", 2), 0, false};
        return {f};
    }

    // melonDS writes `<content basename>.sav` through its own SRAM manager, 2
    // to 3 s after the game last wrote it, and again at unload through our
    // patch (cores/build-core.sh, the melonds block).
    if (slug == "nds") {
        SaveFile f;
        f.path = stem + ".sav";
        f.captureSuffix = ".sav";
        // A cartridge's memory is a power of two, 512 bytes to 32 MB.
        // DeSmuME's file is 122 bytes longer (Sigil's nds page), which this
        // refuses.
        for (size_t n = 512; n <= (32u << 20); n *= 2) f.check.sizes.push_back(n);
        return {f};
    }

    // Opera writes to a fixed nested path rather than a flat suffix-named
    // file, so this one is exact in both directions.
    if (slug == "3do") {
        // Opera writes it in retro_unload_game (opera_lr_nvram_save).
        SaveFile f;
        f.writtenAtClose = true;
        f.path = "opera/shared/nvram.0.srm";
        f.untouched = Untouched::ThreeDONvram;
        // 32 KB, starting with the volume label Opera formats it with.
        f.check = {{32768}, std::string("\x01\x5a\x5a\x5a\x5a\x5a", 6), 0, false};
        return {f};
    }

    // PlayStation 2. The console's PCSX2 host is handed one card, `<stem>.ps2`
    // in the save directory (core_ps2.cpp, startPs2Game), which is already
    // per game. Never a shared `Mcd001.ps2`, the arrangement Cabinet for Mac
    // rejected in as many words ("a shared card belongs to no rom in
    // particular"). A card from before save channels is on RomM under the
    // Mac's name for it, `cabinet-<rom id>.ps2`, which the region reads.
    if (slug == "ps2") {
        SaveFile f;
        f.path = stem + ".ps2";
        f.captureSuffix = ".ps2";
        f.region = "ps2";
        f.untouched = Untouched::Ps2Format;
        // An 8 MB card with its error-correcting bytes, as PCSX2 and Sigil
        // keep it, formatted with its name.
        f.check = {{8650752}, "Sony PS2 Memory Card Format ", 0, false};
        return {f};
    }

    // GameCube is not in this class any more (#344): Dolphin keeps one `.gci`
    // file per save in its own folder, and they travel as a directory save.
    // See directorySaveRoot.
    //
    // PSP is in this class too and is already built, as a tree rather than a
    // file. directorySaveRoot above is its entry.
    return {};
}

}  // namespace catalog
