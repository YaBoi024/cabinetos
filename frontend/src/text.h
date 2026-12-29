// Text for the CabinetOS frontend.
//
// Glyphs are rasterised by FreeType on first sight and packed into one
// greyscale atlas, then drawn as textured quads. That is the whole design; it
// is what almost every game UI does, and it keeps text on the same code path
// as everything else the renderer draws.
//
// Two things here are not obvious and both matter on a television.
//
// RASTERISE AT DEVICE PIXELS, LAY OUT IN DESIGN POINTS. The canvas is
// 1920x1080 design points scaled to whatever panel is attached, so a 31pt
// caption is 31 pixels tall on a 1080p set and 62 on a 4K one. Rasterising at
// the design size and letting the GPU scale the result would make 4K text a
// blurry upscale of 1080p text, which is exactly the thing a console must not
// look like. So the atlas is keyed by device pixel size, and the same label at
// two scales is two entries.
//
// FALL BACK FOR GLYPHS THE FACE DOES NOT HAVE. A ROM library is full of
// Japanese titles. Noto Sans has no CJK coverage; Noto Sans CJK does, and both
// are already in the image. A missing glyph walks the fallback list rather than
// drawing a box.

#pragma once

#include <GLES3/gl3.h>

#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace ui {

class Renderer;
struct Color;

// The type ramp from docs/PROJECT.md, "Type". Sizes are design points and are
// Apple's published tvOS ramp, which is what the reference implementation was
// laid out against. They are the intended proportions; retune on a television,
// not on a monitor.
enum class TextStyle {
    LargeTitle,  // 76 bold  — game detail title, settings page titles
    Title2,      // 48 bold  — shelf headers
    Title3,      // 38 semibold — settings rows, tile titles, pills
    Callout,     // 31       — cover captions
    Body,        // 29
    Footnote,    // 29       — game counts
    Caption1,    // 25       — hero platform label
    ScreenTitle, // 40 bold  — the one hardcoded size in the reference app
};

enum class Weight { Regular, SemiBold, Bold };

float styleSize(TextStyle s);
Weight styleWeight(TextStyle s);

class TextRenderer {
public:
    ~TextRenderer();

    // Faces are tried in order for every glyph, so put the broadest coverage
    // last. Returns false only if the primary face cannot be opened at all.
    bool init(const std::vector<std::string>& facePathsByWeight);
    void shutdown();

    // Width of a string in design points, without drawing it. Needed before
    // anything can be centred or right-aligned, and by the ellipsis logic.
    float measure(std::string_view utf8, TextStyle style, float scale);

    // Draws with (x, y) as the LEFT BASELINE, in design points. Baseline rather
    // than top-left because that is what makes two different sizes on one line
    // sit correctly against each other.
    void draw(Renderer& r, std::string_view utf8, float x, float baselineY,
              TextStyle style, const Color& color, float scale);

    // Draws text that grows with something zooming between 1 and `zoomTo`
    // (a focused tile): at `zoom` times its size. `scale` is draw's: how
    // finely the letters are made, never how big they are. At either end the
    // letters are made at their real size, sharp. In between, they are made
    // once at the `zoomTo` size and shrunk to fit, so the words grow as one
    // smooth piece. Made fresh at each size instead, they step through whole
    // pixel sizes, and every step changes the letters' shapes and spacing a
    // little: the flicker MMagTech saw on the Library's tiles, 2026-12-15.
    // Shrinking by at most the zoom stays sharp; enlarging is what blurs
    // (above).
    void drawZoomed(Renderer& r, std::string_view utf8, float x, float baselineY,
                    TextStyle style, const Color& color, float scale, float zoom,
                    float zoomTo);

    // Ascent and descent in design points, for laying a line out from a box.
    float ascent(TextStyle style, float scale);
    float lineHeight(TextStyle style, float scale);
    // How far a capital letter rises above the baseline: where the tops of
    // the letters actually are, for lining something up with them. The
    // ascent is the top of the line's space, which sits above them.
    float capHeight(TextStyle style, float scale);

    // Truncates to fit, appending a real ellipsis. Game titles are long and a
    // shelf caption has one line; the reference implementation gives a grid
    // caption two and reserves the space either way.
    std::string truncate(std::string_view utf8, TextStyle style, float scale,
                         float maxWidth);

private:
    struct Glyph {
        float u0 = 0, v0 = 0, u1 = 0, v1 = 0;
        int w = 0, h = 0;      // device pixels
        int bearingX = 0, bearingY = 0;
        float advance = 0;     // device pixels
        bool valid = false;
    };

    // Keyed by weight, device pixel size and codepoint together: the same
    // character at two scales is genuinely two different bitmaps.
    uint64_t key(Weight w, int pixelSize, uint32_t codepoint) const;
    const Glyph& glyph(Weight w, int pixelSize, uint32_t codepoint);
    // One line of letters made at `px` device pixels, each shrunk by `k`
    // (1 for none), from a pen and baseline in device pixels; `scale` turns
    // them back into design points. draw and drawZoomed are both this.
    void drawRun(Renderer& r, std::string_view utf8, float penDevice, float baseDevice,
                 Weight w, int px, float k, const Color& color, float scale);
    bool packInto(int w, int h, int& outX, int& outY);

    void* library_ = nullptr;                 // FT_Library
    std::vector<void*> faces_;                // FT_Face, one per weight
    std::vector<void*> fallbackFaces_;        // FT_Face, tried in order
    std::unordered_map<uint64_t, Glyph> glyphs_;

    GLuint atlas_ = 0;
    int atlasSize_ = 0;
    int penX_ = 0, penY_ = 0, rowHeight_ = 0;
};

// Decodes one UTF-8 code point, advancing i. Invalid bytes yield U+FFFD and
// advance by one, so a malformed name from a server cannot hang the loop.
uint32_t nextCodepoint(std::string_view s, size_t& i);

// Words that fit a column, for prose longer than one line: `wrap` breaks on
// spaces and hands a word wider than the whole column to `hardWrap`, which
// breaks between any two characters. Defined in text.cpp; moved out of
// setup.cpp in the restructure (#398), when first run's screens were the only
// prose that needed it.
std::vector<std::string> wrap(TextRenderer& text, const std::string& s, TextStyle style,
                              float scale, float maxWidth);
std::vector<std::string> hardWrap(TextRenderer& text, const std::string& s, TextStyle style,
                                  float scale, float maxWidth);

}  // namespace ui
