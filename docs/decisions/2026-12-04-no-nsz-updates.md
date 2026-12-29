# No .nsz Switch updates or DLC

- **Decided:** A Switch update or DLC in RomM is used only as `.nsp` or `.xci`. An `.nsz` (or any other file) in `update/` or `dlc/` is left out and said so in the log.
- **Date:** 2026-12-04
- **Why:** Eden reads only `.nsp` and `.xci` from a content folder (its `registered_cache.cpp`, ScanDirectory), RomM converts only the game's own `.nsz` for the console (#877), and no `.nsz` update has been seen in a player's library. Unpacking one would be a second copy of every update for a file nobody has asked about.
- **Numbers:** #181 "Updates and DLC as separate files in RomM (Switch, PS3, Xbox 360)".
- **Replaces:** none.
