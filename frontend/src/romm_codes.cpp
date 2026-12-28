// The codes RomM does not have: a Wii or GameCube game's code, a Wii U
// game's product code, and whether an Xbox 360 game needs a Kinect, read off
// the game's file when RomM sends none (wii.h, wiiu.h, xex.h), after every
// list of games the client fetches. Moved out of
// romm.cpp in the restructure (#398).

#include "romm.h"

#include "disc.h"
#include "wii.h"
#include "wiiu.h"
#include "xex.h"

#include <cctype>
#include <cstdio>
#include <mutex>
#include <set>

namespace romm {

namespace {

bool isWua(const std::string& name) {
    const size_t dot = name.find_last_of('.');
    if (dot == std::string::npos || name.size() - dot != 4) return false;
    std::string ext = name.substr(dot + 1);
    for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return ext == "wua";
}

// Said once a run for each game: the lists are fetched again and again, and
// a line each time says nothing new.
bool firstTelling(int romId) {
    static std::mutex lock;
    static std::set<int> told;
    std::lock_guard<std::mutex> hold(lock);
    return told.insert(romId).second;
}

}  // namespace

// THE FILE A CODE IS READ OFF (#863). A one-file game's own. A FOLDER GAME
// (romm_types.h, multiFile) is read off one of its own files by its id: the
// game's own path serves the whole folder as a zip RomM makes, which has no
// code where a disc's header is and no `.wua` at its end, so every Wii U game
// in a folder greyed as "Needs a Wii U GamePad". Of its game files at the
// top of the folder (disc::plan: no manual, soundtrack, update or DLC), the
// largest, which is the disc beside a sheet or a note; for Wii U, the largest
// `.wua`. Play fetches a folder game the same way (launch_routes.cpp).
bool Client::codeFile(const Game& g, bool wua, uint64_t* size, ReadAt* read,
                      std::string* why, bool* again) const {
    *again = false;
    if (!g.multiFile) {
        if (wua && !isWua(g.fsName)) {
            *why = "it is not a .wua";
            return false;
        }
        if (g.sizeBytes <= 0) {
            *why = "RomM gives it no size";
            return false;
        }
        *size = static_cast<uint64_t>(g.sizeBytes);
        *read = [this, &g](uint64_t off, size_t n) { return fetchRange(g, off, n); };
        return true;
    }
    std::vector<RomFile> files;
    std::string err;
    if (!fetchRomFiles(g.id, &files, &err)) {
        *why = "its files could not be listed: " + err;
        *again = true;
        return false;
    }
    const disc::Plan plan = disc::plan(files);
    const RomFile* pick = nullptr;
    for (const RomFile& f : plan.fetch) {
        if (wua && !isWua(f.fileName)) continue;
        if (f.sizeBytes > 0 && (!pick || f.sizeBytes > pick->sizeBytes)) pick = &f;
    }
    if (!pick) {
        *why = wua ? "its folder holds no .wua" : "its folder holds no game file";
        return false;
    }
    *size = static_cast<uint64_t>(pick->sizeBytes);
    *read = [this, id = g.id, f = *pick](uint64_t off, size_t n) {
        return fetchRange(id, f, off, n);
    };
    return true;
}

void Client::fillCodes(std::vector<Game>& games, size_t first) const {
    for (size_t i = first; i < games.size(); ++i) {
        Game& g = games[i];
        if (g.platformSlug == "wiiu") {
            fillWiiUCode(g);
            continue;
        }
        if (g.platformSlug == "xbox360") {
            fillKinectTitle(g);
            continue;
        }
        const bool gc = g.platformSlug == "ngc";
        if ((g.platformSlug != "wii" && !gc) || !wii::codeFromTitleId(g.titleId).empty())
            continue;
        const char* tag = gc ? "gamecube" : "wii";
        bool known = false;
        std::string code = wii::rememberedCode(g.id, &known);
        if (!known) {
            uint64_t size = 0;
            ReadAt read;
            std::string why;
            bool again = false;
            if (!codeFile(g, false, &size, &read, &why, &again)) {
                if (firstTelling(g.id))
                    std::fprintf(stderr, "[%s] %s: RomM has no code, and %s%s\n", tag,
                                 g.name.c_str(), why.c_str(), again ? "; asked again" : "");
                if (again) continue;
            } else {
                const std::vector<uint8_t> head = read(0, wii::kHeaderBytes);
                // A failed read is not an answer: asked again next time.
                if (head.empty()) continue;
                code = gc ? wii::gameCubeCodeFromHeader(head.data(), head.size())
                          : wii::codeFromHeader(head.data(), head.size());
                std::fprintf(stderr, "[%s] %s: RomM has no code; read %s off the file\n", tag,
                             g.name.c_str(), code.empty() ? "none" : code.c_str());
            }
            wii::rememberCode(g.id, code);
        }
        if (!code.empty()) g.titleId = wii::titleIdOf(code);
    }
}

// A Wii U game's product code, which RomM does not have: remembered, else read
// off the end of its `.wua` in a few ranges (wiiu.h). Only a `.wua`: the format
// this console takes for Wii U. EVERY GAME WHOSE CODE IS NOT READ SAYS WHY,
// once a run: without a code it greys as needing the GamePad, and a report
// should show which games and why (#863).
void Client::fillWiiUCode(Game& g) const {
    bool known = false;
    std::string code = wiiu::rememberedCode(g.id, &known);
    if (!known) {
        uint64_t size = 0;
        ReadAt read;
        std::string why;
        bool again = false;
        if (!codeFile(g, true, &size, &read, &why, &again)) {
            if (firstTelling(g.id))
                std::fprintf(stderr, "[wiiu] %s: no product code, %s%s\n", g.name.c_str(),
                             why.c_str(), again ? "; asked again" : "");
            // A folder with no `.wua` was listed, and that is an answer; a
            // loose file's name is asked again at no cost.
            if (!again && g.multiFile) wiiu::rememberCode(g.id, "");
            return;
        }
        bool failed = false;
        code = wiiu::codeFromWua(size, [&](uint64_t off, size_t n) {
            std::vector<uint8_t> got = read(off, n);
            if (got.size() != n) failed = true;
            return got;
        });
        // A failed read is not an answer: asked again next time.
        if (failed && code.empty()) {
            if (firstTelling(g.id))
                std::fprintf(stderr, "[wiiu] %s: no product code, its file could not be "
                                     "read; asked again\n", g.name.c_str());
            return;
        }
        wiiu::rememberCode(g.id, code);
        std::fprintf(stderr, "[wiiu] %s: read %s off the file\n", g.name.c_str(),
                     code.empty() ? "no product code" : code.c_str());
    }
    g.productCode = code;
}

// Whether an Xbox 360 game plays in Xenia's Kinect build, by its own mark
// (xex.h, #890): remembered, else read off its file in a few ranges. A game
// not read yet shows as an ordinary one, and Play reads it again off the disk
// (launch_routes.cpp, pickKinect).
void Client::fillKinectTitle(Game& g) const {
    bool known = false;
    std::string title = cab::xex::rememberedKinectTitle(g.id, &known);
    if (!known) {
        uint64_t size = 0;
        ReadAt read;
        std::string why;
        bool again = false;
        if (!codeFile(g, false, &size, &read, &why, &again)) {
            if (firstTelling(g.id))
                std::fprintf(stderr, "[xbox360] %s: not read for a Kinect, %s%s\n",
                             g.name.c_str(), why.c_str(), again ? "; asked again" : "");
            if (!again) cab::xex::rememberKinectTitle(g.id, "");
            return;
        }
        bool failed = false;
        cab::xex::Header h;
        const bool read360 = cab::xex::gameHeader(size, [&](uint64_t off, size_t n) {
            std::vector<uint8_t> got = read(off, n);
            if (got.size() != n) failed = true;
            return got;
        }, &h);
        // A failed read is not an answer: asked again next time.
        if (failed) {
            if (firstTelling(g.id))
                std::fprintf(stderr, "[xbox360] %s: its file could not be read for a Kinect; "
                                     "asked again\n", g.name.c_str());
            return;
        }
        title = read360 ? cab::xex::kinectTitle(h) : std::string();
        cab::xex::rememberKinectTitle(g.id, title);
        std::fprintf(stderr, "[xbox360] %s: %s\n", g.name.c_str(),
                     !read360        ? "no Xbox 360 program in its file to read"
                     : title.empty() ? "needs no Kinect"
                                     : "needs a Kinect");
    }
    g.kinectTitle = title;
}

}  // namespace romm
