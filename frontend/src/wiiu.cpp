#include "wiiu.h"

#include "codecache.h"
#include "gametdb.h"

#include <cctype>

namespace wiiu {
namespace {

// Wii U's controller list and the codes read off its files (gametdb.h,
// codecache.h; wii.cpp has its own of each).
cab::GameTdb gControls("CABINETOS_WIIU_CONTROLS", "/usr/share/cabinetos/wiiu-controls.txt", "wiiu",
                       "every Wii U game needs a GamePad");
cab::CodeCache gCodes("wiiu-codes.txt");

}  // namespace

std::string codeFromMeta(const std::string& xml) {
    const size_t tag = xml.find("<product_code");
    if (tag == std::string::npos) return {};
    const size_t open = xml.find('>', tag);
    const size_t close = xml.find('<', open);
    if (open == std::string::npos || close == std::string::npos) return {};
    const std::string value = xml.substr(open + 1, close - open - 1);
    // WUP-P-BWPE, WUP-N-WKNE: the last four are the code GameTDB keys on.
    if (value.size() < 4) return {};
    std::string code = value.substr(value.size() - 4);
    for (const char ch : code)
        if (!std::isalnum(static_cast<unsigned char>(ch))) return {};
    return code;
}

std::string codeFromWua(uint64_t size, const ReadFn& read) {
    cab::ZArchive wua;
    if (!wua.open(size, read)) return {};
    // THE GAME'S OWN FOLDER: 00050000 is a game, 00050002 a demo. Not the
    // update's or the DLC's, whose meta.xml can name them differently.
    long meta = -1;
    for (const long k : wua.children(cab::ZArchive::kRoot)) {
        const std::string top = wua.name(k);
        if (top.compare(0, 8, "00050000") != 0 && top.compare(0, 8, "00050002") != 0) continue;
        meta = wua.child(wua.child(k, "meta"), "meta.xml");
        if (meta >= 0) break;
    }
    const std::vector<uint8_t> xml = wua.bytesOf(meta, 0, wua.sizeOf(meta));
    return codeFromMeta(std::string(xml.begin(), xml.end()));
}

std::string rememberedCode(int romId, bool* known) { return gCodes.remembered(romId, known); }

void rememberCode(int romId, const std::string& code) { gCodes.remember(romId, code); }

std::string controls(const std::string& code) { return gControls.controls(code); }

Needs needs(const std::string& code) {
    const std::string c = controls(code);
    if (c.find('p') != std::string::npos || c.find('c') != std::string::npos) return Needs::Nothing;
    if (c.find('w') != std::string::npos) return Needs::WiiRemote;
    return Needs::GamePad;
}

}  // namespace wiiu
