# No rewind for OpenBOR games

- **Decided:** OpenBOR games, in AnyBOR, have no rewind: the pause menu
  shows none and the console takes no rewind snapshots for them
  (`savetable.cpp`, `kNoRewind`). Save states stay, as on every other core
  that has them.
- **Date:** 2026-12-09 (agreed with MMagTech)
- **Why:** each AnyBOR state is 64 MiB, so inside the 192 MiB the console
  keeps for rewind the big games keep about 4 seconds (Final Fight and
  Cadillacs, measured on the reference console) and the small ones about
  15. Rewind that reaches a different distance in each game, and only a
  few seconds in the biggest games, is not the rewind every other game
  has.
- **Numbers:** #819 (OpenBOR games through AnyBOR).
- **Replaces:** none.
