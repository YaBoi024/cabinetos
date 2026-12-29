# A Widescreen row for PS2 games with a patch

- **Decided:** widescreen stays on by default in every PS2 game whose patch
  file has a "Widescreen 16:9" section. Those games, and only those, get
  **Widescreen: On / Off** in the pause menu, for everyone, kept per game on
  the console in `config/ps2-widescreen.json` (`{"<rom id>": "off"}`), from
  the game's next start; a GunCon 2 game gets no row, since it never has the
  patch ([no-widescreen-in-guncon-2-games](2026-11-28-no-widescreen-in-guncon-2-games.md)).
  No list of good and bad patches.
- **Date:** 2026-10-12
- **Why:** a player found Armored Core 3 stretched: some patches widen only
  the 3D view and leave the HUD, menus and videos stretched, and nothing in a
  patch file says which kind it is. A list of good and bad patches would be a
  per-game fix. Accepted: a player sees a stretched HUD the first time, until
  they find the row.
- **Numbers:** #368, "PS2: widescreen patches stretch the HUD in games with
  no widescreen of their own (Armored Core 3)"; docs/PROJECT.md, question 31.
- **Replaces:** none.
