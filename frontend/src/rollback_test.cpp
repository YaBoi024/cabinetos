// `--rollback-test` (#862): which version Roll back offers, off a made-up
// console's boot entries and version folders; that the version rolled back
// from is never an update again; and that Home asks once. The half that is
// root's, the check and the download refusing it, is ci/check-rollback.sh.

#include <sys/stat.h>
#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <filesystem>

#include "fileio.h"
#include "rollback.h"
#include "update.h"

namespace rollback {
namespace {

namespace fs = std::filesystem;

int failures = 0;

void check(bool ok, const char* what) {
    std::printf("  %s  %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++failures;
}

// A console laid out as ostree lays one out: /sysroot/ostree/boot.1 a link to
// boot.1.1, and in it one link per boot entry to its version's folder.
struct Console {
    fs::path dir, root;

    explicit Console(const fs::path& scratch) : dir(scratch), root(scratch / "root") {
        fs::remove_all(root);
        fs::create_directories(root / "boot/loader/entries");
        fs::create_directories(root / "proc");
        fs::create_directories(root / "sysroot/ostree/boot.1.1/default/k");
        fs::create_directory_symlink("boot.1.1", root / "sysroot/ostree/boot.1");
        setDir(dir.string());
    }
    // Entry `n`; the highest is what starts by default.
    void version(int n, const std::string& name, bool feature) {
        const std::string id = std::to_string(n);
        const fs::path at = root / "sysroot/ostree/deploy/default/deploy" / (id + ".0");
        fs::create_directories(at / "usr/share/cabinetos");
        fs::create_directories(at / "usr/lib/systemd/system");
        cab::writeBytes((at / "usr/share/cabinetos/version").string(), name + "\n");
        if (feature)
            cab::writeBytes((at / "usr/lib/systemd/system/cabinetos-update-rollback.service").string(),
                            std::string("[Unit]\n"));
        fs::create_directory_symlink("../../../deploy/default/deploy/" + id + ".0",
                                     root / "sysroot/ostree/boot.1.1/default/k" / id);
        cab::writeBytes((root / "boot/loader/entries" / ("ostree-" + id + ".conf")).string(),
                        "title CabinetOS " + name + "\nversion " + id +
                            "\noptions root=UUID=1 rw ostree=/ostree/boot.1/default/k/" + id +
                            " quiet\n");
    }
    void boot(int n, const std::string& name) {
        cab::writeBytes((root / "proc/cmdline").string(),
                        "root=UUID=1 ostree=/ostree/boot.1/default/k/" + std::to_string(n) + " quiet\n");
        cab::writeBytes((dir / "version").string(), name + "\n");
    }
};

void offers(const fs::path& scratch) {
    std::printf("which version the row offers\n");
    {
        Console c(scratch);
        c.version(1, "2026.12.22.4", true);
        c.version(2, "2026.12.23", true);
        c.boot(2, "2026.12.23");
        check(offer() == "2026.12.22.4", "the older version, when it has this feature");
        // Rolled back, or picked in the boot menu: the other one is newer.
        c.boot(1, "2026.12.22.4");
        check(offer().empty(), "nothing when the other version is newer");
    }
    {
        Console c(scratch);
        c.version(1, "2026.12.22.4", false);
        c.version(2, "2026.12.23", true);
        c.boot(2, "2026.12.23");
        check(offer().empty(), "nothing when the older one is from before this feature");
    }
    {
        Console c(scratch);
        c.version(1, "2026.12.23", true);
        c.boot(1, "2026.12.23");
        check(offer().empty(), "nothing on a console with one version");
    }
    {
        Console c(scratch);
        c.version(1, "2026.12.01", true);
        c.version(2, "2026.12.22", true);
        c.version(3, "2026.12.23", true);
        c.boot(3, "2026.12.23");
        check(offer() == "2026.12.22", "the one before, not the oldest kept");
        c.version(4, "2026.12.23", true);   // the same version set up twice
        c.boot(4, "2026.12.23");
        check(offer().empty(), "nothing when the one before is the same version");
    }
}

void skips() {
    std::printf("the version rolled back from\n");
    const Record none, r{"2026.12.23", "2026.12.22.4", 100};
    check(findIs("2026.12.23", "2026.12.22.4", r) == Find::Skipped, "found again, it is skipped");
    check(findIs("2026.12.24", "2026.12.22.4", r) == Find::Update, "a newer one is an update");
    check(findIs("2026.12.22.4", "2026.12.22.4", r) == Find::Nothing, "the one running is nothing");
    check(findIs("", "2026.12.22.4", r) == Find::Nothing, "nothing found is nothing");
    check(findIs("2026.12.23", "2026.12.22.4", none) == Find::Update,
          "a console that never rolled back takes any");
}

void asks(const fs::path& scratch) {
    std::printf("the question on Home\n");
    setDir(scratch.string());
    cab::writeBytes((scratch / "rolled-back").string(),
                    std::string("from=2026.12.23\nto=2026.12.22.4\nat=1766400000\n"));
    const Record r = record();
    check(r.from == "2026.12.23" && r.to == "2026.12.22.4" && r.at == 1766400000,
          "root's record is read as written");
    check(!unasked(r, "2026.12.23", ""), "not before the restart");
    check(unasked(r, "2026.12.22.4", ""), "on the first start after it");
    check(!unasked(r, "2026.12.22.4", "1766400000"), "never again once asked");
    check(unasked(r, "2026.12.22.4", "1700000000"), "again after another rollback to it");
    check(!unasked(r, "2026.12.24", ""), "not once the console has moved on");
    fs::remove(scratch / "rolled-back");
    check(!unasked(record(), "2026.12.22.4", ""), "not on a console that never rolled back");
}

}  // namespace

int test() {
    failures = 0;
    std::printf("older\n");
    check(older("2026.12.22", "2026.12.22.1"), "2026.12.22 than 2026.12.22.1");
    check(older("2026.12.22.9", "2026.12.22.10"), "the ninth build than the tenth");
    check(!older("2026.12.22", "2026.12.22"), "not than itself");
    check(!older("dev", "2026.12.22"), "never a build with no version");

    char dir[] = "/tmp/cabinetos-rollback-test-XXXXXX";
    if (!mkdtemp(dir)) {
        std::fprintf(stderr, "[rollback] could not make a scratch folder\n");
        return 1;
    }
    update::setDir(dir);   // whose `version` file stands in for the image's
    offers(dir);
    skips();
    asks(dir);
    fs::remove_all(dir);
    std::printf("%s\n", failures ? "FAILED" : "all passed");
    return failures ? 1 : 0;
}

}  // namespace rollback
