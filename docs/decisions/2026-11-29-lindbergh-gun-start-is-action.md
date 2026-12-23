# In a Lindbergh gun game each gun's Start is also its player's Action button

- **Decided:** in a Lindbergh light-gun game, each gun's Start (the rear left button) also presses that player's Action button, Linux Loader's ActionButton, the board's push 4: player 1's virtual controller's Start for player 1, as the R key already was, and player 2's for player 2, written only in a light-gun game, as player 2's Start is. A controller's Start on that player does the same.
- **Date:** 2026-11-29
- **Why:** no gun reached Action before, so Let's Go Jungle Special's scripted left and right moves, which want each player's Action button, and The House of the Dead 4 Special's grab escape, mashed on the ride's one Action button (read as player 1's), could not be played with guns. Start does nothing while a player is alive in an arcade game, and a game asks for Action only while one plays, so the two never clash. It is Sega's own design in Let's Go Jungle, which has no Action button: each seat's lit Start is its action button (Sega's manual, section 8). RetroBat puts Action on player 1's Start key by default (emulatorlauncher, `Linuxloader.Guns.cs`).
- **Numbers:** #575, "Sinden light guns: plug in and play gun games (waiting on the guns)"; decided at the TV pass of 2026-11-29.
- **Replaces:** none.
