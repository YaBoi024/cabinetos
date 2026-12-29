#include "updates.h"

#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <cstdio>
#include <ctime>
#include <sstream>

#include "fileio.h"
#include "storage.h"

namespace updates {

bool handles(const std::string& platformSlug) {
    return platformSlug == "switch" || platformSlug == "ps3" || platformSlug == "xbox360" ||
           platformSlug == "ps4";
}

std::vector<romm::RomFile> of(const std::vector<romm::RomFile>& files,
                              const std::string& platformSlug) {
    std::vector<romm::RomFile> out;
    if (!handles(platformSlug)) return out;
    for (const romm::RomFile& f : files)
        if (f.category == "update" || f.category == "dlc") out.push_back(f);
    return out;
}

std::string place(const romm::RomFile& f) {
    return f.category + "/" + storage::safeSegment(f.fileName);
}

std::vector<std::string> dropGone(const std::string& entry,
                                  const std::vector<romm::RomFile>& listed) {
    std::vector<std::string> keep, removed;
    for (const romm::RomFile& f : listed) keep.push_back(place(f));
    for (const char* sub : {"update", "dlc"}) {
        const std::string dir = entry + "/" + sub;
        DIR* d = ::opendir(dir.c_str());
        if (!d) continue;
        std::vector<std::string> names;
        while (struct dirent* e = ::readdir(d))
            if (e->d_name[0] != '.') names.push_back(e->d_name);
        ::closedir(d);
        for (const std::string& n : names) {
            const std::string rel = std::string(sub) + "/" + n;
            if (std::find(keep.begin(), keep.end(), rel) != keep.end()) continue;
            struct stat st;
            const std::string p = entry + "/" + rel;
            if (::lstat(p.c_str(), &st) == 0 && S_ISREG(st.st_mode) && ::unlink(p.c_str()) == 0) {
                say(entry, rel, "removed from the console, no longer on the server");
                removed.push_back(rel);
            }
        }
    }
    return removed;
}

std::vector<std::string> noteLines(const std::vector<romm::RomFile>& listed) {
    std::vector<std::string> out;
    for (const romm::RomFile& f : listed) out.push_back(std::to_string(f.sizeBytes) + " " + place(f));
    return out;
}

void say(const std::string& entry, const std::string& file, const std::string& what) {
    std::string game = entry;
    while (game.size() > 1 && game.back() == '/') game.pop_back();
    game = game.substr(game.find_last_of('/') + 1);
    std::fprintf(stderr, "[updates] %s | %s%s%s\n", game.c_str(), file.c_str(),
                 file.empty() ? "" : " | ", what.c_str());
}

void noteSaveUpdate(const std::string& saveDir, const std::string& what) {
    const std::string path = saveDir + "/.cabinetos-update";
    const std::vector<uint8_t> had = cab::readBytes(path);
    std::vector<std::string> lines;
    std::istringstream in(std::string(had.begin(), had.end()));
    for (std::string l; std::getline(in, l);)
        if (!l.empty()) lines.push_back(l);
    // A game that never had an update gets no note at all.
    if (lines.empty() && what.rfind("no update", 0) == 0) return;
    // "YYYY-MM-DD HH:MM " is 17 characters; the rest is what.
    if (!lines.empty() && lines.back().size() > 17 && lines.back().substr(17) == what) return;
    char when[32];
    const std::time_t now = std::time(nullptr);
    std::tm tm{};
    localtime_r(&now, &tm);
    std::strftime(when, sizeof when, "%Y-%m-%d %H:%M ", &tm);
    lines.push_back(when + what);
    if (lines.size() > 20) lines.erase(lines.begin(), lines.end() - 20);
    std::string text;
    for (const std::string& l : lines) text += l + "\n";
    storage::makeDirs(saveDir);
    cab::writeBytes(path, text);
}

}  // namespace updates
