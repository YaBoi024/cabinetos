// WHICH HOME GAMES TAKE A LIGHT GUN (#575), and which gun: the console's one
// list, /usr/share/cabinetos/light-gun-games.txt, made by
// tools/light-gun-games.py from Batocera's list of gun games and the
// databases of the dumps, at pins (docs/decisions/2026-11-28-home-light-gun-games-by-fingerprint.md).
// Most home emulators keep no such list, so a game on this one gets its
// system's gun (lightgun.h), and a game not on it is played as it always was.
// The list says a game takes a gun, not that it needs one: no home game is
// greyed by it (#575 rule 8). Arcade games are not here: each emulator's own
// list says which of its sets are gun games (arcadematch.h).
//
// A GAME IS KNOWN BY WHAT ITS FILE HOLDS, never by its name, so a renamed
// file still counts and two versions under one name are told apart (Assault
// City's pad and Light Phaser versions). Only official releases are on the
// list: no hacks, no translations. What the console reads, all of it off the
// file it hands the emulator, by kind of system:
//   - A CARTRIDGE (NES, SNES, Genesis, Master System): the CRC32 of its ROM,
//     without a copier's 512-byte header, and on the NES without the 16-byte
//     iNES header, whose bytes differ from one copy to the next. A UNIF file
//     is its PRG and CHR chunks, an .smd is put back in order, and a ROM still
//     in its zip, 7z, rar or gzip is read out of it.
//   - A DISC WITH A PRODUCT CODE (PlayStation, PS2, PS3, Saturn, Sega CD,
//     Dreamcast): the code its own header holds, SYSTEM.CNF's boot file, a
//     Sega disc's header, IP.BIN, PARAM.SFO, or a PS3 package's content ID;
//     Sigil reads the PlayStations' and the Dreamcast's. The same from every
//     form the console takes: a CHD, a .cue with .bin, .iso or audio files, a
//     CloneCD .ccd with its .img, a cdrdao .toc, an image alone, raw or
//     cooked, a Dreamcast .gdi or DiscJuggler .cdi (its IP.BIN found where it
//     lies), a PlayStation EBOOT (.pbp, its PARAM.SFO's DISC_ID).
//   - A CD's DATA TRACK (3DO, and a PlayStation, Saturn or Sega CD disc whose
//     code is not on the list): its length and CRC32, as Redump lists them.
//     A 3DO disc holds no product code; and Redump lists the code on the box,
//     which is not always the one on the disc (Virtua Cop 2's USA disc says
//     MK-81043, its box 81052). Read only when the track's length is one a
//     gun game's has, so other games cost nothing; from a CHD it is
//     decompressed, and from a cooked Mode 1 image (an .iso: 3DO, Saturn,
//     Sega CD) its raw sectors rebuilt, the EDC and ECC being fixed by the
//     data, once, and remembered by the game's RomM id
//     (config/light-gun-tracks.txt). A PlayStation's cooked image cannot be
//     rebuilt (its Mode 2 headers are not in it), nor an .img of several
//     tracks without its .ccd cut at track 1; both are still known by code.
// Each costs a few sectors, or a cartridge's few megabytes, at the start of a
// game, on the launch's worker thread.

#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "lightgun.h"

namespace lightgun {

// WHAT THE LIST SAYS OF A HOME GAME.
struct HomeGame {
    // The list's word for the game's gun, Batocera's: "gun" where it names
    // none (the system's own), "justifier", "phaser", "macsrifle"; empty for
    // a game not on the list.
    std::string gun;
    // Its other words for the gun, as key=value joined by commas
    // ("reversedbuttons=true", "gun1port=2"); empty for none.
    std::string options;
    // The release, as its database names it: "Area 51 (USA)".
    std::string name;

    bool listed() const { return !gun.empty(); }
    // Whether `options` holds this key=value.
    bool option(const std::string& keyValue) const;
    // The gun as the console's gun rules take it (lightgun.h, Takes):
    // "justifier" Konami's Justifier, "macsrifle" the M.A.C.S. rifle, any
    // other word the system's own gun, and "reversedbuttons=true" the Super
    // Scope's buttons the other way round. None for a game not on the list.
    GunGame gunGame() const;
};

// THE GAME A FILE IS, by the list for its platform (`platformSlug`, RomM's).
// `path` is the file the console hands the emulator: a ROM, a disc image, a
// sheet (.cue), a list of discs (.m3u: its first disc), or a PS3 game's
// folder or package. `romId` is RomM's, for remembering a data track's CRC;
// 0 remembers nothing. An empty answer for a platform with no gun games, a
// file that cannot be read and every game not on the list. Logged, with what
// was read. Read on first use, from whichever thread asks first.
HomeGame homeGame(const std::string& platformSlug, const std::string& path, int romId);

// THE FINGERPRINT A CARTRIDGE IS LISTED BY, "crc:1a2b3c4d": the CRC32 of the
// ROM in `path`, read as homeGame reads it (cartridgeCrc). Empty for a file
// that cannot be read or a platform that is no cartridge system. The list of
// four-player games knows a Genesis game by it too (multitap.h, listed).
std::string cartridgeFingerprint(const std::string& platformSlug, const std::string& path);

// A product code as the list writes it: upper-case letters and digits, and on
// a Sega disc ("segacd", "saturn", "dc") without a leading "MK", which Sega's
// own discs carry and Redump leaves off the American box's code.
// tools/light-gun-games.py's serial_key is the same rule.
std::string serialKey(const std::string& platformSlug, const std::string& code);

// The CRC32 a cartridge's ROM is listed by: `rom` without its copier's
// header, or the NES's iNES header and trainer, and a Genesis ROM in the
// interleaved .smd layout put back in order. 0 with no ROM.
uint32_t cartridgeCrc(const std::string& platformSlug, const std::vector<uint8_t>& rom);

// The product code a Saturn's or a Sega CD's first data sector holds
// (`sector`, its 2048 bytes): "MK-81015", "T-111055" (its version left off).
// Empty when the sector is not that system's.
std::string segaDiscCode(const std::string& platformSlug, const uint8_t* sector, size_t size);

// Run by --light-gun-test: the rules above on data made in the test, and the
// shipped list where the test runs from frontend/, as CI runs it.
int gamesTest();

// A PARAM.SFO's text value for `key` ("TITLE_ID", "APP_VER"), or empty: the
// form PlayStation and PS3 games keep their facts in. Also read for a PS3
// game's installed version (standalone_rpcs3.cpp, #181).
std::string sfoValue(const std::vector<uint8_t>& sfo, const char* key);

}  // namespace lightgun
