// The cover a tile draws: RomM's large cover shrunk once to the size a tile
// shows it at, kept on the drive under a name of its own, and fetched ahead in
// the background so a fast scroll reads it from the drive.
//
// WHY. Home's shelves, a grid and Search drew RomM's small cover, 162x216,
// stretched about three times on a 4K television: soft, and MMagTech's word
// for it was "sloppy". The large one, 810x1080, is sharp, but drawn as it is
// it costs 25 times the memory of a small one, so a fast scroll loads, throws
// away and loads again. Shrunk to kTileWidth x kTileHeight it is as sharp as
// a tile can show, at under half the large one's memory and a few dozen KB on
// the drive.
//
// THE NAME. A tile's key is the large cover's server path with `/cover/big.`
// made `/cover/tile.`, so it is filed beside the game's other covers by the
// cover cache (covercache.h): versioned by RomM's timestamp, swept with its
// platform, forgotten with its game, evicted with the rest. The game's page
// and the room behind it still draw the large cover under its own key.
//
// NO STAND-IN. The small cover drawn from the drive while a sharp one was
// fetched was tried and measured on the A9 (2026-12-06): blank tiles 41.0%
// of a fast scroll with it, 41.2% without, and 27 covers seen going from soft
// to sharp in six seconds, which reads as a fault.

#pragma once

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace covertiles {

// The largest a tile is ever drawn, in pixels on a 4K television: a shelf's
// or Search's focused cover, 240 points widened by focus to 264, at 2 pixels
// a point (design.h). A grid's is smaller. 3:4.
inline constexpr unsigned kTileWidth = 528;
inline constexpr unsigned kTileHeight = 704;

// The server's bytes for a path, or empty when they did not come (the server
// away, or an error). Called on worker threads.
using Fetch = std::function<std::vector<uint8_t>(const std::string& path)>;

// The key a tile draws for a card's two covers: the shrunk large cover when
// the large one is a RomM cover, else the small one as it is (the stand-in
// library's files, a cover with no large one).
std::string tileFor(const std::string& small, const std::string& large);

// Whether a key is a tile's.
bool owns(const std::string& key);
// A tile's bytes: from the drive, or made from the large cover (from the
// drive if the game's page kept it, else fetched), shrunk, saved and
// returned. Safe on the image cache's workers.
std::vector<uint8_t> load(const std::string& key, const Fetch& fetch);

// --- Fetched ahead -----------------------------------------------------------
//
// One worker that makes every tile the library will draw, one at a time, so
// a scroll later finds them on the drive. It skips a tile already there with
// one stat, marking it used. It stops at three quarters of the cover cache's
// budget (covercache.h), so a library larger than that keeps the first ones
// offered and fetches the rest as they are scrolled to. It is HELD while a
// game is on, and while covers on the screen are waiting, so it never takes
// the network or a core from either.
class Ahead {
public:
    ~Ahead();
    void start(Fetch fetch);
    void stop();
    // The tiles to make, in order (the shelves first). Replaces what was
    // offered before; those already made are skipped in passing.
    void offer(std::vector<std::string> keys);
    void hold(bool held);

    struct Count {
        int made = 0, had = 0, failed = 0, left = 0;
    };
    Count count() const;

private:
    void run();

    Fetch fetch_;
    std::thread worker_;
    mutable std::mutex mutex_;
    std::condition_variable cv_;
    std::vector<std::string> keys_;
    size_t next_ = 0;
    bool held_ = false;
    bool stopping_ = false;
    Count count_;
};

}  // namespace covertiles
