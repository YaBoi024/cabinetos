#!/usr/bin/env bash
#
# Shared helpers for the CabinetOS build scripts.
#
# The important one is `remove_pkgs`. Every removal in this repo goes through
# it, for two reasons:
#
#   1. It skips packages that are not installed instead of failing the build.
#      Bazzite's package set moves. A removal list that hard-fails when upstream
#      renames or drops a package turns every Bazzite bump into a broken build
#      for a reason that has nothing to do with us.
#
#   2. It uses `--no-autoremove`, so dnf removes exactly what it is told and
#      does not sweep up shared dependencies. This is the conservative-removals
#      principle from docs/PROJECT.md made mechanical. We want to remove
#      applications, not cascade into libraries that the gaming stack needs.
#
# It also logs what it removed and what it skipped, so the CI log is the record
# of what was actually present in a given Bazzite build.

set -euo pipefail

log() {
    echo "[cabinetos] $*"
}

group_start() {
    echo "::group::$*"
}

group_end() {
    echo "::endgroup::"
}

# is_installed <package>
is_installed() {
    rpm -q "$1" >/dev/null 2>&1
}

# remove_pkgs <reason> <package>...
#
# Removes the packages that are actually installed, leaving dependencies alone.
remove_pkgs() {
    local reason="$1"
    shift

    local present=()
    local absent=()

    for pkg in "$@"; do
        if is_installed "${pkg}"; then
            present+=("${pkg}")
        else
            absent+=("${pkg}")
        fi
    done

    log "remove (${reason}):"

    if [[ ${#absent[@]} -gt 0 ]]; then
        log "  not installed, skipping: ${absent[*]}"
    fi

    if [[ ${#present[@]} -eq 0 ]]; then
        log "  nothing to do"
        return 0
    fi

    log "  removing: ${present[*]}"
    dnf5 -y remove --no-autoremove "${present[@]}"
}

# disable_units <reason> <unit>...
#
# Disables and masks system units. Masking rather than only disabling, because
# a masked unit cannot be pulled in as a dependency of something else — which
# is the failure mode we care about for the display manager.
disable_units() {
    local reason="$1"
    shift

    log "mask (${reason}): $*"
    for unit in "$@"; do
        systemctl disable "${unit}" 2>/dev/null || true
        systemctl mask "${unit}" 2>/dev/null || true
    done
}

# fetch_pinned <url> <sha256> <dest> <what>
#
# A file an install script pins by URL and sha256 (RPCS3, Xenia Edge, xemu's
# drive). CI fetches each one before the image build and keeps it in its
# Actions cache (ci/fetch-pinned.sh), staged at /ctx/payload/downloads/<sha256>,
# so a GitHub release that answers 500 (RPCS3's, 2026-10-12) no longer fails a
# build. Without that copy (an A9 dry run, a build by hand) it downloads, with
# a retry, as before. Either way the caller checks the sha256 afterwards.
fetch_pinned() {
    local url="$1" sha="$2" dest="$3" what="$4"
    local staged="/ctx/payload/downloads/${sha}"
    if [[ -f "${staged}" ]]; then
        cp "${staged}" "${dest}"
        log "  ${what}: from the build's download cache"
        return 0
    fi
    local attempt
    for attempt in 1 2 3; do
        if curl -fsSL --retry 3 -o "${dest}" "${url}"; then
            log "  ${what}: downloaded"
            return 0
        fi
        log "  download attempt ${attempt} failed"
        sleep 5
    done
    log "ERROR: could not download ${what}"
    exit 1
}

# install_xenia_appimage <dest> <url> <sha256> <version> <what>
#
# One of the two builds of Xenia Edge, the Xbox 360 emulator, into its folder
# in the image: the ordinary one (install-xenia.sh) and the one for Kinect
# games (install-xenia-kinect.sh). Both are one AppImage, laid out alike.
install_xenia_appimage() {
    local dest="$1" url="$2" sha="$3" version="$4" what="$5"
    local work root got shut missing
    log "${what} ${version}"
    work="$(mktemp -d)"

    fetch_pinned "${url}" "${sha}" "${work}/xenia.AppImage" "${what}"
    got="$(sha256sum "${work}/xenia.AppImage" | cut -d' ' -f1)"
    if [[ "${got}" != "${sha}" ]]; then
        log "ERROR: ${what}'s checksum is ${got}, expected ${sha}"
        exit 1
    fi

    # The AppImage unpacks itself without FUSE, into squashfs-root beside it.
    chmod +x "${work}/xenia.AppImage"
    (cd "${work}" && ./xenia.AppImage --appimage-extract >/dev/null)
    root="${work}/squashfs-root"
    [[ -x "${root}/usr/bin/xenia_edge" ]] || { log "ERROR: no usr/bin/xenia_edge in ${what}'s AppImage"; exit 1; }

    rm -rf "${dest}"
    mkdir -p "${dest}"
    # usr/ is the program and its libraries. The AppImage's launcher is not
    # needed. Nothing else goes beside the program: Xenia writes its log there
    # unless told otherwise, and the console always tells it otherwise
    # (standalone_xenia.cpp, `--log_file`), because /usr is read-only.
    cp -a "${root}/usr" "${dest}/"
    rm -rf "${work}"
    rm -f "${dest}/usr/bin/"*.log
    printf '%s\n' "${version}" > "${dest}/VERSION"

    # READABLE BY EVERYONE, which the AppImage is not. It unpacks with its top
    # folder 0700 and `cp -a` kept that, so the first testing image had
    # /usr/lib/cabinetos/xenia/usr readable by root alone: the console, which
    # runs as `cabinet`, could not see the program and said Xbox 360's emulator
    # was not installed (2026-09-30). RPCS3's AppImage does not do this. Every
    # file gets its owner's read bit for everyone, and the execute bit where
    # the owner has one; then the check below fails the build if anything is
    # still shut.
    chmod -R u+rwX,go+rX,go-w "${dest}"
    shut="$(find "${dest}" ! -perm -o+r | head -5)"
    if [[ -n "${shut}" ]]; then
        log "ERROR: files in ${dest} that the console's user cannot read:"
        echo "${shut}"
        exit 1
    fi
    [[ -x "${dest}/usr/bin/xenia_edge" && "$(stat -c %A "${dest}/usr/bin/xenia_edge")" == *x ]] ||
        { log "ERROR: xenia_edge is not executable by everyone"; exit 1; }

    # THE CHECK THAT CAN BE MADE HERE: every library it needs resolves, against
    # the image's own. It cannot be started in the build container: it opens
    # its window before anything else, and there is no display. The A9 is where
    # it is seen to run.
    missing="$(ldd "${dest}/usr/bin/xenia_edge" | grep 'not found' || true)"
    if [[ -n "${missing}" ]]; then
        log "ERROR: ${what} is missing libraries:"
        echo "${missing}"
        exit 1
    fi
    log "  installed in ${dest} ($(du -sh "${dest}" | cut -f1))"
}
