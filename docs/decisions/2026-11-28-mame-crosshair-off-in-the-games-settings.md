# MAME 0.289's crosshair is turned off in each gun game's own settings file

- **Decided:** before a MAME 0.289 light-gun game loads, the console writes
  every player's crosshair off into that game's own MAME settings file,
  `cfg/<set>.cfg` in the person's save folder for the game, the file MAME's
  Crosshair Options menu writes. Only the crosshairs in it change; what else
  MAME keeps there, a DIP switch a person set in MAME's menu among it, stays
  as MAME wrote it.
- **Date:** 2026-11-28
- **Why:** #575 turns every emulator's crosshair off, since the gun aims for
  real. MAME 0.289 draws its own for each gun player whose aim moves, and
  neither libretro's core options nor MAME's ini have a setting for it at our
  pin (`src/emu/crsshair.cpp`): its visibility is read from a game's settings
  file alone, never from `default.cfg` or a controller file. Two other ways
  were weighed. A see-through picture in MAME's crosshair folder would hide
  every crosshair with one file for every game, but MAME would still believe
  it showed one, and the trick would not say what it was for. MAME's own
  default, a crosshair that fades after three still seconds, shows the whole
  time a gun moves. The settings file is MAME's own switch for this, and the
  only change is the one a player could make in MAME's menu.
- **Numbers:** #575, "Sinden light guns: plug in and play gun games (waiting
  on the guns)".
- **Replaces:** none.
