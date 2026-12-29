# Licences

CabinetOS's own source is MIT. **Almost nothing else in the image is**, and this
page lists what is in there, where it came from, the exact commit it was built
from, and under what terms.

Modelled on Cabinet's `docs/licenses.md`, which had already solved this. The
commits below are **CabinetOS's**, not Cabinet's: eleven cores are pinned to a
different revision than Cabinet's iOS build shipped, and the pins here are the
ones `cores/build-core.sh` asserts at build time.

**CabinetOS ships no games and no BIOS files, with one exception: the Vectrex
system ROM** (its built-in game, Mine Storm, included), which the vecx core has
compiled into it and cannot load from anywhere else. Smith Engineering, which
owns the Vectrex's software, allowed it to be shared freely for non-commercial
use in 1992; the same non-commercial constraint as the seven cores below covers
it. Everything else comes from the person's own RomM server at runtime and is
not redistributed here.

**The Vectrex sheets are GCE's too.** Every retail cartridge shipped with
a translucent printed sheet that sat in front of the screen; the console
draws each game's sheet over its picture (#224) from community-drawn
copies of them. The drawings are MIT; the designs are Smith Engineering's,
allowed for non-commercial use with the games, as above. They are not
public domain, and the permission is Jay Smith's to withdraw.

---

## The constraint this project is under, said plainly

**Seven of the twenty-five cores are free for non-commercial use only.** Not GPL —
a different thing, and a stricter one. They cover Arcade, SNES, Genesis, Sega
CD, Master System, Game Gear, 32X, 3DO and OpenBOR, which is a large slice of the
library.

> **CabinetOS is free, is not sold, and takes no donations. That is what keeps
> those cores legitimate in this build, and it is a deliberate constraint rather
> than an oversight.** Selling a machine with this image on it, charging for the
> image, or adding a sponsor button would break it.

Cabinet wrote the same paragraph about itself and it is worth repeating here
because **the risk is sharper for an operating system than for an app**: an OS
is something you can plausibly put on a box and sell, and this project has
already discussed changing hardware. The day money changes hands for a machine
carrying this image, seven cores have to come out or be relicensed.

## GPL, and what it actually requires

Most of the rest is GPL, and GPL is not a restriction on use. Anyone may run it,
study it, modify it privately, and redistribute it — including commercially. The
obligation lands only on **distribution**: pass on the same freedoms, and make
the corresponding source available.

**The cores are `dlopen`ed rather than statically linked**, which is a narrower
coupling than Cabinet's build had, but the conservative reading is the same one
Cabinet stated about itself: the distributed image is a combined work under
those terms. The corresponding source for every GPL component is the upstream
commit named below, unmodified except where `cores/build-core.sh` says
otherwise, and that script is in this repository so anyone can reproduce the
binaries exactly. Two cores have been shown to build byte-identically on two
different machines.

**Source patches are part of this.** Five build scripts apply in-flight
patches: `cores/build-core.sh` (melonDS's unload flush, PPSSPP's shader-cache
save and CPU-engine log, and Azahar's, which gives each game its own folders),
`cores/build-pcsx2.sh` (PCSX2's sound handed to the console),
`cores/build-sunshine.sh` (Sunshine's, in `cores/sunshine-patches/`),
`cores/build-supermodel.sh` (Supermodel's, which runs a machine linked to
itself as the only cabinet) and `cores/build-shadps4.sh` (shadPS4's, which
lets a game ask the video player something as playback starts, and pause
without losing its picture). They are visible in those scripts, they are
applied at build time rather than vendored, and they are the modifications
this project makes to GPL source.

---

## CabinetOS

| | |
|---|---|
| Licence | MIT |
| Source | This repository |

Covers `frontend/`, `cores/`, `build_files/`, `ci/` and `tools/`, with
these exceptions:

- **`tools/xbox-eeprom.py` is LGPL v2 or later, not MIT.** It is xemu's
  `hw/xbox/eeprom_generation.c` at v0.8.136, translated into Python and
  changed; its head carries that file's copyright and licence, and the text
  is `licences/xemu-eeprom-lgpl.txt`. It ran once, to make the Xbox EEPROM
  (below), and does not ship.
- **The `Containerfile`, `Justfile`, `disk_config/` and the build workflows**
  (`.github/workflows/build.yml`, `build-disk.yml`) derive from
  [ublue-os/image-template](https://github.com/ublue-os/image-template),
  Apache-2.0, and were changed for CabinetOS, as each file's head says. The
  text is `licences/ublue-image-template.txt`.
- **`frontend/src/libretro.h` and `libretro_vulkan.h`** are libretro's API
  headers, MIT (below).
- **Two copies used only while building or checking, never shipped:**
  `build_files/selinux-fedora44/`, the list of types and the file rules of
  Fedora 44's SELinux policy (Fedora's `selinux-policy`, GPL v2), read by
  `build_files/labels-old-consoles-know.sh`; and `ci/romm-api.json`, the
  parts of RomM's own API description the console's client uses (RomM is
  AGPL v3), read by `ci/check-romm-api.py`.
- The test vectors in `linkup/noise-vectors.txt` keep their own terms,
  written at its head; the Wii bridge, `wiibridge/`, is GPL v2 or later
  (below).

## The base image

CabinetOS is built on [Bazzite](https://github.com/ublue-os/bazzite), itself
built on Fedora. Every package in the image keeps the licence it ships under
from those projects, and their terms are satisfied by that provenance and by the
credit given here and in the README. The base is pinned by digest in
`Containerfile`.

Two things for the Steam entry (#223) come from Bazzite's own package
sources rather than its base image: `gamescope-session` and
`gamescope-session-steam`, from terra, both MIT (OpenGamingCollective,
formerly ChimeraOS). The `steam` package itself is Valve's bootstrapper,
redistributed by Bazzite and Fedora under Valve's terms; the Steam client it
downloads, and everything Steam installs, are under the Steam Subscriber
Agreement and are never part of this image.

**gamescope**, Valve's compositor the console's picture goes through, is
the base's own package, BSD 2-clause.

## Emulator cores

Each is built from upstream at the commit below by `cores/build-core.sh`, which
checks out that exact revision and asserts it, then reads the revision back out
of the finished `.so` and fails the build if it does not match. MAME 0.289 is
the one exception: libretro's own build of the commit below, checked by its
SHA256 and by the revision it reports (`cores/fetch-mame.sh`).

| Core | Systems | Licence | Upstream | Commit |
|---|---|---|---|---|
| FinalBurn Neo | Arcade | **Non-commercial**, plus MAME's terms | [libretro/FBNeo](https://github.com/libretro/FBNeo) | `2444fbe3ddab` |
| MAME 2003-Plus | Arcade | **MAME 0.78 non-commercial** | [libretro/mame2003-plus-libretro](https://github.com/libretro/mame2003-plus-libretro) | `21256d24120b` |
| Snes9x | SNES | **Non-commercial** | [libretro/snes9x](https://github.com/libretro/snes9x) | `890b5d445538` |
| Genesis Plus GX | Genesis, Sega CD, Master System, Game Gear | **Non-commercial** | [libretro/Genesis-Plus-GX](https://github.com/libretro/Genesis-Plus-GX) | `a7985a9c4278` |
| PicoDrive | Sega 32X | **Non-commercial** | [libretro/picodrive](https://github.com/libretro/picodrive) | `733c711a477a` |
| Opera | 3DO | **Modified LGPL, non-commercial** (FreeDO terms; the LGPL's version is not stated, and the terms are only in the source headers) | [libretro/opera-libretro](https://github.com/libretro/opera-libretro) | `a501a278d057` |
| AnyBOR | OpenBOR | **Non-commercial**: the OpenBOR 3400 and 3741 engines inside it forbid sale (`LICENSES/OpenBOR-3400.txt`; 3741's text is the same); AnyBOR's own work and its other engines BSD 3-clause; its libraries each their own (`LICENSES.md`) | [retrodiv/AnyBOR-libretro](https://github.com/retrodiv/AnyBOR-libretro) | `4e93b1e9f41a` |
| Flycast | Dreamcast, Naomi | GPL v2 | [flyinghead/flycast](https://github.com/flyinghead/flycast) | `a172e0001351` |
| MAME 0.289 | Arcade | GPL v2 (`COPYING`; some files under less restrictive terms, as their headers say). Its plugins beside it: `boot.lua` BSD 3-clause, the high-score plugin CC0, its JSON library MIT | [libretro/mame](https://github.com/libretro/mame) | `5f5a07748ce5` (libretro's own build, not built here) |
| PPSSPP | PSP | GPL v2 or later | [hrydgard/ppsspp](https://github.com/hrydgard/ppsspp) | `c989c2553e10` |
| Dolphin | GameCube (and Wii, from the same core) | GPL v2 or later | [libretro/dolphin](https://github.com/libretro/dolphin) | `1a0f97270b70` |
| mupen64plus-libretro-nx (bundles GLideN64) | Nintendo 64 | GPL v2 | [libretro/mupen64plus-libretro-nx](https://github.com/libretro/mupen64plus-libretro-nx) | `f275caf4b2bf` |
| PCSX ReARMed | PlayStation | GPL v2 or later | [libretro/pcsx_rearmed](https://github.com/libretro/pcsx_rearmed) | `ba61a4fdee1f` |
| Beetle Saturn | Saturn | GPL v2 or later | [libretro/beetle-saturn-libretro](https://github.com/libretro/beetle-saturn-libretro) | `ed549bdac0e1` |
| Beetle PCE Fast | TurboGrafx-16, TurboGrafx-CD | GPL v2 or later | [libretro/beetle-pce-fast-libretro](https://github.com/libretro/beetle-pce-fast-libretro) | `2f623abd0332` |
| Beetle NeoPop | Neo Geo Pocket Color | GPL v2 or later | [libretro/beetle-ngp-libretro](https://github.com/libretro/beetle-ngp-libretro) | `a50d5ac288a8` |
| Beetle VB | Virtual Boy | GPL v2 or later | [libretro/beetle-vb-libretro](https://github.com/libretro/beetle-vb-libretro) | `83ed42608601` |
| FCEUmm | NES | GPL v2 or later | [libretro/libretro-fceumm](https://github.com/libretro/libretro-fceumm) | `236ccdfc911e` |
| Gambatte | Game Boy, Game Boy Color | GPL v2 | [libretro/gambatte-libretro](https://github.com/libretro/gambatte-libretro) | `d9d6cd06382d` |
| ProSystem | Atari 7800 | GPL v2 or later | [libretro/prosystem-libretro](https://github.com/libretro/prosystem-libretro) | `8a88014287c7` |
| Stella 2014 | Atari 2600 | GPL v2 | [libretro/stella2014-libretro](https://github.com/libretro/stella2014-libretro) | `4a7da82595d2` |
| melonDS | Nintendo DS | GPL v3 or later | [libretro/melonDS](https://github.com/libretro/melonDS) | `66b5d2634cd0` |
| DraStic FreeBIOS | DS BIOS replacement inside melonDS | BSD 2-clause | bundled in the fork above | `66b5d2634cd0` |
| vecx | Vectrex | GPL v3; **the Vectrex system ROM inside it**, Smith Engineering's non-commercial permission (above) | [libretro/libretro-vecx](https://github.com/libretro/libretro-vecx) | `8f671cc9d737` |
| OpenCDi | Philips CD-i | MIT. **Modified**: the disc drive for the console's disc change and lists (the patch is in `cores/build-core.sh`). The Rust crates built into it, each at the commit its package names, under MIT where it offers MIT, except claxon (Apache 2.0), chd (BSD 3-clause) and zlib-rs (zlib); their texts are in `licences/`, `opencdi-*` | [sigsantilio/opencdi](https://github.com/sigsantilio/opencdi) | `12b4a2b456ce` (release 0.4.4) |
| mGBA | Game Boy Advance | MPL 2.0 | [libretro/mgba](https://github.com/libretro/mgba) | `e31759b24e7a` |
| Azahar | Nintendo 3DS | GPL v3: most of its files are GPL v2 or later, and some it is built from are GPL v3 or later (`src/core/core.cpp` among them), though the repository's licence file is the GPL v2's. **Modified**: each game sets its own folders (the patch is in `cores/build-core.sh`), and built without Azahar's compiled-in blob of the 3DS's keys | [azahar-emu/azahar](https://github.com/azahar-emu/azahar) | `219d743a1e69` (release 2126.2) |

**Not carried from Cabinet:** `gw-libretro` (Game & Watch) and `vemulator`
(Dreamcast VMU minigames) were iOS-only in Cabinet by decision and are not built
here. See `frontend/src/catalog.cpp`.

## Files shipped inside the image that are not cores

| What | Where it comes from | Licence |
|---|---|---|
| **The screen looks** (#122), `/usr/share/cabinetos/shaders/` | RetroArch's GLSL shaders from [libretro/glsl-shaders](https://github.com/libretro/glsl-shaders) at `435612fe4f10`, unmodified, read at run time and never compiled into the frontend; `frontend/data/shaders/`, fetched by `tools/fetch-shaders.py` | Each file's own: **public domain** for crt-lottes (Timothy Lottes), lcd3x (Gigaherz) and sharp-bilinear-simple; **GPL** for crt-easymode and its halation version (EasyMode), crt-geom (cgwg, Themaister, DOLLS), zfast-crt and zfast-lcd (Greg Hogan), crt-aperture (EasyMode), crt-guest-dr-venom (guest.r), the Game Boy dot-matrix (Harlequin) and its colour version (LuigiRa, GPL v3 or later); crt-guest-dr-venom's colour tables (LUTs) are torridgristle's, with no licence stated. lcd-grid-v2 (cgwg) and some helper passes of halation and guest carry no header; cgwg distributes his shaders under the GPL (his note in crt-geom), and the helpers are parts of GPL works, so they are treated as GPL. The repository has no licence file of its own to fetch; the GNU GPL texts in `licences/` (`mame-gpl2.txt` for version 2, `pcsx2.txt` for version 3) are the ones these headers name |
| **The Vectrex screen sheets** (#224), `/usr/share/cabinetos/vectrex/` | the `Game Overlay` folder of [libretro/overlay-borders](https://github.com/libretro/overlay-borders) (`1080 GCE Vectrex`) at `385490fa8`, 38 PNG files, unmodified, fetched at build time by `tools/fetch-vectrex-overlays.py` (as the shaders are); which sheet belongs to which game is this project's own table, `frontend/data/vectrex-overlays.json`, after Cabinet's | **MIT** for the drawings, which are vector recreations by THK and Gigapig of the HyperSpin community, cut for RetroArch by thatman84 (credited in each file's `.cfg`, and the attribution libretro asked for in its issue #6); the repository's MIT text is `licences/overlay-borders.txt`. **The designs underneath are GCE's, 1982 to 1984, and belong to Smith Engineering**, under the same non-commercial permission as the system ROM (above); ten sheets carry the titles and marks of the games' licensors (Paramount, Namco, Atari, Konami, Cinematronics) as the printed sheets did |
| **PPSSPP system files** — fonts, VFPU tables, `compat.ini`, the atlases | PPSSPP's own `assets/`, installed by `cores/build-core.sh` | GPL v2 or later, as PPSSPP (the PSP fonts carry no licence of their own; the Japanese and Latin ones were replaced in 2020 by a PPSSPP contributor's) |
| **FFmpeg**, statically linked inside PPSSPP | the prebuilt `ffmpeg/linux/x86_64` in PPSSPP's own tree | LGPL v2.1 or later |
| **Noto Sans** and Noto Sans CJK, the interface type | already in the Bazzite base; nothing is bundled | SIL Open Font License 1.1 |
| **The Wii bridge**, `/usr/libexec/cabinetos-wii-bridge` | this repository's `wiibridge/`, a program of its own that the console app only starts; it carries Dolphin's extension encryption (`encryption.cpp`/`.h`) from `libretro/dolphin` at `1a0f97270b70`, credited in each file | GPL v2 or later, as Dolphin |
| **LinkUp's program**, `/usr/libexec/cabinetos-linkup` | this repository's `linkup/`, MIT like the console app, a program of its own so a firewall can tell it from the console. It links GStreamer (LGPL), libnice (LGPL and MPL), libpipewire (MIT), OpenSSL (Apache-2.0), libcurl (curl) and json-c (MIT), each from Fedora, as the image's packages |
| **PCSX2**, linked into `cabinetos-ps2.so` | upstream `PCSX2/pcsx2` at v2.8.2, built by `cores/build-pcsx2.sh` | GPL v3 or later |
| **PCSX2's resources** — `GameIndex.yaml`, the Redump database, fonts, GS shaders | PCSX2's own `bin/resources` | GPL v3 or later, as PCSX2, except its fonts and flags: Roboto (Apache 2.0), Twemoji (Apache 2.0 code, CC BY 4.0 artwork, credited in its licence file), promptfont (OFL 1.1), the flag icons (MIT); `fa-solid-900.ttf` (Font Awesome) carries no licence file at that version |
| **PCSX2's game patches**, `patches.zip` | built by `cores/build-pcsx2.sh` from `PCSX2/pcsx2_patches` at `9f82a4d2b8a2`, as PCSX2's own releases carry it | none stated: the repository has no licence file. Community-written patches, distributed by PCSX2 with every release |
| **rapidyaml** and **c4core**, carried beside the emulator | Fedora's packages, copied because the Bazzite base lacks them: rapidyaml 0.10.0 and c4core 0.2.8, whose texts are fetched at those releases | MIT; one file of c4core's (`src/c4/ext/sg14/inplace_function.h`) is under the Boost Software License, its `LICENSE-BOOST.txt` |
| **RPCS3**, in `/usr/lib/cabinetos/rpcs3` | the RPCS3 team's official Linux build `0.0.42-20076-1707d7fc` (release `build-1707d7fc…` of `RPCS3/rpcs3-binaries-linux`), unmodified, pinned by checksum in `build_files/install-rpcs3.sh`; source is `RPCS3/rpcs3` at commit `1707d7fc883ef48ff21bdcbb0141a3211ae09cb2` | GPL v2 |
| **The libraries RPCS3's build carries** (Qt 6, FFmpeg, SDL 3, OpenCV, OpenAL and others, in its `usr/lib`) | bundled by the RPCS3 team in the same build, unchanged | each under its own licence, as RPCS3 ships them (Qt LGPL v3, FFmpeg LGPL v2.1 or later, SDL zlib) |
| **xemu's blank Xbox hard drive**, `/usr/share/cabinetos/xemu/xbox_hdd.qcow2` | `xbox_hdd.qcow2` from `xemu-project/xemu-dashboard` release `v20260516-0955`, unmodified, pinned by checksum in `build_files/install-xemu-drive.sh`. It holds the open-source xemu-dashboard and nothing of Microsoft's | MIT, with the libraries the dashboard is built from (nxdk and others) under their own licences, as xemu-dashboard ships them |
| **The libraries compiled into Azahar's core** (Boost, dynarmic, xbyak, fmt, Crypto++, LibreSSL, zstd, teakra, faad2, SoundTouch, glslang, SPIRV-Tools, sirit, Vulkan Memory Allocator, xxHash, inih and others), and its open-source stand-ins for the 3DS's system archives (the shared font and the bad-word list among them, generated by B3n30/citra_system_archives) | Azahar's own submodules and `externals/` at the core's pinned commit, linked statically by its own CMake, unchanged | each under its own licence, as Azahar's own builds carry them |
| **The libraries compiled into AnyBOR's core** (libvpx, libpng, zlib, libogg, libvorbis, a RAR5 reader, miniz, LZ4, libco, dlmalloc and others) | AnyBOR's own vendored sources at the core's pinned commit, linked statically by its own build, unchanged. Their full notices are compiled into the core, which writes them out as `anybor-license-notices.txt` in the console's save folder | each under its own licence, as `LICENSES.md` in AnyBOR's repository lists them |
| **FinalBurn Neo's high-score list**, `/usr/lib/cabinetos/cores/fbneo/hiscore.dat` | FinalBurn Neo's own `metadata/hiscore.dat` at the core's pinned commit, unchanged, put beside the core by `cores/build-core.sh` | as FinalBurn Neo, whose repository states no other licence for it. Its header credits Leezer and the unofficial hiscore.dat of highscore.mameworld.info, which it is based on, with FinalBurn Neo's own additions marked |
| **Dolphin's `Sys` folder** — per-game settings, the Wii's `shared2` files, shaders, the cheat code handler | Dolphin's own `Data/Sys` at the core's pinned commit, installed by `cores/build-core.sh` | GPL v2 or later, as Dolphin, except the GameCube fonts (Droid Sans, Apache 2.0, `GC/font-licenses.txt`) |
| **The Triforce patch codes** (#618), `/usr/share/cabinetos/triforce-game-settings/` | two Dolphin game settings files written in this repository's `frontend/data/triforce-game-settings/`, holding fan-made patch codes for Mario Kart Arcade GP (GKPJ6E) and Mario Kart Arcade GP 2 (GNLE82), gathered from Batocera (`batocera.linux` at `2d912a1`) and Dolphin's own GNLE82.ini, each file naming every code's author and source: crediar's from Nintendont (commit `19b1b15`) and his Dolphin Triforce fork (commit `cc7a5c35a6`); mamefan2018's and ducon2016's from the emuline.org forum, 2023; two of GP's (Card Saving Fix, Game Over Hang Fix) by an author not found | crediar's: GPL v2 (Nintendont) and GPL v2 or later (his Dolphin fork); the forum codes: none stated, short codes shared for players to use, as PCSX2's game patches are |
| **The Xbox EEPROM**, `/usr/share/cabinetos/xemu/eeprom.bin` | made once by this project's `tools/xbox-eeprom.py`, which is xemu's own EEPROM generator translated into Python | Data the tool made: random keys and serial numbers, and xemu's default settings block. The tool is LGPL v2 or later, as the xemu file it comes from (`licences/xemu-eeprom-lgpl.txt`) |
| **Xenia Edge**, in `/usr/lib/cabinetos/xenia` | its developer's official Linux build, release `4ad875a` of `has207/xenia-edge` (`xenia_edge_linux.AppImage`), unmodified, pinned by checksum in `build_files/install-xenia.sh`; source is `has207/xenia-edge` at commit `4ad875acb557910b42d39749787bc55a4b75d6e7` | BSD 3-Clause |
| **Xenia Edge's Kinect build**, in `/usr/lib/cabinetos/xenia-kinect` (#890) | this project's maintainer's fork of Edge, release `kinect-0.3` of `MMagTech/xenia-edge` (`xenia_edge_kinect-0.3_linux.AppImage`), unmodified, pinned by checksum in `build_files/install-xenia-kinect.sh`; source is `MMagTech/xenia-edge` at commit `99988cedca9f7b882a972521a5e97435c6b36127`, whose own Kinect page, under "Credits and sources", names whose work the Kinect part rests on | BSD 3-clause |
| **The libraries Xenia Edge's builds carry** (GTK 3, GLib, cairo, SDL 3, X11 libraries and others, in its `usr/lib`) | bundled by each one's own AppImage build, unchanged | each under its own licence, as Edge ships them (GTK, GLib and cairo LGPL, SDL zlib, the X11 libraries MIT) |
| **Vita3K**, in `/usr/lib/cabinetos/vita3k` | its developers' official Linux build, numbered build `4210` of `Vita3K/Vita3K-builds` (`Vita3K-x86_64.AppImage`), unpacked without its launcher and unmodified apart from one link naming its own Vulkan loader, pinned by checksum in `build_files/install-vita3k.sh`; source is `Vita3K/Vita3K` at commit `649d7d69b2da2eb55f17233376f861a3a32cf12a` | GPL v2 or later |
| **The libraries Vita3K's build carries** (glibc, Qt 6, FFmpeg with x264 and Xvid, Mesa's Vulkan drivers, the X11 and Wayland libraries and others, in its `lib`; SDL 3 is linked into the program) | bundled by Vita3K's own AppImage build, unchanged | each under its own licence, as Vita3K ships them (glibc LGPL v2.1 or later, Qt LGPL v3, FFmpeg LGPL v2.1 or later, x264 and Xvid GPL v2 or later, Mesa MIT, SDL zlib, the X11 libraries MIT) |
| **Cemu**, in `/usr/lib/cabinetos/cemu` | built from source by `cores/build-cemu.sh`, unmodified, `cemu-project/Cemu` at commit `4e3c824faa00f6b85782db019f20f29f063f3a2a`, with Cemu's own game profiles and resources from the same commit | MPL 2.0, except its shared fonts (Noto Sans CJK, OFL 1.1) |
| **The libraries compiled into Cemu** (wxWidgets, Boost, fmt, SDL 3, OpenSSL, curl, glslang, pugixml, libzip, zstd and others) | built by Cemu's own vcpkg recipe at the versions its pinned commit names, linked statically, unchanged | each under its own licence (wxWidgets licence, Boost licence, fmt MIT, SDL zlib, OpenSSL Apache 2.0, curl MIT-style, glslang BSD-style, pugixml MIT, libzip BSD 3-Clause, zstd BSD) |
| **shadPS4**, in `/usr/lib/cabinetos/shadps4` | built from source by `cores/build-shadps4.sh`, **modified**: a game may ask the video player something as playback starts, a pause does not use up a game's wait, and a small lighting table drawn by the graphics chip is handed back to a game that reads it (the patches are in that script), `shadps4-emu/shadPS4` at commit `f8a5e8651821263bf756f85884c9579da77d5692` (v.0.22.0); copyright 2024-2026 shadPS4 Emulator Project | GPL v2 or later |
| **The libraries compiled into shadPS4** (FFmpeg, SDL 3, LibreSSL, OpenAL Soft, Dear ImGui, FreeType, Boost, fmt, spdlog, protobuf, abseil, glslang, sirit, zydis, xbyak, Vulkan Memory Allocator, ZArchive, zstd, zlib-ng, libpng, libusb, LibAtrac9, minimp3, dr_flac and others) | its own submodules at its pinned commit, linked statically by its own CMake, unchanged | each under its own licence, as shadPS4's own builds carry them (FFmpeg and OpenAL Soft LGPL) |
| **The Fraunhofer FDK AAC decoder**, compiled into shadPS4 | Android's `platform/external/aac` at `ee76460efbdb147e26d804c798949c23f174460b`, shadPS4's own submodule, unchanged | the FDK AAC licence (`licences/shadps4-fdk-aac.txt`), which grants no patent licence and which some read as not compatible with the GPL; shadPS4 builds and hands out its own releases with it, and this one is built the same way |
| **sm2-emu**, in `/usr/lib/cabinetos/sm2emu` | built from source by `cores/build-sm2emu.sh`, unmodified, `dmanlfc/sm2-emu` at commit `4c290c558afaaa85956fa2364971c92cfde707cf` (v0.9.56), with its own game list and translations from the same commit; copyright 2025+ Daniel Martin (dmanlfc) and the sm2-emu contributors | GPL v3 or later, with additional terms under its section 7 (its `NOTICE`: keep its copyright notices and author attributions, do not misrepresent its origin, and a modified copy takes another name); the code it takes from MAME's Model 2 driver stays BSD 3-Clause |
| **The libraries compiled into sm2-emu** (Musashi, ymfm, Dear ImGui, pugixml, miniz, the LZMA SDK, stb, VulkanMemoryAllocator, SheenBidi) | its own submodules and committed sources at its pinned commit, linked statically by its own CMake, unchanged | each under its own licence (Musashi MIT, ymfm BSD 3-Clause, Dear ImGui MIT, pugixml MIT, miniz MIT, the LZMA SDK and stb public domain, VulkanMemoryAllocator MIT, SheenBidi Apache 2.0) |
| **Supermodel**, in `/usr/lib/cabinetos/supermodel` | built from source by `cores/build-supermodel.sh`, **modified**: a machine whose net board is linked to itself runs as the only cabinet (the patch is in that script), `trzy/Supermodel` at commit `14815455dc28fca2c8662fb1ed99d447ecf8f364` (v0.3a-20261025-git-1481545), with its own game list and crosshair pictures from the same commit; copyright 2003-2026 The Supermodel Team | GPL v3 or later |
| **The libraries compiled into Supermodel** (GLEW, minizip, TinyXML-2, Dear ImGui, minimp3, and Musashi, its 68000 core) | its own `Src/Pkgs` and `Src/CPU/68K/Musashi` at its pinned commit, built by its own makefile, unchanged | each under its own licence (GLEW BSD 3-Clause and MIT, minizip zlib, TinyXML-2 zlib, Dear ImGui MIT, minimp3 CC0; Musashi under the GPL, by its author's permission, as its header says) |
| **SDL2_net**, `/usr/lib/cabinetos/supermodel/lib/libSDL2_net-2.0.so.0` | Fedora 45's package, version 2.4.0, copied unchanged beside Supermodel, which the image's base lacks | zlib |
| **xemu-chihiro**, `/usr/lib/cabinetos/xemu-chihiro/bin/xemu-chihiro` | built from source by `cores/build-xemu-chihiro.sh`, unmodified, `Tovarichtch/xemu` at commit `98fbd75dd0f3088a4988abc1698feb37b844a41a` (v0.8.134-410-g98fbd75dd0, its perf-experimental branch), Tovarichtch's fork of xemu, itself a fork of QEMU; stripped and renamed, its fonts, pictures and shader seeds compiled in | GPL v2, with parts under licences compatible with it, each file saying which (its `LICENSE`) |
| **The libraries compiled into xemu-chihiro** (Dear ImGui, ImPlot, toml++, glslang, volk, SPIRV-Reflect, VulkanMemoryAllocator, Berkeley SoftFloat, xxHash, nv2a_vsh_cpu, and the code genconfig and keycodemapdb generate) | the subprojects its `.wrap` files pin at its pinned commit, built by its own meson, unchanged | each under its own licence (Dear ImGui, ImPlot, toml++, volk, VulkanMemoryAllocator and genconfig MIT, glslang BSD 3-Clause and others, SPIRV-Reflect Apache 2.0, Berkeley SoftFloat BSD 3-Clause, xxHash BSD 2-Clause, keycodemapdb BSD, nv2a_vsh_cpu public domain) |
| **libslirp**, xemu-chihiro's one library the base lacks | Fedora 45's package, installed by `build_files/install-xemu-chihiro.sh` | BSD 3-Clause and MIT |
| **Linux Loader**, in `/usr/lib/cabinetos/linuxloader` | aderumier's fork of `lindbergh-loader/linuxloader`, its own Linux build at release `linux-v3.7.0` (`linuxloader-linux.tar.gz`): the programs `linuxloader` and `linuxloader64` and its own libraries for the games (`linuxloader.so`, `linuxloader64.so` with its links `g7_rt.so` and `halo_rt.so`, `libsegaapi.so` with FAudio inside, Initial D's `libkswapapi.so` and `libposixtime.so`, `libGLEW` and `libarcaderegistry`), laid over the official build of release `v3.0.15` (`linuxloader.AppImage`), unpacked without its launcher and with every library the image has itself taken out, which gives the rest (Hummer's two stubs `libGLcore.so.1` and `libnvidia-tls.so.1`, and the libraries below); both unmodified and pinned by checksum in `build_files/install-linuxloader.sh`; source is `aderumier/linuxloader` at commit `4548e84ee746315024571b85cebc07463fa91377` and `lindbergh-loader/linuxloader` at commit `96334eb3c5bc028d8941ea4e180166f53d06cda7` | Creative Commons Attribution-NonCommercial-ShareAlike 4.0 (its README) |
| **The libraries Linux Loader's build carries that the image lacks** (SDL3_image, SDL3_ttf, freeglut, GLU, the X11 libraries Xmu, Xt, SM and Xdmcp, ncurses 5, `libstdc++.so.5`, pcsclite, sndio, NVIDIA's Cg runtime, OpenAL Soft, OpenSSL 0.9.7, FLAC, ICU 70, libedit, lm-sensors, libbsd, libmd, libcap, AppArmor, LZ4 and PulseAudio's `libpulsecommon` and `libpulsedsp`, in its `usr/lib32`) | bundled by Linux Loader's own AppImage build from Ubuntu's packages and its repository's own copies (Cg, OpenAL, OpenSSL), unchanged | each under its own licence, as Linux Loader ships them (SDL3_image and SDL3_ttf zlib, freeglut and the X11 libraries MIT, GLU SGI Free Software B, ncurses MIT, `libstdc++.so.5` GPL v3 with the GCC runtime exception, pcsclite BSD, sndio ISC, Cg NVIDIA's Cg licence, OpenAL Soft and PulseAudio's LGPL v2.1 or later, OpenSSL 0.9.7 the OpenSSL and SSLeay licences, FLAC, libedit, libbsd, libmd and LZ4 BSD, ICU the Unicode licence, lm-sensors and AppArmor LGPL, libcap BSD or GPL) |
| **OpenSSL 1.0, 32-bit, for Linux Loader's games** (`libssl.so.1.0.0` and `libcrypto.so.1.0.0`, in Linux Loader's `usr/lib32`), for the Raw Thrills games built against it (#840) | Ubuntu 14.04's `libssl1.0.0` package, version `1.0.1f-1ubuntu2.27` for i386, unchanged, pinned by checksum in `build_files/install-linuxloader.sh` | the OpenSSL and SSLeay licences |
| **windowsarcadeloader** (Windows Arcade), in `/usr/lib/cabinetos/windowsarcadeloader` (`dist/`, `systemprofiles/`) | built from source by `cores/build-windowsarcadeloader.sh` with its own `build.sh`, unmodified, `aderumier/windowsarcadeloader` at commit `0dbc4ba5f04f809c1af8b816d6fe4f219df63704` (release v0.15): the launcher, its Windows payloads (one of them, an input bridge, compiled by Ubuntu 24.04's Mono), its game profiles, all from the same commit | GPL v3 or later (its `Cargo.toml`; the text is its `LICENSE`) |
| **The crates compiled into windowsarcadeloader** (SDL 3's bindings, serde and serde_yaml_ng, anyhow, ctrlc, evdev, eframe, x11rb, backhand, windows-sys and the rest its `Cargo.lock` names) | from crates.io at the versions its pinned `Cargo.lock` gives, which the build checks it did not move, compiled in by Cargo, unchanged | each under its own licence, as crates.io records it for that version |
| **GE-Proton11-17**, the Wine Windows Arcade runs games in, `/usr/lib/cabinetos/windowsarcadeloader/wine-runners/GE-Proton11-17-x86_64` | GloriousEggroll's official build, release `GE-Proton11-17` of `GloriousEggroll/proton-ge-custom` (`GE-Proton11-17-x86_64.tar.gz`), its Wine tree (`files/`) unmodified and without the Steam wrapper around it, pinned by sha256 and sha512 in `build_files/install-windowsarcadeloader.sh`; its `LICENSE`, `LICENSE.OFL` and `PATENTS.AV1` kept beside it; source is that repository at tag `GE-Proton11-17` (commit `7c13facdcacbd29e3fc34e0af848f03165c244af`) with the submodules it pins | Proton's BSD 3-Clause (its `LICENSE`, which also names most of the parts below) |
| **What GE-Proton carries that its `LICENSE` names** (Wine with wine-staging, DXVK, vkd3d-proton, wine-mono with FAudio inside it, wine-gecko, the Liberation, Source Han Sans, Ume and Noto fonts, OpenVR, dav1d, and the Rust libraries of its media code), and what the Wine tree shows beside them (d7vk, vkd3d, FFmpeg) | built by GE-Proton's own recipe from the commits its tag pins, unchanged | each under its own licence: Wine, vkd3d-proton and vkd3d LGPL 2.1 or later; DXVK, d7vk and FAudio zlib; FFmpeg LGPL 2.1 or later (configured without its GPL parts, GE-Proton's `Makefile.in`); dav1d BSD 2-Clause, with the Alliance for Open Media's patent licence (`PATENTS.AV1`); wine-mono MIT around parts under the GPL, LGPL, MIT X11, BSD and MSPL its `LICENSE` lists; wine-gecko MPL 2.0; OpenVR BSD 3-Clause; the Rust libraries MIT; the fonts the SIL Open Font License 1.1 (`LICENSE.OFL`), Ume's its own free licence |
| **The other libraries in GE-Proton's tree**, which its `LICENSE` does not name (espeak-ng, piper, vosk and onnxruntime for its speech support, libsoup, libxml2, libpcap, sbc, graphene, xkbcommon, vkBasalt, its own Vulkan layers, dxvk-nvapi, in `lib/x86_64-linux-gnu` and `lib/wine`) | built by GE-Proton's own recipe from the commits its tag pins, unchanged | each under its own licence, as its own project gives it at the commit GE-Proton pins; not yet read one by one here |
| **Visual Pinball X** (pinball), in `/usr/lib/cabinetos/vpinball` | the Visual Pinball team's official Linux BGFX build `10.9.0-7267-6a54969e2` (release `v10.9.0-7267-6a54969e2` of `vpinball/vpinball`, `VPinballX_BGFX-…-linux-x64-Release.tar.gz`), unmodified but for two plugins left out (`inspector`, `remote-control`), pinned by checksum in `build_files/install-vpinball.sh`; source is `vpinball/vpinball` at that release's commit `6a54969e2` | **GPL v3 or later** for every file marked `license:GPLv3+`, which is most of it and every plugin; the rest is still under the inherited **old MAME-like licence** (its `LICENSE`): redistributions may not be sold or used commercially, must carry its copyright notice, and a modified build must come with its whole source. The third-party code it names is listed in its own `/usr/lib/cabinetos/vpinball/docs/license.txt`, in the image |
| **PinMAME**, Visual Pinball X's plugin for tables that run a real machine's ROM (`plugins/pinmame/libpinmame.so`) | built by the Visual Pinball team into the same release from `vpinball/pinmame`, unchanged | **BSD 3-Clause** for every file marked so, the rest still the **old MAME licence** it is moving off (non-commercial, as above). No machine ROM ships: each table's ROM comes in its folder from the library owner's own RomM |
| **The libraries Visual Pinball X's build carries** (bgfx, FreeImage, FFmpeg, SDL 3 with SDL_ttf and SDL_image, OpenXR's loader, libwinevbs; and beside its plugins libaltsound, libdmdutil with libzedmd, libserialport, sockpp, libusb and cargs, libdof with libftdi and hidapi, libserum, libvni and libpupdmd) | bundled by the Visual Pinball team in the same build, unchanged | each under its own licence, as VPX ships them (bgfx BSD 2-Clause, FreeImage the FreeImage Public Licence or GPL, FFmpeg LGPL v2.1 or later, SDL zlib, OpenXR's loader Apache 2.0, libwinevbs Wine's VBScript engine, LGPL v2.1 or later as Wine, with no licence file of its own, libaltsound BSD 3-Clause, libdmdutil and libdof GPL v3 or later, libzedmd and libpupdmd GPL v3, libserum and libvni GPL v2, libserialport LGPL v3, sockpp BSD 3-Clause, libusb, libftdi LGPL v2.1, hidapi BSD or GPL, cargs MIT) |
| **Sunshine** (Remote Play), `/usr/bin/sunshine` and `/usr/share/sunshine` | built from source by `cores/build-sunshine.sh` with LizardByte's own Fedora 45 recipe, `LizardByte/Sunshine` at tag `v2026.914.233613`, **modified**: our patches in `cores/sunshine-patches/` (#304); `build_files/install-sunshine.sh` removes only the file capability the package sets and its own service and launchers | GPL v3 |
| **The libraries compiled into Sunshine** (FFmpeg, and x264 for its CPU encoder, which the console does not use) | linked statically by LizardByte's build recipe, unchanged | each under its own licence (FFmpeg LGPL 2.1 or later / GPL, x264 GPL v2 or later) |
| **Tailscale** (Remote Play away from home), `/usr/bin/tailscale` and `/usr/sbin/tailscaled` | already in the Bazzite base (1.102.4); nothing is bundled, only its service given CabinetOS's settings | BSD 3-Clause |
| **miniupnpc**, Sunshine's one library the base lacks | Fedora 45's package, installed as Sunshine's dependency | BSD 3-Clause |
| **The Remote Play tile**, `/usr/share/cabinetos/remoteplay/cabinetos.png` | drawn by this project's `tools/make-remoteplay-tile.py` (the boot logo's cabinet, redrawn), the name set in Noto Sans | MIT, as CabinetOS; Noto Sans is OFL 1.1, which places no condition on a picture drawn with it |
| **Sinden's light-gun software**, in `/usr/lib/cabinetos/sinden` (`LightgunMono.exe`, its settings file, `readme.txt` and `License.txt`) | Sinden Technology's Linux software 2.05, its Ubuntu 22.04 beta build (`LightgunUbuntu_22_04`), from Sinden's 2.07b package (`SindenLightgunSoftwareReleaseV2.07b.zip`), unchanged and pinned by checksum in `build_files/install-sinden.sh`; one copy runs for each gun while a light-gun game or the calibration screen wants its aim, with its own copy of the settings file (`/usr/libexec/cabinetos-sinden`). Left out: the package's `libSdlInterface.so`, for Sinden's own calibration window, which the console never opens | **Sinden's own licence, not an open one** (`License.txt` beside it): only Sinden Technology may distribute the software, it is for use with Sinden's guns only, and it may not be changed or taken apart. Sinden Technology gave this project permission to ship it in the image, unchanged and with that file (`docs/decisions/2026-11-02-sinden-software-in-the-image.md`) |
| **Its camera library**, `/usr/lib/cabinetos/sinden/libCameraInterface.so` | built for Fedora by this project from source Sinden Technology sent, against Fedora 44's libjpeg-turbo, and stripped, because the package's own needs Ubuntu's libjpeg8; that source is shared nowhere, and only the built library is here | Sinden's, as the software above, by the same permission |
| **Mono** and **libgdiplus**, which run Sinden's software | Fedora 45's `mono-core` and `libgdiplus` packages, with the seven of Mono's own that `mono-core` requires (`mono-data`, `mono-data-sqlite`, `mono-extras`, `mono-mvc`, `mono-wcf`, `mono-web`, `mono-winforms`), installed by `build_files/install-sinden.sh` | MIT (Fedora's packages say so for all nine) |

PSP is the only platform whose "firmware" ships with the emulator rather than
coming from RomM. Every other system's BIOS is fetched at runtime from the
person's own server and none is redistributed.

**PLAYSTATION 2 IS NOT A LIBRETRO CORE and is listed here rather than in the
table above.** It is the whole PCSX2 emulator built as a static library, with
CabinetOS's own host layer compiled against it and the two linked into one
shared object. That makes `cabinetos-ps2.so` a combined work under the GPL v3,
and this project's own sources are offered under the same terms — see
*CabinetOS* above. **There is one patch**, three lines in
`AudioStream::CreateStream` to stop PCSX2 opening a sound device of its own; it
lives in `cores/build-pcsx2.sh` where anyone can read it, which is what GPL v3
section 5 asks of a modified version.

**PLAYSTATION 3 IS A WHOLE PROGRAM, NOT A CORE**, run beside the frontend
rather than inside it. It is the RPCS3 team's own build, shipped exactly as
they publish it, and only unpacked from its AppImage; nothing in it is patched.
**XBOX 360 IS A WHOLE PROGRAM TOO**, Xenia Edge's own build, shipped as its
developer publishes it and only unpacked; nothing is patched. The profile file
the console writes for it (`frontend/src/x360profile.cpp`) is encrypted the
way Edge encrypts its own, with the key Edge publishes in its BSD-licensed
source; no game, BIOS or firmware is involved, and Xbox 360 needs none. The
Kinect build beside it (#890) is shipped the same way, from its own fork's
release. Its games need Microsoft's system update, which does not ship: it
comes from the person's RomM, and the emulator installs it on the console.
**PLAYSTATION VITA IS A WHOLE PROGRAM TOO**, Vita3K's own numbered build,
shipped as its developers publish it and only unpacked, with a link added so
the SDL inside it finds the Vulkan loader it carries; nothing is patched. No
firmware ships: the Vita's system software and fonts come from the person's
RomM, and Vita3K installs them on the console.
**WII U IS A WHOLE PROGRAM TOO**, Cemu built here from its own source at a
pinned commit by its own recipe, with nothing patched; MPL 2.0 asks that its
source be available, and it is, at that commit. The console reads a `.wua`'s
table of contents itself (`frontend/src/wiiu.cpp`) to find a game's product
code; that is this project's own code, written from the format's description
in Exzap/ZArchive (MIT No Attribution). No game, firmware or key is involved.
**PLAYSTATION 4 IS A WHOLE PROGRAM TOO**, shadPS4 built here from its own
source at a pinned commit by its own CMake, with two fixes of ours in
`cores/build-shadps4.sh`. GPL v2 asks that its source be available, and it is,
at that commit, with the fixes in that script. No game, system module or font
of Sony's ships: they come from the person's own RomM.
**SEGA MODEL 2 IS A WHOLE PROGRAM TOO**, sm2-emu built here from its own
source at a pinned commit by its own CMake, with nothing patched, so it keeps
its name (its `NOTICE`, section 7(e)). GPL v3 asks that its source be
available, and it is, at that commit. Its additional terms ask that its
copyright notices and author attributions stay where users can reach them:
its `NOTICE` ships in `/usr/share/licenses/`, and since the console never
shows its own About screen, its copyright line is in Settings, About,
Credits. No game or firmware ships: Model 2 boards need none beyond each
game's zip.
**SEGA MODEL 3 IS A WHOLE PROGRAM TOO**, Supermodel built here from its own
source at a pinned commit by its own makefile, with nothing patched. GPL v3
asks that its source be available, and it is, at that commit. SDL2_net, the
one library it needs that the base lacks, is Fedora's own build, copied
beside it unchanged; its source is libsdl-org/SDL_net at release 2.4.0. No
game or firmware ships: Model 3 boards need none beyond each game's zip.
**SEGA CHIHIRO IS A WHOLE PROGRAM TOO**, xemu-chihiro built here from
Tovarichtch's own source at a pinned commit by its own configure and meson,
with nothing patched. GPL v2 asks that its source be available, and it is, at
that commit. No game, BIOS or key ships: each game is a file the library's
owner made, and the board's BIOS comes from their own RomM.
**SEGA LINDBERGH AND THE RAW THRILLS BOARDS ARE A WHOLE PROGRAM TOO**, Linux
Loader, aderumier's fork's own build at a pinned release over the official
project's own build, with nothing patched; its licence is non-commercial, as
six of the cores' are, and asks for credit, which the About screen's list
gives. Its source is public at both releases' commits. No game ships: each
game is its hard drive's folder from the library's owner's own RomM. A Unity
game's player is Unity's own download, which the library's owner adds to the
game (#840): the image neither holds nor fetches it.
**WINDOWS ARCADE IS A WHOLE PROGRAM TOO**, windowsarcadeloader built here
from its own source at a pinned commit by its own `build.sh`, with nothing
patched. GPL v3 asks that its source be available, and it is, at that commit.
The Wine it runs games in is GE-Proton's own release, unchanged, whose source
is public at its tag and the commits the tag pins, as LGPL asks for Wine's.
No game and no Windows file ships: each game comes from the library owner's
own RomM, and the installers its Windows setups need, Microsoft's, NVIDIA's
and a few others, are brought into that RomM by the library's owner (#762). The image holds only the loader's
list of where those come from and their checksums, as the loader itself does.
**PINBALL IS A WHOLE PROGRAM TOO**, Visual Pinball X, the Visual Pinball
team's own build at a pinned release, with nothing patched and two plugins
left out. Most of it is GPL v3 or later, whose source is public at the
release's commit; the files not yet moved, and PinMAME's, are under the old
MAME licences, which forbid selling it, as six of the cores' do, and ask for
credit, which the About screen's list gives. No table and no machine ROM
ships: each table is a folder from the library owner's own RomM (#812).
**REMOTE PLAY IS A WHOLE PROGRAM TOO**, Sunshine, built by LizardByte's own
Fedora recipe at the pinned tag, with our changes (#304). GPL v3 asks that its
source be available, modified as shipped: it is LizardByte's tag plus the
patches in `cores/sunshine-patches/`, both public, and `cores/build-sunshine.sh`
builds exactly that. Each change is offered upstream. The settings and the
one entry the console writes for it (`/usr/libexec/cabinetos-remoteplay`)
are configuration, not code of Sunshine's.
Switch (Eden) and Xbox (xemu) are not in the image at all: each console
installs them from Flathub, which distributes them (open question 21). Only
xemu's blank drive and the EEPROM are in the image, in the table above; the
Xbox BIOS and boot ROM come from the person's own RomM, like every other
system's.

## Libraries the frontend links

All are present in the Bazzite base rather than vendored here, so the image
carries them under the terms Fedora ships them with.

| Library | Used for | Licence |
|---|---|---|
| SDL3 | Window, input, audio | zlib licence |
| Mesa (EGL, GLES) | The graphics context | MIT |
| FreeType | Text rasterising | FTL or GPL v2 |
| libjpeg-turbo, libpng | Cover art | BSD-style, libpng licence |
| libcurl | The RomM client | curl licence (MIT-style) |
| json-c | Parsing RomM's responses | MIT |
| libarchive | ROM archives, and PSP save zips | BSD 2-clause |
| zlib | Compression under several of the above | zlib licence |

**rcheevos** (github.com/RetroAchievements/rcheevos, MIT) is compiled into
the frontend for RetroAchievements (#74): the copy in
`frontend/third_party/rcheevos/`, unmodified, at tag v12.5.0 (commit
`1433173220a7`), with its `LICENSE` beside it and the files left out listed in
its `VERSION`. It is the library RetroArch, Dolphin and PCSX2 use.

**libretro's API headers** (MIT, the RetroArch team) are compiled into the
frontend: it is the frontend half of the contract every core is built
against. `frontend/src/libretro.h` is RetroArch's
`libretro-common/include/libretro.h` at `b89692c53291`, unmodified;
`frontend/src/libretro_vulkan.h` is its `libretro_vulkan.h` at
`f2c420915417`, changed only by a note and the include of `libretro.h`
beside it, as the file says. Their licence is the head of each file, and
`licences/libretro-api.txt` and `libretro-api-vulkan.txt`.

**Sigil** (github.com/rommapp/argosy-sigil, MPL 2.0) is compiled into the
frontend for Switch saves (#346): the copy in `frontend/third_party/sigil/`,
unmodified, at commit `a82df252bc48` (the one RomM builds in), with its
`LICENSE` and `licenses/` beside it, and the parts of the two libraries it
carries that its build compiles, each with its licence: libchdr (BSD
3-clause) and, inside it, zlib (zlib licence), zstd (BSD 3-clause), the LZMA
SDK (public domain) and dr_flac (public domain or MIT-0); and tiny-AES-c (The
Unlicense). What was left out is listed in its `VERSION`. MPL 2.0 covers
Sigil's own files, which are unchanged, and their source is in this
repository at the commit the image is built from.

**Signing in to RetroAchievements sends data to RetroAchievements**, and only
then: it is opt-in, per person, in Settings. The username and password go to
retroachievements.org once; afterwards the console sends the token it was
given, which game is being played (its RetroAchievements fingerprint, from
RomM), each achievement as it is earned, and a periodic "still playing" note,
as every RetroAchievements client does. Its User-Agent names CabinetOS, its
version and the emulator. Nothing is sent for anybody who has not signed in.

**SDL_GameControllerDB** (github.com/mdqinc/SDL_GameControllerDB, zlib
licence) is carried as data, not linked: `gamecontrollerdb.txt` in
`/usr/share/cabinetos/`, unmodified. Pinned in this repository
(`frontend/data/`, installed with the frontend so an update ships one file) and
updated when a player reports a pad, by a pull request
(`.github/workflows/pad-db-update.yml`) that names the upstream commit; first pinned at `c6d6e7ecca57`
(2026-09-24). It is the community's list of controllers SDL does not know by
itself (issue #66).

**GameTDB's Wii database** (www.gametdb.com, community-kept since 2009) is
carried as data: `/usr/share/cabinetos/wii-controls.txt`, an extract of which
controllers each Wii game accepts, made by `tools/wii-controls.py` from the
full `wiitdb.xml` and pinned in `frontend/data/` with the database version in
its first line. GameTDB's file offers it "for anyone to use in any Wii-related
project" and asks for permission only for use on a website. It decides which
Wii games play on an ordinary pad (docs/PROJECT.md open question 35).

**GameTDB's Wii U database** is carried the same way:
`/usr/share/cabinetos/wiiu-controls.txt`, made by `tools/wiiu-controls.py` from
the full `wiiutdb.xml`, its version in its first line. The Wii U file carries
no statement of its own; GameTDB's FAQ describes all its databases as "for
anyone to use in any game-related project". It decides which Wii U games play
on an ordinary pad (open question 36).

**The home light-gun list**, `/usr/share/cabinetos/light-gun-games.txt`, is
made by `tools/light-gun-games.py` from three sources, each read at the commit
its first lines name, and kept in `frontend/data/`. Which games take a gun
comes from **Batocera's list of games** (the `resources/gamesdb.xml` of
github.com/batocera-linux/batocera-emulationstation, MIT, its text in
`licences/batocera-gamesdb.txt`), with the games it misses and less the ones
it has wrong, each with its source, in `frontend/data/light-gun-games-checked.txt`.
Each release's name, CRC and product code come from **libretro-database**'s
copies of No-Intro's and Redump's databases (github.com/libretro/libretro-database,
`metadat/no-intro` and `metadat/redump`, CC BY-SA 4.0, its text in
`licences/libretro-database.txt`), so the list itself is shared under CC BY-SA
4.0 as well; the console's code that reads it is not, being no adaptation of
it. The NES's CRCs come from **MAME's NES software list** (`hash/nes.xml` of
github.com/mamedev/mame, CC0). It decides which home games get a light gun
(#575, docs/decisions/2026-11-28-home-light-gun-games-by-fingerprint.md).

**RPCS3's per-game settings database** (api.rpcs3.net, kept by the RPCS3
team) is carried as data: `/usr/lib/cabinetos/rpcs3/config_database.dat`, a
snapshot of the file RPCS3's own window downloads for every copy of RPCS3,
unmodified, pinned in this repository (`build_files/rpcs3-config-database.json`)
and refreshed by `tools/fetch-rpcs3-config-database.py` only when RPCS3's
pin moves; first taken from the server's file of 2026-10-31 (2,294 games). It is a list of serials and the settings RPCS3
should use for each, served by the RPCS3 team to every copy of its program,
and carries no licence statement of its own
(docs/decisions/2026-11-06-rpcs3-settings-database-snapshot.md).

## Not bundled

**Games, BIOS and firmware.** All come from the person's own RomM server.

**RomM's own web player** runs emulators inside a page served by that server.
CabinetOS does not bundle them and they are RomM's attribution to make.

---

## Where this lives on a running machine

**`/usr/share/licenses/cabinetos/`**, installed by `build_files/build.sh` and
asserted there rather than assumed: this page, CabinetOS's own licence, and
**`texts/`, the full licence text of everything above with a pinned source**,
one file each, fetched at the exact revision the image is built from by
`tools/fetch-licences.py` (the list, with each file's path, is
`licences/SOURCES`). The base image's packages keep theirs where Fedora puts
them, in the same folder. Sinden's licence, which has no pinned source to
fetch it from, is where Sinden puts it: `License.txt`, beside its software in
`/usr/lib/cabinetos/sinden`. **Not on the television** (MMagTech, 2026-09-25):
Settings, About, Credits and licenses names each project and its licence in
one line. The person most likely to redistribute this
image is the one who pulls it and never sees this repository, so the terms
travel with the binaries instead of sitting beside them.

## Checked

**Every line above was checked against the source tree it names, at the
pinned revision, on 2026-10-10 (#120)**: each licence file read, not taken
from Cabinet's list or the repository's GitHub label. What that changed: seven
"GPL v2" cores and melonDS are "or later" (their headers say so), the Vectrex
system ROM inside vecx, the fonts inside PCSX2, Dolphin and Cemu that have
their own licences, PCSX2's game patches, and two shader credits. The
libraries bundled inside RPCS3's, Xenia Edge's and Sunshine's own builds, and
Cemu's vcpkg libraries, are credited as those builds ship them and were not
checked one by one. Visual Pinball X's and PinMAME's licence files were read
at the pinned release on 2026-12-08 (#812), and the licence files of
libaltsound, libdmdutil, libdof, libserum, libvni, libpupdmd, libzedmd and
bgfx on their repositories' main branches, not at the commits the build pins; the rest of the libraries its build carries are
credited by what their projects publish and were not checked one by one.

**Every file of this repository was searched for code from elsewhere on
2026-12-11**: copyright and licence lines, comments naming another project or
saying "ported", "based on" or "taken from", links to other repositories, and
the commit history; the files a project usually copies (QR, SHA-1, RC4,
the PS2 host layer, the libretro headers, the Xbox tools) were read against
the sources they name. What that changed: `tools/xbox-eeprom.py` was found to
be xemu's LGPL code translated, and now says so; the libretro headers, the
Vectrex sheets', rapidyaml's, c4core's and the image template's texts were
added to `licences/`; Sigil's text is fetched at the commit the copy is; the
`Containerfile` and `disk_config/` were marked as the template's; the Noise
vectors carry flynn/noise's notice; and Vita3K and gamescope are on both lists.
