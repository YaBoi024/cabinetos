# A pinball table's own machine memory starts a new player

- **Decided:** When a table's folder comes with the machine's memory file
  (`pinmame/nvram/<rom>.nv`, or `nvram/<rom>.nv` where older packs put it),
  the console keeps a copy aside as the folder is unpacked
  (`standalone.h`, `keepTableMemory`), and each person's first start on that
  table begins from a copy of it, with no Reset. A table whose folder comes
  with none starts a new player on empty memory and the console presses
  Visual Pinball X's Reset once, as before. After a first game each person
  plays on their own memory, kept in their save.
- **Date:** 2026-12-08
- **Why:** Not every machine comes to life from empty memory and a Reset.
  Beavis and Butt-Head, a Gottlieb System 3 mod, took no coins and no Start
  on the A9, and the empty-started memory then became the player's save, so
  every later start was dead too. Table makers pack a memory file for such
  machines, and Batocera's wiki tells its players to put one in the table's
  folder, in the same two places, so a folder packed for Batocera works
  here as it is. The copy is taken at unpacking and never later: every
  start clears `pinmame/nvram/` for the player's own, so after a first game
  that place holds the last player's memory, and a copy taken then would
  hand one person's scores to the next.
- **Numbers:** #812 (Pinball: Visual Pinball X for RomM's pinball platform);
  #814 (Pinball: Visual Pinball X for RomM's pinball platform (#812)).
- **Replaces:** "Reset only, no starting memory files", chosen earlier the
  same day for the first start's "Factory settings restored" freeze and
  never given a file of its own. Reset is still the whole rule for a table
  that comes with no memory file.
