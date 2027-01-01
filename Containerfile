# CabinetOS
#
# A console operating system for x86-64 PC hardware, built as a bootc image on
# top of Bazzite. The reference machine is a Steam Deck OLED, but nothing here may
# assume it.
#
# Derived from the Universal Blue image-template (Apache-2.0):
#   https://github.com/ublue-os/image-template
# and changed for CabinetOS. The licence text: licences/ublue-image-template.txt.
#
# Bazzite is used for its kernel, graphics stack, controller drivers and power
# handling. Its desktop and its Steam integration are removed. See
# docs/PROJECT.md for the full rationale.
#

# Build scripts are mounted, not copied, so they never end up in the final image.
FROM scratch AS ctx
COPY build_files /
COPY system_files /system_files
# The terms this image ships under, carried in so build.sh can put them INSIDE
# it. Referenced from their real homes rather than duplicated into
# system_files/, so the copy in the image cannot drift from the copy in the
# repository.
COPY LICENSE /licences/LICENSE
COPY docs/LICENCES.md /licences/LICENCES.md
# And the full licence text of everything the image carries (#120), fetched at
# each pinned revision by tools/fetch-licences.py. Outside docs/ on purpose:
# docs/ does not start a build.
COPY licences /licences/texts
# The controller list (SDL_GameControllerDB). Installed with the frontend, in
# the small frontend layer, NOT from system_files/: there it rode in the OS layer,
# and its first update shipped 60 MB to the console instead of one file.
COPY frontend/data /frontend-data
# Everything the image carries that is built elsewhere: the frontend, the
# cores, PCSX2, Cemu, shadPS4, Sunshine and their files (ci/stage-image-payload.sh
# lists it).
#
# None of them is in this repository and none of them is built here — they are
# far too slow, and .github/workflows/build-frontend.yml and build-core.yml
# already build them properly, each core pinned to an exact commit and each
# asserting that commit back out of the finished .so.
#
# ci/stage-image-payload.sh collects them into image_payload/ and refuses if
# anything is missing, so this COPY is the last step of a chain rather than the
# place the checking happens. If the build fails here saying image_payload does
# not exist, that script has not been run — see README.md.
COPY image_payload /payload

# ---------------------------------------------------------------------------
# Base image
# ---------------------------------------------------------------------------
#
# Pinned to a specific Bazzite stable tag AND its digest. The tag is for humans;
# the digest is the actual pin. Moving this is a deliberate act: bump it in its
# own commit and re-run the VM boot test.
#
# Resolved 2027-01-01:
#   ghcr.io/ublue-os/bazzite-deck:stable == 45.20261228
#
# Variant choice: plain `bazzite` (Fedora 45 / Kinoite base), not `bazzite-deck`.
# See docs/PROJECT.md open question 3 — `bazzite-deck` carries session and
# power-button infrastructure we may want in Phase 2.
FROM ghcr.io/ublue-os/bazzite-deck:45.20261228@sha256:1729e61068f77ef32fb9d50c919015e598f0f966da7b01b1558db49f9e23a011
# ---------------------------------------------------------------------------
# Build
# ---------------------------------------------------------------------------
#
# The OS layer's customisation is build_files/build.sh, which calls the strip
# scripts in order; each later layer runs one script (below). Keeping it in
# scripts rather than in RUN lines means the reasoning for each removal lives
# next to the removal.
#
# LAYERS ORDERED BY HOW OFTEN EACH CHANGES, 2026-09-23. This was one RUN, so
# a 1.4 MB frontend change rebuilt and re-shipped everything CabinetOS adds:
# 546 MB to the console. See docs/PROJECT.md open question 27. Sizes as
# compressed in 2026.10.18.7:
#
#    1. the OS            70 MB  build.sh: Bazzite stripped and configured.
#                                Moves on a base bump or a change to
#                                build_files/ or system_files/. About 28
#                                MB more with Mono for Sinden's light-gun
#                                software (#575), not yet in an image:
#                                what dnf downloaded for it in a build of
#                                2026-11-28 (94 MB on disk).
#    2. the cores         95 MB  pinned, and PCSX2. Moves when one moves.
#    3. MAME 0.289       126 MB  pinned, the core, its catalogue and its
#                                plugins (in 2026.10.29.2, its first image).
#                                Moves when MAME is bumped, which is seldom.
#    4. RPCS3            131 MB  pinned. Moves when RPCS3 is bumped.
#    5. Xenia Edge        21 MB  pinned. Moves when Edge is bumped.
#    6. Xenia for Kinect  32 MB  pinned. Moves when it is bumped. Not yet in
#                                an image: its AppImage's size, 80 MB on
#                                disk.
#    7. Cemu              35 MB  built at a pin by build-cemu.yml.
#    8. shadPS4          38 MB  built at a pin by build-shadps4.yml. Not yet
#                                in an image: 82 MB on disk, 38 MB gzipped,
#                                as built on the A9 on 2026-12-28.
#    9. sm2-emu            2 MB  built at a pin by build-sm2emu.yml, with
#                                its catalogue (Model 2). Not yet in an
#                                image: 6.2 MB on disk, 2.3 MB gzipped, as
#                                built on the A9 on 2026-10-29.
#   10. Supermodel         2 MB  built at a pin by build-supermodel.yml, with
#                                SDL2_net and its catalogue (Model 3). Not
#                                yet in an image: 4.3 MB on disk, 1.6 MB
#                                gzipped, as built on the A9 on 2026-10-29.
#   11. xemu-chihiro      10 MB  built at a pin by build-xemu-chihiro.yml,
#                                with its catalogue (Chihiro). Not yet in an
#                                image: 25.8 MB on disk stripped, as built
#                                on the A9 on 2026-11-25.
#   12. Linux Loader     22 MB  pinned, with its catalogue (Lindbergh).
#                                Not yet in an image: 57 MB on disk, 21.5
#                                MB gzipped, as unpacked on the test VM on
#                                2026-11-26.
#   13. Windows Arcade  ~600 MB  windowsarcadeloader built at a pin by
#                                build-windowsarcadeloader.yml, with its
#                                catalogue and files list, and GE-Proton11-17,
#                                pinned. Not yet in an image:
#                                GE-Proton's Wine tree is 1.6 GB on disk and
#                                its release 599 MB gzipped; the loader's
#                                dist/ was 76 MB on disk, both on the A9 in
#                                the trial of 2026-11-26.
#   14. xemu's drive       1 MB  pinned.
#   15. the core files    16 MB  PPSSPP's, Dolphin's and PCSX2's resources.
#   16. the frontend       4 MB  the frontend, the Wii bridge, the
#                                controller lists and the shaders. Moves
#                                with nearly every change.
#   17. the boot splash  254 MB  the initramfs. Moves with the OS layer.
#   18. the version       1 kB  every image.
#   19. the lint               (nothing in it)
#
# A console downloads only the layers whose bytes changed, so a frontend change
# ships layer 16, PROVIDED the other layers rebuild to identical bytes. CI
# builds from nothing every time, so that rests on `podman build --timestamp`
# in the Justfile, on build.sh stamping the packages it installs with a fixed
# time (#511), and on there being NO RECHUNK, which throws this order away
# and regroups the image by RPM package.
#
# One image, one digest, one update. Splitting layers changes how the image is
# stored and fetched, never what a console updates as a unit.
RUN --mount=type=bind,from=ctx,source=/,target=/ctx \
    --mount=type=cache,dst=/var/cache \
    --mount=type=cache,dst=/var/log \
    --mount=type=tmpfs,dst=/tmp \
    /ctx/build.sh

RUN --mount=type=bind,from=ctx,source=/,target=/ctx \
    --mount=type=tmpfs,dst=/tmp \
    /ctx/install-frontend.sh cores

# MAME 0.289: libretro's own build of the core, its catalogue and the plugins
# its high scores need, 416 MB, from the payload (cores/fetch-mame.sh checked
# every pin). A layer of its own beside the cores: four times their size and
# moving as rarely, so a change to another core does not ship it again.
# build_files/install-mame.sh says what goes where.
RUN --mount=type=bind,from=ctx,source=/,target=/ctx \
    --mount=type=tmpfs,dst=/tmp \
    /ctx/install-mame.sh

# RPCS3, the PS3 emulator: the RPCS3 team's own build, pinned by checksum,
# 338 MB. Beside the cores because it moves as rarely as they do. Not from
# Flathub; build_files/install-rpcs3.sh says why.
RUN --mount=type=bind,from=ctx,source=/,target=/ctx \
    --mount=type=tmpfs,dst=/tmp \
    /ctx/install-rpcs3.sh

# Xenia Edge, the Xbox 360 emulator: its developer's own Linux build, pinned by
# checksum, 53 MB. A layer of its own after RPCS3's, because Edge is released
# many times a day and its pin will move more often than RPCS3's.
# build_files/install-xenia.sh says why.
RUN --mount=type=bind,from=ctx,source=/,target=/ctx \
    --mount=type=tmpfs,dst=/tmp \
    /ctx/install-xenia.sh

# Xenia Edge's Kinect build, for Xbox 360 games that need a Kinect (#890):
# MMagTech/xenia-edge's own release, pinned by checksum, 80 MB. A layer of its
# own, moving only when its pin does. build_files/install-xenia-kinect.sh says
# why there are two.
RUN --mount=type=bind,from=ctx,source=/,target=/ctx \
    --mount=type=tmpfs,dst=/tmp \
    /ctx/install-xenia-kinect.sh

# Vita3K, the PlayStation Vita emulator: its developers' own numbered build,
# pinned by checksum, 258 MB. A layer of its own after Xenia's, since its pin
# may move more often than the cores'. build_files/install-vita3k.sh says why.
RUN --mount=type=bind,from=ctx,source=/,target=/ctx \
    --mount=type=tmpfs,dst=/tmp \
    /ctx/install-vita3k.sh

# Wii U: Cemu, built from source at a pin by build-cemu.yml, from the payload.
RUN --mount=type=bind,from=ctx,source=/,target=/ctx \
    --mount=type=tmpfs,dst=/tmp \
    /ctx/install-cemu.sh

# PlayStation 4: shadPS4, built from source at a pin by build-shadps4.yml, from
# the payload. A layer of its own beside Cemu's, moving only when its pin does.
RUN --mount=type=bind,from=ctx,source=/,target=/ctx \
    --mount=type=tmpfs,dst=/tmp \
    /ctx/install-shadps4.sh

# Sega Model 2: sm2-emu, built from source at a pin by build-sm2emu.yml, and
# its catalogue, from the payload. A layer of its own beside Cemu's, moving
# only when its pin does.
RUN --mount=type=bind,from=ctx,source=/,target=/ctx \
    --mount=type=tmpfs,dst=/tmp \
    /ctx/install-sm2emu.sh

# Sega Model 3: Supermodel, built from source at a pin by build-supermodel.yml,
# with SDL2_net and its catalogue, from the payload. A layer of its own beside
# sm2-emu's, moving only when its pin does.
RUN --mount=type=bind,from=ctx,source=/,target=/ctx \
    --mount=type=tmpfs,dst=/tmp \
    /ctx/install-supermodel.sh

# Sega Chihiro: xemu-chihiro, Tovarichtch's xemu fork, built from source at a
# pin by build-xemu-chihiro.yml, and its catalogue, from the payload. A layer
# of its own beside Supermodel's, moving only when its pin does.
RUN --mount=type=bind,from=ctx,source=/,target=/ctx \
    --mount=type=tmpfs,dst=/tmp \
    /ctx/install-xemu-chihiro.sh

# Sega Lindbergh: Linux Loader, its developers' own AppImage pinned by
# checksum, unpacked with the image's own libraries taken out, 57 MB,
# and its catalogue, from the payload. A layer of its own beside
# xemu-chihiro's, moving only when its pin does; the 32-bit packages it uses
# are installed with the OS (build.sh). build_files/install-linuxloader.sh
# says why.
RUN --mount=type=bind,from=ctx,source=/,target=/ctx \
    --mount=type=tmpfs,dst=/tmp \
    /ctx/install-linuxloader.sh

# Windows Arcade: windowsarcadeloader, built from source at a pin by
# build-windowsarcadeloader.yml, its catalogue and files list, from the
# payload, and the Wine it runs games in, GE-Proton11-17, pinned by
# checksum, about 1.6 GB on disk. A layer of its own after Linux Loader's,
# the largest CabinetOS adds, moving only when one of its pins does. build_files/install-windowsarcadeloader.sh says why.
RUN --mount=type=bind,from=ctx,source=/,target=/ctx \
    --mount=type=tmpfs,dst=/tmp \
    /ctx/install-windowsarcadeloader.sh

# Pinball: Visual Pinball X, the VPX team's own Linux BGFX build, pinned by
# checksum, about 300 MB on disk, into /usr like RPCS3 (#812).
# build_files/install-vpinball.sh says why.
RUN --mount=type=bind,from=ctx,source=/,target=/ctx \
    --mount=type=tmpfs,dst=/tmp \
    /ctx/install-vpinball.sh

# xemu's blank Xbox hard drive, pinned by checksum, 1.6 MB, beside the EEPROM
# that system_files puts in the same folder. xemu itself is a Flatpak
# (flatpaks.list); build_files/install-xemu-drive.sh says why this is not.
RUN --mount=type=bind,from=ctx,source=/,target=/ctx \
    --mount=type=tmpfs,dst=/tmp \
    /ctx/install-xemu-drive.sh

RUN --mount=type=bind,from=ctx,source=/,target=/ctx \
    --mount=type=tmpfs,dst=/tmp \
    /ctx/install-frontend.sh system

RUN --mount=type=bind,from=ctx,source=/,target=/ctx \
    --mount=type=tmpfs,dst=/tmp \
    /ctx/install-frontend.sh frontend

# THE BOOT SPLASH (#108): the initramfs rebuilt with the CabinetOS watermark
# build.sh put in place, 250 MB. os-release is branded first, WITHOUT the
# version, so the initramfs's copy names CabinetOS and is the same in every
# image (#511: with the version in it, every update downloaded this layer).
# FORK (handheld): brand-os-release.sh is run with bash, because the file lost its
# executable bit when it was copied in by hand (exit 126, Permission denied).
RUN --mount=type=bind,from=ctx,source=/,target=/ctx \
    --mount=type=tmpfs,dst=/tmp \
    bash /ctx/brand-os-release.sh && \
    /ctx/boot-splash.sh

# EVERY FILE A LABEL A FEDORA 44 CONSOLE KNOWS, so a console still on an old
# updater can put this image in. After every file is in place; the script
# says why. Its layer changes only when its rules do.
RUN --mount=type=bind,from=ctx,source=/,target=/ctx \
    --mount=type=tmpfs,dst=/tmp \
    /ctx/labels-old-consoles-know.sh

# THE VERSION, IN A LAYER OF ITS OWN, LAST but for the lint. It changes with
# every image, so anywhere earlier it would drag a layer that did not change
# into every update. Here it is two small files. The console reads it after
# booting to tell whether an update applied; docs/SETTINGS.md, System. The
# number comes from ci/next-version.sh through the Justfile. os-release takes
# the version here for the same reason (#137): its PRETTY_NAME carries it.
ARG CABINETOS_VERSION=dev
RUN --mount=type=bind,from=ctx,source=/,target=/ctx \
    printf '%s\n' "${CABINETOS_VERSION}" > /usr/share/cabinetos/version && \
    bash /ctx/brand-os-release.sh "${CABINETOS_VERSION}"

# ---------------------------------------------------------------------------
# Lint
# ---------------------------------------------------------------------------
#
# Verifies the image is a structurally valid bootc image. This catches a class
# of mistakes (broken /usr layout, missing kernel, bad symlinks) that would
# otherwise only show up when the disk image fails to boot.
RUN bootc container lint
