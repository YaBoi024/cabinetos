#include "convert.h"

#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <cstdio>

#include "cache.h"
#include "fileio.h"
#include "library.h"
#include "ncch.h"
#include "romfile.h"
#include "storage.h"

namespace convert {
namespace {

struct Line {
    const char* slug;
    const char* from;
    const char* to;
};

// Every system's formats read against its emulator at our pins and the
// converter RomM 5.5 carries (rom-converto 0.26.0), 2026-12-23. A line is here
// because a real file of it converted and played.
//
// LEFT OUT ON PURPOSE: a PSP `.dax`, which almost nobody has, and a Saturn
// `.iso`, which RomM turns into a CHD Beetle Saturn does not read. What the
// name does not say is as it was: an encrypted 3DS or PS3 dump.
constexpr Line kList[] = {
    {"switch", ".nsz", "nsp"},
    {"switch", ".xcz", "xci"},
    {"3ds", ".cia", "cci"},
    {"psp", ".zso", "iso"},
};

bool endsWith(const std::string& s, const std::string& end) {
    return s.size() > end.size() &&
           strcasecmp(s.c_str() + s.size() - end.size(), end.c_str()) == 0;
}

std::string rememberedPath() { return storage::configDir() + "/romm-converts"; }

// What rememberedPath says: 1, 0, or -1 until it has been read.
std::atomic<int> gRemembered{-1};

bool remembered() {
    if (gRemembered.load() < 0) {
        const std::vector<uint8_t> was = cab::readBytes(rememberedPath());
        gRemembered = std::string(was.begin(), was.end()) == "on\n" ? 1 : 0;
    }
    return gRemembered.load() == 1;
}

}  // namespace

std::string formatFor(const std::string& platformSlug, const std::string& fileName) {
    for (const Line& l : kList)
        if (platformSlug == l.slug && endsWith(fileName, l.from)) return l.to;
    return {};
}

std::string nameAs(const std::string& fileName, const std::string& format) {
    return fileName.substr(0, fileName.find_last_of('.')) + "." + format;
}

bool handles(const std::string& platformSlug) {
    return std::any_of(std::begin(kList), std::end(kList),
                       [&](const Line& l) { return platformSlug == l.slug; });
}

bool on() {
    return romm::heardServerVersion().empty() ? remembered() : romm::heardServerConverts();
}

void remember() {
    if (romm::heardServerVersion().empty()) return;
    const bool now = romm::heardServerConverts();
    if (now == remembered()) return;
    if (!cab::writeBytes(rememberedPath(), std::string(now ? "on\n" : "off\n"))) return;
    gRemembered = now ? 1 : 0;
    std::fprintf(stderr, "[convert] RomM %s\n",
                 now ? "converts games now" : "no longer converts games");
}

const char* refusal(const std::string& platformSlug, const std::string& fileName) {
    if (!formatFor(platformSlug, fileName).empty()) return on() ? nullptr : kNeedsConversion;
    // The words ncch.cpp says of one known by its bytes.
    if (platformSlug == "3ds" && ncch::namesCia(fileName)) return ncch::kCannotPlayCia;
    return nullptr;
}

const char* refusal(const romm::Game& g) {
    if (g.multiFile) return nullptr;
    const char* why = refusal(g.platformSlug, g.fsName);
    if (why != kNeedsConversion) return why;
    // CONVERTED BEFORE, AND STILL HERE: it plays with conversion since turned
    // off. Read off the disk, as every "is it here" is (cache::find).
    const romm::ConvertedFile was = kept(g.id, g.fsName);
    if (was.size <= 0) return why;
    const cache::Placement p = cache::find(g.id);
    if (!p.present) return why;
    const std::string file =
        p.isDirectory ? p.entryPath + "/" +
                            storage::safeSegment(nameAs(g.fsName, formatFor(g.platformSlug, g.fsName)))
                      : p.entryPath;
    return isHere(file, was, g.sizeBytes) ? nullptr : why;
}

const romm::RomFile* pick(const std::vector<romm::RomFile>& files,
                          const std::string& platformSlug, const std::string& validExts) {
    const romm::RomFile* best = nullptr;
    for (const romm::RomFile& f : files) {
        if (romfile::accepts(validExts, f.fileName)) return nullptr;
        if (!formatFor(platformSlug, f.fileName).empty() &&
            (!best || f.sizeBytes > best->sizeBytes))
            best = &f;
    }
    return best;
}

romm::ConvertedFile kept(int romId, const std::string& fileName) {
    romm::Game g;
    if (romm::gameFromJson(cache::gameRecord(romId), &g))
        for (const romm::ConvertedFile& c : g.converted)
            if (c.file == fileName) return c;
    return {};
}

void keep(int romId, const romm::ConvertedFile& file) {
    romm::Game g;
    if (!romm::gameFromJson(cache::gameRecord(romId), &g)) return;
    // One a game, since one file of a game is converted: a file renamed on the
    // server leaves nothing behind.
    g.converted = {file};
    cache::rememberGame(romId, gameRecordJson(g));
}

bool isHere(const std::string& path, const romm::ConvertedFile& kept, int64_t from) {
    struct stat st;
    return kept.size > 0 && ::stat(path.c_str(), &st) == 0 && S_ISREG(st.st_mode) &&
           st.st_size == kept.size && (kept.from == from || !on() || romm::serverAway());
}

int64_t sizeHere(const romm::Game& g) {
    if (!handles(g.platformSlug)) return g.sizeBytes;
    if (!g.multiFile) {
        if (formatFor(g.platformSlug, g.fsName).empty()) return g.sizeBytes;
        const romm::ConvertedFile c = kept(g.id, g.fsName);
        return c.size > 0 && c.from == g.sizeBytes ? c.size : g.sizeBytes;
    }
    romm::Game was;
    int64_t size = g.sizeBytes;
    if (romm::gameFromJson(cache::gameRecord(g.id), &was) && was.sizeBytes == g.sizeBytes)
        for (const romm::ConvertedFile& c : was.converted) size += c.size - c.from;
    return size;
}

Fetched fetch(const romm::Client& client, const std::string& path, const std::string& dest,
              const romm::Client::ProgressFn& onProgress, std::string* err, int askAgainMs) {
    for (;;) {
        bool noRoom = false, stopped = false;
        long status = 0;
        const auto progress = [&](int64_t got, int64_t total) {
            stopped = stopped || !onProgress(got, total);
            return !stopped;
        };
        if (client.fetchToFile(path, dest, progress, err, &noRoom, &status)) return Fetched::Done;
        if (stopped) return Fetched::Stopped;
        if (noRoom) return Fetched::NoRoom;
        if (status == 406) return Fetched::Refused;
        if (status != 202) return Fetched::Failed;
        for (int waited = 0; waited < askAgainMs; waited += 50) {
            if (!progress(0, 0)) return Fetched::Stopped;
            ::usleep(50 * 1000);
        }
    }
}

}  // namespace convert
