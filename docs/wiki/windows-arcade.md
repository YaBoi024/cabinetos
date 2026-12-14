# Windows Arcade

Games from arcade boards that ran Windows play in [windowsarcadeloader](https://github.com/aderumier/windowsarcadeloader), a separate project, and each game works or not according to it. Its page lists every game it knows and what each one needs.

**Windows Arcade is very experimental.** Each of these games was built for a computer of its own, with its own controls and quirks. Some games will not start, and some will start and not play right. CabinetOS cannot fix a game that doesn't work in the loader.

## Setting it up, for the library's owner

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
8. Put the game, as it is (folder, zip or 7z), in the folder RomM knows as TeknoParrot, beside your other arcade folders, then scan: a folder named `teknoparrot`, or any folder you map to TeknoParrot in RomM (**Library management**, then **Folder mappings**). Make the folder the first time. Linux arcade games share it ([Linux arcade games](linux-arcade.md)).

If the script says it needs a program it does not find (`zip`, `unzip`, or 7-Zip for a 7z), install that program and run it again. Adding the file to a zip takes about a second, whatever its size; a 7z is copied once, so it needs free room as big as itself.

**Once, in RomM:**

9. Add `windows-arcade-files.tar` to the TeknoParrot platform's firmware, as you do for the other arcade BIOS files.

After that, each new game is steps 5 to 8.

**After a CabinetOS update,** a game may say *The Windows files on the server are out of date*. Download the script again, run step 3 again, and put the new `windows-arcade-files.tar` in RomM in place of the old one.

**If a big game shows *Not supported*.** During a scan, RomM reads inside each zip, and gives up on one that takes longer than three minutes. A game it gave up on shows *Not supported* on the console. In RomM's container settings, raise `SEVEN_ZIP_TIMEOUT` (RomM calls it the 7-Zip timeout, and it covers zips too), then scan the TeknoParrot platform again with the **Hashes** scan. A Quick scan does not read the zip again.

## What plays

The games windowsarcadeloader marks as working play on a controller. Gun games play with a Sinden light gun plugged in, and show *Needs a light gun* without one. Games it does not mark as working, games made for anything but a controller (a touch screen, a trackball, a mahjong panel, a medal machine), and a game without its `.windowsloader` file show *Not supported*.

RomM looks for their covers as arcade games; a cover comes only for a game RomM's sources list, so add any other by hand in RomM.

## Playing

- **The first start is slow:** the whole game downloads and unpacks, and needs room for the download and all it unpacks to at once; a zip unpacks to more than its own size. The first Windows Arcade game you start also sets up Windows on the console, once, which takes a few minutes: the game's page says *Setting up Windows…*. If it says *No Windows files on the server*, the file from step 9 is not in RomM.
- **Controls:** Select puts in a coin, Start starts. On a pad a game's buttons 1 to 4 are **A**, **B**, **X** and **Y**, as in the other arcade games, then L1, R1, L2 and R2 for 5 to 8, unless windowsarcadeloader lays that game out for a pad itself, as it does for most driving games; the 8BitDo Arcade Stick has the cabinet's own layout. Hold **R3** (press the right stick) for the cabinet's Test switch, which opens a game's operator settings where it has them, and hold **L3** for its Service switch. Holding Start does not open settings here.
- **Saves:** what a game keeps, its scores, a board's memory and its operator settings, is each person's own save, and goes to RomM when you leave, so your other consoles have it too. There are no save states and no RetroAchievements.
- **Picture** is in the pause menu only for a game that offers a picture size; the others draw at their own size.

## If a game stops and asks for an attendant

These are arcade machines. A game may look for a part of its cabinet that isn't there, such as a camera or a card dispenser, and stop on an error screen. In an arcade, an attendant clears that in the game's own operator settings. Every game's are different, and CabinetOS doesn't cover them. [windowsarcadeloader](https://github.com/aderumier/windowsarcadeloader)'s page is the place to look.
