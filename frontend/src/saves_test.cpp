// The two self-tests of a game's saves, each in a scratch root with no
// server and no core: `--save-notes-test`, what the console remembers about
// each game's save (savemirror.h, pending.h, romm::ChannelFiles), and
// `--save-pick-test`, which save a start continues from (savepick.h) and the
// restores that write it (saves.h, dirsave.h, switchsave.h). Declared in
// selftests.h and run from cli.cpp. Out of selftests.cpp, where they sat away
// from what they test (docs/decisions/2026-12-12-a-test-moves-when-it-crowds-its-file.md).

#include "selftests.h"

#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "cache.h"
#include "catalog.h"
#include "dirsave.h"
#include "fileio.h"
#include "library.h"
#include "pending.h"
#include "romm.h"
#include "savemirror.h"
#include "savepick.h"
#include "saves.h"
#include "storage.h"
#include "switchsave.h"
#include "timewords.h"
#include "wii.h"

#include <sigil.h>

namespace {

bool sameFile(const romm::SnapshotFile& a, const romm::SnapshotFile& b) {
    return a.id == b.id && a.fileName == b.fileName && a.sizeBytes == b.sizeBytes &&
           a.contentHash == b.contentHash && a.picturePath == b.picturePath &&
           a.shape == b.shape && a.format == b.format && a.emulator == b.emulator &&
           a.core == b.core;
}

bool sameSnapshot(const romm::Snapshot& a, const romm::Snapshot& b) {
    if (a.id != b.id || a.digest != b.digest || a.kind != b.kind || a.parentId != b.parentId ||
        a.channelId != b.channelId || a.hardcore != b.hardcore || a.createdAt != b.createdAt ||
        a.deviceOwn != b.deviceOwn || a.deviceId != b.deviceId ||
        a.deviceClient != b.deviceClient || a.emulator != b.emulator || a.hasSave != b.hasSave ||
        (a.hasSave && !sameFile(a.save, b.save)) || a.heldBy.size() != b.heldBy.size() ||
        a.states.size() != b.states.size())
        return false;
    for (size_t i = 0; i < a.heldBy.size(); ++i)
        if (a.heldBy[i].deviceId != b.heldBy[i].deviceId ||
            a.heldBy[i].client != b.heldBy[i].client ||
            a.heldBy[i].syncedAt != b.heldBy[i].syncedAt)
            return false;
    for (size_t i = 0; i < a.states.size(); ++i)
        if (a.states[i].core != b.states[i].core || a.states[i].slot != b.states[i].slot ||
            !sameFile(a.states[i].file, b.states[i].file))
            return false;
    return true;
}

bool sameChannel(const romm::Channel& a, const romm::Channel& b) {
    return a.id == b.id && a.label == b.label && a.hardcore == b.hardcore &&
           a.romId == b.romId && a.romFileId == b.romFileId &&
           a.snapshotCount == b.snapshotCount && a.updatedAt == b.updatedAt &&
           a.currentId == b.currentId && (a.currentId == 0 || sameSnapshot(a.current, b.current));
}

bool samePush(const cache::OwedPush& a, const cache::OwedPush& b) {
    if (a.romId != b.romId || a.madeAt != b.madeAt || a.channelId != b.channelId ||
        a.label != b.label || a.expectedCurrentId != b.expectedCurrentId ||
        a.parentId != b.parentId || a.couldNotUseNewest != b.couldNotUseNewest ||
        a.emulator != b.emulator || a.core != b.core || a.hasSave != b.hasSave ||
        a.saveName != b.saveName ||
        a.savePath != b.savePath || a.saveShape != b.saveShape ||
        a.states.size() != b.states.size())
        return false;
    for (size_t i = 0; i < a.states.size(); ++i) {
        const cache::OwedPush::State &x = a.states[i], &y = b.states[i];
        if (x.core != y.core || x.madeMs != y.madeMs || x.fileName != y.fileName ||
            x.path != y.path || x.pictureName != y.pictureName || x.picturePath != y.picturePath)
            return false;
    }
    return true;
}

romm::SnapshotFile noteFile(int id, const std::string& name, const std::string& hash) {
    romm::SnapshotFile f;
    f.id = id;
    f.fileName = name;
    f.sizeBytes = 1000 + id;
    f.contentHash = hash;
    f.picturePath = "picture-" + std::to_string(id) + ".png";
    f.shape = "SINGLE";
    f.format = "native";
    f.emulator = "gambatte-native";
    f.core = "gambatte";
    return f;
}

}  // namespace

// `--save-notes-test` (#346): what the console remembers about each game's
// save (savemirror.h, pending.h), in a scratch root. RomM's channels as last
// seen read back with every field, an empty one and a hardcore one among
// them; each current's save kept by its hash and dropped once no channel
// holds it, RomM's old rows and their bytes beside them each left by the
// other; forgetting RomM's copy leaves the snapshot this console holds, and
// a game gone takes it. A game's owed push read back whole; a newer one
// replaces it; a push that lands clears only the one it sent; a cut write's
// temporary is no marker. The markers today's version writes, one per
// file, read back beside a game's push as the upload queue sends them
// (Uploader::resendOwedFor makes its job of these fields). And the files a
// game's channels can be on, from its own files and kept in its record
// (romm::ChannelFiles, library.h).
int saveNotesTest() {
    int failures = 0;
    auto check = [&](bool ok, const char* what) {
        std::printf("  %s  %s\n", ok ? "ok  " : "FAIL", what);
        if (!ok) ++failures;
    };
    auto exists = [](const std::string& p) {
        struct stat st{};
        return ::stat(p.c_str(), &st) == 0;
    };
    char root[] = "/tmp/cabinetos-save-notes-XXXXXX";
    if (!mkdtemp(root)) {
        std::fprintf(stderr, "[save notes] could not make a scratch root\n");
        return 1;
    }
    setenv("CABINETOS_DRIVES", (std::string(root) + "/drives").c_str(), 1);
    storage::setRoot(root);
    std::string serr;
    if (!storage::ensureTree(&serr)) {
        std::fprintf(stderr, "[save notes] scratch root unusable: %s\n", serr.c_str());
        return 1;
    }
    std::printf("scratch root  %s\n\n", root);
    storage::User u;
    u.id = 1;
    u.name = "notes-test";
    const int game = 705;
    const std::string folder = storage::userDir(u) + "/server-saves/705";

    // 1. RomM's channels for a game, as last seen.
    romm::Channel run;
    run.id = "01937a3c-0000-7000-8000-00000000000a";
    run.label = "default";
    run.romId = game;
    run.romFileId = 4410;
    run.snapshotCount = 3;
    run.updatedAt = "2026-11-18T22:42:48.649000+00:00";
    run.currentId = 12;
    run.current.id = 12;
    run.current.digest = "sha256:5d1c0ffee";
    run.current.kind = "channel";
    run.current.parentId = 11;
    run.current.channelId = run.id;
    run.current.createdAt = "2026-11-18T22:42:48.649000+00:00";
    run.current.deviceOwn = true;
    run.current.deviceId = "01937a3c-0000-7000-8000-0000000000d1";
    run.current.deviceClient = "cabinetos";
    run.current.emulator = "gambatte-native";
    run.current.heldBy.push_back({run.current.deviceId, "cabinetos", "2026-11-18T22:42:49Z"});
    run.current.hasSave = true;
    run.current.save = noteFile(31, "Game [2026-11-18_22-42-48-649].srm",
                                "0123456789abcdef0123456789abcdef");
    run.current.states.push_back({"gambatte", "1", noteFile(41, "Game.state1", "41")});
    run.current.states.push_back({"gambatte", "2", noteFile(42, "Game.state2", "42")});
    run.current.states.push_back({"mgba", "auto", noteFile(43, "Game.auto", "43")});
    romm::Channel hard;
    hard.id = "01937a3c-0000-7000-8000-00000000000b";
    hard.label = "Phone";
    hard.hardcore = true;
    hard.romId = game;
    hard.romFileId = 4410;
    hard.snapshotCount = 1;
    hard.updatedAt = "2026-11-17T08:00:00+00:00";
    hard.currentId = 20;
    hard.current.id = 20;
    hard.current.digest = "sha256:aaaa";
    hard.current.kind = "channel";
    hard.current.channelId = hard.id;
    hard.current.hardcore = true;
    hard.current.createdAt = "2026-11-17T08:00:00+00:00";
    hard.current.hasSave = true;
    hard.current.save = noteFile(50, "Game.srm", "fedcba9876543210fedcba9876543210");
    romm::Channel empty;
    empty.id = "01937a3c-0000-7000-8000-00000000000c";
    empty.label = "softcore";
    empty.romId = game;
    empty.romFileId = 4410;
    std::vector<romm::Channel> got;
    check(!savemirror::getChannels(u, game, &got) && got.empty(),
          "a game whose channels were never seen has none");
    savemirror::putChannels(u, game, {run, hard, empty});
    check(savemirror::getChannels(u, game, &got) && got.size() == 3 &&
              sameChannel(got[0], run) && sameChannel(got[1], hard) && sameChannel(got[2], empty),
          "three channels read back with every field: one with its states, a hardcore one "
          "and an empty one");

    // 2. Each current's save, by its hash, beside RomM's old rows.
    const std::vector<uint8_t> runSave(2048, 0x5a), hardSave(512, 0xa5), oldSave(64, 0x33);
    savemirror::putSnapshotSave(u, game, run.current.save, runSave);
    savemirror::putSnapshotSave(u, game, hard.current.save, hardSave);
    check(savemirror::getSnapshotSave(u, game, run.current.save) == runSave &&
              savemirror::getSnapshotSave(u, game, hard.current.save) == hardSave,
          "each current's save reads back as it was kept");
    romm::SnapshotFile other = run.current.save;
    other.contentHash = "99999999999999999999999999999999";
    romm::SnapshotFile unhashed = run.current.save;
    unhashed.contentHash.clear();
    savemirror::putSnapshotSave(u, game, unhashed, runSave);
    check(savemirror::getSnapshotSave(u, game, other).empty() &&
              !savemirror::hasSnapshotSave(u, game, unhashed),
          "another hash under the same id is not those bytes, and a save with no hash is "
          "not kept");
    romm::Asset row;
    row.id = 5;
    row.romId = game;
    row.fileName = "Game (Cabinet).srm";
    row.sizeBytes = 64;
    row.emulator = "gambatte-native";
    row.updatedAt = "2026-11-01T10:00:00+00:00";
    savemirror::putList(u, game, {row});
    savemirror::putBytes(u, game, row, oldSave);
    savemirror::putChannels(u, game, {run, empty});
    check(savemirror::hasSnapshotSave(u, game, run.current.save) &&
              !savemirror::hasSnapshotSave(u, game, hard.current.save),
          "a save no listed channel holds any more is dropped, the one still held kept");
    savemirror::putList(u, game, {row});
    std::vector<romm::Asset> rows;
    check(savemirror::getList(u, game, &rows) && rows.size() == 1 && rows[0].id == 5 &&
              savemirror::getBytes(u, game, row) == oldSave &&
              savemirror::hasSnapshotSave(u, game, run.current.save),
          "RomM's old rows and their bytes stay beside the channels, each left by the other");
    cab::writeBytes(folder + "/channels.json", std::string("{\"detail\":\"cut\"}"));
    check(!savemirror::getChannels(u, game, &got) && got.empty(),
          "channels that are not a list read as none");
    savemirror::putChannels(u, game, {run, empty});

    // 3. The snapshot this console holds.
    savemirror::Held held;
    check(!savemirror::getHeld(u, game, &held), "a game this console never held has no note");
    savemirror::Held had;
    had.channelId = run.id;
    had.snapshotId = 12;
    had.digest = run.current.digest;
    had.saveHash = run.current.save.contentHash;
    had.at = 1763505768;
    had.madeAt = 1763502168;
    had.beside = true;
    had.hashesHad = {"fedcba9876543210fedcba9876543210", had.saveHash};
    savemirror::putHeld(u, game, had);
    savemirror::Held none;
    savemirror::putHeld(u, game, none);
    check(savemirror::getHeld(u, game, &held) && held.channelId == had.channelId &&
              held.snapshotId == 12 && held.digest == had.digest &&
              held.saveHash == had.saveHash && held.at == had.at &&
              held.madeAt == had.madeAt && held.beside && held.hashesHad == had.hashesHad,
          "the snapshot held reads back whole, with every save's hash this console has had, "
          "and a note of no snapshot writes nothing");
    const uint64_t before = savemirror::mark();
    savemirror::forget(u, game);
    check(!savemirror::getChannels(u, game, &got) && !savemirror::getList(u, game, &rows) &&
              !savemirror::hasSnapshotSave(u, game, run.current.save) &&
              !savemirror::hasBytes(u, game, row) && savemirror::forgottenSince(game, before),
          "forgetting RomM's copy takes the channels, the rows and every byte kept");
    check(savemirror::getHeld(u, game, &held) && held.snapshotId == 12,
          "and leaves the snapshot this console holds");
    savemirror::forgetHeld(u, game);
    check(!savemirror::getHeld(u, game, &held) && !exists(folder),
          "a game gone takes that too, and its folder");

    // 4. A game's owed push.
    check(!cache::isPushOwed(u, game) && cache::owedPushes(u).empty(),
          "a game with nothing owed has no push owed");
    cache::OwedPush push;
    push.romId = game;
    push.madeAt = 1763505768;
    push.channelId = run.id;
    push.label = "default";
    push.expectedCurrentId = 12;
    push.parentId = 11;
    push.couldNotUseNewest = true;
    push.emulator = "gambatte-native";
    push.core = "gambatte";
    push.hasSave = true;
    push.saveName = "Game (Cabinet).srm";
    push.savePath = std::string(root) + "/saves/Game (Cabinet).srm";
    push.saveShape = "SINGLE";
    push.states.push_back({"gambatte", "Game (Cabinet).state1", root + std::string("/1.state"),
                           "Game (Cabinet).state1.png", root + std::string("/1.png"),
                           1763560512345});
    push.states.push_back({"gambatte", "Game (Cabinet).state2", root + std::string("/2.state"),
                           "", "", 1763560400000});
    const std::string first = cache::markPushOwed(u, push, 4096);
    cache::OwedPush back;
    check(!first.empty() && cache::owedPush(u, game, &back) && back.stamp == first &&
              samePush(back, push),
          "a game's owed push reads back with every field, a state with no picture among them");
    check(cache::isPushOwed(u, game) && cache::owedPushes(u).size() == 1 &&
              cache::pendingCount(u) == 1 && cache::pendingBytes() == 4096 &&
              cache::owed(u).empty(),
          "it is owed, counted once with its bytes, and is no file owed");
    cache::OwedPush newer = push;
    newer.hasSave = false;
    newer.saveName.clear();
    newer.savePath.clear();
    newer.saveShape.clear();
    newer.couldNotUseNewest = false;
    newer.channelId.clear();
    newer.label = "softcore";
    newer.expectedCurrentId = 0;
    newer.parentId = 0;
    newer.states.resize(1);
    const std::string second = cache::markPushOwed(u, newer, 1024);
    check(!second.empty() && second != first && cache::owedPush(u, game, &back) &&
              back.stamp == second && samePush(back, newer) && cache::pendingCount(u) == 1,
          "a newer one, states only, into a channel yet to be made, replaces it whole");
    cache::clearPushOwed(u, game, first);
    check(cache::isPushOwed(u, game), "a push of the older one landing leaves the newer owed");
    cache::clearPushOwed(u, game, second);
    check(!cache::isPushOwed(u, game) && cache::pendingCount(u) == 0,
          "and the push of the newer one landing clears it");
    cab::writeBytes(storage::pendingDir(u) + "/706.push.placing", std::string("12\n"));
    check(cache::pendingCount(u) == 0 && cache::owedPushes(u).empty(),
          "a cut write's temporary is no push owed");

    // 5. The markers today's version writes, one per file, beside a push:
    // the bytes it writes, not written through markPending, so a change to
    // either is seen here.
    const std::string pend = storage::pendingDir(u);
    cab::writeBytes(pend + "/8-Game__Cabinet_.srm.pending",
                    std::string("2048\nkind save\nrom 8\nemulator gambatte-native\n"
                                "name Game (Cabinet).srm\nlocal /saves/Game (Cabinet).srm\n"));
    cab::writeBytes(pend + "/8-Game__Cabinet_.state1.pending",
                    std::string("512\nkind state\nrom 8\nemulator gambatte\n"
                                "name Game (Cabinet).state1\nlocal /states/1.state\n"
                                "shotname Game (Cabinet).state1.png\nshot /states/1.png\n"));
    push.romId = 8;
    const std::string beside = cache::markPushOwed(u, push, 256);
    const std::vector<cache::Owed> owed = cache::owed(u);
    const cache::Owed* save = nullptr;
    const cache::Owed* state = nullptr;
    for (const cache::Owed& o : owed) (o.isState ? state : save) = &o;
    check(owed.size() == 2 && save && state, "today's two markers read back beside the push");
    check(save && save->romId == 8 && !save->isState && !save->isScreenshot &&
              save->emulator == "gambatte-native" && save->fileName == "Game (Cabinet).srm" &&
              save->localPath == "/saves/Game (Cabinet).srm" && save->shotName.empty(),
          "a save's as the upload queue sends it: its game, tag, name and file");
    check(state && state->romId == 8 && state->isState && state->emulator == "gambatte" &&
              state->fileName == "Game (Cabinet).state1" && state->localPath == "/states/1.state" &&
              state->shotName == "Game (Cabinet).state1.png" && state->shotPath == "/states/1.png",
          "a state's with its picture");
    check(cache::pendingCount(u) == 3 && cache::pendingBytes() == 2048 + 512 + 256,
          "each still owed, counted and its bytes held back with the push's");
    cache::clearPending(u, 8, "Game (Cabinet).srm");
    check(cache::isPushOwed(u, 8) && cache::owed(u).size() == 1 && cache::owed(u)[0].isState,
          "a file sent clears its own marker and leaves the push owed");
    cache::clearPushOwed(u, 8, beside);
    check(!cache::isPushOwed(u, 8) && cache::owed(u).size() == 1,
          "and the push landing leaves the file still owed");

    // 6. The files a game's save channels can be on (romm::ChannelFiles,
    // step 12), from the game's own files and kept in its record.
    std::vector<romm::RomFile> rf(5);
    rf[0].id = 105;
    rf[0].fileName = "Game.chd";
    rf[0].category = "game";
    rf[1].id = 107;
    rf[1].fileName = "Game.cue";
    rf[1].channelFile = true;
    rf[2].id = 108;
    rf[2].fileName = "Game (Track 1).bin";
    rf[3].id = 109;
    rf[3].fileName = "Game.pdf";
    rf[3].category = "manual";
    rf[4].id = 110;
    rf[4].fileName = "v1.1.bin";
    rf[4].category = "update";
    const romm::ChannelFiles on = romm::channelFilesOf(rf);
    check(on.channelFile == 107 && on.files == std::vector<int>({105, 107, 108}),
          "a game's channels can be on any of its game files, a new one on the file RomM "
          "names; never on a manual or an update");
    romm::Game entry;
    check(romm::gameFromJson("{\"id\": 906, \"platform_slug\": \"psp\", "
                             "\"channel_file_id\": 107, \"files\": ["
                             "{\"id\": 105, \"category\": \"game\"}, "
                             "{\"id\": 107, \"category\": null}, "
                             "{\"id\": 109, \"category\": \"manual\"}]}",
                             &entry) &&
              entry.channelFiles.channelFile == 107 &&
              entry.channelFiles.files == std::vector<int>({105, 107}),
          "the game's own entry read for them by the same rule");
    romm::Game listed;
    listed.id = 906;
    listed.platformSlug = "psp";
    listed.name = "Game";
    cache::rememberGame(906, gameRecordJson(listed));
    check(rememberedChannelFiles(906).files.empty(),
          "a record from RomM's list knows none: its lists send no files");
    rememberChannelFiles(906, on);
    romm::ChannelFiles kept = rememberedChannelFiles(906);
    check(kept.channelFile == 107 && kept.files == on.files,
          "learned from the game's own entry, kept in its record and read back");
    cache::rememberGame(906, gameRecordJson(listed));
    kept = rememberedChannelFiles(906);
    check(kept.channelFile == 107 && kept.files == on.files,
          "and kept when the record is written again from RomM's list");
    rememberChannelFiles(906, romm::ChannelFiles{});
    rememberChannelFiles(906, romm::ChannelFiles{105, {105}});
    kept = rememberedChannelFiles(906);
    check(kept.channelFile == 105 && kept.files == std::vector<int>({105}),
          "nothing learned changes nothing; what RomM says later replaces it");

    storage::removeEntry(root);
    std::printf("\nsave notes: %d failure%s\n", failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}

// SIGIL'S OWN UNIT OF A SWITCH SAVE ROOT, for the rows that hold this
// console's Switch push to it (dirsave.h, ZipShape::Switch): Sigil's collect
// for Eden over `tree`, files by their paths under Eden's save root, with
// `profile`'s saves taken for `title`, read back as its zip's files by name.
// Empty when Sigil refuses.
static std::map<std::string, std::vector<uint8_t>> sigilsUnit(
    const std::vector<cab::ZipFile>& tree, const std::string& profile, const std::string& title) {
    using Files = std::map<std::string, std::vector<uint8_t>>;
    Files files;
    for (const cab::ZipFile& f : tree) files["nand/user/save/0000000000000000/" + f.relPath] = f.bytes;
    struct Reading {
        std::vector<uint8_t> bytes;
    };
    sigil_save_open_fn open = [](void* ctx, const char* rel) -> sigil_io* {
        const Files& fs = *static_cast<const Files*>(ctx);
        const auto it = fs.find(rel);
        if (it == fs.end()) return nullptr;
        auto* io = static_cast<sigil_io*>(std::malloc(sizeof(sigil_io)));
        io->read = [](void* c, uint64_t off, void* buf, size_t len) -> int {
            const auto& b = static_cast<Reading*>(c)->bytes;
            if (off >= b.size()) return 0;
            const size_t n = std::min(len, b.size() - static_cast<size_t>(off));
            std::memcpy(buf, b.data() + off, n);
            return static_cast<int>(n);
        };
        io->size = [](void* c) -> int64_t {
            return static_cast<int64_t>(static_cast<Reading*>(c)->bytes.size());
        };
        io->close = [](void* c) { delete static_cast<Reading*>(c); };
        io->ctx = new Reading{it->second};
        return io;
    };
    std::vector<const char*> listing;
    for (const auto& [path, bytes] : files) listing.push_back(path.c_str());
    sigil_result r{};
    r.struct_version = SIGIL_RESULT_V4;
    std::snprintf(r.title_id, sizeof r.title_id, "%s", title.c_str());
    std::snprintf(r.save_id, sizeof r.save_id, "%s", title.c_str());
    r.platform = SIGIL_PLATFORM_SWITCH;
    r.usage = SIGIL_USAGE_FOLDER_EXACT;
    const char* ids[] = {title.c_str()};
    sigil_sync_request req{};
    req.struct_version = SIGIL_SYNC_REQUEST_V1;
    req.save.struct_version = SIGIL_SAVE_REQUEST_V1;
    req.save.layout = "eden";
    req.save.platform = "switch";
    req.save.content_path = "game.nsp";
    req.save.result = &r;
    req.save.listing = listing.data();
    req.save.listing_count = listing.size();
    req.save.open = open;
    req.save.open_ctx = &files;
    req.save.profile = profile.c_str();
    req.game_ids = ids;
    req.game_id_count = 1;
    req.mode = SIGIL_SYNC_MANAGED;
    sigil_sync_result* res = nullptr;
    Files unit;
    if (sigil_collect(&req, &res) == SIGIL_OK && res->data) {
        std::vector<cab::ZipFile> members;
        std::string err;
        if (cab::readZip(std::vector<uint8_t>(res->data, res->data + res->len), &members, &err))
            for (cab::ZipFile& m : members) unit[m.relPath] = std::move(m.bytes);
    }
    sigil_sync_result_free(res);
    return unit;
}

// `--save-pick-test` (#346): which save a start continues from. The rule's
// own table first (savepick::test, no disk), then the restores that write the
// picked save, in a scratch root with no core: a core's save file and a save
// folder each taken from a channel's snapshot and from RomM's saves from
// before channels, the save they replace kept aside first and only then, one
// copy a game; a save that is what the console already has changing nothing;
// an empty one never replacing a real one, and a pick of the console's own
// taking nothing; and the notes a start leaves, in the session and of the
// snapshot held. Then the saves a start brings in from elsewhere: another
// emulator's save put in this console's form and checked per system
// (saves.h, toOwnForm), another app's save in no channel, a battery's save
// and its clock, Sigil's shape for Wii and 3DS zips (dirsave.h), and Switch
// saves through Sigil (switchsave.h).
// A Wii disc as far as its save folder goes: the header's code and magic, a
// partition table naming one game partition, and its ticket's title ID.
static std::vector<uint8_t> wiiDisc(const char* code, uint32_t kind) {
    std::vector<uint8_t> d(0x50400, 0);
    auto be32 = [&](size_t at, uint32_t v) {
        for (int i = 0; i < 4; ++i) d[at + i] = static_cast<uint8_t>(v >> (24 - 8 * i));
    };
    std::memcpy(d.data(), code, 6);
    be32(0x18, 0x5D1C9EA3u);
    be32(0x40000, 1);
    be32(0x40004, 0x40020 >> 2);
    be32(0x40020, 0x50000 >> 2);
    be32(0x501DC, kind);
    std::memcpy(d.data() + 0x501E0, code, 4);
    return d;
}

int savePickTest() {
    std::printf("which save a start continues from\n\n");
    int failures = savepick::test();
    auto check = [&](bool ok, const char* what) {
        std::printf("  %s  %s\n", ok ? "ok  " : "FAIL", what);
        if (!ok) ++failures;
    };
    auto exists = [](const std::string& p) {
        struct stat st{};
        return ::stat(p.c_str(), &st) == 0;
    };
    char root[] = "/tmp/cabinetos-save-pick-XXXXXX";
    if (!mkdtemp(root)) {
        std::fprintf(stderr, "[save pick] could not make a scratch root\n");
        return 1;
    }
    setenv("CABINETOS_DRIVES", (std::string(root) + "/drives").c_str(), 1);
    storage::setRoot(root);
    std::string serr;
    if (!storage::ensureTree(&serr)) {
        std::fprintf(stderr, "[save pick] scratch root unusable: %s\n", serr.c_str());
        return 1;
    }
    std::printf("\nthe restores, in %s\n", root);
    storage::User u;
    u.id = 1;
    u.name = "pick-test";
    storage::setCurrentUser(u);
    const char* tag = "fbneo-native";
    const int game = 705;
    const std::string saveDir = storage::savesDir(u, "FBNEO", game, "fbneo");
    const std::string aside = storage::replacedSaveDir(u, "FBNEO", game);
    auto bytesOf = [](const char* text, size_t size) {
        std::vector<uint8_t> b(size, 0x00);
        for (size_t i = 0; text[i] && i < size; ++i) b[i] = static_cast<uint8_t>(text[i]);
        return b;
    };
    const std::vector<uint8_t> own = bytesOf("this console's own save", 64);
    const std::vector<uint8_t> theirs = bytesOf("a save another device made", 64);
    const std::vector<uint8_t> blank(64, 0xFF);

    // A fetch whose pick is a channel's snapshot holding `save`.
    auto fromChannel = [&](int snapshotId, const std::vector<uint8_t>& save, bool elsewhere) {
        SaveFetch f;
        f.romId = game;
        f.asked = f.listed = true;
        f.mark = savemirror::mark();
        f.pick.from = savepick::Pick::From::Channel;
        f.pick.madeElsewhere = elsewhere;
        f.pick.channel.id = "01937a3c-0000-7000-8000-00000000000a";
        f.pick.channel.label = "default";
        f.pick.channel.currentId = snapshotId;
        f.pick.channel.current.id = snapshotId;
        f.pick.channel.current.digest = "sha256:" + std::to_string(snapshotId);
        f.pick.channel.current.hasSave = true;
        f.pick.channel.current.save.id = snapshotId * 10;
        f.pick.channel.current.save.fileName = "kof98.fs";
        f.pick.channel.current.save.contentHash = romm::contentHash(save);
        f.pick.channel.current.save.emulator = tag;
        f.picked = save;
        return f;
    };
    auto notesFor = [&]() {
        StartNotes n;
        n.asideDir = aside;
        return n;
    };

    // 1. A core's save file (FinalBurn Neo's, one file).
    catalog::SaveFile spec;
    spec.path = "fbneo/kof98.fs";
    spec.untouched = catalog::Untouched::Uniform;
    const std::string file = saveDir + "/fbneo/kof98.fs";
    {
        StartNotes n = notesFor();
        const SaveFetch f = fromChannel(21, theirs, true);
        const std::vector<cab::FileSaveState> st =
            restoreFileSaves({spec}, "kof98", saveDir, tag, f, &n);
        GameSession sess;
        const bool pill = noteStart(f, n, u, &sess);
        savemirror::Held held;
        check(cab::readBytes(file) == theirs && st.size() == 1 && st[0].atLaunch == theirs &&
                  n.tookPick && n.changedOwn && n.keptAside.empty() && !exists(aside),
              "a console with no save takes the snapshot's, and keeps nothing aside");
        check(pill && sess.startChannelId == f.pick.channel.id && sess.startSnapshotId == 21 &&
                  !sess.couldNotUseNewest &&
                  savemirror::getHeld(u, game, &held) && held.snapshotId == 21 &&
                  held.saveHash == romm::contentHash(theirs) && held.hashesHad.size() == 1,
              "the start says so, the session knows its channel and snapshot, and the "
              "console holds the snapshot");
    }
    {
        StartNotes n = notesFor();
        const SaveFetch f = fromChannel(21, theirs, true);
        restoreFileSaves({spec}, "kof98", saveDir, tag, f, &n);
        GameSession sess;
        check(n.tookPick && !n.changedOwn && n.keptAside.empty() && !exists(aside) &&
                  !noteStart(f, n, u, &sess) && sess.startSnapshotId == 21,
              "started again from the same save: nothing replaced, nothing aside, no pill");
    }
    cab::writeBytes(file, own);
    {
        StartNotes n = notesFor();
        const SaveFetch f = fromChannel(22, theirs, true);
        restoreFileSaves({spec}, "kof98", saveDir, tag, f, &n);
        check(cab::readBytes(file) == theirs && n.changedOwn && n.keptAside.size() == 1 &&
                  cab::readBytes(aside + "/fbneo/kof98.fs") == own,
              "a newer save over this console's own: its own is kept aside first, under its "
              "name in the save folder");
    }
    {
        // The next start that replaces one: the one copy is the newest.
        cab::writeBytes(aside + "/left-by-an-earlier-start.bin", own);
        const std::vector<uint8_t> third = bytesOf("a third save", 64);
        StartNotes n = notesFor();
        const SaveFetch f = fromChannel(23, third, true);
        restoreFileSaves({spec}, "kof98", saveDir, tag, f, &n);
        check(cab::readBytes(file) == third && cab::readBytes(aside + "/fbneo/kof98.fs") == theirs &&
                  !exists(aside + "/left-by-an-earlier-start.bin"),
              "the next replacement takes the place of the last copy kept");
    }
    cab::writeBytes(file, own);
    {
        StartNotes n = notesFor();
        SaveFetch f = fromChannel(24, blank, true);
        restoreFileSaves({spec}, "kof98", saveDir, tag, f, &n);
        GameSession sess;
        noteStart(f, n, u, &sess);
        check(cab::readBytes(file) == own && !n.tookPick && sess.startChannelId.empty() &&
                  sess.couldNotUseNewest,
              "a snapshot whose save holds nothing never replaces a real one, and the session "
              "knows the newest was not used");
        f = fromChannel(25, {}, true);
        restoreFileSaves({spec}, "kof98", saveDir, tag, f, &n);
        check(cab::readBytes(file) == own && !n.tookPick,
              "nor one whose bytes did not come");
    }
    {
        // RomM's saves from before channels, by the old rule, with the same
        // care for the save they replace.
        SaveFetch f;
        f.romId = game;
        f.asked = f.listed = true;
        f.mark = savemirror::mark();
        f.pick.from = savepick::Pick::From::OldRows;
        romm::Asset row;
        row.id = 9;
        row.romId = game;
        row.fileName = "kof98 (Cabinet fbneo).srm";
        row.emulator = tag;
        row.updatedAt = "2026-11-18T20:00:00+00:00";
        f.rows = {row};
        f.bytes[9] = theirs;
        StartNotes n = notesFor();
        restoreFileSaves({spec}, "kof98", saveDir, tag, f, &n);
        GameSession sess;
        check(cab::readBytes(file) == theirs && !n.tookPick && n.keptAside.size() == 1 &&
                  cab::readBytes(aside + "/fbneo/kof98.fs") == own &&
                  !noteStart(f, n, u, &sess) && sess.startChannelId.empty(),
              "a save from before channels over this console's own: kept aside too, no pill, "
              "no channel in the session");
        // A pick of this console's own, which is what a save still owed
        // gets (savepick.h), takes nothing from RomM whatever was fetched.
        cab::writeBytes(file, own);
        f.pick.from = savepick::Pick::From::Own;
        StartNotes kept = notesFor();
        restoreFileSaves({spec}, "kof98", saveDir, tag, f, &kept);
        check(cab::readBytes(file) == own && kept.keptAside.empty(),
              "a pick of this console's own save leaves it, whatever RomM listed");
    }
    {
        // A fetch that went stale: a save of this console's went on top after
        // it (savepush.cpp, as its push lands).
        cab::writeBytes(file, own);
        const SaveFetch f = fromChannel(26, theirs, true);
        savemirror::forget(u, game);
        savemirror::ownSaveWentOnTop(game);
        StartNotes n = notesFor();
        restoreFileSaves({spec}, "kof98", saveDir, tag, f, &n);
        GameSession sess;
        check(cab::readBytes(file) == own && !n.tookPick && !noteStart(f, n, u, &sess) &&
                  !sess.couldNotUseNewest,
              "a save of this console's that went on top on RomM after the fetch: its own "
              "stands");
    }
    {
        // A save of this console's that RomM kept beside a newer one after the
        // fetch (back from a trip, its resend landing as the start lists):
        // what was fetched still names the newest, the other console's.
        cab::writeBytes(file, own);
        const SaveFetch f = fromChannel(27, theirs, true);
        savemirror::forget(u, game);
        StartNotes n = notesFor();
        restoreFileSaves({spec}, "kof98", saveDir, tag, f, &n);
        GameSession sess;
        check(cab::readBytes(file) == theirs && n.tookPick && noteStart(f, n, u, &sess) &&
                  sess.startSnapshotId == 27,
              "a save of this console's kept beside a newer one after the fetch: the start "
              "continues from the newer one it picked");
    }
    {
        // Two files in one snapshot: a zip, each under its path.
        catalog::SaveFile internal, cart;
        internal.path = "Lunar.brm";
        internal.untouched = catalog::Untouched::Blank;
        cart.path = "4Mbit_cart.brm";
        cart.region = "cart";
        cart.untouched = catalog::Untouched::Blank;
        const std::string dir = storage::savesDir(u, "Sega CD", 801, "genesis_plus_gx");
        cab::writeBytes(dir + "/Lunar.brm", theirs);
        cab::writeBytes(dir + "/4Mbit_cart.brm", own);
        std::vector<uint8_t> zip;
        std::string zerr;
        cab::zipTree(dir, {"Lunar.brm", "4Mbit_cart.brm"}, &zip, &zerr);
        cab::removeFile(dir + "/Lunar.brm");
        cab::writeBytes(dir + "/4Mbit_cart.brm", theirs);
        SaveFetch f = fromChannel(31, zip, true);
        f.romId = 801;
        StartNotes n;
        n.asideDir = storage::replacedSaveDir(u, "Sega CD", 801);
        restoreFileSaves({internal, cart}, "Lunar", dir, "gpgx-native", f, &n);
        check(cab::readBytes(dir + "/Lunar.brm") == theirs &&
                  cab::readBytes(dir + "/4Mbit_cart.brm") == own && n.tookPick &&
                  n.keptAside.size() == 1 &&
                  cab::readBytes(n.asideDir + "/4Mbit_cart.brm") == theirs,
              "a snapshot's zip of two save files: each to its own file, the one replaced "
              "kept aside");
        // One file as it is goes to the first of the core's files only.
        f = fromChannel(32, own, true);
        f.romId = 801;
        StartNotes single;
        restoreFileSaves({internal, cart}, "Lunar", dir, "gpgx-native", f, &single);
        check(cab::readBytes(dir + "/Lunar.brm") == own &&
                  cab::readBytes(dir + "/4Mbit_cart.brm") == own,
              "a snapshot's one file: the first of the core's files, the other left");
    }
    {
        // SATURN'S CARTRIDGE BESIDE ITS BATTERY (#346, step 11): a zip's
        // cartridge to the cartridge, found by the end of its name; a
        // snapshot's one file is the battery, never the cartridge.
        auto saturnCart = [](uint8_t save) {
            std::vector<uint8_t> b(524288, 0x00);
            const char* format = "BackUpRam Format";
            for (size_t i = 0; i < 512; ++i) b[i] = static_cast<uint8_t>(format[i % 16]);
            if (save) {
                b[1024] = 0x80;
                b[1028] = save;
            }
            return b;
        };
        const std::vector<catalog::SaveFile> specs =
            catalog::saveFiles("saturn", "beetle_saturn", "Rally (USA).chd", false);
        const std::string dir = storage::savesDir(u, "Saturn", 802, "beetle_saturn");
        cab::writeBytes(dir + "/Rally (USA).bcr", saturnCart('A'));
        std::vector<uint8_t> zip;
        std::string zerr;
        cab::zipFiles({{"Rally (Japan).srm", theirs}, {"Rally (Japan).bcr", saturnCart('B')}},
                      &zip, &zerr);
        SaveFetch f = fromChannel(33, zip, true);
        f.romId = 802;
        StartNotes n;
        n.asideDir = storage::replacedSaveDir(u, "Saturn", 802);
        restoreFileSaves(specs, "Rally (USA)", dir, "saturn-native", f, &n);
        check(specs.size() == 1 && specs[0].region == "cart" && specs[0].path == "Rally (USA).bcr" &&
                  cab::readBytes(dir + "/Rally (USA).bcr") == saturnCart('B') && n.tookPick &&
                  cab::readBytes(n.asideDir + "/Rally (USA).bcr") == saturnCart('A'),
              "Saturn: a zip's cartridge, named after another file, to the cartridge by its "
              "end; this console's kept aside");
        // The internal memory, with a save's mark where a cartridge's would be,
        // so only the rule keeps it off the cartridge.
        std::vector<uint8_t> internal(32768, 0x00);
        for (size_t i = 0; i < 64; ++i)
            internal[i] = static_cast<uint8_t>("BackUpRam Format"[i % 16]);
        internal[1024] = 0x80;
        f = fromChannel(34, internal, true);
        f.romId = 802;
        StartNotes single;
        restoreFileSaves(specs, "Rally (USA)", dir, "saturn-native", f, &single);
        check(cab::readBytes(dir + "/Rally (USA).bcr") == saturnCart('B') && !single.tookPick,
              "Saturn: a snapshot's one file is its battery, never written as the cartridge");
        cab::zipFiles({{"backup.ram", theirs}, {"cart.ram", saturnCart('C')}}, &zip, &zerr);
        f = fromChannel(36, zip, true);
        f.romId = 802;
        StartNotes sigilNames;
        restoreFileSaves(specs, "Rally (USA)", dir, "saturn-native", f, &sigilNames);
        check(cab::readBytes(dir + "/Rally (USA).bcr") == saturnCart('C') && sigilNames.tookPick,
              "Saturn: a zip under Sigil's names, its `cart.ram` to the cartridge");
        cab::zipFiles({{"Rally (USA).srm", theirs}, {"Rally (USA).bcr", saturnCart(0)}}, &zip,
                      &zerr);
        f = fromChannel(35, zip, true);
        f.romId = 802;
        StartNotes blank;
        restoreFileSaves(specs, "Rally (USA)", dir, "saturn-native", f, &blank);
        check(cab::readBytes(dir + "/Rally (USA).bcr") == saturnCart('C'),
              "Saturn: a cartridge with no save never replaces one with a save");
        check(!cab::holdsASave(saturnCart(0), catalog::Untouched::SaturnCartridge) &&
                  cab::holdsASave(saturnCart('A'), catalog::Untouched::SaturnCartridge),
              "Saturn: a formatted cartridge holds no save; one with a save's mark does");
        std::vector<uint8_t> deleted = saturnCart('A');
        deleted[1024] = 0x00;
        std::vector<uint8_t> reserved = saturnCart(0);
        reserved[512] = 0x80;
        check(!cab::holdsASave(deleted, catalog::Untouched::SaturnCartridge) &&
                  !cab::holdsASave(reserved, catalog::Untouched::SaturnCartridge) &&
                  !cab::holdsASave(std::vector<uint8_t>(1024, 0x80),
                                   catalog::Untouched::SaturnCartridge),
              "Saturn: a save deleted on the Saturn, a mark in the two blocks the format keeps, "
              "and a file shorter than them hold none");
    }

    // 2. A save folder (PSP's memory stick).
    {
        const std::string psp = storage::savesDir(u, "PSP", 900, "ppsspp") + "/PSP/SAVEDATA";
        const std::string pspAside = storage::replacedSaveDir(u, "PSP", 900);
        cab::writeBytes(psp + "/ULUS10002/PARAM.SFO", theirs);
        cab::writeBytes(psp + "/ULUS10002/DATA.BIN", theirs);
        std::vector<uint8_t> zip;
        std::string zerr;
        cab::zipTree(psp, {"ULUS10002/PARAM.SFO", "ULUS10002/DATA.BIN"}, &zip, &zerr);
        SaveFetch f = fromChannel(41, zip, true);
        f.romId = 900;
        StartNotes same;
        same.asideDir = pspAside;
        restoreDirSave(f, "ppsspp-native", psp, "Lumines", std::string(), &same);
        check(same.tookPick && !same.changedOwn && same.keptAside.empty() && !exists(pspAside),
              "a save folder that already holds exactly the snapshot's save: nothing changes");
        cab::writeBytes(psp + "/ULUS10002/DATA.BIN", own);
        cab::writeBytes(psp + "/ULUS99999/OTHER.BIN", own);
        StartNotes n;
        n.asideDir = pspAside;
        restoreDirSave(f, "ppsspp-native", psp, "Lumines", std::string(), &n);
        std::vector<cab::ZipFile> kept;
        const bool read = cab::readZip(cab::readBytes(pspAside + "/Lumines.zip"), &kept, &zerr);
        bool keptOwn = false, keptOther = false;
        for (const cab::ZipFile& z : kept) {
            if (z.relPath == "ULUS10002/DATA.BIN" && z.bytes == own) keptOwn = true;
            if (z.relPath.rfind("ULUS99999", 0) == 0) keptOther = true;
        }
        check(cab::readBytes(psp + "/ULUS10002/DATA.BIN") == theirs && n.tookPick &&
                  n.changedOwn && read && kept.size() == 2 && keptOwn && !keptOther &&
                  cab::readBytes(psp + "/ULUS99999/OTHER.BIN") == own,
              "a save folder with other bytes: the files the snapshot replaces are kept aside "
              "as a zip, and a folder it does not name is left");
        f.picked = bytesOf("not a zip", 32);
        StartNotes bad;
        cab::writeBytes(psp + "/ULUS10002/DATA.BIN", own);
        restoreDirSave(f, "ppsspp-native", psp, "Lumines", std::string(), &bad);
        check(cab::readBytes(psp + "/ULUS10002/DATA.BIN") == own && !bad.tookPick,
              "a snapshot's save that is no zip is never unpacked over a save folder");
    }

    // 3. A start that took RomM's saves from before channels brings them into
    //    a channel (#346, step 7): the game's push, owed, aimed and queued.
    std::printf("\nsaves from before channels, brought in by the start\n");
    {
        auto oldRow = [&](int id, const char* name, const char* at) {
            romm::Asset a;
            a.id = id;
            a.romId = game;
            a.fileName = name;
            a.emulator = tag;
            a.updatedAt = at;
            return a;
        };
        auto oldFetch = [&](int romId, std::vector<romm::Asset> rows) {
            SaveFetch f;
            f.romId = romId;
            f.asked = f.listed = true;
                f.mark = savemirror::mark();
            f.pick.from = savepick::Pick::From::OldRows;
            f.rows = std::move(rows);
            return f;
        };
        auto sessionOf = [&](int romId, const char* sessTag, const std::string& dir,
                             const char* stem) {
            GameSession s;
            s.romId = romId;
            s.saveTag = sessTag;
            s.saveDir = dir;
            s.fsStem = stem;
            return s;
        };
        const char* at = "2026-11-10T09:30:00+00:00";
        const int64_t atSec = isoMicros(at) / 1000000;
        savemirror::forgetHeld(u, game);
        cab::writeBytes(file, own);
        cache::OwedPush p;
        {
            SaveFetch f = oldFetch(game, {oldRow(9, "kof98 (Cabinet fbneo).srm", at)});
            f.bytes[9] = theirs;
            StartNotes n = notesFor();
            restoreFileSaves({spec}, "kof98", saveDir, tag, f, &n);
            GameSession sess = sessionOf(game, tag, saveDir, "kof98");
            bool brings = false;
            noteStart(f, n, u, &sess, &brings);
            check(brings && n.oldRowsTaken.size() == 1 && cache::owedPush(u, game, &p) &&
                      p.hasSave && p.fromOldRows() && p.oldRows.size() == 1 &&
                      p.oldRows[0].id == 9 && p.oldRows[0].at == atSec && p.madeAt == atSec &&
                      p.savePath.empty() && p.saveShape == "SINGLE" && p.emulator == tag &&
                      p.label == "default" && p.channelId.empty(),
                  "a core's one save file from before channels: the game's push names its row "
                  "for RomM to copy, no bytes, into the person's \"default\", made when RomM "
                  "stored it");
            check(!cache::saveOwed(u, game),
                  "and it is no save this console owes: the next start still takes RomM's newest");
            cache::clearPushOwed(u, game, p.stamp);
        }
        {
            // The console holds a snapshot: onto it, as the session's own save
            // would go; and the states an earlier marker owes go with it.
            savemirror::Held held;
            held.channelId = "01937a3c-0000-7000-8000-00000000000a";
            held.snapshotId = 61;
            held.saveHash = "aaaa";
            held.at = 1;
            savemirror::putHeld(u, game, held);
            cache::OwedPush states;
            states.romId = game;
            states.emulator = tag;
            states.label = "default";
            states.states.push_back({tag, "kof98.state", saveDir + "/kof98.state", "", "",
                                     1763560512345});
            cache::markPushOwed(u, states, 64);
            SaveFetch f = oldFetch(game, {oldRow(9, "kof98 (Cabinet fbneo).srm", at)});
            f.bytes[9] = theirs;
            StartNotes n = notesFor();
            restoreFileSaves({spec}, "kof98", saveDir, tag, f, &n);
            GameSession sess = sessionOf(game, tag, saveDir, "kof98");
            bool brings = false;
            noteStart(f, n, u, &sess, &brings);
            check(brings && cache::owedPush(u, game, &p) && p.fromOldRows() &&
                      p.channelId == held.channelId && p.expectedCurrentId == 61 &&
                      p.states.size() == 1 && p.states[0].fileName == "kof98.state",
                  "onto the snapshot this console holds, carrying the states owed before it");
            cache::clearPushOwed(u, game, p.stamp);
            savemirror::forgetHeld(u, game);
        }
        {
            // A save of this console's owed: it stands, and nothing is brought
            // in over it (a start that took RomM's has none; this one is made
            // up to see the guard).
            cache::OwedPush mine;
            mine.romId = game;
            mine.emulator = tag;
            mine.hasSave = true;
            mine.saveName = "kof98.fs";
            mine.savePath = file;
            mine.label = "default";
            const std::string stamp = cache::markPushOwed(u, mine, 64);
            SaveFetch f = oldFetch(game, {oldRow(9, "kof98 (Cabinet fbneo).srm", at)});
            f.bytes[9] = theirs;
            StartNotes n = notesFor();
            restoreFileSaves({spec}, "kof98", saveDir, tag, f, &n);
            GameSession sess = sessionOf(game, tag, saveDir, "kof98");
            bool brings = true;
            noteStart(f, n, u, &sess, &brings);
            check(!brings && cache::owedPush(u, game, &p) && p.stamp == stamp &&
                      !p.fromOldRows() && cache::saveOwed(u, game),
                  "a save of this console's still owed is never replaced by one from RomM");
            cache::clearPushOwed(u, game, stamp);
        }
        {
            // RomM's from before channels holds no save: the console's stands
            // and nothing is brought in.
            cab::writeBytes(file, own);
            SaveFetch f = oldFetch(game, {oldRow(9, "kof98 (Cabinet fbneo).srm", at)});
            f.bytes[9] = blank;
            StartNotes n = notesFor();
            restoreFileSaves({spec}, "kof98", saveDir, tag, f, &n);
            GameSession sess = sessionOf(game, tag, saveDir, "kof98");
            bool brings = true;
            noteStart(f, n, u, &sess, &brings);
            check(cab::readBytes(file) == own && n.oldRowsTaken.empty() && !brings &&
                      !cache::isPushOwed(u, game),
                  "a save from before channels that holds nothing is not put in place, nor "
                  "brought in");
            // The same blank card on this console: it is what is in place,
            // so it is brought in, and a state made later has a snapshot to
            // go onto.
            cab::writeBytes(file, blank);
            StartNotes same = notesFor();
            restoreFileSaves({spec}, "kof98", saveDir, tag, f, &same);
            GameSession again = sessionOf(game, tag, saveDir, "kof98");
            brings = false;
            noteStart(f, same, u, &again, &brings);
            check(cab::readBytes(file) == blank && same.oldRowsTaken.size() == 1 &&
                      same.keptAside.empty() && brings && cache::owedPush(u, game, &p) &&
                      p.fromOldRows(),
                  "one that is byte for byte this console's own blank card is what is in "
                  "place, and is brought in");
            cache::clearPushOwed(u, game, p.stamp);
            cab::writeBytes(file, own);
        }
        {
            // The newest on RomM is another emulator's: the console's own
            // from before channels is put in place, not brought in beside it.
            SaveFetch f = oldFetch(game, {oldRow(9, "kof98 (Cabinet fbneo).srm", at)});
            f.bytes[9] = theirs;
            f.pick.couldNotUseNewest = true;
            StartNotes n = notesFor();
            restoreFileSaves({spec}, "kof98", saveDir, tag, f, &n);
            GameSession sess = sessionOf(game, tag, saveDir, "kof98");
            bool brings = true;
            noteStart(f, n, u, &sess, &brings);
            check(cab::readBytes(file) == theirs && !brings && !cache::isPushOwed(u, game) &&
                      sess.couldNotUseNewest,
                  "another emulator's save the newest: the old save is put in place and not "
                  "brought in");
        }
        {
            // Sega CD's two files, each a row of its own: one zip of both.
            catalog::SaveFile internal, cart;
            internal.path = "Lunar.brm";
            internal.untouched = catalog::Untouched::Blank;
            cart.path = "4Mbit_cart.brm";
            cart.region = "cart";
            cart.untouched = catalog::Untouched::Blank;
            const int lunar = 802;
            const std::string dir = storage::savesDir(u, "Sega CD", lunar, "genesis_plus_gx");
            romm::Asset internalRow = oldRow(11, "Lunar (Cabinet).srm", at);
            romm::Asset cartRow = oldRow(12, "Lunar (Cabinet).cart", "2026-11-10T09:31:00+00:00");
            internalRow.romId = cartRow.romId = lunar;
            internalRow.emulator = cartRow.emulator = "gpgx-native";
            SaveFetch f = oldFetch(lunar, {internalRow, cartRow});
            f.bytes[11] = theirs;
            f.bytes[12] = own;
            StartNotes n;
            n.asideDir = storage::replacedSaveDir(u, "Sega CD", lunar);
            restoreFileSaves({internal, cart}, "Lunar", dir, "gpgx-native", f, &n);
            GameSession sess = sessionOf(lunar, "gpgx-native", dir, "Lunar");
            bool brings = false;
            noteStart(f, n, u, &sess, &brings);
            std::vector<cab::ZipFile> zipped;
            std::string zerr;
            const bool zipOk = cache::owedPush(u, lunar, &p) &&
                               cab::readZip(cab::readBytes(p.savePath), &zipped, &zerr);
            bool both = zipped.size() == 2;
            for (const cab::ZipFile& z : zipped)
                both = both && ((z.relPath == "Lunar.brm" && z.bytes == theirs) ||
                                (z.relPath == "4Mbit_cart.brm" && z.bytes == own));
            check(brings && zipOk && both && p.fromOldRows() && p.oldRows.size() == 2 &&
                      p.saveShape == "MULTI" && p.saveName == "Lunar.zip" &&
                      p.savePath == dir + "/" + saveRowName("Lunar", "zip") &&
                      p.madeAt == isoMicros("2026-11-10T09:31:00+00:00") / 1000000,
                  "Sega CD's two files from before channels: one zip of both, each under the "
                  "path its core reads, made when the newer row was stored");
            cache::clearPushOwed(u, lunar, p.stamp);
        }
        {
            // A save folder's zip from before channels: copied in as a folder.
            const std::string psp = storage::savesDir(u, "PSP", 901, "ppsspp") + "/PSP/SAVEDATA";
            cab::writeBytes(psp + "/ULUS10002/DATA.BIN", own);
            std::vector<uint8_t> zip;
            std::string zerr;
            cab::zipTree(psp, {"ULUS10002/DATA.BIN"}, &zip, &zerr);
            cab::writeBytes(psp + "/ULUS10002/DATA.BIN", theirs);
            romm::Asset row = oldRow(13, "Lumines.zip", at);
            row.romId = 901;
            row.emulator = "ppsspp-native";
            SaveFetch f = oldFetch(901, {row});
            f.bytes[13] = zip;
            StartNotes n;
            restoreDirSave(f, "ppsspp-native", psp, "Lumines", std::string(), &n);
            GameSession sess = sessionOf(901, "ppsspp-native", "", "");
            bool brings = false;
            noteStart(f, n, u, &sess, &brings);
            check(cab::readBytes(psp + "/ULUS10002/DATA.BIN") == own && brings &&
                      cache::owedPush(u, 901, &p) && p.oldRows.size() == 1 &&
                      p.oldRows[0].id == 13 && p.saveShape == "FOLDER" && p.savePath.empty(),
                  "a save folder's zip from before channels: unpacked, and its row copied in "
                  "as a folder");
            cache::clearPushOwed(u, 901, p.stamp);
            // GameCube's card from before #344 is no zip: Dolphin reads it in,
            // and nothing is brought in at the start.
            romm::Asset card = oldRow(14, "card.USA.raw", at);
            card.romId = 902;
            card.emulator = "dolphin-native";
            const std::string gc = storage::savesDir(u, "GameCube", 902, "dolphin");
            SaveFetch g = oldFetch(902, {card});
            g.bytes[14] = bytesOf("not a zip, a raw card", 64);
            StartNotes cn;
            restoreDirSave(g, "dolphin-native", gc + "/GC/USA/Card A", "Ikaruga",
                           gc + "/card.raw", &cn);
            GameSession gsess = sessionOf(902, "dolphin-native", "", "");
            bool gBrings = true;
            noteStart(g, cn, u, &gsess, &gBrings);
            check(cn.oldRowsTaken.empty() && !gBrings && !cache::isPushOwed(u, 902),
                  "a card from before #344, which is no zip: not brought in at the start");
        }
    }

    // ANOTHER EMULATOR'S SAVE IN THIS CONSOLE'S FORM, AND ITS CHECK, PER
    // SYSTEM (#346, step 8; saves.h, toOwnForm): RomM's answer put the way a
    // start reads a snapshot's save, each system's check refusing a wrong
    // size, a wrong mark and an empty file. The table's own entries
    // (catalog::saveForm, saveFiles, batteryCheck) are what is checked.
    std::printf("\nanother emulator's save in this console's form, checked per system\n");
    {
        auto answer = [](const std::string& path, std::vector<uint8_t> b) {
            romm::SaveAnswer a;
            a.status = 200;
            a.bytes = std::move(b);
            a.savePath = path;
            return a;
        };
        auto zipped = [](cab::ZipFile one, cab::ZipFile two = cab::ZipFile{}) {
            romm::SaveAnswer a;
            a.status = 200;
            std::vector<cab::ZipFile> files = {std::move(one)};
            if (!two.relPath.empty()) files.push_back(std::move(two));
            std::string err;
            cab::zipFiles(files, &a.bytes, &err);
            return a;
        };
        auto form = [](const char* core, const char* platform, const char* rom, bool folder) {
            OwnForm o;
            o.form = catalog::saveForm(core, platform);
            o.tag = catalog::saveTag(core) ? catalog::saveTag(core) : "";
            o.platform = platform;
            o.folder = folder;
            if (!folder) o.files = catalog::saveFiles(platform, core, rom, false);
            return o;
        };
        auto takes = [](romm::SaveAnswer a, bool plain, const OwnForm& o,
                        std::vector<uint8_t>* out = nullptr, const char* madeBy = "",
                        const char* madeByCore = "") {
            std::vector<uint8_t> b;
            std::string why;
            const bool ok = toOwnForm(a, plain, o, madeBy, madeByCore, &b, &why);
            if (!ok) std::printf("        (%s)\n", why.c_str());
            if (out) *out = b;
            return ok;
        };
        auto filled = [](size_t n, const std::string& head, size_t at = 0) {
            std::vector<uint8_t> b(n, 0x00);
            for (size_t i = 0; i < head.size() && at + i < n; ++i) b[at + i] = head[i];
            if (n > 300) b[n / 2] = 0x5a;   // something a game wrote
            return b;
        };
        auto marked = [&](size_t n, const std::string& head) { return filled(n, head); };
        auto unmarked = [&](size_t n) { return filled(n, std::string("\x5a\x5a", 2)); };

        // The names a push sends and a request asks with, in Sigil's spelling.
        check(catalog::saveForm("mupen64plus", "n64").sigil == "mupen64plus_next" &&
                  catalog::saveForm("beetle_saturn", "saturn").sigil == "mednafen_saturn" &&
                  catalog::saveForm("beetle_ngp", "neo-geo-pocket-color").sigil == "mednafen_ngp" &&
                  catalog::saveForm("fbneo_libretro", "arcade").sigil == "fbneo" &&
                  catalog::saveForm("gambatte", "gb").sigil == "gambatte" &&
                  catalog::saveForm("xenia", "xbox360").sigil == "xenia_edge" &&
                  catalog::saveForm("xenia-kinect", "xbox360").sigil == "xenia_kinect",
              "the core's name in Sigil's spelling, the four that differ from the console's, "
              "and the Kinect build's, which Sigil has not");
        check(catalog::saveForm("melonds", "nds").sameCoreOnly &&
                  catalog::saveForm("mgba", "gba").sameCoreOnly &&
                  catalog::saveForm("picodrive", "sega32").sameCoreOnly &&
                  catalog::saveForm("genesis_plus_gx", "genesis").sameCoreOnly &&
                  !catalog::saveForm("genesis_plus_gx", "segacd").sameCoreOnly &&
                  !catalog::saveForm("snes9x", "snes").sameCoreOnly,
              "\"Sigil names a difference\": DS, GBA and the Mega Drive family, not Sega CD");

        // Batteries.
        const OwnForm gb = form("gambatte", "gb", "Pokemon Red.gb", false);
        std::vector<uint8_t> out;
        check(takes(answer("Pokemon Red.srm", unmarked(32768)), false, gb, &out) &&
                  out == unmarked(32768),
              "Game Boy: the converted battery as it is");
        {
            std::vector<cab::ZipFile> in;
            std::string zerr;
            check(takes(zipped({"Pokemon Gold.rtc", unmarked(8)},
                               {"Pokemon Gold.srm", unmarked(32768)}),
                        false, gb, &out) &&
                      cab::readZip(out, &in, &zerr) && in.size() == 2 &&
                      in[0].relPath == "Pokemon Gold.srm" && in[0].bytes == unmarked(32768) &&
                      in[1].relPath == "Pokemon Gold.rtc" && in[1].bytes == unmarked(8),
                  "Game Boy: a cartridge with a clock, RomM's battery and clock both kept, a "
                  "zip of the two under RomM's names (#346, step 11)");
        }
        check(takes(zipped({"M.rtc", unmarked(16)}, {"M.srm", unmarked(8192)}), false,
                    form("snes9x", "snes", "M.sfc", false), &out) &&
                  out == unmarked(8192),
              "Super Nintendo: a clock in RomM's zip left out; Snes9x's stays on the console");
        check(!takes(answer("Pokemon Red.srm", {}), false, gb), "Game Boy: an empty file refused");
        check(!takes(answer("Pokemon Red.srm", std::vector<uint8_t>(32768, 0xFF)), false, gb),
              "Game Boy: one that holds no save refused");
        const OwnForm psx = form("pcsx_rearmed", "psx", "Crash.chd", false);
        check(takes(answer("Crash.srm", marked(131072, "MC")), false, psx),
              "PlayStation: a 128 KB card marked MC");
        check(!takes(answer("Crash.srm", marked(65536, "MC")), false, psx) &&
                  !takes(answer("Crash.srm", unmarked(131072)), false, psx) &&
                  !takes(answer("Crash.srm", {}), false, psx),
              "PlayStation: wrong size, no mark, empty: refused");
        const OwnForm sat = form("beetle_saturn", "saturn", "Rally.chd", false);
        check(takes(answer("Rally.srm", marked(32768, "BackUpRam Format")), false, sat) &&
                  !takes(answer("Rally.srm", marked(65536, "BackUpRam Format")), false, sat) &&
                  !takes(answer("Rally.srm", unmarked(32768)), false, sat) &&
                  !takes(answer("Rally.srm", {}), false, sat),
              "Saturn: 32 KB marked BackUpRam Format; wrong size, no mark, empty refused");
        const OwnForm n64 = form("mupen64plus", "n64", "Wave Race.v64", false);
        check(takes(answer("Wave Race.srm", unmarked(296960)), false, n64) &&
                  !takes(answer("Wave Race.srm", unmarked(32768)), false, n64) &&
                  !takes(answer("Wave Race.srm", {}), false, n64),
              "N64: 296960 bytes; wrong size, empty refused");
        // Philips CD-i (#821): OpenCDi's battery alone, the CD-i's 8 KB
        // NVRAM, no file of its own, under its own name, which is Sigil's.
        const OwnForm cdi = form("opencdi", "philips-cd-i", "Hotel Mario.chd", false);
        check(cdi.files.empty() && cdi.form.sigil == "opencdi" && cdi.tag == "opencdi" &&
                  catalog::emulatorTag("opencdi") == std::string("opencdi") &&
                  catalog::snapshotsAllowed("opencdi", "philips-cd-i") &&
                  catalog::rewindAllowed("opencdi", "philips-cd-i") &&
                  takes(answer("Hotel Mario.srm", unmarked(8192)), false, cdi) &&
                  !takes(answer("Hotel Mario.srm", unmarked(32768)), false, cdi) &&
                  !takes(answer("Hotel Mario.srm", {}), false, cdi),
              "CD-i: one battery file of 8192 bytes, Sigil's name opencdi, states and rewind; "
              "wrong size, empty refused");
        // The loaded core's part (coreReadsBattery): no longer than its
        // battery as the game starts, which for mGBA and Genesis Plus GX is
        // the most they hold, not the game's size.
        check(coreReadsBattery(512, 131072) && coreReadsBattery(8192, 131072) &&
                  coreReadsBattery(32768, 131072) && coreReadsBattery(65536, 131072) &&
                  coreReadsBattery(131072, 131072),
              "Game Boy Advance in mGBA: every chip's save, 512 bytes to 128 KB, read in the "
              "128 KB mGBA holds until the game touches its chip");
        check(coreReadsBattery(128, 65536) && coreReadsBattery(604, 65536) &&
                  coreReadsBattery(8193, 65536) && coreReadsBattery(65536, 65536),
              "Mega Drive, Master System, Game Gear in Genesis Plus GX: a save trimmed of its "
              "last blank bytes, read in the 64 KB it holds before the first frame");
        check(coreReadsBattery(2048, 2048) && !coreReadsBattery(131088, 131072) &&
                  !coreReadsBattery(0, 131072),
              "a core's own size read; one longer than the core's, or an empty one, not");
        // The same save in two lengths (sameBattery): mGBA's 128 KB before
        // the game touches its chip, Genesis Plus GX's 64 KB before the first
        // frame, the missing end blank.
        {
            std::vector<uint8_t> chip = unmarked(8192);
            std::vector<uint8_t> padded = chip;
            padded.resize(131072, 0xFF);
            std::vector<uint8_t> written = padded;
            written[100000] = 0x5a;
            std::vector<uint8_t> changed = chip;
            changed[10] ^= 0x01;
            check(sameBattery(chip, padded) && sameBattery(padded, chip) &&
                      sameBattery(chip, chip),
                  "the same save in two lengths, the longer's end blank: the same save");
            check(!sameBattery(chip, written) && !sameBattery(changed, padded),
                  "a byte past the shorter's end, or one changed inside it: another save");
        }
        check(!takes(zipped({"a.srm", unmarked(512)}), true, form("snes9x", "snes", "M.sfc", false)),
              "a battery handed over as stored that is a zip: refused, the console converts "
              "nothing");

        // The files a core writes.
        std::vector<uint8_t> vmu(131072, 0x00);
        for (int i = 0; i < 16; ++i) vmu[255 * 512 + i] = 0x55;
        vmu[253 * 512] = 0x33;
        const OwnForm dc = form("flycast", "dc", "Ikaruga (Japan).chd", false);
        check(dc.form.options.size() == 1 && dc.form.options[0].second == "VMU A1",
              "Dreamcast is asked for one card per game");
        check(takes(answer("T38706M.A1.bin", vmu), false, dc, &out) && out == vmu,
              "Dreamcast: RomM's card under the disc's number is the game's card");
        std::vector<uint8_t> noRoot = vmu;
        noRoot[255 * 512] = 0;
        std::vector<uint8_t> noFile = vmu;
        noFile[253 * 512] = 0;
        check(!takes(answer("T38706M.A1.bin", std::vector<uint8_t>(vmu.begin(), vmu.begin() + 65536)),
                     false, dc) &&
                  !takes(answer("T38706M.A1.bin", noRoot), false, dc) &&
                  !takes(answer("T38706M.A1.bin", noFile), false, dc) &&
                  !takes(answer("T38706M.A1.bin", {}), false, dc),
              "Dreamcast: wrong size, no root mark, no file on it, empty: refused");
        const std::string format = std::string("SEGA_CD_ROM\0\1\0\0\0RAM_CARTRIDGE___", 32);
        auto brm = [&](size_t n) {
            std::vector<uint8_t> b = unmarked(n);
            std::copy(format.begin(), format.end(), b.end() - 32);
            return b;
        };
        const OwnForm scd = form("genesis_plus_gx", "segacd", "Lunar.chd", false);
        check(takes(zipped({"Lunar.brm", brm(8192)}, {"Lunar_4Mbit_cart.brm", brm(524288)}),
                    false, scd, &out),
              "Sega CD: the backup memory and the cartridge out of RomM's zip");
        std::vector<cab::ZipFile> files;
        std::string zerr;
        check(cab::readZip(out, &files, &zerr) && files.size() == 2 &&
                  files[0].relPath == "Lunar.brm" && files[1].relPath == "4Mbit_cart.brm",
              "each under the name this console's core reads it at");
        check(takes(answer("Lunar.brm", brm(8192)), false, scd, &out) && out == brm(8192),
              "Sega CD: the backup memory alone, as it is");
        check(takes(answer("Lunar_4Mbit_cart.brm", brm(524288)), false, scd, &out) &&
                  cab::readZip(out, &files, &zerr) && files.size() == 1 &&
                  files[0].relPath == "4Mbit_cart.brm",
              "Sega CD: the cartridge alone, a zip of one under its own name, never read as the "
              "backup memory");
        check(scd.form.options.size() == 2 &&
                  form("pcsx2", "ps2", "B.chd", false).form.options.size() == 1 &&
                  form("ppsspp", "psp", "", true).form.options.empty(),
              "the options a request names: Sega CD's memory and cartridge per game, PS2's card "
              "per game, none for the rest");
        check(!takes(answer("Lunar.brm", brm(16384)), false, scd) &&
                  !takes(answer("Lunar.brm", unmarked(8192)), false, scd) &&
                  !takes(answer("Lunar.brm", {}), false, scd),
              "Sega CD: wrong size, no format block, empty: refused");
        // Saturn's cartridge beside its battery (#346, step 11).
        auto cartOf = [&](size_t n, bool save) {
            std::vector<uint8_t> b(n, 0x00);
            const char* format = "BackUpRam Format";
            for (size_t i = 0; i < 512 && i < n; ++i) b[i] = static_cast<uint8_t>(format[i % 16]);
            if (save && n > 1024) b[1024] = 0x80;
            return b;
        };
        const std::vector<uint8_t> internal = marked(32768, "BackUpRam Format");
        {
            std::vector<cab::ZipFile> in;
            std::string zerr;
            check(sat.form.batteryFirst && sat.files.size() == 1 &&
                      takes(zipped({"Rally (Japan).srm", internal},
                                   {"Rally (Japan).bcr", cartOf(524288, true)}),
                            false, sat, &out) &&
                      cab::readZip(out, &in, &zerr) && in.size() == 2 &&
                      in[0].relPath == "backup.ram" && in[0].bytes == internal &&
                      in[1].relPath == "cart.ram" && in[1].bytes == cartOf(524288, true),
                  "Saturn: RomM's internal memory and a cartridge holding a save (Beetle's names, "
                  "the cartridge found by its end), a zip of both under Sigil's names");
            check(takes(zipped({"backup.ram", internal}, {"cart.ram", cartOf(524288, true)}),
                        false, sat, &out) &&
                      cab::readZip(out, &in, &zerr) && in.size() == 2 &&
                      in[1].relPath == "cart.ram" && in[1].bytes == cartOf(524288, true),
                  "Saturn: an answer under Sigil's names, read as the same two");
            check(takes(answer("Rally (Japan).bcr", cartOf(524288, true)), false, sat, &out) &&
                      cab::readZip(out, &in, &zerr) && in.size() == 1 &&
                      in[0].relPath == "cart.ram",
                  "Saturn: a cartridge alone, a zip of it alone, never read as the battery");
        }
        check(takes(zipped({"Rally.srm", internal}, {"Rally.bcr", cartOf(524288, false)}), false,
                    sat, &out) &&
                  out == internal,
              "Saturn: a formatted, empty cartridge left out; the battery alone, as it is");
        check(!takes(zipped({"Rally.srm", internal}, {"Rally.bcr", cartOf(262144, true)}), false,
                     sat) &&
                  !takes(zipped({"Rally.srm", internal}, {"Rally.bcr", unmarked(524288)}), false,
                         sat) &&
                  !takes(zipped({"Rally.srm", unmarked(32768)}, {"Rally.bcr", cartOf(524288, true)}),
                         false, sat),
              "Saturn: a cartridge of another size or with no format's name, or a battery this "
              "core does not read: refused");
        check(takes(answer("", internal), true, sat, &out) && out == internal,
              "Saturn handed over as stored: the one file is the battery");
        const OwnForm ps2 = form("pcsx2", "ps2", "Burnout 3.chd", false);
        const std::string ps2Mark = "Sony PS2 Memory Card Format ";
        check(takes(answer("Burnout 3.ps2", marked(8650752, ps2Mark)), false, ps2) &&
                  !takes(answer("Burnout 3.ps2", marked(8388608, ps2Mark)), false, ps2) &&
                  !takes(answer("Burnout 3.ps2", unmarked(8650752)), false, ps2) &&
                  !takes(answer("Burnout 3.ps2", {}), false, ps2),
              "PlayStation 2: an 8 MB card with its ECC, formatted; wrong size, no mark, "
              "empty refused");
        const OwnForm ngp = form("beetle_ngp", "neo-geo-pocket-color", "Metal Slug.ngc", false);
        check(takes(answer("", marked(272, std::string("\x53\x00", 2))), true, ngp, &out) &&
                  !takes(answer("", unmarked(272)), true, ngp) &&
                  !takes(answer("", {}), true, ngp),
              "Neo Geo Pocket, handed over as stored: the flash file's id; no id, empty refused");
        const OwnForm nds = form("melonds", "nds", "Contra 4.nds", false);
        check(takes(answer("", unmarked(512)), true, nds) &&
                  !takes(answer("", unmarked(512 + 122)), true, nds) &&
                  !takes(answer("", {}), true, nds),
              "DS: a cartridge's size; DeSmuME's 122 more bytes, empty refused");
        // Handed over as stored (no path in the emulator's folder, or asked
        // plainly): where Sigil names a difference, and for a folder, only
        // what this core made, by RomM's `may_load`.
        check(!takes(answer("", unmarked(512)), false, nds, nullptr, "desmume") &&
                  takes(answer("", unmarked(512)), false, nds, nullptr, "melonDS") &&
                  takes(answer("", unmarked(512)), false, nds, nullptr, "melonds-native") &&
                  !takes(answer("", unmarked(512)), false, nds, nullptr, "melonds", "desmume"),
              "DS handed over as stored: used only when melonDS made it, the core first");
        check(takes(answer("", unmarked(8192)), false, form("fceumm", "nes", "K.nes", false),
                    nullptr, "nestopia"),
              "NES handed over as stored: another emulator's used, Sigil names no difference");
        check(takes(answer("Contra 4.sav", unmarked(512)), false, nds, nullptr, "desmume"),
              "DS converted by RomM (a path in the emulator's folder): used, whoever made it");
        // Arcade: no other app's save, whichever emulator it names; the same
        // answer is taken by a game that is not one, so the refusal is the rule's.
        OwnForm board = form("fbneo_libretro", "arcade", "btoads.zip", false);
        board.files = catalog::saveFiles("arcade", "fbneo_libretro", "btoads.zip", true);
        const std::vector<uint8_t> nvram = unmarked(8192);
        check(takes(answer("", nvram), true, board, nullptr, "fbneo"),
              "an arcade board's file taken when the game is not marked arcade");
        board.arcade = true;
        check(!takes(answer("", nvram), true, board, nullptr, "mame2003_plus") &&
                  !takes(answer("", nvram), true, board, nullptr, "fbneo") &&
                  !takes(answer("", nvram), true, board, nullptr, "fbneo", "fbneo") &&
                  !takes(answer("", nvram), true, board),
              "arcade: another app's save refused, even one naming FinalBurn Neo");
        // What an arcade game's save is, by its emulator (#353): the first is
        // the one file that travelled before, and is all a row from before
        // save channels is.
        auto paths = [](const char* core, const char* rom) {
            std::string all;
            for (const catalog::SaveFile& f : catalog::saveFiles("arcade", core, rom, true))
                all += (all.empty() ? "" : " ") + f.path + (f.region == "srm" ? "*" : "");
            return all;
        };
        check(paths("fbneo_libretro", "19xx.zip") == "fbneo/19xx.fs* fbneo/19xx.nv fbneo/19xx.hi" &&
                  paths("mame2003_plus", "lethalen.zip") ==
                      "mame2003-plus/nvram/lethalen.nv* mame2003-plus/hi/lethalen.hi" &&
                  paths("flycast", "kofxi.zip") ==
                      "reicast/kofxi.zip.nvmem* reicast/kofxi.zip.nvmem2 reicast/kofxi.zip.eeprom "
                      "reicast/kofxi.zip.card reicast/kofxi.zip-p1.card reicast/kofxi.zip-p2.card" &&
                  paths("mame_libretro", "roadburn.zip").empty(),
              "arcade: each emulator's save files, the one from before first");
        const char* mameRoot = catalog::directorySaveRoot("mame_libretro", "arcade", "");
        auto inMame = [](const char* rel) {
            return catalog::inDirectorySave("mame_libretro", "arcade", "", rel);
        };
        check(mameRoot && std::string(mameRoot) == "mame" && inMame("nvram/kinst/nvram") &&
                  inMame("hiscore/kinst.hi") && !inMame("hiscore/plugin.cfg") &&
                  !inMame("cfg/kinst.cfg") && !inMame("cfg/default.cfg") &&
                  !inMame("diff/kinst.dif") && !inMame("diff/x.hi") && !inMame("hiscore") &&
                  !inMame("nvram"),
              "MAME 0.289: the board's memory and the scores, not settings, a disk's changes");
        // OpenBOR (#819): each game's and build's Saves/, never what AnyBOR
        // keeps for itself beside them or in them.
        const char* borRoot = catalog::directorySaveRoot("anybor", "openbor", "");
        auto inBor = [](const char* rel) {
            return catalog::inDirectorySave("anybor", "openbor", "", rel);
        };
        check(borRoot && std::string(borRoot) == "AnyBOR" &&
                  inBor("ffac/4153/Saves/ffac.sav") && inBor("ffac/4153/Saves/ffac.hi") &&
                  inBor("SOR2X_V2.3.1/7142/Saves/SOR2X.cfg") &&
                  inBor("Splatterhouse/6391-mod/Saves/data/script.txt") &&
                  !inBor("ffac/4153/Saves/.obor_peak_sparse_v2_0.txt") &&
                  !inBor("ffac/4153/Logs/OpenBorLog.txt") &&
                  !inBor("ffac/4153/ScreenShots/ffac-0001.png") &&
                  !inBor("ffac/Saves/ffac.sav") && !inBor("ffac/4153/Saves/") &&
                  !inBor("ffac/4153/Saves") && !inBor("Saves/ffac.sav") &&
                  !inBor("/4153/Saves/ffac.sav") && !inBor("ffac//Saves/ffac.sav") &&
                  catalog::emulatorTag("anybor") == std::string("anybor") &&
                  catalog::snapshotsAllowed("anybor", "openbor") &&
                  !catalog::rewindAllowed("anybor", "openbor"),
              "OpenBOR: each game's Saves/, not AnyBOR's own files; states, no rewind");
        // Triforce (#618): the cards, the board's backup and the media
        // board's memory at the top of Dolphin's `User/Triforce/`, in RomM's
        // arcade form; never what every game shares there, nor the BIOS.
        const char* triRoot = catalog::directorySaveRoot("dolphin", "triforce", "GNLE82");
        auto inTri = [](const char* rel) {
            return catalog::inDirectorySave("dolphin", "triforce", "GNLE82", rel);
        };
        const catalog::SaveForm triForm = catalog::saveForm("dolphin", "triforce");
        check(triRoot && std::string(triRoot) == "User/Triforce" && inTri("tricard_GNLE82.bin") &&
                  inTri("tricard_GVS46E_slot1.bin") && inTri("tricard_GVS46E_slot2b.bin") &&
                  inTri("tribackup_GNLE82.bin") && inTri("tridimm_GGGE6E.bin") &&
                  !inTri("tribackup_tmp_1804289383GNLE82.bin") && !inTri("trinetcfg.bin") &&
                  !inTri("trinetctrl.bin") && !inTri("triextra.bin") &&
                  !inTri("backup_GNLE82.bin") && !inTri("segaboot.gcm") &&
                  !inTri("tricard_GKPJ6E_deck.json") && !inTri("sub/tricard_GNLE82.bin") &&
                  triForm.aloneAsItIs && triForm.boardMemory &&
                  !catalog::snapshotsAllowed("dolphin", "triforce"),
              "Triforce: a player's cards and the boards' memory, one file as it is, no states");
        // GameCube and Wii in that same core have states (#872), under the
        // name their saves already have, with no rewind and no fast forward.
        for (const char* slug : {"ngc", "wii"})
            check(catalog::snapshotsAllowed("dolphin", slug) &&
                      !catalog::rewindAllowed("dolphin", slug) &&
                      !catalog::fastForwardAllowed("dolphin", slug) &&
                      catalog::emulatorTag("dolphin") == std::string("dolphin") &&
                      catalog::saveTag("dolphin") == std::string("dolphin"),
                  (std::string(slug) + ": states, no rewind, no fast forward").c_str());
        check(catalog::snapshotsAllowed("pcsx2", "ps2") &&
                  !catalog::rewindAllowed("pcsx2", "ps2") &&
                  !catalog::fastForwardAllowed("pcsx2", "ps2") &&
                  catalog::emulatorTag("pcsx2") == std::string("pcsx2") &&
                  catalog::saveTag("pcsx2") == std::string("pcsx2"),
              "ps2: states, no rewind, no fast forward");
        check(catalog::fastForwardAllowed("azahar", "3ds") &&
                  !catalog::fastForwardAllowed("dolphin", "triforce"),
              "fast forward stays on the 3DS, and off Triforce");
        const catalog::SaveForm gcForm = catalog::saveForm("dolphin", "ngc");
        const char* gcRoot = catalog::directorySaveRoot("dolphin", "ngc", "47414C45");
        check(!gcForm.aloneAsItIs && !gcForm.boardMemory && gcRoot &&
                  std::string(gcRoot) == "User/GC/USA/Card A",
              "and GameCube's saves in the same core as before");
        const catalog::FirmwareAliases triBoot = catalog::firmwareAliases("triforce", "Triforce");
        check(catalog::needsBios("triforce") && triBoot.sizeBytes == 2097152 &&
                  triBoot.names.size() == 1 && std::string(triBoot.names[0]) == "segaboot.gcm" &&
                  !triBoot.subDir && !catalog::needsBios("ngc"),
              "Triforce needs segaboot.gcm, 2 MB, under the name the core opens");
        check(!catalog::directorySaveRoot("fbneo_libretro", "arcade", "") &&
                  !catalog::directorySaveRoot("flycast", "arcade", ""),
              "no other arcade core's save is a folder");
        auto bare = [](const std::vector<catalog::SaveFile>& files, const char* name) {
            const catalog::SaveFile* f = catalog::bareFile(files, name);
            return f ? f->path : std::string("none");
        };
        const auto neo = catalog::saveFiles("arcade", "fbneo_libretro", "19xx.zip", true);
        const auto cd = catalog::saveFiles("segacd", "genesis_plus_gx", "Lunar.chd", false);
        const auto rally = catalog::saveFiles("saturn", "beetle_saturn", "Rally.chd", false);
        check(bare(neo, "19xx [2026-11-25_18-00-00].nv") == "fbneo/19xx.nv" &&
                  bare(neo, "19xx.hi") == "fbneo/19xx.hi" &&
                  bare(neo, "19xx (Cabinet).srm") == "fbneo/19xx.fs" &&
                  bare(neo, "19xx") == "fbneo/19xx.fs" && bare(neo, "") == "fbneo/19xx.fs" &&
                  bare(cd, "Lunar.brm") == "Lunar.brm" && bare(cd, "Lunar.srm") == "Lunar.brm" &&
                  bare(rally, "Rally.bcr") == "none" && bare(rally, "Rally.srm") == "none" &&
                  bare({}, "x.srm") == "none",
              "a save that is one file: the file its name ends as, else the first, never a "
              "cartridge");
        const OwnForm opera = form("opera", "3do", "Gex.chd", false);
        const std::string label("\x01\x5a\x5a\x5a\x5a\x5a", 6);
        check(takes(answer("", marked(32768, label)), true, opera) &&
                  !takes(answer("", marked(16384, label)), true, opera) &&
                  !takes(answer("", unmarked(32768)), true, opera) &&
                  !takes(answer("", {}), true, opera),
              "3DO: 32 KB with Opera's volume label; wrong size, no label, empty refused");

        // Folders: RomM's paths under the emulator's own save folder.
        auto sfo = [&](size_t n) { return marked(n, std::string("\0PSF", 4)); };
        const OwnForm psp = form("ppsspp", "psp", "", true);
        check(takes(zipped({"PSP/SAVEDATA/ULUS10002LUMINES/PARAM.SFO", sfo(4912)},
                            {"PSP/SAVEDATA/ULUS10002LUMINES/DATA.BIN", unmarked(64)}),
                    false, psp, &out) &&
                  cab::readZip(out, &files, &zerr) && files.size() == 2 &&
                  files[0].relPath == "ULUS10002LUMINES/PARAM.SFO",
              "PSP: the save folders under PSP/SAVEDATA, as this console's zip has them");
        check(!takes(zipped({"PSP/SAVEDATA/ULUS10002LUMINES/PARAM.SFO", unmarked(4912)}),
                     false, psp) &&
                  !takes(zipped({"elsewhere/PARAM.SFO", sfo(4912)}), false, psp) &&
                  !takes(answer("", {}), false, psp),
              "PSP: a PARAM.SFO without its mark, a file outside PSP/SAVEDATA, empty: refused");
        const OwnForm gc = form("dolphin", "ngc", "", true);
        std::vector<uint8_t> gci = unmarked(64 + 8192 * 4);
        gci[0] = 'G'; gci[1] = 'I'; gci[2] = 'K'; gci[3] = 'E';
        check(takes(answer("User/GC/USA/Card A/70-GIKE-ikaruga_save_data.gci", gci), false, gc,
                    &out) &&
                  cab::readZip(out, &files, &zerr) && files.size() == 1 &&
                  files[0].relPath == "70-GIKE-ikaruga_save_data.gci",
              "GameCube: RomM's one .gci, as a zip of the folder's files");
        std::vector<uint8_t> noCode = gci;
        noCode[0] = 0xFF;
        check(!takes(answer("User/GC/USA/Card A/x.gci", std::vector<uint8_t>(gci.begin(), gci.end() - 100)),
                     false, gc) &&
                  !takes(answer("User/GC/USA/Card A/x.gci", noCode), false, gc) &&
                  !takes(answer("User/GC/USA/Card A/x.gci", {}), false, gc),
              "GameCube: no whole blocks, no game's code, empty: refused");
        const OwnForm wiiForm = form("dolphin", "wii", "", true);
        check(takes(zipped({"User/Wii/title/00010001/57545245/data/savefile.dat", unmarked(512)}),
                    false, wiiForm) &&
                  !takes(zipped({"User/Wii/title/00010001/57545245/content/x.app", unmarked(512)}),
                         false, wiiForm) &&
                  !takes(answer("", {}), false, wiiForm),
              "Wii: a title's data folder; anything else, empty: refused");
        const std::string sd(32, '0');
        const OwnForm n3ds = form("azahar", "3ds", "", true);
        check(takes(zipped({"sdmc/Nintendo 3DS/" + sd + "/" + sd +
                                 "/title/00040000/00049000/data/00000001/n640.sav",
                             unmarked(428)}),
                    false, n3ds) &&
                  !takes(zipped({"sdmc/Nintendo 3DS/" + sd + "/n640.sav", unmarked(428)}), false,
                         n3ds) &&
                  !takes(answer("", {}), false, n3ds),
              "3DS: a title's save on the SD card; anything else, empty: refused");
        // Switch is converted on the console, not by RomM: switchsave.h, and
        // its rows under "Switch saves through Sigil" below.
        const OwnForm x360 = form("xenia", "xbox360", "", true);
        check(!takes(zipped({"0000000000000000/4D5307E6/00000001/save", unmarked(64)}), true,
                     x360, nullptr, "Xbox 360 web") &&
                  takes(zipped({"0000000000000000/4D5307E6/00000001/save", unmarked(64)}), true,
                        x360, nullptr, "Xenia"),
              "a folder handed over as stored: only one this emulator made, as it is");
        const OwnForm wiiu = form("cemu", "wiiu", "", true);
        check(takes(zipped({"mlc01/usr/save/00050000/1016e100/user/80000001/saveData.bin",
                             unmarked(64)},
                            {"mlc01/usr/save/00050000/1016e100/meta/meta.xml", unmarked(64)}),
                    false, wiiu) &&
                  !takes(zipped({"mlc01/usr/save/00050000/1016e100/x.bin", unmarked(64)}),
                         false, wiiu) &&
                  !takes(answer("", {}), false, wiiu),
              "Wii U: a title's user and meta folders; anything else, empty: refused");
        const OwnForm ps3 = form("rpcs3", "ps3", "", true);
        check(takes(zipped({"dev_hdd0/home/00000001/savedata/NPUB30046-SAVE/PARAM.SFO", sfo(64)}),
                    false, ps3) &&
                  !takes(zipped({"dev_hdd0/home/00000001/savedata/NPUB30046-SAVE/PARAM.SFO",
                                  unmarked(64)}),
                         false, ps3) &&
                  !takes(answer("", {}), false, ps3),
              "PS3: save folders with PARAM.SFO; one without its mark, empty: refused");
        const OwnForm vita = form("vita3k", "psvita", "", true);
        check(takes(zipped({"ux0/user/00/savedata/PCSE00640/sdslot.dat", unmarked(64)}), false,
                    vita) &&
                  !takes(zipped({"ux0/user/00/sdslot.dat", unmarked(64)}), false, vita) &&
                  !takes(answer("", {}), false, vita),
              "PS Vita: the game's save folders; anything else, empty: refused");
        const OwnForm ps4 = form("shadps4", "ps4", "", true);
        check(ps4.tag == "shadps4" && !catalog::snapshotsAllowed("shadps4", "ps4") &&
                  takes(zipped({"1000/savedata/CUSA00005/SAVE/data.bin", unmarked(64)},
                               {"1001/savedata/CUSA00005/SAVE/sce_sys/param.sfo", sfo(64)}),
                        true, ps4, nullptr, "shadPS4", "shadps4") &&
                  !takes(zipped({"1000/trophy/CUSA00005/trop.xml", unmarked(64)}), true, ps4,
                         nullptr, "shadPS4", "shadps4") &&
                  !takes(answer("", {}), true, ps4, nullptr, "shadPS4", "shadps4"),
              "PS4: its people's save folders, and no state; trophies, empty: refused");
    }

    // ANOTHER APP'S SAVE IN NO CHANNEL, PUT IN PLACE (#346, step 8): the
    // pill, no snapshot held, its row left as it is; and a start whose
    // newest could not be used saying so.
    std::printf("\nanother app's save at a start\n");
    {
        SaveFetch f;
        f.romId = 990;
        f.asked = f.listed = true;
        f.mark = savemirror::mark();
        f.pick.from = savepick::Pick::From::OtherRow;
        f.pick.other = true;
        f.pick.madeElsewhere = true;
        f.pick.row.id = 77;
        f.pick.row.fileName = "Game.srm";
        f.pick.row.emulator = "sameboy";
        f.picked = theirs;
        f.converted = true;
        catalog::SaveFile spec;
        spec.path = "kof98.fs";
        const std::string dir = storage::savesDir(u, "FBNEO", 990, "fbneo");
        StartNotes n;
        restoreFileSaves({spec}, "kof98", dir, "fbneo-native", f, &n);
        GameSession sess;
        sess.romId = 990;
        sess.saveTag = "fbneo-native";
        const bool pill = noteStart(f, n, u, &sess);
        savemirror::Held held;
        check(cab::readBytes(dir + "/kof98.fs") == theirs && n.tookPick && pill &&
                  !sess.couldNotUseNewest && sess.startSnapshotId == 0 &&
                  !savemirror::getHeld(u, 990, &held) && !cache::isPushOwed(u, 990),
              "another app's save in no channel: in place, with the pill; nothing held, its "
              "row left as it is");
        SaveFetch g;
        g.romId = 990;
        g.asked = g.listed = true;
        g.mark = savemirror::mark();
        g.pick.couldNotUseNewest = true;
        GameSession again;
        again.romId = 990;
        check(!noteStart(g, StartNotes{}, u, &again) && again.couldNotUseNewest,
              "one that could not be used: the console's own stands, and the session says so "
              "(\"Couldn't use the newest save\")");
        romm::SaveAnswer blank;
        blank.status = 422;
        blank.error = "NOT_FOUND";
        check(holdsNoneOfTheGame(blank),
              "RomM's 422 NOT_FOUND for another app's save (Sigil: a unit holding none of the "
              "game's saves, as a blank memory card): it holds none of this game's saves");
        romm::SaveAnswer damaged = blank;
        damaged.error = "DAMAGED";
        romm::SaveAnswer gone;
        gone.status = 404;
        gone.error = "NOT_FOUND";
        check(!holdsNoneOfTheGame(damaged) && !holdsNoneOfTheGame(gone),
              "any other refusal (a damaged card; a save RomM no longer has): one it could not "
              "use");
    }

    // A BATTERY'S SAVE AND ITS CLOCK AS A START READS THEM (#346, step 11;
    // saves.h, batteryParts and clockToSet), with no core.
    std::printf("\na battery's save, its clock and its cartridge\n");
    {
        BatteryParts parts;
        std::string why;
        const std::vector<uint8_t> clock = bytesOf("clock 8", 8);
        check(batteryParts(own, &parts, &why) && !parts.zipped && parts.battery == own &&
                  parts.clock.empty(),
              "a battery alone, as it is, with no clock");
        std::vector<uint8_t> zip;
        cab::zipFiles({{"Game.srm", own}, {"Game.rtc", clock}, {"Game.bcr", theirs}}, &zip, &why);
        check(batteryParts(zip, &parts, &why) && parts.zipped && parts.battery == own &&
                  parts.clock == clock,
              "a zip: the battery by `.srm`, the clock by `.rtc`, the cartridge left to the "
              "file restores");
        cab::zipFiles({{"backup.ram", own}, {"cart.ram", theirs}}, &zip, &why);
        check(batteryParts(zip, &parts, &why) && parts.zipped && parts.battery == own &&
                  parts.clock.empty(),
              "a zip under Sigil's names: the battery by `backup.ram`");
        cab::zipFiles({{"Game.bcr", theirs}}, &zip, &why);
        check(batteryParts(zip, &parts, &why) && parts.zipped && parts.battery.empty(),
              "a zip with no `.srm` holds no battery");
        const std::vector<uint8_t> mine = bytesOf("this console's clock", 8);
        const std::vector<uint8_t> none;
        check(clockToSet(clock, mine, 8, true) == &clock,
              "RomM's battery put in place, not what this console had: its clock with it");
        check(clockToSet(clock, mine, 8, false) == &mine,
              "RomM's battery is what this console had: this console's own clock, which a "
              "change to the clock alone left");
        check(clockToSet(clock, none, 8, false) == &clock,
              "this console keeps no clock: RomM's");
        check(clockToSet(none, mine, 8, true) == &mine,
              "a save that carries no clock leaves this console's as it is");
        check(clockToSet(bytesOf("x", 16), mine, 8, true) == &mine &&
                  clockToSet(bytesOf("x", 16), bytesOf("y", 4), 8, true) == nullptr &&
                  clockToSet(clock, mine, 0, true) == nullptr,
              "a clock of another size is none this core keeps; a core with no clock sets none");
        const catalog::SaveForm gbForm = catalog::saveForm("gambatte", "gbc");
        const catalog::SaveForm satForm = catalog::saveForm("beetle_saturn", "saturn");
        check(gbForm.clock && !gbForm.batteryFirst && satForm.batteryFirst && !satForm.clock &&
                  !catalog::saveForm("snes9x", "snes").clock &&
                  !catalog::saveForm("mgba", "gba").clock &&
                  catalog::saveFiles("gb", "gambatte", "Pokemon Gold.gbc", false).empty(),
              "the clock travels for Gambatte only, Saturn's battery comes first; no other "
              "system's changes");
    }

    // RomM'S SHAPE FOR WII AND 3DS ZIPS (dirsave.h, ZipShape): Sigil's, and
    // the folder's own read back from either.
    std::printf("\nSigil's shape for Wii and 3DS saves\n");
    {
        using cab::ZipShape;
        const std::vector<cab::ZipFile> wiiTree = {{"00010001/57545245/data/banner.bin", {1}},
                                                    {"00010001/57545245/data/savefile.dat", {2}}};
        const std::vector<cab::ZipFile> wiiUnit = cab::toZipShape(ZipShape::Wii, wiiTree);
        check(wiiUnit.size() == 2 && wiiUnit[0].relPath == "57545245/data/banner.bin",
              "Wii: a push holds <title>/data/..., without the kind folder above it");
        check(cab::fromZipShape(ZipShape::Wii, "00010001", wiiUnit)[1].relPath ==
                  "00010001/57545245/data/savefile.dat",
              "and a start puts it back under the title's kind");
        check(cab::fromZipShape(ZipShape::Wii, "00010000", wiiTree)[0].relPath ==
                  wiiTree[0].relPath,
              "a zip in the folder's own shape, from before, is read as it is");
        const std::string sd(32, '0');
        const std::vector<cab::ZipFile> tree = {
            {sd + "/" + sd + "/title/00040000/00049000/data/00000001.metadata", {1}},
            {sd + "/" + sd + "/title/00040000/00049000/data/00000001/n640.sav", {2}},
            {sd + "/" + sd + "/extdata/00000000/00000490/user/x.dat", {3}}};
        const std::vector<cab::ZipFile> unit = cab::toZipShape(ZipShape::ThreeDS, tree);
        check(unit.size() == 3 && unit[0].relPath == "00040000/00049000/data/00000001.metadata" &&
                  unit[2].relPath == "00040000/00049000/extdata/user/x.dat",
              "3DS: a push holds <high>/<low>/data/... and the title's extra data");
        const std::vector<cab::ZipFile> back = cab::fromZipShape(ZipShape::ThreeDS, "", unit);
        check(back.size() == 3 && back[1].relPath == tree[1].relPath &&
                  back[2].relPath == tree[2].relPath,
              "and a start puts both back on the SD card");
        std::vector<cab::ZipFile> stray = tree;
        stray.push_back({sd + "/" + sd + "/extdata/00048000/f000000b/x", {4}});
        check(cab::toZipShape(ZipShape::ThreeDS, stray)[0].relPath == stray[0].relPath,
              "a 3DS save with a file Sigil's shape has no place for travels as the folder is, "
              "nothing left out");
        check(cab::fromZipShape(ZipShape::ThreeDS, "", tree)[0].relPath == tree[0].relPath,
              "a 3DS zip from before is read as it is");
        check(zipShapeOf("dolphin", "wii", "52474C45") == ZipShape::Wii &&
                  zipShapeOf("azahar", "3ds", "") == ZipShape::ThreeDS &&
                  zipShapeOf("eden", "switch", "") == ZipShape::Switch &&
                  zipShapeOf("ppsspp", "psp", "") == ZipShape::Folder,
              "which systems' zips take Sigil's shape: Wii, 3DS and Switch");
    }

    // THE FOLDER A WII SAVE GOES IN (#881; wii::saveKind), on discs written
    // here, and the save put back in the wrong one before it.
    std::printf("\na Wii save's folder, off the disc\n");
    {
        using cab::ZipShape;
        using Bytes = std::vector<uint8_t>;
        const std::string dir = std::string(root) + "/wii";
        const std::string channelDisc = dir + "/plus.iso", plainDisc = dir + "/plain.iso";
        const std::string unread = dir + "/unread.gcz";
        cab::writeBytes(channelDisc, wiiDisc("RFPE01", 0x00010004));
        cab::writeBytes(plainDisc, wiiDisc("RGLE01", 0x00010000));
        cab::writeBytes(unread, Bytes(4096, 0x5a));
        const std::string id = "52465045", code = "52465045";
        const std::string none = dir + "/none";
        check(wii::saveKind(id, channelDisc, none) == "00010004" &&
                  wii::saveKind("52474C45", plainDisc, none) == "00010000" &&
                  wii::saveKind("0001000157545245", unread, none) == "00010001",
              "a disc that installs a channel, any other disc, WiiWare: each its own");
        const std::string made = dir + "/made";
        cab::writeBytes(made + "/00010004/" + code + "/content/title.tmd", Bytes{1});
        check(wii::saveKind(id, unread, made) == "00010004" &&
                  wii::saveKind(id, unread, none) == "00010000",
              "a file it cannot read: the folder Dolphin made here, else the usual one");

        // A console's folder for the game, `right` as Dolphin made it.
        const int wiiGame = 881;
        const Bytes older = {1, 1}, newer = {2, 2, 2}, banner = {7};
        auto put = [&](const std::string& titles, const char* kind, const Bytes& save, bool tmd) {
            const std::string at = titles + "/" + kind + "/" + code;
            if (tmd) cab::writeBytes(at + "/content/title.tmd", Bytes{1});
            cab::writeBytes(at + "/data/FitPlus0.dat", save);
            cab::writeBytes(at + "/data/banner.bin", banner);
        };
        auto saveIn = [&](const std::string& titles, const char* kind) {
            return cab::readBytes(titles + "/" + kind + "/" + code + "/data/FitPlus0.dat");
        };
        auto zipOf = [&](const std::string& path) {
            std::vector<cab::ZipFile> files;
            std::string e;
            cab::readZip(cab::readBytes(path), &files, &e);
            return files;
        };
        std::string zerr;

        // 1. The stuck console: both folders, and an owed zip of both.
        const std::string stuck = dir + "/stuck", titles = stuck + "/User/Wii/title";
        put(titles, "00010000", older, false);
        put(titles, "00010004", newer, true);
        Bytes doubled;
        cab::zipFiles({{code + "/data/FitPlus0.dat", older}, {code + "/data/banner.bin", banner},
                       {code + "/data/FitPlus0.dat", newer}, {code + "/data/banner.bin", banner}},
                      &doubled, &zerr);
        cache::OwedPush owed;
        owed.romId = wiiGame;
        owed.hasSave = true;
        owed.savePath = stuck + "/Wii Fit Plus.zip";
        owed.saveName = "Wii Fit Plus.zip";
        cab::writeBytes(owed.savePath, doubled);
        cache::markPushOwed(u, owed, static_cast<int64_t>(doubled.size()));
        check(zipOf(owed.savePath).size() == 4, "the stuck zip names each file twice");
        setStrayWiiSaveAside(u, wiiGame, stuck, titles, id, "00010004");
        const std::vector<cab::ZipFile> again = zipOf(owed.savePath);
        bool right = again.size() == 2;
        for (const cab::ZipFile& f : again)
            if (f.relPath == code + "/data/FitPlus0.dat") right = right && f.bytes == newer;
        check(right && cache::isPushOwed(u, wiiGame),
              "it is made again from the game's own folder, and is still owed");
        check(saveIn(titles, "00010004") == newer && !exists(titles + "/00010000/" + code) &&
                  cab::readBytes(stuck + "/wrong-wii-folder/00010000/" + code +
                                 "/data/FitPlus0.dat") == older,
              "the game's save is untouched, and the stray is set aside whole");
        put(titles, "00010000", older, false);
        setStrayWiiSaveAside(u, wiiGame, stuck, titles, id, "00010004");
        check(exists(stuck + "/wrong-wii-folder/00010000/" + code + "/data/FitPlus0.dat") &&
                  exists(stuck + "/wrong-wii-folder/00010000/" + code + "-2/data/FitPlus0.dat"),
              "a second stray does not replace the first");

        // 2. Only the stray: a second console that never saved.
        const std::string second = dir + "/second", titles2 = second + "/User/Wii/title";
        put(titles2, "00010000", older, false);
        setStrayWiiSaveAside(u, wiiGame + 1, second, titles2, id, "00010004");
        check(saveIn(titles2, "00010004") == older && !exists(titles2 + "/00010000/" + code),
              "a stray that is the only save goes where the game reads it");

        // 3. A folder Dolphin made is never moved, whatever the kind says.
        const std::string own2 = dir + "/own", titles3 = own2 + "/User/Wii/title";
        put(titles3, "00010000", newer, true);
        setStrayWiiSaveAside(u, wiiGame + 2, own2, titles3, id, "00010004");
        check(saveIn(titles3, "00010000") == newer && !exists(own2 + "/wrong-wii-folder"),
              "a folder Dolphin made stays where it is");

        // 4. Two folders still there: no name twice, and nothing left out.
        const std::vector<cab::ZipFile> two = cab::toZipShape(
            ZipShape::Wii, {{"00010000/" + code + "/data/a", older}, {"00010004/" + code + "/data/a", newer}});
        check(two.size() == 2 && two[0].relPath != two[1].relPath,
              "a push never names a file twice");

        // 5. Restore, play, send, and restore on a fresh console.
        auto unitOf = [&](const Bytes& save) {
            Bytes z;
            cab::zipFiles({{code + "/data/FitPlus0.dat", save}, {code + "/data/banner.bin", banner}},
                          &z, &zerr);
            return z;
        };
        const std::string con = dir + "/con", conTitles = con + "/User/Wii/title";
        const std::string kind = wii::saveKind(id, channelDisc, conTitles);
        StartNotes sn;
        restoreDirSave(fromChannel(51, unitOf(older), true), "dolphin", conTitles, "Fit",
                       std::string(), &sn, ZipShape::Wii, kind);
        check(saveIn(conTitles, "00010004") == older && !exists(conTitles + "/00010000"),
              "a start puts RomM's save where the game reads it");
        GameSession leaving;
        leaving.title = "Fit";
        leaving.saveDir = con;
        leaving.dirSaveRoot = conTitles;
        leaving.dirSaveCore = "dolphin";
        leaving.dirSavePlatform = "wii";
        leaving.dirSaveTitleId = id;
        leaving.dirAtLaunch = listDirSave(leaving);
        cab::writeBytes(conTitles + "/00010004/" + code + "/data/FitPlus0.dat", newer);
        cab::writeBytes(conTitles + "/00010004/" + code + "/content/title.tmd", Bytes{1});
        syncDirSave(leaving);
        const std::vector<cab::ZipFile> sent = zipOf(con + "/Fit.zip");
        std::set<std::string> names;
        for (const cab::ZipFile& f : sent) names.insert(f.relPath);
        check(leaving.saveChanged && names.size() == sent.size() &&
                  names.count(code + "/data/FitPlus0.dat") == 1,
              "leaving sends the new save, each file once");
        const std::string fresh = dir + "/fresh/User/Wii/title";
        StartNotes fn;
        restoreDirSave(fromChannel(52, cab::readBytes(con + "/Fit.zip"), true), "dolphin", fresh,
                       "Fit", std::string(), &fn, ZipShape::Wii,
                       wii::saveKind(id, channelDisc, fresh));
        check(saveIn(fresh, "00010004") == newer, "and a fresh console opens with that progress");
    }

    // SWITCH SAVES THROUGH SIGIL (switchsave.h; the Switch step of #346): the
    // console's push in Sigil's unit, the device's save with it, held to the
    // pinned Sigil's own collect; another app's save put in Eden's form by
    // Sigil, and only this game's; the game's ID read.
    std::printf("\nSwitch saves through Sigil\n");
    {
        using cab::ZipShape;
        const std::string me = catalog::saveForm("eden", "switch").profile;
        const std::string device(32, '0');
        const std::string other = "DCBBA091F26FED8D81F84676E37C281C";
        const std::string game = "0100AC10085CE000";
        const std::string island = "01006F8002326000";   // Animal Crossing: New Horizons
        const std::vector<cab::ZipFile> tree = {
            {me + "/" + game + "/main.dat", {1, 2, 3}},
            {me + "/" + game + "/sub/slot1.dat", {4}},
            {me + "/" + game + "/.yuzu_save_size", {8, 0, 0, 0}},
            {device + "/" + game + "/island.dat", {5, 6}},
            {other + "/" + game + "/old.dat", {7}}};
        const std::vector<cab::ZipFile> unit = cab::toZipShape(ZipShape::Switch, tree, me);
        std::map<std::string, std::vector<uint8_t>> mine;
        for (const cab::ZipFile& f : unit) mine[f.relPath] = f.bytes;
        check(mine.size() == 3 && mine.count(game + "/main.dat") &&
                  mine.count(game + "/sub/slot1.dat") &&
                  mine.count("device/" + game + "/island.dat"),
              "a push holds <title>/... and the device's device/<title>/..., without Eden's "
              "folders above them, the size file or another profile's saves");
        check(mine == sigilsUnit(tree, me, game),
              "the push is the pinned Sigil's own unit of the same saves, name for name and "
              "byte for byte");
        const std::vector<cab::ZipFile> back = cab::fromZipShape(ZipShape::Switch, me, unit);
        bool placed = back.size() == unit.size();
        for (const cab::ZipFile& f : back)
            placed = placed && (f.relPath.compare(0, 33, me + "/") == 0 ||
                                f.relPath == device + "/" + game + "/island.dat");
        check(placed, "and a start puts the profile's under Eden's profile, the device's "
                      "under the folder every profile shares");
        const std::vector<cab::ZipFile> before =
            cab::fromZipShape(ZipShape::Switch, me, {{game + "/main.dat", {1}}, {"stray.bin", {2}}});
        check(before.size() == 2 && before[0].relPath == me + "/" + game + "/main.dat" &&
                  before[1].relPath == me + "/stray.bin",
              "a Switch zip from before goes under the profile, a file beside its title folders "
              "too, as it was unpacked before");
        check(cab::inSwitchUnit(me, me + "/" + game + "/a") &&
                  cab::inSwitchUnit(me, device + "/" + game + "/a") &&
                  !cab::inSwitchUnit(me, other + "/" + game + "/a") &&
                  !cab::inSwitchUnit(me, me + "/" + game + "/.citron_save_size") &&
                  !cab::inSwitchUnit(me, me + "/notatitle/a") && !cab::inSwitchUnit("", game),
              "which files are the save: the profile's and the device's, never a size file");

        // Another app's save, as RomM stores it.
        const switchsave::Game g{game, game};
        std::vector<cab::ZipFile> got;
        std::string why;
        std::vector<uint8_t> argosy;
        std::string zerr;
        cab::zipFiles({{game + "/main.dat", {9, 9}}}, &argosy, &zerr);
        check(switchsave::fromOtherApp(argosy, g, "game.nsp", me, &got, &why) &&
                  got.size() == 1 && got[0].relPath == game + "/main.dat" &&
                  got[0].bytes == std::vector<uint8_t>({9, 9}),
              "another app's unit (Argosy's and Ludo's shape) comes back in the console's");
        std::vector<uint8_t> both;
        cab::zipFiles({{game + "/main.dat", {9}}, {"device/" + game + "/island.dat", {8}}}, &both,
                      &zerr);
        check(switchsave::fromOtherApp(both, g, "game.nsp", me, &got, &why) && got.size() == 2 &&
                  (got[0].relPath == "device/" + game + "/island.dat" ||
                   got[1].relPath == "device/" + game + "/island.dat"),
              "with its device save");
        std::vector<uint8_t> elsewhere;
        cab::zipFiles({{"0100F2C0115B6000/main.dat", {9}}}, &elsewhere, &zerr);
        // A zip with no files: its end record alone.
        std::vector<uint8_t> noFiles = {'P', 'K', 5, 6};
        noFiles.resize(22, 0);
        check(!switchsave::fromOtherApp(elsewhere, g, "game.nsp", me, &got, &why) &&
                  !switchsave::fromOtherApp({}, g, "game.nsp", me, &got, &why) &&
                  !switchsave::fromOtherApp(noFiles, g, "game.nsp", me, &got, &why),
              "another game's save, an empty zip, or nothing: refused");
        std::vector<uint8_t> oldIsland;
        cab::zipFiles({{island + "/main.dat", {7}}}, &oldIsland, &zerr);
        check(switchsave::fromOtherApp(oldIsland, {island, island}, "game.nsp", me, &got, &why) &&
                  got.size() == 1 && got[0].relPath == "device/" + island + "/main.dat",
              "Animal Crossing's island as Argosy sent it before Sigil, <title>/..., goes to "
              "the device's folder, as Sigil places it");

        // A start and a leave, through the folder save's own paths.
        const std::string saves = std::string(root) + "/switch-saves";
        std::vector<uint8_t> unitZip;
        cab::zipFiles(unit, &unitZip, &zerr);
        const SaveFetch sf = fromChannel(41, unitZip, true);
        StartNotes sn;
        restoreDirSave(sf, "eden", saves, "Game", std::string(), &sn, ZipShape::Switch, me);
        check(cab::readBytes(saves + "/" + me + "/" + game + "/main.dat") ==
                      std::vector<uint8_t>({1, 2, 3}) &&
                  cab::readBytes(saves + "/" + device + "/" + game + "/island.dat") ==
                      std::vector<uint8_t>({5, 6}),
              "a start unpacks the unit into Eden's profile and the device's folders");
        cab::writeBytes(saves + "/" + me + "/" + game + "/.yuzu_save_size",
                        std::vector<uint8_t>({8, 0, 0, 0}));
        cab::writeBytes(saves + "/" + other + "/" + game + "/old.dat", std::vector<uint8_t>({7}));
        GameSession leaving;
        leaving.title = "Game";
        leaving.saveDir = saves + "-zip";
        storage::makeDirs(leaving.saveDir);
        leaving.dirSaveRoot = saves;
        leaving.dirSaveCore = "eden";
        leaving.dirSavePlatform = "switch";
        leaving.dirSaveProfile = me;
        syncDirSave(leaving);
        std::vector<cab::ZipFile> sent;
        std::map<std::string, std::vector<uint8_t>> sentByName;
        if (cab::readZip(cab::readBytes(leaving.saveDir + "/Game.zip"), &sent, &zerr))
            for (cab::ZipFile& f : sent) sentByName[f.relPath] = std::move(f.bytes);
        check(leaving.saveChanged && sentByName == mine,
              "and leaving sends that unit back, name for name: the size file and another "
              "profile's saves stay on the console");
        leaving.saveChanged = false;
        cab::writeBytes(saves + "/" + me + "/" + game + "/.yuzu_save_size",
                        std::vector<uint8_t>({9, 0, 0, 0}));
        cab::writeBytes(saves + "/" + other + "/" + game + "/old.dat", std::vector<uint8_t>({6}));
        syncDirSave(leaving);
        check(!leaving.saveChanged,
              "a game that changed only a size file, or another profile's folder, saved nothing");

        // The game's ID: with no keys, from a name that carries it.
        char dir[] = "/tmp/cabinetos-switch-XXXXXX";
        if (mkdtemp(dir)) {
            const std::string named = std::string(dir) + "/Game [" + game + "][v0].nsp";
            const std::string plain = std::string(dir) + "/Game.nsp";
            cab::writeBytes(named, std::vector<uint8_t>(4096, 0x5a));
            cab::writeBytes(plain, std::vector<uint8_t>(4096, 0x5a));
            switchsave::Game read;
            check(switchsave::readGame(named, "", &read, &why) && read.titleId == game &&
                      read.saveId == game && !switchsave::readGame(plain, "", &read, &why),
                  "the game's ID: a dump Sigil cannot open gives the one in its name, else none");
            std::remove(named.c_str());
            std::remove(plain.c_str());
            ::rmdir(dir);
        }
    }
    std::printf("\n%s\n", failures ? "FAILED" : "passed");
    return failures ? 1 : 0;
}
