# The Master System's Light Phaser goes in the gun's player's port

- **Decided:** in a Master System game the home light-gun list names
  ([home-light-gun-games-by-fingerprint](2026-11-28-home-light-gun-games-by-fingerprint.md)),
  with a gun in (a gun started the game, or its trigger brought it in:
  [home-guns-placed-by-who-starts](2026-11-29-home-guns-placed-by-who-starts.md)),
  gun 1's Light Phaser goes in port 1, and gun 2's in port 2 once gun 2's
  own trigger brings it in; until then port 2 holds a pad, which gun 1 and
  player 1's pad press.
- **Date:** 2026-11-28; gun 2 waiting for its own trigger, 2026-11-29
- **Why:** Genesis Plus GX puts the Light Phaser in port 1 itself for the
  games on its own list as they load (`sms_cart_init` in
  `core/cart_hw/sms_cart.c` at our pin), but the word the console gives
  every port as the game loads replaces that, so the console puts it in, by
  its own list (#575, "To decide" 2). Every Phaser game reads the Phaser in
  port 1; Operation Wolf's grenades and Laser Ghost's special weapon are a
  pad's buttons, on the pad in port 2, so gun 1 presses that pad, and so does
  player 1's own pad, which has no port of its own then; gun 2 takes that
  port only once it is used
  ([home-guns-placed-by-who-starts](2026-11-29-home-guns-placed-by-who-starts.md)).
- **Numbers:** #575, "Sinden light guns: plug in and play gun games
  (waiting on the guns)".
- **Replaces:** gun 2's Phaser in port 2 as soon as gun 2 was plugged in,
  until 2026-11-29. Which Master System games take the Phaser was a
  thirteen-ROM list in this file; the home list holds them now.
