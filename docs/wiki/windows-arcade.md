# Windows Arcade

Games from arcade boards that ran Windows play in aderumier's
[windowsarcadeloader](https://github.com/aderumier/windowsarcadeloader), a
separate project, and each game works or not according to it. Its page
lists every game it knows and what each one needs.

**Windows Arcade is very experimental.** Each of these games was built for
a computer of its own, with its own controls and quirks, so they are less
steady than games on a console. Some games will not start, and some will
start and not play right. CabinetOS cannot fix a game that doesn't work in
the loader.

## Setting it up, for the library's owner

Every Windows Arcade game needs the Windows files its board had: about
615 MB from Microsoft and a few other places, which CabinetOS is not
allowed to ship. A script of CabinetOS's downloads them, checks them and
packs them into one file, `windows-arcade-files.tar`, on your own
computer, then writes one small file into each game. A Mac, Linux or
Windows all work. It installs nothing on your computer.

**First, open a terminal:**

- **Mac:** open the Terminal app.
- **Linux:** open a terminal.
- **Windows:** open PowerShell as administrator, type `wsl --install`,
  restart, then open **Ubuntu** from the Start menu. Type everything below
  in that Ubuntu window.

**Once, on your computer:**

1. Download the script. It is the same one Linux Arcade uses:
   `curl -LO https://raw.githubusercontent.com/MMagTech/cabinetos/main/tools/windows-arcade-admin.sh`
2. Make it runnable: `chmod +x windows-arcade-admin.sh`
3. Make the file: `./windows-arcade-admin.sh files`. It downloads the
   Windows files, checks every one, and makes `windows-arcade-files.tar`.
   It takes a few minutes.
4. If it says a file could not be downloaded, open the address it shows in
   your browser, put the file in the folder it names, and run step 3 again.

**For each game:**

5. Run `./windows-arcade-admin.sh games` followed by the game's folder, zip
   or 7z. You can drag it into the window to type its path. On Windows,
   your drive C: is `/mnt/c`, so your Downloads folder is
   `/mnt/c/Users/<your name>/Downloads`. A folder holding several games
   does them one after another.
6. It shows the games whose names are closest. Press Enter if the first is
   right, type its number if another is, or type words from the game's name
   to search again.
7. It shows the game's programs, the one it thinks starts the game first.
   Press Enter, or type another number.
8. The game goes, as it is (folder, zip or 7z), in the folder RomM knows as
   TeknoParrot, beside your other arcade folders: a folder named
   `teknoparrot`, or any folder you map to TeknoParrot in RomM (**Library
   management**, then **Folder mappings**). Make the folder the first time.
   Linux Arcade games share it ([Linux Arcade](linux-arcade.md)).

**Once, in RomM:**

9. Add `windows-arcade-files.tar` to the TeknoParrot platform's firmware,
   as you do for the other arcade BIOS files, beside
   `linux-arcade-files.tar` if you have it.
10. Scan the platform.

After that, each new game is steps 5 to 8, then step 10.

**If the script says it needs a program** it does not find (`zip`,
`unzip`, or 7-Zip for a 7z), install that program and run it again. Adding
the file to a zip takes about a second, whatever its size; a 7z is copied
once, so it needs free room as big as itself.

**After a CabinetOS update,** a game may say *The Windows files on the
server are out of date*. Download the script again, run step 3 again, and
put the new `windows-arcade-files.tar` in RomM in place of the old one.

**If a big game shows *Not supported*.** During a scan, RomM reads inside
each zip, and gives up on one that takes longer than three minutes. A game
it gave up on shows *Not supported* on the console. In RomM's container
settings, raise `SEVEN_ZIP_TIMEOUT` (RomM calls it the 7-Zip timeout, and
it covers zips too), then scan the platform again with the **Hashes** scan.
A Quick scan does not read the zip again.

## What plays

The games windowsarcadeloader marks as working play on a controller, such
as Mario Kart Arcade GP DX, Daytona Championship USA, Wangan Midnight
Maximum Tune 6 and Tetris The Grand Master 3. Gun games play with a Sinden
light gun plugged in, such as Men in Black, The House of the Dead: Scarlet
Dawn, Transformers: Human Alliance, Silent Hill: The Arcade and Let's Go
Island, and show *Needs a light gun* without one. Games it does not mark
as working, games made for anything but a controller (a touch screen, a
trackball, a mahjong panel, a medal machine), and a game without its
`.windowsloader` file show *Not supported*.

RomM looks for their covers as arcade games; a cover comes only for a game
RomM's sources list, so add any other by hand in RomM.

## Playing

- **The first start is slow:** the whole game downloads and unpacks, and
  needs room for the download and all it unpacks to at once; a zip unpacks
  to more than its own size. The first Windows Arcade game you start also
  sets up Windows on the console, once, which takes a few minutes: the
  game's page says *Setting up Windows…*. If it says *No Windows files on
  the server*, the file from step 9 is not in RomM.
- **On a controller:** Select puts in a coin, Start starts. A game's
  buttons 1 to 4 are **A**, **B**, **X** and **Y**, as in the other arcade
  games, then L1, R1, L2 and R2 for 5 to 8, unless windowsarcadeloader lays
  that game out for a controller itself, as it does for most driving games;
  the 8BitDo Arcade Stick has the cabinet's own layout. Hold **R3** (press
  the right stick) for the cabinet's Test switch, which opens a game's
  operator settings where it has them, and hold **L3** for its Service
  switch. Holding Start does not open settings here.
- **With a light gun:** the trigger shoots, the rear left is Start, and a
  tap on the rear right puts in a coin. The pump is the gun's second
  button and the front right its third, unless a game moves them. In most
  games, shooting off the screen reloads.
- **Saves:** what a game keeps, its scores, a board's memory and its
  operator settings, is each person's own save, and goes to RomM when you
  leave, so your other consoles have it too. There are no save states and
  no RetroAchievements.
- **Picture** is in the pause menu only for a game that offers a picture
  size; the others draw at their own size
  ([Display and Sound](picture.md#picture-level)).
- **Controls** is not in the pause menu: the buttons are as above.
- **Leave by the pause menu**, Exit to Home.

## If a game stops

If a game stops on an error, choose Exit to Home in the pause menu and
start it again.

If it asks for an attendant: these are arcade machines. A game may look for
a part of its cabinet that isn't there, such as a camera or a card
dispenser, and stop on an error screen. In an arcade, an attendant clears
that in the game's own operator settings (hold **R3**). Every game's are
different, and CabinetOS doesn't cover them.
[windowsarcadeloader](https://github.com/aderumier/windowsarcadeloader)'s
page is the place to look.
