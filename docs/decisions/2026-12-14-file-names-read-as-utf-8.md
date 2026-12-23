# File names are read as UTF-8 by the whole program

- **Decided:** the frontend sets LC_CTYPE alone, to glibc's own C.UTF-8, as its first step (`main.cpp`). Every other part of the locale stays C, so numbers, sorting and messages are as before. This replaces a UTF-8 locale switched on for one thread at a time around the save code's zip reads (`cab::Utf8Names`, removed).
- **Date:** 2026-12-14
- **Why:** in the C locale libarchive cannot give a name a zip marks as UTF-8 outside ASCII, and warns. The save code had its own fix since #346, and a game's archive had none: Initial D Arcade Stage 8 Infinity, with two Japanese names, unpacked 1,643 of its 5,913 files and said Not supported. One setting for the program covers every reader, the ones not written yet included. LC_CTYPE alone, rather than LC_ALL, because a decimal point read or written by a library (a settings file, a core's options) must stay a point.
- **Numbers:** none for the fault itself (found on the TV, 2026-12-14); #346 "Save channels" for the save code's earlier fix.
- **Replaces:** none.
