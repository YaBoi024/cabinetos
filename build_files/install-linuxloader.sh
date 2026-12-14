#!/usr/bin/env bash
#
# Put Linux Loader, which plays Sega Lindbergh games and the Linux arcade
# games of RomM's TeknoParrot platform (Raw Thrills and Unity games), into the
# image: aderumier's own Linux release of his fork, over its official
# developers' AppImage, which brings the helper libraries his release does not
# carry; both unpacked, with every library the image has itself taken out, the
# AppImage's own Mesa among them, so the image's 32-bit Mesa draws; and its
# catalogue beside the cores:
#
#   /usr/lib/cabinetos/linuxloader/usr/bin/linuxloader   the program
#   /usr/lib/cabinetos/linuxloader/usr/bin/linuxloader64 the 64-bit games'
#                                                        launcher and its
#                                                        library, beside it
#   /usr/lib/cabinetos/linuxloader/usr/lib32/            its own library and
#                                                        what the image lacks
#   /usr/lib/cabinetos/linuxloader/usr/lib64/            what the image lacks
#                                                        for the 64-bit games
#   /usr/lib/cabinetos/cores/linuxloader.catalogue       which games it plays
#                                                        (frontend/src/arcadematch.h)
#   /usr/lib/cabinetos/linuxloader/normalpriority/{lib,lib64}/
#                                                        the console's own
#                                                        library, its games'
#                                                        real-time threads at
#                                                        normal priority
#
# WHY THIS BUILD: docs/decisions/2026-12-13-linux-loader-from-aderumiers-fork.md
# (the fork, and the way back to the official release) and
# docs/decisions/2026-11-26-lindbergh-in-linux-loader.md (the rest). His
# release is made by hand from his branch (scripts/linux/make-linux.sh) and
# holds the loader and his own small libraries, but none of the helper
# libraries the official AppImage carries (Cg, OpenAL, OpenSSL 0.9.7, ncurses
# 5, libstdc++ 5, pcsclite and the rest): those still come from the official
# AppImage at the release the image pinned before, unchanged, so nothing is
# downloaded from anywhere new. Never patched. In /usr, like RPCS3, so it
# moves with the image and a console that has never reached the internet has
# these games from its first boot; its settings and saves go where the
# console tells it (standalone_lindbergh.cpp), because /usr is read-only.
#
# ITS OWN MESA DOES NOT KNOW THE RADEON 890M (25.0.7 with LLVM 15: "LLVM
# doesn't support gfx1150", seen in the trial), and the image's 32-bit Mesa
# does, so the AppImage's is taken out with everything else the image has.
# The image's Mesa 26 links its driver into libGLX_mesa and reads no
# LIBGL_DRIVERS_PATH, so the loader's own setting of it (mainShared.c) points
# at nothing that matters.
#
# THE 32-BIT PACKAGES IT USES ARE NAMED HERE (`packages`, from build.sh), Mesa among them: today they come
# with Steam, and named they stay should Steam ever go, so Lindbergh never
# rests on Steam. And pipewire-alsa's 32-bit half, because The House of the
# Dead EX opens ALSA itself and quits without it (the trial): the 32-bit copy
# of a piece the image has for its 64-bit programs, of the same version, with
# the same settings files (pinned below). Nothing changes for any 64-bit
# program.
#
# Its licence is CC BY-NC-SA 4.0, and each library left in it has its own;
# see docs/LICENCES.md.

set -euo pipefail
source /ctx/lib.sh

# ADERUMIER'S RELEASE: its tag, and the tag's commit, which cores/arcade-sets.sh
# reads to make the catalogue from the same source. The tag's commit is on no
# branch (he rebases his branch), so only the tag keeps it fetchable.
readonly LINUXLOADER_VERSION=linux-v3.7.0
# shellcheck disable=SC2034
readonly LINUXLOADER_REPO=https://github.com/aderumier/linuxloader.git
readonly LINUXLOADER_COMMIT=4548e84ee746315024571b85cebc07463fa91377
readonly LINUXLOADER_URL="https://github.com/aderumier/linuxloader/releases/download/${LINUXLOADER_VERSION}/linuxloader-linux.tar.gz"
readonly LINUXLOADER_SHA256=399cf20e4c5246b1e47609266d3668f0c979cfcd2056169e999fdf4e5849a847
# THE OFFICIAL APPIMAGE, for its helper libraries alone: its own loader and
# library are replaced by the release above.
readonly HELPERS_VERSION=3.0.15
readonly HELPERS_URL="https://github.com/lindbergh-loader/linuxloader/releases/download/v${HELPERS_VERSION}/linuxloader.AppImage"
readonly HELPERS_SHA256=0234e1fa830a0dec9dfb3b758247ecc28b14d56a0a7c772e81a044db9fbfb200
# THE 32-BIT HALF OF pipewire-alsa, Fedora's own build of the image's PipeWire,
# version for version: Fedora's repositories keep only their newest, and one
# that differs from the image's 64-bit PipeWire would take it along. So it is
# pinned here and checked against the image's 32-bit PipeWire libraries; a base
# update that moves PipeWire stops the build here, and the pin moves with it
# (Fedora's build of the new version, kojipkgs.fedoraproject.org).
readonly PIPEWIRE_ALSA_URL=https://kojipkgs.fedoraproject.org/packages/pipewire/1.6.11/1.fc45/i686/pipewire-alsa-1.6.11-1.fc45.i686.rpm
readonly PIPEWIRE_ALSA_SHA256=275ebe035c35bc7b6ea720ea7bcbf26315e772270335882307cad82124904f3a
# OPENSSL 1.0, 32-BIT, for the Raw Thrills games built against it (The Walking
# Dead, SkyCurser; #840): Ubuntu 14.04's build, as aderumier runs them, since
# Fedora has none this old. Only these games load it: it sits in the loader's
# own folder, which only the loader's games have on their library path.
readonly OPENSSL10_URL=http://archive.ubuntu.com/ubuntu/pool/main/o/openssl/libssl1.0.0_1.0.1f-1ubuntu2.27_i386.deb
readonly OPENSSL10_SHA256=6d8cc8849ff20e25786bfcda7e0ae9a0226fb51cd083b53d2399dcca77bce38e
# LIBIW 30, 64-BIT, the wireless tools' library the 64-bit Raw Thrills games
# of 2018 on ask for (Halo: Fireteam Raven's program names it; #840):
# Ubuntu 22.04's build, since Fedora has none. In the loader's own 64-bit
# folder, which only the loader's games have on their library path.
readonly LIBIW30_URL=http://archive.ubuntu.com/ubuntu/pool/main/w/wireless-tools/libiw30_30~pre9-13.1ubuntu4_amd64.deb
readonly LIBIW30_SHA256=972ff6678ef50b7b3ca1ce7f2ec503daed89dd6f8fe9e004163afc7e6a020377
# GLU, 32- and 64-bit, Fedora's build from its build system: the base keeps
# every package named mesa* out of Fedora's repositories (its own Mesa wins),
# and GLU, which libcaca needs and the 64-bit games load, is named so too.
readonly GLU32_URL=https://kojipkgs.fedoraproject.org/packages/mesa-libGLU/9.0.3/9.fc45/i686/mesa-libGLU-9.0.3-9.fc45.i686.rpm
readonly GLU32_SHA256=911d2c362ebb9f9be33c089c030e2cba5a889815c4b3627cd9efe2076e8e57ae
readonly GLU64_URL=https://kojipkgs.fedoraproject.org/packages/mesa-libGLU/9.0.3/9.fc45/x86_64/mesa-libGLU-9.0.3-9.fc45.x86_64.rpm
readonly GLU64_SHA256=02d666b7d9d877a4297597033d37a67a5d9354e24324492d0f2cfa09f7750733
readonly DEST=/usr/lib/cabinetos/linuxloader
readonly CORES=/usr/lib/cabinetos/cores
readonly CATALOGUE=/ctx/payload/linuxloader/linuxloader.catalogue
readonly NORMALPRIORITY=/ctx/payload/normalpriority

# THE PACKAGES WHOSE LIBRARIES IT USES FROM THE IMAGE. The last two lines
# are what aderumier's boards and their games load from the system (#840,
# read from his source and the games themselves): 32-bit SDL2, which the
# loader's Raw Thrills code opens, Xcursor and freeglut, which the loader links,
# and for the games GLU, libcaca, libcsv, Theora, OpenAL, Xmu (Gaelco's racers
# link it without calling it), SDL 1.2 (Jurassic Park's program names it,
# answered by SDL's own stand-in over SDL2), and
# 64-bit GLU and LAPACK for the 64-bit ones (GLU from the pins above). The rest: each the owner of one
# the AppImage carries a copy of (read on the image of 2026-11-18), and the
# image's 32-bit Mesa that draws, with the OpenGL half of the image's GL
# dispatch, which the AppImage's GLU asks for (libOpenGL.so.0) and the image
# lacked. Installed by build.sh (`packages`), in the
# OS layer, where every package installed is stamped with the base's time, so
# this layer does not carry the package database again at every build (#511).
if [[ "${1:-}" == packages ]]; then
glu="$(mktemp -d)"
fetch_pinned "${GLU32_URL}" "${GLU32_SHA256}" "${glu}/mesa-libGLU.i686.rpm" "GLU, 32-bit"
fetch_pinned "${GLU64_URL}" "${GLU64_SHA256}" "${glu}/mesa-libGLU.x86_64.rpm" "GLU, 64-bit"
[[ "$(sha256sum "${glu}/mesa-libGLU.i686.rpm" | cut -d' ' -f1)" == "${GLU32_SHA256}" &&
   "$(sha256sum "${glu}/mesa-libGLU.x86_64.rpm" | cut -d' ' -f1)" == "${GLU64_SHA256}" ]] ||
    { log "ERROR: GLU's checksums are not the pins'"; exit 1; }
dnf5 -y install --setopt=install_weak_deps=False \
    "${glu}/mesa-libGLU.i686.rpm" "${glu}/mesa-libGLU.x86_64.rpm" \
    alsa-lib.i686 dbus-libs.i686 elfutils-libelf.i686 expat.i686 freetype.i686 \
    glibc.i686 libICE.i686 libX11.i686 libX11-xcb.i686 libXau.i686 libXext.i686 \
    libXi.i686 libXrandr.i686 libXrender.i686 libXxf86vm.i686 libasyncns.i686 \
    libatomic.i686 libbrotli.i686 libdrm.i686 libffi.i686 libgcrypt.i686 \
    libglvnd.i686 libglvnd-glx.i686 libglvnd-opengl.i686 libgpg-error.i686 libogg.i686 libpciaccess.i686 \
    libpng.i686 libsndfile.i686 libstdc++.i686 libvorbis.i686 libxcb.i686 \
    libxml2.i686 libxshmfence.i686 libzstd.i686 mesa-dri-drivers.i686 \
    mesa-libGL.i686 mesa-vulkan-drivers.i686 ncurses-libs.i686 opus.i686 \
    pulseaudio-libs.i686 SDL3.i686 systemd-libs.i686 vulkan-loader.i686 \
    xz-libs.i686 zlib-ng-compat.i686 pipewire-libs.i686 \
    sdl2-compat.i686 libXcursor.i686 freeglut.i686 \
    libcaca.i686 libcsv.i686 libtheora.i686 openal-soft.i686 sdl12-compat.i686 \
    libXmu.i686 \
    lapack.x86_64
have="$(rpm -q --qf '%{VERSION}-%{RELEASE}' pipewire-libs.i686)"
if [[ "$(basename "${PIPEWIRE_ALSA_URL}")" != "pipewire-alsa-${have}.i686.rpm" ]]; then
    log "ERROR: the image's 32-bit PipeWire is ${have}; move PIPEWIRE_ALSA_URL and PIPEWIRE_ALSA_SHA256 to Fedora's pipewire-alsa-${have}.i686.rpm"
    exit 1
fi
rpmfile="$(mktemp -d)/pipewire-alsa.i686.rpm"
fetch_pinned "${PIPEWIRE_ALSA_URL}" "${PIPEWIRE_ALSA_SHA256}" "${rpmfile}" "pipewire-alsa.i686"
[[ "$(sha256sum "${rpmfile}" | cut -d' ' -f1)" == "${PIPEWIRE_ALSA_SHA256}" ]] ||
    { log "ERROR: pipewire-alsa.i686's checksum is not the pin's"; exit 1; }
dnf5 -y install --setopt=install_weak_deps=False "${rpmfile}"
[[ -e /usr/lib/alsa-lib/libasound_module_pcm_pipewire.so ]] ||
    { log "ERROR: pipewire-alsa.i686 left no 32-bit ALSA plugin for PipeWire"; exit 1; }
exit 0
fi

log "Linux Loader ${LINUXLOADER_VERSION} (aderumier's), helper libraries from ${HELPERS_VERSION}"

work="$(mktemp -d)"
trap 'rm -rf "${work}"' EXIT
fetch_pinned "${HELPERS_URL}" "${HELPERS_SHA256}" "${work}/linuxloader.AppImage" "Linux Loader ${HELPERS_VERSION}'s AppImage"
got="$(sha256sum "${work}/linuxloader.AppImage" | cut -d' ' -f1)"
if [[ "${got}" != "${HELPERS_SHA256}" ]]; then
    log "ERROR: Linux Loader ${HELPERS_VERSION}'s checksum is ${got}, expected ${HELPERS_SHA256}"
    exit 1
fi
fetch_pinned "${LINUXLOADER_URL}" "${LINUXLOADER_SHA256}" "${work}/linuxloader-linux.tar.gz" "Linux Loader ${LINUXLOADER_VERSION}"
got="$(sha256sum "${work}/linuxloader-linux.tar.gz" | cut -d' ' -f1)"
if [[ "${got}" != "${LINUXLOADER_SHA256}" ]]; then
    log "ERROR: Linux Loader ${LINUXLOADER_VERSION}'s checksum is ${got}, expected ${LINUXLOADER_SHA256}"
    exit 1
fi

# The AppImage unpacks itself without FUSE (install-rpcs3.sh). Its own start,
# AppRun, sets only what standalone_lindbergh.cpp sets itself (APP_IMG_ROOT,
# its libraries first) and its Vulkan drivers, which go below; so it is not
# kept.
chmod +x "${work}/linuxloader.AppImage"
(cd "${work}" && ./linuxloader.AppImage --appimage-extract >/dev/null 2>&1) || true
root="${work}/squashfs-root"
for f in usr/bin/linuxloader usr/lib32/linuxloader.so; do
    [[ -s "${root}/${f}" ]] || { log "ERROR: no ${f} in the AppImage"; exit 1; }
done

rm -rf "${DEST}"
mkdir -p "${DEST}"
cp -a "${root}/usr" "${DEST}/"
printf '%s %s, helper libraries from %s\n' "${LINUXLOADER_VERSION}" "${LINUXLOADER_COMMIT}" \
    "${HELPERS_VERSION}" > "${DEST}/VERSION"

# HIS RELEASE OVER IT: the loader, its library and his own small libraries in
# place of the AppImage's, and the 64-bit games' launcher and library beside
# the loader, where it looks for them (linuxExe.c, handOff64; linuxloader64.c,
# its own folder). Every file it holds is placed here by name, so a release
# that brings one more stops the build until it is placed.
fork="${work}/fork"
mkdir -p "${fork}"
tar -xzf "${work}/linuxloader-linux.tar.gz" -C "${fork}"
for f in linuxloader linuxloader64; do
    [[ -s "${fork}/${f}" ]] || { log "ERROR: no ${f} in ${LINUXLOADER_VERSION}"; exit 1; }
done
while IFS= read -r -d '' f; do
    name="${f#"${fork}"/}"
    case "${name}" in
        linuxloader | linuxloader64 | linuxloader64.so | g7_rt.so | halo_rt.so) to=bin ;;
        linuxloader.so | libsegaapi.so | libkswapapi.so | libposixtime.so* | libGLEW.so* | \
            libarcaderegistry.so*) to=lib32 ;;
        # Its FreeBSD build, which no console runs.
        linuxloader_freebsd) continue ;;
        *) log "ERROR: ${LINUXLOADER_VERSION} holds ${name}, which is placed nowhere here"; exit 1 ;;
    esac
    rm -f "${DEST}/usr/${to}/${name}"
    cp -a "${f}" "${DEST}/usr/${to}/${name}"
done < <(find "${fork}" -mindepth 1 \( -type f -o -type l \) -print0)

# WHAT THE IMAGE HAS ITSELF GOES: every library of the same name in the
# image's 32-bit folder, in both of the AppImage's library folders (lib32ID
# is what it puts first for Initial D); and its own Mesa, OpenGL dispatch,
# Vulkan drivers and kernel graphics libraries (libdrm) whatever their names,
# so only the image's draw.
taken=0
for dir in "${DEST}/usr/lib32" "${DEST}/usr/lib32ID"; do
    [[ -d "${dir}" ]] || continue
    for f in "${dir}"/*; do
        name="$(basename "${f}")"
        mesa=0
        case "${name}" in
            dri | libgallium-* | libglapi.so* | libLLVM-* | libGL.so* | libGLX* | libOpenGL.so* | \
                libGLdispatch.so* | libVkLayer_* | libvulkan_* | libdrm*) mesa=1 ;;
        esac
        if [[ ${mesa} -eq 1 || -e "/usr/lib/${name}" ]]; then
            rm -rf "${f}"
            taken=$((taken + 1))
        fi
    done
done
rm -rf "${DEST}/usr/share/vulkan"
rmdir "${DEST}/usr/lib32ID" 2>/dev/null || true
log "  took out ${taken} libraries the image has, its own Mesa among them"
for name in libSDL3_image.so.0 libSDL3_ttf.so.0 libGLU.so.1 libglut.so.3 libXmu.so.6 \
            libncurses.so.5 libtinfo.so.5 libstdc++.so.5 libpcsclite.so.1 libsndio.so.7 \
            libCg.so libCg2.so libCgGL.so libopenal.so.0 libcrypto.so.0.9.7 libssl.so.0.9.7 \
            libGLcore.so.1 libnvidia-tls.so.1 libsegaapi.so libkswapapi.so libposixtime.so; do
    [[ -e "${DEST}/usr/lib32/${name}" || -e "/usr/lib/${name}" ]] ||
        { log "ERROR: ${name} is in neither release nor the image"; exit 1; }
done

# WHAT THE CONSOLE TELLS IT, checked against the program and its library, so
# a release that renames any of it fails here rather than playing with the
# loader's defaults (docs/reference/other-projects.md):
# its command line (mainShared.c, parseArgs), the game started through the
# shell as its child (linuxExe.c), every settings key standalone_lindbergh.cpp
# writes (config.c, applyIniConfig), the controls file's names (sdlInput.c),
# the clean quit that writes the board's memory (sdlCalls.c, sdlQuit), and
# the folders it writes in the game's own (filesystemShared.c). For the games
# of the TeknoParrot platform: the hand-over to the 64-bit launcher and how it
# knows a Unity game (linuxExe.c, game64.c), the launcher's library, player
# folder and the game's own state folder (linuxloader64.c), and the controls
# file's names the console writes for guns and pads, each source a device's
# event node, type and code, the form all three readers take (evdevInput.c,
# inputTechName; g7Halo.c, evSource; unityInput.c).
program="${DEST}/usr/bin/linuxloader"
library="${DEST}/usr/lib32/linuxloader.so"
program64="${DEST}/usr/bin/linuxloader64"
library64="${DEST}/usr/bin/linuxloader64.so"
need() {
    local where="$1" what="$2"
    grep -q -a -F -e "${what}" "${where}" ||
        { log "ERROR: $(basename "${where}") no longer has '${what}'"; exit 1; }
}
for s in --gamepath --config --controls --controllerdb "Starting \$ %s" "./%s" \
         "LINUX_LOADER_CONFIG_PATH" "LINUX_LOADER_CONTROLS_PATH" "LINUX_LOADER_CONTROLS_DB_PATH"; do
    need "${program}" "${s}"
done
for key in WIDTH HEIGHT BOOST_RENDER_RES FULLSCREEN DISPLAY_INDEX BORDER_ENABLED \
           WHITE_BORDER_PERCENTAGE BLACK_BORDER_PERCENTAGE KEEP_ASPECT_RATIO SCALING_FILTER \
           HIDE_CURSOR FPS_LIMITER_ENABLED FPS_TARGET FPS_OVERLAY_ENABLED FPS_OVERLAY_POSITION \
           INPUT_MODE REGION FREEPLAY EMULATE_JVS EMULATE_RIDEBOARD EMULATE_DRIVEBOARD \
           EMULATE_MOTIONBOARD EMULATE_HW210_CARDREADER EMULATE_ID_CARDREADER \
           EMULATE_TOUCHSCREEN ID_CARDFILE_AUTOLOAD CARDFILE_01 CARDFILE_02 ID_CARDFOLDER \
           JVS_PATH SERIAL_1_PATH SERIAL_2_PATH SRAM_PATH EEPROM_PATH LIBCG_PATH \
           HUMMER_FLICKER_FIX LGJ_RENDER_WITH_MESA DISABLE_BUILTIN_FONT DISABLE_BUILTIN_LOGOS \
           CUSTOM_CURSOR_ENABLED CUSTOM_CURSOR CUSTOM_CURSOR_WIDTH CUSTOM_CURSOR_HEIGHT \
           TOUCH_CURSOR TOUCH_CURSOR_WIDTH TOUCH_CURSOR_HEIGHT PRIMEVAL_HUNT_SCREEN_MODE \
           PRIMEVAL_HUNT_TEST_SCREEN_SINGLE SKIP_OUTRUN_CABINET_CHECK MJ4_ENABLED_ALL_THE_TIME \
           CPU_FREQ_GHZ RAMBO_GUNS_SWITCH HARLEY_ANALOG_REMAP ID5_CHINESE_LANGUAGE \
           ID_STEERING_REDUCTION_PERCENTAGE ENABLE_CROSSHAIRS P1_CROSSHAIR_PATH \
           P2_CROSSHAIR_PATH CUSTOM_CROSSHAIRS_WIDTH CUSTOM_CROSSHAIRS_HEIGHT \
           GSEVO_CROSSHAIR_ALWAYS_ON GSEVO_CROSSHAIR_ALWAYS_OFF DEBUG_MSGS LINDBERGH_COLOUR \
           ENABLE_NETWORK_PATCHES NIC_NAME ID_IP_SEAT_1 ID_IP_SEAT_2 OR2_IPADDRESS OR2_NETMASK \
           IP_CAB1 IP_CAB2 IP_CAB3 IP_CAB4 2SPICY_IP_CAB1 2SPICY_IP_CAB2 SRTV_IPADDRESS; do
    need "${library}" "${key}"
done
for s in ControllerGUIDs "P%d_GUID" ExitGame Coin Service Test Start "GC%d_BUTTON_%s" sdlQuit \
         compiledmesa /var/tmp/warning; do
    need "${library}" "${s}"
done
for s in linuxloader64 _Data globalgamemanagers; do
    need "${program}" "${s}"
done
for s in EVDEV EXIT_GAME ANALOGUE_1 PLAYER_1_BUTTON_1 PLAYER_1_BUTTON_START PLAYER_1_COIN \
         TEST_BUTTON rawthrills "%s:KEY:%i" "%s:ABS:%i" "%s:ABS:%i:MIN"; do
    need "${library}" "${s}"
done
for s in LINUXLOADER_UNITY LINUXLOADER_CONFIG linuxloader64.so LocalData -screen-width; do
    need "${program64}" "${s}"
done
for s in EVDEV INPUT_MODE "ANALOGUE_%d" PLAYER_1_BUTTON_1 PLAYER_1_BUTTON_START PLAYER_1_COIN \
         "/dev/input/eventN:KEY|ABS|REL:code" "[EVDEV] %s: not a key"; do
    need "${library64}" "${s}"
done

# THE CATALOGUE, made in CI from the loader's source at the same commit
# (cores/arcade-sets.sh linuxloader), which says which games it plays.
[[ -s "${CATALOGUE}" ]] || { log "ERROR: no linuxloader.catalogue in the payload at ${CATALOGUE}"; exit 1; }
grep -q "^# linuxloader @ ${LINUXLOADER_COMMIT}," "${CATALOGUE}" ||
    { log "ERROR: the catalogue was not made at ${LINUXLOADER_COMMIT}"; exit 1; }
mkdir -p "${CORES}"
install -m 0644 "${CATALOGUE}" "${CORES}/"

# THE NORMAL-PRIORITY LIBRARY, the console's own (normalpriority/, built
# beside the frontend), 32- and 64-bit, each in the folder named as ld.so
# names "$LIB" for it: the console preloads it into Linux Loader by that name
# (standalone_lindbergh.cpp), so every program loads its own half. It keeps
# itself in the preload list Linux Loader sets for each game by catching
# Linux Loader's own setenv, so both of Linux Loader's programs must call the
# C library's (normalpriority/normalpriority.c; docs/reference/other-projects.md).
for d in lib lib64; do
    [[ -f "${NORMALPRIORITY}/${d}/libcabinetos-normal-priority.so" ]] ||
        { log "ERROR: no ${d} normal-priority library in the payload"; exit 1; }
    install -D -m 0755 "${NORMALPRIORITY}/${d}/libcabinetos-normal-priority.so" \
        "${DEST}/normalpriority/${d}/libcabinetos-normal-priority.so"
done
command -v readelf >/dev/null || { log "ERROR: no readelf to read Linux Loader's programs"; exit 1; }
for f in "${program}" "${program64}"; do
    syms="$(readelf -W --dyn-syms "${f}")"
    grep -q ' UND setenv' <<<"${syms}" ||
        { log "ERROR: $(basename "${f}") no longer sets the games' LD_PRELOAD by the C library's setenv; the normal-priority library would not reach its games"; exit 1; }
done

# READABLE BY EVERYONE: the console runs as `cabinet` (install-rpcs3.sh).
chmod -R u+rwX,go+rX,go-w "${DEST}"
shut="$(find "${DEST}" ! -perm -o+r | head -5)"
if [[ -n "${shut}" ]]; then
    log "ERROR: files in ${DEST} that the console's user cannot read:"
    echo "${shut}"
    exit 1
fi
[[ "$(stat -c %A "${program}")" == *x ]] || { log "ERROR: linuxloader is not executable by everyone"; exit 1; }

# WHAT THE GAMES LOAD THAT FEDORA HAS NOT, in the folders on their library path
# (standalone_lindbergh.cpp): OpenSSL 1.0 and libiw 30 (above); libcsv under the plain
# name the loader's patched copies of the games ask for; and libesd, a sound
# library of 2009 two games name and never call (aderumier's Ghostbusters
# page, in his fork's docs), answered by glibc's libdl, empty since glibc 2.34.
# A Debian package's files, its data.tar unpacked into $2 (no dpkg here).
deb_data() {
    mkdir -p "$2"
    python3 -I - "$1" "$2" <<'PY'
import sys
data = open(sys.argv[1], 'rb').read()
assert data[:8] == b'!<arch>\n'
i = 8
while i < len(data):
    name = data[i:i + 16].decode().strip().rstrip('/')
    size = int(data[i + 48:i + 58])
    if name.startswith('data.tar'):
        open(sys.argv[2] + '/' + name, 'wb').write(data[i + 60:i + 60 + size])
    i += 60 + size + (size & 1)
PY
    tar -xf "$2"/data.tar.* -C "$2"
}
fetch_pinned "${OPENSSL10_URL}" "${OPENSSL10_SHA256}" "${work}/libssl.deb" "OpenSSL 1.0, 32-bit"
[[ "$(sha256sum "${work}/libssl.deb" | cut -d' ' -f1)" == "${OPENSSL10_SHA256}" ]] ||
    { log "ERROR: OpenSSL 1.0's checksum is not the pin's"; exit 1; }
deb_data "${work}/libssl.deb" "${work}/ssl"
install -m 644 "${work}/ssl/lib/i386-linux-gnu/libssl.so.1.0.0" "${work}/ssl/lib/i386-linux-gnu/libcrypto.so.1.0.0" "${DEST}/usr/lib32/"
fetch_pinned "${LIBIW30_URL}" "${LIBIW30_SHA256}" "${work}/libiw.deb" "libiw 30, 64-bit"
[[ "$(sha256sum "${work}/libiw.deb" | cut -d' ' -f1)" == "${LIBIW30_SHA256}" ]] ||
    { log "ERROR: libiw 30's checksum is not the pin's"; exit 1; }
deb_data "${work}/libiw.deb" "${work}/iw"
install -D -m 644 "${work}/iw/lib/x86_64-linux-gnu/libiw.so.30" "${DEST}/usr/lib64/libiw.so.30"
ln -sf /usr/lib/libcsv.so.3 "${DEST}/usr/lib32/libcsv.so"
[[ -e /usr/lib/libdl.so.2 ]] || { log "ERROR: no 32-bit libdl.so.2 to stand in for libesd"; exit 1; }
ln -sf /usr/lib/libdl.so.2 "${DEST}/usr/lib32/libesd.so.0"

# EVERY LIBRARY ANY OF ITS PROGRAMS AND LIBRARIES NEEDS RESOLVES, against what
# is left of the AppImage first and the image after it, as it runs
# (standalone_lindbergh.cpp). It cannot be started here: there is no display.
# The A9 is where it is seen to run.
missing=""
while IFS= read -r -d '' f; do
    head -c4 "${f}" | grep -q $'\x7fELF' || continue
    out="$(LD_LIBRARY_PATH="${DEST}/usr/lib32:${DEST}/usr/lib64" ldd "${f}" 2>&1 || true)"
    grep -q 'not found' <<<"${out}" && missing+="${f}:"$'\n'"$(grep 'not found' <<<"${out}")"$'\n'
done < <(find "${DEST}" -type f -print0)
if [[ -n "${missing}" ]]; then
    log "ERROR: Linux Loader is missing libraries:"
    printf '%s' "${missing}"
    exit 1
fi
# AND EVERY NAME THE LOADER'S OWN FILES CALL is found, since his release and
# the AppImage's libraries were built apart: a function the release needs
# that an older helper library lacks would otherwise show only when a game
# starts. Cg and the sound library leave names to the loader by design, as
# they did in the AppImage alone, so only the loader's own four are asked.
for f in "${program}" "${library}" "${program64}" "${library64}"; do
    out="$(LD_LIBRARY_PATH="${DEST}/usr/lib32" ldd -r "${f}" 2>&1 || true)"
    if grep -q 'undefined symbol' <<<"${out}"; then
        log "ERROR: $(basename "${f}") calls names nothing here has:"
        grep 'undefined symbol' <<<"${out}"
        exit 1
    fi
done
log "  installed in ${DEST} ($(du -sh "${DEST}" | cut -f1)), $(grep -vc '^[#!]' "${CORES}/linuxloader.catalogue") programs and games"
