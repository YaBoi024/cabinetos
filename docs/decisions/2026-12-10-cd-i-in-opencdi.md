# Philips CD-i plays in OpenCDi, with two patches of ours

- **Decided:** CD-i games play in OpenCDi's libretro core, built from
  source with cargo in the builder, pinned at v0.4.4
  (`12b4a2b456ce002cf0960a92b6f9ea42bdcf21c8`). Not same_cdi, libretro's
  own CD-i core. Two patches go into its libretro core, both in
  `crates/opencdi-libretro/src/lib.rs`, both asserted line by line in
  `cores/build-core.sh`, both to be offered to OpenCDi: libretro's disc
  control and `.m3u` lists, so a game on two discs can change disc; and
  the click on PLAY CD-I that OpenCDi's own program makes for the player,
  copied from it step for step, with a setting (`opencdi_autoplay`, on by
  default) that turns it off as the program's `--no-autoplay` does.
- **Date:** 2026-12-10
- **Why:** same_cdi's CD-i reads only a relative mouse, so a Sinden gun
  cannot aim in it; OpenCDi reads libretro's pointer, so the gun games
  play. OpenCDi's libretro core had no disc control, and it stopped every
  game on the CD-i's own menu waiting for a click its own program makes
  by itself (found on the first headless run; MMagTech: "make sure it can
  benefit everyone and that it's pretty close in line to what they do in
  the actual program").
- **Numbers:** #821 (Philips CD-i: play CD-i games through OpenCDi, with
  disc swap and light guns).
- **Replaces:** nothing. CD-i was not playable before.
