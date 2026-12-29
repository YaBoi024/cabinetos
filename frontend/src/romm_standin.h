// A stand-in RomM on loopback, for the self-tests that ask one for a library
// (--hidden-systems-test, --library-refresh-test): a few systems, games and
// collections, listed, filtered and paged as RomM 5.5.2 did on the
// maintainer's server. No other network.

#pragma once

#include <arpa/inet.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <string>
#include <thread>
#include <vector>

namespace rommstandin {

struct System {
    int id;
    const char* slug;
    const char* name;
};
struct Rom {
    int id;
    int system;
    std::string name;
    bool favorite = false;
    std::string played;   // RomM's time, or never
    std::string file{};   // its file's name, or the game's with .zip
};
struct Group {
    int id;
    std::string name;
    bool smart = false, favorite = false;
    std::vector<int> games;
};

// A RomM with a small library, which filters its lists as RomM does.
struct StandIn {
    std::vector<System> systems;
    std::vector<Rom> roms;
    std::vector<Group> groups;
    std::atomic<int> person{7};         // who is asking, and whose the collections are
    std::atomic<bool> idsFail{false};   // the hidden systems' games are not answered
    std::atomic<int> idsAsked{0};
    std::atomic<int> recentAsked{0};
    std::atomic<int> recentFailsFrom{-1};   // what was played, from this offset on, is not answered
    int fd = -1, port = 0;
    std::thread th;
    std::atomic<bool> stop{false};

    bool open() {
        fd = ::socket(AF_INET, SOCK_STREAM, 0);
        sockaddr_in a{};
        a.sin_family = AF_INET;
        a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        socklen_t len = sizeof a;
        if (fd < 0 || bind(fd, reinterpret_cast<sockaddr*>(&a), sizeof a) != 0 ||
            listen(fd, 16) != 0 || getsockname(fd, reinterpret_cast<sockaddr*>(&a), &len) != 0)
            return false;
        port = ntohs(a.sin_port);
        th = std::thread([this] {
            while (!stop) {
                pollfd p{fd, POLLIN, 0};
                if (poll(&p, 1, 20) <= 0) continue;
                if (const int c = accept(fd, nullptr, nullptr); c >= 0) answer(c);
            }
        });
        return true;
    }
    void close() {
        stop = true;
        if (th.joinable()) th.join();
        if (fd >= 0) ::close(fd);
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
        const size_t from = in.find(' ') + 1, to = in.find(' ', from);
        int status = 200;
        const std::string body = page(in.substr(from, to - from), &status);
        const std::string head = "HTTP/1.1 " + std::to_string(status) + " x\r\nContent-Length: " +
                                 std::to_string(body.size()) + "\r\nConnection: close\r\n\r\n";
        ::send(c, head.data(), head.size(), MSG_NOSIGNAL);
        ::send(c, body.data(), body.size(), MSG_NOSIGNAL);
        ::close(c);
    }

    // Every value a query gives a name, in order.
    static std::vector<std::string> values(const std::string& path, const std::string& name) {
        std::vector<std::string> out;
        for (size_t at = path.find('?'); at != std::string::npos; at = path.find('&', at + 1)) {
            const size_t end = path.find('&', at + 1);
            const std::string one = path.substr(at + 1, end == std::string::npos ? end : end - at - 1);
            if (one.rfind(name + "=", 0) == 0) out.push_back(one.substr(name.size() + 1));
        }
        return out;
    }
    static int number(const std::string& path, const std::string& name, int without) {
        const auto v = values(path, name);
        return v.empty() ? without : std::atoi(v.front().c_str());
    }

    std::string entry(const Rom& r) const {
        const auto s = std::find_if(systems.begin(), systems.end(),
                                    [&](const System& x) { return x.id == r.system; });
        const std::string id = std::to_string(r.id), system = std::to_string(r.system);
        return R"({"id":)" + id + R"(,"platform_id":)" + system + R"(,"platform_slug":")" + s->slug +
               R"(","platform_fs_slug":")" + s->slug + R"(","platform_display_name":")" + s->name +
               R"(","name":")" + r.name + R"(","fs_name":")" +
               (r.file.empty() ? r.name + ".zip" : r.file) + R"(","path_cover_small":"/assets/romm/resources/roms/)" + system + "/" + id +
               R"(/cover/small.png","updated_at":"2026-12-01T00:00:00+00:00","rom_user":{"last_played":)" +
               (r.played.empty() ? "null" : "\"" + r.played + "\"") + "}}";
    }

    std::string lists(bool smart) const {
        std::string out;
        for (const Group& g : groups) {
            if (g.smart != smart) continue;
            std::string ids, art;
            for (const int id : g.games) ids += (ids.empty() ? "" : ",") + std::to_string(id);
            for (const Rom& r : roms)
                if (std::count(g.games.begin(), g.games.end(), r.id))
                    art += std::string(art.empty() ? "" : ",") + "\"/assets/romm/resources/roms/" +
                           std::to_string(r.system) + "/" + std::to_string(r.id) + "/cover/small.png\"";
            out += (out.empty() ? "" : ",") + (R"({"id":)" + std::to_string(g.id)) +
                   R"(,"user_id":)" + std::to_string(person) + R"(,"owner_username":"me","name":")" + g.name + R"(","rom_count":)" +
                   std::to_string(g.games.size()) + R"(,"is_favorite":)" +
                   (g.favorite ? "true" : "false") + R"(,"path_cover_small":null,"path_covers_small":[)" +
                   art + R"(],"updated_at":"2026-12-01T00:00:00+00:00","rom_ids":[)" + ids + "]}";
        }
        return "[" + out + "]";
    }

    std::string page(const std::string& path, int* status) {
        const std::string at = path.substr(0, path.find('?'));
        if (at == "/api/heartbeat") return R"({"SYSTEM":{"VERSION":"5.5.2"}})";
        if (at == "/api/users/me") return R"({"id":)" + std::to_string(person) + "}";
        if (at == "/api/collections") return lists(false);
        if (at == "/api/collections/smart") return lists(true);
        if (at == "/api/platforms") {
            std::string out;
            for (const System& s : systems)
                out += (out.empty() ? "" : ",") + (R"({"id":)" + std::to_string(s.id)) +
                       R"(,"slug":")" + s.slug + R"(","fs_slug":")" + s.slug + R"(","name":")" +
                       s.name + R"(","rom_count":)" +
                       std::to_string(std::count_if(roms.begin(), roms.end(),
                                                    [&](const Rom& r) { return r.system == s.id; })) +
                       R"(,"updated_at":"2026-12-01T00:00:00+00:00"})";
            return "[" + out + "]";
        }
        if (at.rfind("/api/roms/", 0) == 0) {
            const int id = std::atoi(at.c_str() + 10);
            for (const Rom& r : roms)
                if (r.id == id) return entry(r);
        }
        if (at != "/api/roms") {
            *status = 404;
            return "{}";
        }
        const bool ids = values(path, "with_rom_id_index") == std::vector<std::string>{"true"};
        const bool recent = !values(path, "last_played").empty();
        idsAsked += ids;
        recentAsked += recent;
        const int failsFrom = recentFailsFrom;
        if ((ids && idsFail) || (recent && failsFrom >= 0 && number(path, "offset", 0) >= failsFrom)) {
            *status = 500;
            return "{}";
        }
        const auto systemsAsked = values(path, "platform_ids");
        const int plain = number(path, "collection_id", 0);
        const int smart = number(path, "smart_collection_id", 0);
        const auto words = values(path, "search_term");
        std::vector<const Rom*> found;
        for (const Rom& r : roms) {
            if (!systemsAsked.empty() && std::find(systemsAsked.begin(), systemsAsked.end(),
                                                   std::to_string(r.system)) == systemsAsked.end())
                continue;
            if (plain + smart > 0 && std::none_of(groups.begin(), groups.end(), [&](const Group& g) {
                    return g.id == plain + smart && g.smart == (smart > 0) &&
                           std::count(g.games.begin(), g.games.end(), r.id);
                }))
                continue;
            if (!words.empty() && r.name.find(words.front()) == std::string::npos) continue;
            if (recent && r.played.empty()) continue;
            if (!values(path, "favorite").empty() &&
                (!r.favorite || !values(path, "updated_after").empty()))
                continue;
            found.push_back(&r);
        }
        if (recent)
            std::stable_sort(found.begin(), found.end(),
                             [](const Rom* a, const Rom* b) { return a->played > b->played; });
        std::string items, index;
        const size_t first = static_cast<size_t>(number(path, "offset", 0));
        const size_t limit = static_cast<size_t>(number(path, "limit", 50));
        for (size_t i = first; i < found.size() && i < first + limit; ++i)
            items += (items.empty() ? "" : ",") + entry(*found[i]);
        if (ids)
            for (const Rom* r : found) index += (index.empty() ? "" : ",") + std::to_string(r->id);
        return R"({"items":[)" + items + R"(],"total":)" + std::to_string(found.size()) +
               R"(,"rom_id_index":[)" + index + "]}";
    }
};

}  // namespace rommstandin
