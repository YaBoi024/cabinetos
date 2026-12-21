# The Balance Board is an extra, never a player

- **Decided:** A real Wii Balance Board goes through the Wii bridge as a Wii Remote does, and Dolphin finds it by itself; Dolphin is not patched. It is paired, listed and removed in Settings, Controllers, **Wii controllers**, and is nothing else to the console: no player, no light, no presses in the menus, no battery in the top bar, and it un-greys no game. A game made for it is not greyed while the board is off.
- **Date:** 2026-12-21
- **Why:** Every board game also needs a Wii Remote, so counting the board as a player would take a seat from a person. The bridge already keeps its stand-in while a Remote is off, which libretro's Dolphin needs, and one program for both means one set of Bluetooth faults to fix. Its rules are in a file of their own (`wiibridge/board.cpp`) so a Remote's are not touched. Games are not greyed because, unlike a Remote (#590), a board turned on after the game starts is taken by it: the bridge lets an off board's stand-in go while no game has it open (`boardLetsGo`). Only Wii Fit, Wii Fit Plus and one Dutch game need the board at all; about 130 others just take it. "Wii Remotes" became "Wii controllers" because the panel holds both.
- **Numbers:** none
- **Replaces:** none
