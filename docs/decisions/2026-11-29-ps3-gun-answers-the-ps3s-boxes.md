# On the PS3 with only guns, gun 1 answers the PS3's own boxes

- **Decided:** in a PS3 light-gun game started with a gun, while no controller is seated as a player, gun 1's front right also presses Cross on player 1's virtual controller, which RPCS3's controls name for player 1 even with no pad on, beside the Start, Select and D-pad gun 1 already presses there. With any controller seated, nothing changes. Gun 2 presses no controller. Ordinary PS3 games, and PS3 gun games started with a controller, are as before.
- **Date:** 2026-11-29
- **Why:** the boxes RPCS3 draws for the PS3 (save data, a message to press Cross) read a controller and never a Move (`Emu/RSX/Overlays/overlays.cpp` at our pin), so a player with only guns was stuck at the first one: Time Crisis: Razing Storm at the TV pass of 2026-11-29 (step 32). The front right is already the Move's Cross, so the same button answers both. A gun game is meant to be played with guns alone; with a controller seated, that controller answers the boxes, so nothing changes there. Batocera does nothing here: its RPCS3 launcher writes a controller in RPCS3's controls only for each one plugged in (`batocera_launch_rpcs3/controllers.py`).
- **Numbers:** #575, "Sinden light guns: plug in and play gun games (waiting on the guns)"; decided after the TV pass of 2026-11-29 (question 36).
- **Replaces:** none.
