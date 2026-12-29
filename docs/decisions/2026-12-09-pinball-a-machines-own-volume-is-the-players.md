# A pinball machine's own volume is the player's to set

- **Decided:** The console never changes a machine's own volume, or any
  other setting behind its coin door. It keeps one sound lean for every
  table (table noises at 60%, the machine's sound at 150%,
  `standalone_vpx.cpp`) and does nothing more by itself. A player who wants
  a machine louder plugs a keyboard into the console and uses the machine's
  own buttons (End is the coin door, 8 and 9 the volume). The wiki says so
  in a few lines and says it is not supported. Whoever runs a library can
  put the memory file that leaves in the table's folder, and every new
  player then starts from it (the decision of 2026-12-08).
- **Date:** 2026-12-09
- **Why:** Tried on the A9 with MMagTech listening. Attack from Mars and No
  Good Gofers start at 12 of 31 and were right at 25, so the quiet is the
  machine's own factory volume. But the machines differ too much for one
  rule: those two answer only with the coin door open, Metallica answers
  with it closed, Terminator 2's number moves and its sound does not, and
  Evil Dead 2 has no such buttons. MMagTech, on the console pressing them
  for everyone: "that's a lot of games we can't account for". A stronger
  lean for every table that runs a ROM (table noises at 15%, the machine's
  sound at 200%, tried the same morning) helped the quiet machines and
  would have changed the ones that were already right. A report of a
  machine misbehaving after such a change has one answer, which is also the
  test: remove the save for that table and it starts fresh.
- **Numbers:** #812 (Pinball: Visual Pinball X for RomM's pinball platform);
  #814 (Pinball: Visual Pinball X for RomM's pinball platform (#812)).
- **Replaces:** nothing. It settles "the machine's sound is too quiet",
  left open on 2026-12-08.
