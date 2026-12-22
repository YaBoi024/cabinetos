# A Saturn light-gun game shows the whole picture

- **Decided:** in a Sega Saturn light-gun game, Beetle Saturn shows all 240 lines of an NTSC picture (`beetle_saturn_initial_scanline` 0, `beetle_saturn_last_scanline` 239) in place of its default 8 to 231, so the gun's aim lands where it points. Every other Saturn game keeps the default.
- **Date:** 2026-11-28
- **Why:** Beetle Saturn moves the aim by the picture's height less 240 lines, which is right only for a whole NTSC picture or PAL's from line 16. At its own NTSC default every shot landed 24 lines high, a tenth of the picture, in Virtua Cop 2 and The House of the Dead; shown whole, within 0.2% of the screen (measured on the reference console with the core's crosshair). The other ways were a change to Beetle Saturn itself, which is not ours to make without a word, or asking the player to set the gun up in each game, which #575 rule 2 rules out. The cost is eight black lines above and below a 224-line game, in its gun games only.
- **Numbers:** #575, "Sinden light guns: plug in and play gun games (waiting on the guns)".
- **Replaces:** none.
