#!/usr/bin/env bash
#
# Put Xenia Edge's Kinect build into the image, for Xbox 360 games that need a
# Kinect: MMagTech/xenia-edge, unpacked into /usr/lib/cabinetos/xenia-kinect,
# beside the Xenia every other Xbox 360 game plays in (install-xenia.sh).
# Which games come here, and why it is a second program:
# docs/decisions/2026-12-25-kinect-games-in-a-second-xenia.md; issue #890.
#
# PINNED THE WAY XENIA IS: the URL names one release's file and the checksum
# makes the build fail rather than ship anything else. A file under a tag of
# that repository is never replaced; a new build gets a new tag. To move it:
# only when MMagTech says to put a new one in, which is reason enough here, and
# never by itself. Its tag and the sha256 of its AppImage go here, its commit in
# docs/LICENCES.md and licences/SOURCES. Then it is seen to start from
# CabinetOS, play a Kinect game and load an older save.
#
# It reads a Kinect through the image's own libusb, which it loads as it runs,
# so no check of its own libraries would miss it: that is looked for here.
#
# Its licence is Edge's, BSD-3-Clause; see docs/LICENCES.md. Nothing of
# Microsoft's is in it: the system update comes from the library's owner.

set -euo pipefail
source /ctx/lib.sh

readonly XENIA_KINECT_VERSION="kinect-0.2"
readonly XENIA_KINECT_URL="https://github.com/MMagTech/xenia-edge/releases/download/${XENIA_KINECT_VERSION}/xenia_edge_${XENIA_KINECT_VERSION}_linux.AppImage"
readonly XENIA_KINECT_SHA256="3a36f09d93bc5ec196f20b7c0b168bf1473675963cb53cbcba76eb1599cd7da3"
readonly DEST=/usr/lib/cabinetos/xenia-kinect

install_xenia_appimage "${DEST}" "${XENIA_KINECT_URL}" "${XENIA_KINECT_SHA256}" \
    "${XENIA_KINECT_VERSION}" "Xenia Edge's Kinect build"

if [[ ! -e /usr/lib64/libusb-1.0.so.0 ]]; then
    log "ERROR: the image has no libusb-1.0, which the Kinect build reads the sensor with"
    exit 1
fi
