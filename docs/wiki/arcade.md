# Arcade

How to set out arcade games in RomM for CabinetOS, and what each one gets.

- **One folder for each system**, named the way RomM knows it. All of them are one Library tile, **Arcade**, in RomM's title order. The line beside its heading names the focused game's folder: *Metal Slug · NeoGeoMVS*. Everywhere else an arcade game's system is *Arcade*. A game in two folders shows twice. For one board on its own, make a RomM collection of it.

  | Folder | Games |
  |---|---|
  | `cps1`, `cps2`, `cps3` | Capcom CPS1, CPS2 and CPS3 |
  | `neogeomvs` | Neo Geo |
  | `naomi`, `naomi2`, `naomigd`, `atomiswave` | Sega Naomi, Naomi 2 and Naomi GD-ROM, and Sammy Atomiswave |
  | `stv` | Sega ST-V |
  | `model2`, `model3` | Sega Model 2 and Model 3 |
  | `chihiro` | Sega Chihiro |
  | `lindbergh` | Sega Lindbergh |
  | `teknoparrot` | Windows Arcade: games from Windows-based arcade boards (see [Windows Arcade](#windows-arcade)), and games from Linux-based boards such as Raw Thrills' (see [Raw Thrills and other Linux arcade games](#raw-thrills-and-other-linux-arcade-games)) |
  | `fbneo` | FinalBurn Neo sets |
  | `gaelco` | Gaelco |
  | `arcade` or `mame` | everything else |

- **Sets:** non-merged, for MAME 0.289 or MAME 2003-Plus (0.78), as zip or 7z. MAME 0.289 sets also play in FinalBurn Neo, Flycast, sm2-emu and Supermodel. MAME 2003-Plus and Supermodel play only zip, so keep Model 3 games as zip.
- **Keep each set's own name**, for example `sf2.zip`. The name and the files inside it pick the emulator.
- **A game with a disc is one folder** with the zip and its CHD side by side, for example `cps3/sfiii3/sfiii3.zip` and `cps3/sfiii3/cap-33s-2.chd`. Use the CHD that MAME 0.289 lists. A CHD in a subfolder is not found.
- **CPS3:** a CD set, a small zip and a CHD, installs the game into the board the first time each person plays it, about 22 minutes: choose *Rewrite the game* with button 1. The No CD sets, whose names end in `n` (`sfiii3n`), start at once.
- **BIOS:** Naomi, Naomi 2, Naomi GD-ROM and Atomiswave need their BIOS zips as RomM firmware for that folder: `naomi.zip`, `naomi2.zip`, `naomigd.zip` and `awbios.zip`. Chihiro needs `chihiro.zip` and `seganetw.zip`, MAME's, as they are. Other arcade games carry theirs inside each zip.
- **Greyed:** a game no emulator here plays, one its emulator marks as not working, or one made for anything but a controller (a touchscreen, a mahjong or hanafuda panel, a gambling, medal or electromechanical machine) shows *Not supported*. Light-gun games show *Needs a light gun*. With a Sinden light gun plugged in, the ones FinalBurn Neo, MAME 2003-Plus, MAME 0.289 and Flycast (Naomi and Atomiswave) play start, and Model 2's (Virtua Cop, Virtua Cop 2, The House of the Dead), Model 3's The Lost World, Chihiro's (The House of the Dead III, Virtua Cop 3, Ghost Squad), Lindbergh's and Windows Arcade's, each gun its player's ([Sinden light guns](light-guns.md)). Shoot off the picture to reload. The pump or the front left button is a game's second button: a grenade, or in Time Crisis the foot pedal, held. A zip whose files do not match its set says so when you press Play.
- **Hold Start for a second for the game's own settings**, or the rear left button of player 1's Sinden light gun in a light-gun game. In a MAME game this opens MAME's menu, where **Dip Switches** has the difficulty, the lives and the rest. Up and down move, left and right change a setting. If the menu ends with **Return to Game**, **B** chooses and **A** goes back; if it ends with **Close Menu**, **A** chooses and **B** goes back. Hold Start again, or choose that last row, to play on. In a FinalBurn Neo, Naomi or Atomiswave game it opens the board's own test menu, where the board has one. Some games have none, Final Fight among them: holding Start does nothing there. What you change in a MAME's menu is kept on this console, for you; in a board's test menu it is part of the game's save.
- **Buttons:** the 8BitDo Arcade Stick plays arcade games with the cabinet's layout ([Fight sticks](controllers.md#fight-sticks)), and **Controls** in the pause menu moves a game's buttons for any controller ([Controls](pause-menu.md#controls)).
- **Model 2, Model 3, Chihiro, Lindbergh, Windows Arcade and Raw Thrills games** run in emulators of their own, so they have less: their pause menu has no save states and holding Start does nothing. In a light-gun game the white border goes over the outer edge of the picture instead of shrinking it; a Windows Arcade game shrinks its picture inside the border. A button moved in **Controls** in a Model 2 or Model 3 game works from the game's next start.
- **High scores are part of the game's save**, yours alone, and go to RomM with it when you leave, so your other consoles have them too. So does all a board remembers, and a player's card in a Naomi, Chihiro or Lindbergh game that uses one. A FinalBurn Neo game keeps its scores when FinalBurn Neo's own list has the game, as it has nearly all of CPS1 and CPS2 and most others, or when its board keeps them, as Neo Geo boards do. Two things stay on the console: what you set in a MAME's menu, and what a MAME game writes to its hard disk, so a game that keeps its scores there keeps them on that console.

## Chihiro

- **Each game is one file, `<set>.bin`**, for example `outr2.bin`: the game's disc and its key, from MAME's zip for the set, joined once into one file with [chihiro-netboot](https://github.com/Tovarichtch/chihiro-netboot), as on Batocera. The console never converts a game. A disc or a zip in the Chihiro folder does not play, and a `.bin` that is not the game its name says shows *outr2.bin doesn't match its set* when you press Play.
- **BIOS:** `chihiro.zip` and `seganetw.zip`, MAME's, as RomM firmware for the Chihiro folder. Without both, a game says *No Chihiro BIOS on the server*.
- **What plays:** OutRun 2, OutRun 2 Special Tours, Crazy Taxi High Roller, Wangan Midnight Maximum Tune 1 and 2, Ollie King and Gundam Battle Operating Simulator, each in all its versions. The House of the Dead III, Virtua Cop 3 and Ghost Squad play with a Sinden light gun plugged in, and show *Needs a light gun* without one; the mahjong, golf and card-terminal games, and the update discs, show *Not supported*.
- **Controls:** steer with the left stick or the d-pad; the right trigger accelerates and the left brakes; the right and left shoulders change gear up and down (Crazy Taxi: Drive and Reverse; Maximum Tune moves its lever a gear at a time); **A** jumps in Crazy Taxi; **X** changes the view; **Y** puts in a card in Maximum Tune and Gundam. Ollie King's board is the left stick, its grabs the shoulders. Gundam's two sticks are the pad's two, their triggers the triggers, their buttons the shoulders, the pedal **A**. Select puts in a coin, Start starts; some games take two coins, OutRun 2 among them.
- **With a light gun:** the trigger shoots and the pump is the gun's second button; the front right button is Virtua Cop 3's pedal and Ghost Squad's weapon change. Aim off the screen to reload.
- **A player's card** is made the first time you put one in, and is part of your save from then on.

## Lindbergh

Sega Lindbergh games play in Linux Loader, as an experiment: some games may run into problems.

- **Put each game in your `lindbergh` folder as a zip or 7z of its folder.** Take `drv/nvidia` out of a TeknoParrot copy first. A DVD image (`.iso`, `.chd`) does not play.
- **What plays:** pad games such as Hummer, OutRun 2 SP SDX, Initial D, Virtua Fighter 5 and After Burner Climax, and with a Sinden light gun plugged in the gun games, such as The House of the Dead 4, Ghost Squad Evolution, Rambo, Too Spicy and Let's Go Jungle. Without a gun they show *Needs a light gun*. Mahjong and quiz games, and versions Linux Loader doesn't know, show *Not supported*.
- **Controls:** Select puts in a coin. With a light gun: the trigger shoots, the pump reloads, and so does aiming off the screen; the front right is the gun's own button, the rear left is Start and the game's Action button too, and the D-pad's left and right are the pedals. Driving: the left stick steers, the triggers accelerate and brake, **A** boosts, the shoulders change gear, **Y** changes the view. After Burner: the left stick flies, the triggers set the speed, **A** fires the gun, **B** the missiles, **Y** the Climax.
- **The first start is slow:** the whole game downloads and unpacks, and needs room for the download and all it unpacks to at once; a zip unpacks to more than its own size.
- **If a game stops on an error** (Hummer's *Error 1011*), choose Exit to Home and start it again.

## Raw Thrills and other Linux arcade games

Games from arcade boards that run Linux, Raw Thrills' and a few other makers', play in Linux Loader too, as an experiment: some games may run into problems. CabinetOS runs them with [aderumier's version of Linux Loader](https://github.com/aderumier/linuxloader), a separate project, and each game works or not according to it.

- **Put each game in the folder RomM knows as TeknoParrot**, beside the Windows Arcade games, as a zip or 7z of its folder (the folder itself plays too). Don't run the Windows Arcade script on these: a game without a `.windowsloader` file is the one Linux Loader looks at.
- **What plays:** the versions Linux Loader knows, such as Aliens Armageddon and The Walking Dead, which play with a Sinden light gun plugged in and show *Needs a light gun* without one, and pad games of the same boards. A version it doesn't know, or a game it marks as not working, shows *Not supported*.
- **NERF Arcade** needs Unity's Linux player in the game's folder, as `unity/2018.2.21f1`, which Unity gives and CabinetOS cannot: [Linux Loader's NERF page](https://github.com/aderumier/linuxloader/blob/linux-v3.7.0/docs/nerf-arcade.md) says how to get it. Without it, the game shows *Not supported*. It always draws at 1920x1080, scaled to your screen.
- **Some games need PhysX or FMOD**, libraries CabinetOS is not allowed to ship: Terminator Salvation, Jurassic Park and Halo: Fireteam Raven among them. You add them once, as a BIOS, in one file you make yourself, `linux-arcade-files.tar` (below). Without it, those games show *Needs linux-arcade-files.tar on the server*.
- **Controls:** with a light gun, the trigger shoots, the pump is the gun's second button and the front right its third; the rear left is Start, and a tap on the rear right puts in a coin. On a controller, **A**, **B**, **X** and **Y** are the cabinet's buttons, the d-pad moves, Start starts and Select puts in a coin.
- **Leave by the pause menu**, Exit to Home. What the game remembers (scores, settings) is your save and goes to RomM.
- **The first start is slow:** the whole game downloads and unpacks.

### The PhysX and FMOD file, for the library's owner

`linux-arcade-files.tar` holds eight libraries:

- 32-bit, for games such as Terminator Salvation and Jurassic Park: `libPhysXLoader.so.1`, `libPhysXCore.so`, `libNxCooking.so`, `libNxCharacter.so.1`, `libfmod.so.7` and `libfmodstudio.so.7`.
- 64-bit, FMOD 1.10, for games such as Halo: Fireteam Raven: `libfmod.so.10` and `libfmodstudio.so.10`.

CabinetOS's script makes it on your own computer, the same script as for Windows Arcade (see [Setting it up](#setting-it-up-for-the-librarys-owner) for how to open a terminal and download it).

1. Put the six 32-bit libraries in one folder.
2. For the 64-bit two, sign in at [FMOD's downloads](https://www.fmod.com/download), open **FMOD Engine**, choose **Older**, then version **1.10.20**, and download it for **Linux**. Keep the file as it is.
3. Run `./windows-arcade-admin.sh linux-files --fmod <the FMOD file> <the folder>`. Leave out `--fmod` and its file if you have no game that needs FMOD 1.10.
4. Add `linux-arcade-files.tar` to the TeknoParrot platform's firmware in RomM, beside `windows-arcade-files.tar`.

**Never share this file**, here or anywhere: everyone makes their own.

## Windows Arcade

**Windows Arcade is very experimental.** Some games will not start, and some will start and not play right. CabinetOS runs these games with [windowsarcadeloader](https://github.com/aderumier/windowsarcadeloader), a separate project, and each game works or not according to that project. CabinetOS cannot fix a game that doesn't work in it. Its page lists every game it knows and what each one needs.

- **What plays:** the games windowsarcadeloader marks as working, on a controller. Gun games play with a Sinden light gun plugged in, and show *Needs a light gun* without one. Games it does not mark as working, games made for anything but a controller (a touch screen, a trackball, a mahjong panel, a medal machine), and a game without its `.windowsloader` file show *Not supported*.
- **All of them go in the folder RomM knows as TeknoParrot**, whatever board they come from: a folder named `teknoparrot`, or any folder you map to TeknoParrot in RomM (**Library management**, then **Folder mappings**). Each game is a zip or 7z of the game's folder (the folder itself plays too). RomM looks for their covers as arcade games; a cover comes only for a game RomM's sources list, so add any other by hand in RomM.

### Setting it up, for the library's owner

You do the first part on your own computer. A Mac, Linux or Windows all work. A script of CabinetOS's downloads the files the games need, checks them, packs them into one file, and writes one small file into each game. It installs nothing on your computer.

**First, open a terminal:**

- **Mac:** open the Terminal app.
- **Linux:** open a terminal.
- **Windows:** open PowerShell as administrator, type `wsl --install`, restart, then open **Ubuntu** from the Start menu. Type everything below in that Ubuntu window.

**Once, on your computer:**

1. Download the script:
   `curl -LO https://raw.githubusercontent.com/MMagTech/cabinetos/main/tools/windows-arcade-admin.sh`
2. Make it runnable: `chmod +x windows-arcade-admin.sh`
3. Get the Windows files: `./windows-arcade-admin.sh files`. It downloads about 615 MB from Microsoft and a few other places, checks every file, and makes `windows-arcade-files.tar`. It takes a few minutes.
4. If it says a file could not be downloaded, open the address it shows in your browser, put the file in the folder it names, and run step 3 again.

**For each game:**

5. Run `./windows-arcade-admin.sh games` followed by the game's folder, zip or 7z. You can drag it into the window to type its path. On Windows, your drive C: is `/mnt/c`, so your Downloads folder is `/mnt/c/Users/<your name>/Downloads`. A folder holding several games does them one after another.
6. It shows the games whose names are closest. Press Enter if the first is right, type its number if another is, or type words from the game's name to search again.
7. It shows the game's programs, the one it thinks starts the game first. Press Enter, or type another number.
8. Put the game, as it is (folder, zip or 7z), in the `teknoparrot` folder of your RomM library (or the folder you mapped to TeknoParrot), beside your other arcade folders, then scan. Make the folder the first time.

If the script says it needs a program it does not find (`zip`, `unzip`, or 7-Zip for a 7z), install that program and run it again. Adding the file to a zip takes about a second, whatever its size; a 7z is copied once, so it needs free room as big as itself.

**Once, in RomM:**

9. Add `windows-arcade-files.tar` to the TeknoParrot platform's firmware, as you do for the other arcade BIOS files.

After that, each new game is steps 5 to 8.

**After a CabinetOS update,** a game may say *The Windows files on the server are out of date*. Download the script again, run step 3 again, and put the new `windows-arcade-files.tar` in RomM in place of the old one.

**If a big game shows *Not supported*.** During a scan, RomM reads inside each zip, and gives up on one that takes longer than three minutes. A game it gave up on shows *Not supported* on the console. In RomM's container settings, raise `SEVEN_ZIP_TIMEOUT` (RomM calls it the 7-Zip timeout, and it covers zips too), then scan the TeknoParrot platform again with the **Hashes** scan. A Quick scan does not read the zip again.

### Playing

- **The first start is slow:** the whole game downloads and unpacks, and needs room for the download and all it unpacks to at once; a zip unpacks to more than its own size. The first Windows Arcade game you start also sets up Windows on the console, once, which takes a few minutes: the game's page says *Setting up Windows…*. If it says *No Windows files on the server*, the file from step 10 is not in RomM.
- **Controls:** Select puts in a coin, Start starts. On a pad a game's buttons 1 to 4 are **A**, **B**, **X** and **Y**, as in the other arcade games, then L1, R1, L2 and R2 for 5 to 8, unless windowsarcadeloader lays that game out for a pad itself, as it does for most driving games; the 8BitDo Arcade Stick has the cabinet's own layout. Hold **R3** (press the right stick) for the cabinet's Test switch, which opens a game's operator settings where it has them, and hold **L3** for its Service switch. Holding Start does not open settings here.
- **Saves:** what a game keeps, its scores, a board's memory and its operator settings, is each person's own save, and goes to RomM when you leave, so your other consoles have it too. There are no save states and no RetroAchievements.
- **Picture** is in the pause menu only for a game that offers a picture size; the others draw at their own size.

### If a game stops and asks for an attendant

These are arcade machines. A game may look for a part of its cabinet that isn't there, such as a camera or a card dispenser, and stop on an error screen. In an arcade, an attendant clears that in the game's own operator settings. Every game's are different, and CabinetOS doesn't cover them. [windowsarcadeloader](https://github.com/aderumier/windowsarcadeloader)'s page is the place to look.
