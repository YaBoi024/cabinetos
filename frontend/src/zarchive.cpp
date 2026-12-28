// A ZArchive read a few bytes at a time (zarchive.h).

#include "zarchive.h"

#include "romfile.h"

#include <algorithm>
#include <cctype>

namespace cab {
namespace {

uint64_t be(const uint8_t* p, int n) {
    uint64_t v = 0;
    for (int i = 0; i < n; ++i) v = (v << 8) | p[i];
    return v;
}

// ZArchive's layout (zarchivecommon.h at Exzap/ZArchive): everything big-endian.
constexpr size_t kFooterSize = 144;   // six (offset, size) pairs, a hash, size, version, magic
constexpr uint32_t kMagic = 0x169f52d6;
constexpr uint32_t kVersion1 = 0x61bf3a01;
constexpr uint64_t kBlock = 64 * 1024;
constexpr size_t kRecordSize = 40;    // a 64-bit base offset and sixteen 16-bit sizes
constexpr size_t kEntrySize = 16;
// The table of contents is small (Hyrule Warriors, 1,580 files across three
// titles: 377 KB); anything far bigger is not one.
constexpr uint64_t kMaxTable = 16 * 1024 * 1024;

}  // namespace

bool ZArchive::open(uint64_t size, const ReadFn& read) {
    read_ = read;
    names_.clear();
    entries_.clear();
    if (size <= kFooterSize) return false;
    const std::vector<uint8_t> f = read(size - kFooterSize, kFooterSize);
    if (f.size() != kFooterSize) return false;
    if (be(&f[140], 4) != kMagic || be(&f[136], 4) != kVersion1 || be(&f[128], 8) != size)
        return false;
    auto section = [&](int i, uint64_t* off, uint64_t* len) {
        *off = be(&f[i * 16], 8);
        *len = be(&f[i * 16 + 8], 8);
        return *off <= size && *len <= size - *off;
    };
    uint64_t namesOff, namesLen, treeOff, treeLen;
    if (!section(0, &dataOff_, &dataLen_) || !section(1, &recOff_, &recLen_) ||
        !section(2, &namesOff, &namesLen) || !section(3, &treeOff, &treeLen) ||
        namesLen > kMaxTable || treeLen > kMaxTable || treeLen < kEntrySize)
        return false;
    names_ = read(namesOff, namesLen);
    const std::vector<uint8_t> tree = read(treeOff, treeLen);
    if (names_.size() != namesLen || tree.size() != treeLen) return false;
    entries_.resize(treeLen / kEntrySize);
    for (size_t i = 0; i < entries_.size(); ++i) {
        const uint8_t* p = &tree[i * kEntrySize];
        entries_[i] = {static_cast<uint32_t>(be(p, 4)), static_cast<uint32_t>(be(p + 4, 4)),
                       static_cast<uint32_t>(be(p + 8, 4)), static_cast<uint32_t>(be(p + 12, 4))};
    }
    return true;
}

const ZArchive::Entry* ZArchive::at(long entry) const {
    if (entry < 0 || static_cast<size_t>(entry) >= entries_.size()) return nullptr;
    return &entries_[static_cast<size_t>(entry)];
}

std::vector<long> ZArchive::children(long folder) const {
    std::vector<long> out;
    const Entry* d = at(folder);
    if (!d || d->isFile()) return out;
    const uint64_t end = std::min<uint64_t>(uint64_t{d->a} + d->b, entries_.size());
    for (uint64_t k = d->a; k < end; ++k) out.push_back(static_cast<long>(k));
    return out;
}

std::string ZArchive::name(long entry) const {
    const Entry* e = at(entry);
    if (!e) return {};
    const uint32_t off = e->nameAndType & 0x7FFFFFFF;
    if (off == 0x7FFFFFFF || off >= names_.size()) return {};
    size_t len = names_[off] & 0x7F;
    size_t from = off + 1;
    if (names_[off] & 0x80) {
        if (from >= names_.size()) return {};
        len |= static_cast<size_t>(names_[from]) << 7;
        ++from;
    }
    if (from + len > names_.size()) return {};
    std::string s(reinterpret_cast<const char*>(names_.data() + from), len);
    for (char& ch : s) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return s;
}

long ZArchive::child(long folder, const std::string& want) const {
    for (const long k : children(folder))
        if (name(k) == want) return k;
    return -1;
}

uint64_t ZArchive::sizeOf(long file) const {
    const Entry* e = at(file);
    return e && e->isFile() ? e->b | (uint64_t{e->c & 0xFFFF0000u} << 16) : 0;
}

// ITS BLOCKS. Every sixteenth block's compressed position is stored whole;
// the ones between are the sizes before them added on. A block whose size
// is the whole 64 KiB was stored as it is.
std::vector<uint8_t> ZArchive::bytesOf(long file, uint64_t offset, size_t bytes) const {
    const Entry* e = at(file);
    const uint64_t len = sizeOf(file);
    if (!e || bytes == 0 || bytes > kMaxTable || offset > len || bytes > len - offset) return {};
    const uint64_t off = (e->a | (uint64_t{e->c & 0xFFFF} << 32)) + offset;
    const uint64_t last = (off + bytes - 1) / kBlock;
    std::vector<uint8_t> plain;
    for (uint64_t blk = off / kBlock; blk <= last; ++blk) {
        if ((blk / 16 + 1) * kRecordSize > recLen_) return {};
        const std::vector<uint8_t> rec = read_(recOff_ + (blk / 16) * kRecordSize, kRecordSize);
        if (rec.size() != kRecordSize) return {};
        uint64_t pos = be(rec.data(), 8);
        for (uint64_t i = 0; i < blk % 16; ++i) pos += be(&rec[8 + i * 2], 2) + 1;
        const uint64_t csize = be(&rec[8 + (blk % 16) * 2], 2) + 1;
        if (pos > dataLen_ || csize > dataLen_ - pos) return {};
        std::vector<uint8_t> raw = read_(dataOff_ + pos, csize);
        if (raw.size() != csize) return {};
        if (csize != kBlock) raw = romfile::unzstd(raw);
        if (raw.size() != kBlock && blk != last) return {};
        plain.insert(plain.end(), raw.begin(), raw.end());
    }
    const uint64_t start = off % kBlock;
    if (start + bytes > plain.size()) return {};
    return {plain.begin() + static_cast<std::ptrdiff_t>(start),
            plain.begin() + static_cast<std::ptrdiff_t>(start + bytes)};
}

}  // namespace cab
