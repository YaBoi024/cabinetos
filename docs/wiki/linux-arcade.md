# Linux arcade games

Sega Lindbergh games, and games from other arcade boards that ran Linux,
Raw Thrills' and a few other makers', play in Linux Loader. CabinetOS runs
them with [aderumier's version of Linux Loader](https://github.com/aderumier/linuxloader),
a separate project, and each game works or not according to it.

These are not like the other systems. Each of these games was built for a
computer of its own, with its own controls and quirks, so they are less
steady than games on a console: most play well, and some run into problems.

## Setting them up, for the library's owner

1. **Lindbergh games go in your `lindbergh` folder**, each as a zip or 7z
   of its folder (the folder itself plays too). Take `drv/nvidia` out of a
   TeknoParrot copy first. A DVD image (`.iso`, `.chd`) does not play.
2. **Raw Thrills and the other Linux games go in the folder RomM knows as
   TeknoParrot**, the same way: a folder named `teknoparrot`, or any folder
   you map to TeknoParrot in RomM (**Library management**, then **Folder
   mappings**). Windows Arcade games share it. Don't run the Windows Arcade
   script on these: a game without a `.windowsloader` file is the one Linux
   Loader looks at.
3. **If you have a game that needs PhysX or FMOD**, Terminator Salvation,
   Jurassic Park and Halo: Fireteam Raven among them, make
   `linux-arcade-files.tar` once and add it to RomM ([below](#the-physx-and-fmod-file)).
   Without it, those games show *Needs linux-arcade-files.tar on the
   server*.
4. **Scan** the platforms in RomM.

Some copies lack something only the game's own files can carry, such as
Unity's Linux player for a Unity game, and show *Not supported* until it is
added. CabinetOS never adds to or changes a game's files. Linux Loader's own
notes for the game say what it needs.

### The PhysX and FMOD file

`linux-arcade-files.tar` holds eight libraries that CabinetOS is not allowed
to ship:

- 32-bit, for games such as Terminator Salvation and Jurassic Park:
  `libPhysXLoader.so.1`, `libPhysXCore.so`, `libNxCooking.so`,
  `libNxCharacter.so.1`, `libfmod.so.7` and `libfmodstudio.so.7`.
- 64-bit, FMOD 1.10, for games such as Halo: Fireteam Raven: `libfmod.so.10`
  and `libfmodstudio.so.10`.

CabinetOS's script makes it on your own computer. A Mac, Linux or Windows
all work.

1. Open a terminal. On a Mac, open the Terminal app. On Windows, open
   PowerShell as administrator, type `wsl --install`, restart, then open
   **Ubuntu** from the Start menu and type everything below in that window.
2. Download the script, and make it runnable:
   `curl -LO https://raw.githubusercontent.com/MMagTech/cabinetos/main/tools/windows-arcade-admin.sh`
   then `chmod +x windows-arcade-admin.sh`
3. Put the six 32-bit libraries in one folder.
4. For the 64-bit two, sign in at [FMOD's downloads](https://www.fmod.com/download),
   open **FMOD Engine**, choose **Older**, then version **1.10.20**, and
   download it for **Linux**. Keep the file as it is.
5. Run `./windows-arcade-admin.sh linux-files --fmod <the FMOD file> <the folder>`.
   Leave out `--fmod` and its file if you have no game that needs FMOD 1.10.
6. Add `linux-arcade-files.tar` to the TeknoParrot platform's firmware in
   RomM, beside `windows-arcade-files.tar` if you have it.

**Never share this file**, here or anywhere: everyone makes their own.

## What plays

- **Lindbergh:** pad games such as Hummer, OutRun 2 SP SDX, Initial D,
  Virtua Fighter 5 and After Burner Climax, and with a Sinden light gun
  plugged in the gun games, such as The House of the Dead 4, Ghost Squad
  Evolution, Rambo, Too Spicy and Let's Go Jungle.
- **Raw Thrills and the others:** the versions Linux Loader knows, such as
  Aliens Armageddon and The Walking Dead, which play with a Sinden light gun
  plugged in, and pad games of the same boards.

Without a gun, a gun game shows *Needs a light gun*. Mahjong and quiz games,
a version Linux Loader doesn't know, and a game it marks as not working show
*Not supported*.

## Playing

- **The first start is slow:** the whole game downloads and unpacks, and
  needs room for the download and all it unpacks to at once; a zip unpacks
  to more than its own size.
- **On a controller:** Select puts in a coin and Start starts. **A**, **B**,
  **X** and **Y** are the cabinet's buttons and the d-pad moves. Lindbergh's
  driving games: the left stick steers, the triggers accelerate and brake,
  **A** boosts, the shoulders change gear, **Y** changes the view. After
  Burner: the left stick flies, the triggers set the speed, **A** fires the
  gun, **B** the missiles, **Y** the Climax.
- **With a light gun in a Lindbergh game:** the trigger shoots, the pump
  reloads, and so does aiming off the screen; the front right is the gun's
  own button, the rear left is Start and the game's Action button too, and
  the D-pad's left and right are the pedals. Select puts in a coin.
- **With a light gun in a Raw Thrills or other Linux game:** the trigger
  shoots, the pump is the gun's second button and the front right its third;
  the rear left is Start, and a tap on the rear right puts in a coin.
- **Leave by the pause menu**, Exit to Home. There are no save states, and
  holding Start does nothing. What a game remembers (scores, settings) is
  your save and goes to RomM.
- **If a game stops on an error** (Hummer's *Error 1011*), choose Exit to
  Home and start it again.
