# PlayStation 4 games are .zar files

- **Decided:** A PlayStation 4 game plays from a `.zar`, and nothing else: no `.pkg`, no zip, and no folder of loose files. An update is a `.zar` of its own in the game's `update/` and an add-on one in its `dlc/`; a `.zar` with the update already merged into it plays too. The console unpacks nothing. The library's owner converts a game on a computer before adding it to RomM.
- **Date:** 2026-12-28
- **Why:** shadPS4 reads a `.zar` as it is, so a game takes its own size on the drive and starts as soon as it is downloaded. A `.pkg` or a zip would have to be unpacked first, which needs the room twice and minutes at the first Play, and shadPS4 cannot open a `.pkg` itself.
- **Numbers:** #710 "PlayStation 4 (shadPS4)".
- **Replaces:** none.
