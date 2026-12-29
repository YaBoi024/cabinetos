#include "proc.h"

#include "cpus.h"

#include <dirent.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>

namespace proc {
namespace {

int64_t nowMs() {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return static_cast<int64_t>(ts.tv_sec) * 1000 + ts.tv_nsec / 1000000;
}

}  // namespace

Result run(const std::vector<std::string>& args, int timeoutSeconds) {
    return run(args, timeoutSeconds, nullptr);
}

Result run(const std::vector<std::string>& args, int timeoutSeconds,
           const std::atomic<bool>* cancel) {
    return run(args, timeoutSeconds, cancel, {});
}

Result run(const std::vector<std::string>& args, int timeoutSeconds,
           const std::atomic<bool>* cancel,
           const std::function<void(const std::string& line)>& onLine) {
    Result r;
    size_t handed = 0;   // how much of r.out has gone to onLine
    if (args.empty()) return r;

    // CLOSE-ON-EXEC (#483, FILES-14): a child another thread forked at this
    // moment inherited the write ends, and while it lived this run never saw
    // the end of its output and waited out its whole limit. The child's dup2
    // onto 1 and 2 below clears the flag on those two.
    int outPipe[2], errPipe[2];
    if (pipe2(outPipe, O_CLOEXEC) != 0) return r;
    if (pipe2(errPipe, O_CLOEXEC) != 0) {
        close(outPipe[0]);
        close(outPipe[1]);
        return r;
    }

    const pid_t pid = fork();
    if (pid < 0) {
        close(outPipe[0]); close(outPipe[1]);
        close(errPipe[0]); close(errPipe[1]);
        return r;
    }
    if (pid == 0) {
        // The child: a few dups and an exec, and nothing that can throw.
        // On every core, even when it was started from the game's thread.
        cpus::childOnAllCores();
        dup2(outPipe[1], STDOUT_FILENO);
        dup2(errPipe[1], STDERR_FILENO);
        close(outPipe[0]); close(outPipe[1]);
        close(errPipe[0]); close(errPipe[1]);
        const int devnull = open("/dev/null", O_RDONLY);
        if (devnull >= 0) { dup2(devnull, STDIN_FILENO); close(devnull); }

        std::vector<char*> argv;
        argv.reserve(args.size() + 1);
        for (const std::string& a : args) argv.push_back(const_cast<char*>(a.c_str()));
        argv.push_back(nullptr);
        execvp(argv[0], argv.data());
        _exit(127);   // execvp only returns on failure
    }

    close(outPipe[1]);
    close(errPipe[1]);

    // Read both pipes until they close or the deadline passes. The deadline
    // matters more than it looks: a join against a network that simply does not
    // answer will sit there, and a console that stops responding is worse than
    // one that says it could not join.
    const int64_t deadline = nowMs() + static_cast<int64_t>(timeoutSeconds) * 1000;
    struct pollfd fds[2] = {
        {outPipe[0], POLLIN, 0},
        {errPipe[0], POLLIN, 0},
    };
    bool open0 = true, open1 = true;
    while (open0 || open1) {
        const int64_t left = deadline - nowMs();
        if (left <= 0 || (cancel && cancel->load())) { r.timedOut = true; break; }
        fds[0].events = open0 ? POLLIN : 0;
        fds[1].events = open1 ? POLLIN : 0;
        const int n = poll(fds, 2, static_cast<int>(std::min<int64_t>(left, cancel ? 100 : 1000)));
        if (n < 0) {
            if (errno == EINTR) continue;
            break;
        }
        for (int i = 0; i < 2; ++i) {
            if (!(fds[i].revents & (POLLIN | POLLHUP | POLLERR))) continue;
            char buf[4096];
            const ssize_t got = read(fds[i].fd, buf, sizeof buf);
            if (got > 0) {
                (i == 0 ? r.out : r.err).append(buf, static_cast<size_t>(got));
                if (i == 0 && onLine)
                    for (size_t nl; (nl = r.out.find('\n', handed)) != std::string::npos;
                         handed = nl + 1)
                        onLine(r.out.substr(handed, nl - handed));
            } else {
                (i == 0 ? open0 : open1) = false;
            }
        }
    }
    close(outPipe[0]);
    close(errPipe[0]);

    if (r.timedOut) {
        kill(pid, SIGTERM);
        // A moment to go politely, then stop being polite. A wedged child left
        // behind becomes a zombie this process never reaps.
        for (int i = 0; i < 20; ++i) {
            int st = 0;
            if (waitpid(pid, &st, WNOHANG) == pid) return r;
            usleep(100000);
        }
        kill(pid, SIGKILL);
        int st = 0;
        waitpid(pid, &st, 0);
        return r;
    }

    int st = 0;
    if (waitpid(pid, &st, 0) == pid && WIFEXITED(st)) r.status = WEXITSTATUS(st);
    return r;
}

int spawn(const std::vector<std::string>& args, const std::string& logPath, int stdinFd) {
    if (args.empty()) return -1;
    const pid_t pid = fork();
    if (pid < 0) return -1;
    if (pid == 0) {
        setsid();
        // A separate emulator is not placed (cpus.h): every core.
        cpus::childOnAllCores();
        // NO CORE FILE, for it and all it starts (a Flatpak's sandbox keeps
        // the limit). Eden 0.2.1 crashes now and then as it closes a busy
        // game, and the system's copy of its memory (5 to 6 GB) held the
        // console up to 2 min before Home on a slow drive; with none, the
        // crash ends it in a third of a second. Measured on the A9,
        // 2026-11-22 (docs/decisions/2026-11-22-no-core-file-for-emulators.md).
        const struct rlimit noCore{0, 0};
        setrlimit(RLIMIT_CORE, &noCore);
        const int in = stdinFd >= 0 ? stdinFd : open("/dev/null", O_RDONLY);
        if (in >= 0) { dup2(in, STDIN_FILENO); close(in); }
        const int log = open(logPath.c_str(), O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC, 0644);
        if (log >= 0) {
            dup2(log, STDOUT_FILENO);
            dup2(log, STDERR_FILENO);
        }
        std::vector<char*> argv;
        argv.reserve(args.size() + 1);
        for (const std::string& a : args) argv.push_back(const_cast<char*>(a.c_str()));
        argv.push_back(nullptr);
        execvp(argv[0], argv.data());
        _exit(127);
    }
    return pid;
}

namespace {

struct Proc {
    int pid = 0;
    int parent = 0;
    std::string name;
};

// Every process's parent and name, from /proc/<pid>/stat. The name is in
// brackets and may itself contain spaces or brackets, so it is everything
// between the first '(' and the LAST ')'.
std::vector<Proc> everyProcess() {
    std::vector<Proc> all;
    DIR* d = opendir("/proc");
    if (!d) return all;
    while (dirent* e = readdir(d)) {
        const int pid = std::atoi(e->d_name);
        if (pid <= 0) continue;
        char path[64];
        std::snprintf(path, sizeof path, "/proc/%d/stat", pid);
        FILE* f = std::fopen(path, "r");
        if (!f) continue;
        char buf[512];
        const size_t n = std::fread(buf, 1, sizeof buf - 1, f);
        std::fclose(f);
        buf[n] = '\0';
        const char* open = std::strchr(buf, '(');
        const char* close = std::strrchr(buf, ')');
        if (!open || !close || close < open) continue;
        int parent = 0;
        char state = 0;
        if (std::sscanf(close + 1, " %c %d", &state, &parent) != 2) continue;
        all.push_back({pid, parent, std::string(open + 1, close)});
    }
    closedir(d);
    return all;
}

// The processes below `root`, a generation at a time, until `each` says
// true for one, which is returned; -1 when it never does.
int below(int root, const std::function<bool(const Proc&)>& each) {
    const std::vector<Proc> all = everyProcess();
    std::vector<int> frontier{root};
    while (!frontier.empty()) {
        std::vector<int> next;
        for (const Proc& p : all) {
            if (std::find(frontier.begin(), frontier.end(), p.parent) == frontier.end()) continue;
            if (each(p)) return p.pid;
            next.push_back(p.pid);
        }
        frontier = std::move(next);
    }
    return -1;
}

}  // namespace

int findDescendant(int root, const std::string& name) {
    return below(root, [&name](const Proc& p) { return name.empty() || p.name == name; });
}

std::vector<int> descendants(int root) {
    std::vector<int> out;
    below(root, [&out](const Proc& p) {
        out.push_back(p.pid);
        return false;
    });
    return out;
}

std::string trimmed(const std::string& s) {
    size_t b = 0, e = s.size();
    auto space = [](char c) { return c == ' ' || c == '\n' || c == '\r' || c == '\t'; };
    while (b < e && space(s[b])) ++b;
    while (e > b && space(s[e - 1])) --e;
    return s.substr(b, e - b);
}

std::vector<std::string> lines(const std::string& s) {
    std::vector<std::string> out;
    size_t start = 0;
    while (start <= s.size()) {
        const size_t nl = s.find('\n', start);
        if (nl == std::string::npos) {
            if (start < s.size()) out.push_back(s.substr(start));
            break;
        }
        out.push_back(s.substr(start, nl - start));
        start = nl + 1;
    }
    return out;
}

}  // namespace proc
