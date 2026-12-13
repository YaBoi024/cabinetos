# The left stick moves a Naomi or Atomiswave lever, in the console's own code

- **Decided:** In Flycast, in a port where the game declares a d-pad and no left-stick axis, the console presses the d-pad too when the left stick is pushed past half travel, outside a light-gun game. A game that declares a left-stick axis (a wheel, a handle) is untouched. Flycast is not patched, and no other emulator is changed.
- **Date:** 2026-12-12
- **Why:** Flycast reads the left stick on the Naomi and Atomiswave boards only as a board's analog axis, so a joystick game, Trigger Heart Exelica among them, moved on the d-pad alone. FinalBurn Neo and MAME 2003-Plus already move a lever on the stick themselves, so only Flycast lacked it. One rule from what the game itself declares, never a list of games. It is switched on for Flycast alone: the same rule on every core would make the stick press the d-pad in every NES, SNES and Genesis game, a change nobody asked for. Half travel was agreed on the issue (MMagTech, 2026-10-28). A lever game that Flycast gives no control list of its own, such as Tetris Kiwamemichi, is declared with default axes and stays on the d-pad alone, as before.
- **Numbers:** #675, "Arcade: a Naomi or Atomiswave game with a plain joystick moves only on the d-pad".
- **Replaces:** none.
