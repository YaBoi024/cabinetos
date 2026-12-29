# Game updates and DLC

Switch, PlayStation 3, PlayStation 4 and Xbox 360 games play with their updates and DLC,
straight from your RomM server. Other systems play the game alone.

## What to expect

Updates and DLC are an advanced feature. They work best if you already
know how updates and DLC behave in the emulators themselves: Eden for
Switch, RPCS3 for PlayStation 3, shadPS4 for PlayStation 4 and Xenia for
Xbox 360. CabinetOS hands
each emulator the files RomM holds, and the emulator does the rest, so a
game whose update or DLC does not work in its emulator will not work here
either.

Every game handles its own updates and DLC differently, so a few general
rules:

- **Keep the game's newest update.** Most DLC needs it, and without it the
  game may say the content is unavailable, or freeze. On PlayStation 3,
  keep every update, not only the newest.
- **Updates go in `update`, DLC in `dlc`.** An Xbox 360 package named
  "Data for Title Update" is DLC, not the update.
- **If a game misbehaves** with its updates or DLC, take them out of RomM,
  rescan, and the game plays as it shipped.

**Something wrong?** [Send a report](troubleshooting.md#reporting-a-problem).
It shows which files the console used and why any were left out. Help with
a particular game's updates or DLC may be limited, though, since so much
depends on the game, its files and its emulator.

## Putting them in RomM

Use RomM's own layout: the game in a folder of its own, with an `update`
folder and a `dlc` folder inside it, then scan.

```
roms/switch/Some Game/
    Some Game.nsp
    update/
        Some Game v1.5.nsp
    dlc/
        Some DLC.nsp
roms/ps3/Rock Band 3/
    Rock Band 3 (USA).iso
    dlc/
        song pack.pkg
        UP8802-BLUS30463_00-RBSONGPACK000001.rap
```

- **The names do not matter,** except a PlayStation 3 licence's (below).
  The console reads each file to see which game, which edition and which
  version it is.
- **The newest update and every DLC.** The console always uses the newest
  update made for the game and every DLC. There is no setting: if it is in
  RomM, it is used.
- **Switch:** `.nsp` or `.xci` only. Keep updates and DLC as their own
  files rather than one bundle: a bundle replaced by a newer one is a
  different file, and RomM no longer connects the game to its saves until
  the old one is back.
- **PlayStation 3:** put each DLC's `.rap` licence beside it in `dlc`, and
  never rename it. A licence holds nothing that says which DLC it unlocks,
  so RPCS3 matches it by its name, the DLC's content ID
  (`UP8802-BLUS30463_00-RBSONGPACK000001.rap`); a renamed one leaves the
  DLC locked. A disc game keeps its `.iso`; its updates and DLC install
  beside it.

- **PlayStation 4:** each update and each DLC is a `.zar` of its own, in
  `update` and `dlc`. A `.pkg` in either is left out. A game converted
  together with its update needs no `update` folder.

## Saves

The console plays your current save with whatever updates and DLC RomM has.
Take an update away and a save made with it may not load: put the update
back.

## A wrong file?

Remove it from RomM, scan, and press Play. The console follows the server:
a removed file is gone from the game at the next Play, and a PlayStation 3
game installs itself again from what is left.

## Is it in?

The game shows it: most show their version on the title screen or main
menu, and DLC appears where it belongs (new songs, maps or characters).
Nothing about updates or DLC shows on the console's own screens. A
[diagnostic report](troubleshooting.md#reporting-a-problem) has a part,
*Game updates and DLC*: for each of these games played lately, every file
at its last Play, used or left out and why: another game, another edition,
an older update, a file it cannot read, or what RPCS3 said when it refused
one.
