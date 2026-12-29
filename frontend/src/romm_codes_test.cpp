// `--game-codes-test` (#863, romm.h's codesTest): the codes the console reads
// off a Wii, GameCube or Wii U game's file when RomM has none, and whether an
// Xbox 360 game needs a Kinect
// (romm_codes.cpp), against a stand-in RomM on loopback inside the test and
// no other network. A game in a folder is read off its own game file, by its
// id, never off the zip RomM makes of the folder; a one-file game still off
// its own path; an answer is remembered, and the Wii's old list of answers,
// which held "none" for every folder game, is dropped. The stand-in answers
// a game's entry with the fields of RomM 5.5's that are read here, and
// serves byte ranges as RomM does.

#include "romm.h"

#include "storage.h"
#include "wii.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace romm {

namespace {

void putBe(std::vector<uint8_t>& v, size_t at, uint64_t x, int n) {
    for (int i = n - 1; i >= 0; --i, x >>= 8) v[at + i] = static_cast<uint8_t>(x & 0xFF);
}

// A `.wua` (wiiu.h) with one title whose meta.xml names `code`: one 64 KiB
// block stored as it is, its one record, the names and the tree, the footer.
std::vector<uint8_t> wuaOf(const std::string& code) {
    const std::string xml = "<?xml version=\"1.0\"?><menu><product_code type=\"string\" "
                            "length=\"32\">WUP-N-" + code + "</product_code></menu>";
    const uint64_t block = 64 * 1024;
    std::vector<uint8_t> names;
    auto name = [&](const std::string& s) {
        const uint32_t at = static_cast<uint32_t>(names.size());
        names.push_back(static_cast<uint8_t>(s.size()));
        names.insert(names.end(), s.begin(), s.end());
        return at;
    };
    const uint32_t title = name("0005000010180700_v0"), meta = name("meta"), file = name("meta.xml");
    std::vector<uint8_t> v(block, 0);
    std::memcpy(v.data(), xml.data(), xml.size());
    const uint64_t recOff = v.size();
    v.resize(recOff + 40, 0);
    putBe(v, recOff + 8, block - 1, 2);   // the whole block: stored, not compressed
    const uint64_t namesOff = v.size();
    v.insert(v.end(), names.begin(), names.end());
    const uint64_t treeOff = v.size();
    const uint32_t entries[4][4] = {{0x7FFFFFFFu, 1, 1, 0},
                                    {title, 2, 1, 0},
                                    {meta, 3, 1, 0},
                                    {0x80000000u | file, 0, static_cast<uint32_t>(xml.size()), 0}};
    v.resize(treeOff + sizeof entries, 0);
    for (int e = 0; e < 4; ++e)
        for (int k = 0; k < 4; ++k) putBe(v, treeOff + e * 16 + k * 4, entries[e][k], 4);
    const uint64_t footer = v.size();
    v.resize(footer + 144, 0);
    const uint64_t sections[4][2] = {{0, block}, {recOff, 40}, {namesOff, names.size()},
                                     {treeOff, sizeof entries}};
    for (int s = 0; s < 4; ++s) {
        putBe(v, footer + s * 16, sections[s][0], 8);
        putBe(v, footer + s * 16 + 8, sections[s][1], 8);
    }
    putBe(v, footer + 128, v.size(), 8);
    putBe(v, footer + 136, 0x61bf3a01u, 4);
    putBe(v, footer + 140, 0x169f52d6u, 4);
    return v;
}

// A Wii or GameCube disc's first 64 KiB: its code, and the system's magic.
std::vector<uint8_t> discOf(const std::string& code, bool gameCube) {
    std::vector<uint8_t> v(64 * 1024 + 512, 0);
    std::memcpy(v.data(), code.data(), 4);
    if (gameCube) putBe(v, 0x1C, 0xC2339F3Du, 4);
    else putBe(v, 0x18, 0x5D1C9EA3u, 4);
    return v;
}

// What RomM makes of a folder: a zip, its first file's header at the start.
std::vector<uint8_t> zipOfFolder() {
    std::vector<uint8_t> v(70 * 1024, 0x55);
    std::memcpy(v.data(), "PK\x03\x04", 4);
    return v;
}

struct File {
    int id;
    std::string name;
    std::string category;
    bool topLevel;
    std::vector<uint8_t> bytes;
};

struct Rom {
    std::string slug, fsName;
    bool folder = false;
    std::vector<uint8_t> bytes;   // a one-file game's, or the folder's zip
    std::vector<File> files;
};

struct StandIn {
    int fd = -1;
    int port = 0;
    std::thread th;
    std::vector<std::thread> answering;
    std::atomic<bool> stop{false};
    std::mutex m;   // guards the rest
    std::map<int, Rom> roms;
    std::vector<std::string> asked;   // every path, as it came

    std::string address() const { return "127.0.0.1:" + std::to_string(port); }

    bool open() {
        fd = ::socket(AF_INET, SOCK_STREAM, 0);
        if (fd < 0) return false;
        const int yes = 1;
        setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof yes);
        sockaddr_in a{};
        a.sin_family = AF_INET;
        a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        socklen_t len = sizeof a;
        if (bind(fd, reinterpret_cast<sockaddr*>(&a), sizeof a) != 0 || listen(fd, 16) != 0 ||
            getsockname(fd, reinterpret_cast<sockaddr*>(&a), &len) != 0)
            return false;
        port = ntohs(a.sin_port);
        th = std::thread([this] {
            while (!stop) {
                pollfd p{fd, POLLIN, 0};
                if (poll(&p, 1, 20) <= 0) continue;
                const int c = accept(fd, nullptr, nullptr);
                if (c >= 0) answering.emplace_back([this, c] { answer(c); });
            }
        });
        return true;
    }

    std::string entry(int id, const Rom& r) {
        std::string files = "[";
        for (const File& f : r.files) {
            if (files.size() > 1) files += ",";
            files += "{\"id\":" + std::to_string(f.id) + ",\"file_name\":\"" + f.name +
                     "\",\"file_size_bytes\":" + std::to_string(f.bytes.size()) +
                     ",\"category\":" + (f.category.empty() ? "null" : "\"" + f.category + "\"") +
                     ",\"is_top_level\":" + (f.topLevel ? "true" : "false") + "}";
        }
        files += "]";
        size_t size = r.bytes.size();
        if (r.folder) {
            size = 0;
            for (const File& f : r.files) size += f.bytes.size();
        }
        return "{\"id\":" + std::to_string(id) + ",\"platform_slug\":\"" + r.slug +
               "\",\"name\":\"" + r.fsName + "\",\"fs_name\":\"" + r.fsName +
               "\",\"fs_size_bytes\":" + std::to_string(size) +
               ",\"has_multiple_files\":false,\"has_nested_single_file\":" +
               (r.folder ? "true" : "false") + ",\"title_id\":null,\"files\":" + files + "}";
    }

    void answer(int c) {
        std::string in;
        char buf[4096];
        while (!stop && in.find("\r\n\r\n") == std::string::npos) {
            pollfd p{c, POLLIN, 0};
            if (poll(&p, 1, 20) <= 0) continue;
            const ssize_t n = ::recv(c, buf, sizeof buf, 0);
            if (n <= 0) break;
            in.append(buf, static_cast<size_t>(n));
        }
        const size_t sp = in.find(' '), sp2 = in.find(' ', sp + 1);
        const std::string path =
            sp == std::string::npos || sp2 == std::string::npos ? "" : in.substr(sp + 1, sp2 - sp - 1);
        long from = -1, to = -1;
        if (const size_t r = in.find("Range: bytes="); r != std::string::npos)
            std::sscanf(in.c_str() + r + 13, "%ld-%ld", &from, &to);
        int status = 404;
        std::string type = "application/json";
        std::string body;
        {
            std::lock_guard<std::mutex> lk(m);
            asked.push_back(path);
            const std::string prefix = "/api/roms/";
            if (path == "/api/heartbeat") {
                status = 200;
                body = R"({"SYSTEM":{"VERSION":"5.5.2"}})";
            } else if (path.rfind(prefix, 0) == 0) {
                const int id = std::atoi(path.c_str() + prefix.size());
                const size_t content = path.find("/content/");
                const auto it = roms.find(id);
                if (it != roms.end() && content == std::string::npos) {
                    status = 200;
                    body = entry(id, it->second);
                } else if (it != roms.end()) {
                    const std::vector<uint8_t>* bytes = &it->second.bytes;
                    if (const size_t q = path.find("?file_ids="); q != std::string::npos) {
                        bytes = nullptr;
                        const int fid = std::atoi(path.c_str() + q + 10);
                        for (const File& f : it->second.files)
                            if (f.id == fid) bytes = &f.bytes;
                    }
                    if (bytes) {
                        type = "application/octet-stream";
                        long last = static_cast<long>(bytes->size()) - 1;
                        if (from >= 0 && to > last) to = last;
                        if (from >= 0 && from <= to) {
                            status = 206;
                            body.assign(bytes->begin() + from, bytes->begin() + to + 1);
                        } else {
                            status = 200;
                            body.assign(bytes->begin(), bytes->end());
                        }
                    }
                }
            }
        }
        const std::string head = "HTTP/1.1 " + std::to_string(status) + " x\r\nContent-Type: " +
                                 type + "\r\nContent-Length: " + std::to_string(body.size()) +
                                 "\r\nConnection: close\r\n\r\n";
        ::send(c, head.data(), head.size(), MSG_NOSIGNAL);
        ::send(c, body.data(), body.size(), MSG_NOSIGNAL);
        ::close(c);
    }

    // The paths asked since the last call, and forgets them.
    std::vector<std::string> taken() {
        std::lock_guard<std::mutex> lk(m);
        std::vector<std::string> out;
        out.swap(asked);
        return out;
    }

    void close() {
        stop = true;
        if (th.joinable()) th.join();
        for (std::thread& t : answering)
            if (t.joinable()) t.join();
        if (fd >= 0) ::close(fd);
    }
};

bool anyStartsWith(const std::vector<std::string>& paths, const std::string& start) {
    for (const std::string& p : paths)
        if (p.rfind(start, 0) == 0) return true;
    return false;
}

}  // namespace

int codesTest() {
    int failures = 0;
    auto check = [&](bool ok, const std::string& what) {
        std::printf("  %s  %s\n", ok ? "ok  " : "FAIL", what.c_str());
        if (!ok) ++failures;
    };

    char root[] = "/tmp/cabinetos-codes-XXXXXX";
    if (!mkdtemp(root)) return 1;
    const std::string r = root;
    storage::setRoot(r);
    setenv("HOME", (r + "/home").c_str(), 1);
    setenv("CABINETOS_DRIVES", (r + "/drives").c_str(), 1);
    std::string err;
    if (!storage::ensureTree(&err)) {
        std::fprintf(stderr, "[codes] scratch root unusable: %s\n", err.c_str());
        return 1;
    }
    // The Wii's list as a console before #863 kept it: "none" for game 3, a
    // folder, read off the folder's zip.
    {
        FILE* old = std::fopen((storage::configDir() + "/wii-codes.txt").c_str(), "w");
        if (old) {
            std::fputs("3 -\n", old);
            std::fclose(old);
        }
    }

    StandIn romm;
    if (!romm.open()) {
        check(false, "a stand-in RomM on loopback");
        return failures;
    }
    // A Wii U game in its own folder with its manual, as RomM's upload makes
    // one; a loose one; a Wii and a GameCube game in folders, each beside a
    // smaller file at the top; a Wii U folder with no `.wua` in it.
    romm.roms[1] = {"wiiu", "Shovel Knight", true, zipOfFolder(),
                    {{11, "Shovel Knight.wua", "game", true, wuaOf("WKNE")},
                     {12, "Shovel Knight.pdf", "manual", false, std::vector<uint8_t>(900, 1)}}};
    romm.roms[2] = {"wiiu", "Hyrule Warriors.wua", false, wuaOf("BWPE"), {}};
    romm.roms[3] = {"wii", "Mario Kart Wii", true, zipOfFolder(),
                    {{31, "Mario Kart Wii.rvz", "game", true, discOf("RMCE", false)},
                     {32, "readme.txt", "", true, std::vector<uint8_t>(300, 'x')}}};
    romm.roms[4] = {"ngc", "Wind Waker", true, zipOfFolder(),
                    {{41, "Wind Waker.iso", "game", true, discOf("GZLE", true)},
                     {42, "Wind Waker.nfo", "game", true, std::vector<uint8_t>(500, 'n')}}};
    romm.roms[5] = {"wiiu", "Not A Game", true, zipOfFolder(),
                    {{51, "Not A Game.iso", "game", true, std::vector<uint8_t>(4096, 2)}}};

    // An Xbox 360 game that needs a Kinect, and one that does not.
    auto xexOf = [](uint32_t title, uint32_t system) {
        std::vector<uint8_t> v(0x300, 0);
        std::memcpy(v.data(), "XEX2", 4);
        putBe(v, 0x14, 2, 4);
        putBe(v, 0x18, 0x30100, 4);
        putBe(v, 0x1C, system, 4);
        putBe(v, 0x20, 0x40006, 4);
        putBe(v, 0x24, 0x200, 4);
        putBe(v, 0x20C, title, 4);
        return v;
    };
    romm.roms[6] = {"xbox360", "Joy Ride.xex", false, xexOf(0x4D5308A4, 0x40), {}};
    romm.roms[7] = {"xbox360", "Halo 3.xex", false, xexOf(0x4D5307E6, 0), {}};

    Client client;
    if (!client.setAddress(romm.address(), &err)) {
        check(false, "the client reaches the stand-in: " + err);
        romm.close();
        return failures;
    }
    auto fetch = [&](int id) {
        Game g;
        std::string ferr;
        if (!client.fetchGame(id, &g, &ferr)) std::printf("        game %d: %s\n", id, ferr.c_str());
        return g;
    };

    romm.taken();
    Game g = fetch(1);
    std::vector<std::string> asked = romm.taken();
    check(g.productCode == "WKNE",
          "a Wii U game in a folder: its code read off its .wua (got \"" + g.productCode + "\")");
    check(anyStartsWith(asked, "/api/roms/1/content/Shovel%20Knight.wua?file_ids=11") &&
              !anyStartsWith(asked, "/api/roms/1/content/Shovel%20Knight?") &&
              !anyStartsWith(asked, "/api/roms/1/content/Shovel%20Knight.pdf"),
          "read by the .wua's own id, never the folder's zip or its manual");

    g = fetch(2);
    check(g.productCode == "BWPE", "a loose Wii U game: read off its own path as before (got \"" +
                                       g.productCode + "\")");

    g = fetch(3);
    check(wii::codeFromTitleId(g.titleId) == "RMCE",
          "a Wii game in a folder: its code read off its disc (got \"" +
              wii::codeFromTitleId(g.titleId) + "\")");
    check(!storage::exists(storage::configDir() + "/wii-codes.txt"),
          "the Wii's old list, with \"none\" for that folder game, is gone");

    g = fetch(4);
    check(wii::codeFromTitleId(g.titleId) == "GZLE",
          "a GameCube game in a folder: its code read off its disc, not the smaller file "
          "beside it (got \"" + wii::codeFromTitleId(g.titleId) + "\")");

    g = fetch(5);
    asked = romm.taken();
    check(g.productCode.empty() && !anyStartsWith(asked, "/api/roms/5/content/"),
          "a Wii U folder with no .wua: no code, and no file read");

    g = fetch(6);
    check(g.kinectTitle == "4D5308A4",
          "an Xbox 360 game that needs a Kinect is told by its own mark (got \"" +
              g.kinectTitle + "\")");
    check(fetch(7).kinectTitle.empty(), "and one that does not is an ordinary game");
    romm.taken();

    for (int id : {1, 3, 4, 5, 6, 7}) fetch(id);
    asked = romm.taken();
    check(!anyStartsWith(asked, "/api/roms/1/content/") &&
              !anyStartsWith(asked, "/api/roms/3/content/") &&
              !anyStartsWith(asked, "/api/roms/4/content/") &&
              !anyStartsWith(asked, "/api/roms/6/content/") &&
              !anyStartsWith(asked, "/api/roms/7/content/") &&
              asked.size() == 6,
          "asked again, every answer is remembered: only the six entries are fetched (" +
              std::to_string(asked.size()) + " requests)");

    romm.close();
    if (std::system(("rm -rf " + r).c_str()) != 0) std::printf("\n  (could not remove %s)\n", root);
    std::printf("\n%s (%d failure%s)\n", failures ? "FAILED" : "all good", failures,
                failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}

}  // namespace romm
