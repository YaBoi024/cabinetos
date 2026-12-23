#!/usr/bin/env bash
#
# Every file in the image gets an SELinux label that a console on Fedora 44
# already knows, so a console still on an old updater can install this image.
#
# WHY. A console puts an update in by writing each file's label, taken from the
# NEW image's policy, while the OLD policy is running. The running policy
# refuses a label it has never heard of unless the writer may set any label.
# cabinetos-update-download.service may since #785 (it runs unconfined, as
# Bazzite's own updater does), but a console that has not installed an image
# with #785 still runs the old updater, and it may not. Without this, the
# first base whose policy added a type (Fedora 45) failed on those consoles
# with "fsetxattr(security.selinux): Invalid argument", and they could never
# update again from the TV (2026-12-03).
#
# HOW. selinux-fedora44/types lists every type Fedora 44's policy has, and
# selinux-fedora44/file_contexts is Fedora 44's own rule list, both read from
# the reference console's Fedora 44 deployment. For each file whose label the
# image's policy gives a type not in that list, this asks Fedora 44's rules
# what they would have called it and adds that as a local rule
# (semanage fcontext, as install-windowsarcadeloader.sh does), so the commit
# carries the older, more general label. Fedora 45 had one such file:
# systemd-clonesetup-generator, which becomes systemd_generic_generator_exec_t.
# Every file is checked, so a later base needs nothing done by hand; each file
# changed is named in the build log.
#
# Last but for the version, so every file the image ships is in place.
# The two files stay at Fedora 44 for good: it is the policy of the last
# consoles that shipped without #785.

source /ctx/lib.sh

group_start "Labels a Fedora 44 console knows"

KNOWN=/ctx/selinux-fedora44/types
OLD_RULES=/ctx/selinux-fedora44/file_contexts

# "path<TAB>type" for every file whose type Fedora 44 lacks. Python, because
# matchpathcon one process per file over the whole image would take minutes.
mapfile -t unknown < <(python3 - "${KNOWN}" <<'PY'
import os, stat, sys, selinux
known = set(open(sys.argv[1]).read().split())
skip = {"/proc", "/sys", "/dev", "/run", "/tmp", "/var/tmp", "/ctx", "/sysroot"}
def check(p):
    try:
        mode = os.lstat(p).st_mode
        rc, ctx = selinux.matchpathcon(p, mode)
    except OSError:
        return
    t = ctx.split(":")[2]
    if t not in known:
        print(f"{p}\t{t}")
check("/")
for root, dirs, files in os.walk("/"):
    dirs[:] = [d for d in dirs if os.path.join(root, d) not in skip]
    for n in dirs + files:
        check(os.path.join(root, n))
PY
)

failed=0
for line in "${unknown[@]}"; do
    path="${line%%$'\t'*}"
    new_type="${line#*$'\t'}"
    old_type=$(matchpathcon -f "${OLD_RULES}" -n "${path}" | cut -d: -f3)
    if ! grep -qxF "${old_type}" "${KNOWN}"; then
        log "  FAILED: ${path} is ${new_type}, and Fedora 44's rules give ${old_type:-nothing} it knows"
        failed=1
        continue
    fi
    log "  ${path}: ${new_type} -> ${old_type}"
    semanage fcontext --noreload -a -t "${old_type}" \
        "$(python3 -c 'import re, sys; print(re.escape(sys.argv[1]))' "${path}")"
done
# What semanage leaves in /run, which `bootc container lint` warns about.
rm -rf /run/selinux-policy

# Read back: every rule took.
for line in "${unknown[@]}"; do
    path="${line%%$'\t'*}"
    now=$(matchpathcon -n "${path}" | cut -d: -f3)
    grep -qxF "${now}" "${KNOWN}" || {
        log "  FAILED: ${path} is still ${now}"
        failed=1
    }
done
log "${#unknown[@]} file(s) given a label Fedora 44 knows"

group_end
(( failed == 0 ))
