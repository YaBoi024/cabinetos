# A Remote or board a Wii game let go comes back on a button press

- **Decided:** Our Dolphin core carries one small patch, 14 lines in `WiimoteReal.cpp` and one in `WiimoteReal.h`: while no game has a real Wii Remote or Balance Board, Dolphin still notes which of its buttons are down, so a press connects it again, as on a Wii. It is offered to Dolphin itself once tried there with a real Remote, and dropped here when a pin has it.
- **Date:** 2026-12-22 (MMagTech)
- **Why:** A Wii game drops a board it does not want and any controller left alone for about five minutes, and expects a press to bring it back. Dolphin means to do that, but a tidy-up in 2019 (dolphin-emu/dolphin#7871) had it throw those presses away, so in Shaun White Skateboarding the board never came back. Without the patch, saving and loading a state in place also reconnects everything, but it writes 103 MB, holds the game for up to half a second, and drops every Remote in play; it is the fallback. Only the buttons held now are kept, never a queue, so nothing old reaches a game. It is for every game, not for one.
- **Numbers:** #866
- **Replaces:** "Dolphin is not patched" in [the-balance-board-is-not-a-player](2026-12-21-the-balance-board-is-not-a-player.md)
