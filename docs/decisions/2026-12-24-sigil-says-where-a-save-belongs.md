# Sigil says where a game's save belongs

- **Decided:** when the console has to know which folder or name a game's save belongs under, it asks Sigil, off the game's own file. It never assumes one answer for a whole system, and never keeps a list of the games that differ. A system found to need this later is done the same way.
- **Date:** 2026-12-24
- **Why:** the console took every Wii disc's save folder to be `00010000`. A disc that installs a channel, Mario Kart Wii among them, uses `00010004`, so its save came back from RomM where the game does not look, and the next one was refused. The disc says which folder it is, Dolphin goes by that same place, and Sigil, which RomM and this console both carry, already reads it. A list of titles would miss every game nobody here owns.
- **Numbers:** #881, "Wii Fit Plus: the save stops reaching RomM, and is put in the wrong folder on another console".
- **Replaces:** none.
