#!/usr/bin/env python3
"""Which home games take a light gun, by fingerprint: frontend/data/light-gun-games.txt (#575).

WHAT IT IS FOR. A home system's gun game gets its gun only when the console
knows the game is one: most of its emulators keep no such list (lightgun.h).
The console knows a game by what its file holds, never by its name, so a
renamed file still counts and two versions under one name are told apart
(Assault City's pad and Light Phaser versions): frontend/src/lightgun_games.h
reads the file and docs/decisions/2026-11-28-home-light-gun-games-by-fingerprint.md
says why.

WHERE IT COMES FROM, each read at the commit pinned below:
  - WHICH GAMES: Batocera's EmulationStation, resources/gamesdb.xml (MIT), whose
    ids are titles in lower-case letters and digits with no region; plus the
    games it misses and less the ones it has wrong, in
    frontend/data/light-gun-games-checked.txt, each with its source.
  - WHICH FILES: every official release of those games, every region and
    revision, from the databases of the dumps: No-Intro's for cartridges and
    Redump's for discs, as libretro-database carries them (metadat/no-intro,
    metadat/redump). The NES is the one exception: No-Intro's NES set counts
    each ROM with No-Intro's own 16-byte header, which a player's file rarely
    has, so its CRC is never the file's; MAME's NES software list (hash/nes.xml,
    CC0) gives the ROM without the header, the part every NES file holds
    unchanged. Prototypes, betas, demos, samples, kiosk discs and pirate copies
    are not releases and are left out; hacks and translations are in neither
    database.

THE FINGERPRINT, by kind of system (lightgun_games.cpp reads the same):
  crc     a cartridge: the CRC32 of its ROM, without a copier's header (and
          on the NES without the 16-byte iNES header)
  serial  a disc: the product code its own header holds (SYSTEM.CNF on a
          PlayStation, IP.BIN on a Sega disc, PARAM.SFO or the package's
          content ID on a PS3), in the form serial_key() gives
  track   a CD: the length and CRC32 of the data track Redump lists, as
          <bytes>:<crc>. The only one a 3DO or CD-i disc has, which holds no
          product code; on a Sega CD, Saturn or PlayStation disc the one asked when
          the code is not on the list, because Redump lists the code on the
          box, which is not always the disc's (Virtua Cop 2's USA disc says
          MK-81043, its box 81052).

WHAT IT WRITES, one line per release, sorted:

    <slug> <kind>:<value> <gun> <options> <name>

<slug> is RomM's for the platform, <gun> Batocera's type for the gun ("gun"
where it names none), <options> its other attributes as key=value joined by
commas, or "-", and <name> the release as its database names it.

Usage: tools/light-gun-games.py [--sources DIR] [--review FILE]
  --sources DIR  read the pinned files from DIR (laid out as their
                 repositories are) instead of downloading them
  --review FILE  also write every release each id matched, for checking by eye
"""

import argparse
import re
import sys
import urllib.parse
import urllib.request
import xml.etree.ElementTree as ET
from pathlib import Path

BATOCERA = ("batocera-linux/batocera-emulationstation", "bdec3bf306def41bfe9b7b4f2f253b6832411c38")
LIBRETRO = ("libretro/libretro-database", "ede7f0e392cc58af98e9755363bafa3e0bc6bc01")
MAME = ("mamedev/mame", "1a2bbb8a8836bc8e05f82c7ec43635aeca1b7ae3")

REPO = Path(__file__).resolve().parent.parent
OUT = REPO / "frontend" / "data" / "light-gun-games.txt"
CHECKED = REPO / "frontend" / "data" / "light-gun-games-checked.txt"

NO_INTRO = "metadat/no-intro/"
REDUMP = "metadat/redump/"

# RomM's slug, Batocera's name for the system, the databases of its files,
# and the kind of fingerprint the console reads.
SYSTEMS = [
    ("nes", "nes", [(MAME, "hash/nes.xml")], "crc"),
    ("snes", "snes", [(LIBRETRO, NO_INTRO + "Nintendo - Super Nintendo Entertainment System.dat")], "crc"),
    ("genesis", "megadrive", [(LIBRETRO, NO_INTRO + "Sega - Mega Drive - Genesis.dat")], "crc"),
    ("sms", "mastersystem", [(LIBRETRO, NO_INTRO + "Sega - Master System - Mark III.dat")], "crc"),
    ("segacd", "megacd", [(LIBRETRO, REDUMP + "Sega - Mega-CD - Sega CD.dat")], "serial+track"),
    ("psx", "psx", [(LIBRETRO, REDUMP + "Sony - PlayStation.dat")], "serial+track"),
    ("saturn", "saturn", [(LIBRETRO, REDUMP + "Sega - Saturn.dat")], "serial+track"),
    ("dc", "dreamcast", [(LIBRETRO, REDUMP + "Sega - Dreamcast.dat")], "serial"),
    ("3do", "3do", [(LIBRETRO, REDUMP + "The 3DO Company - 3DO.dat")], "track"),
    # Philips CD-i (#821): a CD-i disc holds no product code the console reads,
    # and Batocera has no CD-i list, so every game is a line of the checked file.
    ("philips-cd-i", "cdi", [(LIBRETRO, REDUMP + "Philips - CD-i.dat")], "track"),
    ("ps2", "ps2", [(LIBRETRO, REDUMP + "Sony - PlayStation 2.dat")], "serial"),
    ("ps3", "ps3", [(LIBRETRO, REDUMP + "Sony - PlayStation 3.dat"),
                    (LIBRETRO, NO_INTRO + "Sony - PlayStation 3 (PSN).dat")], "serial"),
]

# Not releases: what a database keeps beside them.
NOT_RELEASED = re.compile(r"\((?:[^)]*\b)?(Beta|Proto|Prototype|Demo|Sample|Kiosk|Pirate|Hack|Debug|"
                          r"Program|Preview|Trial|Tech Demo|Promo)\b[^)]*\)|Taikenban|\bprototype\b|"
                          r"\bpirate\b", re.I)


def fetch(source, path, sources_dir):
    (repo, pin) = source
    if sources_dir:
        return (Path(sources_dir) / repo.split("/")[1] / path).read_bytes()
    url = f"https://raw.githubusercontent.com/{repo}/{pin}/{urllib.parse.quote(path)}"
    req = urllib.request.Request(url, headers={"User-Agent": "CabinetOS tools/light-gun-games.py"})
    with urllib.request.urlopen(req, timeout=300) as r:
        return r.read()


ARTICLE = re.compile(r"^(.*?), (The|A|An)\b( - .*|)$")


def indexed(name):
    """A title as Batocera's ids are written: lower-case letters and digits,
    what is in brackets left out (its getIndexedName, meant), and an article
    a database puts last put first again ("House of the Dead, The - Overkill"
    is thehouseofthedeadoverkill)."""
    title, _, tags = name.partition(" (")
    m = ARTICLE.match(title)
    if m:
        title = f"{m.group(2)} {m.group(1)}{m.group(3)}"
    out, depth = [], 0
    for c in (title + (" (" + tags if tags else "")).lower():
        if c in "([":
            depth += 1
        elif c in ")]":
            depth = max(0, depth - 1)
        elif depth == 0 and (("a" <= c <= "z") or ("0" <= c <= "9")):
            out.append(c)
    return "".join(out)


# Sega's own discs carry "MK-81015" in their header where Redump lists the
# box's "81015" (USA) or "MK81015-50" (Europe); a European disc's header may
# hold the "50" or not ("MK-5116050", "T-15102H").
SEGA = {"segacd", "saturn", "dc"}


def serial_key(slug, code):
    """A product code in the form the console compares: upper-case letters and
    digits, and on a Sega disc without a leading "MK". lightgun_games.cpp's
    serialKey is the same rule."""
    key = "".join(c for c in code.upper() if c.isalnum())
    return key[2:] if slug in SEGA and key.startswith("MK") else key


def serial_keys(slug, serials):
    """Every form of a release's listed product codes its disc may hold: each
    code of a list ("SLUS-00001, SLUS-00002"), the edition after a "/" left
    out ("BLES-01234/ANZ"), and a Sega code's European "-50" with and without."""
    keys = set()
    for raw in serials:
        for part in raw.split(","):
            code = part.split("/")[0].strip()
            key = serial_key(slug, code)
            if not key:
                continue
            keys.add(key)
            if slug in SEGA and code.endswith("-50") and len(key) > 2:
                keys.add(key[:-2])
    return {f"serial:{k}" for k in keys}


def release_keys(slug, kind, rel):
    """The fingerprints the console may read off one release's file."""
    keys = set()
    if kind == "crc":
        keys.add(f"crc:{rel.crcs[0]:08x}")
    if "serial" in kind:
        keys |= serial_keys(slug, rel.serials)
    if "track" in kind and rel.crcs and rel.size:
        keys.add(f"track:{rel.size}:{rel.crcs[0]:08x}")
    return keys


# ---- The databases

def crc32_combine(crc1, crc2, len2):
    """The CRC of two pieces laid end to end, from each piece's (zlib's)."""
    def times(mat, vec):
        s, i = 0, 0
        while vec:
            if vec & 1:
                s ^= mat[i]
            vec >>= 1
            i += 1
        return s

    def square(mat):
        return [times(mat, mat[n]) for n in range(32)]

    if len2 <= 0:
        return crc1
    odd = [0xEDB88320] + [1 << (n - 1) for n in range(1, 32)]
    even = square(odd)
    odd = square(even)
    while True:
        even = square(odd)
        if len2 & 1:
            crc1 = times(even, crc1)
        len2 >>= 1
        if not len2:
            break
        odd = square(even)
        if len2 & 1:
            crc1 = times(odd, crc1)
        len2 >>= 1
        if not len2:
            break
    return crc1 ^ crc2


class Release:
    def __init__(self, name):
        self.name = name
        self.crcs = []       # a cartridge's ROM, or the track a disc's DAT lists
        self.size = 0
        self.serials = []

    def title(self):
        return indexed(self.name)


def parse_dat(text):
    """libretro-database's clrmamepro DATs: a release's name, its serials (one
    block for each, the same name again) and the CRC and size of the track a
    disc's DAT lists, its data track, or of a cartridge's ROM."""
    out = {}
    for block in text.split("\ngame (")[1:]:
        m = re.search(r'^\s*name "(.*)"$', block, re.M)
        if not m:
            continue
        rel = out.setdefault(m.group(1), Release(m.group(1)))
        for serial in re.findall(r'^\s*serial "(.*)"$', block, re.M):
            if serial not in rel.serials:
                rel.serials.append(serial)
        rom = re.search(r'^\s*rom \( name "[^"]*" size (\d+) crc ([0-9A-Fa-f]{8})\b', block, re.M)
        if rom and not rel.crcs:
            rel.crcs = [int(rom.group(2), 16)]
            rel.size = int(rom.group(1))
    return list(out.values())


def parse_mame_nes(text):
    """MAME's NES software list: each cartridge's ROM as one CRC, its PRG then
    its CHR, as an iNES file lays them out after its header. A chip MAME
    mirrors (loadflag reload, no CRC) is not in the file."""
    out = []
    for sw in ET.fromstring(text).findall("software"):
        rel = Release(sw.find("description").text)
        for part in sw.findall("part"):
            if part.get("interface") != "nes_cart":
                continue
            crc, n = None, 0
            for area in ("prg", "chr"):
                for da in part.findall("dataarea"):
                    if da.get("name") != area:
                        continue
                    for rom in da.findall("rom"):
                        if rom.get("crc") is None:
                            continue
                        c, size = int(rom.get("crc"), 16), int(rom.get("size"), 0)
                        crc = c if crc is None else crc32_combine(crc, c, size)
                        n += size
            if crc is not None:
                rel.crcs = [crc]
        if rel.crcs:
            out.append(rel)
    return out


# ---- Which games

def batocera_games(xml):
    """{Batocera system: {id: (gun, options)}} for every game with a <gun>."""
    games = {}
    for system in ET.fromstring(xml).findall("system"):
        for name in (system.get("id") or "").split(","):
            name = name.strip()
            for game in system.findall("game"):
                gid = (game.get("id") or "").strip()
                gun = game.find("gun")
                if not gid or gid == "default" or gun is None:
                    continue
                opts = ",".join(f"{k}={v}" for k, v in sorted(gun.attrib.items()) if k != "type")
                games.setdefault(name, {})[gid] = (gun.get("type", "gun"), opts or "-")
    return games


CHECKED_LINE = re.compile(r'^([+\-=x]) (\S+) (?:"([^"]+)"|(\S+))(?: (\S+)(?: (\S+))?)? *; (.+)$')


def read_checked(path):
    """The hand-kept file: ids added (+) and dropped (-), single releases added
    (=) and dropped (x), each line ending in its source after ';'."""
    out = []
    for n, line in enumerate(path.read_text().splitlines(), 1):
        if not line.strip() or line.startswith("#"):
            continue
        m = CHECKED_LINE.match(line)
        if not m:
            sys.exit(f"{path.name}:{n}: not a line of the form the file's head gives")
        op, slug, quoted, word, gun, opts, source = m.groups()
        if not source.strip():
            sys.exit(f"{path.name}:{n}: no source")
        out.append((op, slug, quoted or word, gun or "gun", opts or "-", source.strip(), n))
    return out


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument("--sources")
    ap.add_argument("--review")
    args = ap.parse_args(argv[1:])

    bato = batocera_games(fetch(BATOCERA, "resources/gamesdb.xml", args.sources))
    checked = read_checked(CHECKED)
    known_slugs = {s[0] for s in SYSTEMS}
    for op, slug, *_rest, n in checked:
        if slug not in known_slugs:
            sys.exit(f"{CHECKED.name}:{n}: {slug} is no system the list covers")

    rows, review, counts = [], [], {}
    for slug, bsystem, dbs, kind in SYSTEMS:
        releases = []
        for source, path in dbs:
            text = fetch(source, path, args.sources).decode("utf-8")
            releases += parse_mame_nes(text) if path.endswith(".xml") else parse_dat(text)
        releases = [r for r in releases if not NOT_RELEASED.search(r.name)]
        by_name = {r.name: r for r in releases}

        ids = dict(bato.get(bsystem, {}))
        for op, s, what, gun, opts, _src, n in checked:
            if s != slug:
                continue
            if op == "+":
                if what in ids:
                    sys.exit(f"{CHECKED.name}:{n}: {what} is in Batocera's list already")
                ids[what] = (gun, opts)
            elif op == "-":
                if what not in ids:
                    sys.exit(f"{CHECKED.name}:{n}: {what} is not in Batocera's list")
                del ids[what]

        # Each release a game's id is found in, as Batocera finds one: its
        # title equal to the id or holding it. The longest id wins, so Point
        # Blank 2 is pointblank2's and not pointblank's.
        picked = {}
        for rel in releases:
            title = rel.title()
            best = None
            for gid in ids:
                if gid in title and (best is None or len(gid) > len(best)):
                    best = gid
            if best:
                picked[rel.name] = (best, *ids[best])
        for op, s, what, gun, opts, _src, n in checked:
            if s != slug:
                continue
            if op == "=":
                if what not in by_name:
                    sys.exit(f"{CHECKED.name}:{n}: no release named {what!r} in {slug}'s database")
                picked[what] = ("(by name)", gun, opts)
            elif op == "x":
                if what not in picked:
                    sys.exit(f"{CHECKED.name}:{n}: {what!r} is not among {slug}'s matches")
                del picked[what]
        titles = [rel.title() for rel in releases]
        for gid in ids:
            if not any(gid in t for t in titles):
                review.append(f"{slug} {gid}: NO RELEASE FOUND")

        # A fingerprint must name gun games only: one another release of the
        # system shares would give that game a gun too, so it is left out.
        keys_of = {}
        for name in picked:
            for key in release_keys(slug, kind, by_name[name]):
                keys_of.setdefault(key, set()).add(name)
        for rel in releases:
            if rel.name in picked:
                continue
            for key in release_keys(slug, kind, rel) & set(keys_of):
                if keys_of[key]:
                    review.append(f"{slug} SHARED {key}, left out: {rel.name} (no gun game) and "
                                  f"{', '.join(sorted(keys_of[key]))}")
                keys_of[key] = set()
        for name, (gid, gun, opts) in sorted(picked.items()):
            keys = sorted(k for k, names in keys_of.items() if name in names)
            if not keys:
                review.append(f"{slug} {name}: NO FINGERPRINT left")
            for key in keys:
                rows.append(f"{slug} {key} {gun} {opts} {name}")
            review.append(f"{slug} {gid:28} {' '.join(keys) or '-':60} {name}")
        counts[slug] = (len(ids), len(picked))

    rows = sorted(set(rows))
    with OUT.open("w") as f:
        f.write("# Home games that take a light gun, by fingerprint (#575). Made by\n")
        f.write("# tools/light-gun-games.py; regenerate rather than edit. Read at:\n")
        f.write(f"#   {BATOCERA[0]} {BATOCERA[1]} resources/gamesdb.xml (MIT)\n")
        f.write(f"#   {LIBRETRO[0]} {LIBRETRO[1]} metadat/no-intro, metadat/redump\n")
        f.write(f"#   {MAME[0]} {MAME[1]} hash/nes.xml (CC0)\n")
        f.write("#   frontend/data/light-gun-games-checked.txt\n")
        f.write("# <slug> <kind>:<value> <gun> <options> <name>\n")
        for row in rows:
            f.write(row + "\n")
    if args.review:
        Path(args.review).write_text("\n".join(review) + "\n")
    shared = [r for r in review if " SHARED " in r or "NO " in r]
    for slug, (games, rels) in counts.items():
        print(f"{slug:8} {games:3} games  {rels:4} releases")
    print(f"wrote {OUT.relative_to(REPO)} ({len(rows)} lines)")
    for r in shared:
        print("CHECK:", r)


if __name__ == "__main__":
    main(sys.argv)
