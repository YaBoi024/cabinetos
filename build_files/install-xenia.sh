#!/usr/bin/env bash
#
# Put Xenia Edge, the Xbox 360 emulator, into the image: its developer's own
# Linux build, unpacked into /usr/lib/cabinetos/xenia.
#
# WHY EDGE. It is a fork of Xenia Canary whose developers build and recommend
# a native Linux version rather than Canary under Wine, and Batocera's default
# for Xbox 360. Measured on the A9 2026-09-29: Forza Horizon 2 and Left 4 Dead
# 2 held their native 30 FPS, the GPU under 40%. docs/PROJECT.md, open
# question 34; issue #192.
#
# WHY NOT FLATHUB: it is not there. In /usr, like RPCS3, so it moves with the
# image and a console that has never reached the internet has Xbox 360 from
# its first boot.
#
# PINNED THE WAY RPCS3 IS. Edge publishes a release for nearly every commit
# (has207/xenia-edge, tagged with the short SHA) and has no stable channel, so
# the URL names one exact build and the checksum makes the build fail rather
# than ship anything else. GitHub's own digest for the asset is the same
# sha256. To move it: pick a release, put its tag and the sha256 of its
# AppImage here, try it on the A9, and say why in the commit. Never patched.
#
# UNPACKED, NOT RUN AS AN APPIMAGE, as RPCS3 is: `usr/bin/xenia_edge` runs
# directly, finds its bundled libraries through its own RUNPATH
# ($ORIGIN/../lib), and is a plain process called `xenia_edge` the console can
# find and close. Measured on the A9 2026-11-01 for 4ad875a: 21 MB
# downloaded, 55 MB unpacked, no library missing against the image, run
# exactly this way.
#
# Its licence is BSD-3-Clause; see docs/LICENCES.md.

set -euo pipefail
source /ctx/lib.sh

readonly XENIA_VERSION="4ad875a"
readonly XENIA_URL="https://github.com/has207/xenia-edge/releases/download/${XENIA_VERSION}/xenia_edge_linux.AppImage"
readonly XENIA_SHA256="80d562771186f074297f4c15522199e0f4ffad6a6db1ddf7d2f5113f71f10bee"
readonly DEST=/usr/lib/cabinetos/xenia

install_xenia_appimage "${DEST}" "${XENIA_URL}" "${XENIA_SHA256}" "${XENIA_VERSION}" "Xenia Edge"
