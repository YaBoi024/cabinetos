# The CD-i's two buttons are A and B

- **Decided:** on a pad, A is the CD-i's button 1, B its button 2, and X
  both. OpenCDi's libretro core puts button 2 on X and both on B, so the
  console swaps the RetroPad's A and Y for CD-i in `core_input.cpp`
  (`swapAAndY`), and leaves OpenCDi as it is. The D-pad or left stick
  moves the pointer; RB speeds it up and LB steps the CD-i pad's three
  speeds, as OpenCDi has them.
- **Date:** 2026-12-10
- **Why:** every two-button system on the console uses A and B, and
  OpenCDi's own program does too. It is our choice, not a fault in
  OpenCDi, so it is our code and not a patch to OpenCDi (MMagTech,
  2026-12-10).
- **Numbers:** #821 (Philips CD-i: play CD-i games through OpenCDi, with
  disc swap and light guns).
- **Replaces:** nothing.
