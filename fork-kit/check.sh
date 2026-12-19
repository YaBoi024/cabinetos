#!/usr/bin/env bash
# Says how a version of CabinetOS stands against CabinetOS itself (#860). One script, two uses.
#
#   fork-kit/check.sh                 your own fork, in its folder: is it set up right, and is it
#                                     still in step with CabinetOS
#   fork-kit/check.sh OWNER[/REPO][@BRANCH]
#                                     any public fork, read only: which CabinetOS it matches, how
#                                     far behind it is, what it changed beyond setup's changes,
#                                     and a one-line verdict. REPO is cabinetos and BRANCH is main
#                                     unless given.
#   --upstream URL                    CabinetOS's repository, if not GitHub's (for tests)
#   --no-github                       your own fork: skip the questions asked of GitHub
#
# HOW IT JUDGES, the same way for both uses. It finds the newest CabinetOS commit the fork has
# (the CabinetOS it matches) and counts CabinetOS's commits since (how far behind). It takes
# CabinetOS's files at that commit, runs setup on a copy of them with the fork's own answers
# (its Bazzite from its FROM line, its account from its name, its key from its key file), and
# compares the result with the fork's files. Whatever still differs is the fork's own change.
# It runs nothing of the fork's: a fork's files are only read.
#
# Your own fork also gets: setup --check on your folder, and, from GitHub, whether your image is
# published and public, issues are on, and (with gh signed in, cosign installed) the signing
# secret is set and your image's signature matches your key.
#
# Needs git, curl, awk and grep; reads only public places (github.com, ghcr.io).

set -eu
set -o pipefail

upstream=https://github.com/MMagTech/cabinetos.git
ask_github=1
target=""
while [ $# -gt 0 ]; do
    case "$1" in
        --upstream) [ $# -ge 2 ] || { echo "--upstream needs a URL." >&2; exit 1; }; upstream=$2; shift 2 ;;
        --no-github) ask_github=0; shift ;;
        -h|--help) awk 'NR > 1 && /^#/ { sub(/^# ?/, ""); print; next } NR > 1 { exit }' "$0"; exit 0 ;;
        -*) echo "Unknown option: $1. fork-kit/check.sh --help lists them." >&2; exit 1 ;;
        *) [ -z "$target" ] || { echo "Give one fork at a time." >&2; exit 1; }; target=$1; shift ;;
    esac
done

say() { printf '%s\n' "$*"; }
die() { printf '%s\n' "$*" >&2; exit 1; }
lower() { printf '%s' "$1" | tr '[:upper:]' '[:lower:]'; }
for t in git curl awk grep tar; do
    command -v "$t" >/dev/null 2>&1 || die "check needs $t, which is not on this computer."
done

kit=$(cd "$(dirname "$0")" && pwd)
readonly FROM_RE='^FROM ghcr\.io/ublue-os/bazzite[a-z0-9-]*:[^@ ]+@sha256:[0-9a-f]+$'
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

# ---------------------------------------------------------------------------------------------
# Which fork, and its files.

if [ -n "$target" ]; then
    local_mode=0
    branch=main
    case "$target" in *@*) branch=${target#*@}; target=${target%@*} ;; esac
    case "$target" in */*) owner=${target%%/*}; repo=${target#*/} ;; *) owner=$target; repo=cabinetos ;; esac
    printf '%s' "$owner/$repo" | grep -qE '^[A-Za-z0-9-]+/[A-Za-z0-9._-]+$' || die "\"$target\" is not a GitHub repository name (OWNER or OWNER/REPO)."
    url=https://github.com/$owner/$repo.git
    if [ "$(lower "$owner/$repo")" = mmagtech/cabinetos ]; then
        say "github.com/$owner/$repo is CabinetOS itself."
        say "Verdict: CabinetOS itself."
        exit 0
    fi
    git init --quiet --bare "$work/git"
    export GIT_DIR=$work/git
    say "Reading github.com/$owner/$repo ($branch) and CabinetOS's main..."
    git fetch --quiet "$upstream" +refs/heads/main:refs/c/main || die "Could not read CabinetOS's main from $upstream."
    git fetch --quiet "$url" "+refs/heads/$branch:refs/f/head" ||
        die "Could not read the branch $branch of github.com/$owner/$repo. Is it public, and is that its name?"
    fork=refs/f/head
    cabinetos=refs/c/main
    where="github.com/$owner/$repo, branch $branch"
else
    local_mode=1
    top=$(cd "$kit/.." && pwd)
    cd "$top"
    git rev-parse --git-dir >/dev/null 2>&1 || die "$top is not a git checkout. Run check in your fork's folder, or give a fork's name."
    origin=$(git config --get remote.origin.url 2>/dev/null || true)
    read -r owner repo <<EOF || true
$(printf '%s' "$origin" | sed -nE 's#^(https://|ssh://git@|git@)github\.com[:/]([A-Za-z0-9-]+)/([A-Za-z0-9._-]+)$#\2 \3#p' | sed -E 's/\.git$//')
EOF
    [ -n "${owner:-}" ] || die "This checkout's origin is not a repository on GitHub ($origin). Run check in a folder cloned from your fork."
    if [ "$(lower "$owner/$repo")" = mmagtech/cabinetos ]; then
        say "This is CabinetOS itself, not a fork. To make a version of your own: fork-kit/README.md."
        say "Verdict: CabinetOS itself."
        exit 0
    fi
    say "Reading CabinetOS's main..."
    git fetch --quiet "$upstream" +refs/heads/main:refs/fork-kit/cabinetos || die "Could not read CabinetOS's main from $upstream."
    fork=HEAD
    cabinetos=refs/fork-kit/cabinetos
    where="this folder, $(git rev-parse --abbrev-ref HEAD) at $(git rev-parse --short HEAD) (github.com/$owner/$repo)"
fi

show() { git show "$fork:$1" 2>/dev/null || true; }
short() { git rev-parse --short "$1"; }
day() { git log -1 --format=%cs "$1"; }

say ""
say "Fork: $where"

base=$(git merge-base "$cabinetos" "$fork" 2>/dev/null || true)
if [ -z "$base" ]; then
    say "It shares no history with CabinetOS: it was copied, not forked, or its history was rewritten."
    say "Verdict: cannot be compared with CabinetOS by its history."
    exit 0
fi
behind=$(git rev-list --count "$base..$cabinetos")
own_commits=$(git rev-list --count --no-merges "$cabinetos..$fork")
say "Matches CabinetOS at: $(short "$base"), $(day "$base"), the newest CabinetOS commit it has."
if [ "$behind" = 0 ]; then
    say "Behind CabinetOS's main: no, it has CabinetOS's newest main ($(short "$cabinetos"))."
else
    say "Behind CabinetOS's main: $behind commits (CabinetOS's main is $(short "$cabinetos"), $(day "$cabinetos"))."
fi
say "Its own commits: $own_commits."

# ---------------------------------------------------------------------------------------------
# Its answers, read from its own files.

from=$(show Containerfile | grep -E "$FROM_RE" | head -n 1 || true)
bazzite=$(printf '%s' "$from" | sed -nE 's#^FROM ghcr\.io/ublue-os/([a-z0-9-]+):.*#\1#p')
bazzite_tag=$(printf '%s' "$from" | sed -nE 's#^FROM [^:]+:([^@]+)@.*#\1#p')
image=$(show system_files/usr/libexec/cabinetos-update-source | sed -n 's/^readonly REPO=//p' | head -n 1)
show system_files/etc/pki/containers/cabinetos.pub >"$work/fork.pub"

if [ -n "$bazzite" ]; then
    say "Starts from: $bazzite at $bazzite_tag."
else
    say "Starts from: its Containerfile names no Bazzite image by tag and digest."
fi
set_up=1
if [ "$(lower "$image")" = ghcr.io/mmagtech/cabinetos ] || [ -z "$image" ]; then
    set_up=0
    say "Its image: not its own. Its consoles would take CabinetOS's updates (not set up with fork-kit)."
else
    say "Its image: $image."
fi

# ---------------------------------------------------------------------------------------------
# CabinetOS at that commit with setup's changes made, against the fork's files.

mkdir "$work/expected"
git archive "$base" | tar -x -C "$work/expected"
fits=1
if [ "$set_up" = 1 ] && [ -n "$bazzite" ]; then
    if ! bash "$kit/setup.sh" --tree "$work/expected" --owner "$owner" --bazzite "$bazzite" --key "$work/fork.pub" >"$work/setup.out" 2>&1; then
        fits=0
        say "Setup's changes could not be made on CabinetOS at $(short "$base"), so every difference is listed:"
        sed 's/^/  /' "$work/setup.out"
        rm -rf "$work/expected" && mkdir "$work/expected" && git archive "$base" | tar -x -C "$work/expected"
    fi
fi
rm -f "$work/expected/fork-kit/my-version.env"
expected=$(GIT_INDEX_FILE=$work/index git --work-tree="$work/expected" add --force -A . &&
           GIT_INDEX_FILE=$work/index git write-tree)
git diff --name-only --no-renames "$expected" "$fork" -- . ':(exclude)fork-kit/my-version.env' >"$work/differ"
count=$(grep -c . "$work/differ" || true)

# What a console runs: every file but documentation and this kit, the same rule promotion uses
# (ci/promote-tested.sh, in_image), with docs/LICENCES.md, which the image carries, counted in.
awk '$0 == "docs/LICENCES.md" { print; next } /^docs\// || /\.md$/ || /^fork-kit\// { next } { print }' \
    "$work/differ" >"$work/image"
in_image=$(grep -c . "$work/image" || true)

# by_place FILE: how many of FILE's paths are in each top folder, most first.
by_place() {
    awk -F/ '{ n[NF > 1 ? $1 "/" : $0]++ } END { for (k in n) printf "%d %s\n", n[k], k }' "$1" |
        sort -k1,1nr -k2 | awk '{ printf "  %-28s %d\n", $2, $1 }'
}

if [ "$count" = 0 ]; then
    if [ "$set_up" = 1 ]; then say "Beyond setup's changes: none."; else say "Changes: none, a copy of CabinetOS as it was."; fi
else
    if [ "$set_up" = 1 ] && [ "$fits" = 1 ]; then say "Beyond setup's changes: $count files."; else say "Changed: $count files."; fi
    by_place "$work/differ"
    if [ "$count" -le 20 ]; then sed 's/^/    /' "$work/differ"; else head -n 20 "$work/differ" | sed 's/^/    /'; say "    and $((count - 20)) more"; fi
    say "Of them in what a console runs (all but documentation and fork-kit/): $in_image."
fi

# The verdict names the three places with the most changes a console runs, its program first.
places=""
if [ "$in_image" != 0 ]; then
    places=$(by_place "$work/image" | awk '{ print ($1 == "frontend/" ? 0 : 1), $1, $2 }' | sort -s -k1,1n |
        awk 'NR <= 3 { printf "%s%s %s", (NR > 1 ? ", " : ""), $2, $3 } END { if (NR > 3) printf ", and %d more places", NR - 3 }')
fi
if [ "$behind" = 0 ]; then when="up to date"; else when="$behind commits behind"; fi
docs_only=""
others=$((count - in_image))
if [ "$others" = 1 ]; then
    docs_only=" (its one other changed file is documentation or fork-kit/, which no console runs)"
elif [ "$others" -gt 1 ]; then
    docs_only=" (its other $others changed files are documentation or fork-kit/, which no console runs)"
fi

say ""
if [ "$set_up" = 0 ] && [ "$in_image" = 0 ]; then
    say "Verdict: an unchanged copy of CabinetOS, $when, not set up: its consoles would follow CabinetOS's image$docs_only."
elif [ "$set_up" = 0 ]; then
    say "Verdict: CabinetOS changed in $in_image files a console runs ($places), $when, not set up with fork-kit: its image is CabinetOS's."
elif [ "$in_image" = 0 ]; then
    say "Verdict: stays CabinetOS, with only setup's changes, on $bazzite, $when$docs_only."
    if [ "$behind" = 0 ]; then
        say "It runs CabinetOS's own code, so a bug on it is likely CabinetOS's: try it on CabinetOS's image, then report it there with its form."
    else
        say "It runs an older CabinetOS: take an update with keep-up before calling a bug on it CabinetOS's."
    fi
else
    say "Verdict: CabinetOS with changes of its own in $in_image files a console runs ($places), on $bazzite, $when."
    say "A bug on it may come from its own changes: try it on CabinetOS's image before reporting it to CabinetOS."
fi

[ "$local_mode" = 1 ] || exit 0

# ---------------------------------------------------------------------------------------------
# Your own fork: set up right?

say ""
say "Set up right?"
problems=0
ok() { say "  ok: $*"; }
notyet() { say "  not yet: $*"; problems=$((problems + 1)); }
unchecked() { say "  not checked: $*"; }

if [ -f fork-kit/my-version.env ]; then
    if out=$(bash "$kit/setup.sh" --check 2>&1); then ok "$out"; else notyet "setup --check:"; printf '%s\n' "$out" | sed 's/^/    /'; fi
else
    notyet "no fork-kit/my-version.env: run fork-kit/setup.sh (fork-kit/README.md, step 6)."
fi
[ -z "$(git status --porcelain)" ] || notyet "this folder has changes not committed: git status lists them."
if [ "$repo" = cabinetos ]; then ok "the fork is named cabinetos."; else notyet "the fork is named $repo; it must be cabinetos (fork-kit/README.md, step 2)."; fi

if [ "$ask_github" = 0 ]; then
    unchecked "GitHub (--no-github)."
    [ "$problems" = 0 ] || exit 1
    exit 0
fi

low=$(lower "$owner")
# Each answer from GitHub is read with || true: a question it does not answer is "not checked",
# never the end of the check.
issues=$(curl -fsS "https://api.github.com/repos/$owner/$repo" 2>/dev/null | sed -n 's/.*"has_issues": *\([a-z]*\).*/\1/p' | head -n 1 || true)
case "$issues" in
    true) ok "issues are on, so your consoles' reports have somewhere to go." ;;
    false) notyet "issues are off on your fork: turn them on (fork-kit/README.md, step 4)." ;;
    *) unchecked "issues: GitHub did not answer." ;;
esac

token=$(curl -fsS "https://ghcr.io/token?scope=repository:$low/cabinetos:pull" 2>/dev/null | sed -n 's/.*"token":"\([^"]*\)".*/\1/p' || true)
for tag in testing latest; do
    code=$(curl -s -o /dev/null -w '%{http_code}' -I -H "Authorization: Bearer ${token:-none}" \
        -H 'Accept: application/vnd.oci.image.manifest.v1+json, application/vnd.oci.image.index.v1+json' \
        "https://ghcr.io/v2/$low/cabinetos/manifests/$tag" || true)
    case "$code" in
        200) ok "ghcr.io/$low/cabinetos:$tag is published and public." ;;
        *) if [ "$tag" = latest ]; then step="steps 9 and 10"; else step="steps 8 and 9"; fi
           notyet "ghcr.io/$low/cabinetos:$tag cannot be read without signing in: not built yet, or the package is private (fork-kit/README.md, $step)." ;;
    esac
    if [ "$code" = 200 ] && command -v cosign >/dev/null 2>&1 && [ -s "$work/fork.pub" ]; then
        if cosign verify --key "$work/fork.pub" "ghcr.io/$low/cabinetos:$tag" >/dev/null 2>&1; then
            ok "its signature matches your key."
        else
            notyet "ghcr.io/$low/cabinetos:$tag is not signed with the key in your fork: consoles refuse it as an update."
        fi
    fi
done
command -v cosign >/dev/null 2>&1 || unchecked "the signature (cosign is not on this computer)."

if command -v gh >/dev/null 2>&1 && gh auth status >/dev/null 2>&1; then
    if gh secret list -R "$owner/$repo" 2>/dev/null | grep -q '^SIGNING_SECRET'; then
        ok "the SIGNING_SECRET is set."
    else
        notyet "no SIGNING_SECRET on your fork: a build there publishes nothing (fork-kit/README.md, step 5)."
    fi
    perm=$(gh api "repos/$owner/$repo/actions/permissions/workflow" --jq .default_workflow_permissions 2>/dev/null || true)
    case "$perm" in
        write) ok "workflows may write, so a build can publish." ;;
        read) notyet "workflows may only read: a build cannot publish your image (fork-kit/README.md, step 4)." ;;
        *) unchecked "workflow permissions: GitHub did not say." ;;
    esac
else
    unchecked "the signing secret and workflow permissions (gh is not installed or not signed in)."
fi

[ "$problems" = 0 ] || exit 1
