# Home light-gun games are known by what their files hold, from one list

- **Decided:** one list says which home games take a light gun, on every home
  system the console plays them on, and the console knows a game by what its
  file holds, never by its name: a cartridge by the CRC32 of its ROM (on the
  NES without its 16-byte header), a PlayStation, PS2, PS3, Saturn, Sega CD
  or Dreamcast disc by the product code its own header holds, and a 3DO disc,
  or a PlayStation, Saturn or Sega CD disc whose code is not on the list, by
  the length and CRC32 of its data track. The same release is known in every
  form the console takes it in, a cartridge loose or in an archive, a disc as
  a CHD, a sheet with its tracks, a CloneCD or cdrdao image, an .iso, a
  .gdi, a .cdi, an EBOOT or a list of discs. Only official releases are on it,
  every region and revision: no hacks, no translations, no prototypes, betas,
  demos or pirate copies. It is made by `tools/light-gun-games.py` from
  Batocera's list of gun games, with the games it misses and less the ones it
  has wrong, each with its source in `frontend/data/light-gun-games-checked.txt`,
  and the fingerprints come from No-Intro's and Redump's databases (MAME's
  software list for the NES), all read at pinned commits. A game is added
  when its gun plays the game, a whole stage or a mode of it; a gun used only
  in a bonus game, a minigame or an easter egg is not enough. The additions
  go back to Batocera, with thanks.
- **Date:** 2026-11-28
- **Why:** each system's work had found its gun games its own way, by
  Batocera's names or by a list in the source, and names fail both ways: a
  renamed file loses its gun, and Assault City's pad and Light Phaser
  versions share one name, so the pad version would get a Phaser over its
  pad. What a file holds is the same whatever it is called. A disc's
  checksum changes when it is kept as a CHD, but its product code does not,
  and reading it costs a few sectors. Redump lists the code printed on the
  box, which is not always the disc's (Virtua Cop 2's USA disc says
  MK-81043, its box 81052; Sega CD Mad Dog McCree's disc T-11105, its box
  T-111015), so a CD whose code is not on the list is asked by its data
  track, and only when that track is as long as a gun game's, so no other
  game pays for it; a CHD's is decompressed once and remembered, and a
  cooked .iso of a Mode 1 track is rebuilt raw, since its EDC and ECC follow
  from its data, so the track Redump hashed comes back. The 3DO's
  discs hold no product code at all. The NES's No-Intro set counts each ROM
  with No-Intro's own header, which a player's copy rarely has (MMagTech's
  Duck Hunt does not), while MAME's lists the ROM alone. A list made by
  hand would drift from the databases; one generated at pins can be made
  again when they move.
- **Numbers:** #575, "Sinden light guns: plug in and play gun games
  (waiting on the guns)".
- **Replaces:** the name-based lists the system branches of #575 made the
  same day and never merged (home-light-gun-games-by-batoceras-list,
  home-light-gun-games-from-batocera), and the Light Phaser list of
  master-system-light-phaser-list, whose port rule stays as
  [master-system-light-phaser-port](2026-11-28-master-system-light-phaser-port.md).
