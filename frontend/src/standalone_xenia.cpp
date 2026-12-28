// Xbox 360, through Xenia Edge in the image: the controller list and no kept
// settings file before every start (prepareXenia), the profile named for this
// person and the game's update and DLC once their saves are down
// (xeniaBeforeStart), and Edge's settings, all on its command line
// (xeniaArgs). Moved out of standalone.cpp in the
// restructure (#398).

#include "standalone_internal.h"

#include "gpu.h"
#include "storage.h"
#include "updates.h"
#include "vpad.h"
#include "x360profile.h"
#include "xex.h"

#include <sigil.h>

#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace cab::standalone::detail {

namespace {

// --- A game's update and DLC (#181) -------------------------------------------
//
// XENIA TAKES THE FIRST UPDATE IN ITS FOLDER BY NAME, whatever its version, and
// skips one made for another edition (measured 2026-11-24, Gears of War 2 and
// the Forzas, early-test-results.md). So the console hands it exactly one: the
// newest made for this game and this edition, read from inside each file, never
// from its name. The game's title and media ID come from its own default.xex;
// an update's from the patch inside it, the media ID 0 when it fits every
// edition. DLC is every package of the game's title.

// The game's title and media ID, from its own default.xex (xex.h). A .zar (a
// packed game folder) gives its title through Sigil, which opens it, and no
// media ID, so any edition's update of the title fits it.
bool gameIds(const std::string& path, xex::Header* out) {
    if (endsWithNoCase(path, ".zar")) {
        sigil_options opts{};
        opts.struct_version = SIGIL_OPTIONS_V1;
        sigil_result r{};
        r.struct_version = SIGIL_RESULT_V4;
        if (sigil_extract_from_path(path.c_str(), SIGIL_PLATFORM_XBOX360, &opts, &r) != SIGIL_OK ||
            !r.title_id[0])
            return false;
        out->title = static_cast<uint32_t>(std::strtoul(r.title_id, nullptr, 16));
        out->media = 0;
        return out->title != 0;
    }
    uint64_t size = 0;
    ReadFn read;
    return xex::openFile(path, &size, &read) && xex::gameHeader(size, read, out);
}

// The package at `path`, an update or DLC (xex.h).
bool readPackage(const std::string& path, xex::Package* out) {
    uint64_t size = 0;
    ReadFn read;
    return xex::openFile(path, &size, &read) && xex::package(size, read, out);
}

// Puts this game's update and DLC where Xenia looks, under the shared
// profile's content (0000000000000000/<title>/000B0000 and /00000002), as
// LINKS to the files in the game's folder: Xenia follows them (measured
// 2026-11-24), and the save walk skips links (dirsave.cpp), so a 4 GB update
// never rides in a save. Links left from an earlier start go first, so a
// removed update or DLC is gone from the game too. Returns which update it
// handed over, for updates::noteSaveUpdate.
std::string linkExtras(const std::string& entryPath, const std::string& content) {
    struct stat st;
    const bool folder = ::stat(entryPath.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
    std::string game;
    for (const std::string& f : folder ? listDir(entryPath) : std::vector<std::string>{}) {
        const std::string p = entryPath + "/" + f;
        if (f[0] != '.' && isFile(p) &&
            (endsWithNoCase(f, ".iso") || endsWithNoCase(f, ".xex") || endsWithNoCase(f, ".zar")))
            game = p;
    }
    xex::Header ids;
    const bool known = !game.empty() && gameIds(game, &ids);
    const std::string shared = content + "/0000000000000000";
    for (const std::string& t : listDir(shared))
        for (const char* kind : {"/000B0000", "/00000002"})
            for (const std::string& f : listDir(shared + "/" + t + kind)) {
                const std::string p = shared + "/" + t + kind + "/" + f;
                if (::lstat(p.c_str(), &st) == 0 && S_ISLNK(st.st_mode)) ::unlink(p.c_str());
            }
    if (!folder) return "no update file";
    if (!game.empty() && !known)
        updates::say(entryPath, "", "the game's own title could not be read, so every update and DLC "
                                    "is taken as its own");
    // One line per file in the log (updates::say), once the newest is known.
    std::vector<std::pair<std::string, std::string>> said;   // file, what
    std::string pick;
    xex::Package best;
    for (const std::string& f : listDir(entryPath + "/update")) {
        xex::Package p;
        const std::string rel = "update/" + f;
        const std::string path = entryPath + "/" + rel;
        if (f[0] == '.') continue;
        if (!readPackage(path, &p) || p.kind != 0xB0000) {
            said.emplace_back(rel, "left out: not an update package the console can read");
            continue;
        }
        if (known && p.ids.title != ids.title) {
            said.emplace_back(rel, "left out: for another game (title " + xex::hex8(p.ids.title) +
                                       ", this game is " + xex::hex8(ids.title) + ")");
            continue;
        }
        if (known && p.ids.media != 0 && ids.media != 0 && p.ids.media != ids.media) {
            said.emplace_back(rel, "left out: for another edition (media " + xex::hex8(p.ids.media) +
                                       ", this game's is " + xex::hex8(ids.media) + ")");
            continue;
        }
        said.emplace_back(rel, "update, version " + xex::hex8(p.ids.to));
        if (pick.empty() || p.ids.to > best.ids.to) {
            pick = path;
            best = p;
        }
    }
    const uint32_t title = known ? ids.title : best.ids.title;
    if (!pick.empty()) {
        const std::string dir = shared + "/" + xex::hex8(title) + "/000B0000";
        storage::makeDirs(dir);
        storage::pointAt(dir + "/" + pick.substr(pick.find_last_of('/') + 1), pick);
    }
    for (const std::string& f : listDir(entryPath + "/dlc")) {
        xex::Package p;
        const std::string rel = "dlc/" + f;
        const std::string path = entryPath + "/" + rel;
        if (f[0] == '.') continue;
        if (!readPackage(path, &p) || p.kind != 0x2) {
            said.emplace_back(rel, "left out: not a DLC package the console can read");
            continue;
        }
        if (title != 0 && p.ids.title != title) {
            said.emplace_back(rel, "left out: for another game (title " + xex::hex8(p.ids.title) +
                                       ", this game is " + xex::hex8(title) + ")");
            continue;
        }
        const std::string dir = shared + "/" + xex::hex8(p.ids.title) + "/00000002";
        storage::makeDirs(dir);
        storage::pointAt(dir + "/" + f, path);
        said.emplace_back(rel, "used: DLC");
    }
    for (auto& [rel, what] : said) {
        if (what.rfind("update, ", 0) == 0)
            what = (entryPath + "/" + rel == pick ? "used: the newest " : "left out: not the newest, ") + what;
        updates::say(entryPath, rel, what);
    }
    return pick.empty() ? "no update file"
                        : "update version " + xex::hex8(best.ids.to) + " (" +
                              pick.substr(pick.find_last_of('/') + 1) + ")";
}

}  // namespace

// --- Xbox 360 (Xenia Edge) --------------------------------------------------
//
// Decided with MMagTech 2026-09-29, issue #192, open question 34: Edge as it
// ships, never patched; one profile ID on every console for good
// (x360profile.h), named for the person on Home; the person's saves written
// straight into their own folder for the game, as Eden's are.
//
// WHERE THINGS ARE. Edge's storage root is its home here, shared by every
// game and person: its shader cache and the game-scratch `cache` folders,
// none of which is progress. Its CONTENT ROOT, where the profile and the
// saves live, is `<saveDir>/content`: this person's folder for this game.
// So two people and two games never share one, nothing is copied in or out
// around a game, and the zip that travels is Xenia's own layout,
// `<XUID>/...` and `0000000000000000/...`, which drops into any Xenia.
//
// WHY THE WHOLE PROFILE FOLDER TRAVELS. A game's own GPD (achievements, and
// the settings some games keep there) is rewritten empty at start unless the
// profile's dashboard GPD, FFFE07D1.gpd, lists that game (user_profile.cc);
// measured on the A9: 41,780 bytes became 35,208. Both sit in the profile
// folder, which is in the content root, so they come down together.

std::string xeniaContent(const std::string& saveDir) { return saveDir + "/content"; }

bool prepareXenia(const Emulator& e, const std::string& saveDir, std::string* err) {
    const std::string dir = home(e);
    storage::makeDirs(dir);
    storage::makeDirs(xeniaContent(saveDir));
    // EACH PLAYER'S CONTROLLER, BY NAME, as for xemu: Edge binds slots to
    // these SDL GUIDs (`--slot_bindings_passthrough`) and never sees a real
    // pad (Run::start).
    std::string db;
    for (int p = 0; p < cab::vpad::kMaxPlayers; ++p) db += cab::vpad::sdlMapping(p) + "\n";
    if (!writeFile(dir + "/gamecontrollerdb.txt", db)) {
        *err = "could not write Xenia's controller list";
        return false;
    }
    // THE CONSOLE'S SETTINGS ARE ALL ON THE COMMAND LINE (Run::start), so the
    // settings file Edge writes back is thrown away before every start and
    // nothing it kept from last time can differ.
    ::unlink((dir + "/xenia-edge.config.toml").c_str());
    return true;
}

// What beforeStart does for Edge, once this person's saves are down.
bool xeniaBeforeStart(const std::string& entryPath, const std::string& saveDir,
                      const std::string& player, const std::string& xuid, std::string* err) {
    updates::noteSaveUpdate(saveDir, linkExtras(entryPath, xeniaContent(saveDir)));
    // AFTER the save came down, which may hold a profile file of its own
    // from another console or an older name: this one is who is here.
    const std::string tag = x360profile::gamertag(player);
    if (!x360profile::writeAccount(x360profile::accountPath(xeniaContent(saveDir), xuid),
                                   tag, err)) {
        ::unlink((saveDir + "/" + kPlayingNote).c_str());
        return false;
    }
    std::fprintf(stderr, "[x360] signed in as %s (%s)\n", tag.c_str(), xuid.c_str());
    return true;
}

// Whether linkExtras put an update in this content root, where Edge looks.
static bool updateLinked(const std::string& content) {
    const std::string shared = content + "/0000000000000000";
    for (const std::string& title : listDir(shared))
        if (!listDir(shared + "/" + title + "/000B0000").empty()) return true;
    return false;
}

// Run::start's arguments for Edge, in the order standalone_internal.h states:
// `content` is its content root, `own` the settings only one of its two builds
// is given.
void edgeArgs(std::vector<std::string>& full, const std::string& dir, const std::string& content,
              const std::string& logPath, quality::Level level, const std::string& romPath,
              const std::string& xuid, const std::vector<std::string>& own) {
    // ONLY THE VIRTUAL CONTROLLERS, as for xemu: Edge's menus read
    // what is bound to a slot, and its slots auto-bind whatever SDL
    // shows it. SDL's own hint, no patch. GTK on gamescope's Xwayland.
    full.insert(full.end() - 1, "SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT=" + cab::vpad::sdlIds());
    full.insert(full.end() - 1, "GDK_BACKEND=x11");
    std::string slots;
    for (int p = 0; p < 4; ++p) {
        if (p) slots += ';';
        if (p < cab::vpad::count()) slots += cab::vpad::sdlGuid(p);
    }
    const int gpu = cab::gpu::vulkan().deviceIndex;
    // The settings the A9 measurement ran with (Batocera's), the
    // integration's own, and nothing else. Names are Edge's cvars.
    for (const std::string& a : std::vector<std::string>{
             "--storage_root=" + dir,
             "--content_root=" + content,
             "--log_file=" + logPath,
             "--log_to_stdout=false",
             "--logged_profile_slot_0_xuid=" + xuid,
             "--fullscreen=true",
             // Vulkan on the GPU the console chose, never llvmpipe.
             "--gpu=vulkan",
             "--vulkan_device=" + std::to_string(gpu),
             "--discord=false",
             // Guide is the console's pause menu; no mouse menu.
             "--guide_button=false",
             "--disable_game_window_mouse=true",
             // Arcade games as the full game, not the trial.
             "--license_mask=1",
             "--mappings_file=" + dir + "/gamecontrollerdb.txt",
             "--slot_bindings_passthrough=" + slots,
             "--occlusion_query=fast",
             "--async_shader_compilation=true",
             "--protect_zero=false",
             // VSYNC ON (#209, MMagTech 2026-10-04). Edge has no vsync
             // setting: it takes the first present mode allowed of
             // immediate, mailbox, relaxed FIFO, FIFO, and under
             // gamescope got mailbox, which loses frames (#226). With
             // the first three off it is plain FIFO, vsync.
             "--vulkan_allow_present_mode_immediate=false",
             "--vulkan_allow_present_mode_mailbox=false",
             "--vulkan_allow_present_mode_fifo_relaxed=false",
         })
        full.push_back(a);
    // A GAME WITH NO UPDATE ON ROMM starts with no word about it: with this on,
    // Edge shows "An update exists for this game but none is installed" over
    // every start of a game it knows one for (#890).
    if (!updateLinked(content)) full.push_back("--apply_title_update=false");
    full.insert(full.end(), own.begin(), own.end());
    // PICTURE QUALITY (#63), and the game last.
    for (const std::string& a : quality::xenia(level)) full.push_back(a);
    full.push_back(romPath);
}

// The ordinary build's. An emulator quits on a setting it does not know, and
// the Kinect build has none of these four.
void xeniaArgs(std::vector<std::string>& full, const std::string& dir, const std::string& saveDir,
               const std::string& logPath, quality::Level level, const std::string& romPath) {
    edgeArgs(full, dir, xeniaContent(saveDir), logPath, level, romPath, x360profile::kXuid,
             {
                 "--render_target_path=performance",
                 // UNREAL ENGINE 3'S TILED ANTI-ALIASING (Gears of War, Mass
                 // Effect, Batman) leaves black patches on characters unless
                 // rasterized at the Xenos sample positions. The window offset
                 // stays in the viewport, as every game drew at our earlier
                 // pin: the EDRAM way fixes Halo 4's bottom tile but bands
                 // these.
                 // docs/decisions/2026-11-01-xbox-360-unreal-engine-3-fix.md.
                 "--xenos_sample_positions=true",
                 "--window_offset_in_edram=false",
                 "--mount_scratch=true",
             });
}

}  // namespace cab::standalone::detail
