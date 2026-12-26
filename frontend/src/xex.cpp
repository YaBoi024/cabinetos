// An Xbox 360 game's own header (xex.h). The readers were
// standalone_xenia.cpp's until the Kinect mark came to be read off RomM too.

#include "xex.h"

#include "codecache.h"

#include <sys/stat.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <memory>

namespace cab::xex {
namespace {

CodeCache gKinect("xbox360-kinect.txt");

// THE MARK (system flags, header key 0x30100): 0x40 a Kinect is required;
// 0x80, one is supported, which nothing here goes by.
constexpr uint32_t kKinectRequired = 0x40;
constexpr uint32_t kAvatarEditor = 0x584D07D1, kKinectId = 0x584D07D7;

// A XEX's header, read in one piece: its list of fields and most of what they
// point at are in the first few KB, and every read off RomM is a request.
constexpr size_t kWindow = 4096;

uint32_t be32(const uint8_t* p) {
    return uint32_t{p[0]} << 24 | uint32_t{p[1]} << 16 | uint32_t{p[2]} << 8 | p[3];
}
uint32_t le32(const uint8_t* p) {
    return uint32_t{p[3]} << 24 | uint32_t{p[2]} << 16 | uint32_t{p[1]} << 8 | p[0];
}

// `n` bytes at `at`, or empty: nothing is asked for past the end.
std::vector<uint8_t> bytes(uint64_t size, const ReadFn& read, uint64_t at, size_t n) {
    if (n == 0 || at > size || n > size - at) return {};
    std::vector<uint8_t> b = read(at, n);
    if (b.size() != n) b.clear();
    return b;
}

// A disc image's default.xex (XDVDFS, at any of the partition offsets the
// disc formats use, the ones Sigil's xdvdfs.c names: XGD2 at 0xFD90000,
// XGD3 at 0x2080000, XGD1 at 0x18300000).
bool discHeader(uint64_t size, const ReadFn& read, Header* out) {
    for (const uint64_t base : {uint64_t{0}, uint64_t{0xFD90000}, uint64_t{0x2080000},
                                uint64_t{0x18300000}}) {
        const std::vector<uint8_t> d = bytes(size, read, base + 0x10000, 0x20);
        if (d.empty() || std::memcmp(d.data(), "MICROSOFT*XBOX*MEDIA", 20) != 0) continue;
        const uint64_t rootAt = base + uint64_t{le32(&d[0x14])} * 2048;
        const uint32_t rootSize = std::min<uint32_t>(le32(&d[0x18]), 1 << 20);
        const std::vector<uint8_t> dir = bytes(size, read, rootAt, rootSize);
        if (dir.empty()) return false;
        std::vector<uint32_t> todo = {0};
        for (size_t n = 0; !todo.empty() && n < 4096; ++n) {
            const uint32_t at = todo.back();
            todo.pop_back();
            if (at + 14 > dir.size() || (dir[at] == 0xFF && dir[at + 1] == 0xFF)) continue;
            const uint32_t left = (dir[at] | dir[at + 1] << 8) * 4u;
            const uint32_t right = (dir[at + 2] | dir[at + 3] << 8) * 4u;
            const size_t len = dir[at + 13];
            if (at + 14 + len > dir.size()) continue;
            std::string name(reinterpret_cast<const char*>(&dir[at + 14]), len);
            for (char& c : name) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            if (name == "default.xex")
                return headerAt(size, read, base + uint64_t{le32(&dir[at + 4])} * 2048, out);
            if (left) todo.push_back(left);
            if (right) todo.push_back(right);
        }
    }
    return false;
}

// A PACKAGE'S FILES (STFS): 4 KiB blocks after its header, with a hash table
// before every 0xAA of them, and one more a level up for every 0xAA tables;
// two of each in a package that can be written to. Its file table is a few
// blocks of 64-byte entries. A file's blocks follow one another in every
// package that was downloaded, which are the ones read here.
class Stfs {
public:
    Stfs(uint64_t size, const ReadFn& read, const std::vector<uint8_t>& head)
        : size_(size), read_(read) {
        start_ = (uint64_t{be32(&head[0x340])} + 0xFFF) & ~uint64_t{0xFFF};
        tables_ = head[0x37B] & 1 ? 1 : 2;
        blocks_ = std::min<uint32_t>(head[0x37C] | head[0x37D] << 8, 16);
        first_ = head[0x37E] | head[0x37F] << 8 | head[0x380] << 16;
        files_ = be32(&head[0x3A9]) == 0;
    }
    // The header of the program whose name ends in `ending`; `whole`, whose
    // name is that, in the package's own folder.
    bool program(const std::string& ending, bool whole, Header* out) const {
        for (uint32_t b = 0; files_ && b < blocks_; ++b) {
            const std::vector<uint8_t> t = bytes(size_, read_, at(first_ + b), kBlock);
            if (t.empty()) return false;
            for (size_t e = 0; e < t.size(); e += 0x40) {
                const size_t len = t[e + 0x28] & 0x3F;
                if (len == 0) return false;
                std::string name(reinterpret_cast<const char*>(&t[e]), len);
                for (char& c : name)
                    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                if (name.size() < ending.size() ||
                    name.compare(name.size() - ending.size(), ending.size(), ending) != 0)
                    continue;
                const bool top = t[e + 0x32] == 0xFF && t[e + 0x33] == 0xFF;
                if (whole && (name != ending || !top)) continue;
                const uint32_t block = t[e + 0x2F] | t[e + 0x30] << 8 | t[e + 0x31] << 16;
                return headerAt(be32(&t[e + 0x34]),
                                [&](uint64_t from, size_t n) { return part(block, from, n); }, 0,
                                out);
            }
        }
        return false;
    }

private:
    static constexpr uint64_t kBlock = 4096;
    uint64_t at(uint32_t n) const {
        uint64_t o = n + (uint64_t{n} / 0xAA + 1) * tables_;
        if (n >= 0xAA) o += (uint64_t{n} / 0x70E4 + 1) * tables_;
        if (n >= 0x70E4) o += (uint64_t{n} / 0x4AF768 + 1) * tables_;
        return start_ + o * kBlock;
    }
    // `n` bytes at `from` in the file that begins at block `block`.
    std::vector<uint8_t> part(uint32_t block, uint64_t from, size_t n) const {
        std::vector<uint8_t> out;
        while (out.size() < n) {
            const uint64_t in = from + out.size();
            const size_t some = static_cast<size_t>(
                std::min<uint64_t>(n - out.size(), kBlock - in % kBlock));
            const std::vector<uint8_t> b =
                bytes(size_, read_, at(block + static_cast<uint32_t>(in / kBlock)) + in % kBlock, some);
            if (b.empty()) return {};
            out.insert(out.end(), b.begin(), b.end());
        }
        return out;
    }
    uint64_t size_;
    ReadFn read_;
    uint64_t start_ = 0;
    uint32_t tables_ = 1, blocks_ = 0, first_ = 0;
    bool files_ = false;
};

// A package's header; empty when the file is not one.
std::vector<uint8_t> packageHead(uint64_t size, const ReadFn& read) {
    std::vector<uint8_t> h = bytes(size, read, 0, 0x400);
    if (h.empty() || (std::memcmp(h.data(), "CON ", 4) != 0 && std::memcmp(h.data(), "LIVE", 4) != 0 &&
                      std::memcmp(h.data(), "PIRS", 4) != 0))
        h.clear();
    return h;
}

}  // namespace

bool openFile(const std::string& path, uint64_t* size, ReadFn* read) {
    struct stat st;
    if (::stat(path.c_str(), &st) != 0 || !S_ISREG(st.st_mode)) return false;
    auto in = std::make_shared<std::ifstream>(path, std::ios::binary);
    if (!*in) return false;
    *size = static_cast<uint64_t>(st.st_size);
    *read = [in](uint64_t at, size_t n) {
        std::vector<uint8_t> b(n);
        in->clear();
        in->seekg(static_cast<std::streamoff>(at));
        if (!in->read(reinterpret_cast<char*>(b.data()), static_cast<std::streamsize>(n))) b.clear();
        return b;
    };
    return true;
}

bool headerAt(uint64_t size, const ReadFn& read, uint64_t at, Header* out) {
    if (at >= size) return false;
    const std::vector<uint8_t> head =
        bytes(size, read, at, static_cast<size_t>(std::min<uint64_t>(kWindow, size - at)));
    if (head.size() < 0x18 || std::memcmp(head.data(), "XEX2", 4) != 0) return false;
    // `n` bytes of the header from `from`: out of what is here, else read.
    auto field = [&](uint64_t from, size_t n) {
        if (from + n <= head.size())
            return std::vector<uint8_t>(head.begin() + static_cast<std::ptrdiff_t>(from),
                                        head.begin() + static_cast<std::ptrdiff_t>(from + n));
        return bytes(size, read, at + from, n);
    };
    const uint32_t count = std::min<uint32_t>(be32(&head[0x14]), 128);
    bool found = false;
    for (uint32_t i = 0; i < count; ++i) {
        const std::vector<uint8_t> kv = field(0x18 + 8 * uint64_t{i}, 8);
        if (kv.empty()) return false;
        const uint32_t key = be32(&kv[0]), value = be32(&kv[4]);
        if (key == 0x40006) {
            const std::vector<uint8_t> v = field(value, 16);
            if (v.empty()) continue;
            out->media = be32(&v[0]);
            out->title = be32(&v[12]);
            found = true;
        } else if (key == 0x5FF) {
            const std::vector<uint8_t> v = field(value, 12);
            if (v.empty()) continue;
            out->to = be32(&v[4]);
            out->from = be32(&v[8]);
            found = true;
        } else if (key == 0x30100) {
            out->system = value;   // the flags themselves, not where they are
        }
    }
    return found;
}

bool package(uint64_t size, const ReadFn& read, Package* out) {
    const std::vector<uint8_t> head = packageHead(size, read);
    if (head.empty()) return false;
    out->kind = be32(&head[0x344]);
    out->ids.media = be32(&head[0x354]);
    out->ids.title = be32(&head[0x360]);
    if (out->kind != 0xB0000) return true;
    // Some patches carry no execution info (Gears of War 2's): the package
    // header's title and media stand in for it.
    Header patch = out->ids;
    if (!Stfs(size, read, head).program(".xexp", false, &patch)) return false;
    out->ids = patch;
    return true;
}

bool gameHeader(uint64_t size, const ReadFn& read, Header* out) {
    if (headerAt(size, read, 0, out)) return true;
    if (const std::vector<uint8_t> head = packageHead(size, read); !head.empty())
        return Stfs(size, read, head).program("default.xex", true, out);
    ZArchive zar;
    if (zar.open(size, read)) {
        const long xex = zar.child(ZArchive::kRoot, "default.xex");
        return headerAt(zar.sizeOf(xex),
                        [&](uint64_t at, size_t n) { return zar.bytesOf(xex, at, n); }, 0, out);
    }
    return discHeader(size, read, out);
}

bool needsKinect(const Header& h) {
    return (h.system & kKinectRequired) != 0 || h.title == kAvatarEditor || h.title == kKinectId;
}

std::string kinectTitle(const Header& h) { return needsKinect(h) ? hex8(h.title) : std::string(); }

std::string rememberedKinectTitle(int romId, bool* known) {
    return gKinect.remembered(romId, known);
}

void rememberKinectTitle(int romId, const std::string& title) { gKinect.remember(romId, title); }

std::string hex8(uint32_t v) {
    char b[9];
    std::snprintf(b, sizeof b, "%08X", v);
    return b;
}

}  // namespace cab::xex
