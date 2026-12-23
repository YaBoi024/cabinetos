# A game AnyBOR refuses closes with "Couldn't start this game"

- **Decided:** when AnyBOR will not play a game (a protected SPAK pack, a
  7z or RAR, anything it cannot pick an engine for), the console closes the
  game and says "Couldn't start this game" on the game's page, as for any
  game a core will not load. It knows by watching AnyBOR's log for its
  error line, `[OpenBOR] <reason>` at error level (`core.cpp`,
  `logCallback`; `play.cpp`, `watchCoreRefusal`), and a check in
  `cores/build-core.sh` stops the build if that line's form changes at a
  pin move.
- **Date:** 2026-12-09 (left to the build session by MMagTech)
- **Why:** AnyBOR answers that the game loaded and then draws its own error
  page, which ends with advice to change the engine in its core options,
  something the console does not offer. Left as it is, a player sees a page
  from another program telling them to do something they cannot, and no
  way out but the pause menu. The load's answer alone never tells. Asking
  AnyBOR to report a failed load as a failure was weighed and left for
  later: it needs a change upstream, and the line is already there.
- **Numbers:** #819 (OpenBOR games through AnyBOR).
- **Replaces:** none.
