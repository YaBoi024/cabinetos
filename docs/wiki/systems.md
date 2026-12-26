# Systems, formats and BIOS

CabinetOS plays **38 systems**, from the Atari 2600 to the Xbox 360, Switch,
PS3, Wii U and PS Vita. Everything comes from your RomM server: games, BIOS, firmware
and keys. CabinetOS ships none of them.

Find your system in the list. Below it:

- [How the console finds your games](#how-the-console-finds-your-games)
- [How BIOS, firmware and keys reach the console](#how-bios-firmware-and-keys-reach-the-console)
- [File formats in short](#file-formats-in-short)
- [What works where](#what-works-where): save states, screen looks and achievements.
- Good to know: [Nintendo 3DS](#nintendo-3ds), [Nintendo DS](#nintendo-ds),
  [Philips CD-i](#philips-cd-i), [PlayStation 3](#playstation-3),
  [PlayStation Vita](#playstation-vita), [Wii and Wii U](#wii-and-wii-u)

## Every system

| System | RomM slug | Emulator | Formats | BIOS, firmware or keys |
|---|---|---|---|---|
| 3DO | `3do` | Opera | iso, bin, chd, cue | **Required:** `panafz10.bin` (1 MB, any name) |
| Arcade | One folder for each kind of board: see [Arcade](arcade.md#where-each-game-goes) | Picked for each game | zip, 7z. Some boards differ: see [Arcade](arcade.md) | Some boards need one: see [Arcade](arcade.md#setting-out-the-sets) |
| Atari 2600 | `atari2600` | Stella 2014 | a26, bin | None |
| Atari 7800 | `atari7800` | ProSystem | a78, bin | None |
| Dreamcast | `dc` | Flycast | chd, cdi, gdi, cue, m3u | Optional: `dc_boot.bin` (2 MB, any name). Without it Flycast uses its own. |
| Game Boy | `gb` | Gambatte | gb, dmg | None |
| Game Boy Advance | `gba` | mGBA | gba | Optional: `gba_bios.bin` |
| Game Boy Color | `gbc` | Gambatte | gbc | None |
| Game Gear | `gamegear` | Genesis Plus GX | gg | None |
| GameCube | `ngc` | Dolphin | rvz, iso, gcz, ciso, wia, gcm | None |
| Genesis / Mega Drive | `genesis` | Genesis Plus GX | md, gen, smd, bin | None |
| Master System | `sms` | Genesis Plus GX | sms | None |
| Neo Geo Pocket Color | `neo-geo-pocket-color` | Beetle NGP | ngp, ngc, ngpc | None |
| NES | `nes` | FCEUmm | nes, fds, unf, unif | None |
| Nintendo 3DS | `3ds` | Azahar | decrypted 3ds, cci, cxi or 3dsx, or the compressed zcci, zcxi, z3dsx. [Converted by RomM](romm.md#games-romm-converts): cia | None. See [Nintendo 3DS](#nintendo-3ds) |
| Nintendo 64 | `n64` | Mupen64Plus-Next | z64, n64, v64 | None |
| Nintendo DS | `nds` | melonDS | nds, dsi, ids | Optional: `bios7.bin`, `bios9.bin`, `firmware.bin` |
| OpenBOR | `openbor` | AnyBOR | a game's whole download as a zip, its `.exe` and all, or its one `.pak` | None. See [OpenBOR](openbor.md) |
| Philips CD-i | `philips-cd-i` | OpenCDi | chd, cue, bin, iso | **Required:** `cdimono1.zip`, MAME's CD-i set (it carries the video cartridge's `vmpega.rom` too), or `cdi220b.rom` and `vmpega.rom`. See [Philips CD-i](#philips-cd-i) |
| Pinball | `pinball` | Visual Pinball X | each table's folder (or a zip or 7z of it), with its one `.vpx` | None. A table that runs a real machine's ROM carries it in its own folder. See [Pinball](pinball.md) |
| PlayStation | `psx` | PCSX ReARMed | chd, cue, bin, pbp, m3u, img, iso | Optional: `scph5501.bin` (or `scph5500`, `scph5502`, `scph1001`, `scph7001`, `scph101`). Without one it uses its own. |
| PlayStation 2 | `ps2` | PCSX2 | chd, iso | **Required:** a PS2 BIOS dump, for example `SCPH-70012.bin` (any name). With several, each game uses the one for its region, else a USA one |
| PlayStation 3 | `ps3` | RPCS3 | decrypted iso, or pkg | **Required:** `PS3UPDAT.PUP` (installed once). See [PlayStation 3](#playstation-3) |
| PlayStation Vita | `psvita` | Vita3K | zip or vpk, with its licence inside (NoNpDrm) | **Required:** both of Sony's files: the system software (`PSVUPDAT.PUP`) and the font package (Sony names it `PSP2UPDAT.PUP`), any names. See [PlayStation Vita](#playstation-vita) |
| PSP | `psp` | PPSSPP | iso, cso, chd, pbp. [Converted by RomM](romm.md#games-romm-converts): zso | None |
| Saturn | `saturn` | Beetle Saturn | chd, cue, ccd, toc, m3u | **Required:** `sega_101.bin` (Japan) or `mpr-17933.bin` (US and Europe) (512 KB, any name) |
| Sega 32X | `sega32` | PicoDrive | 32x, bin | None |
| Sega CD | `segacd` | Genesis Plus GX | chd, cue, iso | **Required:** `bios_CD_U.bin`, `bios_CD_E.bin` or `bios_CD_J.bin` (128 KB, any name) |
| SNES | `snes` | Snes9x | sfc, smc, swc, fig, bs, st | None |
| Switch | `switch` | Eden | nsp, xci. [Converted by RomM](romm.md#games-romm-converts): nsz, xcz | **Required:** `prod.keys`. Optional: `title.keys`, and a firmware zip (any zip with *firmware* in its name) |
| TurboGrafx-16 | `tg16` | Beetle PCE Fast | pce | None |
| TurboGrafx-CD | `turbografx-cd` | Beetle PCE Fast | chd, cue, ccd | **Required:** `syscard3.pce` (256 KB, any name) |
| Vectrex | `vectrex` | vecx | vec, bin | None |
| Virtual Boy | `virtualboy` | Beetle VB | vb, vboy | None |
| Wii | `wii` | Dolphin | rvz, iso, wbfs, wia, ciso, wad | None. See [Wii](#wii-and-wii-u) |
| Wii U | `wiiu` | Cemu | wua | None (a `.wua` is already decrypted) |
| Xbox | `xbox` | xemu | iso, xiso | **Required:** the MCPX boot ROM (512 bytes, for example `mcpx_1.0.bin`) and a flash BIOS (256 KB, 512 KB or 1 MB), recognised by contents, any names |
| Xbox 360 | `xbox360` | Xenia | iso, xex, zar, LIVE and CON packages | None. Kinect games need Microsoft's system update: see [Kinect games](#xbox-360-kinect-games) |

## How the console finds your games

- **One Library tile per RomM platform.** The console matches RomM's platform
  slug (the second column above). The tile's name is RomM's own name for the
  platform. Every arcade folder is one tile, **Arcade** ([Arcade](arcade.md)).
- **A platform not in the list gets no tile** (Jaguar and ColecoVision, for
  example). Its games still show in Search and in collections. Game & Watch is
  left out on purpose: the games are too small to play on a television.
- **A tile whose emulator is still being set up is greyed**, with *Emulator not
  installed*. Eden (Switch) and xemu (Xbox) come from Flathub on the first boot
  with internet, so they can take a few minutes to appear. RomM on your own
  network is not enough for these two.

## How BIOS, firmware and keys reach the console

Put them in RomM as **firmware for that platform** (in RomM's library, the
`bios/<platform>/` folder; see [RomM's documentation](https://docs.romm.app)).
Then do nothing: every launch asks RomM for that platform's firmware and
downloads anything new into the console's shared BIOS folder.

- Files already on the console at the same size are not fetched again.
- For the systems marked **any name** above, the console recognises the file by
  its size or contents and copies it under the name the emulator expects. The
  names given are the usual ones.
- Offline, the console uses what it already has.
- When a required BIOS is missing, the game does not start and the screen says
  so, for example *No Sega Saturn BIOS on the server*. For Switch, PS3 and
  Xbox it says *keys*, *firmware* or *BIOS*. For an arcade game it names the
  folder the BIOS goes in, for example *No Naomi BIOS on the server*.

## File formats in short

- **Single files play as they are**, whatever their extension: `.chd`, `.rvz`,
  `.iso`, `.sfc` and so on.
- **Zip, 7z, rar and gz are unpacked** before the game starts, except for
  arcade, Dreamcast, GameCube, Wii and Saturn, which are handed the archive
  unopened. **Do not zip Dreamcast, GameCube, Wii or Saturn discs**: use CHD
  for Dreamcast and Saturn, RVZ or ISO for GameCube and Wii.
- **CD systems: prefer CHD.** A zipped cue/bin set works when the `.cue` comes
  first in the archive.
- **A game on several discs is one folder in RomM**, every disc in it:
  `Game (Disc 1).chd`, `Game (Disc 2).chd`. The console fetches them all, keeps
  one save for the game, and changes discs from the pause menu. Discs are
  ordered by the `(Disc N)` in their names. Loose discs are separate games.
  This works on PlayStation, PlayStation 2, Saturn, Dreamcast, Sega CD, 3DO,
  Philips CD-i and GameCube: see
  [Games on several discs](discs.md).
- **Switch `.nsz` and `.xcz`, 3DS `.cia` and PSP `.zso` play once RomM converts
  them**, which it does by itself when that is turned on: see
  [Games RomM converts](romm.md#games-romm-converts).

## What works where

| | Save states, rewind, fast forward | Screen looks | Achievements |
|---|---|---|---|
| 2600 to Saturn, N64, Dreamcast, PS1, PSP, DS (built-in emulators) | Yes | Most | Yes |
| PS2 | States; no rewind or fast forward | No | Yes |
| GameCube, Wii | States; no rewind or fast forward | No | Yes |
| 3DS | States and fast forward; no rewind | No | No |
| OpenBOR | States and fast forward; no rewind | Yes | No |
| Philips CD-i | Yes | Yes | No |
| Arcade, apart from the boards below | Yes | Yes | Where FinalBurn Neo or Flycast plays the game |
| Arcade: Triforce | No | Yes | No |
| [Programs of their own](#programs-of-their-own) | No | No | No |

Saves sync for every system. See [Saves, states and sync](saves.md).

## Programs of their own

**Switch, PS3, Xbox, Xbox 360, Wii U, PS Vita, Model 2, Model 3, Chihiro,
Linux Arcade, Windows Arcade and pinball** run in emulators that are whole
programs of their own, not built into the console. Every other system plays
in the console's built-in emulators. In these games:

- There are no save states, rewind or fast forward, no screen looks and no
  achievements.
- A USB keyboard does not reach the [pause menu](pause-menu.md): use a pad.
- Of the [in-game shortcuts](navigation.md#in-game-shortcuts), only the tap
  works: use the pause menu for a screenshot.

## Nintendo 3DS

- **Decrypted cartridge dumps play.** An encrypted dump does not, and says
  *Encrypted 3DS games can't be played*.
- **`.cia` files play when RomM converts them**: see
  [Games RomM converts](romm.md#games-romm-converts). A `.zcia`, or a CIA inside an
  archive, is greyed: *3DS CIA files can't be played*.
- **Updates and DLC do not play yet**: they come as `.cia` files.
- **The two screens side by side**, the top screen on the left. L3 shows one
  at a time, and the right stick is the touch screen: see
  [Buttons and shortcuts](navigation.md#on-some-systems).
- **Save states and fast forward, no rewind.** A 3DS state may not load
  after an update changes the emulator: *Couldn't load that state*. Saves
  are not affected.
- **Games get no internet.** The emulated 3DS has no connection, so online
  features and downloads inside games do not work.

## Nintendo DS

- **The two screens one above the other.** L3 shows one at a time, the right
  stick is the touch screen, and R2 closes the lid: see
  [Buttons and shortcuts](navigation.md#on-some-systems).

## Philips CD-i

- **The pointer and its buttons:** see
  [Buttons and shortcuts](navigation.md#on-some-systems).
- **Games start by themselves:** the console clicks *Play CD-i* on the CD-i's
  own menu for you.
- **The video cartridge** that games with full-screen video need (Dragon's
  Lair, Creature Shock, The 7th Guest) comes from `vmpega.rom`, which
  `cdimono1.zip` carries.
- **50 or 60 Hz by region:** a game RomM lists for the USA or Japan runs at
  60 Hz, every other game at 50 Hz, as on a European CD-i.
- **A light gun:** one gun, for the gun games such as Mad Dog McCree. See
  [Light guns](light-guns.md#which-games-take-a-gun).
- **Saves** sync with RomM, one for each game. Other apps can't use them yet.
- **Save states, rewind and fast forward** work. There are no achievements: none
  exist for the CD-i.

## PlayStation 3

- **A PKG game** needs its `.rap` licence in the same RomM game folder. A game
  that comes as a trial needs its unlock key, a small `.pkg`, there too.
- **Updates and DLC** in the game's `update` and `dlc` folders install when you
  press Play, each DLC with its `.rap` licence beside it: see
  [Game updates and DLC](game-updates-and-dlc.md).

## PlayStation Vita

- **Played as a PlayStation TV.** Each controller is its own player, and
  games that support the PS TV get L2, R2, L3 and R3.
- **The first Play installs** the firmware (once per console) and the game.
  Installing takes about twice the game's size on the drive while it runs. A
  removed game takes its install with it.
- **The touch screen:** hold **L3** for half a second to show two dots that
  touch it. See [Buttons and shortcuts](navigation.md#on-some-systems).
- **Tilting the Vita:** with a controller that has motion sensors (PS4, PS5,
  Switch), player 1 tilts or turns it where a game asks you to move the Vita.
  Other players' controllers do not tilt it. See
  [Motion](controllers.md#motion).
- **What a PS TV could not do, the console cannot either:** the rear touch
  pad and the camera. A game that needs them may stop where it does. Sony
  kept those games off the PS TV.
- **No save states**, fast forward or rewind. Saves sync with your server. A
  real Vita's saves do not load.
- **Updates and DLC do not play yet.** Games get no internet.

## Wii and Wii U

- A Wii game that takes a **Classic Controller** gets one on every pad. One that
  takes a **GameCube pad** gets that. Anything else needs a real **Wii Remote**
  (see [Controllers](controllers.md#wii-remotes)) and is greyed while no Remote
  is on: *Turn on a Wii Remote*, or *Needs a Wii Remote* when none is paired.
  A game that requires MotionPlus is greyed with *Needs MotionPlus* until a
  TechKen Remote is paired, and plays while one is on: Nintendo's own Remotes
  cannot use MotionPlus here.
- Your Miis from the Mii Channel are copied into every Wii game.
- Wii U games that need a Wii Remote or the GamePad are greyed: *Needs a Wii
  Remote*, *Needs a Wii U GamePad*.
- **Tilting the GamePad:** with a controller that has motion sensors (PS4,
  PS5, Switch), player 1 tilts or turns it where a game asks you to move the
  GamePad. See [Motion](controllers.md#motion).

## Xbox 360 Kinect games

**This is experimental.** Games made for the Kinect play with a real one, and
some may not start, or may lose sight of you, until the emulator improves.

- **Which Kinect:** the one for Xbox 360, model 1414, with its power supply,
  plugged into the PC. The slim one, model 1473, doesn't work yet: *Slim
  Kinect not supported yet*. The model is on the label underneath.
- **Which games:** the ones that need a Kinect. Without one plugged in they are
  greyed, *Needs a Kinect*, and so they are during Remote Play. A game that can
  also be played with a controller plays with the controller only.
- **Whoever pressed Play raises a hand first.** The game takes the first hand
  it sees for theirs. If it took somebody else's, hold your left arm out to
  the side to open the Kinect's own menu, and choose **Sign in**.
- **Everyone with an account on the console can play as themselves.** The next
  player picks their name from the game's list, with no PIN. Each person's
  progress goes to their own RomM account. Anyone else plays as a guest, and
  nothing is saved for them.
- **Kinect ID lets a game know your face,** so it can skip the list of names.
  Start it once like a game, with a controller at hand, and let it scan your
  face. Do it on each console you play on. A game doesn't always know you:
  then pick your name as before.
- **The Kinect is off outside these games**, so the light guns can stay plugged
  in. The guns are off while a Kinect game runs.
- **Faces the Kinect learns stay on the console.** They are never sent to your
  server or put in a report.

### Setting it up, for the library's owner

1. **Download Microsoft's system update** from Microsoft:
   [SystemUpdate_17559_USB.zip](https://download.microsoft.com/download/8/f/4/8f456817-e264-4207-9b95-6efc990fee98/SystemUpdate_17559_USB.zip)
   (116 MB). Every Kinect game needs it.
2. **Put the zip in RomM as Xbox 360 firmware**, as it is. The console fetches
   it at the first launch. Without it: *No Xbox 360 system update on the
   server*.
3. **For avatars, add the Avatar Editor as a game.** Open the zip. In its
   `$SystemUpdate` folder are `AvatarEditor.xex` and three files that begin
   with `L.AvatarEditor.xex` and end in `.xzp`. Put those four in one folder,
   called for example `Avatar Editor`, in RomM's Xbox 360 folder. Each person
   makes an avatar in it once, and it is in every Kinect game they play. Without
   one, the console gives them an avatar of its own.
4. **For Kinect ID, do the same** with `BiometricSetup.xex` and the two files
   that begin with `L.BiometricSetup.xex` and end in `.xzp`, from the same
   place in the zip: a folder of their own, called for example `Kinect ID`.
   Leave it out if nobody wants it. Every game plays without it.
   If it doesn't show up in RomM's list, RomM took it for another game, such as
   Kinect Joy Ride, and hid it behind that one: unmatch it and name it Kinect ID.
5. **Dance Central 2 and 3** also need a file of keys, `title_keys.toml`, in the
   game's own folder on the server, beside the game. Without it: *No keys for
   this game on the server*.
