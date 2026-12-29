#!/usr/bin/env bash
#
# Builds shadPS4, the PlayStation 4 emulator, for Linux x86-64 at an exact
# commit: one program, ready to go into the image at /usr/lib/cabinetos/shadps4.
#
# WHY FROM SOURCE: shadPS4 publishes a Linux build, but CabinetOS carries three
# fixes it does not have yet (below, "the patches"). Decided with MMagTech
# 2026-12-28, issue #710. When shadPS4 ships all three, its own build can be
# pinned instead.
#
# HOW: SHADPS4'S OWN RECIPE at the pin (.github/workflows/build.yml): Clang,
# LTO, and every library it carries as a submodule of that commit. lld links
# it where upstream uses mold.
#
# WHAT IT ASSERTS: the source is at the pinned commit; the patches apply
# exactly; every library the program still asks the system for is in Fedora
# 45, what the image is built from. WHAT IT CANNOT: that a game runs. That is
# seen on the A9 for every move of the pin.
#
# Usage: cores/build-shadps4.sh
# Output: cores/build/shadps4/{shadps4, VERSION}

set -euo pipefail

REPO=https://github.com/shadps4-emu/shadPS4.git
# v.0.22.0, 2026-12-23: the release seven games were tried on, on the A9,
# 2026-12-28. Before moving it, read
# docs/decisions/2026-10-23-when-an-emulator-pin-moves.md.
COMMIT=f8a5e8651821263bf756f85884c9579da77d5692

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
SRC_ROOT="${CABINETOS_CORE_SRC:-$ROOT/.core-src}"
SRC="$SRC_ROOT/shadps4"
BUILD=build-cabinetos
BUILDER="${CABINETOS_SHADPS4_BUILDER:-cabinetos-shadps4-builder}"
OUT="${CABINETOS_SHADPS4_OUT:-$ROOT/cores/build/shadps4}"

# --- the container ---------------------------------------------------------
if ! podman image exists "$BUILDER"; then
    echo "building $BUILDER"
    podman build -t "$BUILDER" -f "$ROOT/cores/shadps4-builder/Containerfile" \
        "$ROOT/cores/shadps4-builder"
fi

# --- the source ------------------------------------------------------------
mkdir -p "$SRC_ROOT"
if [ ! -d "$SRC/.git" ]; then
    git clone --filter=blob:none "$REPO" "$SRC"
fi
git -C "$SRC" fetch --quiet origin "$COMMIT" 2>/dev/null || git -C "$SRC" fetch --quiet --all
git -C "$SRC" checkout --quiet --force "$COMMIT"
# Asserted, never trusted. Same rule as every core in build-core.sh.
HEAD=$(git -C "$SRC" rev-parse HEAD)
if [ "$HEAD" != "$COMMIT" ]; then
    echo "shadPS4 is at $HEAD, expected the pinned $COMMIT" >&2
    exit 1
fi
git -C "$SRC" submodule sync --quiet --recursive
git -C "$SRC" submodule update --init --recursive --force --quiet --jobs 8
echo "shadPS4 @ $COMMIT"

# --- the patches -------------------------------------------------------------
#
# A VIDEO PLAYER THAT WAITS FOR ITSELF. AvPlayerState::Start tells the game
# that playback has started while it still holds the player's lock. A game that
# answers by asking the player something then waits for a lock its own thread
# holds: Resogun crashed at its title video (A9, 2026-12-28). The lock is let
# go first; nothing after it in Start needs it.
#
# Each must match exactly once, or the build stops: a patch that matches nothing is
# a green build without the fix.
python3 - "$SRC/src/core/libraries/avplayer/avplayer_state.cpp" <<'PATCH'
import sys

path = sys.argv[1]
text = open(path, encoding="utf-8").read()
old = """        SetState(AvState::Play);
        OnPlaybackStateChanged(AvState::Play);
        return true;
"""
new = """        SetState(AvState::Play);
        lock.unlock();
        OnPlaybackStateChanged(AvState::Play);
        return true;
"""
start = text.find("bool AvPlayerState::Start() {\n    std::unique_lock lock(m_source_mutex);\n")
end = text.find("\n}\n", start)
if start < 0 or end < 0 or text.count(old) != 1 or not start < text.find(old) < end:
    raise SystemExit("the shadPS4 patch did not apply to avplayer_state.cpp; upstream's shape changed")
open(path, "w", encoding="utf-8").write(text.replace(old, new))
PATCH
echo "patched: a game may ask the video player something as playback starts"

# A WAIT THAT DOES NOT COUNT A PAUSE. A game waits for its picture with a time
# limit, and a pause longer than what is left of it used it up: Resogun took
# the late picture for a fault and closed itself at every Resume (A9,
# 2026-12-28), shadPS4's own pause no different. The time is counted in pieces
# of 10 ms, each at most its own length, so a pause costs one piece.
python3 - "$SRC/src/core/libraries/kernel/equeue.cpp" <<'PATCH'
import sys

path = sys.argv[1]
text = open(path, encoding="utf-8").read()
old = """            m_cond.wait_for(lock, std::chrono::microseconds(micros), [&] {
                count = GetTriggeredEvents(ev, num);
                return m_closing || count > 0;
            });
"""
new = """            // Counted in slices, each at most its own length, so that time spent
            // paused does not use up the timeout.
            std::chrono::microseconds left{micros};
            while (!m_closing && (count = GetTriggeredEvents(ev, num)) == 0 && left.count() > 0) {
                const auto slice = std::min<std::chrono::microseconds>(left, std::chrono::milliseconds(10));
                const auto start = std::chrono::steady_clock::now();
                m_cond.wait_for(lock, slice);
                left -= std::min(slice, std::chrono::duration_cast<std::chrono::microseconds>(
                                            std::chrono::steady_clock::now() - start));
            }
"""
if text.count(old) != 1:
    raise SystemExit("the shadPS4 patch did not apply to equeue.cpp; upstream's shape changed")
open(path, "w", encoding="utf-8").write(text.replace(old, new))
PATCH
echo "patched: a pause does not use up a game's wait"

# A LIGHTING TABLE THE GAME READS ITSELF. An Unreal Engine game draws its sky
# light into a picture 9 dots wide and 1 high, then reads it from its own
# memory. shadPS4 never puts it there, so the level is lit with whatever that
# memory held before: Matterfall washed out in white and red, or tinted, on
# some starts and not others (A9, 2026-12-28). Its own
# readback_linear_images_enabled stops at 8 wide. The cause was found by
# bahamutfan64 (https://github.com/bahamutfan64/shadPS4/issues/5), and this is
# their fix (c9166ac2), cut to what the pin still needs. Matterfall draws it 3
# to 7 times on the way into a level and never in play. Goes when shadPS4 reads
# such pictures back itself (its #5834).
python3 - "$SRC/src/video_core/texture_cache/texture_cache.cpp" <<'PATCH'
import sys

path = sys.argv[1]
text = open(path, encoding="utf-8").read()
for old, new in (
    ("""#include "video_core/amdgpu/liverpool.h"
""", """#include "video_core/amdgpu/liverpool.h"
#include "video_core/amdgpu/tiling.h"
"""),
    ("""ImageView& TextureCache::FindRenderTarget(ImageId image_id, const ImageDesc& desc) {
""", """// A small table drawn into a macro-tiled target, which the game reads from its own memory.
static bool IsSmallTable(const ImageInfo& info) {
    return info.props.is_tiled && AmdGpu::IsMacroTiled(info.array_mode) && info.size.width > 8 &&
           info.size.width <= 64 && info.size.height <= 8 && info.size.depth == 1 &&
           info.resources.layers == 1 && info.resources.levels == 1 && info.num_samples == 1 &&
           !info.props.is_block && !info.props.is_depth && info.guest_address != 0;
}

ImageView& TextureCache::FindRenderTarget(ImageId image_id, const ImageDesc& desc) {
"""),
    ("""    if (readback_linear_images && (!image.info.props.is_tiled || image.info.size.width <= 8)) {
""", """    if (IsSmallTable(image.info) ||
        (readback_linear_images && (!image.info.props.is_tiled || image.info.size.width <= 8))) {
"""),
):
    if text.count(old) != 1:
        raise SystemExit("the shadPS4 patch did not apply to texture_cache.cpp; upstream's shape changed")
    text = text.replace(old, new)
open(path, "w", encoding="utf-8").write(text)
PATCH
echo "patched: a small table the game draws reaches the game's own memory"

run_in_builder() {
    podman run --rm -v "$SRC":/src:Z -w /src \
        -e GIT_CONFIG_COUNT=1 \
        -e GIT_CONFIG_KEY_0=safe.directory \
        -e GIT_CONFIG_VALUE_0='*' \
        "$BUILDER" bash -c "$1"
}

# Upstream's options, but for two a console has no use for: Discord's presence
# and shadPS4's own updater.
CMAKE_ARGS=(
    # A clean configure every time, so nothing a previous run cached can stand
    # in for what this one says.
    --fresh
    -S . -B "$BUILD" -G Ninja
    -DCMAKE_BUILD_TYPE=Release
    -DCMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE=ON
    -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++
    -DCMAKE_EXE_LINKER_FLAGS=-fuse-ld=lld -DCMAKE_SHARED_LINKER_FLAGS=-fuse-ld=lld
    -DENABLE_DISCORD_RPC=OFF
    -DENABLE_UPDATER=OFF
)

run_in_builder "cmake $(printf '%q ' "${CMAKE_ARGS[@]}")"
run_in_builder "cmake --build $BUILD --parallel \$(nproc)"
run_in_builder "llvm-strip --strip-debug -o $BUILD/shadps4.stripped $BUILD/shadps4"

# --- what goes into the image ----------------------------------------------
rm -rf "$OUT"
mkdir -p "$OUT"
install -m 0755 "$SRC/$BUILD/shadps4.stripped" "$OUT/shadps4"
printf '%s\n' "$COMMIT" > "$OUT/VERSION"

# EVERY LIBRARY IT STILL ASKS THE SYSTEM FOR RESOLVES in Fedora 45, the image's
# base. The image's own install step checks the same against the image itself.
missing=$(podman run --rm -v "$OUT":/out:Z "$BUILDER" bash -c "ldd /out/shadps4 | grep 'not found'" || true)
if [ -n "$missing" ]; then
    echo "shadPS4 needs libraries Fedora 45 does not have:" >&2
    echo "$missing" >&2
    exit 1
fi
echo "wrote $OUT ($(du -h "$OUT/shadps4" | cut -f1))"
