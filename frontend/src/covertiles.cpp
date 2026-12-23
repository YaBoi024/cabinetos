#include "covertiles.h"

#include <SDL3/SDL_timer.h>

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "covercache.h"
#include "imagecodec.h"
#include "romm.h"

namespace covertiles {
namespace {

// Good enough that a tile shows no blocks on a 4K panel; about 60 KB a cover.
constexpr int kQuality = 90;

bool isTile(const std::string& key) {
    return !romm::coverOfSize(key, romm::CoverSize::Tile, romm::CoverSize::Tile).empty();
}

// A cover's bytes, from the drive if any part of the console kept them, else
// from the server. Not saved here: the large cover is the game page's to keep.
std::vector<uint8_t> bytesOf(const std::string& path, const Fetch& fetch) {
    std::vector<uint8_t> b = covercache::read(path);
    if (b.empty() && fetch) b = fetch(path);
    return b;
}

// Made from the large cover, shrunk into kTileWidth x kTileHeight with its
// shape kept, never enlarged. The small cover when the large one will not do
// (#376's rule, image.cpp), as it is.
std::vector<uint8_t> make(const std::string& tile, const Fetch& fetch) {
    std::vector<uint8_t> rgba;
    int w = 0, h = 0;
    const std::string big = romm::coverOfSize(tile, romm::CoverSize::Tile, romm::CoverSize::Big);
    std::vector<uint8_t> in = bytesOf(big, fetch);
    if (in.empty() || !ui::decodeImage(in, rgba, w, h) || w <= 0 || h <= 0) {
        std::vector<uint8_t> small = bytesOf(
            romm::coverOfSize(tile, romm::CoverSize::Tile, romm::CoverSize::Small), fetch);
        if (small.empty()) return {};
        covercache::write(tile, small);
        return small;
    }
    const float scale = std::min({1.0f, static_cast<float>(kTileWidth) / static_cast<float>(w),
                                  static_cast<float>(kTileHeight) / static_cast<float>(h)});
    unsigned uw = static_cast<unsigned>(w), uh = static_cast<unsigned>(h);
    if (scale < 1.0f)
        ui::resizeRGBA(rgba, uw, uh,
                       std::max(1u, static_cast<unsigned>(std::lround(static_cast<float>(w) * scale))),
                       std::max(1u, static_cast<unsigned>(std::lround(static_cast<float>(h) * scale))));
    std::vector<uint8_t> out;
    if (!ui::encodeJPEG(rgba, uw, uh, kQuality, out)) return {};
    covercache::write(tile, out);
    return out;
}

}  // namespace

std::string tileFor(const std::string& small, const std::string& large) {
    std::string t = romm::coverOfSize(large, romm::CoverSize::Big, romm::CoverSize::Tile);
    if (!t.empty()) return t;
    return small.empty() ? large : small;
}

bool owns(const std::string& key) { return isTile(key); }

std::vector<uint8_t> load(const std::string& key, const Fetch& fetch) {
    if (!isTile(key)) return {};
    std::vector<uint8_t> have = covercache::read(key);
    if (!have.empty()) return have;
    return make(key, fetch);
}

// --- Fetched ahead -----------------------------------------------------------

Ahead::~Ahead() { stop(); }

void Ahead::start(Fetch fetch) {
    if (worker_.joinable()) return;
    fetch_ = std::move(fetch);
    stopping_ = false;
    worker_ = std::thread([this] { run(); });
}

void Ahead::stop() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        stopping_ = true;
    }
    cv_.notify_all();
    if (worker_.joinable()) worker_.join();
}

void Ahead::offer(std::vector<std::string> keys) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        keys_ = std::move(keys);
        next_ = 0;
        count_.left = static_cast<int>(keys_.size());
    }
    cv_.notify_all();
}

void Ahead::hold(bool held) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (held_ == held) return;
        held_ = held;
    }
    if (!held) cv_.notify_all();
}

Ahead::Count Ahead::count() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return count_;
}

void Ahead::run() {
    int failedInARow = 0;
    Uint64 passStart = 0;
    int64_t passBytes = 0;
    for (;;) {
        std::string key;
        std::vector<std::string> fresh;
        {
            std::unique_lock<std::mutex> lock(mutex_);
            cv_.wait(lock, [this] { return stopping_ || (!held_ && next_ < keys_.size()); });
            if (stopping_) return;
            if (next_ == 0) {
                passStart = SDL_GetTicks();
                passBytes = 0;
                fresh = keys_;
            }
            key = keys_[next_++];
            count_.left = static_cast<int>(keys_.size() - next_);
        }
        // A PASS FIRST MARKS WHAT IT ALREADY HAS, up to its share, before it
        // fetches anything: what it has not reached yet is the oldest on the
        // drive (marked at the last start), and without this each cover it
        // made pushed out one it was about to reach (measured 2026-12-06: 72
        // of 157 fetched again after a long scroll).
        if (!fresh.empty()) {
            covercache::keepNoneAhead();
            int64_t kept = 0;
            for (const std::string& k : fresh) {
                if (kept >= covercache::budget() / 4 * 3) break;
                if (!isTile(k)) continue;
                const int64_t size = covercache::touch(k);
                if (size > 0) covercache::keepAhead(k);
                kept += size;
            }
        }
        bool had = false, made = false;
        if (isTile(key)) {
            int64_t size = covercache::touch(key);   // again: the scan may have stopped short
            had = size > 0;
            if (!had) {
                size = static_cast<int64_t>(make(key, fetch_).size());
                made = size > 0;
            }
            passBytes += size;
            if (size > 0) covercache::keepAhead(key);
        }
        std::lock_guard<std::mutex> lock(mutex_);
        if (had) {
            ++count_.had;
        } else if (made) {
            ++count_.made;
            failedInARow = 0;
        } else {
            ++count_.failed;
            // THE SERVER GONE: every one after would wait out a timeout.
            // The pass stops until the library offers the list again.
            if (++failedInARow >= 20) {
                std::fprintf(stderr, "[covers] ahead: 20 failed in a row; stopped\n");
                next_ = keys_.size();
                count_.left = 0;
                failedInARow = 0;
            }
        }
        // ITS SHARE OF THE DRIVE (covercache.h): the rest is for the game
        // pages' large covers and what a scroll fetches. Touched as it goes,
        // what it keeps is the last the size limit takes, so a library too
        // large for the share has the first that many kept, the shelves
        // first, and is never fetched and thrown away and fetched again.
        if (next_ < keys_.size() && passBytes >= covercache::budget() / 4 * 3) {
            std::fprintf(stderr, "[covers] ahead: stopped at its share of the drive, %.0f MB, "
                         "%zu of %zu games\n", static_cast<double>(passBytes) / 1048576.0,
                         next_, keys_.size());
            next_ = keys_.size();
            count_.left = 0;
        }
        if (next_ == keys_.size() && !keys_.empty())
            std::fprintf(stderr, "[covers] ahead: %d made, %d already here, %d failed, in %.1f s\n",
                         count_.made, count_.had, count_.failed,
                         static_cast<double>(SDL_GetTicks() - passStart) / 1000.0);
    }
}

}  // namespace covertiles
