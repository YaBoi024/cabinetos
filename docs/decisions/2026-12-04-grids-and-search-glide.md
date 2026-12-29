# Grids and Search glide too, a little slower

- **Decided:** a system's grid of games and Search's results glide by the one rule every list follows (glide.h) when their games move: a Wii Remote or a light gun coming or going, or another letter typed. In a grid a cover that only stepped back or on past the end of its row slides there across the rows; one that jumped past others fades out and in again. A greyed card's grey fades over the same time. Every glide on the console takes 0.52 s, not 0.45.
- **Date:** 2026-12-04
- **Why:** with no Remote on, every Wii game that needs one goes to the end of the grid, and back when one comes on; the grid changed in one frame and looked frantic (#781). A grid fading every cover that wrapped onto another row would fade most of it, so in a grid they slide. MMagTech judged 0.45, 0.6 and 0.52 on the TV and chose 0.52: 0.45 read as a little quick for a row of covers moving at once.
- **Numbers:** #781, "Wii games that need a Remote grey out while no Remote is on". It reuses #730's glide ([library-keeps-up-with-romm](2026-11-23-library-keeps-up-with-romm.md)).
- **Replaces:** none. It changes the glide's time in [settings-rows-glide](2026-11-28-settings-rows-glide.md).
