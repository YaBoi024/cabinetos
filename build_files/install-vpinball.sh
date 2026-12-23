#!/usr/bin/env bash
#
# Put Visual Pinball X, the pinball table player, into the image: the VPX
# team's own Linux BGFX build, unpacked into /usr/lib/cabinetos/vpinball.
#
# WHY THIS BUILD (#812). VPX has an OpenGL build and a BGFX build; the BGFX
# one draws through Vulkan, which is the console's first choice, and was the
# one measured on the A9 in phase 1 (2026-12-07): every table tried ran at
# the television's rate. 10.9.0 is the first release whose Linux build plays
# PinMAME's ROM tables, with PinMAME as a plugin beside the program.
#
# PINNED THE WAY A CORE IS. Each build is a GitHub release with one tarball,
# so the URL names an exact build and the checksum makes the build fail rather
# than ship anything else. To move it: pick a release, put its URL and the
# sha256 of its linux-x64 BGFX tarball here, and say why in the commit.
#
# FORK (handheld): Beta 2, where CabinetOS pins Beta 1 (10.9.0-7267-6a54969e2):
# the VPX team withdrew Beta 1's files, so only a build that had them cached
# could still be made. When CabinetOS moves its own pin, take CabinetOS's.
#
# IN /usr, like RPCS3: every update replaces it whole, and a console that has
# never reached the internet has pinball from its first boot. The program
# finds its libraries beside it (RUNPATH $ORIGIN) and its plugins, assets and
# scripts in the folders beside it.
#
# TWO PLUGINS LEFT OUT. `inspector` opens a debugging window, and
# `remote-control` listens on the network for a remote debugger; the console
# needs neither, and the second is a port on the player's network that nobody
# asked for.
#
# Its licence is GPL-3.0 with parts under others; see docs/LICENCES.md.

set -euo pipefail
source /ctx/lib.sh

readonly VPINBALL_VERSION="10.9.0-7328-01908a0fb"
readonly VPINBALL_URL="https://github.com/vpinball/vpinball/releases/download/v10.9.0-7328-01908a0fb/VPinballX-10.9.0-7328-01908a0fb-linux-x64-Release.tar.gz"
readonly VPINBALL_SHA256="d584b3e4c68a1c82569896f43110e4e726ff81ee4a03bc9592861160be8a0b22"
readonly DEST=/usr/lib/cabinetos/vpinball

log "Visual Pinball X ${VPINBALL_VERSION}"
work="$(mktemp -d)"
trap 'rm -rf "${work}"' EXIT

fetch_pinned "${VPINBALL_URL}" "${VPINBALL_SHA256}" "${work}/vpinball.tar.gz" "Visual Pinball X"

got="$(sha256sum "${work}/vpinball.tar.gz" | cut -d' ' -f1)"
if [[ "${got}" != "${VPINBALL_SHA256}" ]]; then
    log "ERROR: Visual Pinball X's checksum is ${got}, expected ${VPINBALL_SHA256}"
    exit 1
fi

rm -rf "${DEST}"
mkdir -p "${DEST}"
tar -xzf "${work}/vpinball.tar.gz" -C "${DEST}" --no-same-owner
[[ -x "${DEST}/VPinballX_BGFX" ]] || { log "ERROR: no VPinballX_BGFX in the tarball"; exit 1; }
[[ -d "${DEST}/plugins/pinmame" ]] || { log "ERROR: no PinMAME plugin in the tarball: ROM tables would not start"; exit 1; }
rm -rf "${DEST}/plugins/inspector" "${DEST}/plugins/remote-control"
printf '%s\n' "${VPINBALL_VERSION}" > "${DEST}/VERSION"

# WHAT THE CONSOLE WRITES AND READS, in the program's own text, so a build
# that renames one fails here rather than every table starting windowed, with
# no controls, or behind a curtain that never lifts
# (frontend/src/standalone_vpx.cpp).
for phrase in "PrefPath" "TableIni" "Startup done" "PlayfieldFullScreen" \
              "ScoreViewOutput" "BackglassOutput" "SetupDone" "SimulatedPlumb" \
              "NoAutoLayout" "SyncMode" "AAFactor"; do
    grep -q -a -F "${phrase}" "${DEST}/VPinballX_BGFX" ||
        { log "ERROR: Visual Pinball X no longer has '${phrase}'"; exit 1; }
done

# READABLE BY EVERYONE: the console runs as `cabinet`, and the checks below
# run as root (install-rpcs3.sh says why this is checked).
chmod -R u+rwX,go+rX,go-w "${DEST}"
shut="$(find "${DEST}" ! -perm -o+r | head -5)"
if [[ -n "${shut}" ]]; then
    log "ERROR: files in ${DEST} that the console's user cannot read:"
    echo "${shut}"
    exit 1
fi
[[ "$(stat -c %A "${DEST}/VPinballX_BGFX")" == *x ]] ||
    { log "ERROR: VPinballX_BGFX is not executable by everyone"; exit 1; }

# THE CHECK THAT MATTERS: it starts from where it now lives, against the
# image's own libraries, and it is the build this file pins. `-v` prints the
# version and quits without opening a window.
if ! HOME="${work}" "${DEST}/VPinballX_BGFX" -PrefPath "${work}/pref" -v \
        >"${work}/version.out" 2>&1 ||
   ! grep -q "Rev. 7328 (01908a0fb)" "${work}/version.out"; then
    cat "${work}/version.out"
    log "ERROR: Visual Pinball X does not start in the image, or is not ${VPINBALL_VERSION}"
    exit 1
fi
missing="$( { ldd "${DEST}/VPinballX_BGFX"
              find "${DEST}/plugins" -name '*.so' -exec ldd {} \; ; } | grep 'not found' | sort -u || true)"
if [[ -n "${missing}" ]]; then
    log "ERROR: Visual Pinball X is missing libraries:"
    echo "${missing}"
    exit 1
fi
log "  installed in ${DEST} ($(du -sh "${DEST}" | cut -f1))"
