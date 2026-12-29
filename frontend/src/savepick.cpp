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

int64_t madeAt(const romm::Channel& c) { return isoMicros(savedAt(c.current)); }

// A channel whose current holds a save with something in it. An empty
// channel, or a snapshot of states alone, is no save to start from.
bool holdsSave(const romm::Channel& c) {
    return c.currentId != 0 && c.current.hasSave && c.current.save.sizeBytes > 0;
}

// The head of savepick.h: this console's own note first, RomM's when it has
// none.
bool notesSayElsewhere(const Facts& f, const romm::Snapshot& s) {
    if (f.haveHeld) {
        const std::string& hash = s.save.contentHash;
        if (hash.empty() || hash == f.held.saveHash) return false;
        return std::find(f.held.hashesHad.begin(), f.held.hashesHad.end(), hash) ==
               f.held.hashesHad.end();
    }
    for (const romm::SnapshotHolder& h : s.heldBy)
        if (h.client == romm::kConsoleClient) return false;
    return s.deviceOwn && !s.deviceClient.empty() && s.deviceClient != romm::kConsoleClient;
}

}  // namespace

Pick pick(const Facts& f, Others others) {
    Pick p;
    // The newest save in a channel this console uses as stored, and the
    // newest another emulator made; and the newest of another app's in no
    // channel.
    const romm::Channel* usable = nullptr;
    const romm::Channel* otherCh = nullptr;
    for (const romm::Channel& c : f.channels) {
        if (!holdsSave(c)) continue;
        const romm::Channel*& newest = ownForm(c.current, f.tag) ? usable : otherCh;
        if (!newest || madeAt(c) > madeAt(*newest)) newest = &c;
    }
    const romm::Asset* otherRow = nullptr;
    for (const romm::Asset& a : f.otherRows)
        if (!otherRow || isoMicros(rowMadeAt(a)) > isoMicros(rowMadeAt(*otherRow))) otherRow = &a;
    const bool oldRows = !f.oldRowAt.empty();
    const int64_t oldAt = isoMicros(f.oldRowAt);
    constexpr int64_t kNone = INT64_MIN;
    const int64_t ownNewest = std::max(usable ? madeAt(*usable) : kNone, oldRows ? oldAt : kNone);
    const int64_t channelAt = otherCh ? madeAt(*otherCh) : kNone;
    const int64_t rowAt = otherRow ? isoMicros(rowMadeAt(*otherRow)) : kNone;
    // ANOTHER EMULATOR'S SAVE IS THE NEWEST: a channel's on a tie with a row,
    // which is the row copied in; this console's own form on a tie with it.
    const bool otherNewest = std::max(channelAt, rowAt) != kNone &&
                             std::max(channelAt, rowAt) > ownNewest;
    const bool otherInChannel = otherNewest && channelAt >= rowAt;
    const std::string otherWords =
        !otherNewest ? std::string()
        : otherInChannel ? "snapshot " + std::to_string(otherCh->current.id) + " (" +
                               otherCh->current.save.emulator + ")"
                         : "save " + std::to_string(otherRow->id) + " (" + otherRow->emulator +
                               (otherRow->channelId.empty() ? "), in no channel"
                                                            : "), kept out of its channel");
    if (f.owed) {
        p.why = "a save of this game has not reached RomM yet; this console's stands";
        return p;
    }
    // THE NEWEST IS THE SNAPSHOT THIS CONSOLE HOLDS, filed under another
    // emulator's name (#346, phase 5, 2026-11-21). RomM files a snapshot's
    // save under the first of the person's rows with those bytes, which can be
    // another app's, and a start this console took from another app's save was
    // converted on the way in. Either way this console's own copy is that
    // snapshot's save in its own form, or what it played on from it: nothing
    // to ask for, and nothing it could not use. Until this, a start with RomM
    // away said it could not use the newest, and what the session saved was
    // never put on top (savepush.h).
    if (otherNewest && otherInChannel && f.haveHeld && !f.held.beside &&
        otherCh->id == f.held.channelId && otherCh->current.id == f.held.snapshotId) {
        p.why = otherWords + " is the newest save on RomM and the snapshot this console holds: "
                             "its own copy stands";
        return p;
    }
    // A save made before one of this console's own that RomM kept beside a
    // channel's current is never started from (the head of savepick.h).
    const int64_t ownAt = f.haveHeld && f.held.beside ? f.held.madeAt * 1000000 : 0;
    const char* older = "; RomM kept this console's own save beside a channel's current, and "
                        "the newest it could use was made before it";
    if (others == Others::Ask && otherNewest) {
        if (std::max(channelAt, rowAt) < ownAt) {
            p.why = "this console's own save stands" + std::string(older);
            return p;
        }
        p.other = true;
        if (otherInChannel) {
            p.from = Pick::From::Channel;
            p.channel = *otherCh;
            p.madeElsewhere = notesSayElsewhere(f, otherCh->current);
        } else {
            p.from = Pick::From::OtherRow;
            p.row = *otherRow;
            // Never a CabinetOS console's: every one files its saves under
            // the tag. Said even when the row names no device.
            p.madeElsewhere = true;
        }
        p.why = otherWords + " is the newest save on RomM, another emulator's: asked in this "
                             "console's own form";
        return p;
    }
    // Left out: the newest was another emulator's and could not be used, or
    // held none of this game's saves, which is no save of it and goes unsaid
    // (the head of savepick.h).
    p.couldNotUseNewest = otherNewest && others != Others::HoldsNone;
    const std::string unusable =
        !otherNewest                  ? std::string()
        : others == Others::HoldsNone ? "; the newest on RomM, " + otherWords +
                                            ", holds none of this game's saves"
                                      : "; the newest on RomM, " + otherWords +
                                            ", could not be used";
    // A channel's save against the saves from before channels: the one RomM
    // took later. On a tie the channel's, which is the old save copied in.
    if (usable && (!oldRows || madeAt(*usable) >= oldAt)) {
        if (madeAt(*usable) < ownAt) {
            p.why = "this console's own save stands" + std::string(older) + unusable;
            return p;
        }
        p.from = Pick::From::Channel;
        p.channel = *usable;
        p.madeElsewhere = notesSayElsewhere(f, usable->current);
        p.why = "snapshot " + std::to_string(usable->current.id) + " in channel \"" +
                usable->label + "\"" + (usable->hardcore ? " (hardcore)" : "") +
                " is the newest save on RomM this console can use" + unusable;
        return p;
    }
    if (oldRows) {
        if (oldAt < ownAt) {
            p.why = "this console's own save stands" + std::string(older) + unusable;
            return p;
        }
        p.from = Pick::From::OldRows;
        p.why = "the newest save on RomM this console can use is from before channels" + unusable;
        return p;
    }
    p.why = "RomM holds no save of this game this console can use" + unusable;
    return p;
}

bool continuingElsewhere(const Pick& pick, bool sameAsOwn) {
    return (pick.from == Pick::From::Channel || pick.from == Pick::From::OtherRow) &&
           pick.madeElsewhere && !sameAsOwn;
}

std::vector<romm::Asset> otherRows(const std::vector<romm::Asset>& rows, const std::string& tag,
                                   const std::vector<romm::Channel>& channels) {
    std::vector<romm::Asset> out;
    for (const romm::Asset& a : rows) {
        if (a.emulator == tag) continue;
        if (a.channelId.empty()) {
            out.push_back(a);
            continue;
        }
        if (a.slot.empty()) continue;   // a snapshot's: weighed through its channel
        for (const romm::Channel& c : channels)
            if (c.id == a.channelId && c.currentId != 0 &&
                !(c.current.hasSave && c.current.save.id == a.id) &&
                isoMicros(rowMadeAt(a)) > isoMicros(c.current.createdAt))
                out.push_back(a);
    }
    return out;
}

bool mayLoad(const std::string& emulator, const std::string& core, const std::string& tag,
             const std::string& sigil) {
    auto lower = [](std::string s) {
        for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return s;
    };
    if (!core.empty() && !sigil.empty()) return lower(core) == lower(sigil);
    if (!emulator.empty() && (!tag.empty() || !sigil.empty()))
        return lower(emulator) == lower(tag) || lower(emulator) == lower(sigil);
    return true;
}

savemirror::Held heldAfter(const savemirror::Held& before, const std::string& channelId,
                           const romm::Snapshot& taken, int64_t now) {
    savemirror::Held h = before;
    auto had = [&h](const std::string& hash) {
        if (hash.empty()) return;
        h.hashesHad.erase(std::remove(h.hashesHad.begin(), h.hashesHad.end(), hash),
                          h.hashesHad.end());
        h.hashesHad.push_back(hash);
    };
    had(before.saveHash);
    h.channelId = channelId;
    h.snapshotId = taken.id;
    h.digest = taken.digest;
    h.saveHash = taken.hasSave ? taken.save.contentHash : std::string();
    h.at = now;
    h.madeAt = isoMicros(savedAt(taken)) / 1000000;
    h.beside = false;
    had(h.saveHash);
    if (h.hashesHad.size() > kHashesKept)
        h.hashesHad.erase(h.hashesHad.begin(),
                          h.hashesHad.begin() +
                              static_cast<long>(h.hashesHad.size() - kHashesKept));
    return h;
}

std::string pickedAt(const Pick& pick, const std::string& oldRowAt) {
    switch (pick.from) {
        case Pick::From::Channel: return savedAt(pick.channel.current);
        case Pick::From::OldRows: return oldRowAt;
        case Pick::From::OtherRow: return rowMadeAt(pick.row);
        case Pick::From::Own: break;
    }
    return std::string();
}

std::string savedAt(const romm::Snapshot& s) { return s.saveAt.empty() ? s.createdAt : s.saveAt; }

std::string rowMadeAt(const romm::Asset& a) {
    return a.channelId.empty() || a.createdAt.empty() ? a.updatedAt : a.createdAt;
}

bool ownForm(const romm::Snapshot& s, const std::string& tag) {
    return !tag.empty() && (s.emulator == tag || s.save.emulator == tag);
}

void dateSaves(std::vector<romm::Channel>* channels, const std::vector<romm::Asset>& rows) {
    for (romm::Channel& c : *channels) {
        if (c.currentId == 0 || !c.current.hasSave) continue;
        for (const romm::Asset& r : rows)
            if (r.id == c.current.save.id && !r.createdAt.empty()) c.current.saveAt = r.createdAt;
    }
}

// Judged by the extension this console and the reference implementation both
// uploaded under. Anything else (a card somebody made in RomM's web player, a
// file from another emulator) reads as the main save, which is right: that is
// the only region a foreign row could ever be.
std::string regionOfRow(const std::string& fileName) {
    auto endsWith = [&](const char* ext) {
        const size_t n = std::strlen(ext);
        return fileName.size() > n && fileName.compare(fileName.size() - n, n, ext) == 0;
    };
    if (endsWith(".cart")) return "cart";
    if (endsWith(".rtc")) return "rtc";
    // PlayStation 2's card, named the Mac's way (`cabinet-604.ps2`), and a
    // GameCube raw card from before #344. Without these lines either reads as
    // "srm": the PS2 restore would look straight past the card, and the
    // battery restore could take a 16 MB card for a battery.
    if (endsWith(".ps2")) return "ps2";
    if (endsWith(".raw")) return "raw";
    return "srm";
}

// A save from before channels, under `tag`. RomM lists a snapshot's save
// among a game's saves as well, with its channel named, and that one is the
// channels' to weigh, never an old row's.
static bool oldRowUnder(const romm::Asset& a, const std::string& tag) {
    return !tag.empty() && a.emulator == tag && a.channelId.empty();
}

const romm::Asset* newestOldRow(const std::vector<romm::Asset>& rows, const std::string& tag,
                                const char* region) {
    const romm::Asset* newest = nullptr;
    for (const romm::Asset& a : rows) {
        if (!oldRowUnder(a, tag)) continue;
        if (region && regionOfRow(a.fileName) != region) continue;
        if (!newest || a.updatedAt > newest->updatedAt) newest = &a;
    }
    return newest;
}

std::vector<const romm::Asset*> oldRowsAStartMayTake(const std::vector<romm::Asset>& rows,
                                                     const std::string& tag) {
    std::vector<const romm::Asset*> out;
    if (const romm::Asset* any = newestOldRow(rows, tag)) out.push_back(any);
    std::map<std::string, const romm::Asset*> inRegion;
    for (const romm::Asset& a : rows) {
        if (!oldRowUnder(a, tag)) continue;
        const romm::Asset*& r = inRegion[regionOfRow(a.fileName)];
        if (!r || a.updatedAt > r->updatedAt) r = &a;
    }
    for (const auto& [region, a] : inRegion)
        if (std::find(out.begin(), out.end(), a) == out.end()) out.push_back(a);
    return out;
}

bool oldSaveToCopy(const Pick& pick, const std::vector<romm::Asset>& rows,
                   const std::vector<OldRowTaken>& taken, OldSaveCopy* out) {
    *out = OldSaveCopy{};
    if (pick.from != Pick::From::OldRows || pick.couldNotUseNewest || taken.empty()) return false;
    std::vector<const OldRowTaken*> each;
    for (const OldRowTaken& t : taken) {
        const auto row = std::find_if(rows.begin(), rows.end(), [&](const romm::Asset& r) {
            return r.id == t.rowId && r.channelId.empty();
        });
        if (row == rows.end()) return false;
        if (std::find(out->rows.begin(), out->rows.end(), &*row) != out->rows.end()) continue;
        out->rows.push_back(&*row);
        each.push_back(&t);
    }
    using As = OldRowTaken::As;
    // One row RomM copies: a battery, a save folder's zip, or the one file of
    // a core's that a snapshot's single file is read as (its first, never a
    // cartridge).
    if (each.size() == 1 &&
        (each[0]->as == As::Battery || each[0]->as == As::Folder ||
         (each[0]->as == As::File && each[0]->file == 0 && !each[0]->cart))) {
        out->shape = each[0]->as == As::Folder ? "FOLDER" : "SINGLE";
        return true;
    }
    // Several parts (a core's files, a battery with its clock or its
    // cartridge), or one a single file is never read as: one zip, each under
    // its path, as a push of the session's would make it.
    for (const OldRowTaken* t : each)
        if (t->as == As::Folder || t->path.empty()) {
            *out = OldSaveCopy{};
            return false;
        }
    out->zipped = true;
    out->shape = "MULTI";
    for (const OldRowTaken* t : each) out->paths.push_back(t->path);
    return true;
}

}  // namespace savepick
