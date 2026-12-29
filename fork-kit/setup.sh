#!/usr/bin/env bash
# Sets up your own version of CabinetOS in your fork, on the Bazzite you choose (#860). Run it
# on your own computer (a Mac, Linux, or Windows through WSL), in your fork's folder. It changes
# files in your fork only: nothing on any console, nothing of CabinetOS's.
#
#   fork-kit/setup.sh                 asks three things, then makes the changes
#   fork-kit/setup.sh --bazzite NAME --owner NAME --key FILE
#                                     the same, with the answers given (no questions)
#   fork-kit/setup.sh --check         changes nothing; says what it would change, and exits 1
#                                     when that is anything
#   fork-kit/setup.sh --list          the Bazzite images you can start from
#   fork-kit/setup.sh --files         the files it changes
#   --tree DIR                        works on DIR in place of the fork this script is in
#
# THE THREE ANSWERS. Which Bazzite to start from: one of Bazzite's own published images, at the
# version CabinetOS starts from today (the tag in the Containerfile's FROM line). Your GitHub
# account: where your fork, your image and your consoles' bug reports live. Your signing key:
# the cosign.pub you made (fork-kit/README.md, "Your signing key").
#
# WHAT IT CHANGES, and only that. The Containerfile's FROM line (your Bazzite at CabinetOS's tag,
# pinned by the digest the registry gives today). Your image's address in the four places a
# console's updates and its signature check read it, and your public key in place of CabinetOS's.
# The links a console carries (os-release, the build's labels) and the diagnostic report's
# "Attach this file" link and its list of public names, so a console and its report point at
# you. The two lines of the USB-stick build that name the image. --files lists them.
#
# THE ANSWERS ARE KEPT in fork-kit/my-version.env, which CabinetOS itself never has. Run setup
# again with no options and it takes them from there and changes nothing that is already right:
# keep-up.sh does that after it takes CabinetOS's newest files. To change one answer, give only
# that option.
#
# EVERY EDIT CHECKS ITS PLACE FIRST. Each line it changes must be in its file exactly once, in
# the form CabinetOS writes it (or the form setup wrote). If CabinetOS changed one of these
# files so that setup no longer fits, setup stops before it writes anything and says which. That
# is a fault in the kit, not in your fork: report it with the form (fork-kit/README.md).
#
# Needs git, curl, awk and grep. It reads two places on the internet, both public: Bazzite's
# list of images (raw.githubusercontent.com) and the image registry (ghcr.io), for the digest.

set -eu
set -o pipefail

readonly BAZZITE_REPO=ublue-os/bazzite
readonly CABINETOS_OWNER=MMagTech
readonly ANSWERS=fork-kit/my-version.env

script_dir=$(cd "$(dirname "$0")" && pwd)

say() { printf '%s\n' "$*"; }
die() { printf '%s\n' "$*" >&2; exit 1; }
need() { command -v "$1" >/dev/null 2>&1 || die "Setup needs $1, which is not on this computer. Install it, then run setup again."; }
lower() { printf '%s' "$1" | tr '[:upper:]' '[:lower:]'; }

usage() { awk 'NR > 1 && /^#/ { sub(/^# ?/, ""); print; next } NR > 1 { exit }' "$0"; }

# ---------------------------------------------------------------------------------------------
# Options.

tree=""
mode=apply
opt_bazzite=""
opt_owner=""
opt_key=""
while [ $# -gt 0 ]; do
    case "$1" in
        --bazzite) [ $# -ge 2 ] || die "--bazzite needs a name."; opt_bazzite=$2; shift 2 ;;
        --owner) [ $# -ge 2 ] || die "--owner needs a GitHub account name."; opt_owner=$2; shift 2 ;;
        --key) [ $# -ge 2 ] || die "--key needs the path to your cosign.pub."; opt_key=$2; shift 2 ;;
        --tree) [ $# -ge 2 ] || die "--tree needs a folder."; tree=$2; shift 2 ;;
        --check) mode=check; shift ;;
        --list) mode=list; shift ;;
        --files) mode=files; shift ;;
        -h|--help) usage; exit 0 ;;
        *) die "Unknown option: $1. fork-kit/setup.sh --help lists them." ;;
    esac
done

# The files it changes, for --files and for keep-up.sh, which takes CabinetOS's copy of one of
# them when both sides changed it and then runs setup again.
files() {
    cat <<'EOF'
Containerfile
cabinetos.env
build_files/brand-os-release.sh
build_files/require-signed-updates.sh
system_files/etc/containers/registries.d/cabinetos.yaml
system_files/etc/pki/containers/cabinetos.pub
system_files/usr/libexec/cabinetos-update-source
system_files/usr/libexec/cabinetos-report
ci/make-portable-image.sh
ci/check-portable-boots.sh
EOF
}
if [ "$mode" = files ]; then files; exit 0; fi

if [ -z "$tree" ]; then
    tree=$(cd "$script_dir/.." && pwd)
    own_checkout=1
else
    [ -d "$tree" ] || die "No folder at $tree."
    tree=$(cd "$tree" && pwd)
    own_checkout=0
fi
if [ ! -f "$tree/Containerfile" ] || [ ! -f "$tree/system_files/usr/libexec/cabinetos-update-source" ]; then
    die "$tree is not a copy of CabinetOS: it has no Containerfile or no system_files. Run setup from your fork's folder."
fi

need awk
need grep
need curl

# ---------------------------------------------------------------------------------------------
# Bazzite: which images there are at CabinetOS's tag, and each one's digest.

# The FROM line, as CabinetOS writes it: FROM ghcr.io/ublue-os/bazzite:<tag>@sha256:<digest>.
readonly FROM_RE='^FROM ghcr\.io/ublue-os/bazzite[a-z0-9-]*:[^@ ]+@sha256:[0-9a-f]+$'

from_line() {
    local n
    n=$(grep -cE "$FROM_RE" "$tree/Containerfile" || true)
    [ "$n" = 1 ] || die "The Containerfile has $n FROM lines naming a Bazzite image by tag and digest; setup expects one. CabinetOS changed how it names its base, so setup needs a fix: report it with the form (fork-kit/README.md)."
    grep -E "$FROM_RE" "$tree/Containerfile"
}

# The tag CabinetOS starts from, read from the FROM line, whichever Bazzite it names now.
pinned_tag() { from_line | sed -E 's|^FROM [^:]+:([^@]+)@.*$|\1|'; }

# The token the registry gives anyone for reading a public image.
registry_token() {
    curl -fsS --retry 3 "https://ghcr.io/token?scope=repository:$BAZZITE_REPO_OWNER/$1:pull" 2>/dev/null |
        sed -n 's/.*"token":"\([^"]*\)".*/\1/p'
}
readonly BAZZITE_REPO_OWNER=${BAZZITE_REPO%%/*}

# digest_of NAME TAG: the digest ghcr.io gives for ublue-os/NAME:TAG today, or nothing when
# there is no such image.
digest_of() {
    local token
    token=$(registry_token "$1")
    [ -n "$token" ] || return 0
    curl -fsS --retry 3 -o /dev/null -D - \
        -H "Authorization: Bearer $token" \
        -H 'Accept: application/vnd.oci.image.index.v1+json, application/vnd.oci.image.manifest.v1+json, application/vnd.docker.distribution.manifest.list.v2+json, application/vnd.docker.distribution.manifest.v2+json' \
        "https://ghcr.io/v2/$BAZZITE_REPO_OWNER/$1/manifests/$2" 2>/dev/null |
        tr -d '\r' | tr '[:upper:]' '[:lower:]' | sed -n 's/^docker-content-digest: *//p' |
        grep -E '^sha256:[0-9a-f]+$' || true
}

# Bazzite's own list of the images it builds, read from its build.py at TAG (the IMAGES table).
image_names() {
    local tag=$1 src names
    src=$(curl -fsS --retry 3 "https://raw.githubusercontent.com/$BAZZITE_REPO/$tag/build.py") ||
        die "Could not read Bazzite's list of images at $tag (https://github.com/$BAZZITE_REPO/blob/$tag/build.py). Check the internet connection, then run setup again."
    names=$(printf '%s\n' "$src" | awk '
        /^IMAGES[: ]/ { on = 1; next }
        on && /^}/ { exit }
        on && /^    "bazzite[a-z0-9-]*": \{$/ { gsub(/[ ":{]/, ""); print }')
    printf '%s\n' "$names" | grep -qx bazzite ||
        die "Bazzite's build.py at $tag has no IMAGES table naming bazzite, where setup reads the list. Bazzite changed how it lists its images, so setup needs a fix: report it with the form (fork-kit/README.md)."
    printf '%s\n' "$names"
}

# Each of those asked of the registry. Prints "name digest" for each one published at TAG.
offered_images() {
    local tag=$1 name digest offered=""
    for name in $(image_names "$tag"); do
        digest=$(digest_of "$name" "$tag")
        [ -n "$digest" ] && offered="$offered$name $digest
"
    done
    offered=${offered%
}
    [ -n "$offered" ] || die "The registry gave no digest for any Bazzite image at $tag. Check the internet connection, then run setup again."
    printf '%s\n' "$offered"
}

if [ "$mode" = list ]; then
    tag=$(pinned_tag)
    say "Bazzite's images at $tag, the version CabinetOS starts from:"
    offered_images "$tag" | while read -r name _; do
        if [ "$name" = bazzite ]; then say "  $name  (CabinetOS's own)"; else say "  $name"; fi
    done
    exit 0
fi

# ---------------------------------------------------------------------------------------------
# The answers: from the options, else from fork-kit/my-version.env, else asked.

saved() { if [ -f "$tree/$ANSWERS" ]; then sed -n "s/^$1=//p" "$tree/$ANSWERS" | tail -n 1; fi; }

ask() {
    answer=""
    [ -t 0 ] || die "Setup needs an answer for: $1 Give it as an option (fork-kit/setup.sh --help)."
    printf '%s ' "$1"
    read -r answer || die "Stopped: nothing was changed."
}

# The account and repository the fork's own origin names, as "owner repo".
origin_of() {
    command -v git >/dev/null 2>&1 || return 0
    git -C "$tree" config --get remote.origin.url 2>/dev/null |
        sed -nE 's#^(https://|ssh://git@|git@)github\.com[:/]([A-Za-z0-9-]+)/([A-Za-z0-9._-]+)$#\2 \3#p' |
        sed -E 's/\.git$//'
}

valid_owner() { printf '%s' "$1" | grep -qE '^[A-Za-z0-9]([A-Za-z0-9-]{0,38})$'; }

tag=$(pinned_tag)

owner=${opt_owner:-$(saved OWNER)}
if [ -z "$owner" ]; then
    read -r o r <<EOF || true
$(origin_of)
EOF
    if [ -n "${o:-}" ]; then
        say "Your fork is github.com/$o/$r."
        owner=$o
    else
        ask "Your GitHub account name (the one your fork is under):"
        owner=$answer
    fi
fi
valid_owner "$owner" || die "\"$owner\" is not a GitHub account name: letters, numbers and single hyphens only."
if [ "$own_checkout" = 1 ] && [ "$(lower "$owner")" = "$(lower "$CABINETOS_OWNER")" ]; then
    die "This is CabinetOS itself, not a fork. Fork it on GitHub first (fork-kit/README.md, step 2)."
fi
if [ "$own_checkout" = 1 ]; then
    read -r o r <<EOF || true
$(origin_of)
EOF
    if [ -n "${r:-}" ] && [ "$r" != cabinetos ]; then
        die "Your fork is named $r. It must be named cabinetos: the build names your image after it (cabinetos.env). Rename it on GitHub (Settings, General), then run setup again."
    fi
fi
low=$(lower "$owner")

bazzite=${opt_bazzite:-$(saved BAZZITE)}
if [ -z "$bazzite" ]; then
    say ""
    say "Which Bazzite should your version start from? These are Bazzite's own images at $tag,"
    say "the version CabinetOS starts from today. Bazzite's site says what each one is for."
    list=$(offered_images "$tag")
    i=0
    while read -r name _; do
        i=$((i + 1))
        if [ "$name" = bazzite ]; then say "  $i. $name  (CabinetOS's own)"; else say "  $i. $name"; fi
    done <<EOF
$list
EOF
    ask "Type its number:"
    { printf '%s' "$answer" | grep -qE '^[0-9]+$' && [ "$answer" -ge 1 ] && [ "$answer" -le "$i" ]; } ||
        die "\"$answer\" is not one of the numbers. Nothing was changed."
    bazzite=$(printf '%s\n' "$list" | sed -n "${answer}p" | cut -d' ' -f1)
fi
# A name given or saved is proved by the registry alone: an image of Bazzite's own account,
# published at this tag. (The list above is for offering; older tags have no build.py.)
digest=""
printf '%s' "$bazzite" | grep -qE '^bazzite[a-z0-9-]*$' && digest=$(digest_of "$bazzite" "$tag")
[ -n "$digest" ] || die "Bazzite publishes no $bazzite at $tag, the version CabinetOS starts from now. fork-kit/setup.sh --list shows the ones it does; choose one with --bazzite. Nothing was changed."

# The key: the body of the PEM, kept on one line in the answers file.
pem_body() {
    awk '/^-----BEGIN PUBLIC KEY-----$/ { on = 1; next } /^-----END PUBLIC KEY-----$/ { on = 0; exit } on' "$1" | tr -d ' \n\r'
}
key=""
if [ -n "$opt_key" ]; then
    key_file=$opt_key
elif [ -n "$(saved KEY)" ]; then
    key=$(saved KEY)
else
    say ""
    ask "Where is your cosign.pub (the public half of your signing key)? Its path:"
    key_file=$answer
fi
if [ -z "$key" ]; then
    # A path typed as ~/... at the question is not expanded by the shell.
    # shellcheck disable=SC2088
    case "$key_file" in "~/"*) key_file=$HOME/${key_file#\~/} ;; esac
    [ -r "$key_file" ] || die "Can't read $key_file. Give the path to your cosign.pub."
    ! grep -q PRIVATE "$key_file" ||
        die "$key_file is a private key. Give setup the public half, cosign.pub. The private half goes only into your fork's SIGNING_SECRET (fork-kit/README.md, \"Your signing key\")."
    { grep -qx -- '-----BEGIN PUBLIC KEY-----' "$key_file" && grep -qx -- '-----END PUBLIC KEY-----' "$key_file"; } ||
        die "$key_file is not a public key in the form cosign writes (BEGIN PUBLIC KEY ... END PUBLIC KEY)."
    key=$(pem_body "$key_file")
fi
printf '%s' "$key" | grep -qE '^[A-Za-z0-9+/]+=*$' || die "The signing key is not one setup can read. Make it again with cosign (fork-kit/README.md, \"Your signing key\")."
if command -v openssl >/dev/null 2>&1; then
    printf -- '-----BEGIN PUBLIC KEY-----\n%s\n-----END PUBLIC KEY-----\n' "$(printf '%s' "$key" | fold -w 64)" |
        openssl pkey -pubin -noout >/dev/null 2>&1 || die "The signing key does not read as a public key. Make it again with cosign (fork-kit/README.md, \"Your signing key\")."
fi
cabinetos_key=MFkwEwYHKoZIzj0CAQYIKoZIzj0DAQcDQgAEh04PhUFEu8H/PUAiFM3aZoeS39OFrIKH29WKwp+3g7gkHQX1EZ/XNhLBcBVDLfNnprncfq3hulgPmfaRN5X7LA==
if [ "$own_checkout" = 1 ] && [ "$key" = "$cabinetos_key" ]; then
    die "That is CabinetOS's own key. Your version needs a key of its own (fork-kit/README.md, \"Your signing key\")."
fi

# ---------------------------------------------------------------------------------------------
# The edits. Each is worked out in a scratch copy first; nothing is written until every one has
# found its place.

work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
changed=""
bad=""

# set_line FILE REGEX NEW: the one line of FILE matching REGEX becomes NEW. The regex matches
# both CabinetOS's line and the line setup writes, so a second run finds it again.
set_line() {
    local f=$1 out n
    out=$work/$(printf '%s' "$f" | tr '/' '_')
    [ -f "$out" ] || { [ -f "$tree/$f" ] && cp "$tree/$f" "$out"; } || { bad="$bad
  $f is not there"; return 0; }
    n=$(RE=$2 awk 'BEGIN { re = ENVIRON["RE"] } $0 ~ re { n++ } END { print n + 0 }' "$out")
    if [ "$n" != 1 ]; then
        bad="$bad
  $f: $n lines where setup expects one, matching $2"
        return 0
    fi
    RE=$2 NEW=$3 awk 'BEGIN { re = ENVIRON["RE"]; new = ENVIRON["NEW"] }
        $0 ~ re { print new; next } { print }' "$out" >"$out.new"
    mv "$out.new" "$out"
}

# set_file FILE CONTENT: the whole file.
set_file() {
    local f=$1 out
    out=$work/$(printf '%s' "$f" | tr '/' '_')
    [ -f "$tree/$f" ] || { bad="$bad
  $f is not there"; return 0; }
    printf '%s' "$2" >"$out"
}

set_line Containerfile "$FROM_RE" \
    "FROM ghcr.io/ublue-os/$bazzite:$tag@$digest"
set_line cabinetos.env '^REPO_ORGANIZATION="[A-Za-z0-9-]+"$' \
    "REPO_ORGANIZATION=\"$owner\""
set_line build_files/brand-os-release.sh '^REPO="https://github\.com/[A-Za-z0-9-]+/cabinetos"$' \
    "REPO=\"https://github.com/$owner/cabinetos\""
set_line build_files/require-signed-updates.sh '^readonly REPO=ghcr\.io/[a-z0-9-]+/cabinetos$' \
    "readonly REPO=ghcr.io/$low/cabinetos"
set_line system_files/etc/containers/registries.d/cabinetos.yaml '^  ghcr\.io/[a-z0-9-]+/cabinetos:$' \
    "  ghcr.io/$low/cabinetos:"
set_file system_files/etc/pki/containers/cabinetos.pub \
    "$(printf -- '-----BEGIN PUBLIC KEY-----\n%s\n-----END PUBLIC KEY-----' "$(printf '%s' "$key" | fold -w 64)")
"
set_line system_files/usr/libexec/cabinetos-update-source '^readonly REPO=ghcr\.io/[a-z0-9-]+/cabinetos$' \
    "readonly REPO=ghcr.io/$low/cabinetos"
set_line system_files/usr/libexec/cabinetos-report \
    '^PUBLIC = \["ghcr\.io/[a-z0-9-]+/cabinetos", "github\.com/[A-Za-z0-9-]+/cabinetos", "[A-Za-z0-9-]+/cabinetos",$' \
    "PUBLIC = [\"ghcr.io/$low/cabinetos\", \"github.com/$owner/cabinetos\", \"$owner/cabinetos\","
set_line system_files/usr/libexec/cabinetos-report \
    '^            "Attach this file to an issue: https://github\.com/[A-Za-z0-9-]+/cabinetos/issues/new/choose\\n"$' \
    "            \"Attach this file to an issue: https://github.com/$owner/cabinetos/issues/new/choose\\n\""
set_line ci/make-portable-image.sh \
    '^origin=\$\(sed -E .s#\^container-image-reference=\.\*ghcr\\\.io/[a-z0-9-]+/cabinetos:\.\*#container-image-reference=ostree-image-signed:docker://ghcr\.io/[a-z0-9-]+/cabinetos:latest#. "\$\{deployments\[0\]\}\.origin"\)$' \
    "origin=\$(sed -E 's#^container-image-reference=.*ghcr\\.io/$low/cabinetos:.*#container-image-reference=ostree-image-signed:docker://ghcr.io/$low/cabinetos:latest#' \"\${deployments[0]}.origin\")"
set_line ci/check-portable-boots.sh \
    '^grep -aqF .cabinetos-update-source: follows ghcr\.io/[a-z0-9-]+/cabinetos:latest, signed: nothing to do. serial\.log \|\|$' \
    "grep -aqF 'cabinetos-update-source: follows ghcr.io/$low/cabinetos:latest, signed: nothing to do' serial.log ||"

if [ -n "$bad" ]; then
    die "Setup did not change anything. These files are not as setup expects them:$bad
CabinetOS changed one of the files setup edits, so setup needs a fix: report it with the form (fork-kit/README.md, \"When the kit itself is wrong\")."
fi

answers_text="# The answers fork-kit/setup.sh was given for this version of CabinetOS. CabinetOS itself
# never has this file. setup.sh and keep-up.sh read it. To change an answer, run setup.sh with
# that one option (fork-kit/setup.sh --help); an edit here is put into the files by the next run.
BAZZITE=$bazzite
OWNER=$owner
KEY=$key
"
printf '%s' "$answers_text" >"$work/answers"

while read -r f; do
    out=$work/$(printf '%s' "$f" | tr '/' '_')
    cmp -s "$out" "$tree/$f" || changed="$changed $f"
done <<EOF
$(files)
EOF
answers_changed=0
cmp -s "$work/answers" "$tree/$ANSWERS" 2>/dev/null || answers_changed=1

if [ "$mode" = check ]; then
    if [ -z "$changed" ] && [ "$answers_changed" = 0 ]; then
        say "Set up: every line setup writes is in place, for $bazzite at $tag, $owner's image and key."
        exit 0
    fi
    for f in $changed; do say "Not as setup would write it: $f"; done
    [ "$answers_changed" = 0 ] || say "Not as setup would write it: $ANSWERS"
    exit 1
fi

for f in $changed; do
    out=$work/$(printf '%s' "$f" | tr '/' '_')
    cat "$out" >"$tree/$f"    # cat, not mv, so each file keeps its own permissions
done
[ "$answers_changed" = 0 ] || { mkdir -p "$tree/fork-kit"; cat "$work/answers" >"$tree/$ANSWERS"; }

if [ -z "$changed" ] && [ "$answers_changed" = 0 ]; then
    say "Nothing to change: your fork is already set up for $bazzite at $tag, $owner's image and key."
    exit 0
fi
say ""
say "Set up for $bazzite at $tag, image ghcr.io/$low/cabinetos, your key. Changed:"
for f in $changed; do say "  $f"; done
[ "$answers_changed" = 0 ] || say "  $ANSWERS (your answers)"
if [ "$own_checkout" = 1 ]; then
    say ""
    say "Next, send it to GitHub (fork-kit/README.md, step 7):"
    say "  git add -A && git commit -m \"Set up my version with fork-kit\" && git push origin HEAD:testing"
fi
