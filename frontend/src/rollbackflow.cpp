// Roll back (#862): the row in Settings, its question and the restart, what
// the first start afterwards asks on Home, and saying that a start went well,
// which hides the boot menu on the next one.

#include "app.h"

#include <cstdio>
#include <ctime>

#include "power.h"
#include "prefs.h"
#include "unit.h"

using namespace design;   // NOLINT: the design system's names (design.h, motion.h, card.h)

namespace {
// Root's own limit is 300 s (cabinetos-update-rollback.service).
constexpr int kRollbackAnswerSeconds = 305;
// Two minutes of Home, or of what was started from it: long enough to have
// seen a console that comes up and then falls over.
constexpr double kGoodStartSeconds = 120.0;
}  // namespace

std::optional<screens::SettingsRow> App::rollbackRow() {
    using K = screens::SettingsRow::Kind;
    const std::string to = rollback::offer();
    if (to.empty()) return std::nullopt;
    // Not while root is on a check or a download: it does one thing at a time.
    return screens::SettingsRow{upd.busy() ? K::Disabled : K::Action, SetRollback,
                                "Roll back to " + to, "", ""};
}

void App::pressRollback() {
    const std::string to = rollback::offer();
    if (to.empty()) {
        sound::play(sound::Cue::Edge);
        return;
    }
    askPin("Enter the PIN", "To roll back", [this, to]() {
        askChoice("Roll back to " + to + "?", "The console restarts.", {"Restart", "Cancel"}, 1,
                  [this](int k) {
                      if (k == 0) startRollback();
                  });
    });
    sound::play(sound::Cue::Activate);
}

// THE POWER MENU'S RESTART, WITH ROOT'S PART DONE BEHIND ITS FADE: the screen
// goes to black at once, as Restart does (power_menu.cpp), and the machine is
// asked once root says the older version starts next. If root cannot, the
// screen comes back and says so.
void App::startRollback() {
    std::string why;
    rollbackAskedAt = std::time(nullptr);   // before root can have answered
    if (!update::start(update::Op::Rollback, &why)) {
        rollbackAskedAt = 0;
        std::fprintf(stderr, "[rollback] could not start: %s\n", why.c_str());
        menuNotice.say("Couldn't roll back", Tone::Problem);
        return;
    }
    std::fprintf(stderr, "[rollback] asked\n");
    updPoll = 0.0f;
    poweringDown = true;
    powerFadeAt = SDL_GetTicksNS();
    curtain.retarget(1.0f, kPowerFade);
}

// Root's answer, waited for at every look at its status (pollUpdate).
void App::followRollback(const update::Status& s) {
    if (rollbackAskedAt == 0) return;
    const bool answered = s.op == update::Op::Rollback && s.at >= rollbackAskedAt;
    if (answered && s.state == update::State::RolledBack) {
        std::fprintf(stderr, "[rollback] %s starts next: restarting\n", s.version.c_str());
        rollbackAskedAt = 0;
        upd = {};   // a download that was waiting is gone
        powerFade = power::Action::Restart;
    } else if (answered && s.state == update::State::Failed) {
        std::fprintf(stderr, "[rollback] failed: %s\n", s.reason.c_str());
        rollbackFailed();
    } else if (std::time(nullptr) - rollbackAskedAt > kRollbackAnswerSeconds) {
        std::fprintf(stderr, "[rollback] no answer\n");
        rollbackFailed();
    }
}

void App::rollbackFailed() {
    rollbackAskedAt = 0;
    poweringDown = false;
    curtain.retarget(0.0f, kCurtainUp);
    menuNotice.say("Couldn't roll back", Tone::Problem);
}

// THE FIRST START ON THE VERSION ROLLED BACK TO. An update that was waiting
// for a restart went with the rollback, so it is not called one that did not
// apply, and the version left is what the last check found until the next one:
// the System update row says it is skipped.
void App::noticeRolledBack() {
    const rollback::Record r = rollback::record();
    if (!rollback::unasked(r, update::bootedVersion(), prefs::get("rollback_asked", ""))) return;
    std::fprintf(stderr, "[rollback] from %s to %s\n", r.from.c_str(), r.to.c_str());
    prefs::set("update_pending", "");
    prefs::set("update_pending_boot", "");
    prefs::set("update_found", r.from);
    rolledBackTo = r.to;
}

// Asked on Home, once: written down as it is asked, so it never comes back.
void App::askRolledBackWhenFree() {
    if (rolledBackTo.empty() || here() != Screen::Home || !freeToAsk()) return;
    prefs::set("rollback_asked", std::to_string(rollback::record().at));
    askChoice("Restored " + rolledBackTo, "", {"Diagnostic report", "Close"}, 0, [this](int k) {
        if (k == 0) openReport();
    });
    rolledBackTo.clear();
}

// THIS START WENT WELL, said once to root, which has GRUB hide the boot menu
// on the next one (/usr/libexec/cabinetos-boot-menu). Counted from Home being
// up, on the clock, so a game played meanwhile counts.
void App::markGoodStart() {
    if (goodStartSaid || shotMode) return;
    if (homeUpAt == 0) {
        if (here() == Screen::Home && !arriving && curtain.value() < 0.01f)
            homeUpAt = SDL_GetTicksNS();
        return;
    }
    if ((SDL_GetTicksNS() - homeUpAt) / 1e9 < kGoodStartSeconds) return;
    goodStartSaid = true;
    std::string why;
    if (!unit::start("cabinetos-boot-good.service", &why))
        std::fprintf(stderr, "[boot] could not mark a good start: %s\n", why.c_str());
}
