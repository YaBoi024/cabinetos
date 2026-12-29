// A ZArchive (Exzap/ZArchive) read a few bytes at a time, never whole: a Wii
// U game's `.wua` and an Xbox 360 game's `.zar`. A footer at the end names
// its file tree and name table; the files are zstd-compressed in 64 KiB
// blocks. Moved out of wiiu.cpp when the Xbox 360's came to be read too
// (#890).

#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace cab {

// `bytes` of a file from `offset`, all of them, or empty on any failure. Off
// the disk, or off RomM by HTTP ranges (romm_codes.cpp).
using ReadFn = std::function<std::vector<uint8_t>(uint64_t offset, size_t bytes)>;

class ZArchive {
public:
    // The archive of `size` bytes, its table of contents read; false when it
    // is not one or cannot be read. `read` is kept, for the calls below.
    bool open(uint64_t size, const ReadFn& read);

    // The top folder, and what is in a folder: its entries' numbers. An entry
    // that is not there is -1.
    static constexpr long kRoot = 0;
    std::vector<long> children(long folder) const;
    // An entry's name in lower case: the archive finds them in any case.
    std::string name(long entry) const;
    // The entry of `folder` called `want` (lower case).
    long child(long folder, const std::string& want) const;

    // A file's size; 0 for a folder.
    uint64_t sizeOf(long file) const;
    // `bytes` of a file from `offset`, unpacked: only the blocks they are in
    // are read. Empty on any failure.
    std::vector<uint8_t> bytesOf(long file, uint64_t offset, size_t bytes) const;

private:
    struct Entry {
        uint32_t nameAndType;   // the top bit set for a file; the rest the name's offset
        uint32_t a, b, c;       // a file: offset low, size low, both highs; a folder: first, count
        bool isFile() const { return (nameAndType & 0x80000000u) != 0; }
    };
    const Entry* at(long entry) const;

    ReadFn read_;
    std::vector<uint8_t> names_;
    std::vector<Entry> entries_;
    uint64_t dataOff_ = 0, dataLen_ = 0, recOff_ = 0, recLen_ = 0;
};

}  // namespace cab
