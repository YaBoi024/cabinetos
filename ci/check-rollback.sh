#!/usr/bin/env bash
#
# The root half of rolling back (#862), run against stand-ins: that the
# version rolled back from is never offered or fetched, that a rollback is
# refused when it would not go back, and that the boot menu's mark falls back
# to showing the menu and its names are the versions they start.
#
#   ci/check-rollback.sh [folder holding cabinetos-update and cabinetos-boot-menu]
#
# It runs system_files/usr/libexec/cabinetos-update and cabinetos-boot-menu
# as they are, with bootc, skopeo and grub2-editenv replaced by small scripts
# on PATH. No root and no network. Needs jq and flock. The half in the
# console's own program is --rollback-test.

set -uo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
LIBEXEC="${1:-${ROOT}/system_files/usr/libexec}"
T=$(mktemp -d)
trap 'rm -rf "${T}"' EXIT
mkdir -p "${T}/bin" "${T}/grub2"
export PATH="${T}/bin:${PATH}" CABINETOS_UPDATE_TEST="${T}" CABINETOS_BOOT_MENU_TEST="${T}" T

# bootc: `status` answers from booted, older, staged and queued; `upgrade
# --check` prints what the check file holds; anything it was asked is noted.
cat >"${T}/bin/bootc" <<'STUB'
#!/usr/bin/env bash
echo "$*" >>"${T}/asked"
case "$1" in
    status)
        jq -n --arg b "$(cat "${T}/booted")" --arg r "$(cat "${T}/older")" \
            --arg s "$(cat "${T}/staged")" --argjson q "$(cat "${T}/queued")" '
            {status: {rollbackQueued: $q,
              booted: {image: {version: $b, imageDigest: "sha256:b", image: {image: "ghcr.io/x/y:testing"}},
                       cachedUpdate: {version: "2026.12.02", imageDigest: "sha256:c"}},
              rollback: (if $r == "" then null else
                         {image: {version: $r}, ostree: {checksum: "aaa", deploySerial: 0}} end),
              staged: (if $s == "" then null else {image: {version: $s}} end)}}' ;;
    upgrade) cat "${T}/check" ;;
    rollback)
        [[ -e "${T}/refuse" ]] && { echo "error: no" >&2; exit 1; }
        echo true >"${T}/queued" ;;
esac
STUB
cat >"${T}/bin/skopeo" <<'STUB'
#!/usr/bin/env bash
[[ "$2" == --raw ]] && { echo '{"layers":[]}'; exit 0; }
jq -n --arg v "$(cat "${T}/newest")" '{config: {Labels: {"org.opencontainers.image.version": $v}}}'
STUB
cat >"${T}/bin/grub2-editenv" <<'STUB'
#!/usr/bin/env bash
case "$2" in
    list) cat "$1" ;;
    set) grep -v "^${3%%=*}=" "$1" >"$1.t"; echo "$3" >>"$1.t"; mv "$1.t" "$1" ;;
esac
STUB
printf '#!/usr/bin/env bash\n' >"${T}/bin/ostree"
chmod +x "${T}"/bin/*

failed=0
is() {  # what, wanted, got
    if [[ "$2" == "$3" ]]; then echo "ok    $1"; else echo "FAIL  $1: wanted '$2', got '$3'"; failed=1; fi
}
# A console on $1 with $2 behind it, whose channel's newest is $3. The older
# one carries this feature unless a case takes that away.
console() {
    echo "$1" >"${T}/booted"; echo "$2" >"${T}/older"; echo "$3" >"${T}/newest"
    : >"${T}/staged"; echo false >"${T}/queued"; : >"${T}/asked"
    rm -rf "${T}/rolled-back" "${T}/refuse" "${T}/sysroot"
    units="${T}/sysroot/ostree/deploy/default/deploy/aaa.0/usr/lib/systemd/system"
    mkdir -p "${units}"
    : >"${units}/cabinetos-update-rollback.service"
}
rolled_back_from() { printf 'from=%s\nto=x\nat=1\n' "$1" >"${T}/rolled-back"; }
no_changes() { echo "No changes in: docker://ghcr.io/x/y:testing" >"${T}/check"; }
found() { printf 'Update available for: docker://ghcr.io/x/y:testing\n  Version: %s\n' "$1" >"${T}/check"; }
run() { "${LIBEXEC}/cabinetos-update" "$1" >/dev/null 2>"${T}/err"; }
got() { sed -n "s/^$1=//p" "${T}/run/status"; }
said() { echo "$(got state) $(got version)"; }

echo "--- the version rolled back from"
console 2026.12.01 2026.12.02 2026.12.02; no_changes; rolled_back_from 2026.12.02
run check;    is "the check skips it, already stored" "skipped 2026.12.02" "$(said)"
run download; is "the download refuses it, already stored" "skipped 2026.12.02" "$(said)"
found 2026.12.02
run check;    is "the check skips it, to be fetched" "skipped 2026.12.02" "$(said)"
run download; is "the download refuses it, to be fetched" "skipped 2026.12.02" "$(said)"
is "and nothing was asked of bootc but looks" "" "$(grep -v '^status\|^upgrade --check' "${T}/asked")"
found 2026.12.03; echo 2026.12.03 >"${T}/newest"
run check;    is "a newer one is offered" "available 2026.12.03" "$(said)"
console 2026.12.01 2026.12.02 2026.12.01; no_changes; rolled_back_from 2026.12.02
run check;    is "the channel moved back to this one: up to date" "uptodate " "$(said)"

echo "--- a console that never rolled back"
console 2026.12.01 2026.11.30 2026.12.02; no_changes
run check;    is "a stored, unstaged update is still offered" "available 2026.12.02" "$(said)"

echo "--- rolling back"
console 2026.12.02 2026.12.01 2026.12.02
run rollback; is "it says which version starts next" "rolledback 2026.12.01" "$(said)"
is "the record names both" "from=2026.12.02 to=2026.12.01" "$(head -2 "${T}/rolled-back" | xargs)"
run rollback; is "a second press does not undo it" "rolledback 2026.12.01" "$(said)"
is "bootc was asked once" 1 "$(grep -c '^rollback' "${T}/asked")"
console 2026.12.02.9 2026.12.02.10 2026.12.02.10
run rollback; is "never to a newer version" "failed" "$(got state)"
is "and bootc is not asked" 0 "$(grep -c '^rollback' "${T}/asked")"
console 2026.12.02 2026.12.01 2026.12.02; rm -r "${T}/sysroot"
run rollback; is "never to a version without this feature" "failed" "$(got state)"
console 2026.12.02 "" 2026.12.02
run rollback; is "nothing to go back to" "failed" "$(got state)"
console 2026.12.02 2026.12.01 2026.12.02; rolled_back_from 2026.11.05; : >"${T}/refuse"
run rollback; is "bootc refused" "failed" "$(got state)"
is "and the record is as it was" "from=2026.11.05" "$(head -1 "${T}/rolled-back")"

echo "--- the boot menu"
cp "${ROOT}/system_files/usr/share/cabinetos/boot-menu.cfg" "${T}/boot-menu.cfg"
boot() { rm -f "${T}/looked"; "${LIBEXEC}/cabinetos-boot-menu" start >/dev/null; }
good() { "${LIBEXEC}/cabinetos-boot-menu" good >/dev/null; }
mark() { sed -n 's/^cabinetos_good=//p' "${T}/grub2/grubenv"; }
# shellcheck disable=SC2016
echo 'source $prefix/custom.cfg' >"${T}/grub2/grub.cfg"
echo 'boot_success=0' >"${T}/grub2/grubenv"
printf "# Secure Boot\nset fallback='x'" >"${T}/grub2/custom.cfg"
boot; is "what custom.cfg held stays, and one line is added" "2 1" \
    "$(grep -c "Secure Boot\|fallback='x'" "${T}/grub2/custom.cfg") $(grep -c '^if .*cabinetos.cfg' "${T}/grub2/custom.cfg")"
boot; is "added once" 1 "$(grep -c '^if .*cabinetos.cfg' "${T}/grub2/custom.cfg")"
is "no mark before a good start" "" "$(mark)"
good; is "a good start is marked" 1 "$(mark)"
"${LIBEXEC}/cabinetos-boot-menu" start >/dev/null; is "a second look the same start changes nothing" 1 "$(mark)"
sed -i.b 's/^cabinetos_good=1/cabinetos_good=0/' "${T}/grub2/grubenv"   # what GRUB does
boot; is "GRUB took it back: left at 0" 0 "$(mark)"
good; boot; is "GRUB could not take it back: off" off "$(mark)"
good; is "and off stays off" off "$(mark)"
is "greenboot's own line is untouched" 1 "$(grep -c '^boot_success=0$' "${T}/grub2/grubenv")"

echo "--- the names in the boot menu"
# As ostree leaves them after a rollback between two versions with one kernel:
# the links swapped, the titles not.
entry() {  # file, version in the title, place, link
    printf 'title CabinetOS %s (ostree:%s)\nversion 1\noptions root=UUID=x ostree=/ostree/boot.0/default/k/%s quiet\n' \
        "$2" "$3" "$4" >"${T}/entries/$1.conf"
}
version_at() { mkdir -p "${T}/sysroot/ostree/boot.0/default/k/$1/usr/share/cabinetos"; echo "$2" >"${T}/sysroot/ostree/boot.0/default/k/$1/usr/share/cabinetos/version"; }
titles() { cat "${T}/entries/"*.conf | sed -n 's/^title //p' | xargs; }
names() { "${LIBEXEC}/cabinetos-boot-menu" names; }
rm -rf "${T}/entries" "${T}/sysroot"; mkdir -p "${T}/entries"
version_at 0 2026.12.23; version_at 1 2026.12.23.2
entry ostree-2 2026.12.23.2 0 0; entry ostree-1 2026.12.23 1 1
names >/dev/null; is "each entry has the name of what it starts" \
    "CabinetOS 2026.12.23.2 (ostree:1) CabinetOS 2026.12.23 (ostree:0)" "$(titles)"
is "and starts what it did" "0 1" "$(sed -n 's/.*default.k.\([01]\) quiet$/\1/p' "${T}/entries/ostree-2.conf" "${T}/entries/ostree-1.conf" | xargs)"
is "right names are left alone" "" "$(names)"
entry ostree-2 2026.12.23.2 0 0; boot; is "a start puts them right too" 0 "$(grep -c '^title CabinetOS 2026.12.23.2 ' "${T}/entries/ostree-2.conf")"
entry ostree-2 2026.12.23.2 0 7; names; is "an entry that leads nowhere is left alone" 1 "$(grep -c '^title CabinetOS 2026.12.23.2 ' "${T}/entries/ostree-2.conf")"

exit "${failed}"
