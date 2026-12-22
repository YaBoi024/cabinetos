# Wii Remote games grey while no Remote is on

- **Decided:** A Wii game that takes neither a Classic Controller nor a GameCube pad is greyed whenever no Wii Remote is on, and lights up as soon as one is turned on, on whatever screen shows it. It says *Turn on a Wii Remote* when a Remote is paired, *Needs a Wii Remote* when none is. A game that requires MotionPlus counts only a Remote whose MotionPlus works here. Wii games that take a Classic Controller or a GameCube pad never grey, and Wii U games are unchanged.
- **Date:** 2026-12-04
- **Why:** A Remote turned on after a Wii game starts is not seen by the game (#590), so a game started with the Remote off cannot be played, and the only way out was to quit. Before this, these games greyed only until the first Remote was ever paired. Greying while it is off stops the start before it happens and says what to do. Like every greyed game, it leaves Home's rows while it cannot start.
- **Numbers:** #781, "Wii games that need a Remote grey out while no Remote is on"; #590, "A Wii Remote turned on after a Wii game starts is ignored by the game"; #758, decided with it.
- **Replaces:** PROJECT.md question 35's rule that these games play while any Remote is paired, and the *Needs a Wii Remote* note on a Remote game's line in [wii-remote-outside-wii-games](2026-10-24-wii-remote-outside-wii-games.md).
