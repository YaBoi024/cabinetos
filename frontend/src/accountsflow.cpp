// Who the console is: Who's playing? (whosplaying.h), switching, adding
// somebody, removing somebody and signing out, with the workers' results the
// frame takes (#398, restructure batch e).

#include "app.h"

#include <cstdio>
#include <utility>

#include "accountremove.h"
#include "guest.h"
#include "sound.h"
#include "storage.h"

using namespace design;   // NOLINT: the design system's names (design.h, motion.h, card.h)

// SWITCHING WHO THE CONSOLE IS. Open question 26, and the half that
// `accounts::activate` deliberately does not do.
//
// THE LIST OF WHAT BELONGS TO AN ACCOUNT WAS WORKED OUT FROM
// `storage::userDir`'s children AND FROM WHAT THE STARTUP PATH BUILDS,
// before this was written rather than after somebody saw their sister's
// save. It is:
//
//   the token           -> accounts::activate
//   who we are          -> adoptUser, which asks /api/users/me again
//   recents, favourites -> loadLibrary; they are RomM's play history and
//   the hero, the shelf    they are per person, not per console
//   the kept badges     -> refreshKeeps, which reads this person's keeps
//
// **THE CATALOGUE IS PER ACCOUNT TOO, AND I HAD THIS WRONG.** This comment
// used to say the library of games is the same for everybody because there
// is one server per console, and that the refetch was incidental. Measured
// 2026-09-21 on the real server: MMagTech sees 1147 games and vivian sees
// 412. RomM scopes a library to the user, so the catalogue belongs on the
// list above rather than beside it.
//
// The code was already right — `loadLibrary` fetches the lot in one pass,
// so everything was being replaced regardless. It is the REASONING that was
// wrong, which matters because the next person to optimise this would have
// read that comment and skipped the refetch.
//
// ONE THING REFUSES THE SWITCH: a game running, because of a save reaching
// the wrong person rather than tidiness. MMagTech asked how you would even
// switch mid-game, and the answer is that you cannot. A save still going up
// and the library reloading after an offline start refused it too, until
// 2026-12-18: each upload goes with its owner's own login now (uploader.h,
// signInAs), and the reload with the person it started for (followServer).
auto App::switchAccount(int id, std::string* why) -> bool {
    // **UNREACHABLE THROUGH THE UI TODAY, AND KEPT ANYWAY.** While a game
    // runs the core owns the pad outright (`InputOwner::Game`), the bar is
    // not drawn at all (`if (!playing && ...)`), and the only overlay is
    // the pause menu, whose four rows are Resume, Save state, Load latest
    // and Exit. There is no way to reach the chip. Nothing but
    // `--switch-account` can make this branch fire.
    //
    // It stays because the hazard it names is real and the door is one row
    // wide: consoles do offer user switching from a pause menu, and the
    // day anybody adds that row this is what stops a running game's save
    // being filed under the wrong person — the core writes its card at
    // unload and `filesave` puts it under `storage::currentUser()`, which
    // a switch has just changed.
    //
    // **Do not read this as a tested guard.** It has never fired in
    // anger and it cannot until something calls this while a game runs.
    if (playing) {
        if (why) *why = "Quit the game before switching accounts.";
        return false;
    }
    // A read of the last person's library is for nobody now (#730). It is
    // never waited for. A reload after an offline start, out now, is for
    // the person it started for, and is not taken once they are not signed
    // in (followServer, `forAccount`).
    dropLibraryRead();

    // A REFUSED SWITCH PUTS THE LAST PERSON BACK (#398, SETTINGS-01).
    // `activate` writes the new id into accounts.json before anything below
    // can fail, and adoptUser moves the save folder, so every refusal from
    // here on undoes both. Left half switched, the console kept the last
    // person's Home and save folder under the new person's login and colour,
    // and sent one person's saves to the other's RomM account. Going back
    // can fail too; then it is only logged.
    const int was = accounts::activeId();
    const storage::User wasUser = storage::currentUser();
    const auto refuse = [&](const std::string& message) {
        if (why) *why = message;
        std::string e;
        if (was != 0 && !accounts::activate(was, liveClient, &e))
            std::fprintf(stderr, "[accounts] could not go back to %d: %s\n", was, e.c_str());
        storage::setCurrentUser(wasUser);
        std::fprintf(stderr, "[accounts] switch to %d refused (%s), back to %d\n", id,
                     message.c_str(), was);
        return false;
    };

    // Its own words in the journal, not on the television (#485): "account
    // 13's token would not load" is a line for whoever reads the log.
    std::string err;
    if (!accounts::activate(id, liveClient, &err)) {
        std::fprintf(stderr, "[accounts] %s\n", err.c_str());
        return refuse("Couldn't switch.");
    }
    // OFFLINE (#88): the person is who accounts.json says, and Home is
    // the games on the drive, which are the console's and not anybody's
    // (MMagTech, 2026-10-05). Their saves are their own, as always.
    if (romm::serverAway()) {
        if (!adoptAccountOffline(id)) return refuse("Couldn't switch.");
        lib = offlineLibrary();
        libFromDrive = true;   // loaded properly when the server answers
        libraryScreen.build(platformTiles, collectionTiles);
        homeFromTheStart();
        refreshKeeps();
        std::fprintf(stderr, "[accounts] switched to %d offline, %zu games\n", id,
                     cards.size());
        return true;
    }
    // ASKED AGAIN, NOT ASSUMED. The token changed, so the answer to "who is
    // this" changed, and every save path below is built from it. When the
    // server does not answer, adoptUser falls back to user.json, which still
    // names the last person: that is a refusal too, not a switch
    // (SETTINGS-02). An account's id is its RomM user id.
    if (!adoptUser(liveClient) || storage::currentUser().id != id)
        return refuse("The server would not say who that is.");

    // BUILT BESIDE THE LIVE ONE AND ONLY THEN SWAPPED IN. The store is a
    // single object now, so a failed switch must not have half-replaced it.
    Library fresh = loadLibrary(liveClient, storage::currentUser());
    // NOT `cards.empty()`, which this asked until open question 28. Cards
    // are recents and favourites now, so somebody who has played nothing
    // and starred nothing has none — and a real account with a working
    // server would have been refused. The platform list is what says the
    // server answered.
    if (noSystems(fresh)) {
        // Home left as it was rather than blanked, with the last person back
        // in to match it: an empty Home is worse than theirs.
        return refuse("That account's library came back empty.");
    }
    lib = std::move(fresh);
    libraryLoaded();
    libraryScreen.build(platformTiles, collectionTiles);
    startCoverFill();
    // HOME STARTS OVER FOR THE NEW PERSON: the first card of Recent, every
    // row scrolled back. Where the last person was is meaningless in a
    // different set of cards, and was out of range whenever the new set
    // was shorter.
    homeFromTheStart();
    refreshKeeps();
    // AFTER AN OFFLINE START, with the server back: this is the library from
    // the server, so the reload waiting for it is not run on top of it, which
    // put Home back to its first card a few seconds after the switch.
    if (libFromDrive) libraryFromServerAgain();

    const storage::User& now = storage::currentUser();
    std::fprintf(stderr, "[accounts] switched to %d - %s, %zu games\n", now.id,
                 now.name.c_str(), cards.size());
    return true;
}

void App::startAddAccount() {
    // ABOVE THE RUNNING TEST (SETTINGS-05): back out and come in again while
    // the code is live, and open() has just cleared the screen while the
    // poll runs on. The code is shown again from the running job, rather
    // than "Getting a code" until it expires.
    shownPairCode = false;
    if (addJob->running.load()) return;
    if (!rommAddress) {
        accountScreen.setNotice("This console has no server address.");
        return;
    }
    addJob->running = true;
    { std::lock_guard<std::mutex> lk(addJob->m);
      addJob->haveCode = addJob->finished = addJob->ok = false;
      addJob->err.clear(); }
    const std::string addr = rommAddress;
    if (addJob->th.joinable()) addJob->th.join();
    addJob->th = std::thread([addJob = addJob, addr]() {
        romm::Client c;              // ITS OWN. See the comment above.
        std::string err;
        if (!c.setAddress(addr, &err)) {
            std::lock_guard<std::mutex> lk(addJob->m);
            addJob->err = err; addJob->finished = true; addJob->running = false;
            return;
        }
        romm::Pairing p;
        if (!c.beginPairing(&p, &err)) {
            std::lock_guard<std::mutex> lk(addJob->m);
            addJob->err = err; addJob->finished = true; addJob->running = false;
            return;
        }
        { std::lock_guard<std::mutex> lk(addJob->m);
          addJob->pairing = p; addJob->haveCode = true; }

        // ON THE PAIRING'S OWN INTERVAL, and it expires in minutes — the
        // loop ends rather than running for ever, because a code nobody
        // approved is not an error worth blocking on.
        const int tries = p.expiresIn > 0 ? (p.expiresIn / (p.intervalSeconds > 0 ? p.intervalSeconds : 5)) + 1 : 60;
        for (int i = 0; i < tries; ++i) {
            {
                std::unique_lock<std::mutex> lk(addJob->m);
                if (addJob->wake.wait_for(
                        lk, std::chrono::seconds(p.intervalSeconds > 0 ? p.intervalSeconds : 5),
                        [&] { return addJob->stop; })) {
                    addJob->running = false;
                    return;
                }
            }
            const int state = c.pollPairing(p, &err);
            if (state == 0) continue;
            if (state < 0) break;
            std::string aerr;
            accounts::Paired who;
            const bool wrote = accounts::recordPairing(c, &who, &aerr);
            if (wrote && !who.isNew) addJob->repaired = who.id;
            std::lock_guard<std::mutex> lk(addJob->m);
            addJob->ok = wrote;
            addJob->who = who;
            if (!wrote) addJob->err = aerr;
            addJob->finished = true; addJob->running = false;
            return;
        }
        std::lock_guard<std::mutex> lk(addJob->m);
        if (addJob->err.empty()) addJob->err = "expired";
        addJob->finished = true; addJob->running = false;
    });
    addAccountScreen.setBusy(true);
}

// Rebuilt from the store, which is the only thing that knows.
void App::refreshAccountRows() {
    // EVERYBODY EXCEPT WHOEVER IS SIGNED IN. The chip directly above the
    // panel is that person's row already; listing them again is the
    // redundancy MMagTech spotted in the first capture.
    std::vector<screens::AccountRow> rows = everybody();
    std::erase_if(rows, [active = accounts::activeId()](const screens::AccountRow& r) {
        return r.id == active;
    });
    accountScreen.setRows(std::move(rows));
    accountScreen.setAddEnabled(!romm::serverAway());
}

// WHO CAN BE REMOVED: everybody but whoever is signed in (the store
// refuses them) and the owner (the store refuses them too). Guest last.
std::vector<accounts::Account> App::removableAccounts() {
    std::vector<accounts::Account> out;
    const int active = accounts::activeId(), owner = accounts::ownerId();
    for (const accounts::Account& a : accounts::all())
        if (a.id != active && a.id != owner) out.push_back(a);
    if (guest::on() && active != storage::kGuestId) {
        accounts::Account g;
        g.id = storage::kGuestId;
        g.name = guest::kName;
        out.push_back(g);
    }
    return out;
}

void App::removeGuest() {
    std::string err;
    if (!guest::remove(&err)) {
        std::fprintf(stderr, "[guest] could not remove: %s\n", err.c_str());
        menuNotice.say(std::string("Couldn't remove ") + guest::kName, Tone::Problem);
    }
    refreshAccountRows();
    buildSettings();
}

void App::finishRemove(const accounts::Account& who) {
    std::string err;
    if (!removePersonNow(who, &err)) {
        std::fprintf(stderr, "[accounts] could not remove %d: %s\n", who.id, err.c_str());
        menuNotice.say("Couldn't remove " + who.name, Tone::Problem);
    }
    // Gone, or listed still and owed again by the next resend.
    uploader.release();
    refreshAccountRows();
    buildSettings();
}

void App::startRemove(const accounts::Account& who) {
    if (removeJob->running.load()) return;
    std::string err;
    if (!accounts::canRemove(who.id, &err)) {
        std::fprintf(stderr, "[accounts] could not remove %d: %s\n", who.id, err.c_str());
        return;
    }
    // NOT WHILE AN UPLOAD IS GOING, as Sign out is not: the queue sends
    // everyone's owed saves, theirs too, so the same file could go to RomM
    // twice at once. Then theirs are held until they are gone or stay
    // (Uploader::hold), so none is in flight when their folder goes.
    if (const int owed = uploader.pending(); owed > 0) {
        std::fprintf(stderr, "[accounts] remove waits: %d upload(s) going\n", owed);
        menuNotice.say(owed == 1 ? "A save is still uploading" : "Saves are still uploading",
                       Tone::Info);
        return;
    }
    uploader.hold({who.id});
    removeJob->running = true;
    { std::lock_guard<std::mutex> lk(removeJob->m);
      removeJob->finished = false; removeJob->left = 0; removeJob->who = who;
      removeJob->everyone = false; }
    menuNotice.say("Removing " + who.name, Tone::Info);
    const std::string addr = rommAddress ? rommAddress : "";
    // The last send has finished (running was false), so this join is quick.
    if (removeJob->th.joinable()) removeJob->th.join();
    removeJob->th = std::thread([job = removeJob.get(), who, addr]() {
        const int left = sendOwedBeforeRemoving(who, addr, &job->stop);
        std::lock_guard<std::mutex> lk(job->m);
        job->left = left;
        job->finished = true;
        job->running = false;
    });
}

// SIGN OUT SENDS FIRST TOO, the same way (MMagTech, 2026-10-05: "the two
// screens and behavior should be similar"). Everyone's owed saves go with
// their own logins now, not at the queue's next try, because the sign out
// deletes them.
void App::startSignOut() {
    if (removeJob->running.load()) return;
    // NOT WHILE AN UPLOAD IS GOING (#483, FILES-11): the send below covers
    // everyone the queue does, so the same file could go to RomM twice at
    // once. Then everyone is held (Uploader::hold) until the console
    // starts again, or the sign out is called off.
    if (const int owed = uploader.pending(); owed > 0) {
        std::fprintf(stderr, "[accounts] sign out waits: %d upload(s) going\n", owed);
        menuNotice.say(owed == 1 ? "A save is still uploading" : "Saves are still uploading",
                       Tone::Info);
        return;
    }
    {
        std::vector<int> ids;
        for (const accounts::Account& a : accounts::all()) ids.push_back(a.id);
        uploader.hold(ids);
    }
    removeJob->running = true;
    { std::lock_guard<std::mutex> lk(removeJob->m);
      removeJob->finished = false; removeJob->left = 0;
      removeJob->who = accounts::Account{}; removeJob->everyone = true; }
    menuNotice.say("Signing out", Tone::Info);
    const std::string addr = rommAddress ? rommAddress : "";
    if (removeJob->th.joinable()) removeJob->th.join();
    removeJob->th = std::thread([job = removeJob.get(), addr]() {
        int left = 0;
        // STOPPED BETWEEN PEOPLE TOO (#484): told to stop at exit, it went
        // on to ask the server for each person left, a heartbeat each.
        for (const accounts::Account& a : accounts::all()) {
            if (job->stop.load()) break;
            left += sendOwedBeforeRemoving(a, addr, &job->stop);
        }
        std::lock_guard<std::mutex> lk(job->m);
        job->left = left;
        job->finished = true;
        job->running = false;
    });
}

// ---- An account switch, behind the curtain ---------------------------
//
// The request (the account panel's SwitchAccount) only sets these. Each
// frame this brings the curtain down; once it is fully down and a frame
// with the name on it has been shown, it runs the blocking switch, then
// lifts the curtain on the new person's Home. MMagTech, 2026-09-24: the UI
// stalled on a switch with nothing to say why.
// (switchPendingId, switchLabel and switchCurtainFrames are declared by
// the curtain, further up, because the account panel's apply sets them.)
void App::pumpSwitch() {
    if (!switchPendingId) return;
    curtain.retarget(1.0f, kCurtainDown);
    if (curtain.value() < 0.995f) return;
    if (switchShownAt == 0) {
        whoScreen.close();
        switchShownAt = SDL_GetTicks();
        switchText.smooth = true;
        switchText.retarget(1.0f, kSwitchTextFade);
        // THE CURTAIN TURNS THEIR COLOUR while it says their name, rather
        // than the colour jumping behind it. A switch that fails puts it
        // back below.
        look::setColour(accountColour(switchPendingId));
        applyAccountSounds(switchPendingId);
    }
    if (!switchDone) {
        // Two frames at full curtain, so the name is on the television
        // before the frame loop stops for the network.
        if (++switchCurtainFrames < 3) return;
        const Uint64 t0 = SDL_GetTicks();
        switchWhy.clear();
        switchOk = switchAccount(switchPendingId, &switchWhy);
        // Whoever is active now: the new person, or the last one again
        // when the switch was refused (switchAccount puts them back).
        ra::useAccount(accounts::activeId());
        std::fprintf(stderr, "[accounts] switch took %llu ms\n",
                     static_cast<unsigned long long>(SDL_GetTicks() - t0));
        switchDone = true;
        // Straight to Home, because everything behind it belonged to the
        // last account. Behind the curtain, so it is ready when it lifts.
        if (switchOk) {
            chosenThisRun = true;
            linkupFollowGuest();
            stack.clear();
            stack.push_back(Screen::Home);
            keptGridQuery.clear();
        }
    }
    // THE NAME STAYS UP LONG ENOUGH TO READ. A switch usually takes a
    // quarter of a second, and the curtain dropping and lifting around
    // that read as a glitch: MMagTech, 2026-09-24, *"the account switch
    // text flash to fast that it just seems like a glitch"*. A slow
    // switch is not held any longer than it took. Starting value.
    constexpr Uint64 kSwitchHoldMs = 700;
    if (SDL_GetTicks() - switchShownAt < kSwitchHoldMs) return;
    // The name goes before the curtain does.
    switchText.retarget(0.0f, kSwitchTextFade);
    if (switchText.value() > 0.01f) return;
    const bool ok = switchOk;
    const std::string why = switchWhy;
    switchPendingId = 0;
    switchDone = false;
    switchShownAt = 0;
    if (!ok) {
        applyAccountColour(false);
        applyAccountSounds(accounts::activeId());
        // Back to where they were chosen, saying why, with the old person
        // still in.
        if (switchFromWho) {
            askWhosPlaying("the switch did not happen");
            whoScreen.setNotice(why);
        } else {
            accountsOpen = true;
            barFocused = true;
            barSlot = BarAccount;
            refreshAccountRows();
            accountScreen.open();
            accountScreen.setNotice(why);
        }
        sound::play(sound::Cue::Edge);
    }
    curtain.retarget(0.0f, kCurtainUp);
}

void App::takeAccountResults() {
    // A removal's or a sign out's sending done (#194): go ahead, or ask
    // the same question again with what would be lost, when something
    // could not reach RomM. The words are Sign out's own, for both
    // (MMagTech, 2026-10-05). No count and no list. Focus on Cancel,
    // which keeps everything.
    {
        bool fin = false, everyone = false;
        int left = 0;
        accounts::Account who;
        {
            std::lock_guard<std::mutex> lk(removeJob->m);
            fin = removeJob->finished;
            left = removeJob->left;
            who = removeJob->who;
            everyone = removeJob->everyone;
            removeJob->finished = false;
        }
        // WHOEVER STAYS IS LET GO (Uploader::hold): Cancel, Back, or a
        // removal that is done. Signing out, they stay held until the
        // console starts again.
        if (fin && everyone && left == 0) startLeaving(Leave::SignOut, "Signing out");
        if (fin && everyone && left > 0) {
            askChoice("Sign out?", "Saves waiting to upload will be lost.",
                      {"Sign out", "Cancel"}, 1, [&](int k) {
                          if (k == 0) startLeaving(Leave::SignOut, "Signing out");
                          else uploader.release();
                      });
            choiceBack = [&]() { uploader.release(); };
        }
        if (fin && !everyone && left == 0) finishRemove(who);
        if (fin && !everyone && left > 0) {
            askChoice("Remove " + who.name + "?", "Saves waiting to upload will be lost.",
                      {"Remove", "Cancel"}, 1, [&, who](int k) {
                          if (k == 0) finishRemove(who);
                          else uploader.release();
                      });
            choiceBack = [&]() { uploader.release(); };
        }
    }
    // THE PERSON THE CONSOLE IS ACTING AS PAIRED AGAIN: their new token is
    // taken up here, wherever the screen is by then. The uploader reads each
    // person's from their file for every job (Uploader::signInAs), so an
    // upload going meanwhile is no reason to wait. The one it replaces is
    // revoked once nothing uses it (tokenrevoke.h). Anybody else's is read
    // at the next switch to them.
    if (const int id = addJob->repaired.load(); id > 0) {
        addJob->repaired = 0;
        if (id == accounts::signInId() && accounts::loadActiveToken(liveClient))
            uploader.resendOwed();
    }
    // The pairing worker's answer, picked up on the frame thread. Nothing
    // here touches the network — it reads what the thread published.
    if (here() == Screen::AddAccount) {
        bool code = false, fin = false, ok = false;
        std::string url, user, err;
        accounts::Paired who;
        {
            std::lock_guard<std::mutex> lk(addJob->m);
            code = addJob->haveCode; fin = addJob->finished; ok = addJob->ok;
            url = addJob->pairing.verificationUrl;
            user = addJob->pairing.userCode;
            err = addJob->err;
            who = addJob->who;
        }
        if (fin) {
            { std::lock_guard<std::mutex> lk(addJob->m); addJob->finished = false; }
            if (ok && who.isNew) {
                // Added, NOT switched to. Back to the panel with the new
                // person in it, which is where the switch is.
                refreshAccountRows();
                // AND SETTINGS UNDER IT, which it may have been opened
                // from: Remove an account stayed greyed out until Settings
                // was left and re-entered. MMagTech, on the A9.
                buildSettings();
                dissolveTo([this]() {
                    if (here() == Screen::AddAccount) stack.pop_back();
                    accountsOpen = true;
                    barFocused = true;
                    barSlot = BarAccount;
                });
                // NO NOTE. "<name> was added. Choose them to switch." used
                // to sit under the list; MMagTech, 2026-09-24: it looked
                // bad and said what scanning the code had just done. Their
                // name appearing in the list is the confirmation.
                accountScreen.setNotice("");
                std::fprintf(stderr, "[accounts] added %d - %s, now %zu accounts, "
                                     "still acting as %d\n",
                             who.id, who.name.c_str(), accounts::all().size(),
                             accounts::activeId());
            } else if (ok) {
                // **THE CASE THAT LIED.** The pairing worked and wrote a
                // valid token, and it added nobody: whoever approved it
                // already has an account here. Staying on this screen and
                // saying so is right — going back to a panel that looks
                // exactly as it did is what made this look broken.
                // IT RENEWED THEIR SIGN-IN, which is also how a console
                // paired before a new permission gets it (collections.write
                // for favourites, #267): say that. The new key is taken up
                // above (repaired).
                addAccountScreen.setError(
                    who.name + " is already on this console. Sign in to RomM as "
                    "the person you are adding.");
                std::fprintf(stderr, "[accounts] NOT ADDED: approved as %d - %s, "
                                     "who is already here. %zu accounts.\n",
                             who.id, who.name.c_str(), accounts::all().size());
            } else {
                // The reason stays in the log; the screen says it plainly.
                addAccountScreen.setError(err.find("expired") != std::string::npos
                                              ? "The code expired"
                                              : "Couldn't add the account");
                std::fprintf(stderr, "[accounts] add failed: %s\n",
                             err.empty() ? "no reason given" : err.c_str());
            }
        } else if (code && !shownPairCode) {
            shownPairCode = true;
            addAccountScreen.setPairing(url, user);
            // SAID IN THE JOURNAL AS WELL AS ON THE TELEVISION. A code
            // that exists only as pixels cannot be read back by anybody
            // helping from a shell, and this is the one screen whose whole
            // content is a string somebody has to act on within minutes.
            // It is not a secret: the device code is, and that is not this.
            std::fprintf(stderr, "[accounts] pair at %s (code %s)\n",
                         url.c_str(), user.c_str());
        }
    }
}

void App::pressRemoveAccount() {
    // PIN (if set), then who, then are you sure. With one
    // person to remove, "who" is skipped.
    askPin("Enter the PIN", "To remove an account", [&]() {
        auto confirm = [&](accounts::Account who) {
            // What a guest saved is nowhere else, so it is said.
            if (who.id == storage::kGuestId) {
                askChoice("Remove Guest?", "Its saves will be deleted.",
                          {"Remove", "Cancel"}, 1, [&](int i) {
                              if (i == 0) removeGuest();
                          });
                return;
            }
            // NO EXPLANATION. MMagTech, 2026-09-24: the people
            // using this are technical, "we don't need to spoon
            // feed them everything with an explanation".
            askChoice("Remove " + who.name + "?", "",
                      {"Remove", "Cancel"}, 1, [&, who](int i) {
                          if (i == 0) startRemove(who);
                      });
        };
        const std::vector<accounts::Account> people = removableAccounts();
        if (people.empty()) return;
        if (people.size() == 1) { confirm(people[0]); return; }
        std::vector<std::string> names;
        for (const auto& p : people) names.push_back(p.name);
        names.push_back("Cancel");
        askChoice("Remove an account", "", names, 0,
                  [&, people, confirm](int i) {
                      if (i >= 0 && i < static_cast<int>(people.size()))
                          confirm(people[i]);
                  });
    });
    sound::play(sound::Cue::Activate);
}

// From the bar's list and from Settings alike.
void App::pressAddAccount() {
    // WITH A PIN SET, ADDING SOMEBODY ASKS FOR IT. MMagTech, 2026-09-24:
    // without it, anyone holding the controller could add themselves; with no
    // PIN, anyone can, which is the no-PIN rule everywhere.
    askPin("Enter the PIN", "To add an account", [this]() {
        // One Guest, so with it on there is nothing to ask.
        if (guest::on()) { addRommAccount(); return; }
        askChoice("Add an account", "", {"RomM user", "Guest user"}, 0,
                  [this](int i) {
                      if (i == 0) addRommAccount();
                      else addGuest();
                  });
    });
    sound::play(sound::Cue::Activate);
}

void App::addRommAccount() {
    // THE PANEL CLOSES AND A SCREEN OPENS. Leaving the panel up behind a
    // pairing code would put the list somebody is about to change underneath
    // the thing changing it. Pushed, so Back returns to where it was asked.
    dissolveTo([this]() {
        accountsOpen = false;
        barFocused = false;
        addAccountScreen.open();
        stack.push_back(Screen::AddAccount);
        startAddAccount();
    });
}

void App::addGuest() {
    std::string err;
    if (!guest::add(&err)) {
        std::fprintf(stderr, "[guest] could not add: %s\n", err.c_str());
        menuNotice.say("Couldn't add the account", Tone::Problem);
        return;
    }
    std::fprintf(stderr, "[guest] added\n");
    refreshAccountRows();
    buildSettings();
    // The list with them in it, as after anybody is added (takeAccountResults).
    const auto showList = [this]() {
        if (!accountsOpen) accountScreen.open();
        accountsOpen = true;
        barFocused = true;
        barSlot = BarAccount;
    };
    // WITH NO PIN A GUEST IS ONE PRESS FROM SOMEBODY'S SAVES, and this is the
    // one time it is said. Your own PIN, whoever you are, is all you can set.
    if (accounts::pinIsSet() || accounts::pinIsSet(accounts::activeId())) { showList(); return; }
    askChoice("You don't have a PIN", "A guest can switch to your account.",
              {"Set a PIN", "Not now"}, 1, [this, showList](int i) {
                  if (i != 0) { showList(); return; }
                  choosePin("Choose a PIN", "", [this, showList]() {
                      buildSettings();
                      showList();
                  });
              });
    choiceBack = showList;
}

void App::pressSwitchAccount(const screens::Result& res) {
    // THE REFUSALS BELONG TO THE APP AND SO DO THEIR WORDS. The
    // screen does not know whether a game is running or a save is
    // still going up; it asked to become somebody and this decides.
    const int id = res.value;
    // THEIR OWN PIN, if they set one, the owner's or not.
    screens::PinScreen::Ask ask;
    ask.title = "Enter the PIN";
    ask.detail = "To switch to " + accountName(id);
    askPinOf(id, std::move(ask), [this, id]() {
        if (id == storage::kGuestId) askKeepGuestSaves([this]() { startSwitch(storage::kGuestId); });
        else startSwitch(id);
    }, /*picked=*/true);
    sound::play(sound::Cue::Activate);
}

// GUEST, WITH THE LAST ONE'S SAVES STILL HERE: go on with them, which is
// `carryOn`, or have them gone first, which reads the library again whoever was
// in. Back leaves the choice of person where it was.
void App::askKeepGuestSaves(std::function<void()> carryOn) {
    if (!guest::hasSaves()) { carryOn(); return; }
    askChoice("Keep the last guest's saves?", "",
              {"Keep", "Delete"}, 0, [this, carryOn = std::move(carryOn)](int i) {
                  if (i == 0) { carryOn(); return; }
                  std::string err;
                  if (!guest::startFresh(&err))
                      std::fprintf(stderr, "[guest] %s\n", err.c_str());
                  startSwitch(storage::kGuestId);
              });
}

std::string App::accountName(int id) {
    if (id == storage::kGuestId) return guest::kName;
    const std::vector<accounts::Account> list = accounts::all();
    const accounts::Account* a = accounts::find(list, id);
    return a ? a->name : "them";
}

// NOT SWITCHED HERE. The switch asks the server who this is and reloads the
// library, which blocks the frame loop; done at the press, the screen froze
// mid-panel for as long as that took (eleven seconds once, on the A9). It is
// handed to pumpSwitch, which brings the curtain down with the person's name
// on it first.
void App::startSwitch(int id) {
    switchPendingId = id;
    switchFromWho = whoScreen.isOpen();
    switchCurtain = true;
    switchLabel = "Switching to " + accountName(id);
    switchCurtainFrames = 0;
    accountsOpen = false;
    barFocused = false;
    accountScreen.setNotice("");
    curtain.retarget(1.0f, kCurtainDown);
}

// ---- Who's playing? (whosplaying.h) ------------------------------------
//
// ASKED AT FOUR MOMENTS: the start, the machine back from Sleep (pollPower),
// the screen back from off (idleFrame), and Lock in the Power menu.

// Everybody there is to choose, in the order they were added, Guest last.
std::vector<screens::AccountRow> App::everybody() {
    std::vector<screens::AccountRow> rows;
    for (const accounts::Account& a : accounts::all()) rows.push_back({a.id, a.name, a.avatar});
    if (guest::on()) rows.push_back({storage::kGuestId, guest::kName, guest::kPicture});
    return rows;
}

// A RUN A FLAG SENDS SOMEWHERE goes there: a capture, a walk, a game started
// or an account switched by its id. `--screen whos-playing` is the one that
// comes here (openScreenForCapture).
bool App::whoAsksHere() const {
    if (initialScreen) return SDL_strcmp(initialScreen, "whos-playing") == 0;
    return rommAddress && !shotMode && !navScript && !autoLaunchId && !autoDownloadId &&
           !autoSwitchAccountId && !autoUnkeepId && !corePath && !overlayTest && !keyboardDemo &&
           !powerMenuDemo && !noticeGallery && !linkupGallery && focusBarSlot < 0;
}

// What it would ask now.
whosplaying::Ask App::whoToAsk() {
    const std::vector<screens::AccountRow> names = everybody();
    return whosplaying::ask(static_cast<int>(names.size()),
                            names.size() == 1 && accounts::pinIsSet(names[0].id),
                            playing || standalonePaused || standaloneRun.active() ||
                                linkupSessionOpen());
}

void App::askWhosPlaying(const char* why, bool pressed) {
    if ((!pressed && !whoAsksHere()) || whoScreen.isOpen() || switchPendingId || leaving != Leave::None ||
        poweringDown)
        return;
    // The console at work with its own panel up, which Back would stop: Steam
    // on its way in, or a drive being formatted.
    if (choiceScreen.isOpen() && (choiceScreen.busy() || steamInstall)) return;
    const std::vector<screens::AccountRow> names = everybody();
    const whosplaying::Ask asks = whoToAsk();
    std::fprintf(stderr, "[who] %s: %zu name(s): %s\n", why, names.size(),
                 asks == whosplaying::Ask::Names ? "asking"
                 : asks == whosplaying::Ask::Pin ? "asking for the PIN"
                                                 : "not asked");
    if (asks == whosplaying::Ask::Nothing) return;
    // Locked, for whoever is next: a guest then is not taken for the last one.
    if (pressed) chosenThisRun = false;

    // HOME IS WHAT IT FADES ONTO, for the same person as for another, with
    // nothing left open over it: whatever was up is backed out of.
    if (pinScreen.isOpen()) pinOutcome(screens::PinScreen::Outcome::Cancelled);
    for (int i = 0; i < 4 && choiceScreen.isOpen(); ++i)   // one can go back to another
        choiceOutcome(screens::ChoiceScreen::Outcome::Cancelled);
    if (raList.isOpen()) raList.close();
    if (downloadsPanel.isOpen()) downloadsPanel.close();
    if (overlayOpen) closeOverlay(false);
    closeGunCalibration("who is playing is asked");
    if (keyboard.isOpen()) {
        keyboard.cancel();
        if (auto then = std::move(keyboardThen)) then(ui::KeyboardResult::Cancelled);
        keyboardThen = nullptr;
    }
    accountsOpen = false;
    barFocused = false;
    pinUnlocked = false;
    pendingDest = pendingDetail = -1;
    pendingScreen = nullptr;
    forgetManual();
    letGoOfHeld();
    goToDestination(BarHome);
    homeFromTheStart();

    const int last = accounts::activeId();
    int focus = 0;
    for (size_t i = 0; i < names.size(); ++i)
        if (names[i].id == last) focus = static_cast<int>(i);
    whoScreen.open(names, focus, asks == whosplaying::Ask::Pin);
    if (asks == whosplaying::Ask::Pin) {
        whoOutcome(screens::WhoScreen::Outcome::Chosen);
        pinScreen.settle();
    }
}

// Left without a PIN: the names again, or, where there is only the one, whose
// PIN the code has just cleared, Home. Nothing where none are up.
void App::backToNames() {
    if (!whoScreen.isOpen()) return;
    if (!whoScreen.alone()) { whoScreen.setBeside(false); return; }
    chosenThisRun = true;
    whoScreen.leave();
}

void App::whoOutcome(screens::WhoScreen::Outcome o) {
    using O = screens::WhoScreen::Outcome;
    const int id = whoScreen.chosen();
    if (o == O::Moved)
        look::setColour(accountColour(id), false, whosplaying::kColourSeconds);
    if (o != O::Chosen) return;
    screens::PinScreen::Ask ask;
    ask.title = "Enter the PIN";
    ask.beside = true;
    ask.cancel = !whoScreen.alone();   // nobody else to choose, nothing to go back to
    if (!whoScreen.alone()) {
        sound::play(sound::Cue::Activate);
        if (accounts::pinIsSet(id)) whoScreen.setBeside(true);
    }
    askPinOf(id, std::move(ask), [this, id]() {
        std::fprintf(stderr, "[who] %d chosen%s\n", id,
                     id == accounts::activeId() ? ", who the console is already" : "");
        const bool already = id == accounts::activeId();
        const auto go = [this, id, already]() {
            if (!already) { startSwitch(id); return; }
            chosenThisRun = true;
            whoScreen.leave();
        };
        // The guest who was playing as the screen went off is still that guest.
        // At the start, and after Lock, it can be another.
        if (id == storage::kGuestId && !(already && chosenThisRun)) askKeepGuestSaves(go);
        else go();
    }, /*picked=*/true);
}

// A GAME THAT STARTS UNDER IT, one that was downloading to be played as the
// screen went off, is the last person's and was asked for: it goes.
void App::pumpWho() {
    if (!whoScreen.isOpen() || !(playing || standaloneRun.active())) return;
    std::fprintf(stderr, "[who] a game started\n");
    if (pinScreen.isOpen()) pinScreen.close();
    whoScreen.close();
    applyAccountColour(true);
}

// With the pad beside somebody, so both are under the Power menu.
void App::drawWho(float sc) {
    screens::Ctx ctx{renderer, text, images, sc, &cards};
    whoScreen.draw(ctx);
    if (pinScreen.beside()) pinScreen.draw(ctx);
}

void App::applyAccountSounds(int id) {
    std::string word = id == storage::kGuestId ? guest::sounds() : "";
    for (const accounts::Account& a : accounts::all())
        if (a.id == id) word = a.sounds;
    sound::setStyle(sound::styleFromWord(word));
}
