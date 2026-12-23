# The cache keeps room for saves and updates

- **Decided:** every step that writes a game clears the cache until what the
  step will peak at is free with the room the drive keeps for itself on top:
  the save floor on every drive, and the system reserve on the console's own
  drive only. A system update's download clears the cache down to that room
  first. A step is refused (*Not enough space*) only when the step itself
  does not fit; the save floor and system reserve are cleared for, never
  refused for. A Download counts what the game takes at its peak, its zip and
  what that unpacks to, for where it goes and whether it may be kept, and a
  keep is held to the same room: the system reserve and the upload queue only
  on the console's own drive. The system reserve is 8 GB, up from 5 GB: the
  published image measured 6.25 GiB compressed on 2026-11-30, too much for a
  full re-pull in 5 GB, and 8 GB leaves it room to grow.
- **Date:** 2026-11-30
- **Why:** the cache filled the drive by design and a download cleared only
  what it asked for, so on a full console a save, a state or an update found
  no room and nothing ever cleared any for them. Refusing a game that fits
  for want of the reserve, as Steam's check does, would say *Not enough
  space* while there is space; clearing the cache keeps the reserve whenever
  only the cache holds it, and what else holds it (kept games) is already
  refused at Download. The system, the update and the upload queue are on
  the console's own drive only, so asking a games drive for their room
  refused a Download to a drive with room for the game; the save floor stays
  on every drive because an Xbox game writes its saves into the drive image
  in its own game folder, wherever that is.
- **Numbers:** #766 (A full drive leaves no room for saves, save states or a
  system update), #767 (A game kept as a zip inside a folder unpacks without
  asking for room), #768 (Xbox: a full disc dump is cut down without asking
  for room), #769 (Download chooses a drive by a zipped game's zip size, not
  by what it unpacks to); found in #764's room review. The games drive's
  reserve was found in this work and has no issue.
- **Replaces:** the reserve checked only when keeping and never against the
  cache, on whichever drive took the game (cache.h, from docs/PROJECT.md
  Phase 4).
