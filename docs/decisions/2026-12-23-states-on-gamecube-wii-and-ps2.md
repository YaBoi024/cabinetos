# Save states on GameCube, Wii and PlayStation 2

- **Decided:** GameCube, Wii and PlayStation 2 have save states, as the other systems the console plays itself do. No protection is built for a state from before an emulator update: the wiki and the changelog say it may not load, and the game's own save is the one to rely on. No rewind and no fast forward on the three. Triforce, in the same core as GameCube, and every emulator run as a program of its own stay without states. A GameCube or PlayStation 2 game on several discs keeps its disc in the state's name, and that disc is put in before the state is loaded.
- **Date:** 2026-12-23
- **Why:** Players ask for them, and emulators here move seldom, for stability, so a state that breaks at an update is something players accept (MMagTech). Dolphin neither keeps the disc in a state nor checks it, so the console reads the disc's number from the game's memory. Rewind would keep only a few seconds of states this size.
- **Numbers:** #872, "Save states for GameCube, Wii and PlayStation 2"; #871, "PlayStation 2 games on two discs: Change disc in the pause menu, one save per game", which puts a PS2 state's disc in.
- **Replaces:** docs/PROJECT.md, open question 25 (2026-09-21), for these three systems.
