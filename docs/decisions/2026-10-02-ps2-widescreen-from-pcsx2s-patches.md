# PS2 games play PCSX2's own widescreen and no-interlacing patches

- **Decided:** PCSX2's patch set (`PCSX2/pcsx2_patches`) ships pinned in the
  image with its "Widescreen 16:9" and "No-Interlacing" patches on. Each
  turns on, by name, only in a game whose file has it; a game with none plays
  as it was made. A GunCon 2 game never gets the widescreen patch
  ([no-widescreen-in-guncon-2-games](2026-11-28-no-widescreen-in-guncon-2-games.md)).
  The rule for every system: a change to the game ships on only where the
  emulator's own team curates it game by game. Only PS2 meets it, so
  GameCube, Dreamcast and N64 keep their widescreen hacks off.
- **Date:** 2026-10-02
- **Why:** the other systems' widescreen settings stretch every game the
  same way and distort it; PCSX2's patches are written and checked game by
  game by the PCSX2 team, meant not to distort. The fixes games need to run
  are not in this set: they come from `GameIndex.yaml`, which the image has.
- **Numbers:** #217, "PS2: ship PCSX2's patches.zip with widescreen on";
  docs/PROJECT.md, question 31.
- **Replaces:** none.
