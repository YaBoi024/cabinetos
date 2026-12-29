#include "rollback.h"

#include "update.h"

#include <dirent.h>
#include <sys/stat.h>

#include <climits>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <vector>

#include "fileio.h"

namespace rollback {

namespace {

std::string g_root;    // before every path of the system's; "" on a console
std::string g_record = "/var/lib/cabinetos-update/rolled-back";

std::string textOf(const std::string& path) {
    const std::vector<uint8_t> b = cab::readToEnd(path);
    return std::string(b.begin(), b.end());
}

bool exists(const std::string& path) {
    struct stat st{};
    return ::stat(path.c_str(), &st) == 0;
}

// What follows `key` in `body`, to the end of the word.
std::string wordAfter(const std::string& body, const std::string& key) {
    const size_t at = body.find(key);
    if (at == std::string::npos) return "";
    const size_t from = at + key.size();
    return body.substr(from, body.find_first_of(" \n", from) - from);
}

// The deployment a kernel command line names (ostree=/ostree/boot.N/..., a
// chain of links), or "".
std::string deploymentOf(const std::string& options) {
    const std::string link = wordAfter(options, "ostree=");
    char real[PATH_MAX];
    if (link.empty() || !realpath((g_root + "/sysroot" + link).c_str(), real)) return "";
    return real;
}

}  // namespace

void setDir(const std::string& dir) {
    g_root = exists(dir + "/root") ? dir + "/root" : "";
    g_record = dir + "/rolled-back";
}

Record record() {
    Record r;
    const std::string body = textOf(g_record);
    r.from = wordAfter(body, "from=");
    r.to = wordAfter(body, "to=");
    r.at = std::strtoll(wordAfter(body, "at=").c_str(), nullptr, 10);
    return r;
}

std::string offer() {
    const std::string booted = deploymentOf(textOf(g_root + "/proc/cmdline"));
    if (booted.empty()) return "";
    // THE BOOT ENTRY WITH THE HIGHEST `version` THAT IS NOT THE BOOTED ONE is
    // what bootc calls the rollback. An update waiting for a restart has no
    // entry yet, so it is never taken for it.
    const std::string dir = g_root + "/boot/loader/entries";
    long best = -1;
    std::string other;
    if (DIR* d = ::opendir(dir.c_str())) {
        while (const dirent* e = ::readdir(d)) {
            const std::string body = textOf(dir + "/" + e->d_name);
            const std::string at = deploymentOf(body);
            const long n = std::strtol(wordAfter("\n" + body, "\nversion ").c_str(), nullptr, 10);
            if (at.empty() || at == booted || n <= best) continue;
            best = n;
            other = at;
        }
        ::closedir(d);
    }
    // THE SIGN THAT IT HAS THIS FEATURE is its own rollback unit, the same
    // file root looks for.
    if (other.empty() ||
        !exists(other + "/usr/lib/systemd/system/cabinetos-update-rollback.service"))
        return "";
    std::string version = textOf(other + "/usr/share/cabinetos/version");
    version = version.substr(0, version.find('\n'));
    return older(version, update::bootedVersion()) ? version : "";
}

bool older(const std::string& a, const std::string& b) {
    const std::optional<int> order = update::compareVersions(a, b);
    return order && *order < 0;
}

Find findIs(const std::string& found, const std::string& booted, const Record& r) {
    if (found.empty() || found == booted) return Find::Nothing;
    return found == r.from ? Find::Skipped : Find::Update;
}

bool unasked(const Record& r, const std::string& booted, const std::string& asked) {
    return !r.to.empty() && r.to == booted && asked != std::to_string(r.at);
}

}  // namespace rollback
