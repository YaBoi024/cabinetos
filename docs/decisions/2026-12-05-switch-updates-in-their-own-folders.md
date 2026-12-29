# Switch updates and DLC are recommended in their own folders, not bundles

- **Decided:** The wiki recommends a Switch game's updates and DLC as separate files in `update/` and `dlc/` beside the game, not one bundle file holding game, update and DLC. A bundle still plays updated: the console hands Eden the one file, as for any game.
- **Date:** 2026-12-05
- **Why:** RomM ties a game's save channel to the game file's name and size. A bundle replaced by a newer one is almost always another size, so the game no longer finds its saves on RomM until a file of the old name and size is back (measured 2026-12-05 on RomM 5.5.0-beta.3). A new update file beside the game leaves the game file, and so its saves, as they were.
- **Numbers:** #181 "Updates and DLC as separate files in RomM (Switch, PS3, Xbox 360)".
- **Replaces:** none.
