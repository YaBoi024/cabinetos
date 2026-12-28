#include "x360avatar.h"

#include <algorithm>
#include <cstddef>
#include <utility>

namespace cab::x360avatar {
namespace {

constexpr uint32_t kMagic = 0x58444246;   // "XDBF"
constexpr uint32_t kVersion = 0x10000;
constexpr size_t kHeader = 24, kEntry = 18, kFree = 8;
// The tables grow by this many, as Edge's do (gpd_info.h, base_entry_count).
constexpr uint32_t kTableStep = 512;
constexpr uint16_t kSettings = 3;         // the section settings are in
constexpr uint32_t kAvatar = 0x63E80044;
constexpr size_t kSettingHeader = 24, kAvatarBytes = 1000;
constexpr uint8_t kBinary = 6;            // the setting's type: bytes after its header

uint64_t be(const uint8_t* p, int n) {
    uint64_t v = 0;
    for (int i = 0; i < n; ++i) v = v << 8 | p[i];
    return v;
}
uint32_t be32(const uint8_t* p) { return static_cast<uint32_t>(be(p, 4)); }
void putBe(std::vector<uint8_t>* out, uint64_t v, int n) {
    for (int i = n - 1; i >= 0; --i) out->push_back(static_cast<uint8_t>(v >> (8 * i)));
}

struct Entry {
    uint16_t section = 0;
    uint64_t id = 0;
    std::vector<uint8_t> data;
    bool avatar() const { return section == kSettings && id == kAvatar; }
};
struct File {
    uint32_t entryTable = kTableStep, freeTable = kTableStep;
    std::vector<Entry> entries;
};

// The whole file, or false: every entry has to lie inside it.
bool parse(const std::vector<uint8_t>& gpd, File* out) {
    if (gpd.size() < kHeader || be32(gpd.data()) != kMagic) return false;
    File f;
    f.entryTable = be32(gpd.data() + 8);
    f.freeTable = be32(gpd.data() + 16);
    const uint32_t used = be32(gpd.data() + 12);
    const uint64_t data = kHeader + uint64_t{f.entryTable} * kEntry + uint64_t{f.freeTable} * kFree;
    if (used > f.entryTable || f.freeTable == 0 || data > gpd.size()) return false;
    for (uint32_t i = 0; i < used; ++i) {
        const uint8_t* p = gpd.data() + kHeader + i * kEntry;
        const uint64_t from = data + be32(p + 10), size = be32(p + 14);
        if (from + size > gpd.size()) return false;
        Entry e;
        e.section = static_cast<uint16_t>(be(p, 2));
        e.id = be(p + 2, 8);
        e.data.assign(gpd.begin() + static_cast<ptrdiff_t>(from),
                      gpd.begin() + static_cast<ptrdiff_t>(from + size));
        f.entries.push_back(std::move(e));
    }
    *out = std::move(f);
    return true;
}

// Written with nothing free but the end, in the order Edge writes entries.
std::vector<uint8_t> write(File f) {
    std::stable_sort(f.entries.begin(), f.entries.end(), [](const Entry& a, const Entry& b) {
        return a.section != b.section ? a.section < b.section : a.id < b.id;
    });
    const uint32_t used = static_cast<uint32_t>(f.entries.size());
    while (f.entryTable < used) f.entryTable += kTableStep;
    std::vector<uint8_t> out;
    for (const uint32_t v : {kMagic, kVersion, f.entryTable, used, f.freeTable, uint32_t{1}})
        putBe(&out, v, 4);
    uint32_t at = 0;
    for (const Entry& e : f.entries) {
        putBe(&out, e.section, 2);
        putBe(&out, e.id, 8);
        putBe(&out, at, 4);
        putBe(&out, e.data.size(), 4);
        at += static_cast<uint32_t>(e.data.size());
    }
    out.resize(kHeader + size_t{f.entryTable} * kEntry);
    putBe(&out, at, 4);
    putBe(&out, 0xFFFFFFFF, 4);
    out.resize(kHeader + size_t{f.entryTable} * kEntry + size_t{f.freeTable} * kFree);
    for (const Entry& e : f.entries) out.insert(out.end(), e.data.begin(), e.data.end());
    return out;
}

bool isAvatar(const std::vector<uint8_t>& s) {
    return s.size() == kSettingHeader + kAvatarBytes && be32(s.data()) == kAvatar &&
           s[8] == kBinary && be32(s.data() + 16) == kAvatarBytes &&
           std::any_of(s.begin() + kSettingHeader, s.end(), [](uint8_t b) { return b != 0; });
}

}  // namespace

std::string gpdPath(const std::string& contentRoot, const std::string& xuid) {
    return contentRoot + "/" + xuid + "/FFFE07D1/00010000/" + xuid + "/FFFE07D1.gpd";
}

std::vector<uint8_t> read(const std::vector<uint8_t>& gpd) {
    File f;
    if (!parse(gpd, &f)) return {};
    for (Entry& e : f.entries)
        if (e.avatar() && isAvatar(e.data)) return std::move(e.data);
    return {};
}

bool put(const std::vector<uint8_t>& gpd, const std::vector<uint8_t>& avatar,
         std::vector<uint8_t>* out) {
    File f;
    if (!isAvatar(avatar) || (!gpd.empty() && !parse(gpd, &f))) return false;
    const auto at = std::find_if(f.entries.begin(), f.entries.end(),
                                 [](const Entry& e) { return e.avatar(); });
    if (at != f.entries.end()) {
        at->data = avatar;
    } else {
        f.entries.push_back({kSettings, kAvatar, avatar});
    }
    *out = write(std::move(f));
    return true;
}

}  // namespace cab::x360avatar
