#!/usr/bin/env bash
# Takes CabinetOS's newest version into your own (#860). Run it on your own computer, in your
# fork's folder, whenever you want to catch up; nothing runs it for you.
#
#   fork-kit/keep-up.sh               takes CabinetOS's main, puts setup's lines back, pushes the
#                                     result to your fork's testing branch
#   fork-kit/keep-up.sh --no-push     the same, but stops before the push: the result is left on a
#                                     branch of this checkout, fork-kit-keep-up, to look at
#   --upstream URL                    CabinetOS's repository, if not GitHub's (for tests)
#
# WHAT IT DOES, step by step:
#   1. Reads your fork's main and testing from GitHub, and CabinetOS's main.
#   2. In a folder of its own (your checkout and its files are not touched), starts from your
#      testing, or your main when you have no testing, takes in your main, then CabinetOS's
#      main. Your own changes stay; CabinetOS's newest files come in.
#   3. Where CabinetOS changed a line setup changes (the base's FROM line, most months), git
#      cannot merge the two by itself. For those files only, it takes CabinetOS's copy and runs
#      setup again from your answers (fork-kit/my-version.env), which puts your lines back.
#      Where CabinetOS and you both changed any other file, it stops and changes nothing: that
#      is yours to merge (fork-kit/README.md, "When keep-up stops").
#   4. Pushes the result to your testing branch, an ordinary push, never a forced one. Your
#      GitHub builds it and publishes ghcr.io/<you>/cabinetos:testing.
#   5. You try it on a console that follows testing. When it is good, your main takes it:
#      git push origin origin/testing:main. That publishes the same image as latest, unbuilt,
#      to every console that follows you.
#
# WHY NOT ON A TIMER. GitHub's own job token may not push a change to a workflow file, and
# CabinetOS's main changes its workflows, so a job that did this in your fork would fail on
# those days. You run it, with your own sign-in.

set -eu
set -o pipefail

upstream=https://github.com/MMagTech/cabinetos.git
push=1
while [ $# -gt 0 ]; do
    case "$1" in
        --no-push) push=0; shift ;;
        --upstream) [ $# -ge 2 ] || { echo "--upstream needs a URL." >&2; exit 1; }; upstream=$2; shift 2 ;;
        -h|--help) awk 'NR > 1 && /^#/ { sub(/^# ?/, ""); print; next } NR > 1 { exit }' "$0"; exit 0 ;;
        *) echo "Unknown option: $1. fork-kit/keep-up.sh --help lists them." >&2; exit 1 ;;
    esac
done

say() { printf '%s\n' "$*"; }
die() { printf '%s\n' "$*" >&2; exit 1; }
command -v git >/dev/null 2>&1 || die "keep-up needs git, which is not on this computer."

top=$(cd "$(dirname "$0")/.." && pwd)
cd "$top"
git rev-parse --git-dir >/dev/null 2>&1 || die "$top is not a git checkout. Run keep-up in your fork's folder (fork-kit/README.md, step 3)."
origin=$(git config --get remote.origin.url 2>/dev/null) || die "This checkout has no origin. Run keep-up in your fork's folder, cloned from your fork on GitHub."
case "$(printf '%s' "$origin" | tr '[:upper:]' '[:lower:]')" in
    *github.com[:/]mmagtech/cabinetos|*github.com[:/]mmagtech/cabinetos.git)
        die "This is CabinetOS itself, not your fork. keep-up runs in your fork's folder." ;;
esac
if [ -z "$(git config user.name || true)" ] || [ -z "$(git config user.email || true)" ]; then
    die "git does not know your name and email yet, which every commit carries. Set them (fork-kit/README.md, step 3), then run keep-up again."
fi

say "Reading your fork and CabinetOS's main..."
git fetch --quiet origin || die "Could not read your fork from GitHub. Check the internet connection and that you are signed in (fork-kit/README.md, step 3)."
git fetch --quiet "$upstream" +refs/heads/main:refs/fork-kit/cabinetos ||
    die "Could not read CabinetOS's main from $upstream. Check the internet connection, then run keep-up again."
git rev-parse --verify --quiet origin/main >/dev/null || die "Your fork has no main branch on GitHub."

start=origin/main
git rev-parse --verify --quiet origin/testing >/dev/null && start=origin/testing
git cat-file -e "origin/main:fork-kit/my-version.env" 2>/dev/null ||
    die "Your main has no fork-kit/my-version.env, so keep-up does not know your answers. Run fork-kit/setup.sh first and send its changes to your main (fork-kit/README.md, steps 6 to 10)."

work=$(mktemp -d)
cleanup() { cd "$top"; git worktree remove --force "$work/tree" >/dev/null 2>&1 || true; rm -rf "$work"; git worktree prune; }
trap cleanup EXIT
git worktree add --quiet --detach "$work/tree" "$start"
cd "$work/tree"

before=$(git rev-parse HEAD)
behind=$(git rev-list --count HEAD..refs/fork-kit/cabinetos)

# Your main, in case it moved on past your testing.
if [ "$start" = origin/testing ] && ! git merge-base --is-ancestor origin/main HEAD; then
    git merge --quiet --no-edit origin/main >/dev/null 2>&1 || {
        both=$(git diff --name-only --diff-filter=U)
        git merge --abort
        die "Your testing and your main both changed these files differently, so keep-up changed nothing:
$(printf '%s\n' "$both" | sed 's/^/  /')
Make your testing the same as your main first (fork-kit/README.md, \"When keep-up stops\"), then run keep-up again."
    }
fi

# CabinetOS's main.
taken=""
if ! git merge-base --is-ancestor refs/fork-kit/cabinetos HEAD; then
    if ! git merge --quiet --no-edit -m "Take CabinetOS's main ($(git rev-parse --short refs/fork-kit/cabinetos))" refs/fork-kit/cabinetos >/dev/null 2>&1; then
        conflicted=$(git diff --name-only --diff-filter=U)
        # The files setup changes, by the setup CabinetOS's main carries.
        git show refs/fork-kit/cabinetos:fork-kit/setup.sh >"$work/setup-upstream.sh"
        others=$(printf '%s\n' "$conflicted" | grep -vxF -f <(bash "$work/setup-upstream.sh" --files) || true)
        if [ -n "$others" ]; then
            git merge --abort
            die "CabinetOS and you both changed these files, so keep-up changed nothing:
$(printf '%s\n' "$others" | sed 's/^/  /')
They are yours to merge (fork-kit/README.md, \"When keep-up stops\")."
        fi
        for f in $conflicted; do
            git checkout --quiet --theirs -- "$f"
            git add -- "$f"
            taken="$taken $f"
        done
        git commit --quiet --no-edit
    fi
fi

# Setup's lines, put back from your answers by the setup that came with CabinetOS's main.
bash fork-kit/setup.sh >"$work/setup.out" 2>&1 || { cat "$work/setup.out" >&2; die "Setup stopped, so keep-up pushed nothing."; }
if [ -n "$(git status --porcelain)" ]; then
    git add -A
    git commit --quiet -m "fork-kit: setup's lines again, after CabinetOS $(git rev-parse --short refs/fork-kit/cabinetos)"
fi
bash fork-kit/setup.sh --check >/dev/null || die "After setup ran, setup --check still finds lines out of place, so keep-up pushed nothing. That is a fault in the kit: report it with the form (fork-kit/README.md)."

if [ "$(git rev-parse HEAD)" = "$before" ]; then
    say "Your version already has CabinetOS's newest main. Nothing to push."
    exit 0
fi

say ""
if [ "$behind" -gt 0 ]; then
    say "Took in CabinetOS's main: $behind commits you did not have, up to $(git log -1 --format='%h, %cs' refs/fork-kit/cabinetos)."
fi

result=origin/testing
[ "$push" = 1 ] || result=fork-kit-keep-up
for f in $taken; do
    say "  $f: CabinetOS changed a line setup changes, so its copy was taken and setup's lines put back."
    say "    If you had changes of your own in it, they are in your main's copy: git diff origin/main $result -- $f"
done

if [ "$push" = 0 ]; then
    git -C "$top" branch --quiet --force fork-kit-keep-up "$(git rev-parse HEAD)"
    say "Not pushed. The result is on the branch fork-kit-keep-up: git log --oneline origin/main..fork-kit-keep-up"
    exit 0
fi

git push --quiet origin HEAD:testing || die "The push to your testing was refused, so nothing changed on GitHub. git said why, above. It is never forced."
owner=$(printf '%s' "$origin" | sed -nE 's#.*github\.com[:/]([A-Za-z0-9-]+)/.*#\1#p')
say "Pushed to your testing. What is next (fork-kit/README.md, \"Taking an update\"):"
say "  1. Your GitHub builds it: https://github.com/$owner/cabinetos/actions (the run named Build)."
say "  2. A console that follows testing is offered it in Settings, System update. Try it there."
say "  3. When it is good: git fetch origin && git push origin origin/testing:main"
