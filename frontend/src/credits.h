// Settings > About's credits. Moved out of main.cpp in the restructure (#398).

#pragma once

// CREDITS AND LICENCES, Settings > About. One line per project whose work
// this console is: what it does, and its licence. The same facts as
// docs/LICENCES.md, which is the record; change one, change both. One list,
// not a Credits list and a Licences list naming the same projects twice
// (MMagTech, 2026-09-25). Full licence texts are in the image under
// /usr/share/licenses/, not on the television.
struct Credit { const char* name; const char* what; };
constexpr Credit kCredits[] = {
    {"CabinetOS", "This console \xC2\xB7 MIT"},
    {"Bazzite", "The base system \xC2\xB7 Apache 2.0"},
    {"Universal Blue", "Image tooling \xC2\xB7 Apache 2.0"},
    {"Fedora", "Under Bazzite \xC2\xB7 Per package"},
    {"gamescope", "Compositor, by Valve \xC2\xB7 BSD 2-clause"},
    {"gamescope-session", "Steam's session \xC2\xB7 MIT"},
    {"FinalBurn Neo", "Arcade \xC2\xB7 Non-commercial"},
    {"MAME 2003-Plus", "Arcade \xC2\xB7 Non-commercial"},
    {"Snes9x", "SNES \xC2\xB7 Non-commercial"},
    {"Genesis Plus GX", "Sega 8 and 16-bit \xC2\xB7 Non-commercial"},
    {"PicoDrive", "32X \xC2\xB7 Non-commercial"},
    {"Opera", "3DO \xC2\xB7 Non-commercial"},
    // AnyBOR's own work is BSD 3-clause; the OpenBOR 3400 and 3741 engines
    // in it forbid selling it, so the core as a whole is non-commercial.
    {"AnyBOR", "OpenBOR \xC2\xB7 Non-commercial"},
    {"Vectrex system ROM", "Inside vecx \xC2\xB7 Non-commercial"},
    {"Vectrex screen sheets", "THK and Gigapig \xC2\xB7 MIT, art non-commercial"},
    {"Flycast", "Dreamcast, Naomi \xC2\xB7 GPL v2"},
    {"MAME 0.289", "Arcade \xC2\xB7 GPL v2"},
    {"PPSSPP", "PSP \xC2\xB7 GPL v2+"},
    {"PCSX2", "PlayStation 2 \xC2\xB7 GPL v3+"},
    {"Dolphin", "GameCube \xC2\xB7 GPL v2+"},
    // The Mario Karts' fan-made codes (#618): crediar's are GPL, the forum
    // posters' state no licence (docs/LICENCES.md).
    {"Triforce patch codes", "crediar, mamefan2018, ducon2016 \xC2\xB7 GPL v2, none stated"},
    {"mupen64plus-next", "Nintendo 64 \xC2\xB7 GPL v2"},
    {"PCSX ReARMed", "PlayStation \xC2\xB7 GPL v2+"},
    {"Beetle Saturn", "Saturn \xC2\xB7 GPL v2+"},
    {"Beetle PCE Fast", "TurboGrafx-16 \xC2\xB7 GPL v2+"},
    {"Beetle NeoPop", "Neo Geo Pocket \xC2\xB7 GPL v2+"},
    {"Beetle VB", "Virtual Boy \xC2\xB7 GPL v2+"},
    {"FCEUmm", "NES \xC2\xB7 GPL v2+"},
    {"Gambatte", "Game Boy \xC2\xB7 GPL v2"},
    {"ProSystem", "Atari 7800 \xC2\xB7 GPL v2+"},
    {"Stella 2014", "Atari 2600 \xC2\xB7 GPL v2"},
    {"melonDS", "Nintendo DS \xC2\xB7 GPL v3+"},
    {"Azahar", "Nintendo 3DS \xC2\xB7 GPL v3"},
    {"DraStic FreeBIOS", "DS BIOS \xC2\xB7 BSD 2-clause"},
    {"vecx", "Vectrex \xC2\xB7 GPL v3"},
    {"mGBA", "Game Boy Advance \xC2\xB7 MPL 2.0"},
    {"OpenCDi", "Philips CD-i \xC2\xB7 MIT"},
    // The Rust crates built into OpenCDi's core, each under its own licence
    // (docs/LICENCES.md): MIT where it offers MIT, claxon Apache 2.0, chd
    // BSD 3-clause, zlib-rs zlib.
    {"Rust crates", "Inside OpenCDi \xC2\xB7 MIT, Apache 2.0, BSD, zlib"},
    {"RPCS3", "PlayStation 3 \xC2\xB7 GPL v2"},
    {"Xenia Edge", "Xbox 360, and its Kinect build \xC2\xB7 BSD 3-clause"},
    {"Vita3K", "PlayStation Vita \xC2\xB7 GPL v2+"},
    {"shadPS4", "PlayStation 4 \xC2\xB7 GPL v2+"},
    {"Cemu", "Wii U \xC2\xB7 MPL 2.0"},
    // Its own About screen, which its licence's section 7 asks to keep its
    // copyright line on, is never shown here, so the line is here.
    {"sm2-emu", "Model 2, Daniel Martin (dmanlfc) \xC2\xB7 GPL v3+"},
    {"Supermodel", "Model 3 \xC2\xB7 GPL v3+"},
    {"SDL2_net", "Inside Supermodel \xC2\xB7 zlib"},
    {"xemu-chihiro", "Chihiro, Tovarichtch's xemu \xC2\xB7 GPL v2"},
    {"Linux Loader", "Arcade boards, aderumier's fork \xC2\xB7 CC BY-NC-SA 4.0"},
    {"windowsarcadeloader", "Windows Arcade \xC2\xB7 GPL v3+"},
    {"GE-Proton", "Windows Arcade's Wine \xC2\xB7 BSD 3-clause"},
    {"Wine", "Inside GE-Proton \xC2\xB7 LGPL v2.1+"},
    {"DXVK", "Inside GE-Proton \xC2\xB7 zlib"},
    {"vkd3d-proton", "Inside GE-Proton \xC2\xB7 LGPL v2.1+"},
    {"FFmpeg", "Inside GE-Proton \xC2\xB7 LGPL v2.1+"},
    // Each partly still under the old MAME-like licence it is moving off,
    // which asks for this credit and forbids selling it (docs/LICENCES.md).
    {"Visual Pinball X", "Pinball \xC2\xB7 GPL v3+ and non-commercial"},
    {"PinMAME", "Pinball machines \xC2\xB7 BSD 3-clause and non-commercial"},
    {"xemu-dashboard", "The Xbox drive \xC2\xB7 MIT"},
    {"Sunshine", "Remote Play \xC2\xB7 GPL v3"},
    {"Tailscale", "Remote Play away \xC2\xB7 BSD 3-clause"},
    {"miniupnpc", "Inside Sunshine \xC2\xB7 BSD 3-clause"},
    {"RetroArch shaders", "Screen looks \xC2\xB7 GPL, public domain"},
    {"FFmpeg", "Inside PPSSPP \xC2\xB7 LGPL v2.1+"},
    {"rapidyaml, c4core", "Inside PCSX2 \xC2\xB7 MIT"},
    {"SDL3", "Input and audio \xC2\xB7 zlib"},
    {"SDL_GameControllerDB", "The controller list \xC2\xB7 zlib"},
    {"GameTDB", "Wii and Wii U pads \xC2\xB7 Its own terms"},
    {"Batocera's game list", "Home light-gun games \xC2\xB7 MIT"},
    {"libretro-database", "Home light-gun games \xC2\xB7 CC BY-SA 4.0"},
    // Not an open licence: Sinden Technology's own (License.txt, beside its
    // software in /usr/lib/cabinetos/sinden), shipped by its permission.
    {"Sinden Lightgun software", "Light guns, Sinden Technology \xC2\xB7 Its own terms"},
    {"Mono, libgdiplus", "Runs Sinden's software \xC2\xB7 MIT"},
    {"Mesa", "Graphics \xC2\xB7 MIT"},
    {"FreeType", "Text \xC2\xB7 FreeType License"},
    {"libjpeg-turbo, libpng", "Cover art \xC2\xB7 BSD, libpng"},
    {"libcurl", "Talking to RomM \xC2\xB7 curl"},
    {"json-c", "RomM's answers \xC2\xB7 MIT"},
    {"libarchive", "Game archives \xC2\xB7 BSD 2-clause"},
    {"rcheevos", "RetroAchievements \xC2\xB7 MIT"},
    {"Sigil", "Switch saves \xC2\xB7 MPL 2.0"},
    {"libchdr, zstd, LZMA SDK, tiny-AES-c", "Inside Sigil \xC2\xB7 BSD, public domain"},
    {"zlib", "Compression \xC2\xB7 zlib"},
    {"Noto Sans", "The type \xC2\xB7 OFL 1.1"},
};
