# cabinetos-wii-bridge

A stand-in for each real Wii Remote, so Dolphin and Cemu get a Remote that works
(issue #200). Its own program, and **GPL-2.0-or-later, not MIT**, because it
carries Dolphin's extension encryption (`encryption.cpp`/`.h`, from
libretro/dolphin 1a0f97270b, credited in each file). The console app (MIT) only
starts it.

What it does and why is at the top of `bridge.cpp`, which finds each Remote and
board, makes its stand-in and runs the loop. A Remote's rules, which a board
follows too, are in `remote.cpp`; the board's own in `board.cpp`; the Miis in
`mii.cpp`. In short: it keeps a copy's
Nunchuk unencrypted (copies drop it when a game writes the encryption key) and
encrypts for the game itself; gives every Remote Nintendo's id (Cemu looks only
for that); keeps the stand-in when a Remote goes off (libretro's Dolphin crashes
when a held Remote vanishes) and replays the game's setup when it comes back; and
switches a Remote off when a game lets it go. A Wii Balance Board gets the same
stand-in, with an id of its own, which goes with the board when no game has it
open (`board.cpp`), and whose light it keeps on while it is connected; the
bridge never switches a board off, the console app does. And it keeps the Miis a game sends
to a Remote on the console instead (#275): the Remote's Mii area is answered from
one file per player light, in the folder the console app gives it as its one
argument (`/var/lib/cabinetos/wii-remote-miis`); the Remote is never written
there.

Build (in the builder container): `make`. `make test` builds and runs
`pacing-test.cpp` (#480): with no Remote, it checks that a Remote coming back,
or a Mii read, never keeps the other Remotes waiting, and that the setup and
the Mii answers still go out in order and as far apart as before; and that a
Remote Linux's own Wii Remote driver also takes (Nintendo's) gets the game's
report mode and rumble put back after the driver, while a TechKen is sent
nothing (#548); and that a Balance Board's reads are never answered with a
Remote's Miis, and its light stays on whatever light a game asks for; and
that a Remote a game lets go is switched off, and a board is not.

The image carries it as `/usr/libexec/cabinetos-wii-bridge`, which is where the
console app looks (frontend/src/wiiremote.cpp). CI builds it beside the frontend
and runs `make test` (.github/workflows/build-frontend.yml),
ci/stage-image-payload.sh collects it, and build_files/install-frontend.sh
installs it in the frontend layer.
