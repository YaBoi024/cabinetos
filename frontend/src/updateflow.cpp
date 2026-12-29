// System update: root's answers, the row, the weekly check, Download and
// Restart, and "Updated to" once Home is up (#398, restructure batch e).

#include "app.h"

#include <algorithm>
#include <cstdio>
#include <ctime>

#include "cache.h"
#include "power.h"
#include "prefs.h"
#include "romm.h"

using namespace design;   // NOLINT: the design system's names (design.h, motion.h, card.h)

int64_t App::prefNum(const char* key) {
    return static_cast<int64_t>(std::strtoll(prefs::get(key, "0").c_str(), nullptr, 10));
}

// "1.4 GB", "312.5 MB", "under 1 MB". One decimal, so a base image in
// gigabytes and a small update in megabytes both read. Below a megabyte one
// decimal prints 0.0, which reads as nothing at all, so it says "under 1 MB".
std::string App::updBytes(int64_t b) {
    if (b < 1000000) return "under 1 MB";
    char buf[32];
    const double mb = static_cast<double>(b) / 1e6;
    if (mb >= 1000.0) std::snprintf(buf, sizeof buf, "%.1f GB", mb / 1000.0);
    else std::snprintf(buf, sizeof buf, "%.1f MB", mb);
    return std::string(buf);
}

// "0.4 of 2.1 MB": one unit, the total's. A total under a megabyte is
// "under 1 MB" alone, since both of its numbers would print 0.0.
std::string App::updOf(int64_t done, int64_t total) {
    if (total < 1000000) return updBytes(total);
    char buf[48];
    const bool gb = total >= 1000000000;
    const double d = static_cast<double>(done) / (gb ? 1e9 : 1e6);
    const double t = static_cast<double>(total) / (gb ? 1e9 : 1e6);
    std::snprintf(buf, sizeof buf, "%.1f of %.1f %s", d, t, gb ? "GB" : "MB");
    return std::string(buf);
}

// "2026.11.09.3 · 312.5 MB", or the version alone when the size is 0.
// Root writes 0 when it could not work the size out, so 0 is not known to
// be small, and no size is said rather than a wrong one.
std::string App::updVersionSize(const std::string& version, int64_t size) {
    return size > 0 ? version + " \xC2\xB7 " + updBytes(size) : version;
}

// "Checked today", by the calendar here, not by 24-hour periods.
auto App::updChecked() -> std::string {
    const int64_t at = prefNum("update_checked");
    // Never checked says nothing: the row alone, and pressing it checks.
    // MMagTech, 2026-09-25.
    if (at <= 0) return std::string();
    auto dayOf = [](std::time_t t) {
        std::tm tm{};
        localtime_r(&t, &tm);
        tm.tm_hour = 12;
        tm.tm_min = tm.tm_sec = 0;
        return static_cast<int64_t>(std::mktime(&tm) / 86400);
    };
    const int64_t days = dayOf(std::time(nullptr)) - dayOf(static_cast<std::time_t>(at));
    if (days <= 0) return "Checked today";
    if (days == 1) return "Checked yesterday";
    return "Checked " + std::to_string(days) + " days ago";
}

// What the last successful check found, when nothing has run this boot:
// an update, or not (the version rolled back from is not, rollback.h).
rollback::Find App::updFind() {
    return rollback::findIs(prefs::get("update_found", ""), update::bootedVersion(),
                            rollback::record());
}

// THE SERVER'S RomM AS SYSTEM UPDATE GOES BY IT: what a heartbeat said this
// run, or, with RomM out of reach since the start, the version last heard,
// written down by pollUpdate (#346; settled 2026-11-17). Empty when the
// console has never heard one.
std::string App::updRommSeen() {
    const std::string heard = romm::heardServerVersion();
    return heard.empty() ? prefs::get("romm_version", "") : heard;
}

// Whether an update that needs RomM `needed` waits for the server to be
// updated: the server's is older, or not a version the console can compare
// (never heard, or "development"). The rule: the console needs the RomM the
// wiki names, or newer (cabinetos.env).
bool App::updHeld(const std::string& needed) {
    return update::rommFor(updRommSeen(), needed) != update::Romm::NewEnough;
}

// What is needed, not what the server has (MMagTech, 2026-11-17).
std::string App::updNeeds(const std::string& needed) {
    return "Needs RomM " + needed + " or newer.";
}

screens::SettingsRow App::updateRow() {
    using K = screens::SettingsRow::Kind;
    std::string value, detail;
    switch (upd.state) {
        case update::State::Checking:
            value = "Checking\xE2\x80\xA6";
            break;
        case update::State::UpToDate:
            value = "Up to date";
            detail = updChecked();
            break;
        case update::State::Available:
            value = "Update available";
            detail = updHeld(upd.romm) ? updNeeds(upd.romm) : updVersionSize(upd.version, upd.size);
            break;
        case update::State::Skipped:
            value = "Skipped " + upd.version;
            detail = updChecked();
            break;
        case update::State::Downloading: {
            const int pct = upd.total > 0
                ? static_cast<int>(std::min<int64_t>(100, upd.done * 100 / upd.total)) : 0;
            value = std::to_string(pct) + "%";
            // A total of 0 is a size root could not work out: the
            // percentage alone until bootc says how much it is fetching.
            detail = upd.total > 0 ? updOf(upd.done, upd.total) : std::string();
            break;
        }
        case update::State::Installing: {
            // Time and bytes, because unpacking has no honest percentage
            // and a spinner would not show it is not frozen.
            const int64_t secs = std::max<int64_t>(0, std::time(nullptr) - upd.since);
            value = "Installing\xE2\x80\xA6";
            detail = (secs >= 60 ? std::to_string(secs / 60) + "m " : std::string()) +
                     std::to_string(secs % 60) + "s, " + updBytes(upd.written) + " written";
            break;
        }
        case update::State::Ready:
            value = "Restart to update";
            detail = upd.version;
            break;
        case update::State::Failed:
            value = upd.op == update::Op::Download ? "Couldn't update" : "Couldn't check";
            detail = upd.reason;
            break;
        case update::State::RolledBack:   // the console is restarting
        case update::State::None: {
            const rollback::Find find = updFind();
            if (find == rollback::Find::Skipped) {
                value = "Skipped " + prefs::get("update_found", "");
                detail = updChecked();
            } else if (find == rollback::Find::Update) {
                const std::string needs = prefs::get("update_romm", "");
                value = "Update available";
                detail = updHeld(needs) ? updNeeds(needs)
                                        : updVersionSize(prefs::get("update_found", ""),
                                                         prefNum("update_size"));
            } else if (prefNum("update_checked") > 0) {
                value = "Up to date";
                detail = updChecked();
            }
            break;
        }
    }
    return screens::SettingsRow{K::Action, SetUpdate, "System update", detail, value};
}

// Start root's check or download, and say so at once rather than when
// root's first write lands. A refusal is said in the row: the unit is not
// in this image, or polkit said no.
void App::startUpdate(update::Op op, bool automatic) {
    // ROOM FOR THE UPDATE FIRST (#766): its download lands on the console's
    // own drive, on the filesystem the cache is on, so the cache is cleared
    // down to the room the drive keeps for the system and saves
    // (cache::keptFree). Nothing is cleared on a drive that already has it,
    // which is the ordinary case and costs one look. Not while a game comes
    // down or is played, whose own room check keeps the same room and whose
    // files are open.
    if (op == update::Op::Download && !launchJob.busy() && !playing && !standaloneRun.active())
        cache::makeRoom(storage::root(), 0);
    std::string why;
    update::Status said;
    said.op = op;
    said.at = std::time(nullptr);
    if (update::start(op, &why)) {
        said.state = update::State::Checking;
    } else {
        said.state = update::State::Failed;
        updAskAfterCheck = false;   // no check is coming to answer it
        said.reason = why.find("not found") != std::string::npos ? "Not in this image" : why;
        if (said.reason.size() > 60) said.reason.resize(60);
    }
    upd = said;
    updSaidAt = said.at;
    updAuto = automatic;
    if (here() == Screen::Settings) buildSettings();
}

// "UPDATE AVAILABLE": DOWNLOAD OR LATER. A check that finds something
// used to stop at the row, and the second press that downloads was
// nowhere on screen. MMagTech on the TV, 2026-09-25: *"i have to click
// again even though it doesnt indicate it."* Now the check a person
// pressed opens this, the row opens it again, and Download goes to the
// PIN. The same shape as "Update ready", so an update is: check,
// Download, Restart now.
//
// HELD BACK (#346): the line says which RomM it needs and Download is
// greyed out, so Later is the one answer, until the server is updated.
void App::askUpdateDownload() {
    const bool held = updHeld(upd.romm);
    const std::string detail = held ? updNeeds(upd.romm) : updVersionSize(upd.version, upd.size);
    askChoice("Update available", detail, {"Download", "Later"}, 0, [&](int k) {
        if (k != 0) return;
        askPin("Enter the PIN", "To update",
               [&]() { startUpdate(update::Op::Download, /*automatic=*/false); });
    });
    if (held) choiceScreen.setDisabled({true, false});
}

// "Update ready", once per staged version. Restart now is the Power
// menu's Restart: logind holds the machine while saves upload (PR #52),
// which is the "waits for saves" Sign out has. Later leaves it staged for
// the next Restart or Power off, and the row says "Restart to update".
void App::askUpdateReady() {
    askChoice("Update ready", upd.version, {"Restart now", "Later"}, 0, [&](int k) {
        if (k != 0) return;
        std::fprintf(stderr, "[update] restart now, into %s\n", upd.version.c_str());
        power::act(power::Action::Restart);
    });
}

void App::readUpdateCheckAtStart() {
    updWeekly = prefs::get("update_check", "manual") == "weekly";
}

void App::tickUpdateTimer(float dt) {
    updAutoWait -= dt;
}

void App::pollUpdate() {
    // THE SERVER'S RomM, WRITTEN DOWN EACH TIME A HEARTBEAT ANSWERS WITH
    // ANOTHER, so a start with RomM out of reach still knows the last one
    // (#346). A server just updated frees a held update at once: the row,
    // and the panel if it is up.
    const std::string heard = romm::heardServerVersion();
    if (!heard.empty() && heard != updRommWritten) {
        if (prefs::get("romm_version", "") != heard) prefs::set("romm_version", heard);
        updRommWritten = heard;
        std::fprintf(stderr, "[update] the server's RomM is %s\n", heard.c_str());
        if (upd.state == update::State::Available && choiceScreen.isOpen() &&
            choiceScreen.title() == "Update available") {
            const bool held = updHeld(upd.romm);
            choiceScreen.setDetail(held ? updNeeds(upd.romm)
                                        : updVersionSize(upd.version, upd.size));
            choiceScreen.setDisabled({held, false});
        }
        if (here() == Screen::Settings) buildSettings();
    }
    update::Status s = update::read();
    followRollback(s);
    // A rollback's answer is not the row's: it keeps what it said.
    if (s.op == update::Op::Rollback) s = upd;
    const bool mine = updSaidAt == 0 || s.at >= updSaidAt;
    const bool changed = s.state != upd.state || s.at != upd.at || s.done != upd.done ||
                         s.written != upd.written || s.version != upd.version ||
                         s.reason != upd.reason;
    if (mine && changed) {
        upd = s;
        updSaidAt = 0;
        std::fprintf(stderr, "[update] %s%s%s%s\n",
                     s.state == update::State::Checking      ? "checking"
                     : s.state == update::State::UpToDate    ? "up to date"
                     : s.state == update::State::Available   ? "available "
                     : s.state == update::State::Skipped     ? "skipped "
                     : s.state == update::State::Downloading ? "downloading "
                     : s.state == update::State::Installing  ? "installing "
                     : s.state == update::State::Ready       ? "ready "
                     : s.state == update::State::Failed      ? "failed: "
                                                             : "none",
                     s.version.c_str(),
                     !s.version.empty() && !s.reason.empty() ? ", " : "",
                     s.reason.c_str());
        if (s.state == update::State::Available && !s.romm.empty()) {
            const std::string seen = updRommSeen();
            std::fprintf(stderr, "[update] it needs RomM %s; the server's is %s: %s\n",
                         s.romm.c_str(), seen.empty() ? "not heard" : seen.c_str(),
                         updHeld(s.romm) ? "held back" : "offered");
        }
        // A check that finished: remember when, and what it found.
        // Both kinds of check write the "Checked" line.
        if ((s.state == update::State::UpToDate || s.state == update::State::Available ||
             s.state == update::State::Skipped) &&
            s.at > prefNum("update_checked")) {
            prefs::set("update_checked", std::to_string(s.at));
            prefs::set("update_found",
                       s.state == update::State::UpToDate ? "" : s.version);
            prefs::set("update_size", std::to_string(s.size));
            prefs::set("update_romm", s.state == update::State::Available ? s.romm : "");
            if (s.state == update::State::Available &&
                prefs::get("update_announced", "") != s.version) {
                // Once per new version, and only when nobody asked:
                // a check somebody pressed answers in its own row.
                if (updAuto) menuNotice.say("Update available", Tone::Info);
                prefs::set("update_announced", s.version);
            }
        }
        // Staged: ask once per version, remembering the boot it was
        // staged in so the next boot can tell whether it applied.
        if (s.state == update::State::Ready &&
            (prefs::get("update_pending", "") != s.version ||
             prefs::get("update_pending_boot", "") != update::bootId())) {
            prefs::set("update_pending", s.version);
            prefs::set("update_pending_boot", update::bootId());
            updReadyPanel = true;
            updReadyAfterGame = playing;
        }
        // The weekly check says nothing when it fails; it tries again
        // later, which is how "offline skips it" and "reconnecting
        // catches up" both happen with no separate trigger.
        // The answer to a check somebody pressed: an update opens the
        // panel, if they are still in Settings and nothing else is up.
        if (updAskAfterCheck && !s.busy()) {
            updAskAfterCheck = false;
            if (s.state == update::State::Available && here() == Screen::Settings &&
                !choiceScreen.isOpen() && !pinScreen.isOpen() && !keyboard.isOpen())
                askUpdateDownload();
        }
        if (!s.busy()) updAuto = false;
        if (here() == Screen::Settings) buildSettings();
    } else if (upd.state == update::State::Installing && here() == Screen::Settings) {
        buildSettings();   // the clock on "Installing…" moves by itself
    }
    // WEEKLY: on Home, no game, nothing else under way, more than seven
    // days since the last check that worked, and not more than once
    // every half hour while it keeps failing.
    if (updWeekly && !playing && here() == Screen::Home && !upd.busy() &&
        upd.state != update::State::Ready && updAutoWait <= 0.0f &&
        std::time(nullptr) - prefNum("update_checked") > 7 * 86400) {
        updAutoWait = 1800.0f;
        std::fprintf(stderr, "[update] weekly check\n");
        startUpdate(update::Op::Check, /*automatic=*/true);
    }
}

// Nothing is up that a question of the console's own would cover.
bool App::freeToAsk() {
    return !playing && !overlayOpen && !choiceScreen.isOpen() && !pinScreen.isOpen() &&
           !keyboard.isOpen() && !accountsOpen && leaving == Leave::None && switchPendingId == 0 &&
           !whoScreen.visible() && curtain.value() < 0.01f;
}

// NEVER DURING A GAME. Ready while playing waits for the game to be
// closed, then asks once on Home; ready anywhere else asks at once,
// unless something else is already asking.
void App::askReadyWhenFree() {
    if (updReadyPanel && freeToAsk() && (!updReadyAfterGame || here() == Screen::Home)) {
        updReadyPanel = false;
        askUpdateReady();
    }
}

void App::sayUpdatedTo() {
    if (!updStartNotice.empty() && !playing && here() == Screen::Home &&
        curtain.value() < 0.01f) {
        menuNotice.say(updStartNotice, updStartTone);
        updStartNotice.clear();
    }
}

void App::pressUpdate() {
    // ONE ROW, AND WHAT IT DOES IS WHAT IT SAYS: check, fetch
    // (behind the PIN: an update can be gigabytes and replaces
    // the system, so the owner decides when), restart, or
    // retry. Busy, it does nothing. docs/SETTINGS.md, System.
    // ONLY THIS BOOT'S ANSWER OPENS THE PANEL (#485, SETTINGS-19). With
    // nothing run since the start, the row's "Update available" is the
    // remembered check's, and the panel named its version and size while
    // Download fetched whatever was newest by then. That press checks
    // first, as any other, and the panel opens on the fresh answer.
    const bool available = upd.state == update::State::Available;
    const bool retryDownload = upd.state == update::State::Failed && upd.op == update::Op::Download;
    if (upd.busy()) {
        sound::play(sound::Cue::Edge);
    } else if (upd.state == update::State::Ready) {
        askUpdateReady();
        sound::play(sound::Cue::Activate);
    } else if (available) {
        askUpdateDownload();
        sound::play(sound::Cue::Activate);
    } else if (retryDownload) {
        // Held back since (#346): the panel says so, Download greyed out.
        if (updHeld(upd.romm))
            askUpdateDownload();
        else
            askPin("Enter the PIN", "To update",
                   [&]() { startUpdate(update::Op::Download, /*automatic=*/false); });
        sound::play(sound::Cue::Activate);
    } else {
        updAskAfterCheck = true;
        startUpdate(update::Op::Check, /*automatic=*/false);
        sound::play(sound::Cue::Activate);
    }
}
