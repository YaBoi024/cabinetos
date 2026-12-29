# A pinball table's Quality is 1440 lines, not 4K

- **Decided:** Visual Pinball X draws a table at 1080 lines at Performance
  and 1440 lines at both Balanced and Quality, with every one of its effects
  and vertical sync at every level, and shows it full screen at the
  television's own size (`quality.cpp`, `vpinballLines`). Quality never draws
  at 4K, though Quality aims at 4K for the other emulators.
- **Date:** 2026-12-08
- **Why:** The levels are judged on the A9, and a pinball table has to hold
  60 frames a second: MMagTech, "30 is unacceptable". At 2160 lines No Good
  Gofers fell to 57; 1944 lines was on the edge, and the heaviest tables
  tried held 60 at 1440, which keeps room for heavier tables. Smaller sizes were no better:
  720 lines was not a steady 60 (the GPU 99% busy), and dropping effects
  stuttered more and lost much of a table's look (MMagTech: "I'd rather have
  effects"). Two levels the same is already how PS3 is set. A table that
  stutters is turned down in its own pause menu.
- **Numbers:** #812 (Pinball: Visual Pinball X for RomM's pinball platform);
  none for the measurements, made on the A9 on 2026-12-07 and 2026-12-08.
- **Replaces:** none.
