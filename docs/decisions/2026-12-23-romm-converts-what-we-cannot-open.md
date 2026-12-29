# RomM converts what no emulator here opens

- **Decided:** A game in a format its emulator cannot open, and that RomM's converter makes a playable file of, shows as any other game and comes down converted on Play or Download: a Switch `.nsz` as `.nsp`, a Switch `.xcz` as `.xci`, a 3DS `.cia` as `.cci`, a PSP `.zso` as `.iso`. One list for every system (`frontend/src/convert.cpp`). One the server cannot convert, or whose owner has not turned conversion on, is greyed and says why, and nothing comes down. Nothing is converted that plays as it is, and no file in the library is changed: RomM's "Convert library" is not used, and the wiki does not suggest it.
- **Date:** 2026-12-23
- **Why:** Some libraries hold games only in these formats, and hiding them left their owners asking where the games were. RomM already does the work on the server, so the console carries no converter. Not to save space, since a conversion makes the player wait. Left out: a PSP `.dax`, which almost nobody has, and a Saturn `.iso`, which RomM turns into a CHD Beetle Saturn does not read.
- **Numbers:** #877, "Play games in formats we can't open, through RomM's converter"; #524, "Nintendo 3DS through Azahar's own libretro core (decrypted dumps)".
- **Replaces:** hiding 3DS CIA games everywhere (docs/PROJECT.md, 2026-10-20).
