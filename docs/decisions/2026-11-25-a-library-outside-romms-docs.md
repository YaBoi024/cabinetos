# A library laid out outside RomM's documentation is not accounted for

- **Decided:** The console reads only RomM's API, so every layout RomM documents looks the same to it. A report from another layout is pointed at RomM's folder-structure page; no console code is added for it, and the docs do not list what happens to such a library. A question about a file is settled by RomM's own mark on it (`game`, `update`, `dlc`); taking a file RomM marks `update` or `dlc` as the game is a bug.
- **Date:** 2026-10-12, 2026-11-25
- **Why:** The console reads only RomM's API (file IDs, names, sizes, RomM's marks), never server paths, so every documented layout looks the same to it. Code for an undocumented layout would be a fix for one setup.
- **Numbers:** #749.
- **Replaces:** none.
