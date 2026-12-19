#!/usr/bin/env bash
#
# The version of the image about to be built: the UTC date, 2026.09.28, and
# 2026.09.28.2, .3 for further images the same day. MMagTech, 2026-09-25;
# docs/SETTINGS.md, System.
#
# NUMBERED BY THE REGISTRY, not by a counter kept anywhere: every published
# image is also tagged with its version, so the tags already there say which
# numbers today has used. A docs-only commit builds nothing and so uses no
# number up. `latest` and `testing` share the one sequence, so a version names
# exactly one image whichever channel it went out on.
#
# Usage: ci/next-version.sh [--strict] <registry/image>
#   --strict  fail if the registry cannot be read, rather than guess, unless
#             GitHub says the package does not exist yet (below). Used for
#             every build that publishes; without it (a run by hand) a
#             registry it cannot read makes it guess.

set -euo pipefail

strict=0
if [[ "${1:-}" == --strict ]]; then strict=1; shift; fi
IMAGE="${1:?usage: ci/next-version.sh [--strict] <registry/image>}"

today=$(date -u +%Y.%m.%d)

# A FORK'S FIRST IMAGE (#860). ghcr.io refuses to list the tags of a package
# that does not exist yet, so a fork's very first build has nothing to read,
# and the date alone is its number. GitHub's API says whether the package
# exists, asked with the job's GH_TOKEN; only its plain "not there" (404, as a
# user's package and as an organisation's) counts, and any other answer, or
# no token, stays the failure below. CabinetOS's own package exists, so its
# builds never take this path. A wrong answer cannot reuse a number either:
# build.yml's "Build image" refuses a version tag already published.
first_image() {
    [[ -n "${GH_TOKEN:-}" ]] && command -v gh >/dev/null 2>&1 || return 1
    local path=${IMAGE#*/} kind out
    for kind in users orgs; do
        if out=$(gh api "/${kind}/${path%%/*}/packages/container/${path#*/}" 2>&1); then
            return 1
        fi
        grep -q 'HTTP 404' <<<"${out}" || return 1
    done
    echo "${IMAGE} has no package yet: this is its first image" >&2
}

if ! tags=$(skopeo list-tags "docker://${IMAGE}" | jq -r '.Tags[]'); then
    if (( strict )) && ! first_image; then
        echo "cannot read the tags of ${IMAGE}, so cannot number this image" >&2
        exit 1
    fi
    tags=""
fi

if ! grep -qxF "${today}" <<<"${tags}"; then
    echo "${today}"
    exit 0
fi
n=2
while grep -qxF "${today}.${n}" <<<"${tags}"; do n=$(( n + 1 )); done
echo "${today}.${n}"
