# Pinball

Tables made for Visual Pinball X play in Visual Pinball X 10.9. Playing one
is like playing any other game here. Setting the tables out on the server
takes more than other systems do: that part is for the library's owner,
further down.

## Playing

- **Controls:** the flippers are **L2** and **R2**, or **L1** and **R1**.
  **A** launches the ball, and the right stick pulls the plunger on tables
  that have one. Select puts in a coin, Start starts. **X** and **B** are
  the magna-saves on tables that have them, and **Y** buys an extra ball on
  tables that run no machine ROM. The left stick nudges, and nobody loses a
  ball for nudging. Players take turns, each on their own controller.
- **The first time you play a table that runs a real machine's ROM**, the
  console resets the machine for you behind the loading screen.
- **Saves:** your high scores, and all a machine remembers, are your own
  save and go to RomM when you leave, so your other consoles have them too.
  There are no save states.
- **The score** shows in the top-left corner: **Score** in
  [the pause menu](pause-menu.md) turns it on or off for each table. A
  video pack's video plays top-right.
- **Quiet music and voices.** A table that runs a real machine's ROM plays
  the machine's sound at the machine's own volume, and some machines leave
  the factory quiet. The console turns the table's knocks down and the
  machine's sound up for every table, and that is all it does by itself.
  See Operator settings, below.
- **A table says *Couldn't start this game*.** Something in its folder on
  the server is missing or wrong. That is for the library's owner, below.

## Setting up pinball, for the library's owner

Nothing is set up on the console. All of it is how each table sits on your
RomM server: one folder for each table, inside your `pinball` folder. The
folder's name is the table's name in RomM. For example:

```
pinball/
  Terminator 2 (Williams 1991)/
    Terminator 2 (Williams 1991).vpx
    pinmame/
      roms/
        t2_l8.zip
```

- **What goes in a table's folder:**

  | In the folder | What it is | When |
  |---|---|---|
  | `<table>.vpx` | The table. Exactly one | Always |
  | `pinmame/roms/<rom>.zip` | The real machine's ROM, left zipped, under the name the table asks for | A table of a real machine |
  | `pinmame/nvram/<rom>.nv` | The machine's memory file. Each person's first game starts from a copy of it. Older packs keep it in `nvram/` | A machine that takes no coin without it |
  | `pinmame/altsound/<rom>/` | A replacement sound pack | A table that has one |
  | `pupvideos/` | A video pack | A table that has one |
  | `<table>.vbs` | A fixed script, named as the `.vpx` is | A table whose own script fails here |
  | `<table>.ini` | The table's own settings, which change how it looks | A table that comes with one |

  It is what a table pack already is, and the layout Batocera uses.
- **Fixed scripts.** Visual Pinball X on Linux cannot run some tables'
  scripts as they come. The
  [vpx-standalone-scripts](https://github.com/jsm174/vpx-standalone-scripts)
  project keeps fixed ones, each for one version of one table.
- **If a table's settings file never reaches the console**, look in RomM's
  `config.yml`: an older RomM setup lists `ini` under `exclude`, `roms`,
  `multi_file`, `parts`, `extensions`, which leaves it out of every game's
  folder. Take it out of that list and scan again.
- **A zip or 7z of the folder plays too.** The folder is the better way:
  you can add or change one file later without packing it again.
- **A video pack that shows nothing.** Some packs come unset: their
  `pupvideos/<pack>/` folder has no `screens.pup`, and a
  `PuP-Pack_Options` folder holds a few setups to choose from. Copy every
  file of the single-screen setup into `pupvideos/<pack>/` and scan again.
- **Scan after you add or change a table.** The console sees the change
  once Home or the Library has read RomM again, which it does at most once
  a minute while you are on one of them. Then it fetches the table again at
  its next start, as long as the change made the folder's size different.
- ***Couldn't start this game*** means the folder has no `.vpx` or more
  than one, or the machine's ROM is missing, under another name, or one
  that will not run.

## Operator settings (not supported)

With a keyboard plugged into the console, End is the machine's coin door,
and 7, 8, 9 and 0 are the four operator buttons behind it. On most machines
8 and 9 change the volume, and some need the coin door open first. What you
change is kept with your save. These menus are the machine's own and differ
on every table, so CabinetOS gives no support for them. If a table stops
behaving after a change, remove your save for it and it starts fresh.
