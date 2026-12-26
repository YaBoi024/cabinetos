// `--kinect-people-test` (#890): everybody in a Kinect game (kinectpeople.h)
// and their avatars (x360avatar.h), in a scratch root with made-up people,
// saves and profiles. No emulator, no Kinect and no server: what RomM would
// have answered is handed over, what the game would write is written, and what
// would go up is read off the owed pushes.

#include "kinectpeople.h"

#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>

#include "accounts.h"
#include "cache.h"
#include "dirsave.h"
#include "fileio.h"
#include "guest.h"
#include "savemirror.h"
#include "savepush.h"
#include "storage.h"
#include "uploader.h"
#include "x360avatar.h"
#include "x360profile.h"

namespace kinectpeople {
namespace {

using Bytes = std::vector<uint8_t>;

constexpr int kRom = 60, kEditor = 61;
constexpr char kPlatform[] = "Xbox 360", kCore[] = "xenia-kinect", kTag[] = "xenia";
constexpr char kShared[] = "0000000000000000";

void put(Bytes* b, uint64_t v, int n) {
    for (int i = n - 1; i >= 0; --i) b->push_back(static_cast<uint8_t>(v >> (8 * i)));
}

struct Entry {
    uint16_t section;
    uint64_t id;
    Bytes data;
};
// A dashboard file with these entries, as the emulator's is: tables of 512,
// and here a hole between the entries' bytes, as a rewritten one has.
Bytes gpdOf(const std::vector<Entry>& entries) {
    Bytes b, data;
    put(&b, 0x58444246, 4);
    for (const uint32_t v : {0x10000u, 512u, static_cast<uint32_t>(entries.size()), 512u, 1u})
        put(&b, v, 4);
    for (const Entry& e : entries) {
        data.resize(data.size() + 16, 0xEE);
        put(&b, e.section, 2);
        put(&b, e.id, 8);
        put(&b, data.size(), 4);
        put(&b, e.data.size(), 4);
        data.insert(data.end(), e.data.begin(), e.data.end());
    }
    b.resize(24 + 512 * 18);
    put(&b, data.size(), 4);
    put(&b, 0xFFFFFFFF, 4);
    b.resize(24 + 512 * 18 + 512 * 8);
    b.insert(b.end(), data.begin(), data.end());
    return b;
}
Entry avatarOf(uint8_t look) {
    Entry e{3, 0x63E80044, {}};
    put(&e.data, 0x63E80044, 4);
    put(&e.data, 0, 4);
    put(&e.data, 6, 1);
    put(&e.data, 0, 7);
    put(&e.data, 1000, 4);
    put(&e.data, 0, 4);
    e.data.resize(24 + 1000, look);
    return e;
}
const Entry kGame{4, 0x4D5308ED, Bytes(40, 0x11)};   // a game on the played list
const Entry kSync{4, 0x100000000, Bytes(16, 0x22)};
const Entry kScore{3, 0x10040006, Bytes(24, 0x33)};

storage::User person(int id, const char* name) {
    storage::User u;
    u.id = id;
    u.name = name;
    return u;
}

}  // namespace

int test() {
    int failures = 0;
    auto check = [&](bool ok, const char* what) {
        std::printf("  %s  %s\n", ok ? "ok  " : "FAIL", what);
        if (!ok) ++failures;
    };
    namespace avatar = cab::x360avatar;
    using cab::x360profile::personXuid;

    // ---- The avatar in a dashboard file ---------------------------------------
    {
        const Bytes with = gpdOf({kScore, avatarOf(7), kGame, kSync});
        const Bytes none = gpdOf({kScore, kGame});
        const Bytes seven = avatar::read(with);
        check(seven == avatarOf(7).data && avatar::read(none).empty() && avatar::read({}).empty(),
              "an avatar is read out of a dashboard file, and none where there is none");
        // Without its avatar's entry the file is what it was: each entry looked
        // for by its bytes at the place its row gives.
        const auto holds = [](const Bytes& gpd, const std::vector<Entry>& want) {
            const size_t table = 24, data = 24 + 512 * 18 + 512 * 8;
            if (gpd.size() < data || gpd[15] != want.size()) return false;
            uint64_t last = 0;
            for (size_t i = 0; i < want.size(); ++i) {
                const uint8_t* p = gpd.data() + table + i * 18;
                uint64_t id = 0, at = 0, size = 0;
                for (int k = 2; k < 10; ++k) id = id << 8 | p[k];
                for (int k = 10; k < 14; ++k) at = at << 8 | p[k];
                for (int k = 14; k < 18; ++k) size = size << 8 | p[k];
                const Entry& e = want[i];
                if (p[1] != e.section || id != e.id || size != e.data.size() ||
                    data + at + size > gpd.size() ||
                    !std::equal(e.data.begin(), e.data.end(),
                                gpd.begin() + static_cast<long>(data + at)))
                    return false;
                last = std::max(last, at + size);
            }
            // The one free place is the end, where the emulator puts the next.
            uint64_t end = 0;
            for (int k = 0; k < 4; ++k) end = end << 8 | gpd[24 + 512 * 18 + static_cast<size_t>(k)];
            return end == last && gpd.size() == data + last;
        };
        Bytes out;
        check(avatar::put(with, avatarOf(9).data, &out) &&
                  holds(out, {kScore, avatarOf(9), kGame, kSync}),
              "another replaces it, and every other entry is as it was");
        check(avatar::put(none, seven, &out) && holds(out, {kScore, avatarOf(7), kGame}),
              "it is added where there is none, among the other settings");
        check(avatar::put({}, seven, &out) && holds(out, {avatarOf(7)}),
              "and into a file of its own where there is no file");
        out = {1, 2, 3};
        Bytes cut(with.begin(), with.end() - 1);
        check(!avatar::put(cut, seven, &out) && !avatar::put(Bytes(40, 0), seven, &out) &&
                  !avatar::put(with, Bytes(1024, 0), &out) &&
                  !avatar::put(with, avatarOf(0).data, &out) && out == Bytes({1, 2, 3}),
              "a file cut short or no such file is left alone, and nothing at all is no avatar");
    }

    char root[] = "/tmp/cabinetos-kinect-people-XXXXXX";
    if (!mkdtemp(root)) {
        std::fprintf(stderr, "[kinect people] could not make a scratch root\n");
        return 1;
    }
    storage::setRoot(root);
    setenv("HOME", root, 1);
    setenv("CABINETOS_DRIVES", (std::string(root) + "/drives").c_str(), 1);
    std::string err;
    if (!storage::ensureTree(&err)) {
        std::fprintf(stderr, "[kinect people] scratch root unusable: %s\n", err.c_str());
        return 1;
    }

    // Ann presses Play. Ben plays with her. Cat has an account and stays on
    // the sofa.
    const storage::User ann = person(4, "Ann"), ben = person(7, "Ben"), cat = person(9, "Cat");
    for (const storage::User& u : {ann, ben, cat}) {
        accounts::Account a;
        a.id = u.id;
        a.name = u.name;
        accounts::add(a, "token", &err);
    }
    storage::setCurrentUser(ann);

    const cab::standalone::Emulator& emu = *cab::standalone::find(kCore);
    const Game game{kRom, "Kinect Game", kCore, "xbox360", kPlatform, "Kinect Game", kTag};
    const std::string content = cab::standalone::home(emu) + "/content";
    const auto dirOf = [&](const storage::User& u, int rom) {
        return storage::savesDir(u, kPlatform, rom, kCore);
    };
    const auto saveOf = [&](const storage::User& u, int rom, const std::string& file) {
        return dirOf(u, rom) + "/content/" + personXuid(u) + "/" + file;
    };
    const auto gpdFile = [&](const storage::User& u, int rom) {
        return avatar::gpdPath(dirOf(u, rom) + "/content", personXuid(u));
    };
    // What RomM holds of somebody's save, as the worker leaves it.
    int snapshot = 100;
    const auto onRomM = [&](int rom, const std::vector<cab::ZipFile>& files) {
        SaveFetch f;
        f.romId = rom;
        f.asked = f.listed = true;
        f.mark = savemirror::mark();
        f.pick.from = savepick::Pick::From::Channel;
        f.pick.channel.id = "channel-" + std::to_string(++snapshot);
        f.pick.channel.label = savepush::kDefaultChannel;
        f.pick.channel.currentId = f.pick.channel.current.id = snapshot;
        f.pick.channel.current.hasSave = true;
        std::string why;
        cab::zipFiles(files, &f.picked, &why);
        return f;
    };
    const auto gpdIn = [&](const storage::User& u, const Bytes& gpd) {
        return std::vector<cab::ZipFile>{{personXuid(u) + "/FFFE07D1/00010000/" + personXuid(u) +
                                              "/FFFE07D1.gpd", gpd}};
    };
    SaveFetch refused;   // asked for, and no answer came
    refused.romId = kRom;
    refused.asked = true;
    // What the emulator does: writes under its own content folder only.
    const auto play = [&](const std::string& path, const std::string& what) {
        cab::writeBytes(content + "/" + path, what);
    };
    const auto text = [](const std::string& path) {
        const Bytes b = cab::readBytes(path);
        return std::string(b.begin(), b.end());
    };
    // The files of the save somebody is owed, by name; none when none is.
    const auto owedFiles = [&](const storage::User& u) {
        std::vector<std::string> names;
        cache::OwedPush push;
        std::vector<cab::ZipFile> files;
        std::string why;
        if (cache::owedPush(u, kRom, &push) && push.hasSave &&
            cab::readZip(cab::readBytes(push.savePath), &files, &why))
            for (const cab::ZipFile& f : files) names.push_back(f.relPath);
        return names;
    };
    const auto allBelow = [](const std::vector<std::string>& names, const std::string& top) {
        return !names.empty() && std::all_of(names.begin(), names.end(), [&](const std::string& n) {
            return n.rfind(top, 0) == 0;
        });
    };
    const auto sent = [&](const storage::User& u) {
        cache::OwedPush push;
        if (cache::owedPush(u, kRom, &push)) cache::clearPushOwed(u, kRom, push.stamp);
    };
    // As App::finishStandalone does for whoever pressed Play.
    Uploader up;   // never started, so what it is given goes nowhere
    GameSession mine;
    const auto start = [&](Others* others, Fetched f) {
        const storage::User presser = f.people.front().who;
        if (!others->begin(emu, game, std::move(f), dirOf(presser, kRom), up, &err)) return false;
        mine = GameSession{};
        mine.romId = kRom;
        mine.title = mine.fsStem = game.title;
        mine.core = mine.dirSaveCore = kCore;
        mine.saveTag = kTag;
        mine.dirSavePlatform = game.platformSlug;
        mine.saveDir = dirOf(presser, kRom);
        mine.dirSaveRoot = cab::standalone::saveRoot(emu, mine.saveDir);
        mine.dirAtLaunch = cab::listTree(mine.dirSaveRoot);
        return true;
    };
    const auto end = [&](Others* others, const storage::User& presser) {
        syncDirSave(mine);
        savepush::leave(mine, presser, up);
        others->end(up);
    };
    const auto anyNote = [&] {
        bool any = false;
        for (const storage::User& u : {ann, ben, cat, guest::user()})
            any = any || cab::standalone::hasPlayingNote(dirOf(u, kRom));
        return any;
    };

    // ---- Two people, a third who does not play, one fetch that failed ---------
    // Ann has played before; Ben's save is on RomM; RomM could not be asked for
    // Cat's, which is on this console. All three have made avatars, Ann's and
    // Ben's on RomM alone.
    cab::writeBytes(gpdFile(ann, kRom), gpdOf({kScore, avatarOf(1), kGame}));
    const Bytes catWas = gpdOf({kGame, avatarOf(3)});
    cab::writeBytes(gpdFile(cat, kRom), catWas);
    cab::writeBytes(gpdFile(cat, kEditor), gpdOf({avatarOf(33)}));
    const auto everybody = [&] {
        Fetched f;
        f.editorRom = kEditor;
        f.editorTitle = "Avatar Editor";
        f.people.push_back({ann, {}, onRomM(kEditor, gpdIn(ann, gpdOf({avatarOf(11)})))});
        f.people.push_back({ben, onRomM(kRom, gpdIn(ben, gpdOf({kGame, kSync}))),
                            onRomM(kEditor, gpdIn(ben, gpdOf({kScore, avatarOf(22)})))});
        f.people.push_back({cat, refused, refused});
        return f;
    };
    {
        Others others;
        check(start(&others, everybody()), "three accounts are made ready");
        const std::vector<std::string> names = cab::listNames(content);
        check(names == std::vector<std::string>{kShared, personXuid(ann), personXuid(ben),
                                                personXuid(cat), "nui"},
              "the game lists all three, and nothing else is in its folder but what is shared "
              "and the faces");
        check(avatar::read(cab::readBytes(gpdFile(ann, kRom))) == avatarOf(11).data &&
                  avatar::read(cab::readBytes(gpdFile(ben, kRom))) == avatarOf(22).data &&
                  avatar::read(cab::readBytes(gpdFile(cat, kRom))) == avatarOf(33).data,
              "each has the avatar they made: replaced, added to a save off RomM, and from "
              "this console when RomM could not be asked");
        check(!text(cab::x360profile::accountPath(content, personXuid(ben))).empty() &&
                  !text(cab::x360profile::accountPath(content, personXuid(cat))).empty(),
              "and a profile the emulator can list");
        play(personXuid(ann) + "/4D5308ED/ann.sav", "ann's");
        play(personXuid(ben) + "/4D5308ED/ben.sav", "ben's");
        play(std::string(kShared) + "/4D5308ED/everybody.sav", "shared");
        play(std::string(kShared) + "/FFFE07DF/00008000/pack", "Microsoft's");
        play("nui/face.bin", "a face");
        play("E030000012345678/4D5308ED/nobody.sav", "a profile made by hand");
        end(&others, ann);
        const std::vector<std::string> annSent = owedFiles(ann), benSent = owedFiles(ben);
        check(text(saveOf(ben, kRom, "4D5308ED/ben.sav")) == "ben's" &&
                  allBelow(benSent, personXuid(ben) + "/") &&
                  std::count(benSent.begin(), benSent.end(),
                             personXuid(ben) + "/4D5308ED/ben.sav") == 1,
              "what Ben did is in Ben's folder, and goes to Ben's account, and only his");
        cache::OwedPush push;
        check(cache::owedPush(ben, kRom, &push) && push.emulator == kTag &&
                  push.channelId == "channel-102",
              "onto the save of his it was made from");
        check(std::count(annSent.begin(), annSent.end(), personXuid(ann) + "/4D5308ED/ann.sav") ==
                      1 &&
                  std::count(annSent.begin(), annSent.end(),
                             std::string(kShared) + "/4D5308ED/everybody.sav") == 1 &&
                  std::none_of(annSent.begin(), annSent.end(), [&](const std::string& n) {
                      return n.find(personXuid(ben)) != std::string::npos;
                  }),
              "Ann's goes to Ann's, with what the game keeps for everybody");
        check(owedFiles(cat).empty() && !cache::isPushOwed(cat, kRom) &&
                  cab::readBytes(gpdFile(cat, kRom)) == catWas,
              "nothing goes for Cat, whose folder is as it was");
        bool faces = false, pack = false;
        for (const auto* list : {&annSent, &benSent})
            for (const std::string& n : *list) {
                faces = faces || n.find("nui") != std::string::npos;
                pack = pack || n.find("FFFE07DF") != std::string::npos;
            }
        check(!faces && !pack &&
                  text(cab::standalone::home(emu) + "/nui/face.bin") == "a face" &&
                  !storage::exists(dirOf(ann, kRom) + "/content/nui"),
              "a face is on this console alone, and in no save, nor is the pack of avatar parts");
        check(!anyNote(), "and no folder is left marked as in a game");
    }
    sent(ann);
    sent(ben);

    // ---- A power cut ----------------------------------------------------------
    {
        Others others;
        Fetched f = everybody();
        f.people[1].save = SaveFetch{};
        check(start(&others, std::move(f)) &&
                  !storage::exists(content + "/E030000012345678"),
              "the profile made by hand is gone at the next start");
        check(text(content + "/nui/face.bin") == "a face", "and the faces are not");
        ::usleep(20000);   // past the kernel's coarse clock, as any game is
        play(personXuid(ben) + "/4D5308ED/ben.sav", "ben's, before the power went");
        // The console starts again, as Ann.
        finishInterruptedPlays(ann, up);
        check(allBelow(owedFiles(ben), personXuid(ben) + "/") && !cache::isPushOwed(cat, kRom) &&
                  !anyNote(),
              "after a power cut Ben's goes to him though the console starts as Ann, and "
              "nothing for Cat");
        sent(ben);
    }

    // ---- Guest presses Play ---------------------------------------------------
    {
        const storage::User guest = guest::user();
        Others others;
        Fetched f;
        f.people.push_back({guest, {}, {}});
        f.people.push_back({ben, refused, refused});
        check(start(&others, std::move(f)), "Guest starts one, and Ben is in it");
        play(personXuid(guest) + "/4D5308ED/guest.sav", "a guest's");
        play(personXuid(ben) + "/4D5308ED/ben.sav", "ben's third");
        end(&others, guest);
        check(text(saveOf(guest, kRom, "4D5308ED/guest.sav")) == "a guest's" &&
                  !cache::isPushOwed(guest, kRom) && allBelow(owedFiles(ben), personXuid(ben)) &&
                  !cache::isPushOwed(ann, kRom),
              "the guest's is on this console and goes nowhere; Ben's goes to Ben");
        sent(ben);
    }

    // ---- A save whose profile has another number ------------------------------
    {
        const storage::User dan = person(12, "Dan");
        const std::string old = cab::x360profile::personXuid(3);
        const std::string at = dirOf(dan, kRom) + "/content/";
        cab::writeBytes(at + old + "/FFFE07D1/00010000/" + old + "/FFFE07D1.gpd", gpdOf({kGame}));
        Others others;
        Fetched f;
        f.people.push_back({dan, {}, {}});
        check(start(&others, std::move(f)) &&
                  cab::readBytes(gpdFile(dan, kRom)) == gpdOf({kGame}) &&
                  !storage::exists(at + old),
              "a save from a server set up again is given its owner's new number");
        others.end(up);
    }

    // ---- The keys two games cannot do without ---------------------------------
    {
        const std::string dir = std::string(root) + "/dc";
        cab::writeBytes(dir + "/title_keys.toml", std::string("keys"));
        using cab::standalone::titleKeysBeside;
        using cab::standalone::wantsTitleKeys;
        check(wantsTitleKeys("373307D2") && wantsTitleKeys("373307D9") &&
                  !wantsTitleKeys("584D07D1") &&
                  titleKeysBeside(dir + "/game.iso") == dir + "/title_keys.toml" &&
                  titleKeysBeside(std::string(root) + "/game.iso").empty(),
              "Dance Central 2 and 3 want a file of keys, found beside the game");
    }

    if (!storage::removeEntry(root)) std::printf("\n  (could not remove %s)\n", root);
    std::printf("\n%s\n", failures ? "FAILED" : "passed");
    return failures ? 1 : 0;
}

}  // namespace kinectpeople
