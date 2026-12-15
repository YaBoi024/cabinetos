# Linux Arcade

Linux Arcade is the console's name for games from arcade boards that ran
Linux: Sega Lindbergh, Raw Thrills and a few other makers'. They play in aderumier's version of
[Linux Loader](https://github.com/aderumier/linuxloader), a separate
project, and each game works or not according to it. Its page lists every
game it knows and what each one needs.

**Linux Arcade is experimental.** Each of these games was built for
a computer of its own, with its own controls and quirks, so they are less
steady than games on a console. Most play well, and some run into
problems. CabinetOS cannot fix a game that doesn't work in the loader.

## Setting it up, for the library's owner

Lindbergh games need nothing but their files. Some Raw Thrills and other
Linux games, Terminator Salvation, Jurassic Park and Halo: Fireteam Raven
among them, also need PhysX or FMOD: eight libraries CabinetOS is not
allowed to ship. A script of CabinetOS's packs them into one file,
`linux-arcade-files.tar`, on your own computer. A Mac, Linux or Windows all
work. It installs nothing on your computer. Without that file, those games
show *Needs linux-arcade-files.tar on the server*. If you have none of
them, start at step 6.

**First, open a terminal:**

- **Mac:** open the Terminal app.
- **Linux:** open a terminal.
- **Windows:** open PowerShell as administrator, type `wsl --install`,
  restart, then open **Ubuntu** from the Start menu. Type everything below
  in that Ubuntu window.

**Once, on your computer:**

1. Download the script. It is the same one Windows Arcade uses, which is
   why its name says Windows:
   `curl -LO https://raw.githubusercontent.com/MMagTech/cabinetos/main/tools/windows-arcade-admin.sh`
2. Make it runnable: `chmod +x windows-arcade-admin.sh`
3. Put the six 32-bit libraries, from your own TeknoParrot folder, in one
   folder: `libPhysXLoader.so.1`, `libPhysXCore.so`, `libNxCooking.so`,
   `libNxCharacter.so.1`, `libfmod.so.7` and `libfmodstudio.so.7`.
4. For the two 64-bit ones, FMOD 1.10, which Halo: Fireteam Raven needs:
   sign in at [FMOD's downloads](https://www.fmod.com/download), open
   **FMOD Engine**, choose **Older**, then version **1.10.20**, and download
   it for **Linux**. Keep the file as it is.
5. Make the file: `./windows-arcade-admin.sh linux-files --fmod <the FMOD file> <the folder>`.
   Leave out `--fmod` and its file if you have no game that needs FMOD
   1.10. It makes `linux-arcade-files.tar`. If it says it needs a program
   it does not find, install that program and run it again.

**For each game:**

6. **A Lindbergh game** goes in your `lindbergh` folder, as a zip or 7z of
   its folder (the folder itself plays too). Take `drv/nvidia` out of a
   TeknoParrot copy first. A DVD image (`.iso`, `.chd`) does not play.
7. **A Raw Thrills or other Linux game** goes, as it is (folder, zip or
   7z), in the folder RomM knows as TeknoParrot, beside your other arcade
   folders: a folder named `teknoparrot`, or any folder you map to
   TeknoParrot in RomM (**Library management**, then **Folder mappings**).
   Make the folder the first time. Windows Arcade games share it
   ([Windows Arcade](windows-arcade.md)). Don't run the script's `games`
   step on these: a game without a `.windowsloader` file is the one Linux
   Loader plays.

**Once, in RomM:**

8. Add `linux-arcade-files.tar` to the TeknoParrot platform's firmware, as
   you do for the other arcade BIOS files, beside `windows-arcade-files.tar`
   if you have it.
9. Scan the platforms.

After that, each new game is step 6 or 7, then step 9.

**Never share `linux-arcade-files.tar`**, here or anywhere: everyone makes
their own.

**If a game needs something added to its own files.** Some copies lack
something only the game's own files can carry, such as Unity's Linux player
for a Unity game, and show *Not supported* until it is added. CabinetOS
never adds to or changes a game's files. Linux Loader's notes for the game
say what it needs.

**If a big game shows *Not supported*.** During a scan, RomM reads inside
each zip, and gives up on one that takes longer than three minutes. A game
it gave up on shows *Not supported* on the console. In RomM's container
settings, raise `SEVEN_ZIP_TIMEOUT` (RomM calls it the 7-Zip timeout, and
it covers zips too), then scan the platform again with the **Hashes** scan.
A Quick scan does not read the zip again.

## What plays

The games Linux Loader marks as working play on a controller, such as
Lindbergh's Hummer, OutRun 2 SP SDX, Initial D, Virtua Fighter 5 and After
Burner Climax. Gun games play with a Sinden light gun plugged in, such as
Lindbergh's The House of the Dead 4, Ghost Squad Evolution, Rambo and Let's
Go Jungle, and Raw Thrills' Aliens Armageddon and The Walking Dead, and show
*Needs a light gun* without one. Games it does not mark as working, versions
it does not know, and games made for anything but a controller (a mahjong
panel, a quiz machine) show *Not supported*.

RomM looks for their covers as arcade games; a cover comes only for a game
RomM's sources list, so add any other by hand in RomM.

## Playing

- **The first start is slow:** the whole game downloads and unpacks, and
  needs room for the download and all it unpacks to at once; a zip unpacks
  to more than its own size.
- **On a controller:** Select puts in a coin, Start starts. **A**, **B**,
  **X** and **Y** are the cabinet's buttons, and the D-pad moves. Lindbergh's
  driving games: the left stick steers, the triggers accelerate and brake,
  **A** boosts, the shoulders change gear, **Y** changes the view. After
  Burner: the left stick flies, the triggers set the speed, **A** fires the
  gun, **B** the missiles, **Y** the Climax. Holding Start does not open
  settings here.
- **With a light gun:** the trigger shoots, the rear left is Start, and a
  tap on the rear right puts in a coin. In a Lindbergh game the pump
  reloads, and so does shooting off the screen; the front right is the
  gun's own button, the rear left the game's Action button too, and the
  gun's D-pad left and right are the pedals. In a Raw Thrills or other
  Linux game the pump is the gun's second button and the front right its
  third.
- **Saves:** what a game keeps, its scores and its settings, is each
  person's own save, and goes to RomM when you leave, so your other
  consoles have it too. There are no save states and no RetroAchievements.
- **Picture** in the pause menu sets the game's size: Performance is the
  game's own, Balanced 1080 lines and Quality 2160
  ([Display and Sound](picture.md#picture-level)).
- **Controls** is not in the pause menu: the buttons are as above.
- **Leave by the pause menu**, Exit to Home.

## If a game stops

If a game stops on an error, such as Hummer's *Error 1011*, choose Exit to
Home in the pause menu and start it again.
