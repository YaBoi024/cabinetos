# Search follows the tile

- **Decided:** Search finds a game its system's grid shows greyed (a Wii game whose Remote is off, a light-gun game with no gun, an arcade set marked *Not supported*): greyed, last among the results as in the grid, saying why, and opening the same page. A game no grid shows is still left out.
- **Date:** 2026-12-04
- **Why:** Search offered only games that could start now, so it said *Nothing matches* for a game the library has (Virtua Cop 3 with no gun, found at the Chihiro TV run). With Wii Remote games greyed whenever the Remote is off (#781), that would hide them most of the time. A greyed result says why, where an empty one looked like a missing game.
- **Numbers:** #758, "Search says Nothing matches for games its system's tile shows dimmed"; #781, decided with it.
- **Replaces:** the rule in `search.cpp` that a result this console cannot start is not offered.
