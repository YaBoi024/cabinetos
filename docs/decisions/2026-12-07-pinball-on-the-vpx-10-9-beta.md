# Pinball plays in Visual Pinball X 10.9's beta, its BGFX build

- **Decided:** Pinball tables play in Visual Pinball X 10.9.0, the VPX
  team's own Linux BGFX (Vulkan) build, pinned to one beta build
  (`10.9.0-7328-01908a0fb`, Beta 2, in this fork: Beta 1's
  files were withdrawn) by its URL and checksum in
  `build_files/install-vpinball.sh`, though VPX's stable line is 10.8, until
  10.9.0 is released.
- **Date:** 2026-12-07
- **Why:** 10.9.0 is the first VPX whose Linux build plays tables that run a
  real machine's ROM (PinMAME as a plugin beside the program); the stable
  10.8 line cannot, has no full controller
  vibration, and is on its way out. The BGFX build draws through Vulkan, the
  console's first choice, and held the television's rate on every table
  tried on the A9. Moving off the beta, to 10.9.0's own release or any
  other, is a pin move like any other
  ([when-an-emulator-pin-moves](2026-10-23-when-an-emulator-pin-moves.md)).
- **Numbers:** #812 (Pinball: Visual Pinball X for RomM's pinball platform).
- **Replaces:** none.
