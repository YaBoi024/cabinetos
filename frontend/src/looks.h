// The looks a system is offered in the pause menu's Look row, and the one each
// system has chosen (#122). The shaders that draw them are screenfx.h's, which
// includes this; moved out of it in the restructure (#398).

#pragma once

#include <cstring>
#include <string>
#include <vector>

namespace screenfx {

// One of a shader's "#pragma parameter" values, set by the console over the
// preset's own (Chain::use).
struct Setting {
    const char* name;
    float value;
    bool operator==(const Setting& o) const {
        return std::strcmp(name, o.name) == 0 && value == o.value;
    }
};

// One choice in the pause menu's Look row.
struct Look {
    const char* id;      // what is stored
    const char* label;   // on screen
    // The preset, relative to the shader directory; nullptr is the console's
    // own picture with no shader at all.
    const char* preset;
    // DRAWN FLAT (#575, docs/decisions/2026-11-28-gun-games-drawn-flat.md):
    // the parameters that bend the picture, its curve and its rounded
    // corners, each at the value that draws it flat, its scanlines, mask and
    // glow left as they are. Empty for a look that is flat already.
    // --screen-look-test holds each to its shader's own parameters.
    std::vector<Setting> flat = {};
};

// The looks a system is offered, by RomM platform slug; empty for a system
// that has none (PS2 and newer, DS, PSP, Virtual Boy, Vectrex). Consoles never
// see the handheld looks, and handhelds never see the TV looks.
const std::vector<Look>& looksFor(const std::string& platformSlug);

// The stored choice's index into looksFor, or 0.
int chosen(const std::string& platformSlug);
void choose(const std::string& platformSlug, int index);

// The preset path for the stored choice, or "" for none.
std::string presetFor(const std::string& platformSlug);

// The stored choice's Look::flat: what draws it flat, empty for a look that
// is flat already or none. A light-gun game with a gun in asks
// (App::drawGamePicture), whatever the look.
const std::vector<Setting>& flatFor(const std::string& platformSlug);

// Where the shader files are: $CABINETOS_SHADERS, else the image's copy.
std::string shaderDir();

// --screen-look-test: every look's flat list against its shaders' own
// parameters (run from frontend/, the repository's copy of the shaders), and
// the chosen look's list the one asked for. No screen and no GL.
int looksTest();

}  // namespace screenfx
