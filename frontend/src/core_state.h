// The libretro host's shared state (#398). Libretro's callbacks are plain C
// function pointers with no context argument, so the host is one class over
// process-wide state (core.h), and that state was all in core.cpp's anonymous
// namespaces. The restructure splits the host into files by what they do;
// everything those files share is declared here, in one named namespace,
// under the file that defines it, so each piece has one owner and a copy is a
// link error rather than a second variable that silently goes its own way.
// Nothing outside the host includes this. The host's files name these
// unqualified, through `using namespace corestate;`.

#pragma once

#include <GLES3/gl3.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "libretro.h"

namespace cab::corestate {

// The core's retro_* entry points, which Core::load resolves (core.cpp).
struct EntryPoints {
    unsigned (*api_version)(void) = nullptr;
    void (*get_system_info)(retro_system_info*) = nullptr;
    void (*get_system_av_info)(retro_system_av_info*) = nullptr;
    void (*set_environment)(retro_environment_t) = nullptr;
    void (*set_video_refresh)(retro_video_refresh_t) = nullptr;
    void (*set_audio_sample)(retro_audio_sample_t) = nullptr;
    void (*set_audio_sample_batch)(retro_audio_sample_batch_t) = nullptr;
    void (*set_input_poll)(retro_input_poll_t) = nullptr;
    void (*set_input_state)(retro_input_state_t) = nullptr;
    void (*set_controller_port_device)(unsigned, unsigned) = nullptr;
    void (*init)(void) = nullptr;
    void (*deinit)(void) = nullptr;
    bool (*load_game)(const retro_game_info*) = nullptr;
    void (*unload_game)(void) = nullptr;
    void (*run)(void) = nullptr;
    size_t (*serialize_size)(void) = nullptr;
    bool (*serialize)(void*, size_t) = nullptr;
    bool (*unserialize)(const void*, size_t) = nullptr;
    void* (*get_memory_data)(unsigned) = nullptr;
    size_t (*get_memory_size)(unsigned) = nullptr;
};

// Defined in core.cpp.
extern EntryPoints g;
extern unsigned gPixelFormat;
extern unsigned gRotation;
extern bool gRotationAnnounced;
extern std::vector<uint8_t> gFrame;
extern unsigned gFrameW, gFrameH;
extern size_t gFramePitch;
extern bool gFrameDirty;
extern uint64_t gAudioFrames;
extern uint64_t gFramesRun;
extern bool gIsPs2;
extern std::string gPs2ResourcesDir;
extern float gPs2Upscale;
extern int gPs2Anisotropy;
extern bool gPs2Widescreen;
extern std::string gPs2DiscCode;
// The files of the game's discs in the list's order, and which is in (#871,
// core_discs.cpp); empty for a game on one disc.
extern std::vector<std::string> gPs2Discs;
extern int gPs2Disc;

// Defined in core_options.cpp.
void resetOptions();
void checkOverrides(const std::string& core);
std::optional<bool> environmentOptions(unsigned cmd, void* data);

// Defined in core_input.cpp.
extern int gPlayers;
// Each player's pad as inputState answers it, and the buttons and axes a core
// declares (RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS); core_input_test.cpp
// sets both.
extern PadState gPads[4];
void keepDescriptors(const retro_input_descriptor* d);
extern unsigned gPortDevice[4];
extern unsigned gPadDevice;
// A PAD'S A AND Y THE OTHER WAY ROUND, for a core that reads them so: OpenCDi
// (#821), whose button 1 is the RetroPad's B and button 2 its Y, A both
// (crates/opencdi-libretro/src/input.rs at our pin). Swapped, a pad's south
// button is button 1, its east button 2 and its west both
// (docs/decisions/2026-12-10-cd-i-buttons-on-a-and-b.md). Set as the core
// loads, by its own name (Core::load).
extern bool gSwapAAndY;
uint32_t swapAAndY(uint32_t buttons);
// THE LEFT STICK AS THE LEVER, for a core that leaves it idle in a game with
// no analog control: Flycast's Naomi and Atomiswave boards read the stick
// only as a board's analog axis (shell/libretro/libretro.cpp at our pin), so
// a joystick game moved on the d-pad alone (#675). In a port where the game
// declares a d-pad direction and no left-stick axis, the stick past half
// travel presses the d-pad too, outside a light-gun game, where Flycast aims
// with it. FinalBurn Neo and MAME 2003-Plus do the same themselves. Set as
// the core loads, by its own name (Core::load); a Dreamcast pad declares the
// stick, so it is untouched.
extern bool gLeverOnStick;
// What goes into player port `port`: the adapter's device there when one is in
// (multitap.h), else gPadDevice.
unsigned padDeviceAt(unsigned port);
extern unsigned gGunDevice[2];
extern unsigned gGunPort[2];
extern unsigned gGunsAtLoad;
extern bool gGunOrderByStarter;
extern bool gGunStartedByGun;
extern int gPadFirstPort;
extern int gGunFirstPort;
extern unsigned gGunCorePorts;
extern unsigned gGunAutoDevice;
extern int gGunPadPort;
extern unsigned gGunsRead;
extern GunState gGuns[2];
// The player whose controller a port holds, or -1 (core_input.cpp).
int playerAt(unsigned port);
extern int gRemotePads;
extern bool gRemoteLeads;
// Tells every port of a Wii game a Remote can play what it holds, as
// Core::setRealRemotes says, through `tell`.
void tellRemotePorts(unsigned ports, unsigned players,
                     const std::function<void(unsigned port, unsigned device)>& tell);
extern unsigned gCorePorts;
void forgetPortOffers();
// The light guns (Core::setGuns): forgotten when a core loads and a game
// unloads; the gun's device `port` holds as the game loads, 0 for none, told
// to the core where it names that port (unnamedPort, core_input.cpp); whether a
// gun plugged in as it loads has a device in this game; whether any gun has a
// device the console puts in.
void forgetGuns();
unsigned gunDeviceAtLoad(unsigned port);
bool gunsAtLoad();
bool consoleGuns();
int padBesidePort();
extern bool gInputDescriptorsLogged;
void clearInputDescriptors();
void releaseKeys();
void forgetKeyboard();
void inputPoll(void);
int16_t inputState(unsigned port, unsigned device, unsigned index, unsigned id);
std::optional<bool> environmentInput(unsigned cmd, void* data);

// Defined in core_memory.cpp.
void keepMemoryMap(const retro_memory_map* mm);
std::optional<bool> environmentMemory(unsigned cmd, void* data);

// Defined in core_discs.cpp.
extern retro_disk_control_ext_callback gDisk;
extern bool gDiskSet;
extern int gInitialDisc;
extern std::string gInitialDiscPath;
std::optional<bool> environmentDiscs(unsigned cmd, void* data);

// Defined in core_hwrender.cpp.
extern bool gRefuseHWRender;
extern retro_hw_render_callback gHW;
extern bool gHWWanted;
extern bool gHWVulkan;
extern bool gHWContextLive;
extern GLuint gHWFBO, gHWColor;
extern unsigned gHWTargetW, gHWTargetH;
extern bool gHWFrame;
extern std::string gHWContextName;
extern bool gHWDesktop;
// The framebuffer the core draws into, in its own context for a desktop GL
// core (gHWFBO otherwise).
uintptr_t currentFramebuffer(void);
bool desktopGLServable();
void closeDesktopContext();
void destroyHWTarget();
bool ensureHWTarget(unsigned w, unsigned h);
// A desktop GL core's context is current for as long as one of these lives,
// and the UI's again after, with what the core drew finished first. Around
// every call into a core that can touch GL; nothing at all for any other
// core. See core_hwrender.cpp.
class CoreContext {
public:
    CoreContext();
    ~CoreContext();
    CoreContext(const CoreContext&) = delete;
    CoreContext& operator=(const CoreContext&) = delete;

private:
    bool switched_;
};
void restoreGLState();
std::optional<bool> environmentHWRender(unsigned cmd, void* data);

// Defined in core_picture.cpp.
void videoRefresh(const void* data, unsigned width, unsigned height, size_t pitch);

}  // namespace cab::corestate
