// Screen looks (#122): RetroArch's own shader files, run over the game picture.
//
// NOT A PORT. Cabinet had to rewrite every look in Metal; this console draws
// the game with OpenGL ES, which is what RetroArch's GLSL shaders are written
// for, so the files are used exactly as libretro ships them
// (github.com/libretro/glsl-shaders, pinned in frontend/data/shaders/README.md).
// What lives here is the part of RetroArch that runs them: a .glslp preset's
// passes, each pass's size and filtering, and the uniforms RetroArch hands a
// GLSL shader (Texture, TextureSize, InputSize, OutputSize, FrameCount,
// MVPMatrix, OrigTexture, PrevTexture to Prev6Texture, pass aliases, lookup
// textures and #pragma parameters).
//
// THE TEXTURE CONVENTION, once: every texture here holds the picture with its
// top row at v = 0, the way a software core's frame is uploaded. A hardware
// core's frame (bottom row first, in a corner of a larger target) is copied
// into that shape first, so no shader ever sees a flipped or padded picture,
// and TextureSize always equals InputSize.
//
// Rotation is NOT applied here. RetroArch runs the shaders in the game's own
// space and turns the result, so a vertical board's scanlines run the way its
// sideways monitor's did; the caller turns the finished texture.
//
// NEVER HANDED A PICTURE LARGER THAN IT DRAWS (2026-11-28, docs/decisions/
// 2026-11-28-a-look-gets-the-picture-at-its-size.md). A side of the game's
// picture longer than that side of the space the look draws into is made that
// long first, by the plain scaling the Plain look draws with, and the passes
// run on the result; a side drawn larger or at its own size is left as it
// comes. RetroArch hands a look the core's picture whatever its size, and
// crt-aperture draws black when it is larger (its scale, OutputSize over
// InputSize floored, is 0): a Dreamcast, Naomi or Atomiswave game at Quality
// on a 1080p TV, a vertical Naomi board on a 4K one, or a Dreamcast game in a
// light gun's border on a 4K one.

#pragma once

#include <GLES3/gl3.h>

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "looks.h"

namespace screenfx {

// One "#pragma parameter" of a preset's shaders, as RetroArch reads it.
struct Parameter {
    std::string name, label;
    float value = 0.0f;   // the preset's own, else the shader's default
    float min = 0.0f, max = 0.0f;
};

// Every parameter of the preset at `path`, each as the first pass to declare
// it has it, in order. Reads files only, no GL; nothing when the preset or a
// pass cannot be read.
std::optional<std::vector<Parameter>> parametersOf(const std::string& path);

// The size the passes are handed, the rule above: each side of the picture,
// srcW x srcH, made no longer than that side of the output, outW x outH.
struct Size {
    int w = 0, h = 0;
};
Size lookInput(int srcW, int srcH, int outW, int outH);

// --look-input-test: the rule above on a table of pictures and screens.
int test();

class Chain {
public:
    // Loads the preset at `path` if it is not the one loaded; "" unloads.
    // A preset that fails to load is logged once and leaves no chain, so the
    // game is drawn plainly rather than not at all. `set` is drawn over the
    // preset's own parameter values (Look::flat, for a light-gun game), and
    // changing it alone loads nothing again.
    void use(const std::string& path, const std::vector<Setting>& set = {});
    bool active() const { return !passes_.empty(); }

    // Runs every pass over the picture at `src` (its uv rectangle, which may
    // be flipped, and its size in pixels), made no larger than the output
    // first (lookInput), for an output of outW x outH real screen pixels, in
    // the picture's own unrotated orientation. Returns the texture to draw,
    // top row at v = 0. Restores the GL state it touches.
    GLuint run(GLuint src, float u0, float v0, float u1, float v1, int srcW, int srcH,
               int outW, int outH);

    void release();

private:
    struct Target {
        GLuint tex = 0, fbo = 0;
        int w = 0, h = 0;
        GLenum format = GL_RGBA8;
    };
    struct Pass {
        GLuint program = 0;
        std::map<std::string, GLint> loc;     // uniform name -> location
        std::map<std::string, GLenum> type;   // uniform name -> type
        bool linear = false;
        bool linearSet = false;
        bool mipmap = false;
        GLenum wrap = GL_CLAMP_TO_EDGE;
        std::string scaleTypeX = "", scaleTypeY = "";
        float scaleX = 1.0f, scaleY = 1.0f;
        bool scaleSet = false;
        bool floatFb = false, srgbFb = false;
        unsigned frameCountMod = 0;
        std::string alias;
        Target out;
    };
    struct Lut {
        std::string name;
        GLuint tex = 0;
        int w = 0, h = 0;
    };

    bool load(const std::string& path);
    void setOver(const std::vector<Setting>& set);
    void allocate(Target& t, int w, int h, GLenum format);
    void setUniforms(Pass& p, int index, int inW, int inH, int outW, int outH,
                     int& unit);

    std::string path_;
    std::vector<Pass> passes_;
    std::vector<Lut> luts_;
    // Each parameter as the preset has it, and as drawn: with set_ over it.
    std::map<std::string, float> presetParams_, params_;
    std::vector<Setting> set_;
    GLuint copyProgram_ = 0;
    GLint copyUV_ = -1;
    GLuint vao_ = 0, vbo_ = 0;
    Target orig_;
    // The last seven originals, newest first, only when a pass asks.
    bool wantsHistory_ = false;
    std::vector<Target> history_;
    size_t historyHead_ = 0;
    uint32_t frameCount_ = 0;
};

Chain& shared();

}  // namespace screenfx
