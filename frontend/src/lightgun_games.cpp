// Which home games take a light gun, by what their files hold (lightgun_games.h, #575).

#include "lightgun_games.h"

#include "codecache.h"
#include "disc.h"
#include "fileio.h"
#include "romfile.h"

#include <libchdr/chd.h>
extern "C" {
#include <libchdr/cdrom.h>
}
#include <sigil.h>
#include <sys/stat.h>
#include <zlib.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <fstream>
#include <initializer_list>
#include <map>
#include <mutex>
#include <set>
#include <sstream>
#include <thread>
#include <unistd.h>

namespace lightgun {
namespace {

constexpr const char* kListEnv = "CABINETOS_LIGHT_GUN_GAMES";
constexpr const char* kListPath = "/usr/share/cabinetos/light-gun-games.txt";
// No cartridge of the four systems is larger (an SNES game's 6 MB is the
// most): a bigger file is not read whole.
constexpr int64_t kCartridgeMax = 16 << 20;
constexpr size_t kSector = 2048;
constexpr int64_t kRawFrame = 2352;

struct List {
    std::map<std::string, HomeGame> games;  // by "<slug> <kind>:<value>"
    // Each system's data track lengths, so a disc whose first track has none
    // of them is never read for its CRC.
    std::map<std::string, std::set<int64_t>> trackBytes;
    std::set<std::string> slugs;
};

// "<slug> <kind>:<value> <gun> <options> <name>" per line (tools/light-gun-games.py).
void parse(std::istream& in, List& l) {
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream words(line);
        std::string slug, key, gun, options, name;
        if (!(words >> slug >> key >> gun >> options)) continue;
        std::getline(words, name);
        name.erase(0, name.find_first_not_of(' '));
        l.games[slug + " " + key] = HomeGame{gun, options == "-" ? "" : options, name};
        l.slugs.insert(slug);
        if (key.rfind("track:", 0) == 0) l.trackBytes[slug].insert(std::atoll(key.c_str() + 6));
    }
}

const List& list() {
    static List l;
    static std::once_flag once;
    std::call_once(once, [] {
        const char* env = std::getenv(kListEnv);
        const std::string path = env && *env ? env : kListPath;
        std::ifstream in(path);
        if (!in) {
            // Said, because without it no home game gets a gun, which looks
            // like a fault in the gun rather than a missing file.
            std::fprintf(stderr, "[lightgun] no list of home light-gun games at %s; no home game gets a gun\n",
                         path.c_str());
            return;
        }
        parse(in, l);
        std::fprintf(stderr, "[lightgun] %zu fingerprints of home light-gun games in the list\n",
                     l.games.size());
    });
    return l;
}

bool cartridgeSystem(const std::string& slug) {
    return slug == "nes" || slug == "snes" || slug == "genesis" || slug == "sms";
}

bool sega(const std::string& slug) { return slug == "segacd" || slug == "saturn" || slug == "dc"; }

bool endsWith(const std::string& s, const char* suffix) {
    const size_t n = std::strlen(suffix);
    if (s.size() < n) return false;
    for (size_t i = 0; i < n; ++i)
        if (std::tolower(static_cast<unsigned char>(s[s.size() - n + i])) != suffix[i]) return false;
    return true;
}

std::string folderOf(const std::string& path) {
    const size_t slash = path.find_last_of('/');
    return slash == std::string::npos ? "." : path.substr(0, slash);
}

std::string fileOf(const std::string& path) {
    const size_t slash = path.find_last_of('/');
    return slash == std::string::npos ? path : path.substr(slash + 1);
}

int64_t sizeOf(const std::string& path) {
    struct stat st;
    return ::stat(path.c_str(), &st) == 0 && S_ISREG(st.st_mode) ? st.st_size : -1;
}

bool isFolder(const std::string& path) {
    struct stat st;
    return ::stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
}

std::string hex8(uint32_t v) {
    char out[9];
    std::snprintf(out, sizeof out, "%08x", v);
    return out;
}

// A GAME ON SEVERAL DISCS is known by its first: the first disc the console's
// .m3u names (disc.h).
std::string firstDisc(const std::string& path) {
    if (!endsWith(path, ".m3u")) return path;
    const std::vector<uint8_t> text = cab::readBytes(path);
    const std::vector<std::string> discs = disc::readList(std::string(text.begin(), text.end()));
    return discs.empty() ? path : folderOf(path) + "/" + discs.front();
}

// A ROM GZIPPED ON ITS OWN, no archive inside: zlib's gzip reader, no more
// than a cartridge's size out.
std::vector<uint8_t> gunzip(const std::vector<uint8_t>& in) {
    z_stream z{};
    if (inflateInit2(&z, 16 + MAX_WBITS) != Z_OK) return {};
    std::vector<uint8_t> out(1 << 20);
    z.next_in = const_cast<Bytef*>(in.data());
    z.avail_in = static_cast<uInt>(in.size());
    int rc = Z_OK;
    while (rc == Z_OK) {
        if (z.total_out == out.size()) {
            if (static_cast<int64_t>(out.size()) >= kCartridgeMax) break;
            out.resize(out.size() * 2);
        }
        z.next_out = out.data() + z.total_out;
        z.avail_out = static_cast<uInt>(out.size() - z.total_out);
        rc = inflate(&z, Z_NO_FLUSH);
    }
    out.resize(rc == Z_STREAM_END ? z.total_out : 0);
    inflateEnd(&z);
    return out;
}

// A CARTRIDGE'S ROM, read out of its archive when the console handed its
// emulator the archive as it was (romfile.h): the largest member, or what a
// gzip on its own holds.
std::vector<uint8_t> cartridge(const std::string& path) {
    const int64_t size = sizeOf(path);
    if (size <= 0 || size > kCartridgeMax) return {};
    std::vector<uint8_t> bytes = cab::readBytes(path);
    const romfile::Kind kind = romfile::sniff(bytes);
    if (!romfile::isContainer(kind)) return bytes;
    std::vector<romfile::Member> members;
    std::string err;
    if (!romfile::extractAll(bytes, &members, &err) || members.empty())
        return kind == romfile::Kind::Gzip ? gunzip(bytes) : std::vector<uint8_t>();
    auto largest = std::max_element(members.begin(), members.end(),
                                    [](const romfile::Member& a, const romfile::Member& b) {
                                        return a.bytes.size() < b.bytes.size();
                                    });
    if (largest == members.end() || static_cast<int64_t>(largest->bytes.size()) > kCartridgeMax) return {};
    return std::move(largest->bytes);
}

// ---- Where a disc's data is

// THE FILE A CD's FIRST TRACK IS IN, and where in it: a CHD's own track list,
// a sheet's first track (.cue, CloneCD's .ccd, cdrdao's .toc), or an image of
// one track (.bin, .img, .iso). `cooked` when its sectors are the 2048 bytes
// of their data only (an .iso, a sheet's MODE1/2048), not the raw 2352.
struct DataTrack {
    std::string file;
    bool chd = false;
    bool cooked = false;
    int64_t start = 0;   // in the file, in bytes; in a CHD, in frames
    int64_t bytes = -1;  // its length in the file; -1 to the file's end
};

int64_t msf(const std::string& t) {
    int m = 0, s = 0, f = 0;
    return std::sscanf(t.c_str(), "%d:%d:%d", &m, &s, &f) == 3 ? (int64_t(m) * 60 + s) * 75 + f : -1;
}

std::string besideSheet(const std::string& sheet, const std::string& name) {
    return name.find('/') == 0 ? name : folderOf(sheet) + "/" + name;
}

// A .CUE's FIRST TRACK, as Redump cuts it: from its INDEX 01 to the next
// track's first index in the same file, or to the file's end.
bool cueFirstTrack(const std::string& cue, DataTrack* out) {
    std::ifstream in(cue);
    std::string line, file;
    int track = 0;
    int64_t start = -1, frame = kRawFrame;
    while (std::getline(in, line)) {
        std::istringstream words(line);
        std::string word;
        words >> word;
        if (word == "FILE") {
            const size_t a = line.find('"'), b = line.rfind('"');
            const std::string named = a != std::string::npos && b > a
                                          ? line.substr(a + 1, b - a - 1)
                                          : (words >> word ? word : std::string());
            if (track) break;  // track 1's file is over
            file = named;
        } else if (word == "TRACK") {
            std::string number, mode;
            words >> number >> mode;
            if (track) {
                // The next track in the same file: track 1 ends at its first index.
                while (std::getline(in, line)) {
                    std::istringstream w(line);
                    std::string k, n, at;
                    w >> k >> n >> at;
                    if (k == "INDEX" && start >= 0) {
                        out->bytes = (msf(at) - start) * frame;
                        break;
                    }
                    if (k == "FILE" || k == "TRACK") break;
                }
                break;
            }
            track = std::atoi(number.c_str());
            if (mode == "AUDIO") return false;
            out->cooked = mode.size() > 5 && mode.compare(mode.size() - 5, 5, "/2048") == 0;
            frame = out->cooked ? static_cast<int64_t>(kSector) : kRawFrame;
        } else if (word == "INDEX" && track && start < 0) {
            std::string n, at;
            words >> n >> at;
            if (n == "01") start = msf(at);
        }
    }
    if (file.empty() || start < 0) return false;
    out->file = besideSheet(cue, file);
    out->start = start * frame;
    return true;
}

// A .CCD's IMAGE, the .img beside it, all its tracks raw: track 1 ends where
// track 2 begins, its INDEX 0 when it has a pregap, else its INDEX 1.
bool ccdFirstTrack(const std::string& ccd, DataTrack* out) {
    std::ifstream in(ccd);
    if (!in) return false;
    std::string line, section;
    int64_t next0 = -1, next1 = -1;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (!line.empty() && line[0] == '[') section = line;
        else if (section == "[TRACK 2]" && line.rfind("INDEX 0=", 0) == 0) next0 = std::atoll(line.c_str() + 8);
        else if (section == "[TRACK 2]" && line.rfind("INDEX 1=", 0) == 0) next1 = std::atoll(line.c_str() + 8);
    }
    out->file = ccd.substr(0, ccd.size() - 4) + ".img";
    const int64_t end = next0 >= 0 ? next0 : next1;
    if (end > 0) out->bytes = end * kRawFrame;
    return sizeOf(out->file) > 0;
}

// A .TOC's FIRST TRACK: its first DATAFILE or FILE, raw or not by its TRACK.
bool tocFirstTrack(const std::string& toc, DataTrack* out) {
    std::ifstream in(toc);
    std::string line;
    bool raw = true;
    while (std::getline(in, line)) {
        std::istringstream words(line);
        std::string word;
        words >> word;
        if (word == "TRACK") {
            std::string mode;
            words >> mode;
            if (mode == "AUDIO") return false;
            raw = mode.size() > 4 && mode.compare(mode.size() - 4, 4, "_RAW") == 0;
        } else if (word == "DATAFILE" || word == "FILE") {
            const size_t a = line.find('"'), b = line.rfind('"');
            if (a == std::string::npos || b <= a) return false;
            out->file = besideSheet(toc, line.substr(a + 1, b - a - 1));
            out->cooked = !raw;
            return true;
        }
    }
    return false;
}

bool syncedAt0(const std::string& path) {
    static const uint8_t kSync[12] = {0, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0};
    std::ifstream in(path, std::ios::binary);
    char head[12];
    return in.read(head, sizeof head) && std::memcmp(head, kSync, sizeof kSync) == 0;
}

bool firstData(const std::string& path, DataTrack* t) {
    if (endsWith(path, ".chd")) {
        chd_file* chd = nullptr;
        if (chd_open(path.c_str(), CHD_OPEN_READ, nullptr, &chd) != CHDERR_NONE) return false;
        char meta[256] = {};
        uint32_t len = 0, tag = 0;
        uint8_t flags = 0;
        const bool found =
            chd_get_metadata(chd, CDROM_TRACK_METADATA2_TAG, 0, meta, sizeof meta - 1, &len, &tag, &flags) ==
                CHDERR_NONE ||
            chd_get_metadata(chd, CDROM_TRACK_METADATA_TAG, 0, meta, sizeof meta - 1, &len, &tag, &flags) ==
                CHDERR_NONE;
        chd_close(chd);
        if (!found) return false;
        meta[std::min<uint32_t>(len, sizeof meta - 1)] = '\0';
        const std::string m = meta;
        auto field = [&](const char* name) {
            const size_t at = m.find(name);
            if (at == std::string::npos) return std::string();
            const size_t from = at + std::strlen(name);
            return m.substr(from, m.find(' ', from) - from);
        };
        if (field("TYPE:") == "AUDIO") return false;
        const int64_t frames = std::atoll(field("FRAMES:").c_str());
        // A pregap the CHD keeps in the track ("PGTYPE:V..."), which Redump's
        // first track never has.
        const int64_t pregap = field("PGTYPE:").rfind("V", 0) == 0 ? std::atoll(field("PREGAP:").c_str()) : 0;
        t->file = path;
        t->chd = true;
        t->start = pregap;
        t->bytes = (frames - pregap) * kRawFrame;
        return t->bytes > 0;
    }
    bool ok = true;
    if (endsWith(path, ".cue")) ok = cueFirstTrack(path, t);
    else if (endsWith(path, ".ccd")) ok = ccdFirstTrack(path, t);
    else if (endsWith(path, ".toc")) ok = tocFirstTrack(path, t);
    else {
        t->file = path;
        t->cooked = !syncedAt0(path);
    }
    if (!ok) return false;
    if (t->bytes < 0) t->bytes = sizeOf(t->file) - t->start;
    return t->bytes > 0;
}

// A stream of a disc's 2048-byte sectors from its first track (Sigil's own
// readers, which take a raw image or a cooked one alike).
sigil_io* openData(const std::string& path) {
    DataTrack t;
    if (!firstData(path, &t)) return nullptr;
    return t.chd ? sigil_io_open_chd(t.file.c_str()) : sigil_io_open_raw_cd(t.file.c_str());
}

// ---- A disc's product code

// What Sigil reads off a PlayStation's, a PS2's, a Dreamcast's or a PS3's
// disc, from the disc alone: never guessed from the file's name. Its own
// readers for a CHD, a .cue, a .gdi and a PS3 folder; any other image through
// the stream above, so a CloneCD .ccd or a raw .img reads as a .bin does.
std::string sigilCode(sigil_platform platform, const std::string& path) {
    sigil_options opts{};
    opts.struct_version = SIGIL_OPTIONS_V1;
    opts.flags = 0;
    sigil_result r{};
    r.struct_version = SIGIL_RESULT_V4;
    int rc;
    if (endsWith(path, ".chd") || endsWith(path, ".cue") || endsWith(path, ".gdi") || isFolder(path) ||
        platform == SIGIL_PLATFORM_PS3) {
        rc = sigil_extract_from_path(path.c_str(), platform, &opts, &r);
    } else {
        sigil_io* io = openData(path);
        if (!io) return {};
        rc = sigil_extract_from_io(io, fileOf(path).c_str(), platform, &opts, &r);
        sigil_io_close(io);
    }
    return rc == SIGIL_OK && r.source == SIGIL_SOURCE_BINARY ? r.title_id : std::string();
}

uint32_t le32(const uint8_t* p) { return p[0] | p[1] << 8 | p[2] << 16 | static_cast<uint32_t>(p[3]) << 24; }

}  // namespace

// A PARAM.SFO's text value for `key`: "\0PSF", its key and data tables, and
// an index of 16-byte entries.
std::string sfoValue(const std::vector<uint8_t>& sfo, const char* key) {
    if (sfo.size() < 0x14 || std::memcmp(sfo.data(), "\0PSF", 4) != 0) return {};
    const uint32_t keys = le32(&sfo[8]), data = le32(&sfo[12]), count = le32(&sfo[16]);
    for (uint32_t i = 0; i < count && 0x14 + 16 * (i + 1) <= sfo.size(); ++i) {
        const uint8_t* e = &sfo[0x14 + 16 * i];
        const uint32_t name = keys + (e[0] | e[1] << 8), len = le32(e + 4), at = data + le32(e + 12);
        if (name >= sfo.size() || std::strncmp(reinterpret_cast<const char*>(&sfo[name]), key,
                                               sfo.size() - name) != 0)
            continue;
        if (at + len > sfo.size()) return {};
        return std::string(reinterpret_cast<const char*>(&sfo[at]), strnlen(reinterpret_cast<const char*>(&sfo[at]), len));
    }
    return {};
}

namespace {

// A PLAYSTATION GAME MADE INTO AN EBOOT (.pbp): the disc's code is its
// PARAM.SFO's DISC_ID ("SLUS00164"), the first of the eight parts the
// header's offsets name.
std::string pbpCode(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    uint8_t head[0x28];
    if (!in.read(reinterpret_cast<char*>(head), sizeof head) || std::memcmp(head, "\0PBP", 4) != 0) return {};
    const uint32_t from = le32(head + 0x08), to = le32(head + 0x0C);
    if (to <= from || to - from > (1u << 20)) return {};
    std::vector<uint8_t> sfo(to - from);
    if (!in.seekg(from) || !in.read(reinterpret_cast<char*>(sfo.data()), static_cast<std::streamsize>(sfo.size())))
        return {};
    return sfoValue(sfo, "DISC_ID");
}

// A DREAMCAST DISCJUGGLER IMAGE (.cdi) keeps its tracks raw or not, at sizes
// and places only its trailer says: its IP.BIN is found by the 16 bytes it
// starts with, in the first 64 MB, and its product number is at 0x40 of it.
std::string cdiCode(const std::string& path) {
    static const char kMagic[] = "SEGA SEGAKATANA ";
    constexpr size_t kChunk = 1 << 20, kKeep = 0x60;
    std::ifstream in(path, std::ios::binary);
    std::vector<char> buf(kChunk + kKeep);
    size_t have = 0;
    for (size_t read = 0; read < (64u << 20) && in; read += kChunk) {
        in.read(buf.data() + have, kChunk);
        const size_t n = have + static_cast<size_t>(in.gcount());
        for (size_t at = 0; at + 0x50 <= n; ++at)
            if (buf[at] == 'S' && std::memcmp(&buf[at], kMagic, 16) == 0) {
                std::string code(&buf[at + 0x40], 10);
                code.erase(code.find_last_not_of(' ') + 1);
                return code;
            }
        have = std::min(kKeep, n);
        std::memmove(buf.data(), buf.data() + n - have, have);
    }
    return {};
}

// A PS3 PACKAGE'S TITLE ID, from the content ID its clear header holds at
// 0x30: "UP0001-NPUB30760_00-...", whose characters 7 to 15 are the title.
std::string packageTitle(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    char head[0x54];
    if (!in.read(head, sizeof head) || std::memcmp(head, "\x7FPKG", 4) != 0) return {};
    std::string title(head + 0x30 + 7, 9);
    for (const char c : title)
        if (!std::isalnum(static_cast<unsigned char>(c))) return {};
    return title;
}

// A PS3 game: a disc's folder or image, read by Sigil, or a package, or a
// folder of packages, the largest of which is the game.
std::string ps3Code(const std::string& path) {
    if (endsWith(path, ".pkg")) return packageTitle(path);
    if (!isFolder(path)) return sigilCode(SIGIL_PLATFORM_PS3, path);
    if (std::string code = sigilCode(SIGIL_PLATFORM_PS3, path); !code.empty()) return code;
    std::string largest;
    int64_t most = -1;
    if (DIR* d = ::opendir(path.c_str())) {
        while (const dirent* e = ::readdir(d)) {
            const std::string name = e->d_name;
            if (!endsWith(name, ".pkg")) continue;
            if (const int64_t n = sizeOf(path + "/" + name); n > most) {
                most = n;
                largest = path + "/" + name;
            }
        }
        ::closedir(d);
    }
    return largest.empty() ? std::string() : packageTitle(largest);
}

std::string productCode(const std::string& slug, const std::string& path) {
    if (slug == "psx") return endsWith(path, ".pbp") ? pbpCode(path) : sigilCode(SIGIL_PLATFORM_PSX, path);
    if (slug == "ps2") return sigilCode(SIGIL_PLATFORM_PS2, path);
    if (slug == "dc") return endsWith(path, ".cdi") ? cdiCode(path) : sigilCode(SIGIL_PLATFORM_DREAMCAST, path);
    if (slug == "ps3") return ps3Code(path);
    if (slug == "saturn" || slug == "segacd") {
        sigil_io* io = openData(path);
        if (!io) return {};
        uint8_t sector[kSector];
        const int got = io->read(io->ctx, 0, sector, kSector);
        sigil_io_close(io);
        return got == static_cast<int>(kSector) ? segaDiscCode(slug, sector, kSector) : std::string();
    }
    return {};
}

// ---- A CD's data track

// The CRC32 of `frames` frames of a CHD from `first`: each of its hunks read
// once, the 2352 bytes of each frame taken from its 2448.
bool chdFramesCrc(const std::string& path, int64_t first, int64_t frames, uint32_t* out) {
    chd_file* chd = nullptr;
    if (chd_open(path.c_str(), CHD_OPEN_READ, nullptr, &chd) != CHDERR_NONE) return false;
    const chd_header* h = chd_get_header(chd);
    if (!h || h->unitbytes < kRawFrame || h->hunkbytes < h->unitbytes) {
        chd_close(chd);
        return false;
    }
    const int64_t perHunk = h->hunkbytes / h->unitbytes;
    std::vector<uint8_t> hunk(h->hunkbytes);
    uLong crc = ::crc32(0L, Z_NULL, 0);
    int64_t loaded = -1;
    bool ok = true;
    for (int64_t f = first; f < first + frames && ok; ++f) {
        const int64_t n = f / perHunk;
        if (n != loaded) {
            ok = chd_read(chd, static_cast<uint32_t>(n), hunk.data()) == CHDERR_NONE;
            loaded = n;
        }
        if (ok) crc = ::crc32(crc, hunk.data() + (f % perHunk) * h->unitbytes, kRawFrame);
    }
    chd_close(chd);
    *out = static_cast<uint32_t>(crc);
    return ok;
}

const uint32_t* edcTable() {
    static uint32_t table[256];
    static std::once_flag once;
    std::call_once(once, [] {
        for (uint32_t i = 0; i < 256; ++i) {
            uint32_t e = i;
            for (int k = 0; k < 8; ++k) e = (e >> 1) ^ ((e & 1) ? 0xD8018001u : 0u);
            table[i] = e;
        }
    });
    return table;
}

uint8_t bcd(int v) { return static_cast<uint8_t>((v / 10) << 4 | (v % 10)); }

// A MODE 1 SECTOR AS THE DISC HOLDS IT, from its 2048 bytes of data: the sync,
// its address (`lba` from the track's start, the first at 00:02:00), the
// mode, the data, its EDC and the ECC (libchdr's). What the data fixes
// entirely, so a cooked image of a Mode 1 track gives back Redump's bytes.
void rawMode1(const uint8_t* data, int64_t lba, uint8_t out[kRawFrame]) {
    std::memset(out, 0, kRawFrame);
    std::memset(out + 1, 0xFF, 10);
    const int64_t at = lba + 150;
    out[12] = bcd(static_cast<int>(at / 4500));
    out[13] = bcd(static_cast<int>(at / 75 % 60));
    out[14] = bcd(static_cast<int>(at % 75));
    out[15] = 1;
    std::memcpy(out + 16, data, kSector);
    const uint32_t* table = edcTable();
    uint32_t edc = 0;
    for (size_t i = 0; i < 16 + kSector; ++i) edc = (edc >> 8) ^ table[(edc ^ out[i]) & 0xFF];
    for (int i = 0; i < 4; ++i) out[16 + kSector + i] = static_cast<uint8_t>(edc >> (8 * i));
    ecc_generate(out);
}

// The CRC32 of `frames` sectors of a track, from `first`: read raw from the
// file, or rebuilt from its 2048 bytes each.
bool fileFramesCrc(const DataTrack& t, int64_t first, int64_t frames, uint32_t* out) {
    const int64_t size = t.cooked ? static_cast<int64_t>(kSector) : kRawFrame;
    std::ifstream in(t.file, std::ios::binary);
    if (!in.seekg(t.start + first * size)) return false;
    std::vector<uint8_t> buf(static_cast<size_t>(size) * 256);
    uint8_t raw[kRawFrame];
    uLong crc = ::crc32(0L, Z_NULL, 0);
    for (int64_t done = 0; done < frames;) {
        const int64_t n = std::min<int64_t>(256, frames - done);
        if (!in.read(reinterpret_cast<char*>(buf.data()), n * size)) return false;
        if (!t.cooked) {
            crc = ::crc32(crc, buf.data(), static_cast<uInt>(n * size));
        } else {
            for (int64_t i = 0; i < n; ++i) {
                rawMode1(buf.data() + i * size, first + done + i, raw);
                crc = ::crc32(crc, raw, kRawFrame);
            }
        }
        done += n;
    }
    *out = static_cast<uint32_t>(crc);
    return true;
}

// A track's CRC on several threads at once, each its own part, the parts'
// CRCs joined in order: what makes a whole CD's track a second or two to
// decompress or rebuild rather than ten on the reference console.
bool trackCrc(const DataTrack& t, int64_t frames, uint32_t* out) {
    const int64_t parts = std::clamp<int64_t>(std::thread::hardware_concurrency(), 1, 8);
    const int64_t each = (frames + parts - 1) / parts;
    std::vector<uint32_t> crcs(parts);
    std::vector<char> oks(parts, 0);
    std::vector<std::thread> threads;
    for (int64_t p = 0; p < parts; ++p) {
        const int64_t from = p * each, n = std::min(each, frames - from);
        threads.emplace_back([&, p, from, n] {
            oks[p] = n <= 0 || (t.chd ? chdFramesCrc(t.file, t.start + from, n, &crcs[p])
                                      : fileFramesCrc(t, from, n, &crcs[p]));
        });
    }
    for (std::thread& th : threads) th.join();
    uLong crc = ::crc32(0L, Z_NULL, 0);
    for (int64_t p = 0; p < parts; ++p) {
        if (!oks[p]) return false;
        const int64_t n = std::min(each, frames - p * each);
        if (n > 0) crc = ::crc32_combine(crc, crcs[p], static_cast<z_off_t>(n * kRawFrame));
    }
    *out = static_cast<uint32_t>(crc);
    return true;
}

cab::CodeCache& rememberedTracks() {
    static cab::CodeCache cache("light-gun-tracks.txt");
    return cache;
}

// "track:<bytes>:<crc>" for a CD whose first track is as long as a gun game's
// of its system, as Redump counts it, raw; empty for any other, which is never
// read further. A cooked image's track is rebuilt raw only where its sectors
// are Mode 1 (3DO, Saturn, Sega CD): a PlayStation's or a CD-i's Mode 2
// headers are not in it. A CHD's or a cooked image's is remembered by the game's RomM id with
// its length, so it is decompressed or rebuilt once.
std::string trackKey(const std::string& slug, const std::string& path, int romId,
                     const std::set<int64_t>& listedBytes) {
    DataTrack t;
    if (!firstData(path, &t)) return {};
    if (t.cooked && (slug == "psx" || slug == "philips-cd-i" ||
                     t.bytes % static_cast<int64_t>(kSector) != 0))
        return {};
    if (!t.cooked && !t.chd && t.bytes % kRawFrame != 0) return {};
    const int64_t frames = t.chd ? t.bytes / kRawFrame : t.bytes / (t.cooked ? static_cast<int64_t>(kSector) : kRawFrame);
    const int64_t raw = frames * kRawFrame;
    if (!listedBytes.count(raw)) return {};
    const std::string prefix = "track:" + std::to_string(raw) + ":";
    const bool costly = t.chd || t.cooked;
    if (costly && romId > 0) {
        bool known = false;
        const std::string was = rememberedTracks().remembered(romId, &known);
        if (known && was.rfind(prefix, 0) == 0) return was;
    }
    uint32_t crc = 0;
    if (!trackCrc(t, frames, &crc)) return {};
    const std::string key = prefix + hex8(crc);
    if (costly && romId > 0) rememberedTracks().remember(romId, key);
    return key;
}

// Pieces laid end to end, for the test's files.
std::vector<uint8_t> joined(std::initializer_list<const std::vector<uint8_t>*> parts) {
    size_t n = 0;
    for (const std::vector<uint8_t>* p : parts) n += p->size();
    std::vector<uint8_t> out(n);
    size_t at = 0;
    for (const std::vector<uint8_t>* p : parts) {
        if (!p->empty()) std::memcpy(out.data() + at, p->data(), p->size());
        at += p->size();
    }
    return out;
}

}  // namespace

bool HomeGame::option(const std::string& keyValue) const {
    std::istringstream all(options);
    for (std::string one; std::getline(all, one, ',');)
        if (one == keyValue) return true;
    return false;
}

GunGame HomeGame::gunGame() const {
    if (!listed()) return {};
    const Kind kind = gun == "justifier"   ? Kind::Justifier
                      : gun == "macsrifle" ? Kind::MacsRifle
                                           : Kind::Gun;
    return {kind, option("reversedbuttons=true")};
}

std::string serialKey(const std::string& platformSlug, const std::string& code) {
    std::string key;
    for (const char c : code)
        if (std::isalnum(static_cast<unsigned char>(c)))
            key += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return sega(platformSlug) && key.rfind("MK", 0) == 0 ? key.substr(2) : key;
}

uint32_t cartridgeCrc(const std::string& platformSlug, const std::vector<uint8_t>& rom) {
    const uint8_t* p = rom.data();
    const size_t n = rom.size();
    size_t skip = 0;
    if (platformSlug == "nes" && n >= 32 && std::memcmp(p, "UNIF", 4) == 0) {
        // A UNIF FILE: chunks after a 32-byte header, each a four-letter
        // name, its length and its bytes; the ROM is PRG0 to PRGF, then CHR0
        // to CHRF, as an iNES file lays them out.
        std::map<std::string, std::pair<size_t, size_t>> chunks;
        for (size_t at = 32; at + 8 <= n;) {
            const size_t len = le32(p + at + 4);
            if (len > n - at - 8) return 0;
            chunks[std::string(reinterpret_cast<const char*>(p + at), 4)] = {at + 8, len};
            at += 8 + len;
        }
        uLong crc = ::crc32(0L, Z_NULL, 0);
        for (const char* kind : {"PRG", "CHR"})
            for (const char digit : std::string("0123456789ABCDEF"))
                if (const auto c = chunks.find(std::string(kind) + digit); c != chunks.end())
                    crc = ::crc32(crc, p + c->second.first, static_cast<uInt>(c->second.second));
        return static_cast<uint32_t>(crc);
    }
    if (platformSlug == "nes") {
        if (n >= 16 && std::memcmp(p, "NES\x1A", 4) == 0) skip = 16 + ((p[6] & 0x04) ? 512 : 0);
    } else if (platformSlug == "snes") {
        if (n % 1024 == 512) skip = 512;
    } else if (platformSlug == "sms") {
        if (n % 16384 == 512) skip = 512;
    } else if (platformSlug == "genesis" && n > 512 && (n - 512) % 16384 == 0 && p[8] == 0xAA &&
               p[9] == 0xBB) {
        // AN .SMD: a 512-byte header, then blocks of 16 KB, each the odd
        // bytes of its part of the ROM and then the even.
        std::vector<uint8_t> rom2(n - 512);
        for (size_t b = 0; b < rom2.size(); b += 16384)
            for (size_t i = 0; i < 8192; ++i) {
                rom2[b + 2 * i + 1] = p[512 + b + i];
                rom2[b + 2 * i] = p[512 + b + 8192 + i];
            }
        return static_cast<uint32_t>(::crc32(0L, rom2.data(), static_cast<uInt>(rom2.size())));
    }
    if (skip >= n) return 0;
    return static_cast<uint32_t>(::crc32(0L, p + skip, static_cast<uInt>(n - skip)));
}

std::string segaDiscCode(const std::string& platformSlug, const uint8_t* sector, size_t size) {
    auto text = [&](size_t at, size_t n) {
        std::string s(reinterpret_cast<const char*>(sector + at), n);
        for (char& c : s)
            if (!std::isprint(static_cast<unsigned char>(c))) c = ' ';
        s.erase(s.find_last_not_of(' ') + 1);
        s.erase(0, s.find_first_not_of(' '));
        return s;
    };
    if (platformSlug == "saturn") {
        // Its header at the disc's start: the product number at 0x20.
        if (size < 0x40 || std::memcmp(sector, "SEGA SEGASATURN ", 16) != 0) return {};
        return text(0x20, 10);
    }
    if (platformSlug == "segacd") {
        // A Mega Drive's header at 0x100, "GM T-111055 -00" at 0x180: the
        // kind, the code and its version, which may run past the field.
        if (size < 0x190 || (std::memcmp(sector, "SEGADISCSYSTEM", 14) != 0 &&
                             std::memcmp(sector, "SEGABOOTDISC", 12) != 0))
            return {};
        std::string f = text(0x180, 16);
        if (f.size() > 3 && f[2] == ' ') f = f.substr(3);
        f = f.substr(0, f.find(' '));
        const size_t dash = f.rfind('-');
        if (dash != std::string::npos && dash + 3 == f.size() && f.find('-') < dash &&
            std::isdigit(static_cast<unsigned char>(f[dash + 1])) &&
            std::isdigit(static_cast<unsigned char>(f[dash + 2])))
            f = f.substr(0, dash);
        return f;
    }
    return {};
}

std::string cartridgeFingerprint(const std::string& platformSlug, const std::string& path) {
    if (!cartridgeSystem(platformSlug) || path.empty()) return {};
    const std::vector<uint8_t> rom = cartridge(path);
    return rom.empty() ? std::string() : "crc:" + hex8(cartridgeCrc(platformSlug, rom));
}

HomeGame homeGame(const std::string& platformSlug, const std::string& path, int romId) {
    const List& l = list();
    if (path.empty() || !l.slugs.count(platformSlug)) return {};
    const auto began = std::chrono::steady_clock::now();
    const std::string file = firstDisc(path);
    std::string read;
    const HomeGame* found = nullptr;
    auto ask = [&](const std::string& key) {
        read += (read.empty() ? "" : ", ") + key;
        const auto it = l.games.find(platformSlug + " " + key);
        if (it != l.games.end()) found = &it->second;
    };
    if (cartridgeSystem(platformSlug)) {
        if (const std::string key = cartridgeFingerprint(platformSlug, file); !key.empty())
            ask(key);
    } else {
        if (const std::string code = productCode(platformSlug, file); !code.empty())
            ask("serial:" + serialKey(platformSlug, code));
        if (const auto sizes = l.trackBytes.find(platformSlug); !found && sizes != l.trackBytes.end())
            if (const std::string key = trackKey(platformSlug, file, romId, sizes->second); !key.empty())
                ask(key);
    }
    const long ms = static_cast<long>(std::chrono::duration_cast<std::chrono::milliseconds>(
                                          std::chrono::steady_clock::now() - began)
                                          .count());
    std::fprintf(stderr, "[lightgun] %s: %s, %s (%ld ms)\n", fileOf(file).c_str(),
                 read.empty() ? "nothing read" : read.c_str(),
                 found ? ("a light-gun game by the list, " + found->name + ", its gun " + found->gun).c_str()
                       : "not on the list",
                 ms);
    return found ? *found : HomeGame{};
}

int gamesTest() {
    int failures = 0;
    auto check = [&](bool ok, const std::string& what) {
        std::printf("  %s  %s\n", ok ? "ok  " : "FAIL", what.c_str());
        if (!ok) ++failures;
    };

    // ---- The list
    List l;
    std::istringstream text(
        "# a comment\n"
        "nes crc:24598791 gun - Duck Hunt (World)\n"
        "snes crc:3042b049 gun reversedbuttons=true Operation Thunderbolt (USA)\n"
        "psx serial:SLUS00164 justifier - Area 51 (USA)\n"
        "segacd track:242677008:662784f2 gun - Mad Dog McCree (USA)\n"
        "ps2 serial:SLUS20784 gun gun1port=2,other=1 Endgame (USA)\n"
        "short line\n");
    parse(text, l);
    check(l.games.size() == 5 && l.slugs.size() == 5, "the list's lines are read, a comment and a short line passed over");
    {
        const auto it = l.games.find("snes crc:3042b049");
        check(it != l.games.end() && it->second.gun == "gun" && it->second.option("reversedbuttons=true") &&
                  it->second.name == "Operation Thunderbolt (USA)",
              "a game's gun, its options and its release's name are kept");
        const auto e = l.games.find("ps2 serial:SLUS20784");
        check(e != l.games.end() && e->second.option("gun1port=2") && e->second.option("other=1") &&
                  !e->second.option("gun1port=1"),
              "options are told apart one by one");
        check(l.games.at("psx serial:SLUS00164").gun == "justifier" &&
                  l.games.at("nes crc:24598791").options.empty(),
              "a named gun is read, and \"-\" is no options");
        check(l.trackBytes["segacd"].count(242677008) == 1 && l.trackBytes["psx"].empty(),
              "a system's data track lengths are known, to read no other track");
        const GunGame scope = l.games.at("snes crc:3042b049").gunGame();
        const GunGame konami = l.games.at("psx serial:SLUS00164").gunGame();
        const GunGame zapper = l.games.at("nes crc:24598791").gunGame();
        HomeGame rifle;
        rifle.gun = "macsrifle";
        check(scope.kind == Kind::Gun && scope.reversed && konami.kind == Kind::Justifier &&
                  !konami.reversed && zapper.kind == Kind::Gun && !zapper.reversed &&
                  rifle.gunGame().kind == Kind::MacsRifle && HomeGame{}.gunGame().kind == Kind::None,
              "the list's gun words as the gun rules take them: the system's own gun, the "
              "Justifier, the rifle, the Super Scope's reversed buttons, and none off the list");
    }

    // ---- Product codes
    check(serialKey("psx", "SLUS-00164") == "SLUS00164" && serialKey("ps2", "slus_202.19") == "SLUS20219" &&
              serialKey("ps3", "BLUS30528") == "BLUS30528",
          "a PlayStation's code is its letters and digits in upper case");
    check(serialKey("saturn", "MK-81015") == "81015" && serialKey("dc", "MK-5116050") == "5116050" &&
              serialKey("segacd", "T-111055") == "T111055" && serialKey("psx", "MKSL-00001") == "MKSL00001",
          "a Sega disc's leading MK is left out, and only on a Sega disc");
    {
        uint8_t s[kSector];
        std::memset(s, ' ', sizeof s);
        std::memcpy(s, "SEGA SEGASATURN SEGA ENTERPRISESMK-81015  V1.004", 48);
        check(segaDiscCode("saturn", s, sizeof s) == "MK-81015", "a Saturn's product number at 0x20");
        check(segaDiscCode("segacd", s, sizeof s).empty(), "and no Sega CD code in a Saturn's sector");
        std::memset(s, ' ', sizeof s);
        std::memcpy(s, "SEGADISCSYSTEM  CRIMEPATROL", 27);
        std::memcpy(s + 0x180, "GM T-111055 -00 JMG", 19);
        check(segaDiscCode("segacd", s, sizeof s) == "T-111055", "a Sega CD's code with its version left off");
        std::memcpy(s + 0x180, "GM T-162055-00  JG ", 19);
        check(segaDiscCode("segacd", s, sizeof s) == "T-162055", "and with its version written on");
        std::memcpy(s + 0x180, "GM MK-4407      J  ", 19);
        check(segaDiscCode("segacd", s, sizeof s) == "MK-4407", "and one with no version");
        s[0] = 'X';
        check(segaDiscCode("segacd", s, sizeof s).empty(), "a sector that is no Sega CD's holds no code");
    }

    // ---- Cartridges
    {
        std::vector<uint8_t> rom(24576);
        for (size_t i = 0; i < rom.size(); ++i) rom[i] = static_cast<uint8_t>(i * 7 + 3);
        const uint32_t plain = static_cast<uint32_t>(::crc32(0L, rom.data(), static_cast<uInt>(rom.size())));
        const std::vector<uint8_t> header = {'N', 'E', 'S', 0x1A, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
        std::vector<uint8_t> nes2 = header, withTrainer = header;
        nes2[7] = 0x08;  // another copy's NES 2.0 header
        withTrainer[6] = 0x04;
        const std::vector<uint8_t> trainer(512, 0xEE), copier(512, 0);
        const std::vector<uint8_t> ines = joined({&header, &rom}), other = joined({&nes2, &rom});
        check(cartridgeCrc("nes", ines) == plain && cartridgeCrc("nes", other) == plain &&
                  cartridgeCrc("nes", joined({&withTrainer, &trainer, &rom})) == plain &&
                  cartridgeCrc("nes", rom) == plain,
              "an NES ROM is known without its header, whichever header, and without a trainer");
        {
            // A UNIF file of the same ROM: its PRG and CHR as chunks, a MAPR before them.
            auto chunk = [](const char* id, const uint8_t* data, size_t n) {
                std::vector<uint8_t> c(8 + n);
                std::memcpy(c.data(), id, 4);
                for (int i = 0; i < 4; ++i) c[4 + i] = static_cast<uint8_t>(n >> (8 * i));
                if (n) std::memcpy(c.data() + 8, data, n);
                return c;
            };
            std::vector<uint8_t> unifHead(32, 0);
            std::memcpy(unifHead.data(), "UNIF", 4);
            const std::vector<uint8_t> mapr = chunk("MAPR", reinterpret_cast<const uint8_t*>("NES-NROM-128"), 13),
                                       prg = chunk("PRG0", rom.data(), 16384),
                                       chr = chunk("CHR0", rom.data() + 16384, rom.size() - 16384);
            check(cartridgeCrc("nes", joined({&unifHead, &mapr, &chr, &prg})) == plain,
                  "an NES ROM kept as UNIF, its PRG then its CHR whatever their order in the file");
        }
        check(cartridgeCrc("snes", rom) == plain && cartridgeCrc("snes", joined({&copier, &rom})) == plain,
              "an SNES ROM with or without a copier's 512 bytes");
        const std::vector<uint8_t> sms(32768, 0x11), smsHeader = joined({&copier, &sms});
        check(cartridgeCrc("sms", smsHeader) == cartridgeCrc("sms", sms), "a Master System ROM's 512-byte header");
        std::vector<uint8_t> md(32768);
        for (size_t i = 0; i < md.size(); ++i) md[i] = static_cast<uint8_t>(i * 13 + i / 256);
        std::vector<uint8_t> smd(512, 0);
        smd[8] = 0xAA;
        smd[9] = 0xBB;
        for (size_t b = 0; b < md.size(); b += 16384) {
            for (size_t i = 0; i < 8192; ++i) smd.push_back(md[b + 2 * i + 1]);
            for (size_t i = 0; i < 8192; ++i) smd.push_back(md[b + 2 * i]);
        }
        check(cartridgeCrc("genesis", smd) == cartridgeCrc("genesis", md) &&
                  cartridgeCrc("genesis", md) == static_cast<uint32_t>(::crc32(0L, md.data(), 32768)),
              "a Genesis ROM in the interleaved .smd layout is put back in order");
        check(cartridgeCrc("nes", {}) == 0, "no ROM, no CRC");
        {
            // A ROM gzipped on its own, as gzip makes it.
            std::vector<uint8_t> gz(compressBound(static_cast<uLong>(md.size())) + 32);
            z_stream z{};
            deflateInit2(&z, Z_DEFAULT_COMPRESSION, Z_DEFLATED, 16 + MAX_WBITS, 8, Z_DEFAULT_STRATEGY);
            z.next_in = md.data();
            z.avail_in = static_cast<uInt>(md.size());
            z.next_out = gz.data();
            z.avail_out = static_cast<uInt>(gz.size());
            deflate(&z, Z_FINISH);
            gz.resize(z.total_out);
            deflateEnd(&z);
            check(gunzip(gz) == md, "a ROM gzipped on its own is read out of it");
        }
    }

    // ---- Discs on the disk, every form the console takes: a sheet and its
    // tracks, one file of several tracks, CloneCD's and cdrdao's sheets, a
    // cooked image, a list of discs
    {
        char tmpl[] = "/tmp/cabinetos-gungames-XXXXXX";
        const char* made = ::mkdtemp(tmpl);
        check(made != nullptr, "a scratch folder");
        if (made) {
            const std::string root = made;
            auto put = [&](const char* name, const std::string& text) {
                cab::writeBytes(root + "/" + name, std::vector<uint8_t>(text.begin(), text.end()));
            };
            // A Mode 1 data track of 20 sectors, as a disc holds it, and its data
            // alone: past sector 16, where Sigil's reader tells raw from cooked.
            constexpr int kFrames = 20;
            std::vector<uint8_t> cooked(kFrames * kSector), track1(kFrames * kRawFrame);
            for (size_t i = 0; i < cooked.size(); ++i) cooked[i] = static_cast<uint8_t>(i % 251);
            for (int f = 0; f < kFrames; ++f) rawMode1(cooked.data() + f * kSector, f, track1.data() + f * kRawFrame);
            check(ecc_verify(track1.data()) && ecc_verify(track1.data() + 3 * kRawFrame) && track1[12] == 0x00 &&
                      track1[13] == 0x02 && track1[14] == 0x00 && track1[15] == 1,
                  "a Mode 1 sector rebuilt from its data: its address from 00:02:00, its ECC right");
            {
                // The EDC of an all-zero sector of data at 00:02:00, as cdrdao and ECM compute it.
                std::vector<uint8_t> zero(kSector, 0);
                uint8_t raw[kRawFrame];
                rawMode1(zero.data(), 0, raw);
                const uint32_t* table = edcTable();
                uint32_t edc = 0;
                for (size_t i = 0; i < 16 + kSector; ++i) edc = (edc >> 8) ^ table[(edc ^ raw[i]) & 0xFF];
                check(le32(raw + 16 + kSector) == edc && edc != 0, "its EDC after the data");
            }
            const std::vector<uint8_t> track2(3 * kRawFrame, 0x5A);
            cab::writeBytes(root + "/g (Track 1).bin", track1);
            cab::writeBytes(root + "/g (Track 2).bin", track2);
            cab::writeBytes(root + "/one.bin", joined({&track1, &track2}));
            cab::writeBytes(root + "/g.img", joined({&track1, &track2}));
            cab::writeBytes(root + "/g.iso", cooked);
            put("g.cue",
                "FILE \"g (Track 1).bin\" BINARY\n  TRACK 01 MODE1/2352\n    INDEX 01 00:00:00\n"
                "FILE \"g (Track 2).bin\" BINARY\n  TRACK 02 AUDIO\n    INDEX 00 00:00:00\n    INDEX 01 00:00:02\n");
            put("one.cue",
                "FILE \"one.bin\" BINARY\n  TRACK 01 MODE1/2352\n    INDEX 01 00:00:00\n"
                "  TRACK 02 AUDIO\n    INDEX 00 00:00:20\n    INDEX 01 00:00:22\n");
            put("iso.cue",
                "FILE \"g.iso\" BINARY\n  TRACK 01 MODE1/2048\n    INDEX 01 00:00:00\n"
                "FILE \"g (Track 2).bin\" BINARY\n  TRACK 02 AUDIO\n    INDEX 01 00:00:00\n");
            put("g.ccd", "[CloneCD]\r\nVersion=3\r\n[TRACK 1]\r\nMODE=1\r\nINDEX 1=0\r\n"
                         "[TRACK 2]\r\nMODE=0\r\nINDEX 0=20\r\nINDEX 1=22\r\n");
            put("g.toc", "CD_ROM\nTRACK MODE1_RAW\nDATAFILE \"g (Track 1).bin\" 00:00:20\n");
            put("g.m3u", "g.cue\n");
            const uint32_t want = static_cast<uint32_t>(::crc32(0L, track1.data(), static_cast<uInt>(track1.size())));
            const std::string key = "track:" + std::to_string(track1.size()) + ":" + hex8(want);
            const std::set<int64_t> listed = {static_cast<int64_t>(track1.size())};
            auto trackOf = [&](const char* slug, const char* name) { return trackKey(slug, root + "/" + name, 0, listed); };
            check(trackOf("3do", "g.cue") == key,
                  "a sheet's first track, in a file of its own, is known by its length and CRC");
            check(trackOf("3do", "one.cue") == key, "and in one file with the next track, cut at that track's first index");
            check(trackOf("3do", "g (Track 1).bin") == key, "and an image of one track");
            check(trackOf("saturn", "g.ccd") == key, "and CloneCD's .img, cut where its .ccd starts track 2");
            check(trackOf("saturn", "g.toc") == key, "and cdrdao's .toc");
            check(trackOf("3do", "g.iso") == key && trackOf("segacd", "iso.cue") == key,
                  "a cooked Mode 1 image, alone or in a sheet, is rebuilt raw and known as the raw one");
            check(trackOf("psx", "g.iso").empty(),
                  "but not a PlayStation's, whose Mode 2 headers a cooked image does not hold");
            check(trackKey("3do", firstDisc(root + "/g.m3u"), 0, listed) == key, "a list of discs is known by its first");
            check(trackKey("3do", root + "/g.cue", 0, {123}).empty(), "a track no gun game's length is not read");
            check(trackOf("3do", "missing.cue").empty(), "and a sheet that is not there gives nothing");
            {
                // The first sector's 2048 bytes, the same from each form.
                auto first = [&](const char* name) {
                    std::string out;
                    if (sigil_io* io = openData(root + "/" + name)) {
                        std::vector<char> b(kSector);
                        if (io->read(io->ctx, 0, b.data(), kSector) == static_cast<int>(kSector)) out.assign(b.begin(), b.end());
                        sigil_io_close(io);
                    }
                    return out;
                };
                const std::string want0(cooked.begin(), cooked.begin() + kSector);
                check(first("g.cue") == want0 && first("g.ccd") == want0 && first("g.toc") == want0 &&
                          first("g.img") == want0 && first("g.iso") == want0 && first("iso.cue") == want0,
                      "a disc's first sector reads the same from a .cue, a .ccd, a .toc, an .img and an .iso");
            }
            {
                // An EBOOT with a PARAM.SFO holding DISC_ID, and a DiscJuggler image
                // with an IP.BIN inside a raw sector.
                std::vector<uint8_t> sfo(0x14 + 16, 0);
                std::memcpy(sfo.data(), "\0PSF", 4);
                const std::string keyName = "DISC_ID";
                const uint32_t keys = static_cast<uint32_t>(sfo.size());
                sfo.insert(sfo.end(), keyName.begin(), keyName.end());
                sfo.push_back(0);
                const uint32_t data = static_cast<uint32_t>(sfo.size());
                const std::string id = "SLUS00164";
                sfo.insert(sfo.end(), id.begin(), id.end());
                sfo.push_back(0);
                auto put32 = [](std::vector<uint8_t>& v, size_t at, uint32_t x) {
                    for (int i = 0; i < 4; ++i) v[at + i] = static_cast<uint8_t>(x >> (8 * i));
                };
                put32(sfo, 8, keys);
                put32(sfo, 12, data);
                put32(sfo, 16, 1);
                put32(sfo, 0x14 + 4, 10);
                std::vector<uint8_t> pbp(0x28, 0);
                std::memcpy(pbp.data(), "\0PBP", 4);
                put32(pbp, 0x08, 0x28);
                put32(pbp, 0x0C, 0x28 + static_cast<uint32_t>(sfo.size()));
                cab::writeBytes(root + "/g.pbp", joined({&pbp, &sfo}));
                check(pbpCode(root + "/g.pbp") == "SLUS00164" && productCode("psx", root + "/g.pbp") == "SLUS00164",
                      "a PlayStation EBOOT's code is its PARAM.SFO's DISC_ID");
                std::vector<uint8_t> cdi(3 * kRawFrame + 0x200, 0x33);
                const std::string ip = "SEGA SEGAKATANA SEGA ENTERPRISES";
                std::memcpy(cdi.data() + 2 * kRawFrame + 16, ip.data(), ip.size());
                std::memcpy(cdi.data() + 2 * kRawFrame + 16 + 0x40, "MK-51002  V1.001", 16);
                cab::writeBytes(root + "/g.cdi", cdi);
                check(productCode("dc", root + "/g.cdi") == "MK-51002",
                      "a Dreamcast DiscJuggler image's product number, wherever its IP.BIN lies");
            }
            check(cartridge(root + "/missing.nes").empty(), "a cartridge that is not there gives nothing");
            for (const char* f : {"/g (Track 1).bin", "/g (Track 2).bin", "/one.bin", "/g.img", "/g.iso", "/g.cue",
                                  "/one.cue", "/iso.cue", "/g.ccd", "/g.toc", "/g.m3u", "/g.pbp", "/g.cdi"})
                ::unlink((root + f).c_str());
            ::rmdir(root.c_str());
        }
    }

    // ---- THE SHIPPED LIST, where the test runs from frontend/ as CI runs it:
    // fingerprints read off MMagTech's own copies of these games
    // (2026-11-28), each its system's way.
    if (std::ifstream shipped("data/light-gun-games.txt"); shipped) {
        List real;
        parse(shipped, real);
        auto gun = [&](const char* slug, const std::string& key) {
            const auto it = real.games.find(std::string(slug) + " " + key);
            return it == real.games.end() ? std::string() : it->second.gun;
        };
        check(gun("nes", "crc:24598791") == "gun" && gun("nes", "crc:5112dc21") == "gun",
              "in the shipped list, Duck Hunt and Wild Gunman by their ROMs without their headers");
        check(gun("snes", "crc:b141ea99") == "gun" && gun("snes", "crc:5aff8cd5") == "justifier" &&
                  real.games.at("snes crc:3042b049").option("reversedbuttons=true"),
              "Super Scope 6, Lethal Enforcers with the Justifier, and Operation Thunderbolt the other way round");
        check(gun("genesis", "crc:3575a030") == "gun" && gun("sms", "crc:205caae8") == "gun",
              "Body Count, and the Master System's Operation Wolf");
        check(gun("sms", "crc:861b6e79") == "gun" && gun("sms", "crc:0bd8da96").empty(),
              "Assault City's Light Phaser version, and not its pad version");
        check(gun("psx", "serial:SLUS00164") == "justifier" && gun("psx", "serial:SLUS00405") == "gun" &&
                  gun("ps2", "serial:SLUS20219") == "gun" && gun("ps3", "serial:NPUB30760") == "gun",
              "Area 51, Time Crisis, Time Crisis II and The House of the Dead: Overkill by their discs' codes");
        check(gun("saturn", "serial:81802") == "gun" && gun("saturn", "serial:T15102H") == "gun" &&
                  gun("dc", "serial:51002") == "gun" && gun("dc", "serial:5116050") == "gun" &&
                  gun("segacd", "serial:T111055") == "gun" && gun("segacd", "serial:T95035") == "justifier",
              "and the Sega discs' codes: The House of the Dead, Chaos Control, Confidential Mission, "
              "Crime Patrol, Snatcher");
        check(gun("segacd", "track:242677008:662784f2") == "gun" && gun("segacd", "serial:T11105").empty() &&
                  gun("saturn", "track:63532224:8dc2d5dd") == "gun",
              "Mad Dog McCree by its data track, the code on its disc not being its box's");
        check(gun("psx", "serial:SCUS94900").empty() && gun("snes", "crc:b19ed489").empty(),
              "and no other game: Crash Bandicoot, Super Mario World");
    } else {
        std::printf("  --    the shipped list is not at data/light-gun-games.txt from here\n");
    }
    return failures;
}

}  // namespace lightgun
