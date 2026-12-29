// `--convert-test` (#877, convert.h): a game in a format this console cannot
// open, through RomM's converter. The list; what the two settings say, on, off
// and missing, and what they grey; and the launch worker (launch_routes.cpp)
// fetching one converted, against a stand-in RomM on loopback inside the test
// and no other network: converted while the console waits, refused, stopped,
// played again with nothing fetched, changed on the server, and one file of a
// folder. The stand-in answers as RomM 5.5.2 did on the write-test server.

#include "convert.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "cache.h"
#include "catalog.h"
#include "fileio.h"
#include "launch.h"
#include "library.h"
#include "ncch.h"
#include "romm_internal.h"
#include "standalone.h"
#include "storage.h"

namespace convert {
namespace {

// A RomM with one game, whose content answers are given one by one.
struct StandIn {
    struct Answer {
        int status;
        std::string body;
    };
    int fd = -1;
    int port = 0;
    std::thread th;
    std::vector<std::thread> answering;
    std::atomic<bool> stop{false};
    std::mutex m;   // guards the rest
    std::string heartbeat = R"({"SYSTEM":{"VERSION":"5.5.2"},"CONVERTO":{"ENABLED":true}})";
    std::string config = R"({"CONVERTO":{"download_conversion_enabled":true}})";
    std::string files;                  // the game's `files`, for a folder
    std::deque<Answer> content;         // the last one stays
    std::vector<std::string> fetched;   // every content path asked

    bool open() {
        fd = ::socket(AF_INET, SOCK_STREAM, 0);
        if (fd < 0) return false;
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
        Answer out{404, "{}"};
        {
            std::lock_guard<std::mutex> lk(m);
            if (path == "/api/heartbeat") {
                out = {200, heartbeat};
            } else if (path == "/api/config") {
                out = config.empty() ? out : Answer{200, config};
            } else if (path.find("/content/") != std::string::npos && path.rfind("/api/roms/", 0) == 0) {
                fetched.push_back(path);
                if (!content.empty()) out = content.front();
                if (content.size() > 1) content.pop_front();
            } else if (path == "/api/roms/9") {
                out = {200, R"({"id":9,"files":[)" + files + "]}"};
            }
        }
        const std::string head = "HTTP/1.1 " + std::to_string(out.status) +
                                 " x\r\nContent-Length: " + std::to_string(out.body.size()) +
                                 "\r\nConnection: close\r\n\r\n";
        ::send(c, head.data(), head.size(), MSG_NOSIGNAL);
        ::send(c, out.body.data(), out.body.size(), MSG_NOSIGNAL);
        ::close(c);
    }

    void answers(std::deque<Answer> next) {
        std::lock_guard<std::mutex> lk(m);
        content = std::move(next);
        fetched.clear();
    }
    std::vector<std::string> asked() {
        std::lock_guard<std::mutex> lk(m);
        return fetched;
    }
    void says(const std::string& beat, const std::string& conf) {
        std::lock_guard<std::mutex> lk(m);
        heartbeat = beat;
        config = conf;
    }

    void close() {
        stop = true;
        if (th.joinable()) th.join();
        for (std::thread& t : answering)
            if (t.joinable()) t.join();
        if (fd >= 0) ::close(fd);
    }
};

int64_t sizeOf(const std::string& path) {
    struct stat st;
    return ::stat(path.c_str(), &st) == 0 && S_ISREG(st.st_mode) ? st.st_size : -1;
}

romm::Game gameOf(int id, const char* slug, const char* file, int64_t size) {
    romm::Game g;
    g.id = id;
    g.platformSlug = slug;
    g.platformFsSlug = slug;
    g.name = "Test Game";
    g.fsName = file;
    g.sizeBytes = size;
    return g;
}

}  // namespace

int test() {
    int failures = 0;
    auto check = [&](bool ok, const std::string& what) {
        std::printf("  %s  %s\n", ok ? "ok  " : "FAIL", what.c_str());
        if (!ok) ++failures;
    };

    char root[] = "/tmp/cabinetos-convert-XXXXXX";
    if (!mkdtemp(root)) return 1;
    const std::string r = root;
    storage::setRoot(r);
    setenv("HOME", (r + "/home").c_str(), 1);
    setenv("CABINETOS_DRIVES", (r + "/drives").c_str(), 1);
    std::string err;
    if (!storage::ensureTree(&err)) {
        std::fprintf(stderr, "[convert] scratch root unusable: %s\n", err.c_str());
        return 1;
    }
    const std::string cores = r + "/cores";
    cab::writeBytes(cores + "/" + catalog::coreFileName("azahar"), std::string("core"));
    cab::writeBytes(cores + "/" + catalog::coreFileName("ppsspp"), std::string("core"));
    catalog::setCoreDirectory(cores.c_str());

    std::printf("The list\n");
    check(formatFor("switch", "A.nsz") == "nsp" && formatFor("switch", "A.XCZ") == "xci" &&
              formatFor("3ds", "A.cia") == "cci" && formatFor("psp", "A.zso") == "iso",
          "a Switch NSZ and XCZ, a 3DS CIA and a PSP ZSO each have a format to ask for");
    check(formatFor("switch", "A.nsp").empty() && formatFor("3ds", "A.zcci").empty() &&
              formatFor("psp", "A.cso").empty() && formatFor("ps2", "A.zso").empty() &&
              formatFor("psp", "A.dax").empty() && formatFor("3ds", "A.zcia").empty() &&
              formatFor("3ds", "A.cia.7z").empty() && formatFor("switch", ".nsz").empty(),
          "what plays as it is, the same ending on another system, and what nothing converts "
          "have none");
    check(nameAs("Game v1.0 (USA).nsz", "nsp") == "Game v1.0 (USA).nsp",
          "the converted file keeps the name, with the new ending");
    {
        std::vector<romm::RomFile> files(3);
        files[0].fileName = "Small.nsz";
        files[0].sizeBytes = 10;
        files[1].fileName = "Big.nsz";
        files[1].sizeBytes = 20;
        files[2].fileName = "readme.txt";
        files[2].sizeBytes = 99;
        const romm::RomFile* f = pick(files, "switch", "nsp|xci");
        check(f && f->fileName == "Big.nsz", "a folder's largest file on the list is converted");
        files[2].fileName = "Game.nsp";
        check(!pick(files, "switch", "nsp|xci"),
              "and none is when one beside it plays as it is");
    }

    std::printf("What RomM's settings say\n");
    romm::Heartbeat hb;
    check(romm::readHeartbeat(R"({"SYSTEM":{"VERSION":"5.5.2"},"CONVERTO":{"ENABLED":true}})", &hb) &&
              hb.converter,
          "a heartbeat with its converter on");
    check(romm::readHeartbeat(R"({"SYSTEM":{"VERSION":"5.5.2"},"CONVERTO":{"ENABLED":false}})", &hb) &&
              !hb.converter,
          "off");
    check(romm::readHeartbeat(R"({"SYSTEM":{"VERSION":"5.4.1"}})", &hb) && !hb.converter,
          "and none, as an older RomM's");
    bool allowed = true;
    check(romm::readConversionAllowed(R"({"CONVERTO":{"download_conversion_enabled":true}})", &allowed) &&
              allowed &&
              romm::readConversionAllowed(R"({"CONVERTO":{"download_conversion_enabled":false}})",
                                          &allowed) &&
              !allowed && romm::readConversionAllowed(R"({"EXCLUDED":[]})", &allowed) && !allowed,
          "a config that allows it, forbids it, and does not say");

    const romm::Game cia = gameOf(4, "3ds", "Game.cia", 700);
    auto greyed = [&](const romm::Game& g) -> std::string {
        const catalog::Coverage c = catalog::coverageFor(g);
        if (c.support == catalog::Support::Playable) return "plays";
        return catalog::shownGreyed(c.support) && c.reason ? c.reason : "not shown";
    };
    check(!on() && greyed(cia) == kNeedsConversion,
          "before any server has been heard, a CIA is greyed and says what it needs");

    StandIn server;
    if (!server.open()) {
        check(false, "a stand-in RomM on loopback");
        return 1;
    }
    const std::string kOn = R"({"SYSTEM":{"VERSION":"5.5.2"},"CONVERTO":{"ENABLED":true}})";
    const std::string kOff = R"({"SYSTEM":{"VERSION":"5.5.2"},"CONVERTO":{"ENABLED":false}})";
    const std::string kAllowed = R"({"CONVERTO":{"download_conversion_enabled":true}})";
    const std::string kNotAllowed = R"({"CONVERTO":{"download_conversion_enabled":false}})";
    romm::Client client;
    auto hear = [&](const std::string& beat, const std::string& conf) {
        server.says(beat, conf);
        std::string e;
        const bool ok = client.setAddress("127.0.0.1:" + std::to_string(server.port), &e);
        remember();
        return ok;
    };
    const std::string note = storage::configDir() + "/romm-converts";
    auto noted = [&] {
        const std::vector<uint8_t> b = cab::readBytes(note);
        return std::string(b.begin(), b.end());
    };
    check(hear(kOn, kAllowed) && on() && greyed(cia) == "plays" && noted() == "on\n",
          "both settings on: it plays, and the console keeps that for a start with no server");
    check(greyed(gameOf(5, "3ds", "Game.zcia", 700)) == ncch::kCannotPlayCia &&
              greyed(gameOf(5, "3ds", "Game.cia.7z", 700)) == ncch::kCannotPlayCia &&
              greyed(gameOf(5, "3ds", "Game.3ds", 700)) == "plays",
          "a CIA nothing converts is greyed for what it is, and a cartridge dump plays");
    check(hear(kOn, "") && on(), "a config that did not answer changes nothing");
    check(hear(kOn, kNotAllowed) && !on() && greyed(cia) == kNeedsConversion && noted() == "off\n",
          "download conversion turned off greys it again");
    check(hear(kOff, kAllowed) && !on(), "and so does the converter turned off");
    check(greyed(gameOf(6, "psp", "Game.zso", 700)) == kNeedsConversion &&
              greyed(gameOf(6, "psp", "Game.iso", 700)) == "plays",
          "a PSP ZSO is greyed by the same rule, and an ISO is not");

    std::printf("RomM's answers\n");
    hear(kOn, kAllowed);
    const std::string made(3000, 'c'), madeAgain(5000, 'd'), raw(700, 'r');
    const std::string dest = r + "/fetched.nsp";
    auto fetchNow = [&](std::deque<StandIn::Answer> answers, const romm::Client::ProgressFn& on,
                        int askAgainMs = 100) {
        ::unlink(dest.c_str());
        server.answers(std::move(answers));
        return fetch(client, "/api/roms/8/content/G.nsz?format=nsp", dest, on, &err, askAgainMs);
    };
    int64_t before = -1, total = 0;
    const auto watch = [&](int64_t got, int64_t all) {
        if (all == 0) before = got;
        total = std::max(total, all);
        return true;
    };
    check(fetchNow({{202, ""}, {202, ""}, {200, made}}, watch) == Fetched::Done &&
              sizeOf(dest) == 3000 && server.asked().size() == 3 && before == 0 && total == 3000,
          "still converting twice, then the file: asked three times, and only the file is saved");
    total = 0;
    check(fetchNow({{202, ""}, {406, R"({"detail":"Failed to convert the file to nsp"})"}}, watch) ==
                  Fetched::Refused &&
              sizeOf(dest) == -1 && sizeOf(dest + ".part") == -1 && total == 0,
          "still converting, then refused: nothing is saved, nor counted as a download");
    check(fetchNow({{500, "no"}}, watch) == Fetched::Failed && sizeOf(dest) == -1,
          "any other answer is a failure");
    {
        const auto began = std::chrono::steady_clock::now();
        const auto stopSoon = [&](int64_t, int64_t) {
            return std::chrono::steady_clock::now() - began < std::chrono::milliseconds(250);
        };
        check(fetchNow({{202, ""}}, stopSoon, 5000) == Fetched::Stopped && sizeOf(dest) == -1 &&
                  std::chrono::steady_clock::now() - began < std::chrono::seconds(2),
              "stopped while RomM converts, it ends at once");
    }

    std::printf("Pressing Play\n");
    storage::User me;
    me.id = 7;
    me.name = "convert-test";
    const cab::standalone::Emulator* eden = cab::standalone::find("eden");
    // What beginLaunch does before its worker, as far as the worker needs it.
    auto play = [&](LaunchJob& job, const romm::Game& g) {
        cache::rememberGame(g.id, gameRecordJson(g));
        const cache::Placement p = cache::dedupe(g.id, sizeHere(g));
        job.title = g.name;
        job.romId = g.id;
        job.platformSlug = g.platformSlug;
        job.platformFsSlug = g.platformFsSlug;
        job.coreName = "eden";
        job.location = r;
        job.entryPath = p.present ? p.entryPath
                                  : cache::entryPathFor(r, g.platformFsSlug, g.id, g.name, false);
        launchWorker(job, client, g.id, 0, g.platformSlug, g.platformFsSlug, g.fsName, eden,
                     job.entryPath, r, eden->extensions, false, g.sizeBytes, g.multiFile, me);
    };
    const std::string at = storage::cacheDir(r) + "/switch/8 - Test Game";
    romm::Game nsz = gameOf(8, "switch", "Test Game.nsz", 700);
    // What a console from before this change left: the NSZ, which Eden could
    // not start.
    cab::writeBytes(at + ".nsz", raw);
    {
        LaunchJob job;
        server.answers({{200, made}});
        play(job, nsz);
        const auto asked = server.asked();
        check(job.stage == LaunchJob::Stage::Ready && job.romPath == at + ".nsp" &&
                  sizeOf(at + ".nsp") == 3000 && job.converts && asked.size() == 1 &&
                  asked[0] == "/api/roms/8/content/Test%20Game.nsz?format=nsp",
              "an NSZ comes down as an NSP, and that is what starts (" + job.romPath + ")");
        check(sizeOf(at + ".nsz") == -1, "the NSZ an earlier version left is gone");
        check(sizeHere(nsz) == 3000 && kept(8, "Test Game.nsz").from == 700,
              "its record holds both sizes");
    }
    {
        LaunchJob job;
        server.answers({{200, made}});
        play(job, nsz);
        check(job.stage == LaunchJob::Stage::Ready && job.romPath == at + ".nsp" &&
                  server.asked().empty() && !job.converts,
              "a second Play downloads nothing");
    }
    check(hear(kOff, kAllowed) && greyed(cia) == kNeedsConversion && !refusal(nsz),
          "with conversion turned off since, the copy that is here still plays");
    {
        romm::Game changed = nsz;
        changed.sizeBytes = 800;
        LaunchJob job;
        server.answers({{406, "{}"}});
        play(job, changed);
        check(job.stage == LaunchJob::Stage::Ready && server.asked().empty(),
              "even when the file has changed on a server that no longer converts");
    }
    hear(kOn, kAllowed);
    nsz.sizeBytes = 800;
    {
        LaunchJob job;
        server.answers({{200, madeAgain}});
        play(job, nsz);
        check(job.stage == LaunchJob::Stage::Ready && server.asked().size() == 1 &&
                  sizeOf(at + ".nsp") == 5000 && kept(8, "Test Game.nsz").from == 800,
              "a file changed on the server is converted again");
    }
    {
        const romm::Game other = gameOf(10, "switch", "Other.xcz", 700);
        LaunchJob job;
        server.answers({{406, "{}"}});
        play(job, other);
        check(job.stage == LaunchJob::Stage::Failed && job.message == kCouldNotConvert &&
                  kept(10, "Other.xcz").size == 0,
              "one RomM refuses says so (" + job.message + ")");
        LaunchJob stopped;
        server.answers({{202, ""}});
        std::thread presser([&] {
            for (int i = 0; i < 300 && stopped.stage != LaunchJob::Stage::Converting; ++i)
                ::usleep(10 * 1000);
            ::usleep(200 * 1000);
            stopped.cancel = true;
        });
        play(stopped, other);
        presser.join();
        check(stopped.stage == LaunchJob::Stage::Failed && stopped.message == "cancelled" &&
                  sizeOf(storage::cacheDir(r) + "/switch/10 - Test Game/Other.xci") == -1,
              "and one stopped while RomM converts it leaves nothing");
    }

    std::printf("A folder with an update\n");
    romm::Game folder = gameOf(9, "switch", "Folder Game", 900);
    folder.multiFile = true;
    server.files = R"({"id":91,"file_name":"Base.nsz","file_size_bytes":700,"category":"game","is_top_level":true},)"
                   R"({"id":92,"file_name":"Update.nsp","file_size_bytes":3000,"category":"update","is_top_level":false})";
    const std::string in = storage::cacheDir(r) + "/switch/9 - Test Game";
    {
        LaunchJob job;
        server.answers({{200, madeAgain}, {200, made}});
        play(job, folder);
        const auto asked = server.asked();
        check(job.stage == LaunchJob::Stage::Ready && job.romPath == in + "/Base.nsp" &&
                  sizeOf(in + "/Base.nsp") == 5000 && asked.size() == 2 &&
                  asked[0] == "/api/roms/9/content/Base.nsz?file_ids=91&format=nsp" &&
                  asked[1] == "/api/roms/9/content/Update.nsp?file_ids=92",
              "its NSZ is asked for converted, by its id, and its update as it is (" +
                  job.romPath + ", " + job.message + ")");
        check(sizeHere(folder) == 900 - 700 + 5000, "its size here counts the converted file");
        LaunchJob again;
        server.answers({{200, made}});
        play(again, folder);
        check(again.stage == LaunchJob::Stage::Ready && again.romPath == in + "/Base.nsp" &&
                  server.asked().empty(),
              "and a second Play downloads nothing");
    }
    storage::removeEntry(in);
    hear(kOff, kAllowed);
    {
        LaunchJob job;
        server.answers({{200, made}});
        play(job, folder);
        check(job.stage == LaunchJob::Stage::Failed && job.message == kNeedsConversion &&
                  server.asked().empty(),
              "with conversion off, Play says what it needs and nothing comes down");
    }

    server.close();
    storage::removeEntry(root);
    std::printf("%s\n", failures ? "convert test: FAILED" : "convert test: passed");
    return failures ? 1 : 0;
}

}  // namespace convert
