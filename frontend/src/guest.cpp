#include "guest.h"

#include <dirent.h>
#include <sys/stat.h>

#include <algorithm>
#include <cstdio>
#include <map>
#include <utility>

#include <json-c/json.h>

#include "cache.h"
#include "dirsave.h"
#include "fileio.h"
#include "storage.h"

namespace guest {
namespace {

// `{"playing": true, "colour": "blue", "sounds": "..."}`.
struct Book {
    bool playing = false;
    std::string colour, sounds;
};

std::string word(json_object* o, const char* key) {
    json_object* v = nullptr;
    return json_object_object_get_ex(o, key, &v) && json_object_is_type(v, json_type_string)
               ? json_object_get_string(v)
               : std::string();
}

Book load() {
    Book b;
    const std::vector<uint8_t> body = cab::readBytes(bookPath());
    if (body.empty()) return b;
    if (json_object* o = json_tokener_parse(std::string(body.begin(), body.end()).c_str())) {
        json_object* v = nullptr;
        b.playing = json_object_object_get_ex(o, "playing", &v) && json_object_get_boolean(v);
        b.colour = word(o, "colour");
        b.sounds = word(o, "sounds");
        json_object_put(o);
    }
    return b;
}

bool save(const Book& b) {
    json_object* o = json_object_new_object();
    json_object_object_add(o, "playing", json_object_new_boolean(b.playing));
    if (!b.colour.empty())
        json_object_object_add(o, "colour", json_object_new_string(b.colour.c_str()));
    if (!b.sounds.empty())
        json_object_object_add(o, "sounds", json_object_new_string(b.sounds.c_str()));
    const std::string text = json_object_to_json_string_ext(o, JSON_C_TO_STRING_PRETTY);
    json_object_put(o);
    storage::makeDirs(storage::configDir());
    const bool ok = cab::writeBytes(bookPath(), text + "\n");
    if (!ok) std::fprintf(stderr, "[guest] could not write %s\n", bookPath().c_str());
    return ok;
}

std::vector<std::string> names(const std::string& dir) {
    std::vector<std::string> out;
    if (DIR* d = ::opendir(dir.c_str())) {
        while (struct dirent* e = ::readdir(d)) {
            const std::string n = e->d_name;
            if (n != "." && n != "..") out.push_back(n);
        }
        ::closedir(d);
    }
    return out;
}

// The two folders what a guest played is in, each by platform and then by the
// game's RomM id (storage::savesDir, storage::statesDir).
std::vector<std::string> playFolders() {
    const std::string dir = storage::userDir(user());
    return {dir + "/saves", dir + "/states"};
}

}  // namespace

storage::User user() {
    storage::User u;
    u.id = storage::kGuestId;
    u.name = kName;
    u.avatar = kPicture;
    return u;
}

std::string bookPath() { return storage::configDir() + "/guest.json"; }
bool on() { return storage::exists(bookPath()); }
bool signedIn() { return load().playing; }

bool add(std::string* err) {
    if (on() || save(Book{})) return true;
    if (err) *err = "could not write " + bookPath();
    return false;
}

bool setSignedIn(bool in) {
    if (!on()) return !in;
    Book b = load();
    if (b.playing == in) return true;
    b.playing = in;
    return save(b);
}

std::string colour() { return load().colour; }
std::string sounds() { return load().sounds; }

bool setColour(const std::string& w) {
    Book b = load();
    b.colour = w;
    return on() && save(b);
}

bool setSounds(const std::string& w) {
    Book b = load();
    b.sounds = w;
    return on() && save(b);
}

// A folder is not a save: starting a game makes its own.
bool hasSaves() {
    for (const std::string& dir : playFolders())
        if (!cab::listTree(dir).empty()) return true;
    return false;
}

std::vector<std::pair<int, int64_t>> played() {
    std::map<int, int64_t> last;
    for (const std::string& dir : playFolders())
        for (const std::string& platform : names(dir))
            for (const std::string& game : names(dir + "/" + platform)) {
                const int id = storage::romIdFromEntry(game);
                if (id <= 0) continue;
                for (const cab::DirEntry& e : cab::listTree(dir + "/" + platform + "/" + game))
                    last[id] = std::max(last[id], e.mtimeNs / 1000000000);
            }
    return {last.begin(), last.end()};
}

bool startFresh(std::string* err) {
    const std::string dir = storage::userDir(user());
    const std::string keeps = storage::keepsDir(user()).substr(dir.size() + 1);
    bool ok = true;
    for (const std::string& n : names(dir))
        if (n != keeps && !storage::removeEntry(dir + "/" + n)) ok = false;
    std::fprintf(stderr, "[guest] started fresh%s\n", ok ? "" : ": NOT ALL OF IT WENT");
    if (!ok && err) *err = "could not delete all of " + dir;
    return ok;
}

bool remove(std::string* err) {
    if (signedIn()) {
        if (err) *err = "Guest is the one signed in";
        return false;
    }
    // THE ORDER accountremove.cpp HAS, for the same reason: a power cut at any
    // point leaves Guest listed, and Remove can be run again.
    int released = 0;
    for (const int romId : cache::keptRoms(user()))
        if (cache::unkeep(user(), romId, /*keepTheBytes=*/true)) ++released;
    const std::string dir = storage::userDir(user());
    if (storage::exists(dir) && !storage::removeEntry(dir)) {
        if (err) *err = "could not delete all of " + dir;
        return false;
    }
    if (on() && !storage::removeEntry(bookPath())) {
        if (err) *err = "could not delete " + bookPath();
        return false;
    }
    std::fprintf(stderr, "[guest] removed, %d download(s) released\n", released);
    return true;
}

}  // namespace guest
