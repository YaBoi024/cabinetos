// The Look row's lists by system, the stored choice and the preset it names
// (looks.h). The two looks defaultFor starts a system on are named in
// build_files/install-frontend.sh too. Moved out of screenfx.cpp in the
// restructure (#398).

#include "looks.h"

#include <stdlib.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <map>
#include <optional>
#include <set>

#include "arcadematch.h"
#include "prefs.h"
#include "screenfx.h"
#include "storage.h"

namespace screenfx {
namespace {

// THE TEST LIST (#122), every candidate MMagTech is judging on the TV. The
// labels are the shaders' own names so a choice can be named back; the list is
// cut to the keepers once he has seen them.
//
// THE TWO THAT BEND THE PICTURE carry what draws them flat (Look::flat), for
// a light-gun game with a gun in. crt-lottes's warp is warpX and warpY, flat at
// 0. crt-geom's curve is its CURVATURE switch, and its rounded corners its
// cornersize, whose least is 0.001 (at 0 its corner() is 0 everywhere and the
// picture black): about 3 pixels of a 4K picture, no rounding to see.
#define CABINETOS_LOTTES                                                        \
    {"crt-lottes", "CRT lottes", "crt/crt-lottes.glslp", {{"warpX", 0.0f}, {"warpY", 0.0f}}}
const std::vector<Look> kConsole = {
    {"plain", "Plain", nullptr},
    {"sharp-bilinear", "Sharp", "interpolation/sharp-bilinear-simple.glslp"},
    {"crt-easymode", "CRT easymode", "crt/crt-easymode.glslp"},
    {"crt-easymode-halation", "CRT easymode halation", "crt/crt-easymode-halation.glslp"},
    CABINETOS_LOTTES,
    {"crt-geom", "CRT geom", "crt/crt-geom.glslp",
     {{"CURVATURE", 0.0f}, {"cornersize", 0.001f}}},
    {"zfast-crt", "CRT zfast", "crt/zfast-crt.glslp"},
    {"crt-aperture", "CRT aperture", "crt/crt-aperture.glslp"},
    {"crt-guest", "CRT guest", "crt/crt-guest-dr-venom.glslp"},
};
// N64, Dreamcast and 3DO are drawn above their own size (3DO at 640x480), and
// most CRT shaders draw one scanline per line of what they are given: close to
// one per TV row here, which crawls as the picture moves (zfast on N64 and
// Dreamcast, judged on the TV 2026-10-04), and crt-geom takes anything over 400
// lines for an interlaced signal and flickers, as do easymode-halation and
// guest (their own code: interlaced at 400 lines and up). easymode and lottes
// held steady; easymode by design, since it drops its scanlines at 400 lines
// and up (SCANLINE_CUTOFF) and keeps only its mask.
const std::vector<Look> kUpscaled = {
    {"plain", "Plain", nullptr},
    {"sharp-bilinear", "Sharp", "interpolation/sharp-bilinear-simple.glslp"},
    {"crt-easymode", "CRT easymode", "crt/crt-easymode.glslp"},
    CABINETOS_LOTTES,
    {"crt-aperture", "CRT aperture", "crt/crt-aperture.glslp"},
};
#undef CABINETOS_LOTTES
#define CABINETOS_LCD_LOOKS                                                     \
    {"plain", "Plain", nullptr},                                                \
    {"sharp-bilinear", "Sharp", "interpolation/sharp-bilinear-simple.glslp"},   \
    {"lcd3x", "LCD 3x", "handheld/lcd3x.glslp"},                                \
    {"lcd-grid-v2", "LCD grid", "handheld/lcd-grid-v2.glslp"},                  \
    {"zfast-lcd", "LCD zfast", "handheld/zfast-lcd.glslp"}
const std::vector<Look> kHandheld = {CABINETOS_LCD_LOOKS};
// The original Game Boy's screens. The Game Boy Light's backlit one was
// dropped on the TV: far too bright on a modern set (MMagTech, 2026-10-04). Each repaints the picture in its
// own shades, so they suit a mono game and override the Colors row.
const std::vector<Look> kGameBoy = {
    CABINETOS_LCD_LOOKS,
    {"gameboy", "Dot matrix", "handheld/gameboy.glslp"},
    {"gameboy-pocket", "Dot matrix Pocket", "handheld/gameboy-pocket.glslp"},
};
// Game Boy Color: the dot matrix that keeps the game's colours, since the
// green one turns a colour game green.
const std::vector<Look> kGameBoyColor = {
    CABINETOS_LCD_LOOKS,
    {"gbc-dot-matrix", "Dot matrix", "handheld/gbc-dot-matrix-white.glslp"},
};
#undef CABINETOS_LCD_LOOKS
const std::vector<Look> kNone;

// Up to and including Dreamcast, the systems this console draws itself
// (MMagTech, 2026-10-04), and every arcade folder (systemOf, below). Not PS2
// or newer, which are played upscaled.
const char* const kConsoleSlugs[] = {
    "nes", "snes", "genesis", "sms", "segacd", "sega32", "tg16", "turbografx-cd",
    "atari2600", "atari7800", "psx", "saturn",
    // OpenBOR games (#819): drawn for a TV like the consoles they come from.
    "openbor",
    // Philips CD-i (#821), a television console of 1991.
    "philips-cd-i",
};
const char* const kUpscaledSlugs[] = {"n64", "dc", "3do"};
const char* const kHandheldSlugs[] = {"gba", "gamegear", "neo-geo-pocket-color"};

// EVERY ARCADE FOLDER IS ONE SYSTEM HERE, whatever RomM labels it (CPS2,
// Naomi, MAME; arcadematch::isArcadeSlug): one list, and one stored choice.
std::string systemOf(const std::string& slug) {
    return arcadematch::isArcadeSlug(slug) ? "arcade" : slug;
}

std::string prefKey(const std::string& slug) { return "look." + systemOf(slug); }

// The stored choice by system, its look and its preset's path: presetFor and
// flatFor are asked every frame, and prefs reads the file each time.
struct Chosen {
    const Look* look = nullptr;   // none for a system with no looks
    std::string preset;
};
std::map<std::string, Chosen>& chosenCache() {
    static std::map<std::string, Chosen> m;
    return m;
}
Chosen chosenOf(const Look& l) { return {&l, l.preset ? shaderDir() + "/" + l.preset : ""}; }

}  // namespace

const std::vector<Look>& looksFor(const std::string& slug) {
    if (slug == "gb") return kGameBoy;
    if (slug == "gbc") return kGameBoyColor;
    for (const char* s : kHandheldSlugs)
        if (slug == s) return kHandheld;
    if (arcadematch::isArcadeSlug(slug)) return kConsole;
    for (const char* s : kConsoleSlugs)
        if (slug == s) return kConsole;
    for (const char* s : kUpscaledSlugs)
        if (slug == s) return kUpscaled;
    return kNone;
}

// ON BY DEFAULT (MMagTech, 2026-10-04): the plain picture is the weakest on a
// 4K set. Every TV system starts on crt-easymode: flat, so nothing in a corner
// is bent or cut, the brightest of the CRT looks, Batocera's own "Scanlines",
// and steady on N64. Every handheld starts on lcd3x, MMagTech's pick of the
// LCD looks on the TV.
static const char* defaultFor(const std::string& slug) {
    const auto& looks = looksFor(slug);
    if (looks.empty()) return "plain";
    if (&looks == &kConsole || &looks == &kUpscaled) return "crt-easymode";
    return "lcd3x";
}

int chosen(const std::string& slug) {
    const auto& looks = looksFor(slug);
    const std::string v = prefs::get(prefKey(slug), defaultFor(slug));
    for (size_t i = 0; i < looks.size(); ++i)
        if (v == looks[i].id) return static_cast<int>(i);
    // A look this system no longer offers (zfast on N64) falls back to the
    // default rather than being trusted, as in Cabinet.
    for (size_t i = 0; i < looks.size(); ++i)
        if (std::strcmp(defaultFor(slug), looks[i].id) == 0) return static_cast<int>(i);
    return 0;
}

void choose(const std::string& slug, int index) {
    const auto& looks = looksFor(slug);
    if (index < 0 || index >= static_cast<int>(looks.size())) return;
    prefs::set(prefKey(slug), looks[index].id);
    chosenCache()[systemOf(slug)] = chosenOf(looks[index]);
}

namespace {
const Chosen& cachedChoice(const std::string& slug) {
    auto& cache = chosenCache();
    auto it = cache.find(systemOf(slug));
    if (it != cache.end()) return it->second;
    const auto& looks = looksFor(slug);
    return cache[systemOf(slug)] = looks.empty() ? Chosen{} : chosenOf(looks[chosen(slug)]);
}
}  // namespace

std::string presetFor(const std::string& slug) { return cachedChoice(slug).preset; }

const std::vector<Setting>& flatFor(const std::string& slug) {
    static const std::vector<Setting> kNoLook;
    const Look* l = cachedChoice(slug).look;
    return l ? l->flat : kNoLook;
}

std::string shaderDir() {
    const char* env = std::getenv("CABINETOS_SHADERS");
    return env && *env ? env : "/usr/share/cabinetos/shaders";
}

// ---- --screen-look-test ----------------------------------------------------------

int looksTest() {
    int failures = 0;
    auto check = [&](bool ok, const std::string& what) {
        std::printf("  %s  %s\n", ok ? "ok  " : "FAIL", what.c_str());
        if (!ok) ++failures;
    };
    auto lower = [](std::string s) {
        for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return s;
    };

    // EVERY LOOK, on every system's list, read from the repository's copy
    // (the image's is the same files): each flat setting a parameter of its
    // own shaders, inside the range the shader gives it. And a look that
    // bends the picture as its preset sets it, by a parameter named or
    // labelled for a curvature or a warp at anything but 0 (crt-geom's,
    // crt-lottes's, crt-guest's and easymode-halation's words for theirs),
    // carries its flat list, so a curved look added later is drawn flat in a
    // gun game too.
    std::set<std::string> seen;
    for (const std::vector<Look>* list : {&kConsole, &kUpscaled, &kHandheld, &kGameBoy,
                                          &kGameBoyColor}) {
        for (const Look& l : *list) {
            if (!l.preset || !seen.insert(l.id).second) continue;
            const std::optional<std::vector<Parameter>> read =
                parametersOf(std::string("data/shaders/") + l.preset);
            check(read.has_value(),
                  std::string(l.id) + ": its preset and shaders read (run from frontend/)");
            const std::vector<Parameter> params = read.value_or(std::vector<Parameter>{});
            for (const Setting& s : l.flat) {
                auto p = std::find_if(params.begin(), params.end(),
                                      [&](const Parameter& q) { return q.name == s.name; });
                check(p != params.end() && s.value >= p->min && s.value <= p->max,
                      std::string(l.id) + ": " + s.name + " " + std::to_string(s.value) +
                          ", a parameter of its shaders, inside its range");
            }
            const bool bends = std::any_of(params.begin(), params.end(), [&](const Parameter& p) {
                const std::string words = lower(p.name + " " + p.label);
                return p.value != 0.0f && (words.find("curv") != std::string::npos ||
                                           words.find("warp") != std::string::npos);
            });
            check(!bends || !l.flat.empty(),
                  std::string(l.id) + (bends ? ": bends the picture, and has what draws it flat"
                                             : ": flat as its preset sets it"));
        }
    }
    auto has = [](const std::vector<Setting>& set, const char* name, float value) {
        return std::find(set.begin(), set.end(), Setting{name, value}) != set.end();
    };

    // WHAT A GUN GAME ASKS FOR is the chosen look's list, and only its, in a
    // scratch root of the test's own so no console's choice is touched.
    char tmpl[] = "/tmp/cabinetos-looks-XXXXXX";
    const char* dir = ::mkdtemp(tmpl);
    check(dir != nullptr, "a scratch folder");
    if (dir) {
        const std::string was = storage::root();
        storage::setRoot(dir);
        auto pick = [](const std::string& slug, const char* id) {
            const auto& looks = looksFor(slug);
            for (size_t i = 0; i < looks.size(); ++i)
                if (std::strcmp(looks[i].id, id) == 0) choose(slug, static_cast<int>(i));
        };
        pick("arcade", "crt-geom");
        const std::vector<Setting> geom = flatFor("cps2");
        check(geom.size() == 2 && has(geom, "CURVATURE", 0.0f) && has(geom, "cornersize", 0.001f),
              "CRT geom on the arcade folders: CURVATURE 0 and cornersize 0.001, for every "
              "arcade folder");
        pick("psx", "crt-lottes");
        const std::vector<Setting> lottes = flatFor("psx");
        check(lottes.size() == 2 && has(lottes, "warpX", 0.0f) && has(lottes, "warpY", 0.0f),
              "CRT lottes on PlayStation: warpX 0 and warpY 0");
        pick("n64", "crt-lottes");
        check(flatFor("n64") == lottes, "and the same on N64's list");
        pick("arcade", "crt-easymode");
        check(flatFor("arcade").empty() && presetFor("arcade") ==
                                               shaderDir() + "/crt/crt-easymode.glslp",
              "CRT easymode, flat already: nothing set, the look as chosen");
        pick("arcade", "plain");
        check(flatFor("arcade").empty() && presetFor("arcade").empty(),
              "Plain: no look and nothing set");
        check(flatFor("ps2").empty(), "a system with no looks: nothing set");
        std::error_code ec;
        std::filesystem::remove_all(dir, ec);
        storage::setRoot(was);
    }

    std::printf("%s\n", failures ? "screen look test: FAILED" : "screen look test: passed");
    return failures ? 1 : 0;
}

}  // namespace screenfx
