# Turn every controller on before Play, not fixed per system

- **Decided:** A controller turned on after a game starts is not made to join it. The wiki's Players section tells players to turn on every controller before pressing Play; a controller turned on later may do nothing until the game is started again. #590 is closed by this, not by a change to the Wii bridge.
- **Date:** 2026-12-12
- **Why:** The Wii Remote is not the only case. Every system that runs as its own program (Switch, PS3, Xbox, Xbox 360, Wii U, Vita, the program-run arcade boards and pinball) gets one virtual controller for each player on at Play, and none is added later. A fix for the Wii alone would leave the same gap everywhere else, and fixing every one was more work and risk than the gap is worth (MMagTech). Systems played on a core inside the console still take a controller turned on mid-game; nothing there changes.
- **Numbers:** #590, "A Wii Remote turned on after a Wii game starts is ignored by the game"; #781, "Wii games that need a Remote grey out while no Remote is on", which stays.
- **Replaces:** #590's plan to fix it in the console's own code, never by patching Dolphin (MMagTech, 2026-10-25).
