# OpenBOR

Games made for the OpenBOR engine, most of them beat 'em ups, play in
AnyBOR. Playing one is like playing any other game here. Setting the games out on the server is
for the library's owner, further down.

## Playing

- **Buttons:** X attacks, A jumps and B does the special move. Y, L1 and R1
  are a game's other attacks, where it has them. L2, R2, L3 and R3 do a
  character's special moves for you. Start pauses.
- **Saves and high scores sync with your server**, one set for each person.
  Saves that came inside a game's download are not used.
- **Save states and fast forward, no rewind.** A state can't be saved
  while a game plays one of its videos, such as an intro: *Couldn't save
  the state*. Try again once it ends.

## Setting it up, for the library's owner

- **Put each game on your server as a zip of its whole download**: the
  folder you unpacked, its `.exe` and all. A game's one `.pak` file plays
  too. A game that came as a 7z or RAR plays once you pack it again as a
  zip. A game uploaded as a folder does not play.
- **The right OpenBOR engine is picked for each game**, from its `.exe`.
  A game put on your server as its one `.pak` takes the engine named in its
  file name instead, for example *Streets of Rage Remake [Build 3400].pak*.
  Rename it before its first Play: renaming a game later starts its saves
  afresh.
- **A zip needs room on the console's drive** while it plays, about the size
  of the game unpacked.

## If a game says *Couldn't start this game*

- **It came as a 7z, a RAR or a folder:** pack the whole download as a zip.
- **Its `Paks` folder holds a tiny or empty `.pak` next to a `data`
  folder:** delete the `.pak` and zip it again. The `data` folder is the
  game.
- **Its game folder is called `Data`:** rename it `data`, in lower case.
- **It has a big `data.dat` or another odd file, and neither a `.pak` nor a
  `data` folder:** it is wrapped for Windows. Unpack it with
  [evbunpack](https://github.com/mos9527/evbunpack) first.
- **None of these:** put its `.pak` on your server on its own, with an
  engine in its name, such as *My Game [Build 6391].pak*. Try 6391 first,
  then 7142.

A game that came only as a `.spk` can't be played.
