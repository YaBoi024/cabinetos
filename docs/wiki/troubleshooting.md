# When something is wrong

## Messages a game can show

The system's name in a message is RomM's name for the platform.

| Message | What to do |
|---|---|
| *No Sega Saturn BIOS on the server* (or another system; an arcade game names its folder) | Add the BIOS to RomM as firmware for that platform. File names: [Systems, formats and BIOS](systems.md). |
| *No Nintendo Switch keys on the server* | Add `prod.keys` as Switch firmware in RomM. |
| *Needs newer Nintendo Switch keys on the server* | The game needs keys from a newer firmware. Replace `prod.keys`. |
| *No PlayStation 3 firmware on the server* | Add `PS3UPDAT.PUP` as PS3 firmware. |
| *No PlayStation Vita firmware on the server* | Add Sony's Vita system software, `PSVUPDAT.PUP`, as Vita firmware. |
| *No PlayStation Vita font package on the server* | Add Sony's Vita font package (Sony names it `PSP2UPDAT.PUP`) as Vita firmware too. The Vita needs both files. |
| *Couldn't install the PlayStation Vita firmware* | One of the Vita firmware files on the server is damaged or is not a Vita file. Replace it in RomM. |
| *Encrypted 3DS games can't be played* | The dump is encrypted. Use a decrypted cartridge dump (`.3ds`, `.cci`, `.cxi`). |
| *The server couldn't convert this game* | RomM tried to turn the file into one the console can play and could not. For a Switch game, check that `prod.keys` is in RomM's Switch firmware under that exact name. A big game can be over RomM's limit: see [Games RomM converts](romm.md#games-romm-converts). Otherwise the file may be damaged. |
| *No license for this game on the server* | Put the game's `.rap` file in the same RomM game folder as its PKG. |
| *No Xbox BIOS on the server* | Add the MCPX boot ROM and a flash BIOS as Xbox firmware. |
| *This game's file is a web page, not a game* | The file on the server is a saved download page. Replace it in RomM. |
| *Needs X.X GB more space* | Remove downloads (Settings, Storage, Downloads) or plug in a drive. |
| *Couldn't start this game* | Check the format against [Systems](systems.md#file-formats-in-short). A zipped Dreamcast, GameCube, Wii or Saturn disc will not start: use CHD, RVZ or ISO. |
| *Disc can't be read* | A PS2 disc image that would not start. It may be damaged, or be a CD image made from a DVD. Replace it in RomM with a CHD or ISO made from the original disc. |
| *Couldn't download this game* | The console could not fetch the game. Check that the server answers (the top bar says *Offline* when it does not) and try again. |
| *Needs a controller* | Only Wii Remotes are on, and this is not a Wii game. Turn on a pad, or see [Wii Remotes](controllers.md#wii-remotes). |
| *No Chihiro BIOS on the server* | Add `chihiro.zip` and `seganetw.zip` as firmware for the Chihiro folder. See [Chihiro](arcade.md#chihiro). |
| *No Triforce BIOS on the server* | Add `segaboot.gcm` as firmware for the Triforce folder. See [Triforce](arcade.md#triforce). |
| *... doesn't match its set* (an arcade game) | The zip, or a Chihiro `.bin`, is not the game its name says. Use the set MAME 0.289 lists, under its own name. See [Arcade](arcade.md#setting-out-the-sets). |
| *Needs linux-arcade-files.tar on the server* | The game needs PhysX or FMOD. Make the file and add it to RomM: see [Linux Arcade](linux-arcade.md#setting-it-up-for-the-librarys-owner). |
| *No Windows files on the server* | Add `windows-arcade-files.tar` to RomM: see [Windows Arcade](windows-arcade.md#setting-it-up-for-the-librarys-owner). |
| *The Windows files on the server are out of date* | Download the script again, make the file again, and put it in RomM in place of the old one. See [Windows Arcade](windows-arcade.md#setting-it-up-for-the-librarys-owner). |
| *No Xbox 360 system update on the server*, or *Wrong Xbox 360 system update* | A Kinect game needs Microsoft's system update, as Xbox 360 firmware: see [Kinect](kinect.md#setting-it-up-for-the-librarys-owner). |
| *No keys for this game on the server* | Dance Central 2 or 3 needs its file of keys beside it: see [Kinect](kinect.md#setting-it-up-for-the-librarys-owner). |
| *Can't connect* (changing the RomM server's address) | Nothing answered at that address. Check the address and its port. |

## A game is greyed out

A greyed game says why beside its name and on its page. It lights up by itself
once what it needs is there.

| It says | What it needs |
|---|---|
| *Needs conversion turned on in RomM* | The game is in a format no emulator here opens, and RomM can convert it as it downloads. Whoever runs the server turns that on: see [Games RomM converts](romm.md#games-romm-converts). |
| *3DS CIA files can't be played* | RomM cannot convert this one: it is a `.zcia`, or a CIA inside an archive. Put the plain `.cia` or a decrypted cartridge dump (`.3ds`, `.cci`, `.cxi`) in RomM instead. |
| *Turn on a Wii Remote* | Press a button on your Wii Remote. |
| *Needs a Wii Remote* | Pair one: see [Wii Remotes](controllers.md#wii-remotes). On a Wii U game it cannot be helped: Wii Remotes do not work there. |
| *Needs MotionPlus* | A TechKen Remote, paired and on. MotionPlus does not work here on Nintendo's own Remotes. See [Wii Remotes](controllers.md#wii-remotes). |
| *Needs a Wii U GamePad* | The game cannot be played without the GamePad's own screen, which is not supported. |
| *Needs a light gun* | The game is made for a light gun. Plug in a Sinden light gun: FinalBurn Neo's, MAME 2003-Plus's, MAME 0.289's, Flycast's (Naomi and Atomiswave), Model 2's, Model 3's, Chihiro's, Linux Arcade's and Windows Arcade's gun games then play. See [Sinden light guns](light-guns.md#which-games-take-a-gun). |
| *Needs a Kinect*, *Slim Kinect not supported yet* | A Kinect for Xbox 360, model 1414, plugged in. The slim one doesn't work yet. See [Kinect](kinect.md). |
| *Not supported* (an arcade game) | No emulator here plays it, its emulator marks it as not working, or it was made for something other than a controller. A big Linux Arcade or Windows Arcade game can also show it when RomM gave up reading its zip: see [Linux Arcade](linux-arcade.md#setting-it-up-for-the-librarys-owner) or [Windows Arcade](windows-arcade.md#setting-it-up-for-the-librarys-owner). |
| *Emulator not installed* | The Switch and Xbox emulators are still being installed: see [The Library](#the-library). |

## A game crashes, freezes or looks wrong

Some games do this inside their emulator, and no setting on the console
changes it. You are brought back to Home and your save is still sent. Every
game plays as its emulator plays it, so a game like this waits for the
emulator to be fixed.

On the PlayStation Vita, Vita3K has a known problem with some games on AMD
graphics under Linux:
[Vita3K/Vita3K#3099](https://github.com/Vita3K/Vita3K/issues/3099).

## The Library

- **A system is missing.** Its RomM platform slug must match the
  [list](systems.md#every-system).
- **A tile says *Emulator not installed*.** Switch and Xbox emulators install
  from Flathub on the first boot with internet (RomM alone is not enough), and
  try again every six hours.
  Leave the console on and connected.
- **The top bar says *Offline*.** The server cannot be reached. Games on the
  drive still play, and saves wait. See [Offline](library.md#offline).

## Controllers

- **A controller will not pair.** The console pairs without a passkey. Put the
  controller in pairing mode again, and keep it close.
- **A Wii Remote will not pair.** Press the red sync button inside the battery
  cover, not the 1 and 2 buttons.
- **A Sinden light gun misses, stops or does not aim.** See
  [Sinden light guns](light-guns.md#when-something-is-wrong).
- **A Kinect game doesn't see you.** See [Kinect](kinect.md#playing).
- **No pause menu with the keyboard.** In PS2 games, and in the games that
  run as [programs of their own](systems.md#programs-of-their-own), use a pad: both
  sticks pressed together.

## The screen

- **The TV is black.** The console turned the screen off after the time in
  Settings, Display. Press any button; that first press only wakes
  it, and buttons do nothing for 3 seconds while the picture comes back.

## Sound

- **No sound.** The sound plays on the TV the picture is on, so check the TV's
  volume and its input first. A speaker in the PC's case, a USB sound card and
  a USB headset get none of it, and there is no setting for that: only
  headphones in a jack that senses the plug take it, while they are in. See
  [Display and Sound](picture.md#sound).
- **No sound after starting from a USB drive.** Restart the console from its
  menu. See [Run from a USB drive](portable.md).
- **A pinball table's music and voices are quiet.** That is the machine's
  own volume. See [Pinball](pinball.md).
- **Still silent.** Send a report ([below](#reporting-a-problem)): it shows
  where the sound goes.

## Remote Play

- **Steam looks washed out on the device.** Turn on HDR in Moonlight's settings.
- **The device cannot find the console.** Check the TV is on (Remote Play
  needs a screen to stream), that Remote Play is on, and that the device is on
  the same network (or on Tailscale, using the Tailscale address).

## Reporting a problem

1. Settings, **System**, **Diagnostic report**. Scan the code with a
   phone on the same network to download the report, or type the address
   shown under it into a computer. It is also in
   [File access](file-access.md), under `reports`.
2. [Open an issue](https://github.com/MMagTech/cabinetos/issues/new/choose)
   and attach the report. Say what you saw and when.

The report says which machine it is, every version, the settings and the
console's logs, lists the games that share a name with their file names
and your firmware files by name and size, and says for each game you
played which save the console is on and what it still has to send to your
server, and for each Switch, PlayStation 3, PlayStation 4 or Xbox 360 game played, which
of its updates and DLC its last Play used.
Your server's address, names, Wi-Fi networks, network addresses, serial
numbers and passwords are replaced before it is written, so it is safe to
post. Game titles and those file names stay in.

If the console does not get as far as Settings, a report from the next boot
still has the boot that failed. With Developer access, `cabinetos-report`
makes the same file.

CabinetOS Handheld is tested on the Steam Deck OLED and LCD so far, so reports from
other handhelds are how it gets better on them.
