#!/usr/bin/env bash
#
# Put shadPS4, the PlayStation 4 emulator, into the image at
# /usr/lib/cabinetos/shadps4: one program, as cores/build-shadps4.sh built it
# at the pinned commit (the payload's shadps4/, from build-shadps4.yml).
#
# In /usr, like RPCS3 and Xenia, so it moves with the image and a console that
# has never reached the internet has PlayStation 4 from its first boot. Its
# settings, log, shader cache and saves go where the console tells it, because
# /usr is read-only.
#
# The PS4 system files are not here and never will be: they come from the
# player's RomM server.
#
# Its licence is GPL-2.0-or-later; see docs/LICENCES.md.

set -euo pipefail
source /ctx/lib.sh

readonly SRC=/ctx/payload/shadps4
readonly DEST=/usr/lib/cabinetos/shadps4

log "shadPS4 $(cut -c1-10 "${SRC}/VERSION")"
# A FILE, NOT AN EXECUTABLE, IN THE PAYLOAD: GitHub's artifact upload does not
# keep permissions (install-cemu.sh), so the execute bit is set below.
[[ -f "${SRC}/shadps4" ]] || { log "ERROR: no shadPS4 in the payload at ${SRC}"; exit 1; }

# READABLE BY EVERYONE: the console runs as `cabinet` (install-cemu.sh).
rm -rf "${DEST}"
install -d -m 0755 "${DEST}"
install -m 0755 "${SRC}/shadps4" "${DEST}/shadps4"
install -m 0644 "${SRC}/VERSION" "${DEST}/VERSION"

# EVERY LIBRARY IT NEEDS RESOLVES against the image itself. It cannot be
# started here: there is no display. The A9 is where it is seen to run.
missing="$(ldd "${DEST}/shadps4" | grep 'not found' || true)"
if [[ -n "${missing}" ]]; then
    log "ERROR: shadPS4 is missing libraries:"
    echo "${missing}"
    exit 1
fi
log "  installed in ${DEST} ($(du -sh "${DEST}" | cut -f1))"
