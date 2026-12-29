# A PS2 gun game started with a gun is drawn by the console

- **Decided:** a PlayStation 2 light-gun game (one PCSX2's own GunCon 2 table
  names) started by a gun's press on Play, with a gun plugged in, has no
  PCSX2 window of its own: the console draws its picture, copied back from
  PCSX2, inside the white border as in every other gun game, with PCSX2 held
  at 3x. Started any other way, it keeps PCSX2's own window, as every other
  PS2 game; a gun that comes in later, on its trigger
  ([home-guns-placed-by-who-starts](2026-11-29-home-guns-placed-by-who-starts.md)),
  has its border drawn over the edges of PCSX2's picture.
- **Date:** 2026-11-28
- **Why:** the border has to be round the picture (#575 rule 9), and since
  #226 PCSX2 draws in a window of its own under gamescope, which no setting
  of PCSX2's shrinks without stretching it. Under gamescope no game window
  can be smaller than the screen: measured in gamescope 3.17, neither SDL
  nor xdotool could resize PCSX2's window, and gamescope's Vulkan layer keeps
  PCSX2's pictures at the window's size. The copied picture is the way PS2
  played until #226, and the copy held Quality at 3x then (quality.cpp).
  Taking the copy only when a gun starts the game keeps every player who
  starts with a controller exactly as before.
- **Numbers:** #575, "Sinden light guns: plug in and play gun games (waiting
  on the guns)"; #226, "PS2: show the picture without copying every frame
  off the graphics chip".
- **Replaces:** none.
