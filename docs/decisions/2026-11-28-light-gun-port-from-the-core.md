# A core that knows its gun games keeps its own choice of gun port

- **Decided:** a core that puts its own gun in, from what it knows of each
  game, keeps its choice, and the console never overrides it. On the NES,
  FCEUmm's ports 1 and 2 are told the core's "Auto" in every game, whoever
  is playing, and port 5 as before. On a Genesis or Sega CD, Genesis Plus
  GX's port 2 is told nothing in a game a gun's press on Play started
  ([home-guns-placed-by-who-starts](2026-11-29-home-guns-placed-by-who-starts.md)),
  and as in any game otherwise. The console learns which port holds the gun,
  and that the game is a gun game at all, from the ports the core reads a
  light gun from; gun 1 answers on the first of them, gun 2 on the next. The
  border goes up once the core has read a gun and a gun is in.
- **Date:** 2026-11-28
- **Why:** FCEUmm already knows which games take a Zapper and in which
  port (its `src/ines.c`, by each game's CRC; Duck Hunt's is port 2), and
  Genesis Plus GX which take the Menacer or Justifiers, by the game's
  header, each with its own aim offsets: the one source that always agrees
  with what the core does, where a list of our own could miss a game (the
  reason #575 rule 3 gives for refusing none). The console used to tell port 2
  "nothing" when no second player sat down, which unplugged Duck Hunt's
  Zapper, and a pad when one did, which replaced Genesis Plus GX's Menacer.
  libretro has no call by which a core says which device it chose, so
  reading where it asks for a gun is the only way to know. A port 2 told
  "Auto" in an NES game that takes no gun holds a pad nobody presses, as on
  the real console. Genesis Plus GX's choice is kept only in a game a gun
  started because Body Count and Lethal Enforcers also play with two pads,
  and nothing can bring the core's choice back once a pad replaced it: a
  game started any other way is not read for a gun until it is started
  again with one.
- **Numbers:** #575, "Sinden light guns: plug in and play gun games
  (waiting on the guns)".
- **Replaces:** none.
