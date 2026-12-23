# Arcade

Arcade games come in two kinds here. Most play from MAME's sets: put each in
its folder, add a BIOS where one is needed, and it plays. That is this page,
with Sega Chihiro and Triforce. The rest come from arcade boards that were PCs running
Linux or Windows, and each kind needs setting up once, on a page of its own:

- [Linux Arcade](linux-arcade.md): Sega Lindbergh, Raw Thrills and other
  boards that ran Linux.
- [Windows Arcade](windows-arcade.md): games from boards that ran Windows.

## Where each game goes

**One folder for each system**, named the way RomM knows it:

| Folder | Games |
|---|---|
| `cps1`, `cps2`, `cps3` | Capcom CPS1, CPS2 and CPS3 |
| `neogeomvs`, `neogeoaes` | Neo Geo |
| `naomi`, `naomi2`, `naomigd`, `atomiswave` | Sega Naomi, Naomi 2 and Naomi GD-ROM, and Sammy Atomiswave |
| `stv` | Sega ST-V |
| `model2`, `model3` | Sega Model 2 and Model 3 |
| `chihiro` | Sega Chihiro ([below](#chihiro)) |
| `triforce` | Triforce ([below](#triforce)) |
| `lindbergh` | Sega Lindbergh ([Linux Arcade](linux-arcade.md)) |
| `teknoparrot` | Games from Windows-based boards ([Windows Arcade](windows-arcade.md)) and from Linux-based boards such as Raw Thrills' ([Linux Arcade](linux-arcade.md)) |
| `fbneo`, `fba` | FinalBurn Neo sets |
| `gaelco` | Gaelco |
| `arcade`, `mame` or `mame-advmame` | everything else |

All of them are one Library tile, **Arcade**, in RomM's title order. The line
beside its heading names the focused game's folder: *Metal Slug ·
NeoGeoMVS*. Everywhere else an arcade game's system is *Arcade*. A game in
two folders shows twice. For one board on its own, make a RomM collection of
it.

## Setting out the sets

1. **Use non-merged sets**, for MAME 0.289 or MAME 2003-Plus (0.78), as zip
   or 7z. MAME 0.289 sets also play in FinalBurn Neo, Flycast, sm2-emu and
   Supermodel. MAME 2003-Plus and Supermodel play only zip, so keep Model 3
   games as zip.
2. **Keep each set's own name**, for example `sf2.zip`. The name and the
   files inside it pick the emulator.
3. **A game with a disc is one folder** with the zip and its CHD side by
   side, for example `cps3/sfiii3/sfiii3.zip` and
   `cps3/sfiii3/cap-33s-2.chd`. Use the CHD that MAME 0.289 lists. A CHD in a
   subfolder is not found.
4. **Add the BIOS:** Naomi, Naomi 2, Naomi GD-ROM and Atomiswave need their
   BIOS zips as RomM firmware for that folder: `naomi.zip`, `naomi2.zip`,
   `naomigd.zip` and `awbios.zip`. Other arcade games carry theirs inside
   each zip, apart from Chihiro ([below](#chihiro)) and Triforce
   ([below](#triforce)).

**CPS3:** a CD set, a small zip and a CHD, installs the game into the board
the first time each person plays it, about 22 minutes: choose *Rewrite the
game* with button 1. The No CD sets, whose names end in `n` (`sfiii3n`),
start at once.

A zip whose files do not match its set says so when you press Play.

## Chihiro

- **Each game is one file, `<set>.bin`**, for example `outr2.bin`: the
  game's disc and its key, from MAME's zip for the set, joined once into one
  file with [chihiro-netboot](https://github.com/Tovarichtch/chihiro-netboot),
  as on Batocera. The console never converts a game. A disc or a zip in the
  Chihiro folder does not play, and a `.bin` that is not the game its name
  says shows *outr2.bin doesn't match its set* when you press Play.
- **BIOS:** `chihiro.zip` and `seganetw.zip`, MAME's, as they are, as RomM
  firmware for the Chihiro folder. Without both, a game says *No Chihiro BIOS
  on the server*.
- **What plays:** OutRun 2, OutRun 2 Special Tours, Crazy Taxi High Roller,
  Wangan Midnight Maximum Tune 1 and 2, Ollie King and Gundam Battle
  Operating Simulator, each in all its versions. The House of the Dead III,
  Virtua Cop 3 and Ghost Squad play with a Sinden light gun plugged in, and
  show *Needs a light gun* without one; the mahjong, golf and card-terminal
  games, and the update discs, show *Not supported*.
- **Controls:** steer with the left stick or the d-pad; the right trigger
  accelerates and the left brakes; the right and left shoulders change gear
  up and down (Crazy Taxi: Drive and Reverse; Maximum Tune moves its lever a
  gear at a time); **A** jumps in Crazy Taxi; **X** changes the view; **Y**
  puts in a card in Maximum Tune and Gundam. Ollie King's board is the left
  stick, its grabs the shoulders. Gundam's two sticks are the pad's two,
  their triggers the triggers, their buttons the shoulders, the pedal **A**.
  Select puts in a coin, Start starts; some games take two coins, OutRun 2
  among them.
- **With a light gun:** the trigger shoots and the pump is the gun's second
  button; the front right button is Virtua Cop 3's pedal and Ghost Squad's
  weapon change. Aim off the screen to reload.
- **A player's card** is made the first time you put one in, and is part of
  your save from then on.

## Triforce

- **Each game is its disc**, as RomM has it, for example `F-Zero AX (Japan)
  (Rev E).iso`, in the `triforce` folder. RomM 5.5 or newer files that
  folder as Triforce. If your RomM's `config.yml` binds it to `arcade`,
  remove that binding and scan the folder again, or its games play nowhere.
- **BIOS:** `segaboot.gcm`, 2 MB, as RomM firmware for the Triforce folder.
  Without it, a game says *No Triforce BIOS on the server*.
- **What plays:** Mario Kart Arcade GP, Mario Kart Arcade GP 2 (the US
  release) and F-Zero AX were tried: each reaches a race, and both Mario
  Karts save a card and read it back. The other Triforce games are
  untried. The Key of Avalon was made for a touchscreen and linked
  cabinets.
- **The two Mario Karts start straight away:** CabinetOS turns on fixes for
  the US Mario Kart Arcade GP 2 and for Mario Kart Arcade GP, so they start
  with no camera error and no wait for linked cabinets. Another release of
  either, the Japanese Mario Kart Arcade GP 2 among them, gets none of them,
  and is untried.
- **Controls:** steer with the left stick; the right trigger accelerates and
  the left brakes; **A** is Mario Kart's item and F-Zero AX's boost. Select
  puts in a coin, Start starts.
- **F-Zero AX's first start** asks you to set up the wheel: move the left
  stick fully left and right, pull both triggers all the way, then press
  Start. It is kept with your save, so it is asked once.
- **A player's card**, the Mario card or the F-Zero licence, is made the
  first time a game asks if you have one, and is part of your save from then
  on. The game writes it when a game ends, as the cabinet does, so leaving
  in the middle of a race keeps the card as it was before that game.
- **Two players** in Virtua Striker are untried.

## Playing

- **Greyed:** a game no emulator here plays, one its emulator marks as not
  working, or one made for anything but a controller (a touchscreen, a
  mahjong or hanafuda panel, a gambling, medal or electromechanical machine)
  shows *Not supported*. Light-gun games show *Needs a light gun*.
- **Light guns:** with a Sinden light gun plugged in, the ones FinalBurn Neo,
  MAME 2003-Plus, MAME 0.289 and Flycast (Naomi and Atomiswave) play start,
  and Model 2's (Virtua Cop, Virtua Cop 2, The House of the Dead), Model 3's
  The Lost World, Chihiro's (The House of the Dead III, Virtua Cop 3, Ghost
  Squad), and Linux Arcade's and Windows Arcade's, each gun its player's
  ([Sinden light guns](light-guns.md)). Shoot off the picture to reload. The
  pump (the front left button) is a game's second button: a grenade, or in
  Time Crisis the foot pedal, held. Linux Arcade and Windows Arcade games
  lay out the gun's buttons on their own pages.
- **Hold Start for a second for the game's own settings**, or the rear left
  button of player 1's Sinden light gun in a light-gun game. In a MAME game
  this opens MAME's menu, where **Dip Switches** has the difficulty, the
  lives and the rest. Up and down move, left and right change a setting. If
  the menu ends with **Return to Game**, **B** chooses and **A** goes back;
  if it ends with **Close Menu**, **A** chooses and **B** goes back. Hold
  Start again, or choose that last row, to play on. In a FinalBurn Neo,
  Naomi, Atomiswave or Triforce game it opens the board's own test menu,
  where the board has one. Some games have none, Final Fight among them: holding Start does
  nothing there. What you change in a MAME's menu is kept on this console,
  for you; in a board's test menu it is part of the game's save.
- **Buttons:** the 8BitDo Arcade Stick plays arcade games with the cabinet's
  layout ([Fight sticks](controllers.md#fight-sticks)), and **Controls** in
  the pause menu moves a game's buttons for any controller
  ([Controls](pause-menu.md#controls)). Chihiro, Triforce, Linux Arcade and
  Windows Arcade games have no Controls.
- **Model 2, Model 3 and Chihiro games** run as
  [programs of their own](systems.md#programs-of-their-own), so they have
  less: no save states, and holding Start does nothing. In a light-gun game
  the white border goes over the outer edge of the picture instead of
  shrinking it. A button moved in **Controls** in a Model 2 or Model 3 game
  works from the game's next start.
- **Triforce games** have no save states either.
- **High scores are part of the game's save**, yours alone, and go to RomM
  with it when you leave, so your other consoles have them too. So does all a
  board remembers, and a player's card in a Naomi, Chihiro, Triforce or
  Lindbergh game that uses one. A FinalBurn Neo game keeps its scores when FinalBurn Neo's
  own list has the game, as it has nearly all of CPS1 and CPS2 and most
  others, or when its board keeps them, as Neo Geo boards do. Two things stay
  on the console: what you set in a MAME's menu, and what a MAME game writes
  to its hard disk, so a game that keeps its scores there keeps them on that
  console.
