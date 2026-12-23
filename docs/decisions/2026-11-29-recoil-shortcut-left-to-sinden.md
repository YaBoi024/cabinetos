# Sinden's recoil shortcut is left to Sinden

- **Decided:** with the console's Recoil switch off, a gun's D-pad held up five seconds in a game still turns that gun's recoil on, by Sinden's own shortcut, until the game ends and the next game's copy of Sinden's software loads the switch's Off again. The console does not undo it, and the wiki says so.
- **Date:** 2026-11-29
- **Why:** the shortcut lives in Sinden's software, and `IAgreeRecoilTermsInLicense 0` does not hold it back: measured on the reference console on 2026-11-27 and again at the TV pass of 2026-11-29 (step 12). It works only while a copy runs, a light-gun game or calibration, and lasts until a copy starts again. The one way to undo it is to start that gun's copy again with recoil off when the hold is seen, which leaves the gun without aim for about three seconds in the middle of a game (a copy streamed 2.8 s after it was asked for, the same night) and adds a restart that could itself fail. Batocera does nothing here either: its gun script writes `EnableRecoil` alone (`virtual-sindenlightgun-add`). Whether Sinden can lock the shortcut out is a question in the email to Sinden.
- **Numbers:** #575, "Sinden light guns: plug in and play gun games (waiting on the guns)".
- **Replaces:** the line in [one-sinden-copy-per-gun](2026-11-27-one-sinden-copy-per-gun.md) that said Off held the shortcut back.
