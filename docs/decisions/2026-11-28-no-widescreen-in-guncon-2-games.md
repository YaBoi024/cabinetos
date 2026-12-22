# GunCon 2 games play without the widescreen patch

- **Decided:** a PlayStation 2 game PCSX2's own GunCon 2 table names never
  gets PCSX2's "Widescreen 16:9" patch, whatever Widescreen choice is kept
  for it, with a gun plugged in or not, and its pause menu has no Widescreen
  row. Every other PS2 game keeps its choice. A game's own 16:9 option, where
  it has one, is untouched.
- **Date:** 2026-11-28
- **Why:** measured on the TV on 2026-11-28 with Time Crisis II (SLUS-20219):
  with the patch on, shots drifted off toward the left and right edges, in
  one player and in split screen; with Widescreen Off and the game started
  again, the edges were exact. The patch widens the drawing, not the game's
  own hit test. The table is PCSX2's, the same that makes a game a light-gun
  game, so the console keeps no list of its own.
- **Numbers:** #575, "Sinden light guns: plug in and play gun games (waiting
  on the guns)"; #368, "PS2: widescreen patches stretch the HUD in games with
  no widescreen of their own (Armored Core 3)".
- **Replaces:** for GunCon 2 games only, the widescreen patch on
  ([ps2-widescreen-from-pcsx2s-patches](2026-10-02-ps2-widescreen-from-pcsx2s-patches.md))
  and the Widescreen row
  ([ps2-widescreen-row](2026-10-12-ps2-widescreen-row.md)).
