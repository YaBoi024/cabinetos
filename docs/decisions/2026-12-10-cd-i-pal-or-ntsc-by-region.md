# A CD-i game runs NTSC when RomM says USA or Japan, PAL otherwise

- **Decided:** the console sets OpenCDi's region from the game's regions
  in RomM (`regionOptions`, `coreoptions.cpp`). A game listing USA or
  Japan, USA and Europe included, runs NTSC at 60 Hz; Europe, any other
  country, or no region at all runs PAL at 50 Hz. OpenCDi's own "auto" is
  not used.
- **Date:** 2026-12-10
- **Why:** OpenCDi's "auto" reads the file name, and it runs a "(USA,
  Europe)" disc PAL, slower than an American player knows it. RomM's
  regions are what the console already knows about every game, the same
  for every file name. Left to the planning session by MMagTech, and
  decided there.
- **Numbers:** #821 (Philips CD-i: play CD-i games through OpenCDi, with
  disc swap and light guns).
- **Replaces:** nothing.
