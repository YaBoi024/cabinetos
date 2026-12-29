# In a PS2 gun game the rear right button is the GunCon 2's calibration shot

- **Decided:** in a PlayStation 2 game played with a Sinden light gun as the
  GunCon 2, a tap of the gun's rear right button is PCSX2's calibration shot,
  not Select. Held a second it still opens the pause menu. The GunCon 2's C
  button has no gun button.
- **Date:** 2026-11-28
- **Why:** Time Crisis II, Time Crisis 3, Crisis Zone, Ninja Assault, Dino
  Stalker and Dead Aim open a GunCon 2 calibration at start-up (their US
  manuals), which waits for the gun to see a black frame after the shot. A
  shot in PCSX2 never sees one, so the trigger cannot pass that screen;
  PCSX2's calibration shot fires and then reports what the real gun reported
  over the black frame (measured with Time Crisis II: the trigger, A and Start
  leave the screen waiting, the calibration shot passes it with the sight on
  the centre). The GunCon 2 has more buttons than a Sinden gun, so one had to
  go: Select does nothing in those manuals but skip Dino Stalker's demos.
  Making every trigger pull a calibration shot was rejected: it holds the
  trigger for about 12 polls and then reports off the screen, which slows
  rapid fire and can reload in games that reload off the screen. Batocera,
  the reference, also gives the calibration shot a button of its own.
- **Numbers:** #575, "Sinden light guns: plug in and play gun games (waiting
  on the guns)".
- **Replaces:** none.
