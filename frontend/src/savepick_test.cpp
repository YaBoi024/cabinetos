// `--save-pick-test`'s table (savepick::test, #346): which save a start
// continues from, by the rule in savepick.h, with no disk and no server; the
// restores that write the picked save are in saves_test.cpp. Its own file
// because the cases are twice the length of the rule
// (docs/decisions/2026-12-12-a-test-moves-when-it-crowds-its-file.md).

#include "savepick.h"

#include <algorithm>
#include <cctype>
#include <climits>
#include <cstdio>
#include <cstring>
#include <map>

#include "timewords.h"

namespace savepick {

namespace {

const char kTag[] = "gambatte-native";      // this console's saves
const char kPhoneTag[] = "retroarch-mgba";  // another emulator's

// A channel whose current is snapshot `snapshotId`, holding a save with
// `hash` filed under `tag`, made by a device of `client` and held by each of
// `holders`.
romm::Channel channelWith(const char* label, int snapshotId, const char* at, const char* tag,
                          const char* hash, const char* client,
                          std::vector<const char*> holders = {}) {
    romm::Channel c;
    c.id = std::string("channel-") + label;
    c.label = label;
    c.currentId = snapshotId;
    c.current.id = snapshotId;
    c.current.digest = std::string("sha256:") + hash;
    c.current.channelId = c.id;
    c.current.createdAt = at;
    c.current.deviceOwn = client != nullptr;
    c.current.deviceClient = client ? client : "";
    for (const char* h : holders) c.current.heldBy.push_back({"device", h, at});
    c.current.hasSave = true;
    c.current.save.id = snapshotId * 10;
    c.current.save.fileName = "Game.srm";
    c.current.save.sizeBytes = 32768;
    c.current.save.contentHash = hash;
    c.current.save.emulator = tag;
    return c;
}

savemirror::Held holding(const char* hash, std::vector<std::string> had = {}) {
    savemirror::Held h;
    h.channelId = "channel-default";
    h.snapshotId = 1;
    h.saveHash = hash;
    h.at = 1;
    h.hashesHad = std::move(had);
    h.hashesHad.push_back(hash);
    return h;
}

}  // namespace

int test() {
    int failures = 0;
    auto check = [&](bool ok, const char* what) {
        std::printf("  %s  %s\n", ok ? "ok  " : "FAIL", what);
        if (!ok) ++failures;
    };
    using From = Pick::From;
    const char* console = romm::kConsoleClient;
    const char* t1 = "2026-11-18T20:00:00.000000+00:00";
    const char* t2 = "2026-11-18T21:00:00.500000+00:00";
    const char* t3 = "2026-11-18T22:00:00+00:00";

    std::printf("the rule\n");
    {   // 1. This console's own save is the newest.
        Facts f;
        f.tag = kTag;
        f.channels = {channelWith("default", 12, t2, kTag, "aaaa", console, {console})};
        f.haveHeld = true;
        f.held = holding("aaaa");
        const Pick p = pick(f);
        check(p.from == From::Channel && p.channel.current.id == 12 && !p.madeElsewhere &&
                  !p.couldNotUseNewest && !continuingElsewhere(p, true) &&
                  !continuingElsewhere(p, false),
              "own save newest: started from it, no pill");
    }
    {   // 2. Another console saved later: every console is one device on RomM,
        //    so only this console's own note can tell.
        Facts f;
        f.tag = kTag;
        f.channels = {channelWith("default", 13, t3, kTag, "bbbb", console, {console})};
        f.haveHeld = true;
        f.held = holding("aaaa");
        const Pick p = pick(f);
        check(p.from == From::Channel && p.channel.current.id == 13 && p.madeElsewhere &&
                  continuingElsewhere(p, false),
              "another console newer: started from its save, with the pill");
        check(!continuingElsewhere(p, true),
              "the same bytes this console already had: never the pill");
    }
    {   // 3. Two channels: the newer save wins, whichever channel it is in.
        Facts f;
        f.tag = kTag;
        f.channels = {channelWith("default", 12, t1, kTag, "aaaa", console, {console}),
                      channelWith("second run", 20, t2, kTag, "cccc", console, {console})};
        check(pick(f).channel.label == "second run", "two channels: the newer save's channel");
        f.channels[0].current.createdAt = t3;
        check(pick(f).channel.label == "default", "two channels: and the other when it is newer");
        f.channels[0].current.createdAt = "2026-11-18T21:00:00.400000+00:00";
        check(pick(f).channel.label == "second run",
              "two channels a tenth of a second apart: still the later");
    }
    {   // 4. A hardcore channel holds the newest: picked up from, and the
        //    session knows not to save into it.
        Facts f;
        f.tag = kTag;
        romm::Channel hard = channelWith("default", 30, t3, kTag, "dddd", console, {console});
        hard.hardcore = true;
        hard.current.hardcore = true;
        f.channels = {channelWith("softcore", 12, t1, kTag, "aaaa", console, {console}), hard};
        const Pick p = pick(f);
        check(p.from == From::Channel && p.channel.current.id == 30 && p.channel.hardcore,
              "a hardcore one newest: started from it, marked hardcore");
    }
    {   // 5. A save this console has not sent yet.
        Facts f;
        f.tag = kTag;
        f.channels = {channelWith("default", 13, t3, kTag, "bbbb", console, {console})};
        f.owed = true;
        check(pick(f).from == From::Own, "a local save still owed: this console's stands");
        f.channels.clear();
        f.oldRowAt = t2;
        check(pick(f).from == From::Own,
              "a local save still owed, RomM's from before channels: this console's stands");
        f.channels = {channelWith("default", 40, t3, kPhoneTag, "ffff", "argosy", {"argosy"})};
        check(pick(f).from == From::Own && !pick(f).other && !pick(f).couldNotUseNewest,
              "a local save still owed, another emulator's the newest: this console's stands, "
              "and nothing was turned down: its push goes by when each was made");
    }
    {   // 5b. A save of this console's own that RomM kept beside a channel's
        //     current (savepush.h): nothing made before it is started from.
        Facts f;
        f.tag = kTag;
        f.haveHeld = true;
        f.held = holding("bbbb", {"aaaa"});
        f.held.beside = true;
        f.held.madeAt = isoMicros(t2) / 1000000;
        f.channels = {channelWith("default", 12, t1, kTag, "aaaa", console, {console})};
        check(pick(f).from == From::Own,
              "a save of its own kept beside the current, an older one still listed: its own "
              "stands");
        f.channels.clear();
        f.oldRowAt = t1;
        check(pick(f).from == From::Own,
              "a save of its own kept beside the current, an older one from before channels: "
              "its own stands");
        f.oldRowAt.clear();
        f.channels = {channelWith("default", 13, t3, kTag, "cccc", console, {console})};
        const Pick newer = pick(f);
        check(newer.from == From::Channel && newer.channel.current.id == 13 && newer.madeElsewhere,
              "a save of its own kept beside the current, the current made later: the current, "
              "with the pill");
        f.channels = {channelWith("default", 40, t3, kPhoneTag, "ffff", "argosy", {"argosy"}),
                      channelWith("softcore", 12, t1, kTag, "aaaa", console, {console})};
        const Pick asks = pick(f);
        check(asks.other && asks.from == From::Channel && asks.channel.current.id == 40,
              "a save of its own kept beside, another emulator's made later: that one is asked "
              "for (#346, step 8)");
        f.channels[0].current.createdAt = "2026-11-18T20:30:00+00:00";   // between t1 and t2
        check(!pick(f).other && pick(f).from == From::Own,
              "a save of its own kept beside, another emulator's newer than what it could use "
              "but made before its own: its own stands, nothing asked");
        f.channels[0].current.createdAt = t3;
        const Pick stays = pick(f, Others::Unusable);
        check(stays.from == From::Own && stays.couldNotUseNewest && !stays.other,
              "and when it could not be used: its own stands, never the older one it could use");
        f.held.beside = false;
        const Pick unusable = pick(f, Others::Unusable);
        check(unusable.from == From::Channel && unusable.channel.current.id == 12 &&
                  unusable.couldNotUseNewest,
              "the same lists for a console whose save is not beside anything: the newest it "
              "can use, as before");
    }
    {   // 6. An empty save on RomM is no save to start from.
        Facts f;
        f.tag = kTag;
        romm::Channel empty = channelWith("default", 14, t3, kTag, "eeee", console);
        empty.current.save.sizeBytes = 0;
        romm::Channel statesOnly = channelWith("states", 15, t3, kTag, "", console);
        statesOnly.current.hasSave = false;
        romm::Channel none;
        none.id = "channel-new";
        none.label = "new";
        f.channels = {empty, statesOnly, none};
        const Pick alone = pick(f);
        check(alone.from == From::Own && !alone.couldNotUseNewest,
              "an empty save on RomM, alone: this console's stands");
        f.channels.push_back(channelWith("older", 9, t1, kTag, "aaaa", console, {console}));
        check(pick(f).from == From::Channel && pick(f).channel.current.id == 9,
              "an empty save on RomM, newer than a real one: the real one");
    }
    {   // 7. The server away: its channels as last seen decide as they would
        //    online; never seen, nothing is known.
        Facts f;
        f.tag = kTag;
        check(pick(f).from == From::Own, "server away, nothing ever seen: this console's stands");
        f.channels = {channelWith("default", 13, t3, kTag, "bbbb", console, {console})};
        f.oldRowAt = t1;
        check(pick(f).from == From::Channel, "server away: its channels as last seen");
    }
    {   // 8. RomM's saves from before channels against a channel's.
        Facts f;
        f.tag = kTag;
        f.oldRowAt = t2;
        check(pick(f).from == From::OldRows && pickedAt(pick(f), f.oldRowAt) == t2,
              "no channel: RomM's save from before channels, as before");
        f.channels = {channelWith("default", 12, t1, kTag, "aaaa", console, {console})};
        check(pick(f).from == From::OldRows,
              "an old save newer than every channel (a console not yet updated made it)");
        f.channels[0].current.createdAt = t3;
        check(pick(f).from == From::Channel && pickedAt(pick(f), f.oldRowAt) == t3,
              "a channel's save newer than the old one");
        f.channels[0].current.createdAt = t2;
        check(pick(f).from == From::Channel, "stored at the same moment: the channel's");
    }
    {   // 9. The newest is another emulator's save.
        Facts f;
        f.tag = kTag;
        f.channels = {channelWith("default", 40, t3, kPhoneTag, "ffff", "argosy", {"argosy"})};
        const Pick asked = pick(f);
        check(asked.other && asked.from == From::Channel && asked.channel.current.id == 40 &&
                  asked.madeElsewhere && !asked.couldNotUseNewest,
              "another emulator's save, the newest: it is asked for in this console's form, "
              "and it was made elsewhere (#346, step 8)");
        const Pick alone = pick(f, Others::Unusable);
        check(alone.from == From::Own && alone.couldNotUseNewest && !alone.other,
              "and when it could not be used, alone: this console's stands, and the session "
              "knows");
        f.oldRowAt = t1;
        const Pick withOld = pick(f, Others::Unusable);
        check(withOld.from == From::OldRows && withOld.couldNotUseNewest,
              "could not be used: the console's own from before channels");
        f.channels.push_back(channelWith("softcore", 12, t2, kTag, "aaaa", console, {console}));
        const Pick withOwn = pick(f, Others::Unusable);
        check(withOwn.from == From::Channel && withOwn.channel.current.id == 12 &&
                  withOwn.couldNotUseNewest,
              "could not be used: the newest this console can use");
        f.channels[0].current.createdAt = t1;
        check(!pick(f).other && !pick(f).couldNotUseNewest && pick(f).channel.current.id == 12,
              "another emulator's save, older: nothing asked, nothing to say");
        f.channels[0].current.createdAt = t2;
        check(!pick(f).other && pick(f).channel.current.id == 12,
              "made at the same moment as this console's: this console's, which needs no "
              "asking");
    }
    {   // 9a. THE NEWEST IS THE SNAPSHOT THIS CONSOLE HOLDS, under another
        // emulator's name (phase 5, 2026-11-21): RomM filed this console's own
        // bytes under an app's row with the same bytes, or this console took
        // that app's save, converted, and holds its snapshot.
        Facts f;
        f.tag = kTag;
        f.channels = {channelWith("default", 1, t3, kPhoneTag, "ffff", console, {console})};
        f.oldRowAt = t1;
        f.haveHeld = true;
        f.held = holding("ffff");
        const Pick held = pick(f);
        check(held.from == From::Own && !held.other && !held.couldNotUseNewest &&
                  !held.madeElsewhere,
              "the newest is the snapshot this console holds, filed under another emulator's "
              "name: its own copy stands, nothing asked, nothing it could not use");
        const Pick away = pick(f, Others::Unusable);
        check(away.from == From::Own && !away.couldNotUseNewest,
              "and with RomM away (nothing could be asked): the same, so what it saves can go "
              "on top");
        f.held.snapshotId = 2;
        const Pick other = pick(f);
        check(other.other && other.from == From::Channel && other.channel.current.id == 1,
              "a newer snapshot than the one it holds, another emulator's: asked for, as "
              "before");
    }
    {   // 9a2. A SNAPSHOT ANOTHER CABINETOS CONSOLE PUSHED, ITS SAVE FILED UNDER
        //      ANOTHER APP'S ROW (phase 5, 2026-11-21): RomM filed the bytes
        //      under that app's row with the same bytes; the push named this
        //      console's emulator (ownForm).
        Facts f;
        f.tag = kTag;
        f.channels = {channelWith("default", 5, t3, kPhoneTag, "ffff", console, {console})};
        f.channels[0].current.emulator = kTag;
        f.haveHeld = true;
        f.held = holding("aaaa");
        const Pick away = pick(f, Others::Unusable);
        check(away.from == From::Channel && away.channel.current.id == 5 && !away.other &&
                  !away.couldNotUseNewest,
              "a snapshot another CabinetOS console pushed, its save under an app's row: with "
              "RomM away it is used as stored, not a save it could not use");
        const Pick online = pick(f);
        check(online.from == From::Channel && online.channel.current.id == 5 && !online.other,
              "and online: used as stored, nothing asked of RomM");
        f.channels[0].current.emulator = kPhoneTag;
        check(pick(f).other && pick(f, Others::Unusable).couldNotUseNewest,
              "an app's own push, under its own row: another emulator's, asked for, as before");
        f.channels[0].current.save.emulator = kTag;
        check(!pick(f).other && pick(f).from == From::Channel,
              "an app's push whose save RomM filed under this console's row (the same bytes): "
              "used as stored");
    }
    {   // 9b. ANOTHER APP'S SAVE IN NO CHANNEL (#346, step 8; MMagTech,
        //     2026-11-19): weighed as a channel's is.
        auto row = [](int id, const char* emulator, const char* at) {
            romm::Asset a;
            a.id = id;
            a.fileName = "Game.srm";
            a.emulator = emulator;
            a.updatedAt = at;
            return a;
        };
        const std::vector<romm::Asset> rows = {row(70, "sameboy", t3), row(71, kTag, t1),
                                               [&] { romm::Asset a = row(72, "gambatte", t3);
                                                     a.channelId = "channel-x";
                                                     return a; }()};
        const std::vector<romm::Asset> others = otherRows(rows, kTag, {});
        check(others.size() == 1 && others[0].id == 70,
              "another app's saves in no channel: not this console's tag, and not a snapshot's");
        Facts f;
        f.tag = kTag;
        f.otherRows = others;
        f.oldRowAt = t1;
        const Pick p = pick(f);
        check(p.other && p.from == From::OtherRow && p.row.id == 70 && p.madeElsewhere &&
                  pickedAt(p, f.oldRowAt) == t3,
              "another app's save in no channel, the newest: asked for, made elsewhere");
        check(continuingElsewhere(p, false) && !continuingElsewhere(p, true),
              "its pill, never when it is what this console already had");
        const Pick unusable = pick(f, Others::Unusable);
        check(unusable.from == From::OldRows && unusable.couldNotUseNewest,
              "and when it could not be used: this console's own, saying so");
        f.channels = {channelWith("default", 40, t3, kPhoneTag, "ffff", "argosy", {"argosy"})};
        check(pick(f).from == From::Channel && pick(f).channel.current.id == 40,
              "a channel's and a row's made at the same moment: the channel's");
    }
    {   // 9c. AN APP'S SAVE THAT RomM KEPT OUT OF ITS CHANNEL (phase 5,
        // 2026-11-21): filed the old way under a slot after this console's
        // save went on top, and left with no snapshot (RomM's
        // hold_legacy_upload), as Ludo's saves are.
        Facts f;
        f.tag = kTag;
        f.channels = {channelWith("default", 50, t2, kTag, "aaaa", console, {console})};
        auto row = [&](int id, const char* at, const char* slot) {
            romm::Asset a;
            a.id = id;
            a.romId = 1;
            a.emulator = "sameboy";
            a.updatedAt = at;
            a.channelId = "channel-default";
            a.slot = slot;
            return a;
        };
        const std::vector<romm::Asset> rows = {row(80, t3, "autosave"), row(81, t1, "autosave"),
                                               row(82, t3, ""), row(500, t3, "autosave")};
        f.channels[0].current.save.id = 500;
        f.otherRows = otherRows(rows, kTag, f.channels);
        check(f.otherRows.size() == 1 && f.otherRows[0].id == 80,
              "an app's save filed under a slot, in a channel but newer than its current and "
              "not its save: weighed as outside channels; an older one, a snapshot's, and the "
              "current's own row are not");
        const Pick p = pick(f);
        check(p.other && p.from == From::OtherRow && p.row.id == 80 && p.madeElsewhere,
              "and when it is the newest, the start asks for it, and it was made elsewhere");
        f.otherRows = otherRows(rows, kTag, {});
        check(f.otherRows.empty() && pick(f).from == From::Channel,
              "a channel this console was not told of keeps its rows out of the weighing");
        f.channels = {channelWith("default", 12, t3, kTag, "aaaa", console, {console})};
        check(!pick(f).other && pick(f).from == From::Channel,
              "this console's own as new: this console's");
        f.owed = true;
        check(pick(f).from == From::Own && !pick(f).other, "one still owed stands");
    }
    {   // 9c2. A KEPT-OUT SAVE DATED BY WHEN RomM FIRST STORED IT (fault 24,
        //      2026-11-21): RomM moves such a row's updated_at when a push
        //      prunes a snapshot that held it, so it is dated by created_at.
        Facts f;
        f.tag = kTag;
        f.channels = {channelWith("default", 50, t2, kTag, "aaaa", console, {console})};
        auto row = [&](int id, const char* made, const char* touched) {
            romm::Asset a;
            a.id = id;
            a.romId = 1;
            a.emulator = "snes9x";
            a.createdAt = made;
            a.updatedAt = touched;
            a.channelId = "channel-default";
            a.slot = "autosave";
            return a;
        };
        const char* weeksBefore = "2026-10-30T09:00:00+00:00";
        f.otherRows = otherRows({row(215, weeksBefore, t3)}, kTag, f.channels);
        check(f.otherRows.empty() && pick(f).from == From::Channel && !pick(f).other,
              "an app's save kept in a channel, stored weeks before the current and re-dated "
              "by RomM since: not weighed, the channel's current stands");
        f.otherRows = otherRows({row(216, t3, t3)}, kTag, f.channels);
        check(f.otherRows.size() == 1 && pick(f).other && pick(f).from == From::OtherRow &&
                  pickedAt(pick(f), std::string()) == t3,
              "one stored after the current: weighed, and dated by when RomM stored it");
        romm::Asset loose = row(217, weeksBefore, t3);
        loose.channelId.clear();
        loose.slot.clear();
        f.otherRows = otherRows({loose}, kTag, f.channels);
        check(f.otherRows.size() == 1 && pick(f).other && pick(f).row.id == 217,
              "an app's save in no channel written again in place: by its updated_at, as "
              "before");
    }
    {   // 9c3. THE NEWEST HOLDS NONE OF THIS GAME'S SAVES (#346, fault 22,
        //      2026-11-22): RomM's web player sent the core's blank card as
        //      the game booted, now the current of the person's "default";
        //      RomM refuses it in this console's form (NOT_FOUND).
        Facts f;
        f.tag = kTag;
        f.channels = {channelWith("default", 60, t3, kPhoneTag, "ffff", "web", {"web"})};
        check(pick(f).other && pick(f).from == From::Channel,
              "an app's blank card, the newest: asked for, as any other app's save is");
        const Pick none = pick(f, Others::HoldsNone);
        check(none.from == From::Own && !none.other && !none.couldNotUseNewest &&
                  !continuingElsewhere(none, false),
              "RomM says it holds none of this game's saves: this console's own stands and "
              "nothing is said, so what it saves can go on top");
        check(pick(f, Others::Unusable).couldNotUseNewest,
              "one it could not use is still said");
        f.oldRowAt = t1;
        const Pick old = pick(f, Others::HoldsNone);
        check(old.from == From::OldRows && !old.couldNotUseNewest,
              "with RomM's saves from before channels: the newest of them, nothing said");
    }
    {   // 9c. RomM's rule for who may load a save as stored (mayLoad).
        check(mayLoad("melonds-native", "melonds", "melonds-native", "melonds"),
              "may load: the same core");
        check(!mayLoad("desmume", "desmume", "melonds-native", "melonds"),
              "may not: another core");
        check(mayLoad("melonDS", "", "melonds-native", "melonds") &&
                  mayLoad("MELONDS-NATIVE", "", "melonds-native", "melonds"),
              "no core named: by the emulator, either of this console's names, any case");
        check(!mayLoad("nds", "", "melonds-native", "melonds"), "may not: another emulator");
        check(mayLoad("", "", "melonds-native", "melonds"), "neither named: may, as RomM's");
    }

    {   // 10. A current that changed only its states carries an older save
        //     (#346, step 6): its save is dated by its own row, not by when
        //     the snapshot was pushed.
        Facts f;
        f.tag = kTag;
        f.haveHeld = true;
        f.held = holding("bbbb", {"aaaa"});
        f.held.beside = true;
        f.held.madeAt = isoMicros(t2) / 1000000;
        f.channels = {channelWith("default", 12, t3, kTag, "aaaa", console, {console})};
        romm::Asset row;
        row.id = f.channels[0].current.save.id;
        row.createdAt = t1;
        romm::Asset other = row;
        other.id = 999;
        other.createdAt = t3;
        dateSaves(&f.channels, {other, row});
        check(f.channels[0].current.saveAt == t1 && pick(f).from == From::Own,
              "a current pushed after this console's own save kept beside it, its save first "
              "stored before: dated by the save's own row, and its own stands");
        f.held.beside = false;
        check(pick(f).from == From::Channel && pickedAt(pick(f), f.oldRowAt) == t1,
              "and the game's page says when the save was stored, not when its states were");
        f.oldRowAt = t2;
        check(pick(f).from == From::OldRows,
              "a save from before channels newer than the channel's save, though older than "
              "its snapshot: the old one");
        f.oldRowAt.clear();
        dateSaves(&f.channels, {});
        check(f.channels[0].current.saveAt == t1, "a row not listed leaves the date as it was");
    }

    std::printf("\nthe pill\n");
    {   // RomM's website put an older snapshot back on top: a new snapshot
        // with a save this console has had.
        Facts f;
        f.tag = kTag;
        f.channels = {channelWith("default", 77, t3, kTag, "aaaa", console)};
        f.haveHeld = true;
        f.held = holding("bbbb", {"aaaa"});
        check(!pick(f).madeElsewhere,
              "a save of this console's restored on RomM's website: no pill");
        f.channels[0].current.save.contentHash.clear();
        check(!pick(f).madeElsewhere, "a save RomM gave no hash: no pill");
    }
    {   // No note of the game: RomM's own say who made the snapshot and who
        // holds it.
        Facts f;
        f.tag = kTag;
        f.channels = {channelWith("default", 13, t3, kTag, "bbbb", console, {console})};
        check(!pick(f).madeElsewhere, "after a reinstall, held by a CabinetOS console: no pill");
        f.channels = {channelWith("default", 13, t3, kTag, "bbbb", "argosy", {"argosy"})};
        check(pick(f).madeElsewhere, "after a reinstall, another app's and held by it: the pill");
        f.channels = {channelWith("default", 13, t3, kTag, "bbbb", "argosy", {"argosy", console})};
        check(!pick(f).madeElsewhere,
              "after a reinstall, another app's that a console also holds: no pill");
        f.channels = {channelWith("default", 13, t3, kTag, "bbbb", console)};
        check(!pick(f).madeElsewhere,
              "after a reinstall, a console's own put back by RomM's website: no pill");
        f.channels = {channelWith("default", 13, t3, kTag, "bbbb", nullptr)};
        check(!pick(f).madeElsewhere, "after a reinstall, RomM names no device: no pill");
    }
    {
        Pick old;
        old.from = From::OldRows;
        old.madeElsewhere = true;
        check(!continuingElsewhere(old, false) && !continuingElsewhere(Pick{}, false),
              "a save from before channels, or the console's own: never the pill");
    }

    std::printf("\nthe note a start leaves\n");
    {
        const romm::Channel c = channelWith("default", 13, t3, kTag, "bbbb", console);
        savemirror::Held h = heldAfter(savemirror::Held{}, c.id, c.current, 1700);
        check(h.channelId == c.id && h.snapshotId == 13 && h.digest == "sha256:bbbb" &&
                  h.saveHash == "bbbb" && h.at == 1700 && h.hashesHad.size() == 1 &&
                  h.madeAt == isoMicros(t3) / 1000000 && !h.beside,
              "the first: the snapshot, its save's hash, when it was taken, and when RomM "
              "took its save");
        savemirror::Held wasBeside = h;
        wasBeside.beside = true;
        check(!heldAfter(wasBeside, c.id, c.current, 1750).beside,
              "a snapshot taken from RomM is no longer beside a current");
        const romm::Channel next = channelWith("default", 14, t3, kTag, "cccc", console);
        h = heldAfter(h, next.id, next.current, 1800);
        h = heldAfter(h, c.id, c.current, 1900);
        check(h.snapshotId == 13 && h.saveHash == "bbbb" && h.hashesHad.size() == 2 &&
                  h.hashesHad[0] == "cccc" && h.hashesHad[1] == "bbbb",
              "later ones: every hash it has had, once each, the held one last");
        savemirror::Held before3;
        before3.snapshotId = 5;
        before3.saveHash = "aaaa";
        h = heldAfter(before3, next.id, next.current, 2000);
        check(h.hashesHad.size() == 2 && h.hashesHad[0] == "aaaa",
              "a note that lists none keeps the hash it held");
        savemirror::Held many;
        for (int i = 0; i < 400; ++i) many.hashesHad.push_back("h" + std::to_string(i));
        h = heldAfter(many, c.id, c.current, 2100);
        check(h.hashesHad.size() == kHashesKept && h.hashesHad.back() == "bbbb" &&
                  h.hashesHad.front() == "h" + std::to_string(400 + 1 - kHashesKept),
              "the list is cut from its oldest end");
        romm::Snapshot statesOnly = c.current;
        statesOnly.hasSave = false;
        check(heldAfter(savemirror::Held{}, c.id, statesOnly, 1).saveHash.empty(),
              "a snapshot with no save holds no save's hash");
    }

    std::printf("\nRomM's saves from before channels\n");
    {
        check(regionOfRow("Game (Cabinet).srm") == "srm" && regionOfRow("Game.cart") == "cart" &&
                  regionOfRow("Game.rtc") == "rtc" && regionOfRow("cabinet-604.ps2") == "ps2" &&
                  regionOfRow("card.USA.raw") == "raw" && regionOfRow("Game.zip") == "srm",
              "a row's region by its extension");
        // Row 6 is a snapshot's save, which RomM lists with the others.
        auto row = [](int id, const char* name, const char* tag, const char* at) {
            romm::Asset a;
            a.id = id;
            a.fileName = name;
            a.emulator = tag;
            a.updatedAt = at;
            if (id == 6) a.channelId = "channel-default";
            return a;
        };
        const std::vector<romm::Asset> rows = {
            row(1, "Game (Cabinet).srm", kTag, "2026-11-01T10:00:00+00:00"),
            row(2, "Game (Cabinet).srm", kTag, "2026-11-03T10:00:00+00:00"),
            row(3, "Game (Cabinet).cart", kTag, "2026-11-02T10:00:00+00:00"),
            row(4, "Game.srm", kPhoneTag, "2026-11-09T10:00:00+00:00"),
            row(5, "Game (Cabinet).rtc", kTag, "2026-11-05T10:00:00+00:00"),
            row(6, "Game [2026-11-18_22-42-48-649].srm", kTag, "2026-11-18T22:42:48+00:00"),
        };
        const romm::Asset* any = newestOldRow(rows, kTag);
        const romm::Asset* battery = newestOldRow(rows, kTag, "srm");
        check(any && any->id == 5 && battery && battery->id == 2 &&
                  newestOldRow(rows, kTag, "cart")->id == 3 && !newestOldRow(rows, kTag, "ps2") &&
                  !newestOldRow(rows, "", "srm") && !newestOldRow(rows, "other-tag"),
              "the newest under the tag: of any kind, in a region, none for another tag, and "
              "never a snapshot's save, which RomM lists among them");
        const std::vector<const romm::Asset*> take = oldRowsAStartMayTake(rows, kTag);
        check(take.size() == 3 && take[0]->id == 5 &&
                  std::count_if(take.begin(), take.end(),
                                [](const romm::Asset* a) { return a->id == 2 || a->id == 3; }) == 2,
              "the rows a start may take: the newest of any kind and of each region, each once");
        check(isoMicros(t2) - isoMicros(t1) == 3600500000LL && isoMicros(t3) > isoMicros(t2) &&
                  isoMicros("2026-11-18T22:00:00Z") == isoMicros(t3) && isoMicros("soon") == 0,
              "RomM's times read to the microsecond, with or without a fraction");
    }

    std::printf("\nbrought into a channel by the start that took them (step 7)\n");
    {
        auto row = [](int id, const char* name, const char* channel = "") {
            romm::Asset a;
            a.id = id;
            a.fileName = name;
            a.emulator = kTag;
            a.updatedAt = "2026-11-01T10:00:00+00:00";
            a.channelId = channel;
            return a;
        };
        const std::vector<romm::Asset> rows = {
            row(1, "Game (Cabinet).srm"), row(2, "Game (Cabinet).cart"), row(3, "Game.zip"),
            row(4, "Game [2026-11-18_22-42-48-649].srm", "channel-default")};
        Pick old;
        old.from = From::OldRows;
        using As = OldRowTaken::As;
        OldRowTaken battery{1, As::Battery, "", 0};
        OldRowTaken folder{3, As::Folder, "", 0};
        OldRowTaken first{1, As::File, "Game.brm", 0};
        OldRowTaken cart{2, As::File, "4Mbit_cart.brm", 1};
        OldSaveCopy c;
        check(oldSaveToCopy(old, rows, {battery}, &c) && c.rows.size() == 1 &&
                  c.rows[0]->id == 1 && !c.zipped && c.shape == "SINGLE",
              "a battery from before channels: RomM copies its row in, no bytes");
        check(oldSaveToCopy(old, rows, {folder}, &c) && c.rows.size() == 1 &&
                  c.rows[0]->id == 3 && !c.zipped && c.shape == "FOLDER",
              "a save folder's zip: copied in, as a folder");
        check(oldSaveToCopy(old, rows, {first}, &c) && c.rows.size() == 1 && !c.zipped &&
                  c.shape == "SINGLE",
              "a core's one save file: copied in");
        check(oldSaveToCopy(old, rows, {first, cart}, &c) && c.rows.size() == 2 && c.zipped &&
                  c.shape == "MULTI" && c.paths.size() == 2 && c.paths[0] == "Game.brm" &&
                  c.paths[1] == "4Mbit_cart.brm",
              "two files of a core (Sega CD's memory and cartridge): one zip of both, each "
              "under the path its core reads");
        check(oldSaveToCopy(old, rows, {cart}, &c) && c.zipped && c.paths.size() == 1 &&
                  c.paths[0] == "4Mbit_cart.brm",
              "a core's second file alone: a zip, so a start never reads it as the first");
        check(oldSaveToCopy(old, rows, {battery, battery}, &c) && c.rows.size() == 1 && !c.zipped,
              "a row taken twice is one row");
        // A battery with its clock, Saturn's cartridge (#346, step 11).
        const std::vector<romm::Asset> clockRows = {row(5, "Gold (Cabinet).srm"),
                                                    row(6, "Gold (Cabinet).rtc")};
        const OldRowTaken gold{5, As::Battery, "Gold.srm", 0};
        const OldRowTaken goldClock{6, As::Clock, "Gold.rtc", 0};
        check(oldSaveToCopy(old, clockRows, {gold, goldClock}, &c) && c.rows.size() == 2 &&
                  c.zipped && c.shape == "MULTI" && c.paths.size() == 2 &&
                  c.paths[0] == "Gold.srm" && c.paths[1] == "Gold.rtc",
              "a battery with its clock (Cabinet's `.rtc` row): one zip of both, `<game>.srm` "
              "and `<game>.rtc`");
        check(oldSaveToCopy(old, clockRows, {goldClock}, &c) && c.zipped && c.paths.size() == 1,
              "a clock alone: a zip, so a start never reads it as the battery");
        check(oldSaveToCopy(old, clockRows, {gold}, &c) && !c.zipped && c.shape == "SINGLE",
              "a battery alone, its clock not taken: RomM copies it in, as before");
        const OldRowTaken saturnCart{2, As::File, "Rally.bcr", 0, true};
        check(oldSaveToCopy(old, rows, {saturnCart}, &c) && c.zipped && c.paths.size() == 1 &&
                  c.paths[0] == "Rally.bcr",
              "a cartridge alone, though its core's first file (Saturn's): a zip, never read as "
              "the battery");
        const std::vector<OldRowTaken> withCart = {{1, As::Battery, "Rally.srm", 0}, saturnCart};
        check(oldSaveToCopy(old, rows, withCart, &c) && c.zipped && c.paths.size() == 2 &&
                  c.paths[0] == "Rally.srm",
              "a battery with its cartridge: one zip of both");
        Pick own;
        Pick fromChannel;
        fromChannel.from = From::Channel;
        check(!oldSaveToCopy(own, rows, {battery}, &c) &&
                  !oldSaveToCopy(fromChannel, rows, {battery}, &c),
              "a start from the console's own save or from a channel brings nothing in");
        check(!oldSaveToCopy(old, rows, {}, &c), "nothing put in place: nothing brought in");
        Pick notNewest = old;
        notNewest.couldNotUseNewest = true;
        check(!oldSaveToCopy(notNewest, rows, {battery}, &c),
              "another emulator's save the newest: the console's own from before channels is "
              "not brought in beside it");
        const std::vector<OldRowTaken> inChannel = {OldRowTaken{4, As::Battery, "", 0}};
        const std::vector<OldRowTaken> unlisted = {OldRowTaken{9, As::Battery, "", 0}};
        check(!oldSaveToCopy(old, rows, inChannel, &c) && !oldSaveToCopy(old, rows, unlisted, &c),
              "a snapshot's save, or a row RomM did not list: nothing brought in");
        check(!oldSaveToCopy(old, rows, {folder, cart}, &c) && c.rows.empty(),
              "a folder and a file together (no core has both): nothing brought in");
    }
    return failures;
}

}  // namespace savepick
