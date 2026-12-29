#include "selftests.h"

#include <dirent.h>
#include <fcntl.h>
#include <locale.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <unistd.h>

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <functional>
#include <map>
#include <string>
#include <thread>
#include <vector>

#include "accounts.h"
#include "cache.h"
#include "covercache.h"
#include "covertiles.h"
#include "dirsave.h"
#include "fileio.h"
#include "imagecodec.h"
#include "firstrun.h"
#include "launch.h"
#include "pending.h"
#include "prefs.h"
#include "romfile.h"
#include "romm.h"
#include "server.h"
#include "standalone.h"
#include "storage.h"
#include "timewords.h"
#include "unsettled.h"

// Does completing setup actually STICK?
//
// THIS TESTS THE ONLY CODE IN FIRST RUN THAT HAS NEVER RUN. Every walkthrough
// of the flow so far has used `--setup`, which forces it on an already
// configured machine and deliberately writes nothing — so `setServerAddress`,
// `markCompleted` and the token save have never once been executed by the
// product. Three separate faults found on 2026-09-20 were in code that looked
// correct and had simply never been exercised: SDL text input that was never
// enabled, a key press that never reported a commit, and a frame that never
// reached the window.
//
// AND THE FAILURE THIS GUARDS IS THE WORST ONE THE FEATURE HAS. If the marker
// does not persist, a console completes setup and boots straight back into
// setup, for ever, with no way past it — on a machine somebody has just
// installed. It would look exactly like a console that cannot be set up at all.
//
// It runs against a scratch root and touches nothing real, so it is safe on any
// machine and belongs in CI.
int firstRunWriteTest() {
    int failures = 0;
    auto check = [&](bool ok, const char* what) {
        std::printf("  %s  %s\n", ok ? "ok  " : "FAIL", what);
        if (!ok) ++failures;
    };

    // Somewhere that is nobody's console.
    char root[] = "/tmp/cabinetos-firstrun-XXXXXX";
    if (!mkdtemp(root)) {
        std::fprintf(stderr, "[first-run] could not make a scratch root\n");
        return 1;
    }
    // AND NO REAL DRIVE. Sign out (6, below) empties roms/ and cache/ on every
    // location, and a games drive plugged into this machine is one: the drive
    // search points into the scratch root, where nothing is mounted, before
    // anything asks where the games are (#398, FIRSTRUN-14).
    setenv("CABINETOS_DRIVES", (std::string(root) + "/drives").c_str(), 1);
    storage::setRoot(root);
    std::string serr;
    if (!storage::ensureTree(&serr)) {
        std::fprintf(stderr, "[first-run] scratch root unusable: %s\n", serr.c_str());
        return 1;
    }
    std::printf("scratch root  %s\n\n", root);
    check(storage::locations() == std::vector<std::string>{root},
          "the scratch root is the only place for games");

    // 1. A machine with nothing on it has not been set up.
    //
    // NOTE WHAT THIS CANNOT ISOLATE: `serverAddress()` reads $CABINETOS_ROMM and
    // /etc/cabinetos/session.env before it reads our file, by design — root's
    // answer outranks the session's. On a console that is configured by hand,
    // those are set, so "is it configured" can legitimately be true here. That
    // is the adoption rule working, not a failure, and the test says which case
    // it is rather than pretending the environment is clean.
    const bool envConfigured = !firstrun::serverAddress().empty();
    const firstrun::Completion before = firstrun::completion();
    if (envConfigured) {
        std::printf("  note  this machine has a server address from %s, so the\n"
                    "        'not set up' case cannot be checked here\n",
                    firstrun::serverAddressSource().c_str());
    } else {
        check(!before.done, "a machine with nothing on it is not set up");
    }

    // 2. The address is written, and comes back.
    const std::string want = "cabinetos-write-test.invalid:6005";
    std::string werr;
    check(firstrun::setServerAddress(want, &werr),
          "setServerAddress reports success");
    if (!werr.empty()) std::printf("        (%s)\n", werr.c_str());

    // Read the FILE, not the resolver, because the resolver correctly prefers
    // root's answer and would hide whether ours landed at all.
    {
        const std::string path = storage::configDir() + "/server.json";
        FILE* f = std::fopen(path.c_str(), "rb");
        std::string body;
        if (f) {
            char buf[512];
            size_t n;
            while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) body.append(buf, n);
            std::fclose(f);
        }
        check(body.find(want) != std::string::npos,
              "config/server.json holds the address that was written");
    }

    // 3. The marker is written, and says the flow was WALKED.
    check(firstrun::markCompleted(/*adopted=*/false, &werr),
          "markCompleted reports success");
    const firstrun::Completion after = firstrun::completion();
    check(after.done, "the console now reports itself set up");
    check(after.why == firstrun::Why::Completed,
          "and records that the flow was walked, not adopted");
    check(!after.when.empty(), "with a timestamp");

    // 4. THE ONE THAT MATTERS ON A REBOOT: it survives being read fresh. The
    // marker is a file, so this is the same question as "does the next boot see
    // it" — and a `completion()` that answered from memory would pass every
    // check above while a rebooted console went round the loop again.
    {
        const std::string path = storage::configDir() + "/first-run.json";
        struct stat st;
        check(::stat(path.c_str(), &st) == 0 && st.st_size > 0,
              "config/first-run.json is on disk and not empty");
    }

    // 5. Adopted is a different answer and has to stay different, because it is
    // how a machine set up by hand is told from one that walked the flow.
    check(firstrun::markCompleted(/*adopted=*/true, &werr), "markCompleted(adopted)");
    check(firstrun::completion().why == firstrun::Why::AdoptedExisting,
          "an adopted machine records itself as adopted");

    // 6. SIGN OUT (issue #61): everything tied to the server goes, and
    // nothing else. A console's worth of files in the scratch root, and a
    // scratch HOME for the tokens and the PIN, so no real one is touched.
    {
        const std::string r = root, home = r + "/home";
        setenv("HOME", home.c_str(), 1);
        auto put = [](const std::string& path) {
            storage::makeDirs(path.substr(0, path.rfind('/')));
            if (FILE* f = std::fopen(path.c_str(), "wb")) { std::fputs("x\n", f); std::fclose(f); }
        };
        const std::vector<std::string> gone = {
            r + "/roms/snes/1 - Kept.sfc",       r + "/cache/snes/2 - Cached.sfc",
            r + "/users/1 - A/saves/snes/1/x.srm", r + "/users/1 - A/pending/1-x.srm.pending",
            r + "/covers/srv_6005/a.jpg",        r + "/config/user.json",
            r + "/config/accounts.json",         home + "/.config/cabinetos/accounts/1.json",
            home + "/.config/cabinetos/pin",
            // What was learned per game, by rom id: the next server's game 1
            // is another game (FILES-12).
            r + "/games/1.json",                 r + "/games/1.facts.json",
            r + "/config/wii-codes-2.txt",       r + "/config/wiiu-codes.txt",
            r + "/config/picture-quality.json",  r + "/config/ps2-widescreen.json",
            r + "/config/vpinball-score.json",
        };
        const std::vector<std::string> kept = {
            r + "/bios/scph5501.bin", r + "/config/settings.json",
        };
        for (const auto& p : gone) put(p);
        for (const auto& p : kept) put(p);
        check(server::unsentSaves() == 1, "an unsent save is counted before signing out");
        check(server::signOut(&werr), "signOut reports success");
        const firstrun::Completion out = firstrun::completion();
        check(!out.done && out.why == firstrun::Why::SignedOut && out.clearing,
              "signed out: first run is needed, and the clearing is still owed");
        server::finishSignOut();
        bool allGone = true;
        for (const auto& p : gone)
            if (storage::exists(p)) { allGone = false; std::printf("        left: %s\n", p.c_str()); }
        check(allGone, "games and what was learned about them, saves, covers, accounts, tokens "
                       "and the PIN are gone");
        bool allKept = true;
        for (const auto& p : kept) allKept = allKept && storage::exists(p);
        check(allKept, "BIOS and the console's settings stay");
        check(storage::exists(r + "/roms") && storage::exists(r + "/cache") &&
                  storage::exists(r + "/users"),
              "the empty folders are back");
        const firstrun::Completion cleared = firstrun::completion();
        check(!cleared.done && cleared.why == firstrun::Why::SignedOut && !cleared.clearing,
              "still signed out, and cleared");
        check(!accounts::pinIsSet(), "no PIN");

        // 7. CHANGE SERVER ADDRESS keeps the covers, filed under the address.
        if (server::addressIsOurs()) {
            firstrun::setServerAddress("old.invalid:6005", &werr);
            put(r + "/covers/" + storage::safeSegment("old.invalid:6005") + "/a.jpg");
            check(server::changeAddress("old.invalid:6005", "new.invalid:6005", &werr),
                  "changeAddress reports success");
            check(firstrun::serverAddress() == "new.invalid:6005", "the new address is read back");
            check(storage::exists(r + "/covers/" + storage::safeSegment("new.invalid:6005") +
                                  "/a.jpg"),
                  "the covers moved with it");
        } else {
            std::printf("  note  the address is set by %s, so changing it cannot be checked "
                        "here\n", firstrun::serverAddressSource().c_str());
        }
    }

    // Leave nothing behind. A test that litters is a test nobody runs twice.
    // Removed in-process, not with a shell: an iPhone app cannot start one.
    std::error_code gone;
    std::filesystem::remove_all(root, gone);
    if (gone)
        std::printf("\n  (could not remove %s)\n", root);

    std::printf("\nfirst-run writes: %d failure%s\n", failures,
                failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}

// The store's rules, asserted against a scratch root rather than reasoned
// about. Every case here is a REFUSAL, because the happy path is the part that
// already works — the same argument --first-run-rules is built on, and it found
// a real deadlock on its first run.
int accountsTest() {
    int failures = 0;
    auto check = [&](bool ok, const char* what) {
        std::printf("  %s  %s\n", ok ? "ok  " : "FAIL", what);
        if (!ok) ++failures;
    };

    char root[] = "/tmp/cabinetos-accounts-XXXXXX";
    if (!mkdtemp(root)) {
        std::fprintf(stderr, "[accounts] could not make a scratch root\n");
        return 1;
    }
    // All three have to move: the list follows the storage root, the tokens
    // follow HOME, and the drive search would make each person's empty
    // CabinetOS/roms and cache folders on every plugged-in drive (#488).
    // Missing any one writes into the real console.
    storage::setRoot(root);
    setenv("HOME", root, 1);
    setenv("CABINETOS_DRIVES", (std::string(root) + "/drives").c_str(), 1);
    std::string serr;
    if (!storage::ensureTree(&serr)) {
        std::fprintf(stderr, "[accounts] scratch root unusable: %s\n", serr.c_str());
        return 1;
    }
    std::printf("scratch root  %s\n\n", root);

    std::string err;
    accounts::Account alice; alice.id = 1; alice.name = "MMagTech";
    accounts::Account bob;   bob.id = 2;   bob.name = "Someone Else";

    check(accounts::all().empty(), "a fresh console knows nobody");
    check(accounts::activeId() == 0, "and is acting as nobody");

    check(!accounts::add(alice, "", &err), "an account with no token is refused");
    accounts::Account noId; noId.name = "nobody";
    check(!accounts::add(noId, "t", &err), "an account with no id is refused");

    check(accounts::add(alice, "alice-token", &err), "the first account is added");
    check(accounts::activeId() == 1, "and becomes active, having nobody to take over from");

    check(accounts::add(bob, "bob-token", &err), "a second account is added");
    check(accounts::activeId() == 1,
          "and does NOT take over from whoever is signed in");
    check(accounts::all().size() == 2, "both are listed");

    check(accounts::add(alice, "alice-again", &err), "re-pairing an existing id succeeds");
    check(accounts::all().size() == 2, "and replaces rather than making a second row");

    check(!accounts::remove(1, &err), "removing the ACTIVE account is refused");
    check(!accounts::remove(99, &err), "removing an unknown account is refused");
    check(accounts::remove(2, &err), "removing an inactive account works");
    check(accounts::all().size() == 1, "and it is gone from the list");

    check(accounts::add(bob, "bob-token", &err) && accounts::setActive(2, &err),
          "someone else can be added and signed in");
    check(accounts::ownerId() == 1, "the first account added owns the console");
    check(!accounts::remove(1, &err),
          "removing the OWNER is refused, even with someone else signed in");
    check(accounts::setActive(1, &err) && accounts::remove(2, &err),
          "and the other one can go once the owner is back");

    check(!accounts::setActive(99, &err), "switching to an unknown account is refused");

    // The list and the tokens can disagree if somebody has been in here by
    // hand. That has to refuse rather than sign the console out silently.
    accounts::add(bob, "bob-token", &err);
    ::unlink(accounts::tokenPath(2).c_str());
    check(!accounts::setActive(2, &err), "switching to an account whose token is gone is refused");


    check(!accounts::pinIsSet(), "no PIN by default");
    check(!accounts::checkPin("0000"), "and nothing matches when none is set");
    check(accounts::setPin("4821", &err), "a PIN can be set");
    check(accounts::pinIsSet() && accounts::checkPin("4821"), "and it matches");
    check(!accounts::checkPin("4822"), "and a wrong one does not");
    check(accounts::setPin("", &err) && !accounts::pinIsSet(), "an empty PIN clears it");

    // ONE EACH (accounts.h). The owner's stays the file it has always been,
    // which an older build reads; anybody else's is a file it never opens.
    using accounts::checkPin;
    using accounts::pinIsSet;
    const std::string home = std::string(root) + "/.config/cabinetos/";
    accounts::Account cy; cy.id = 3; cy.name = "Cy";
    check(accounts::add(bob, "bob-token", &err) && accounts::add(cy, "cy-token", &err) &&
              accounts::setPin("1111", &err, 1) && accounts::setPin("2222", &err, 2) &&
              pinIsSet(1) && pinIsSet(2) && !pinIsSet(3),
          "each person can set their own, and nobody has to");
    check(checkPin("1111", 1) && !checkPin("1111", 2) && checkPin("2222", 2) &&
              !checkPin("2222", 1) && !checkPin("1111", 3) && !checkPin("2222", 3),
          "and it opens their name alone, the owner's too");
    check(checkPin("1111") && !checkPin("2222"), "Settings asks for the owner's");
    check(cab::readBytes(home + "pin") == std::vector<uint8_t>({'1', '1', '1', '1', '\n'}) &&
              storage::exists(home + "accounts/2.pin"),
          "the owner's file as it was, the other one beside their token");
    check(!accounts::forgotPin("0000", 2) && pinIsSet(2) && !accounts::forgotPin("", 2) &&
              pinIsSet(2),
          "a wrong code clears nothing");
    check(accounts::forgotPin(accounts::kForgotPinCode, 2) && !pinIsSet(2) && checkPin("1111", 1),
          "the code clears the one person's PIN, and nobody else's");
    check(accounts::setPin("2222", &err, 2) &&
              accounts::forgotPin(accounts::kForgotPinCode, 1) && !pinIsSet() && checkPin("2222", 2),
          "the owner's too");
    check(!checkPin(accounts::kForgotPinCode, 2), "and it is nobody's PIN");
    check(!accounts::setForgotPinCode("48210", &err) && !accounts::setForgotPinCode("48a1", &err) &&
              !accounts::setForgotPinCode("", &err) &&
              accounts::forgotPinCode() == accounts::kForgotPinCode,
          "a code of the console's own is four digits or it is not one");
    check(accounts::setForgotPinCode("4821", &err) && !accounts::forgotPin(accounts::kForgotPinCode, 2) && pinIsSet(2) &&
              accounts::forgotPin("4821", 2) && !pinIsSet(2),
          "with one, it clears a PIN and 7319 no longer does");
    check(accounts::remove(2, &err) && !storage::exists(home + "accounts/2.pin") &&
              accounts::add(bob, "bob-token", &err) && !pinIsSet(2),
          "somebody removed and added again has none");
    check(accounts::setPin("1111", &err, 1) && accounts::setPin("2222", &err, 2) &&
              accounts::forgetEveryone() && !pinIsSet(1) && !pinIsSet(2) &&
              !storage::exists(home + "pin") && !storage::exists(home + "accounts/2.pin") &&
              accounts::forgotPinCode() == accounts::kForgotPinCode,
          "signing out takes every PIN with it");

    std::printf("\n%s (%d failure%s)\n", failures ? "FAILED" : "all good",
                failures, failures == 1 ? "" : "s");
    std::printf("scratch root left at %s\n", root);
    return failures ? 1 : 0;
}

// Every combination of facts the flow can be handed, walked to the end.
//
// WHY THIS EXISTS RATHER THAN A DEMONSTRATION ON ONE MACHINE. The reference
// console is online over a cable with a paired token, so walking it there
// proves the happy path and nothing else — and the rules that matter most are
// the REFUSALS. Open question 15b's whole argument is that first run is a
// linear path with no skip, because on the far side of a skip there is nothing
// to show. A rule like that is only worth anything if it cannot be got round,
// and the way to know is to try every way round it rather than to read the code
// again.
//
// It needs no network, no server, no pad and no screen, so it runs in CI and it
// runs on a laptop.
int firstRunRules() {
    int cases = 0, failures = 0;
    auto fail = [&](const char* what, const firstrun::Facts& f) {
        ++failures;
        std::printf("  FAIL  %s\n        zone=%d online=%d wired=%d wifiHw=%d wifiUp=%d "
                    "addr=%d checked=%d answered=%d token=%d pads=%d\n",
                    what, f.zoneChosen, f.online, f.wiredOnline, f.wifiPresent,
                    f.wifiConfigured, f.haveServerAddress, f.serverChecked,
                    f.serverAnswered, f.havePairedToken, f.gamepadCount);
    };

    // Each set of facts twice: from the network, as on a console that has a
    // time zone, and from the time zone, as on one that had none (setup.cpp
    // opens there; the bit is the run's start, not a fact).
    for (int bits = 0; bits < 2048; ++bits) {
        firstrun::Facts f;
        f.online          = bits & 1;
        f.wiredOnline     = bits & 2;
        f.wifiPresent     = bits & 4;
        f.wifiConfigured  = bits & 8;
        f.haveServerAddress = bits & 16;
        f.serverAnswered  = bits & 32;
        f.havePairedToken = bits & 64;
        f.gamepadCount    = (bits & 128) ? 1 : 0;
        f.serverChecked   = bits & 256;
        f.zoneChosen      = bits & 512;
        const bool askZone = bits & 1024;

        // Nonsense the machine can never be handed: a wired link that is up
        // while nothing is online, or a radio connected with no radio. Skipped
        // rather than asserted about, because a rule about an impossible state
        // is a rule nobody can act on.
        if (f.wiredOnline && !f.online) continue;
        if (f.wifiConfigured && !f.wifiPresent) continue;
        if (f.wifiConfigured && !f.online) continue;
        // net::status() only ever reports online because of a wired device or a
        // radio, so "online by neither" cannot be handed to the machine. It is
        // skipped rather than asserted about — but the Wi-Fi gate is written to
        // survive it anyway, because that is one net.cpp change away from being
        // reachable.
        if (f.online && !f.wiredOnline && !f.wifiConfigured) continue;
        // A server cannot have answered without having been asked.
        if (f.serverAnswered && !f.serverChecked) continue;
        ++cases;

        firstrun::Machine m;
        m.update(f);
        if (askZone) m.openAt("timezone");

        // BACK REACHES THE TIME ZONE ONLY IN A RUN THAT ASKED IT: a console
        // with a zone of its own (an install from the ISO) never sees it.
        {
            firstrun::Machine copy = m;
            if (copy.step() == firstrun::Step::TimeZone) copy.advance();
            if (copy.step() == firstrun::Step::Network &&
                copy.back() != askZone)
                fail(askZone ? "Back from the network did not reach the time zone it asked"
                             : "Back from the network reached a time zone this run never asked",
                     f);
        }

        int guard = 0;
        for (; guard < 16 && !m.finished(); ++guard) {
            const firstrun::Gate g = m.gate();

            // Every refusal explains itself. A setup screen that stops with no
            // sentence is worse than a black one.
            if (g == firstrun::Gate::Blocked && m.because().empty())
                fail("a Blocked step with nothing to say", f);

            // advance() and skip() are the only enforcement there is, so they
            // must refuse on anything but their own gate.
            if (g != firstrun::Gate::Ready) {
                firstrun::Machine copy = m;
                if (copy.advance()) fail("advance() got past a gate that was not ready", f);
            }
            if (g != firstrun::Gate::Skippable) {
                firstrun::Machine copy = m;
                if (copy.skip()) fail("skip() got past a step that may not be skipped", f);
            }

            if (g == firstrun::Gate::Blocked) break;
            if (g == firstrun::Gate::Skippable) m.skip();
            else m.advance();
        }
        if (guard >= 16) fail("the chain did not terminate", f);

        // THE THREE HARD GATES. Finishing setup without any one of them is a
        // console with nothing to show, which is the thing 15b forbids. And a
        // run that asked the time zone does not finish without one.
        if (m.finished()) {
            if (!f.online)          fail("finished setup while offline", f);
            if (!f.serverAnswered)  fail("finished setup with no server answering", f);
            if (!f.havePairedToken) fail("finished setup with no token", f);
            if (askZone && !f.zoneChosen) fail("finished setup with no time zone", f);
        }
        if (askZone && !f.zoneChosen && m.step() != firstrun::Step::TimeZone)
            fail("got past the time zone with none chosen", f);

        // A machine with a radio, no cable and no Wi-Fi must not get past the
        // network step at all.
        if (!f.online && static_cast<int>(m.step()) > static_cast<int>(firstrun::Step::Network))
            fail("got past the network step while offline", f);

        // The one soft gate, and it has to STAY soft: refusing to finish
        // without a controller would break the keyboard guarantee the whole
        // flow exists to make.
        if (f.online && f.serverAnswered && f.havePairedToken && (f.zoneChosen || !askZone) &&
            !m.finished())
            fail("a fully configured machine could not finish setup", f);
    }

    // WHICH SCHEME THE SERVER STEP TRIES FIRST (#479): http for an address
    // that is the person's own, Tailscale's 100.64.0.0/10 included, and https
    // for the rest. The wrong one first cost a try at every heartbeat.
    const struct { const char* host; bool local; } schemes[] = {
        {"100.101.1.2", true},   {"100.101.1.2:8080", true}, {"100.64.0.1", true},
        {"100.127.255.254", true}, {"100.128.0.1", false},   {"100.63.0.1", false},
        {"192.168.77.20:7070", true}, {"romm", true},        {"romm.example.com", false},
    };
    for (const auto& c : schemes) {
        ++cases;
        if (romm::looksLocal(c.host) != c.local) {
            ++failures;
            std::printf("  FAIL  looksLocal(\"%s\") is not %s\n", c.host,
                        c.local ? "true" : "false");
        }
    }

    std::printf("first-run rules: %d fact combinations, %d failure%s\n", cases,
                failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}

// What a full disk or a cut write leaves behind (#482). Every file the
// console replaces goes through cab::writeBytes; this proves the rules it
// promises in fileio.h, and the callers with rules of their own on top:
// pending markers, prefs::set, the cover cache's sweeps and a game's archive
// unpacked (romfile::prepareFile), and not unpacked again while what came out
// of it is untouched (romfile::alreadyUnpacked, #530), a tile's cover shrunk
// once and kept (covertiles.h), a drive's room (what it keeps for saves and
// the system, what each kind of download asks of it before its first byte,
// #766 to #769, and an unpacking that runs out of it), and the list of what a drive
// may not have yet (unsettled.h, #559), across boots played by their ids. A
// full disk is a file size limit here (RLIMIT_FSIZE, with SIGXFSZ
// ignored so the write fails rather than the process). A power cut cannot be
// made headless; the fsync is read, not run.
int filesTest() {
    int failures = 0;
    auto check = [&](bool ok, const char* what) {
        std::printf("  %s  %s\n", ok ? "ok  " : "FAIL", what);
        if (!ok) ++failures;
    };
    auto exists = [](const std::string& p) {
        struct stat st{};
        return ::stat(p.c_str(), &st) == 0;
    };

    char root[] = "/tmp/cabinetos-files-XXXXXX";
    if (!mkdtemp(root)) {
        std::fprintf(stderr, "[files] could not make a scratch root\n");
        return 1;
    }
    setenv("CABINETOS_DRIVES", (std::string(root) + "/drives").c_str(), 1);
    storage::setRoot(root);
    std::string serr;
    if (!storage::ensureTree(&serr)) {
        std::fprintf(stderr, "[files] scratch root unusable: %s\n", serr.c_str());
        return 1;
    }
    std::printf("scratch root  %s\n\n", root);

    // 1. A good file, then a write the disk cannot take: the good file stays.
    const std::string path = std::string(root) + "/a/b/good.json";
    check(cab::writeBytes(path, std::string("{\"good\":true}\n")),
          "a file is written, its folders made");
    const std::vector<uint8_t> big(256 * 1024, 'x');
    struct rlimit was{};
    ::getrlimit(RLIMIT_FSIZE, &was);
    void (*oldXfsz)(int) = std::signal(SIGXFSZ, SIG_IGN);
    struct rlimit tight = was;
    tight.rlim_cur = 64 * 1024;
    ::setrlimit(RLIMIT_FSIZE, &tight);
    const bool bigWrote = cab::writeBytes(path, big);
    ::setrlimit(RLIMIT_FSIZE, &was);
    std::signal(SIGXFSZ, oldXfsz);
    check(!bigWrote, "a write the disk cannot hold says so");
    const std::vector<uint8_t> after = cab::readBytes(path);
    check(std::string(after.begin(), after.end()) == "{\"good\":true}\n",
          "and the file it was replacing is untouched");
    check(!exists(path + ".placing"), "and no temporary is left");

    // 2. A credential is never readable by anybody else, not even briefly.
    const std::string secret = std::string(root) + "/secret.json";
    ::close(::open((secret + ".placing").c_str(), O_WRONLY | O_CREAT, 0644));
    check(cab::writeBytes(secret, std::string("token\n"), 0600), "a 0600 file is written");
    struct stat st{};
    check(::stat(secret.c_str(), &st) == 0 && (st.st_mode & 0777) == 0600,
          "with mode 0600, over a temporary a dead run left at 0644");

    // 3. Pending markers: written whole, and a temporary is not one.
    storage::User u;
    u.id = 1;
    u.name = "files-test";
    cache::Owed o;
    o.romId = 7;
    o.emulator = "files-test";
    o.fileName = "Game.srm";
    o.localPath = std::string(root) + "/Game.srm";
    cache::markPending(u, o, 123);
    const std::string stray = storage::pendingDir(u) + "/8-Other.srm.pending.placing";
    ::close(::open(stray.c_str(), O_WRONLY | O_CREAT, 0644));
    const std::vector<cache::Owed> owed = cache::owed(u);
    check(owed.size() == 1 && owed[0].romId == 7 && owed[0].fileName == "Game.srm",
          "a marker reads back as what was owed");
    check(cache::pendingCount(u) == 1, "a cut write's temporary is not counted as owed");

    // 4. Two prefs::set at once keep both changes (Steam's thread sets one).
    std::vector<std::thread> ts;
    for (int t = 0; t < 8; ++t) {
        ts.emplace_back([t] {
            for (int i = 0; i < 50; ++i)
                prefs::set("files_test_" + std::to_string(t), std::to_string(i));
        });
    }
    for (std::thread& t : ts) t.join();
    bool allKept = true;
    for (int t = 0; t < 8; ++t)
        allKept = allKept && prefs::get("files_test_" + std::to_string(t), "") == "49";
    check(allKept, "eight threads setting their own key keep every last value");

    // 5. The cover cache's sweeps (FILES-04, 05): the size sweep leaves the
    // tile map and a cover being written, and the platform sweep removes a
    // link without following it.
    covercache::setServer("files-test");
    const std::string covers = covercache::dir() + "/" + storage::safeSegment("files-test");
    const std::string pic(1000, 'c');
    const time_t now = std::time(nullptr);
    auto aged = [&](const std::string& p, const std::string& body, time_t age) {
        cab::writeBytes(p, body);
        const struct timeval tv[2] = {{now - age, 0}, {now - age, 0}};
        ::utimes(p.c_str(), tv);
    };
    aged(covers + "/tiles.tsv", "1\t2025-01-01\t3\tcover\n", 1000);
    aged(covers + "/1/old.png", pic, 100);
    aged(covers + "/1/new.png", pic, 50);
    aged(covers + "/1/coming.png.part", pic, 0);
    covercache::evict(1500);
    check(!exists(covers + "/1/old.png") && exists(covers + "/1/new.png"),
          "the size sweep removes the least recently used cover");
    check(exists(covers + "/tiles.tsv"), "and leaves the tile map, though it is the oldest");
    check(exists(covers + "/1/coming.png.part"), "and a cover still being written");
    const std::string outside = std::string(root) + "/outside";
    cab::writeBytes(outside + "/keep.txt", std::string("keep\n"));
    ::symlink(outside.c_str(), (covers + "/99").c_str());
    covercache::sweep({1});
    struct stat lst{};
    check(::lstat((covers + "/99").c_str(), &lst) != 0,
          "a platform the server lost goes, though its folder is a link");
    check(exists(outside + "/keep.txt") && exists(covers + "/1/new.png"),
          "and what the link pointed at, and a live platform, stay");

    // 5b. A tile's cover (covertiles.h): the large one shrunk once and kept
    // under a name of its own, read from the drive after; the small one when
    // the large will not do.
    {
        auto png = [](unsigned w, unsigned h) {
            std::vector<uint8_t> rgba(static_cast<size_t>(w) * h * 4, 200), out;
            ui::encodePNG(rgba, w, h, out);
            return out;
        };
        // One RomM address, the rest made from it: the sizes by the client
        // (romm::coverOfSize), other games by their id.
        const std::string big = "/assets/romm/resources/roms/1/5/cover/big.png?ts=1";
        auto game = [&](const char* id) {
            std::string p = big;
            return p.replace(p.find("/5/"), 3, std::string("/") + id + "/");
        };
        const std::string small = romm::coverOfSize(big, romm::CoverSize::Big, romm::CoverSize::Small);
        const std::string tile = covertiles::tileFor(small, big);
        check(!small.empty() && tile != big &&
                  romm::coverOfSize(tile, romm::CoverSize::Tile, romm::CoverSize::Big) == big,
              "a tile's key is the large cover's, sized tile");
        check(covertiles::tileFor("covers/a.png", "covers/a.png") == "covers/a.png",
              "and a cover that is not RomM's is drawn as it is");
        int asked = 0;
        const covertiles::Fetch fetch = [&](const std::string& path) {
            ++asked;
            if (path == big) return png(810, 1080);
            if (!romm::coverOfSize(path, romm::CoverSize::Small, romm::CoverSize::Small).empty())
                return png(162, 216);
            return std::vector<uint8_t>{};
        };
        std::vector<uint8_t> rgba;
        int w = 0, h = 0;
        const std::vector<uint8_t> made = covertiles::load(tile, fetch);
        check(ui::decodeImage(made, rgba, w, h) && w == static_cast<int>(covertiles::kTileWidth) &&
                  h == static_cast<int>(covertiles::kTileHeight) && asked == 1,
              "the large cover is fetched once and shrunk to a tile");
        // A cover is never written into the system's reserve (covercache.h),
        // so on a nearly full disk there is nothing to read back.
        if (cache::freeBytes(storage::root()) > cache::kSystemReserveBytes + (16LL << 20))
            check(covercache::touch(tile) > 0 && !covertiles::load(tile, fetch).empty() && asked == 1,
                  "and read from the drive after, with nothing fetched");
        else
            std::printf("  skip  a tile read from the drive: the disk is inside the system's reserve\n");
        const std::string tile6 = covertiles::tileFor({}, game("6"));
        check(ui::decodeImage(covertiles::load(tile6, fetch), rgba, w, h) && w == 162 && h == 216,
              "the small cover makes the tile when the large one is missing");

        // 5c. The size limit while the console runs (covercache.h), and the
        // covers fetched ahead stopping at their share of it: a library far
        // larger than the budget, in miniature. Inside the reserve nothing is
        // written, so there is nothing to keep under a limit.
        if (cache::freeBytes(storage::root()) > cache::kSystemReserveBytes + (16LL << 20)) {
            covercache::setServer("limit-test");
            const std::string limited = covercache::dir() + "/" + storage::safeSegment("limit-test");
            auto used = [&]() {
                int64_t total = 0;
                std::function<void(const std::string&)> add = [&](const std::string& d) {
                    if (DIR* dd = ::opendir(d.c_str())) {
                        while (dirent* e = ::readdir(dd)) {
                            if (e->d_name[0] == '.') continue;
                            const std::string q = d + "/" + e->d_name;
                            struct stat st{};
                            if (::lstat(q.c_str(), &st) != 0) continue;
                            if (S_ISDIR(st.st_mode)) add(q);
                            else total += st.st_size;
                        }
                        ::closedir(dd);
                    }
                };
                add(limited);
                return total;
            };
            covercache::setBudget(10000);
            covercache::evict(covercache::budget());   // counts what is here: nothing
            const std::vector<uint8_t> kb(1000, 'k');
            for (int i = 0; i < 25; ++i)
                covercache::write(game(std::to_string(100 + i).c_str()), kb);
            check(used() <= 10000, "covers written past the budget are trimmed as they come");
            // A write pushes out older covers before its own, though every
            // other looks newer (written in the same second, or a clock set
            // back).
            std::function<void(const std::string&)> later = [&](const std::string& d) {
                if (DIR* dd = ::opendir(d.c_str())) {
                    while (dirent* e = ::readdir(dd)) {
                        if (e->d_name[0] == '.') continue;
                        const std::string q = d + "/" + e->d_name;
                        struct stat st{};
                        if (::lstat(q.c_str(), &st) != 0) continue;
                        if (S_ISDIR(st.st_mode)) {
                            later(q);
                        } else {
                            const struct timeval tv[2] = {{now + 100, 0}, {now + 100, 0}};
                            ::utimes(q.c_str(), tv);
                        }
                    }
                    ::closedir(dd);
                }
            };
            later(limited);
            covercache::setBudget(used() + 500);
            covercache::write(game("150"), kb);
            check(covercache::touch(game("150")) > 0, "and a write pushes out the others before its own cover");
            covercache::evict(0);   // the rest starts from an empty cache

            const int64_t tileSize = static_cast<int64_t>(made.size());
            covercache::setBudget(tileSize * 4 + tileSize / 2);   // a share of three
            covercache::evict(covercache::budget());
            std::vector<std::string> many;
            for (int i = 0; i < 12; ++i)
                many.push_back(covertiles::tileFor({}, game(std::to_string(200 + i).c_str())));
            // Every game's large cover the same picture, so every tile is
            // the size of the one made above.
            const covertiles::Fetch fetchAll = [&](const std::string& path) {
                if (!romm::coverOfSize(path, romm::CoverSize::Big, romm::CoverSize::Big).empty())
                    return png(810, 1080);
                return std::vector<uint8_t>{};
            };
            covertiles::Ahead ahead;
            ahead.start(fetchAll);
            auto settle = [&]() {
                for (int t = 0; t < 500 && ahead.count().left > 0; ++t)
                    std::this_thread::sleep_for(std::chrono::milliseconds(10));
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
                return ahead.count();
            };
            ahead.offer(many);
            const covertiles::Ahead::Count first = settle();
            check(first.made >= 3 && first.made <= 4,
                  "the covers fetched ahead stop at their share of the drive");
            ahead.offer(many);
            const covertiles::Ahead::Count again = settle();
            check(again.made == first.made && again.had >= first.made,
                  "and the next pass fetches none of them again");
            for (int i = 0; i < 12; ++i)   // a long scroll, each cover a tile's size
                covercache::write(game(std::to_string(300 + i).c_str()),
                                  std::vector<uint8_t>(static_cast<size_t>(tileSize), 's'));
            ahead.offer(many);
            check(settle().made == first.made,
                  "and a long scroll after takes other covers, not those fetched ahead");
            // The next start: the kept covers are the oldest on the drive, one
            // of them gone, and the drive full of the last scroll's. Making
            // the missing one must not push out the others it has not reached.
            covercache::keepNoneAhead();
            ::remove((limited + "/1/200/tile.1.img").c_str());
            for (int i = 201; i <= 203; ++i)
                aged(limited + "/1/" + std::to_string(i) + "/tile.1.img",
                     std::string(static_cast<size_t>(tileSize), 't'), 1000);
            covercache::write(game("400"),
                              std::vector<uint8_t>(static_cast<size_t>(tileSize), 's'));
            const int before = ahead.count().made;
            ahead.offer(many);
            check(settle().made == before + 1,
                  "and the next start fetches only the one that went");
            ahead.stop();
            check(used() <= covercache::budget(), "and the cache stays under its budget");
            covercache::setBudget(covercache::kBudgetBytes);
        } else {
            std::printf("  skip  the cover limit: the disk is inside the system's reserve\n");
        }
    }

    // 6. A game's archive keeps its folders (FILES-07): two members with one
    // name in two folders both come out whole, a member named outside the
    // game's folder refuses the archive, and so does a name that comes twice.
    const std::string src = std::string(root) + "/zipsrc";
    cab::writeBytes(src + "/a/x.bin", std::string("first\n"));
    cab::writeBytes(src + "/b/x.bin", std::string("second\n"));
    cab::writeBytes(src + "/A/X.bin", std::string("third\n"));
    cab::writeBytes(src + "/x", std::string("outside\n"));
    storage::makeDirs(src + "/in");
    auto unpack = [&](const std::string& game, const std::string& from,
                      const std::vector<std::string>& members, std::string* primary,
                      std::string* why) {
        std::vector<uint8_t> zip;
        if (!cab::zipTree(from, members, &zip, why)) return false;
        const std::string dir = std::string(root) + "/" + game;
        const std::string file = dir + "/" + game + ".zip";
        cab::writeBytes(file, zip);
        romfile::Kind kind = romfile::Kind::Plain;
        const std::atomic<bool> cancel{false};
        return romfile::prepareFile(file, dir, "bin", false, primary, &kind, why, cancel);
    };
    auto text = [](const std::string& p) {
        const std::vector<uint8_t> b = cab::readBytes(p);
        return std::string(b.begin(), b.end());
    };
    std::string primary, why;
    const std::string twoDirs = std::string(root) + "/twodirs";
    const bool unpacked = unpack("twodirs", src, {"a/x.bin", "b/x.bin"}, &primary, &why);
    check(unpacked && text(twoDirs + "/a/x.bin") == "first\n" &&
              text(twoDirs + "/b/x.bin") == "second\n",
          "a zip holding a/x.bin and b/x.bin comes out whole in both places");
    check(primary == twoDirs + "/a/x.bin", "and the core is handed the first, in its folder");
    check(!unpack("escapes", src + "/in", {"../x"}, &primary, &why) &&
              !exists(std::string(root) + "/x") && !exists(std::string(root) + "/escapes/x"),
          "a member named ../x is refused, and nothing is written for it");
    check(!unpack("twice", src, {"a/x.bin", "a/x.bin"}, &primary, &why),
          "a name that comes twice fails the unpacking");
    const bool cased = unpack("cased", src, {"a/x.bin", "A/X.bin"}, &primary, &why);
    check(!cased && text(std::string(root) + "/cased/a/x.bin") == "first\n",
          "and so does one differing only in case (one file on exFAT), the first not "
          "written over");

    // A NAME OUTSIDE ASCII (2026-12-14, Initial D Arcade Stage 8 Infinity's
    // data/ACROBATA/フォルダ解説.txt): a zip marking a Japanese name as
    // UTF-8, as zipTree does, comes out whole, the file after that name too,
    // since the program reads names as UTF-8 (main.cpp). Read in the C
    // locale, as the program read every name before, libarchive warns at that
    // name: the unpacking then fails with its reason, and nothing after it is
    // written, never a game unpacked in part.
    const std::string jp = "data/ACROBATA/\xe3\x83\x95\xe3\x82\xa9\xe3\x83\xab\xe3\x83\x80"
                           "\xe8\xa7\xa3\xe8\xaa\xac.txt";
    cab::writeBytes(src + "/data/a.bin", std::string("before\n"));
    cab::writeBytes(src + "/" + jp, std::string("named\n"));
    cab::writeBytes(src + "/data/z.bin", std::string("after\n"));
    const std::string named = std::string(root) + "/named";
    const bool whole = unpack("named", src, {"data/a.bin", jp, "data/z.bin"}, &primary, &why);
    check(whole && text(named + "/" + jp) == "named\n" && text(named + "/data/z.bin") == "after\n",
          "a zip marking a Japanese name as UTF-8 comes out whole, the file after it too");
    {
        const locale_t plain = newlocale(LC_CTYPE_MASK, "C", static_cast<locale_t>(nullptr));
        const locale_t was = plain ? uselocale(plain) : static_cast<locale_t>(nullptr);
        std::string cPrimary, cWhy;
        romfile::Kind kind = romfile::Kind::Plain;
        const std::atomic<bool> cancel{false};
        const bool cUnpacked = plain && romfile::prepareFile(named + "/named.zip",
                                                             std::string(root) + "/named-c", "bin",
                                                             false, &cPrimary, &kind, &cWhy, cancel);
        if (plain) {
            uselocale(was);
            freelocale(plain);
        }
        check(plain && !cUnpacked && cWhy.find("stopped after 1 file") != std::string::npos &&
                  !exists(std::string(root) + "/named-c/data/z.bin"),
              "read in the C locale it stops at that name, and the unpacking fails with its "
              "reason, nothing after it written");
    }

    // 7. A game's archive is unpacked once (#530): a later start finds every
    // file at its size with the archive's own time and boots the same one;
    // anything else unpacks again.
    const std::string again = std::string(root) + "/again";
    const std::string zip = again + "/again.zip";
    std::string boot;
    const bool once = unpack("again", src, {"a/x.bin", "b/x.bin"}, &boot, &why);
    auto skips = [&] {
        std::string booted;
        return romfile::alreadyUnpacked(zip, again, "bin", false, &booted) && booted == boot;
    };
    check(once && skips(), "a second start finds the zip unpacked, and boots the same file");
    const std::atomic<bool> go{false}, stop{true};
    auto redo = [&](const std::atomic<bool>& cancel) {
        romfile::Kind kind = romfile::Kind::Plain;
        return romfile::prepareFile(zip, again, "bin", false, &boot, &kind, &why, cancel);
    };
    struct stat zst{};
    ::stat(zip.c_str(), &zst);
    auto stampAt = [&](const std::string& p, time_t later) {
        const struct timespec t[2] = {{0, UTIME_OMIT},
                                      {zst.st_mtim.tv_sec + later, zst.st_mtim.tv_nsec}};
        ::utimensat(AT_FDCWD, p.c_str(), t, 0);
    };
    // A filesystem's clock moves in ticks of a few milliseconds, and a write
    // in the same tick as the download is not one a person can make.
    ::usleep(20 * 1000);
    cab::writeBytes(again + "/a/x.bin", std::string("FIRST\n"));
    check(!skips(), "a file changed at its own size unpacks again");
    check(redo(go) && text(again + "/a/x.bin") == "first\n" && skips(),
          "and the unpacking puts it back, skipped after");
    stampAt(again + "/b/x.bin", 1);
    check(!skips(), "a file one second newer than the archive unpacks again");
    redo(go);
    ::truncate((again + "/b/x.bin").c_str(), 3);
    stampAt(again + "/b/x.bin", 0);
    check(!skips(), "a file cut short unpacks again, though it has the archive's time");
    check(!redo(stop) && !skips(), "and so does an unpacking cancelled before its end");
    check(redo(go) && skips(), "which the next unpacking finishes");
    ::usleep(20 * 1000);
    cab::writeBytes(zip, cab::readBytes(zip));
    check(!skips(), "a new download of the archive unpacks again, the same bytes or not");

    // 7b. AN UNPACKING THAT RUNS OUT OF ROOM SAYS SO, by the error its own
    // write got (cab::noRoom). /dev/full refuses every write with
    // ENOSPC, the drive-full error, so a member's file linked to it is a
    // drive with no room left: a member larger than stdio's buffer fails at
    // its write, a small one at its close. A file size limit refuses with
    // EFBIG, which is no want of room.
    check(cab::noRoom(ENOSPC) && cab::noRoom(EDQUOT),
          "a write refused with ENOSPC or EDQUOT is want of room");
    check(!cab::noRoom(EFBIG) && !cab::noRoom(EIO) && !cab::noRoom(EACCES) &&
              !cab::noRoom(0),
          "EFBIG, EIO and EACCES are not");
    cab::writeBytes(src + "/big/b.bin", std::string(64 * 1024, 'b'));
    cab::writeBytes(src + "/small/s.bin", std::string("s\n"));
    auto unpackInto = [&](const std::string& game, const std::string& member, bool toFull,
                          bool* noRoom, std::string* why) {
        std::vector<uint8_t> zipped;
        if (!cab::zipTree(src, {member}, &zipped, why)) return true;
        const std::string dir = std::string(root) + "/" + game;
        const std::string file = dir + "/" + game + ".zip";
        cab::writeBytes(file, zipped);
        if (toFull) {
            storage::makeDirs(dir + "/" + member.substr(0, member.find('/')));
            ::symlink("/dev/full", (dir + "/" + member).c_str());
        }
        romfile::Kind kind = romfile::Kind::Plain;
        std::string first;
        const std::atomic<bool> cancel{false};
        return romfile::prepareFile(file, dir, "bin", false, &first, &kind, why, cancel, noRoom);
    };
    bool noRoom = false;
    check(::access("/dev/full", W_OK) == 0 &&
              !unpackInto("fullbig", "big/b.bin", true, &noRoom, &why) && noRoom,
          "a member whose write finds the drive full fails the unpacking, for want of room");
    noRoom = false;
    check(!unpackInto("fullsmall", "small/s.bin", true, &noRoom, &why) && noRoom,
          "and so does one whose last bytes the drive refuses at its close");
    noRoom = true;
    {
        void (*oldXfsz)(int) = std::signal(SIGXFSZ, SIG_IGN);
        struct rlimit was{};
        ::getrlimit(RLIMIT_FSIZE, &was);
        struct rlimit tight = was;
        tight.rlim_cur = 16 * 1024;
        ::setrlimit(RLIMIT_FSIZE, &tight);
        const bool done = unpackInto("toobig", "big/b.bin", false, &noRoom, &why);
        ::setrlimit(RLIMIT_FSIZE, &was);
        std::signal(SIGXFSZ, oldXfsz);
        check(!done && !noRoom,
              "a write refused for another reason (a file too big) fails it, not for want of room");
    }

    // 7c. THE FIRMWARE STEP'S ROOM (cache::roomForMissing): what is not yet in
    // bios/ at the server's size, with the overhead; nothing for what is.
    const int64_t pack = 615LL * 1000 * 1000, bios = 524288;
    check(cache::roomForMissing({{pack, -1}, {bios, bios}, {bios, 1000}, {0, -1}}) ==
              pack + bios +
                  static_cast<int64_t>(static_cast<double>(pack + bios) *
                                       cache::kOverheadFraction),
          "firmware not yet here, or here at another size, asks its room, with the overhead");
    check(cache::roomForMissing({{pack, pack}, {bios, bios}}) == 0 &&
              cache::roomForMissing({}) == 0,
          "and firmware already here at the server's size asks none");

    // 7d. THE ROOM THE CONSOLE'S OWN DRIVE KEEPS FOR SAVES AND THE SYSTEM
    // (#766, cache::keptFree): every room check clears the cache down to it,
    // on that drive only, and never refuses for it.
    const std::string root7 = root;
    const int64_t floors = cache::saveFloorBytes(root7) + cache::kSystemReserveBytes;
    const std::string otherDrive = root7 + "/drives/stick/CabinetOS";
    storage::makeDirs(otherDrive);
    check(cache::keptFree(root7) == floors && floors > cache::kSystemReserveBytes,
          "the console's own drive keeps the save floor and the system reserve free");
    check(cache::keptFree(otherDrive) == cache::saveFloorBytes(otherDrive),
          "a games drive keeps the save floor only, for an Xbox game's saves");
    const int64_t ask = 1000LL * 1000 * 1000;
    check(cache::evictionTarget(root7, ask) ==
                  ask + static_cast<int64_t>(static_cast<double>(ask) * cache::kMarginFraction) +
                      floors &&
              cache::evictionTarget(otherDrive, ask) ==
                  ask + static_cast<int64_t>(static_cast<double>(ask) * cache::kMarginFraction) +
                      cache::saveFloorBytes(otherDrive),
          "a download clears the cache down to what it asks, the margin and that room");
    {
        // On this drive as it is: a step that fits with room to spare, but not
        // with that room on top, still clears the cache, and is not refused.
        const std::string old7 = cache::entryPathFor(root7, "nes", 7101, "Old Game", false);
        cab::writeBytes(old7, std::string(4096, 'o'));
        // What fits with its margin and leaves `spare` free, under that room.
        const int64_t free7 = cache::freeBytes(root7);
        const int64_t spare = std::min<int64_t>(floors / 2, free7 / 2);
        const int64_t fits = static_cast<int64_t>(static_cast<double>(free7 - spare) /
                                                  (1.0 + cache::kMarginFraction));
        check(fits > 0 && cache::makeRoom(root7, fits, 0) && !exists(old7),
              "a step that fits but would eat that room clears the cache for it, and goes ahead");
        const std::string old8 = cache::entryPathFor(root7, "nes", 7102, "Older Game", false);
        cab::writeBytes(old8, std::string(4096, 'o'));
        check(!cache::makeRoom(root7, cache::freeBytes(root7) * 4, 0) && !exists(old8),
              "and one that cannot fit clears what it can and is refused");
    }

    // 7d2. A DOWNLOAD TO A GAMES DRIVE IS KEPT BY THAT DRIVE'S ROOM (#766
    // follow-up, cache::mayKeep): the system reserve and the upload queue are
    // the console's own drive's, so a games drive with room for the game and
    // its save floor takes it, while the console's own drive still keeps both.
    {
        const cache::KeepVerdict onMain = cache::mayKeep(root7, 7301, 1000);
        const cache::KeepVerdict onDrive = cache::mayKeep(otherDrive, 7301, 1000);
        check(onMain.floorBytes == floors, "a keep on the console's own drive keeps both");
        check(onDrive.floorBytes == cache::saveFloorBytes(otherDrive),
              "a keep on a games drive keeps its save floor, not the system reserve");
        // A game that leaves the drive its save floor and 100 MB more, far
        // under the system reserve.
        const int64_t room = cache::freeBytes(otherDrive) - cache::saveFloorBytes(otherDrive) -
                             100LL * 1000 * 1000;
        if (room > 0)
            check(cache::mayKeep(otherDrive, 7302, room).allowed,
                  "so a games drive with room for the game and its save floor takes it");
        else
            std::printf("  skip  this drive has no room beyond its save floor to keep a game\n");
        check(!cache::mayKeep(otherDrive, 7303, cache::freeBytes(otherDrive)).allowed,
              "and one without is refused");
    }

    // 7e. THE ROOM A GAME KEPT AS A FOLDER ASKS BEFORE ITS FIRST BYTE (#767):
    // its files and what the one that starts unpacks to, a zip or 7z its core
    // does not open itself, taken as its own size again when RomM lists
    // nothing inside it.
    check(romfile::unpacksByName("Game (USA).zip", "bin|cue|iso", false) &&
              romfile::unpacksByName("Game.7Z", "bin|cue|iso", false),
          "a zip or 7z a core does not open unpacks");
    check(!romfile::unpacksByName("Game.zip", "bin|cue|zip", false) &&
              !romfile::unpacksByName("sfiii3.zip", "zip", true) &&
              !romfile::unpacksByName("Game.chd", "chd", false) &&
              !romfile::unpacksByName("Game.cue", "bin|cue", false),
          "one the core opens, a core that opens its own archives, a CHD and a sheet do not");
    const int64_t folderFiles = 3000, folderZip = 2000;
    check(cache::roomToUnpack(folderFiles, folderZip) ==
              folderFiles + folderZip +
                  static_cast<int64_t>(static_cast<double>(folderFiles) * cache::kOverheadFraction),
          "a folder's files and its zip unpacked are asked at once");

    // 7f. AN XBOX FULL DISC DUMP'S CUT (#768, standalone::installRoom): read
    // off the dump once it is down, its game partition, which is copied out
    // beside it; nothing for a game already cut (an XISO) or another system.
    {
        const std::string xbox = root7 + "/xbox-game";
        storage::makeDirs(xbox);
        const uint64_t redumpAt = 0x18300000ULL;
        auto disc = [&](const std::string& name, uint64_t partition, uint64_t size) {
            const std::string p = xbox + "/" + name;
            const int fd = ::open(p.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
            const char magic[] = "MICROSOFT*XBOX*MEDIA";
            const bool ok = fd >= 0 &&
                            ::pwrite(fd, magic, 20, static_cast<off_t>(partition + 0x10000)) == 20 &&
                            ::ftruncate(fd, static_cast<off_t>(size)) == 0;
            if (fd >= 0) ::close(fd);
            return ok;
        };
        const cab::standalone::Emulator* xemu = cab::standalone::find("xemu");
        const cab::standalone::Emulator* rpcs3 = cab::standalone::find("rpcs3");
        const uint64_t dumpSize = redumpAt + 7000ULL * 1000 * 1000;
        check(xemu && rpcs3 && disc("Game (USA).iso", redumpAt, dumpSize),
              "a full disc dump is made, its game partition 387 MiB in");
        check(xemu && cab::standalone::installRoom(*xemu, xbox) ==
                          static_cast<int64_t>(dumpSize - redumpAt),
              "its install asks room for the game partition it copies out");
        check(rpcs3 && cab::standalone::installRoom(*rpcs3, xbox) == 0,
              "another system's install asks none for it");
        storage::removeEntry(xbox + "/Game (USA).iso");
        check(disc("Game (USA).iso", 0, 7000ULL * 1000 * 1000) && xemu &&
                  cab::standalone::installRoom(*xemu, xbox) == 0,
              "and an XISO, already its game, asks none");
        storage::removeEntry(xbox);
    }

    // 7g. WHAT A DOWNLOAD TAKES AT ITS PEAK (#769, keptBytes): where it goes and
    // whether it may be kept are by the zip and what it unpacks to, not the zip.
    {
        romm::Game z;
        z.id = 7201;
        z.fsName = "Big Game (USA).zip";
        z.sizeBytes = 2500;
        const int64_t guess = cache::roomToUnpack(2500, 0);
        check(keptBytes(z, nullptr, "bin|cue", false) == guess && guess > 2 * 2500,
              "a zip whose contents nobody has read counts its own size again");
        romm::Client::Facts f;
        f.unpacked = 6200;
        f.unpackedOf = 2500;
        rememberFacts(z.id, f);
        check(keptBytes(z, nullptr, "bin|cue", false) == cache::roomToUnpack(2500, 6200),
              "one whose members the game's page read counts the zip and all it unpacks to");
        f.unpackedOf = 1999;
        rememberFacts(z.id, f);
        check(keptBytes(z, nullptr, "bin|cue", false) == guess,
              "members read for another size of the zip are not taken");
        check(keptBytes(z, nullptr, "bin|cue|zip", false) == 2500 &&
                  keptBytes(z, nullptr, "zip", true) == 2500,
              "a zip its core opens itself counts the zip alone");
        romm::Game folder = z;
        folder.multiFile = true;
        romm::Game plain = z;
        plain.fsName = "Big Game (USA).chd";
        check(keptBytes(folder, nullptr, "bin|cue", false) == 2500 &&
                  keptBytes(plain, nullptr, "chd", false) == 2500,
              "a folder, and a file that is no archive, count their size");
    }

    // 8. What a drive may not have yet (unsettled.h, #559). A list of this
    // boot is kept; one from an earlier boot deletes what it names, so the
    // game comes down again; a settle drops the list once the drive has it.
    const std::string un = std::string(root) + "/unsettled-game";
    const std::string unA = un + "/a.bin", unB = un + "/b.bin", unCut = un + "/b.b";
    const std::string unList = storage::configDir() + "/unsettled/77";
    cab::writeBytes(unA, std::string("a\n"));
    cab::writeBytes(unB, std::string("b\n"));
    check(!unsettled::note({unA}), "nothing is listed with no launch begun");
    unsettled::begin(77, "boot-1");
    check(unsettled::note({unA}) && unsettled::note({unA, unB}) && exists(unList),
          "a launch lists the files it marks, on the console's own drive");
    unsettled::begin(77, "boot-1");
    check(exists(unA) && exists(unB), "a second start in the same boot keeps them");
    unsettled::begin(77, "boot-2");
    check(!exists(unA) && !exists(unB) && !exists(unList),
          "a start in a later boot deletes them, and the list");
    cab::writeBytes(unA, std::string("a\n"));
    check(unsettled::note({unA}), "and lists what it writes again");
    unsettled::settle();
    bool dropped = false;
    for (int i = 0; i < 500 && !dropped; ++i) {
        dropped = !exists(unList);
        if (!dropped) ::usleep(10 * 1000);
    }
    check(dropped && exists(unA), "once the drive has them the list goes, and the files stay");
    unsettled::begin(77, "boot-3");
    check(exists(unA), "so a later boot keeps them");
    unsettled::settle();
    cab::writeBytes(unCut, std::string("x"));
    cab::writeBytes(unList, "boot-4\n" + unA + "\n" + unB.substr(0, unB.size() - 2));
    unsettled::begin(77, "boot-5");
    check(!exists(unA) && exists(unCut), "a last line a power cut left unfinished names nothing");
    unsettled::settle();

    storage::removeEntry(root);
    std::printf("\nfiles: %d failure%s\n", failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
