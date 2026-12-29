# What's new

Every update that reached consoles, newest first. To update: Settings,
**System**, **System update**. An update you skipped is included in the next
one you install, so you only ever install the newest.

## 2026.12.29.4 {#v2026-12-29-4}

- **Fixed:** during Remote Play, a Wii Remote or a light gun at the TV could
  still move through the menus and pause the game of the person streaming. They
  do nothing now until the stream ends, as every other controller at the TV
  already did ([Remote Play](remote-play.md#while-a-device-is-streaming), #897).
- **Fixed:** a direction held on a controller at the moment a stream started or
  ended could leave the menu moving by itself.

## 2026.12.29.3 {#v2026-12-29-3}

- **Fixed:** Recent on Home could be nearly empty when the games you played last
  need a Wii Remote, a light gun or a Kinect that isn't there, or during Remote
  Play. Older games you can play now fill the row, and the ones that were left
  out come back where they were once they can be played again
  ([Home](library.md#home), #896).

## 2026.12.29.2 {#v2026-12-29-2}

- **New:** PlayStation 4 games. Many do not start yet, or stop part way. A game is a
  `.zar`, converted on a computer before it goes in RomM, its updates and DLC
  play too, and the PS4's own system files go in RomM first
  ([PlayStation 4](systems.md#playstation-4), #710).

## 2026.12.28 {#v2026-12-28}

- **New:** Xbox 360 games that need a Kinect, played with a real one. This is
  experimental: some games may not start, or may lose sight of you. Plug in a
  Kinect for Xbox 360 (model 1414, not the slim one) and press Play. Whoever
  pressed Play raises a hand first; the next player picks their name in the
  game, and everyone's progress goes to their own RomM account. The library's
  owner puts Microsoft's system update on the server first
  ([Kinect](kinect.md), #890).
- **New:** make an avatar in the Xbox 360's Avatar Editor and it is in every
  Kinect game you play, on every console (#890).
- **New:** scan your face once in the Xbox 360's Kinect ID, and Kinect games can
  know who you are when you step in. They don't always yet: when one doesn't,
  pick your name from its list (#890).

## 2026.12.25.3 {#v2026-12-25-3}

- **New:** with two or more people on the console, it asks who is playing when
  it starts, after Sleep and after the screen has turned itself off, never over
  a game. Pick your face and play. Switching from your name at the top of Home
  works as before ([Who's playing](players.md#whos-playing)).
- **New:** everyone can set a PIN of their own, asked for when their face is
  picked: Settings, **Accounts**, **Set a PIN**. The owner's PIN still protects
  Settings as it did. Forgot yours? See [Forgot your PIN](players.md#forgot-your-pin).
- **New:** **Guest**, for a friend with no RomM user. Settings, **Accounts**,
  **Add an account**, **Guest user**. Their saves stay on this console and never
  mix with yours ([Guest](players.md#guest)).
- **New:** done playing? Press **Start** and choose **Lock**, and the faces are
  up for whoever is next.
- **Fixed:** the last of a PIN's four dots never filled in as you typed it.

## 2026.12.25.2 {#v2026-12-25-2}

- **New:** hide a system you don't use. Press **Y** on it in the Library and
  choose **Hide**: it is gone from the Library, Home, Search and your
  collections, for you alone, on this console. To bring it back: Settings,
  **System**, **Hidden systems**
  ([Hiding a system](library.md#hiding-a-system), #886).
- **New:** a list in Settings with more than six rows has a scroll bar, so you
  can see there is more below: Wi-Fi networks, Credits and licenses and the
  rest (#886).
- **Changed:** **Game events** is in Settings, **Network** now, under Tailscale. It
  was in System. Nothing else about it changed.

## 2026.12.25 {#v2026-12-25}

- **Changed:** in a Wii game that takes both a Wii Remote and a regular
  controller, a Wii Remote that presses Play is now player 1, as any other
  controller already was. Before, it came after every controller that was on.
  Not while another Remote you used earlier is off: turn that one on first
  ([Wii Remotes](controllers.md#wii-remotes), #873).

## 2026.12.24.5 {#v2026-12-24-5}

- **Fixed:** some Wii discs keep their save in a different place from the
  rest, the ones that can add a channel to the Wii's menu. Their saves stopped
  reaching RomM after the first time, and did not show up in the game on
  another console. Both work now. A save that was stuck goes up the next time
  you start the game (#881).

## 2026.12.24.4 {#v2026-12-24-4}

- **Fixed:** **Resume** on a PlayStation 2 game could come up as a black
  screen with the game's sound still playing. The picture is there now (#878).
- **Fixed:** on PlayStation 2, *Press (A) to continue* went away by itself
  after a save state loaded, and the game stood still with nothing on screen
  to say why. It stays until you press (#878).

## 2026.12.24.3 {#v2026-12-24-3}

- **New:** PlayStation 2 games on several discs play as one game: **Change
  disc** in the pause menu, one memory card for the whole game, and Play
  carries on from the disc you were last on. Put every disc of the game in one
  folder in RomM
  ([Games on several discs](discs.md)). It was tested by script, on few games.
  If a game does not carry on after a disc change, please report the game and
  what happened (#871).

## 2026.12.24.2 {#v2026-12-24-2}

- **New:** Switch games kept as `.nsz` or `.xcz`, Nintendo 3DS games kept as
  `.cia` and PSP games kept as `.zso` play, converted by RomM as they
  download. The files in your library are not changed. Press **Play** or
  **Download** as for any game; the row says *Converting…* first. It has to
  be turned on in RomM 5.5 or newer
  ([Games RomM converts](romm.md#games-romm-converts), #877).
- **Changed:** a game in one of those formats is greyed with *Needs
  conversion turned on in RomM* until it is. 3DS `.cia` games were not shown
  at all before, and Switch ones looked playable but did not start. Every
  reason a game can be greyed, and what to do about it, is now in one place
  ([A game is greyed out](troubleshooting.md#a-game-is-greyed-out), #877).

## 2026.12.23.5 {#v2026-12-23-5}

- **New:** [save states](saves.md#save-states) for GameCube, Wii and PS2, in
  the pause menu, on the game's page and with **Resume**. There is no rewind.
  A state may not load after an update changes the emulator, and on GameCube
  and Wii it can freeze the game instead of being refused, so keep using the
  game's own save too (#872).

## 2026.12.23.4 {#v2026-12-23-4}

- **New:** go back to the version before a bad update: Settings, **System**,
  **Roll back to ...**, then **Restart**. The version you left is skipped, and
  the next one is offered as usual. The row shows once the version before
  yours can roll back too, so look for it after your next update
  ([Roll back a bad update](updates.md#roll-back-a-bad-update), #862).
- **Changed:** the list of versions no longer shows for a second at every
  start. It shows only after a start that went wrong, for five seconds, so an
  older version can be picked with a keyboard (#862).
- **Changed:** the screens with a QR code fade in and out (#862).

## 2026.12.22.4 {#v2026-12-22-4}

- **Fixed:** in some Wii games a
  [Wii Balance Board](controllers.md#wii-balance-board) that was already on was
  seen but never felt your weight. Every game made for the board now gets it
  about ten seconds after it starts, or as soon as it will take it. There is
  nothing to press (#866).
- **Fixed:** once a Wii game let go of a
  [Wii Balance Board](controllers.md#wii-balance-board), or of a
  [Wii Remote](controllers.md#wii-remotes) left alone for about five minutes,
  nothing brought it back until you quit. Press its button and the game takes
  it again. If it had switched off, the first press turns it on and the next
  one brings it back to the game (#866).

## 2026.12.22.3 {#v2026-12-22-3}

- **Fixed:** a [Wii Balance Board](controllers.md#wii-balance-board) was
  switched off when you quit a Wii game, so the next board game did not take
  it until you pressed its button. It now stays on between games, and is still
  switched off after five minutes with no Wii game.

## 2026.12.22 {#v2026-12-22}

- **New:** a [Wii Balance Board](controllers.md#batteries)'s battery shows in
  the top bar as **WB** while it is on, and a notice says when it runs low.
- **Fixed:** the board's blue light went out in some games while the board was
  in use. It now stays on while the board is connected, as on a Wii.

## 2026.12.21.2 {#v2026-12-21-2}

- **New:** a real [Wii Balance Board](controllers.md#wii-balance-board) works
  in the Wii games made for it. It pairs where Wii Remotes do, with its red
  sync button.
- **Changed:** in Settings, Controllers, **Wii Remotes** is now **Wii
  controllers**, and **Pair a Wii Remote** is **Pair a Wii controller**.

## 2026.12.21 {#v2026-12-21}

- **Fixed:** a Wii U game kept in a folder of its own on RomM, as RomM's
  upload makes one when a manual goes beside it, is no longer greyed as
  *Needs a Wii U GamePad* when it plays on a controller. Wii and GameCube
  games in folders that RomM has no game code for are read the same way, so
  a Wii game is greyed only when it needs a Wii Remote, and a GameCube
  game's saves reach RomM.

## 2026.12.19.4 {#v2026-12-19-4}

- **Fixed:** in [Remote Play](remote-play.md#several-players-on-one-device),
  players each on a device of their own keep playing when one of them
  leaves. Before, the first to leave handed the game back to the TV's
  controllers, and the others' buttons did nothing until someone connected
  again.
- **Changed:** in [Remote Play](remote-play.md#while-a-device-is-streaming),
  a stream nobody presses anything in for the time in **Turn off screen
  after** now ends even in the middle of a game, and the game waits paused
  for the player to connect again. Before, a stream left open in a game held
  the console until it was quit.

## 2026.12.19.3 {#v2026-12-19-3}

- **Fixed:** a save made while the server was away now reaches RomM when
  the server is back, even if somebody else is signed in by then. Before, it
  waited on the console until its owner signed in again. Switching person
  no longer waits for a save to finish uploading. See
  [Switch person](players.md#whos-playing).

## 2026.12.19.2 {#v2026-12-19-2}

- **New:** in [Remote Play](remote-play.md#several-players-on-one-device),
  three or four players on one device play PS1, PS2, Saturn, SNES, NES and
  the four-player Genesis games through the console's 4-player adapter, as
  in the room. Before, a stream kept two players there.

## 2026.12.19 {#v2026-12-19}

- **Fixed:** in [Remote Play](remote-play.md), a PlayStation controller on
  the device, or another controller with motion sensors or a touchpad, plays.
  Before, its buttons did nothing.

## 2026.12.18 {#v2026-12-18}

- **New:** a USB dance mat plays PlayStation and PlayStation 2 dance games
  as a mat, jumps included: left and right, or up and down, stepped on
  together reach the game as both. Plug it in and start the game; hold the
  mat's Select for two seconds for the pause menu. Konami's PlayStation 3
  mat was tried. See [Dance mats](controllers.md#dance-mats) (#854).

## 2026.12.15.7 {#v2026-12-15-7}

- **Fixed:** in Library, moving onto a platform or collection could make its
  name jump to one line (Master System, Game Boy Advance) and the game count
  under it move up. A tile now grows as it is, name and count included,
  smoothly. A game without a cover, on Home, in a grid or in Search, grows
  the same way with its name on it.

## 2026.12.15.6 {#v2026-12-15-6}

- **New:** Triforce arcade games play, in the Arcade tile: Mario Kart Arcade
  GP, Mario Kart Arcade GP 2 and F-Zero AX were tried. Put each game's disc
  in RomM's `triforce` folder, and `segaboot.gcm` as that folder's firmware.
  Both Mario Karts start with no camera error and no wait for linked
  cabinets, and a player's card is part of your save. Hold Start for a
  second for the board's test menu. See
  [Triforce](arcade.md#triforce) (#618).

## 2026.12.15.5 {#v2026-12-15-5}

- **Changed:** opening a game from Search, and going back, is one smooth
  fade, as from Home. The keyboard no longer disappears at once as the game's
  page opens, or slides up as you come back: it fades with the rest of
  Search.

## 2026.12.15.4 {#v2026-12-15-4}

- **Fixed:** a Lindbergh game whose folder also holds the cabinet's start
  script went back to Home at once. Linux Loader is now told which program
  to start.
- **Fixed:** a game whose files include names in Japanese or another
  language outside plain English letters unpacked only in part and said Not
  supported. Every name now unpacks, and a game that cannot be unpacked
  whole says "Couldn't open this game's file" rather than half starting.

## 2026.12.15.3 {#v2026-12-15-3}

- **Fixed:** after a game's file changed in RomM, such as an updated
  pinball table or a better copy of a game, its saves stayed on the console
  and never reached RomM again, with nothing said. They now go into a new
  save channel for the new file, carrying on from where you were (#841).

## 2026.12.15.2 {#v2026-12-15-2}

- **Changed:** going back from a game's page to Search, after looking or
  after playing, brings the keyboard back with what you typed, and leaves you
  on the game you opened. Before, the keyboard stayed away until you pressed
  Down.

## 2026.12.15 {#v2026-12-15}

- **Fixed:** a Windows Arcade game took a picture for its save every few
  seconds while you played, writing to the drive each time. It now takes
  one as you leave the game, as Lindbergh and Chihiro games do.

## 2026.12.14.2 {#v2026-12-14-2}

- **New:** games from arcade boards that run Linux, Raw Thrills' and a few
  other makers', play in the Arcade tile, as an experiment. Put each one in
  your TeknoParrot folder as a zip of its folder, the way Windows Arcade
  games go, but without running the Windows Arcade script on it. Gun games
  play with a Sinden light gun plugged in; leave by the pause menu, and what
  the game remembers is your save. A Unity game needs Unity's player added
  to its folder first. See [Linux arcade games](linux-arcade.md) (#840).
- **New:** Linux arcade games that need PhysX or FMOD, such as Terminator
  Salvation, Jurassic Park and Halo: Fireteam Raven, play once the library's
  owner adds `linux-arcade-files.tar` to the TeknoParrot platform's firmware
  in RomM, made with CabinetOS's script. Without it they say *Needs
  linux-arcade-files.tar on the server*. See
  [Linux arcade games](linux-arcade.md#setting-it-up-for-the-librarys-owner) (#840).
- **Changed:** Lindbergh games run on a newer Linux Loader, the one these
  games need. They should play as before (#840).
- **Fixed:** a Lindbergh or Linux arcade game that could not start went
  back to its page without a word. It now says *Couldn't start this game*,
  and one that closes later on its own says it closed unexpectedly (#840).
- **Fixed:** many Raw Thrills games closed a second after they started, or
  showed only a black screen. They ask for more of the computer's attention
  than a console gives a game, and now start at the normal level instead
  (#840).
- **Fixed:** the 64-bit Raw Thrills and ICE games said Not supported when
  their copy came from TeknoParrot. They are now known the way Linux Loader
  knows them (#840).
- **Fixed:** Linux arcade games that read the controls with code of their
  own, Halo: Fireteam Raven and the Unity games such as NERF Arcade, could
  not read the console's list of buttons and guns. The console now writes it
  the one way every part of Linux Loader reads (#840).
- **Fixed:** a light-gun game that closed within a second of starting could
  leave Sinden light guns doing nothing, in the menus and in every game,
  until each gun was unplugged, even after a restart. The console now lets
  Sinden's software finish starting before it stops it (#840).

## 2026.12.13 {#v2026-12-13}

- **Fixed:** in a Naomi or Atomiswave game played with a joystick, such as
  a shooter or a fighting game, the left stick did nothing and only the
  d-pad moved. The left stick moves too now. Games with analog controls,
  such as driving games, steer on the stick as before (#675).

## 2026.12.12.5 {#v2026-12-12-5}

- **Changed:** Settings, About, Credits names Vita3K, the PlayStation Vita's
  emulator, which was missing from the list. The licence texts the console
  carries now include every project it credits.

## 2026.12.12.4 {#v2026-12-12-4}

- **Fixed:** an Xbox Series controller connected over Bluetooth shows its
  battery in the top bar, and the low-battery notice warns when it runs low.
  This matters because the controller turns its own rumble off when its
  batteries get low. The same works for any Bluetooth controller that
  reports its battery the way the Xbox one does (#815).

## 2026.12.12.2 {#v2026-12-12-2}

- **Changed:** Windows Arcade games run on windowsarcadeloader's newest
  release and a newer Wine. It knows more games, some games that stopped on
  an error screen at start now play, and most games start sooner. The first
  Windows Arcade game you start after updating brings the console's Windows
  setup up to date first, once. The Windows files already in RomM stay good,
  so there is nothing to redo (#762).

## 2026.12.11 {#v2026-12-11}

- **New:** Philips CD-i games play, on RomM's `philips-cd-i` platform. Put
  `cdimono1.zip` in the platform's firmware and the games on your server as
  CHD, and scan. The D-pad moves the CD-i's pointer, and A and B are its two
  buttons. A game on two discs changes disc from the pause menu, and a
  Sinden gun plays the gun games, such as Mad Dog McCree. Saves sync, and
  save states work. More in [Philips CD-i](systems.md#philips-cd-i) (#821).

## 2026.12.10.2 {#v2026-12-10-2}

- **New:** OpenBOR games play, on RomM's `openbor` platform. Put each game
  on your server as a zip of its whole download, or as its one `.pak`, and
  scan. X attacks, A jumps and B does the special move; L2, R2, L3 and R3 do
  a character's special moves for you. Saves and high scores sync, and save
  states work. More in [OpenBOR](openbor.md) (#819).

## 2026.12.10 {#v2026-12-10}

- **Fixed:** on a console with a slow drive, an update could stop with
  "Couldn't update" / "Stalled" after it had downloaded, while it was being
  set up. The console then said "Up to date" while still on the old
  version. Setting up an update now gets the time it needs, and an update
  that was downloaded but never set up is offered again: pressing Update
  finishes it without downloading it again.

## 2026.12.09.2 {#v2026-12-09-2}

- **New:** pinball. Tables made for Visual Pinball X play on RomM's
  `pinball` platform: put each table on your server as its folder, with its
  one `.vpx` file, and scan. The flippers are L2 and R2 (or L1 and R1), A
  launches the ball, Select adds a coin and Start starts. Each person's high
  scores are kept in their save. The other buttons, what a table's folder
  can hold, and what to do about a quiet machine are in
  [Pinball](pinball.md) (#812).

## 2026.12.06.3 {#v2026-12-06-3}

- **Changed:** game covers on Home, in a system's games and in Search are
  sharp on a 4K television. Before, they were small pictures stretched to
  fit, and looked soft. The console keeps a copy of each game's cover made
  at the size it shows, and fetches the rest in the background while no
  game is on, so a fast scroll finds them ready. Covers use no more of the
  drive than before: at most 1 GB, the covers you saw most recently kept,
  and the rest fetched again when you scroll to them.
- **Changed:** a game with no cover shows its name on a tile in your
  colour theme, instead of a bright colour of its own. While a cover is on
  its way, its tile is the same colour, without the name.

## 2026.12.06.2 {#v2026-12-06-2}

- **New:** Switch, PlayStation 3 and Xbox 360 games play with their
  updates and DLC. Put them on your server in the game's folder, in an
  `update` folder and a `dlc` folder beside the game, and scan. The console
  uses the newest update made for the game and every DLC, whatever the
  files are named. Take one off the server and the console follows at the
  next Play; a PlayStation 3 game installs itself again from what is left.
  A file the console leaves out, and why, is in the diagnostic report. See
  [Game updates and DLC](game-updates-and-dlc.md).

## 2026.12.06 {#v2026-12-06}

- **Changed:** whoever starts a game is player 1 for it. Press Play, a save
  on a game's page or Resume on Home with any controller, and it trades
  numbers with player 1 for that game; nobody else moves, and the numbers go
  back when you leave the game. A guitar's start still puts the guitars
  first. Before, the controller turned on first stayed player 1, so a guitar
  turned on first left the pad that started the game unheard. Changing to
  another disc keeps the same player 1. In LinkUp, the controller you pick
  the game with is player one, and your friend plays with the controller
  they pressed Join with. Settings, Controllers no longer has **Make player
  N** for a controller; the light guns keep theirs. See
  [Controllers](controllers.md#players).

## 2026.12.05.3 {#v2026-12-05-3}

- **Fixed:** in four-player Saturn games, player 2 no longer also counts as
  a fifth player, so a game that lists who is plugged in no longer gives
  player 2 two characters. The console's Saturn adapter now sits in the
  second controller socket, and four controllers are exactly four players.
- **New:** four players on Genesis, in the games the console knows take
  Sega's Team Player or EA's 4 Way Play. Turn on a third and a fourth
  controller before you start the game. Any other Genesis game plays as
  before, with two, and more games are added as they are tried. See
  [Controllers](controllers.md#players).

## 2026.12.05.2 {#v2026-12-05-2}

- **Fixed:** in Settings, a setting you change with left and right no
  longer jumps sideways as its arrows come and go. Its value slides over
  as the arrows fade in, and slides back as they fade out.
- **Changed:** the button or row you move off now fades back instead of
  dropping its highlight at once: in the pause and Power menus, the menus
  that open over a screen, Downloads, the account list, LinkUp, the
  Library's Platforms and Collections, and a game's page. The top bar's
  highlight and Home's "Press A" prompt ease in and out too.
- **Changed:** the top bar marks the screen you are on more clearly when
  you switch screens with the shoulder buttons.
- **Fixed:** in Dark, the PIN pad's keys, the buttons of the pause menu and
  the small menus, and the rows of the account list and the achievements
  list show their boxes again, and the button you are on is lighter than
  the rest instead of darker.
- **Fixed:** scrolling a game's achievements, a row going out of the list
  slides under its top and bottom edges instead of showing over the count
  above it or in the margin below.
- **Changed:** the long lists in the menus that open over a screen (Wi-Fi
  networks, the dark hours, credits, removing an account, changing a disc),
  Downloads, and first-time setup's lists now glide a row as you move,
  like Settings and the Library, instead of jumping. First-time setup's
  list also stays where it is when you go down to its buttons.
- **Fixed:** first-time setup no longer stays on "Looking for networks…"
  forever on a console whose Wi-Fi takes longer than eight seconds to
  scan. It threw each scan's results away as it started the next.

## 2026.12.05 {#v2026-12-05}

- **New:** four players on PS1, PS2, Saturn, SNES and NES. Turn on a third
  and a fourth controller before you start the game, and the console plugs
  in that system's own 4-player adapter, so players 3 and 4 play in games
  made for more than two. With one or two controllers on, a guitar, a light
  gun or Remote Play, nothing changes. A player who joins during a game
  plays once the game is started again. See
  [Controllers](controllers.md#players).

## 2026.12.04.8 {#v2026-12-04-8}

- **Changed:** Dark is darker everywhere, not only behind the menus. The
  rows, pills, panels and platform tiles drawn over the background go down
  with it, while the words, the covers and the one you are on stay as
  clear as before.

## 2026.12.04.7 {#v2026-12-04-7}

- **Changed:** when games move in a system's grid or in Search's results,
  because a Wii Remote or a light gun came or went or because you typed
  another letter, they glide to their new places and their grey fades in
  or out, instead of jumping all at once. Every glide on the console is a
  little slower, so it reads as a move.
  ([#781](https://github.com/MMagTech/cabinetos/issues/781))
- **New:** sound themes. In Settings, **Sound**, the **Sounds** row keeps
  the clicks you know, or picks a theme: Cosmic, Marimba, Dreamy, Chiptune
  or Twinkle. A theme plays a little tune as you move around, one note per
  press, a different tune on each screen, and every other menu sound in
  the same voice. Press left or right on the row to hear each one. Each
  person signed in picks their own, like their colour.
  [Display and Sound](picture.md#sound)
- **Changed:** Settings' **Display and Sound** is now two: **Display**
  (picture, appearance, colour, screen off) and **Sound** (interface
  sounds, the new Sounds row, and the achievement sound). Your settings
  are as they were.
- **Changed:** in Settings, the highlight is as bright on a row as on a
  category, the category you are in stays clearly marked while you change
  its rows, and every move eases in and out, between the list and the
  rows, row to row and category to category, instead of jumping.

## 2026.12.04.6 {#v2026-12-04-6}

- **Changed:** a Wii game that needs a Wii Remote is greyed whenever no
  Remote is on, not only before the first one is paired, and lights up as
  soon as you turn one on. It says *Turn on a Wii Remote*, or *Needs a Wii
  Remote* when none is paired. A game started with the Remote off could not
  see it come on. Wii games you can play with a Classic Controller or a
  GameCube pad, like Mario Kart Wii, never grey.
  ([#781](https://github.com/MMagTech/cabinetos/issues/781))
- **Fixed:** Search said *Nothing matches* for a game its system shows
  greyed, such as a light-gun game with no gun plugged in. Search now finds
  it, greyed and saying why.
  ([#758](https://github.com/MMagTech/cabinetos/issues/758))
- **Fixed:** Wii Remotes connected but the console ignored them: no W1 in
  the top bar, no player light, and Wii games that need a Remote stayed
  dimmed. It started with the update that moved CabinetOS to Fedora 45.
- **Fixed:** a guitar did nothing in the song when another controller was
  on and player 1. A game started with a guitar now makes that guitar
  player 1, and a second guitar player 2, until the game ends. Started with
  any other controller, nothing changes.
  ([#782](https://github.com/MMagTech/cabinetos/issues/782))
- **Changed:** a downloaded game is now marked by a small cyan tab in its
  cover's top-right corner instead of a dot, and it no longer looks smaller
  on the game you are on.
- **Changed:** leaving a system's or a collection's games with L1, R1 or the
  top bar no longer loses your place: the Library opens them again, on the
  same game, when you come back. **B** out of them, or a change of account,
  starts the Library at its list as before.

## 2026.12.04.4 {#v2026-12-04-4}

- **Changed:** Switch and Xbox games run on newer builds of their
  emulators' support files and graphics driver. The emulators themselves
  are the same versions, and saves carry over. The first time you play each
  Switch or Xbox game after this update, it may stutter for a moment while
  its shaders are prepared again.
  ([#778](https://github.com/MMagTech/cabinetos/issues/778))

## 2026.12.04.2 {#v2026-12-04-2}

- **Fixed:** a system update could fail with "Invalid argument" while
  writing, when the update moved CabinetOS to a newer Fedora.
  ([#785](https://github.com/MMagTech/cabinetos/pull/785))
- **Changed:** the system CabinetOS is built on moves to Bazzite
  45.20261125, on Fedora 45, with Linux 7.3.5. The new kernel has fixes for
  Radeon graphics, Wi-Fi, Bluetooth, controllers and sound, and the firmware
  and the parts that start the console and play the sound are newer
  versions. The emulators CabinetOS builds itself are built again for it.
  ([#784](https://github.com/MMagTech/cabinetos/pull/784))

## 2026.11.30.2 {#v2026-11-30-2}

- **New:** Sinden light guns. Plug in one or two and play the light-gun
  games of the arcade boards and of the home consoles that had guns: NES,
  Master System, Genesis, Sega CD, SNES, Saturn, Dreamcast, 3DO,
  PlayStation, PlayStation 2 and PlayStation 3. Settings, Controllers,
  **Light guns** has calibration and recoil. Everything else, button by
  button and console by console: [Sinden light guns](light-guns.md).
  ([#575](https://github.com/MMagTech/cabinetos/issues/575))
- **Fixed:** once played games filled the console's storage, a save or a
  save state could fail to write and a system update said *Not enough
  space*. Games you only played are now cleared to keep room for saves,
  states and updates, and a system update clears them before it downloads.
  ([#766](https://github.com/MMagTech/cabinetos/issues/766))
- **Fixed:** on full storage, a game kept as a zip inside a folder, or an
  original Xbox game kept as a full disc dump, said *Couldn't open this
  game's file* at every try. It now clears room for what it unpacks to, and
  says *Not enough space* only when there is none.
  ([#767](https://github.com/MMagTech/cabinetos/issues/767),
  [#768](https://github.com/MMagTech/cabinetos/issues/768))
- **Fixed:** Download now counts what a zipped game unpacks to, not only its
  zip, so it goes to a drive with room for all of it and keeps room for your
  saves. ([#769](https://github.com/MMagTech/cabinetos/issues/769))
- **Changed:** in a system's or a collection's games, Right on the last game
  of a row goes on to the first game of the next row, and Left on the first
  goes back to the last of the row above. Holding the D-pad still stops at
  the end of a row, so a held press never runs through the whole list.
  ([#765](https://github.com/MMagTech/cabinetos/issues/765))
- **Fixed:** Windows Arcade games now start on a console that had never
  played one. The first start sets Windows up on the console, and that
  setup failed every time, so no Windows game would start.
  ([#772](https://github.com/MMagTech/cabinetos/issues/772))
- **Fixed:** Download no longer refuses a game for an extra games drive that
  has room for it. Only the console's own storage keeps room for system
  updates.
- **Changed:** the console keeps 8 GB free for system updates, up from 5 GB,
  since updates have grown.

## 2026.11.30 {#v2026-11-30}

- **Changed:** a controller that switches off in a game pauses it only if
  it was used in that game. One lying unused that goes to sleep, or that
  somebody switches off with its Home button, no longer pauses a game
  somebody else is playing.
- **Changed:** in Settings, a row that appears or goes while you look now
  fades in or out, and the rows below it slide to make room or close up,
  instead of popping: **Dark hours** when you set **Appearance** to
  Scheduled, or **Shortcuts use** when you switch **In-game shortcuts**. The
  panels opened from Settings do the same when a controller, a light gun or a
  Wi-Fi network comes or goes.
- **Fixed:** with the CRT aperture look, a game drawn larger than the TV
  shows it went black: Dreamcast, Naomi and Atomiswave games at Picture
  **Quality** on a 1080p TV, and vertical Naomi games at **Quality** on a 4K
  TV. They show now. Over those games the other CRT looks change very
  slightly too.
- **Fixed:** a second player's controller now works in 3DO games, such as
  Samurai Shodown and Way of the Warrior.

## 2026.11.28 {#v2026-11-28}

- **New:** Windows Arcade, games from arcade boards that run Windows, played
  in windowsarcadeloader. It is very experimental: some games will not
  start, and some will start and not play right. Your library's owner sets
  it up first: they run CabinetOS's script on their computer once to make
  the Windows files and put them in RomM, then once for each game, and put
  the games under RomM's TeknoParrot platform. The first game you start sets up
  Windows on the console, which takes a few minutes. Select puts in a coin,
  Start starts, and holding **R3** opens a game's operator settings where it
  has them. On a pad a game's buttons are on **A**, **B**, **X** and **Y** as
  in the other arcade games, unless the game has a pad layout of its own. See [Windows Arcade](windows-arcade.md).
  ([#762](https://github.com/MMagTech/cabinetos/issues/762))
- **Fixed:** on a console whose drive was full of games, a system's first
  start could say its BIOS or firmware was not on the server when it was.
  The console now makes room for those files as it does for a game, and
  says *Not enough space* only when there is none.
- **Fixed:** a Lindbergh game could run out of room while it unpacked on a
  full drive, and say *Couldn't open this game's file* at every try. The
  console now asks for all the room a game unpacks to, clears a half-unpacked
  game before the next try, and says *Not enough space* when that is the
  reason, on every system.
- **Fixed:** a Lindbergh game kept as one large zip that RomM could not read
  inside stayed *Not supported* after RomM had read it. It is asked about
  again by itself.

## 2026.11.26.4 {#v2026-11-26-4}

- **New:** Sega Lindbergh arcade games, as an experiment: Hummer, Initial D,
  Virtua Fighter 5, OutRun 2 SP and more. See [Linux arcade games](linux-arcade.md).
  ([#620](https://github.com/MMagTech/cabinetos/issues/620))

## 2026.11.26.3 {#v2026-11-26-3}

- **New:** Sega Chihiro arcade games play: OutRun 2, Crazy Taxi High Roller
  and more. Put each game, converted to one `.bin` file, in your Chihiro
  folder, and `chihiro.zip` and `seganetw.zip` in its bios folder. The gun
  games wait for light guns. Steer with the left stick or the d-pad, the
  right trigger accelerates and the left brakes, the shoulders change gear,
  Select puts in a coin and **Y** puts in a card. See
  [Arcade](arcade.md#chihiro).
  ([#619](https://github.com/MMagTech/cabinetos/issues/619))

## 2026.11.26.2 {#v2026-11-26-2}

- **Fixed:** Naomi, Naomi 2 and Atomiswave games said they had no
  achievements and earned none, though RetroAchievements has sets for many of
  them. They show and earn them now. Your server has to give each game its
  achievement hash: RomM 5.5.0-beta.1 gives none to a game it files as Naomi,
  Naomi 2, Naomi GD-ROM or Atomiswave rather than Arcade, or to one with a
  CHD. RomM's next release fixes both; then run Recalculate hashes on those
  folders. ([Achievements](achievements.md),
  [#740](https://github.com/MMagTech/cabinetos/issues/740))

## 2026.11.26 {#v2026-11-26}

- **Fixed:** the diagnostic report now hides a PlayStation 3 game's licence
  key. ([Reporting a problem](troubleshooting.md#reporting-a-problem),
  [#750](https://github.com/MMagTech/cabinetos/issues/750))

## 2026.11.25.3 {#v2026-11-25-3}

- **Fixed:** a PlayStation 3 game that comes as a trial with a small unlock
  key played as the trial, even with the key and its licence on your server.
  It is now the full game. One already on your console fetches its key the
  next time you start it, and nothing else downloads again. Keep the key, the
  game's `.pkg` and the `.rap` together in the game's folder.
  ([Systems](systems.md), [#748](https://github.com/MMagTech/cabinetos/issues/748))
- **Fixed:** PlayStation 3, PlayStation Vita and original Xbox games also
  downloaded the updates and DLC kept in a game's `update` and `dlc` folders
  on your server, and a PlayStation 3 game installed them. A disc game could
  stop starting. They now download only the game itself, as on every other
  system, until updates and DLC are supported. A PlayStation 3 game you
  already have keeps an update it installed.
  ([#749](https://github.com/MMagTech/cabinetos/issues/749))

## 2026.11.25.2 {#v2026-11-25-2}

- **New:** arcade high scores go to your server with the game's save, so your
  other CabinetOS consoles, or this one after a reinstall, have them. So does
  everything else the game's board remembers. It covers every arcade game:
  FinalBurn Neo, MAME 2003-Plus and MAME 0.289, Naomi, Naomi 2, Naomi GD-ROM
  and Atomiswave (Model 2 and Model 3 games already did this). There is nothing
  to turn on: leave a game and its scores go up, start it and they are there.
  Scores already on a console go up the next time that game changes them. If
  two consoles each hold their own scores for a game, the first to send its
  scores wins, and the other keeps its old ones aside on its drive. What stays
  on a console: settings made in MAME's own menu, and what a MAME game writes
  to its hard disk. Update all your consoles. ([Arcade](arcade.md),
  [#353](https://github.com/MMagTech/cabinetos/issues/353))

## 2026.11.25 {#v2026-11-25}

- **Fixed:** arcade games FinalBurn Neo plays (CPS1, CPS2 and most other
  boards) forgot their high scores when you left the game, unless the board
  kept them itself, as Neo Geo boards do. They are now kept on this console,
  each person's own, for every game FinalBurn Neo has in its own list of
  high scores: nearly all of CPS1 and CPS2, half of CPS3, and most others.
  ([Arcade](arcade.md), [#608](https://github.com/MMagTech/cabinetos/issues/608))
- **Fixed:** a save state of a CPS3 game loaded at another start came back
  with a scrambled picture. A state made from now on loads as it was saved.
  A CPS3 state made before this update cannot be used any more: the console
  says *Couldn't load that state*.
  ([#608](https://github.com/MMagTech/cabinetos/issues/608))

## 2026.11.24.4 {#v2026-11-24-4}

- **Fixed:** taking a screenshot or saving a state stopped the game and cut its
  sound for a moment, on every system: up to a second at Quality, less at
  Performance. The game now plays on while the picture is made, and *State
  saved* or *Screenshot saved* appears once it is on the drive. Saving a state
  on 3DS still stops the game for about half a second, the time its emulator
  takes to make one. ([Screenshots](screenshots.md),
  [Save states](saves.md#save-states),
  [#726](https://github.com/MMagTech/cabinetos/issues/726))

## 2026.11.24.3 {#v2026-11-24-3}

- **Fixed:** vertical arcade games were drawn in the wrong shape on boards
  whose pixels are not square: too thin on PGM and CPS-2, too wide on most
  boards of the 1980s. They now have the shape of the arcade cabinet's screen.
  ([#725](https://github.com/MMagTech/cabinetos/issues/725))
- **Fixed:** the pictures sent to RomM (screenshots, and the pictures of save
  states and saves) were stretched or squeezed on most systems, Nintendo 64's
  most of all. They now have the shape the game has on the TV, in RomM and
  under *Continue from*. Pictures already in RomM stay as they are.
  ([Screenshots](screenshots.md),
  [#725](https://github.com/MMagTech/cabinetos/issues/725))

## 2026.11.24.2 {#v2026-11-24-2}

- **Fixed:** an original Xbox game's saves went back onto its drive with the
  wrong time: 16 hours early after 4 pm, 32 minutes early in the second half
  of any hour, and in your time zone, where the Xbox's own clock is in UTC. A
  game that lists its saves by time could put an older one first. The times
  are now right, and in UTC, like those of the saves the game makes itself.
  ([#728](https://github.com/MMagTech/cabinetos/issues/728))

## 2026.11.24 {#v2026-11-24}

- **Fixed:** what changed in RomM showed on Home and the Library only after a
  restart. A game played in RomM's web player or another app now moves to the
  front of Recent by itself. So do favorites and collections that were made,
  renamed, shared or deleted, new, renamed and removed systems and their
  number of games, and a game's new name, cover or manual; and anything
  deleted, hidden from you or taken off *Continue Playing* goes. The console
  asks RomM as you come to Home or the Library or press anything there, at most
  once a minute, and never while nobody is there.
  ([Changes made in RomM](library.md#changes-made-in-romm),
  [#730](https://github.com/MMagTech/cabinetos/issues/730))
- **Fixed:** a downloaded game first listed by a system's list or Search had no
  cyan dot there until a restart.

## 2026.11.23.3 {#v2026-11-23-3}

- **Fixed:** your RomM server kept every sign-in your console ever had, so an
  old one went on working after you paired again, removed someone or signed
  out. The console now cancels it on RomM: the old one when you pair again, a
  removed person's, and everyone's when you sign out. You do not have to pair
  again. A sign-in from before this update is never cancelled by the console;
  it stays under *Client API Tokens* in RomM's settings until you delete it
  there. ([#545](https://github.com/MMagTech/cabinetos/issues/545))

## 2026.11.23 {#v2026-11-23}

- **Fixed:** leaving a Switch game, most often a busy one such as Mario
  Kart 8 Deluxe or Xenoblade Chronicles X, could keep its last picture on
  the TV for 10 seconds, and up to two minutes more on a slower drive,
  before Home came back. Eden, the Switch emulator, sometimes crashes as it
  closes; the console now goes straight back to Home when it does. Your
  save was never affected. Now and then Eden still stalls instead, and
  that 10-second wait stays until Eden's next release fixes it.

## 2026.11.22.4 {#v2026-11-22-4}

- **Fixed:** a Game Boy Advance save from RomM's web player, another app or
  RomM's website was not used unless the game keeps a 128 KB save, and the
  game started from the console's own save with *Couldn't use the newest
  save*. Most Mega Drive, Master System and Game Gear saves from other apps
  met the same. A save from the same emulator now carries on.
  ([Saves from other apps](saves.md#saves-from-other-apps))
- **Fixed:** leaving a Game Boy Advance game before it loaded its save sent
  the same save to RomM again, as a new save in the game's history.

## 2026.11.22.3 {#v2026-11-22-3}

- **New:** Guitar Hero and Rock Band guitars play PlayStation 2 and
  PlayStation 3 games as guitars: frets, strum, whammy, star power and tilt,
  over Bluetooth, a cable or the guitar's receiver. Turn the guitar on, then
  start the game; tilt the neck or press View for star power, and tap Home
  for the pause menu. PlayStation 3 games see a Rock Band guitar, except
  Guitar Hero III and Aerosmith, which see a Guitar Hero guitar. Controllers
  lists it as Guitar. A CRKD Les Paul goes on the PC slider position and mode
  dial 8. ([Guitars](controllers.md#guitars),
  [#727](https://github.com/MMagTech/cabinetos/pull/727))

## 2026.11.22.2 {#v2026-11-22-2}

- **New:** your saves follow you between devices and apps. A game now starts
  from your newest save on your RomM server, wherever you made it: this
  console, another CabinetOS console, RomM's web player or an app such as
  Argosy, and says *Continuing from another device* when it came from
  somewhere else. A save the console's emulator can't use stays on RomM, and
  the game starts from the console's own with *Couldn't use the newest save*.
  Your saves from the console carry on in those apps the same way. Your saves
  already on RomM come along by themselves, the first time you start each
  game. This needs RomM 5.5 or newer: System update waits until your server
  has it. ([Saves](saves.md),
  [#346](https://github.com/MMagTech/cabinetos/issues/346))
- **Fixed:** a Switch game's save that every profile on the console shares,
  such as Animal Crossing's island, never reached your RomM server, so
  another console, or this one after a reinstall, started without it. It now
  goes up and comes back with the rest of the game's save.
  ([Saves](saves.md))
- **Fixed:** a console that had been offline, or away on a trip, put its
  older save over newer progress made on another device. Now the save made
  later wins, and the other stays on RomM, where **Restore as current** on
  RomM's website brings it back.
  ([The same game on two devices](saves.md#the-same-game-on-two-devices),
  [#261](https://github.com/MMagTech/cabinetos/issues/261))
- **Changed:** a save state goes to RomM with the game's save when you leave
  the game, and Save state says *State saved*. A game offers your three
  newest states from any of your CabinetOS consoles, and the console no
  longer deletes older states on RomM: RomM keeps them in the game's save
  history. ([Save states](saves.md#save-states))
- **Fixed:** after a crash or a power cut in a DS, Dreamcast, PS2, PSP, 3DS,
  GameCube or Wii game, the next start put RomM's older save over the one the
  game had just made. It is kept and sent now.
- **Improved:** on RomM's website, a save from the console shows a picture of
  the game from the moment it saved.
- **New:** a Game Boy game with a clock, such as Pokémon Gold or Silver,
  keeps its clock with its save, on this console, your other consoles and
  other apps. A Saturn game saved to its backup cartridge takes the cartridge
  with it. ([Saves](saves.md),
  [#353](https://github.com/MMagTech/cabinetos/issues/353))
- **Improved:** the diagnostic report says, for each game you played, which
  save the console is on and what it still has to send to your server, so a
  problem with a save can be found from the report.
  ([Reporting a problem](troubleshooting.md#reporting-a-problem))

## 2026.11.18 {#v2026-11-18}

- **New:** an update that needs a newer RomM than your server runs says so
  in Settings, **System**, **System update**, and Download waits until the
  server is updated. Until then the console keeps playing as it is.
  ([Updates](updates.md#update-the-console))

## 2026.11.16 {#v2026-11-16}

- **New:** Game events. The console can tell an app in your home, such as
  n8n or Home Assistant, when a game starts, pauses, ends, or unlocks an
  achievement, so the app can dim the lights or post to your Discord. Set it
  in Settings, **System**, **Game events**. It is off until you type an
  address, and it only ever sends to that address while it is on your own
  network. [Game events](game-events.md) has every message and ready-made n8n
  workflows to start from: Discord, Telegram, and Philips Hue lights that take
  their colours from the game's cover.
  ([#716](https://github.com/MMagTech/cabinetos/issues/716))

## 2026.11.15 {#v2026-11-15}

- **New:** reach your RomM server away from home through Tailscale. Sign the
  console in to Tailscale in Settings, **Network**, then change the RomM
  server's address to RomM's Tailscale address. Your games and saves stay.
  ([How](network.md#reaching-romm-away-from-home))
- **Changed:** Tailscale moved from Streaming to Settings, **Network**, with
  its own switch: turning Remote Play off no longer turns Tailscale off. If
  you had Tailscale on while Remote Play was off, it stays off after this
  update, as it showed; your sign-in is kept, so **Connect** brings it back.
  **Disconnect** now asks for the PIN when one is set.
  ([Tailscale](network.md#tailscale))

## 2026.11.14.3 {#v2026-11-14-3}

- **Improved:** three more controllers are in the console's controller list:
  a PDP Xbox One controller, the Razer Wolverine V2 Xbox and the Unico MVS
  Mini Pad. ([Which controllers work](controllers.md#which-controllers-work))

## 2026.11.14.2 {#v2026-11-14-2}

- **Fixed:** if the power went off in the few minutes after a game finished
  downloading, unpacking or installing, that game could fail to start every
  time until you removed its download, most often on a USB drive formatted
  on another computer. The console now notices at the game's next start and
  downloads, unpacks or installs it again. Games start as quickly as
  before.
  ([#559](https://github.com/MMagTech/cabinetos/issues/559))

## 2026.11.13.3 {#v2026-11-13-3}

- **Fixed:** in LinkUp, when your friend's console went away during a game
  without ending the session (a power cut, a crash, its network gone), your
  console said *Reconnecting to Alex* without end, and every 15 seconds said
  *Alex is back* for a moment. It now waits a minute, then says *Alex left*,
  and your game carries on. ([LinkUp](linkup.md#while-you-play))
- **Fixed:** in LinkUp, when you joined a friend's game and the connection
  dropped and came back, your console showed the game's picture standing
  still instead of *Waiting for Alex*, until Alex pressed **A** to resume. It
  now says *Waiting for Alex* until the game is back.
  ([LinkUp](linkup.md#while-you-play))

## 2026.11.13.2 {#v2026-11-13-2}

- **New:** in LinkUp, **Status** follows you onto every console you sign in
  on as the same account: choose Offline on one and the others turn Offline
  too, and choosing Online on any brings them all back. If you chose Offline
  before this update, choose it once more. This needs the newest version of
  the LinkUp server; with an older one, Status stays each console's own. ([#690](https://github.com/MMagTech/cabinetos/issues/690),
  [LinkUp](linkup.md#play))
- **New:** a console taken off its LinkUp server, after the owner changed your
  code or removed you, comes back with the code alone: press **A** on
  *Removed from the LinkUp server*, or Settings, **Streaming**, **Server**,
  **Enter a code**, and type it. Until now that took leaving the server and
  adding it again. ([LinkUp](linkup.md#if-it-wont-connect))
- **Fixed:** in LinkUp, *Removed from the LinkUp server* faded out and back
  in every 25 seconds while it waited for a code. It now stays still until
  the code is typed, and the console stays on the server afterwards.
  ([LinkUp](linkup.md#if-it-wont-connect))

## 2026.11.12.3 {#v2026-11-12-3}

- **Fixed:** in LinkUp, when the game was paused for both of you and either
  of you pressed **A** to resume, the console hosting the game showed its own
  pause menu (Resume, Save State, Load State) for a moment before the game
  came back. The LinkUp message now fades straight back to the game.
  ([LinkUp](linkup.md#while-you-play))

## 2026.11.12 {#v2026-11-12}

- **Fixed:** in LinkUp, if someone woke the TV during *Still playing?* without
  pressing **A**, or the game was left paused under a menu, the session never
  ended by itself. It now ends 25 minutes after the last press, whatever is on
  the screen. ([LinkUp](linkup.md#while-you-play))

## 2026.11.11.3 {#v2026-11-11-3}

- **New:** in LinkUp, your friend's controller tilts and turns in Switch and
  PlayStation 3 games made for it, as it would on their own console: steering,
  aiming or balancing where a game asks. Both consoles need this update. In
  Wii U and PS Vita games only player 1's controller tilts, and that is yours.
  ([#669](https://github.com/MMagTech/cabinetos/issues/669),
  [Motion](controllers.md#motion))
- **Fixed:** in LinkUp, a game never paused by itself when neither of you
  pressed anything, and the session never ended. It now pauses after 10
  minutes with no press and ends 15 minutes later, as it was meant to.
  ([LinkUp](linkup.md#while-you-play))

## 2026.11.11.2 {#v2026-11-11-2}

- **New:** tilting and turning the controller in Switch, Wii U and PS Vita
  games made for it, with a controller that has motion sensors (PS4, PS5 and
  Switch controllers). Tilt or turn it where a game asks you to move the
  controller, such as aiming, steering or looking around. In Switch games
  each player's own controller moves their part of the game; in Wii U games
  player 1's controller is the GamePad; in PS Vita games player 1's
  controller is the Vita. A controller without motion sensors plays them as
  before.
  ([#669](https://github.com/MMagTech/cabinetos/issues/669),
  [Motion](controllers.md#motion))

## 2026.11.11 {#v2026-11-11}

- **Fixed:** in LinkUp, the soft glow in the bars beside the game reached
  your friend's TV in blocky steps. Their console now draws the glow itself,
  as smooth as on yours.
  ([#692](https://github.com/MMagTech/cabinetos/issues/692))

## 2026.11.10.3 {#v2026-11-10-3}

- **New:** tilting and turning the controller in PlayStation 3 games made for
  it, with a controller that has motion sensors (PS4, PS5 and Switch
  controllers). Every player's own controller moves their part of the game:
  tilt or turn it where a game asks you to move the controller, such as
  steering, balancing or aiming. A controller without motion sensors plays
  them as before.
  ([#683](https://github.com/MMagTech/cabinetos/issues/683),
  [Motion](controllers.md#motion))

## 2026.11.10.2 {#v2026-11-10-2}

- **Changed:** Switch and original Xbox games run on exactly the same
  graphics driver and libraries on every console, the ones they are tested
  with. If your console had a different build of the driver, each of these
  games builds its shaders again the first time you play it after this
  update, so its first minutes may stutter.

## 2026.11.10 {#v2026-11-10}

- **New:** tilting and turning in the Game Boy Advance and 3DS games made for
  it, with a controller that has motion sensors (PS4, PS5 and Switch
  controllers). Player 1's controller is the one these games read: tilt or
  turn it as the game asks. Game Boy Advance cartridges with a tilt or gyro
  sensor turn with it, and 3DS games use it wherever a 3DS was moved, such as
  aiming. A controller without motion sensors plays them as before.
  ([#670](https://github.com/MMagTech/cabinetos/issues/670),
  [Motion](controllers.md#motion))

## 2026.11.09.5 {#v2026-11-09-5}

- **Fixed:** in Settings, **Wi-Fi**, a network the console had saved twice
  could not be forgotten: **Forget** said "Couldn't forget" and kept it, and
  **Change password** joined with the new password but left the old copies
  saved. Both now remove every saved copy of the network.
  ([#642](https://github.com/MMagTech/cabinetos/issues/642))

## 2026.11.09.4 {#v2026-11-09-4}

- **Improved:** the on-screen keyboard is quicker for long entries such as a
  server address, a code or a Wi-Fi password. Holding a direction now keeps
  moving, slowly at first and then faster, as everywhere else on the console,
  and holding **X** keeps deleting, on the PIN pad too.
  **Y** (or the Shift key) pressed once capitalises the next letter; pressed
  twice it keeps capitals on, shown underlined, until you press it again. And
  a typo no longer means deleting back to it: press Up from the numbers to
  move into the field, Left and Right to move the cursor, then type or press
  **X** there, and Down to go back to the keys. In Search, Up from the field
  goes on to the results, and holding Left or Right there keeps moving
  along the covers, which it did only after **Start**.
  ([#668](https://github.com/MMagTech/cabinetos/issues/668),
  [the on-screen keyboard](navigation.md#the-on-screen-keyboard))

## 2026.11.09.3 {#v2026-11-09-3}

- **New:** LinkUp, a game with a friend on their console, from their house. It needs a small server that
  you or a friend runs, at home or on a rented machine; whoever runs it follows the guide in
  [the server's repository](https://github.com/MMagTech/cabinet-linkup), then sends you an address and a
  code. With those in hand: Settings, **Streaming**, turn LinkUp on, press **Server** and type them in.
  LinkUp joins the top bar. Press an Online friend, then a game, and they get an invite; the game starts
  for both of you when they join, and they play as player two. Only you need the game. It is off until
  you turn it on, and off means nothing runs. [How it works](linkup.md).
  ([#654](https://github.com/MMagTech/cabinetos/issues/654))

- **Fixed:** on Wi-Fi, a game streamed from the console, to a friend with
  LinkUp or to a phone with Remote Play, could stutter for several seconds
  every five minutes in most homes, while the console looked for other Wi-Fi
  networks. It now looks only when its signal gets weak, and keeps its Wi-Fi
  awake while connected, so a friend's sound arrives on time.
  ([#666](https://github.com/MMagTech/cabinetos/pull/666))

## 2026.11.07.2 {#v2026-11-07-2}

- **Fixed:** PlayStation 3 games made with Unreal Engine 3 drew red speckle
  over the whole picture as soon as play started, while their menus and
  cutscenes looked right, and some kept red in the shadows at the Balanced
  and Quality picture levels. They draw right now, at every level.
  ([#664](https://github.com/MMagTech/cabinetos/pull/664))

- **Improved:** PlayStation 3 games now start with the settings the RPCS3
  team keeps for each game, the same ones RPCS3 uses on a computer, so a
  game that needs a particular setting to draw or run right gets it without
  anyone choosing it. A game the team has no entry for plays as before.
  ([#665](https://github.com/MMagTech/cabinetos/pull/665))

## 2026.11.07 {#v2026-11-07}

- **New:** a download you no longer want can be stopped. Until now it ran to
  the end, and no other game would download until it did. On the game's page,
  press the bar that is filling, then **Stop**; **Continue** or **B** leaves
  it running. What had arrived is cleared, and Play or Download starts it
  again from the beginning.
  ([#663](https://github.com/MMagTech/cabinetos/pull/663))

## 2026.11.06 {#v2026-11-06}

- **Fixed:** on a PC with two graphics chips, such as a gaming laptop or a
  desktop with a card in it and the monitor on the motherboard's port, the
  games that draw with the graphics chip (GameCube, Wii, Nintendo 64,
  Dreamcast, PSP and the rest) drew on the chip the screen was not on, which
  could take the whole console down. They now draw on the chip the screen is
  plugged into. A PC with one graphics chip, which is every machine CabinetOS
  is tested on, is unchanged.
  ([#659](https://github.com/MMagTech/cabinetos/issues/659))

## 2026.11.05.2 {#v2026-11-05-2}

- **Fixed:** on some PCs there was no sound at all, no menu sounds and no game
  sound, on a TV that plays sound perfectly well, because the sound went to a
  jack on the PC with nothing plugged into it. The sound now plays on the TV
  the picture is on. When the TV is off or asleep there is no sound, never a
  speaker in the PC. A PC whose screen has no sound of its own plays from its
  own speaker or jack.
  ([#655](https://github.com/MMagTech/cabinetos/issues/655))

## 2026.11.03.6 {#v2026-11-03-6}

- **Fixed:** while a PlayStation 3 or Vita game was installing, its emulator
  could reach the internet, which no emulator is meant to. It now has no
  network during an install, as when a game plays. Games install and play as
  before.
  ([#650](https://github.com/MMagTech/cabinetos/pull/650))

## 2026.11.02.4 {#v2026-11-02-4}

- **New:** Model 2 and Model 3 arcade games with buttons, such as the
  fighting games, now have **Controls** in their pause menu, as other
  arcade games do. Highlight one of the game's buttons, press **A**, then
  press the button you want it on; if another of the game's buttons was
  there, the two swap. In these games a change works from the game's next
  start: choose Exit to Home and start it again. Driving and gun games have
  no buttons to move, so no Controls. See
  [Controls](pause-menu.md#controls).
  ([#617](https://github.com/MMagTech/cabinetos/issues/617))

## 2026.11.02.3 {#v2026-11-02-3}

- **Fixed:** pressing Start on an empty Wi-Fi password tried to join with
  no password, waited about 12 seconds, said *Wrong password* again and
  saved the network a second time. Now nothing happens but a bump, and the
  keyboard stays as it was. Messages in a field, such as *Wrong password*,
  are now grey, so they no longer look like something you typed, and a
  server address with no RomM at it now says *Can't connect*.
  ([#640](https://github.com/MMagTech/cabinetos/pull/640))

## 2026.11.02.2 {#v2026-11-02-2}

- **Fixed:** a game you deleted in RomM, or one that got a new entry when
  RomM scanned its folder again, stayed on the console's drive. Now the
  console removes it at the next start with your server there, a played
  game and a downloaded one alike, so the room comes back, and its pictures
  are no longer downloaded again at every start. Its saves, states and
  screenshots on the console go with it: RomM deletes its own copies of
  them along with the game, so they could never be sent anywhere. A game
  that somebody else signed in on the console can still see in RomM stays.
  ([#625](https://github.com/MMagTech/cabinetos/issues/625))
- **Fixed:** for the few seconds the console took to join a Wi-Fi network
  with a password you typed, any other program running on it, such as a
  game, could read that password. It now goes straight to the console's
  network service, which no other program can read. Joining works as
  before. ([#637](https://github.com/MMagTech/cabinetos/pull/637))

## 2026.11.01.5 {#v2026-11-01-5}

- **Changed:** the system CabinetOS is built on moves to Bazzite
  44.20261026, with Linux 7.2.11. The new kernel has fixes for Radeon
  graphics, Wi-Fi, Bluetooth, controllers and sound, and the firmware and
  the parts that draw the picture, play the sound, update the console and
  run Remote Play away from home are newer versions.
  ([#627](https://github.com/MMagTech/cabinetos/pull/627))

## 2026.11.01.4 {#v2026-11-01-4}

- **Fixed:** a Model 3 game set up as the second of two linked cabinets
  waited forever for the other at its network check (*Mode: Slave, checking
  network*) and never started. It now plays on its own.
  ([#635](https://github.com/MMagTech/cabinetos/pull/635))

## 2026.11.01.3 {#v2026-11-01-3}

- **Fixed:** characters in Xbox 360 games made with Unreal Engine 3 no
  longer show black patches. Xbox 360's emulator, Xenia Edge, is
  updated for it; as with any emulator update, an Xbox 360 save made before
  this update may not load. ([#632](https://github.com/MMagTech/cabinetos/pull/632))

## 2026.11.01.2 {#v2026-11-01-2}

- **Fixed:** an arcade game made for MAME could stop on FinalBurn Neo's
  *romset is missing files* screen. PGM games did. The console now checks
  for every file an emulator needs, its BIOS and shared chips included,
  before choosing it, so such a game plays in the next emulator its zip
  fits, usually MAME. No game that played before moves to another emulator,
  and your zips stay as they are. ([#631](https://github.com/MMagTech/cabinetos/pull/631))

## 2026.11.01 {#v2026-11-01}

- **Fixed:** a password typed on the console's on-screen keyboard, such as
  a Wi-Fi or RetroAchievements password, was written into the console's log
  when you finished typing with Start or Enter, and a diagnostic report made
  soon after carried it. The keyboard no longer writes what you type, and a
  report made after this update leaves out any such line from before it. It
  also hides the File access password and Tailscale's sign-in link now. If
  you shared a report before this update, change any password you had typed
  on the console shortly before making it.
- **Changed:** the diagnostic report says more about the newer systems: the
  Switch, Wii U and PS3 emulators' own logs, everything the console noted
  during each game you played, which firmware files are on the console (by
  name and size only), which Switch and Xbox emulator versions are
  installed, and the buttons you moved in an arcade game's **Controls**. A
  profile name an emulator shortens, such as an Xbox 360 gamertag, is now
  hidden like the name itself.

## 2026.10.30.2 {#v2026-10-30-2}

- **New:** every arcade folder in RomM is now one Library tile, **Arcade**,
  in title order, with greyed games last. As you move through it, the line
  beside the heading names each game's folder, such as
  *Metal Slug · NeoGeoMVS*. Everywhere else (Search, collections, Home and a
  game's page) an arcade game's system is *Arcade*. Your folders in RomM stay
  as they are; for one board on its own, make a RomM collection. See
  [Arcade](arcade.md). ([#615](https://github.com/MMagTech/cabinetos/pull/615))
- **Changed:** the console says *the server*, not *your server*, since it may
  be someone else's: *No Sega Saturn BIOS on the server*, *Waiting for the
  server*. A missing arcade BIOS names its folder: *No Naomi BIOS on the
  server*.

## 2026.10.30 {#v2026-10-30}

- **New:** Sega Model 3 games now play, in Supermodel. Games whose cabinets
  had force feedback rumble, as Model 2's driving games do. Keep them as
  zip. A game set up as a linked second cabinet does not play yet: it stops
  at its network check. See
  [Arcade](arcade.md) for how to set out arcade folders.
  ([#616](https://github.com/MMagTech/cabinetos/pull/616))

## 2026.10.29.7 {#v2026-10-29-7}

- **New:** Sega Model 2 games now play, in sm2-emu. See [Arcade](arcade.md)
  for how to set out arcade folders. Model 2 games that played in MAME 0.289
  until now move to sm2-emu: their high scores and settings from MAME do
  not carry over, and their save states can no longer be loaded, since
  sm2-emu has none.
  ([#613](https://github.com/MMagTech/cabinetos/pull/613))
- **Fixed:** in a Switch, PS3, Xbox, Xbox 360, Wii U, PS Vita or Model 2
  game, a button pressed just as the pause menu faded away after Resume
  could start the game a second time behind the one being played, and what
  was played in the first was never saved. Presses now go to the game.

## 2026.10.29.6 {#v2026-10-29-6}

- **Changed:** arcade folders keep working after RomM's next update, which
  gives MAME, FinalBurn Neo, Naomi and Atomiswave folders labels of their
  own. A Gaelco folder now gets a tile. CPS and Neo Geo games now start on
  the CRT look like the other arcade games, and all arcade folders share one
  Look choice.
  ([#610](https://github.com/MMagTech/cabinetos/pull/610))

## 2026.10.29.5 {#v2026-10-29-5}

- **Fixed:** pausing a Switch, PS3, Xbox, Xbox 360, Wii U or PS Vita game
  played for longer than **Turn off screen after** turned the screen off at
  once. The time now counts from the pause, as in every other game.
  ([#604](https://github.com/MMagTech/cabinetos/issues/604))
- **Fixed:** a Switch, PS3, Xbox, Xbox 360, Wii U or PS Vita game left
  running with nobody pressing anything stayed at full brightness. It now
  dims after 20 minutes, as every other game does, and any press brings it
  back.

## 2026.10.29.4 {#v2026-10-29-4}

- **Changed:** with In-game shortcuts off, as a console starts, games no
  longer keep a rewind history in the background that nothing could use.
  It took memory and a little of the game's time twice a second. With
  shortcuts on, rewind works as before.
  ([#609](https://github.com/MMagTech/cabinetos/pull/609))

## 2026.10.29.3 {#v2026-10-29-3}

- **New:** MAME 0.289 joins, for arcade games nothing else here plays: CPS3,
  ST-V and many more. High scores are kept. A CPS3 CD set installs once,
  about 22 minutes; the No CD sets start at once.

## 2026.10.29 {#v2026-10-29}

- **New:** Sega Naomi, Naomi 2 and Atomiswave games now play, and CPS1, CPS2
  and Neo Geo folders get tiles of their own. Each arcade game now picks its
  emulator from the files in its zip: see [Systems](systems.md) on the
  wiki for how to set out arcade folders.

## 2026.10.27.3 {#v2026-10-27-3}

- **New:** in a DS or 3DS game, click **L3** (press the left stick in) for
  the top screen alone, as big as the TV allows, again for the bottom screen
  alone, and again for both. With the bottom screen alone, the right stick
  and R3 touch it as before. Every game starts with both screens.
- **Changed:** on the DS, closing the lid is now holding **R2**, for the few
  games that ask for it. L3 used to close it, which put the game to sleep
  with a white screen. R2 no longer swaps the screens, and on the 3DS
  holding L3 no longer swaps them either: L3 shows one screen instead.
- **Fixed:** connecting to the console with Moonlight could start the game
  Home had focused, with nobody pressing anything, and a press just after
  the screen came back on could start a game before the TV showed the
  picture. After the screen was off, after Sleep, and after a device
  connects to stream, buttons now do nothing in the menus for 3 seconds. The
  first press on a dimmed screen still only wakes it.
  ([#411](https://github.com/MMagTech/cabinetos/issues/411))

## 2026.10.27 {#v2026-10-27}

- **Fixed:** leaving a Wii game could freeze the picture for up to a minute
  while the emulator waited on Nintendo's old servers. No emulator reaches
  the internet any more, so leaving is immediate, and no game contacts a
  server of its own. A 3DS game now sees its Wi-Fi as on, and its online
  modes still do not connect.
  ([#557](https://github.com/MMagTech/cabinetos/issues/557))

## 2026.10.26.3 {#v2026-10-26-3}

- **Fixed:** after the screen had gone to sleep or the TV had been off, the
  console could come back with no sound at all, in menus and in games, until
  it was restarted. Its sound now comes back with the TV.
  ([#228](https://github.com/MMagTech/cabinetos/issues/228))

## 2026.10.26.2 {#v2026-10-26-2}

- **New:** a game says which controller it needs when that one is off. While
  only Wii Remotes are on, every game that isn't a Wii game says *Needs a
  controller* after its name, on Home, in your games and in Search, and Play
  on it with the Remote says the same (it used to say *This Remote only plays
  Wii games*). While no Wii Remote is on, a Wii game that needs one says
  *Needs a Wii Remote*, and Play on it says the same instead of starting a
  game nothing can play. Turn on the controller it asks for and the note
  goes.
  ([#589](https://github.com/MMagTech/cabinetos/pull/589))
- **Fixed:** a game greyed out on Home or in Search, such as a Wii game that
  needs a Wii Remote while a Remote Play stream is on, now says why after its
  name and system, as it already did in a system's games.
  ([#588](https://github.com/MMagTech/cabinetos/pull/588))

## 2026.10.25.5 {#v2026-10-25-5}

- **Changed:** in a collection and in Search, the line beside the heading
  names the focused game's system after its name, as Home does: "Altered
  Beast · Sega Genesis". A system's own games still show the name alone,
  since the heading names the system.
  ([#579](https://github.com/MMagTech/cabinetos/issues/579))
- **Fixed:** on Home, a long game name could push its system off the end of
  the line. The name is shortened now, and the system always shows.
  ([#579](https://github.com/MMagTech/cabinetos/issues/579))

## 2026.10.25.4 {#v2026-10-25-4}

- **New:** in an arcade game (FinalBurn Neo or MAME 2003-Plus), the pause
  menu has **Controls**: the game's buttons by their own names, each with the
  button that presses it. Highlight one, press **A**, then press the button
  you want it on; if another of the game's buttons was there, the two swap.
  Press the button it is already on to leave it, and **Reset to default**
  puts them all back. It is kept for
  that game, for you and for that kind of controller, and works as soon as
  you go back to the game. See [Controls](pause-menu.md#controls).
  ([#582](https://github.com/MMagTech/cabinetos/pull/582))

## 2026.10.25.2 {#v2026-10-25-2}

- **New:** hold **Start** for a second in an arcade game to open the game's
  own settings: in a MAME 2003-Plus game, MAME's menu, whose **Dip Switches**
  set the difficulty, the lives and the rest; in a FinalBurn Neo game, the
  board's own test menu, where the board has one. Hold Start again to close
  MAME's menu. See [Arcade](arcade.md).
  ([#580](https://github.com/MMagTech/cabinetos/pull/580))
- **Fixed:** leaving a MAME 2003-Plus game with both stick clicks could
  open MAME's DIP switch menu. It no longer does.
  ([#580](https://github.com/MMagTech/cabinetos/pull/580))
- **Changed:** MAME 2003-Plus games start without MAME's copyright notice
  over their first seconds.
  ([#580](https://github.com/MMagTech/cabinetos/pull/580))

## 2026.10.25 {#v2026-10-25}

- **New:** the 8BitDo Arcade Stick plays arcade games with a fight-stick
  layout. Pair it over Bluetooth in **X mode**: the game's buttons follow the
  game's own order along the top row, then the bottom, so a Street
  Fighter-style game has its punches on top and its kicks below; a four-button game, such as a Neo Geo
  game, uses the bottom row, as does a game with one to three. Press two
  buttons together for moves that need them, as on the cabinet. Tap **Home** on the stick
  for the pause menu in any game. Wired, or on its 2.4G receiver, it is
  treated as an ordinary pad, as before, and nothing changes for any other
  controller. See
  [Fight sticks](controllers.md#fight-sticks).
  ([#576](https://github.com/MMagTech/cabinetos/pull/576))

## 2026.10.24 {#v2026-10-24}

- **Fixed:** with only a Wii Remote on, you could start a game it can't play
  and be stuck in it until you turned the console off. A Wii Remote now
  starts only Wii games: on any other game, Play says *This Remote only plays
  Wii games*. And holding **HOME** on a Remote for a second opens the pause
  menu in every game, not only Wii games. See
  [Wii Remotes](controllers.md#wii-remotes).
  ([#571](https://github.com/MMagTech/cabinetos/pull/571))

## 2026.10.23.2 {#v2026-10-23-2}

- **Fixed:** a game kept on your server as a *.zip* or *.7z* showed
  *Unpacking…* at every start, not only the first: for a 3DS game, up to 37
  seconds every time. Only the first start unpacks now. After this update,
  each such game unpacks one last time at its next start, then goes
  straight to the game. A nearly full drive also no longer removes other
  downloads, or says *Not enough space*, to start a game already unpacked.
  ([#530](https://github.com/MMagTech/cabinetos/issues/530))

## 2026.10.23 {#v2026-10-23}

- **Fixed:** in a Wii U game, a screen that reads only the GamePad ignored
  every button, such as a first screen asking you to set the screen size.
  Player 1's controller now counts as the Wii U GamePad, as on a real Wii U,
  and players 2 and up are Pro Controllers as before. A game that shows a
  map or items on the GamePad's own screen may now put them there, and the
  console cannot show that screen yet.
  ([#555](https://github.com/MMagTech/cabinetos/issues/555))

## 2026.10.22.4 {#v2026-10-22-4}

- **Changed:** Wii games that require MotionPlus are greyed with
  *Needs MotionPlus* until a TechKen Wii Remote is paired: on Nintendo's own
  Remotes, Linux turns MotionPlus off whenever a game turns it on. TechKen's
  copies are the only officially supported Wii Remote. See
  [Wii Remotes](controllers.md#wii-remotes).
- **Fixed:** a Wii U game that needs the GamePad said *Needs a Wii Remote* on
  its tile. It says *Needs a Wii U GamePad* now.

## 2026.10.22.3 {#v2026-10-22-3}

- **Fixed:** on a computer with a speaker built into its case, every sound
  played from that speaker instead of the TV. The TV plays it now, and
  headphones still take over while they are plugged in. While the TV is
  asleep or off, the built-in speaker stays silent.
  ([#547](https://github.com/MMagTech/cabinetos/issues/547))
- **Changed, for players on a handheld PC or a laptop:** sorry, the built-in
  speakers on a handheld PC or a laptop may no longer play. This came with a
  fix for PCs on a TV that played their sound through a small speaker in the
  case. CabinetOS is made to be a home console: a PC attached to a TV, so
  handheld PCs and laptops are not supported.

## 2026.10.22.2 {#v2026-10-22-2}

- **Fixed:** a Wii Remote made by Nintendo, or a copy that reports itself as
  one, showed as two controllers, a player and a Wii Remote (P2 and W1), and
  every press counted twice. It is one Wii Remote now.
  ([#548](https://github.com/MMagTech/cabinetos/issues/548))

## 2026.10.21.4 {#v2026-10-21-4}

- **New:** the PlayStation Vita, played as a PlayStation TV. A game is a zip
  with its licence inside; the first Play installs it, and both of Sony's
  firmware files (the system software and the font package) must be on your
  server. Each controller is its own player. To touch the screen, hold L3
  for half a second: two dots show. The left stick moves the white one and
  L2 touches (hold to drag); the right stick brings a red one that R2
  touches. Hold L3 again to hide them. Games that need the rear touch pad,
  tilting or the camera may stop where they need them, as on a PS TV. Saves
  sync with your server; no save states. Updates and DLC do not play yet.
  See [Systems](systems.md#playstation-vita).
  ([#198](https://github.com/MMagTech/cabinetos/issues/198))

## 2026.10.21.2 {#v2026-10-21-2}

- **New:** the Nintendo 3DS. Decrypted cartridge dumps play, the two
  screens side by side on the TV; the right stick moves a pointer on the
  touch screen, R3 taps, and holding L3 swaps the screens. Encrypted dumps
  do not play, and say so on the game's page; `.cia` files do not show on
  the console. Updates and DLC do not play yet. Games get no internet. Saves
  sync with your server; save states and fast forward work, rewind does not,
  and a 3DS state may not load after an update changes the emulator.
- **Fixed:** pressing both sticks for the pause menu no longer sends a stray
  stick click to the game.
- **Fixed:** in the Library, moving up from the third or fourth system to
  Systems and Collections showed no focus, and opening a system or
  collection after moving up from the fourth closed the console's screen and
  started it again. Focus lands on Collections now, and the grid opens.

## 2026.10.20.4 {#v2026-10-20-4}

- **New:** Vectrex games show the coloured sheet each cartridge came with,
  over the screen as it sat on the real console: the colours, the artwork
  and the controls printed around the play area. The pause menu has
  **Overlays: On / Off** to show the bare screen instead; the choice holds
  for every Vectrex game. See [Picture and colours](picture.md).
  ([#224](https://github.com/MMagTech/cabinetos/issues/224))

## 2026.10.20.3 {#v2026-10-20-3}

- **Fixed:** streaming an arcade game to a phone, a tap of Select could open
  the pause menu instead of putting a coin in. Select, Start and the stick
  buttons can no longer be chosen for shortcuts (games use them, and L3+R3
  is the pause menu), and Home opens the pause menu even when a spare
  button was chosen for that kind of controller. The row now reads
  "Shortcuts use: Home" (#313).
- **Fixed:** on Search, the covers grow and shrink with the keyboard as it
  slides in and out, instead of jumping to their new size at once. Done
  slides the keyboard away rather than dropping it.

## 2026.10.20 {#v2026-10-20}

- **Fixed:** opening Steam, and some restarts, could sit on a blank screen
  for about 25 seconds while the picture changed over. The change-over
  now takes a few seconds at most, even when the compositor stalls.
  ([#305](https://github.com/MMagTech/cabinetos/issues/305))
- **Fixed:** after leaving a game through the pause menu, the menu and its
  dimming lingered over Home for a moment. They go with the game now.
- **Fixed:** a game this console cannot play, opened from Home's Resume,
  now says why on its page in plain words, such as "No core for this
  system". ([#484](https://github.com/MMagTech/cabinetos/issues/484))
- **Fixed:** pressing Play from a save state on a second game while
  another was still downloading lost the first game's pick. Each press now
  keeps its own. ([#484](https://github.com/MMagTech/cabinetos/issues/484))
- **Fixed:** on a keyboard, a held [ or ] kept walking along the top bar,
  and a held F5 wrote a save state at every repeat. Keys now act once per
  press. On Search, Start puts the keyboard away; the next Start opens the
  Power menu. ([#484](https://github.com/MMagTech/cabinetos/issues/484))
- **Fixed:** a game your server gives no size for could fail to download
  onto a nearly full drive. Room is now made as the download reports its
  length. ([#484](https://github.com/MMagTech/cabinetos/issues/484))
- **Fixed:** a save or screenshot upload the server kept refusing could be
  sent again without end and hold up the console on its way out. It is now
  tried once, noted, and tried again at the next start.

## 2026.10.19.3 {#v2026-10-19-3}

- **New:** this page, on the console. Settings, **About**, **What's new**
  shows a QR code that opens What's new; scan it with your phone, B goes
  back. ([#329](https://github.com/MMagTech/cabinetos/issues/329))
- **Fixed:** Wii Remotes: when one was switched back on during a game, the
  others froze for up to a second and a half, and loading Miis from a
  Remote briefly froze the others too. The other Remotes now keep working
  throughout. ([#480](https://github.com/MMagTech/cabinetos/issues/480))
- **Fixed:** pressing Play while your server was slow or not answering held
  a black screen until it answered. The game's saves are now fetched while
  the download is still on screen, and the picture stays alive. A drive the
  console could not make its folder on added ten seconds to every start; it
  no longer does. Formatting a drive full of files no longer pauses the
  picture after the PIN. ([#481](https://github.com/MMagTech/cabinetos/issues/481))
- **Fixed:** a game whose archive keeps its files in folders (a cue sheet
  with its tracks in a folder beside it, or two discs whose tracks share a
  name) could fail to start or start the wrong disc. Its folders are kept
  now. ([#482](https://github.com/MMagTech/cabinetos/issues/482))
- **Fixed:** an original-Xbox game that another person's game left its saves
  on said "Couldn't start this game" until that person played it again.
  Their saves are now kept for them and sent as them the next time the
  console acts as them, and the game starts for you on your own saves.
  ([#484](https://github.com/MMagTech/cabinetos/issues/484))
- **Fixed:** opening Steam no longer waits on the console's background
  tasks: once your saves are sent, the switch goes ahead within two
  seconds. A separate pause of about 25 seconds that sometimes happens
  while the screen changes over is not fixed yet.
  ([#305](https://github.com/MMagTech/cabinetos/issues/305))

## 2026.10.19.2 {#v2026-10-19-2}

- **New:** save states keep your RetroAchievements progress. Loading a state
  no longer starts every achievement's count over, here or on another
  console, as RetroArch does. ([#279](https://github.com/MMagTech/cabinetos/issues/279))
- **New:** Restart and Power off fade the screen to black over a second,
  silently, instead of cutting the picture off. ([#393](https://github.com/MMagTech/cabinetos/issues/393))
- **Fixed:** updates downloaded about 320 MB that had not changed. An update
  now downloads only the parts that changed. ([#511](https://github.com/MMagTech/cabinetos/issues/511))
- **Fixed:** Genesis games were drawn too wide, and a game that changes its
  picture shape mid-game kept its first one. Games now use the shape they
  ask for. ([#220](https://github.com/MMagTech/cabinetos/issues/220))
- **Fixed:** N64 games stuttered about twice a second. They play smoothly
  now, with rewind still there. ([#254](https://github.com/MMagTech/cabinetos/issues/254))
- **Fixed:** PS3 games could drop pictures, because the emulator ignored the
  console's VSync setting. VSync is on now.
- **Fixed:** each N64, PSP, Dreamcast, GameCube or Wii game left some
  graphics memory behind when it ended. It is all given back now. ([#489](https://github.com/MMagTech/cabinetos/issues/489))
- **Fixed:** a PS2 disc the emulator cannot open started with nothing on the
  screen. The game's page now says "Disc can't be read". ([#506](https://github.com/MMagTech/cabinetos/issues/506))
- **Fixed:** a save state that failed said "No save states for this system".
  It now says "Couldn't save the state". ([#222](https://github.com/MMagTech/cabinetos/issues/222))
- **Fixed:** pressing Play again just as a game started, or cancelling a
  download, could leave the screen black or carry on downloading. The game
  starts, or the download stops. ([#472](https://github.com/MMagTech/cabinetos/issues/472))
- **Fixed:** Sleep or Power off chosen while a game was starting could
  restart the console instead, and over a PS3, Switch, Xbox or Wii U game
  the Power menu slept before the game had closed. It now waits for the
  game and closes it first. ([#473](https://github.com/MMagTech/cabinetos/issues/473))
- **Fixed:** a system or collection of more than 500 games could come back
  short, show games twice, or freeze the screen while it filled. It fills to
  the end, once, while you move around. ([#471](https://github.com/MMagTech/cabinetos/issues/471))
- **Fixed:** the picture froze while Search, Remote Play, Tailscale, Add a
  controller or Wii Remote pairing waited, or as the console came back
  online. These waits now happen behind the screen. ([#481](https://github.com/MMagTech/cabinetos/issues/481))
- **Fixed:** with a server address typed without http or https, Offline
  could flicker about once a minute. It now shows only when the server is
  really gone. ([#479](https://github.com/MMagTech/cabinetos/issues/479))
- **Fixed:** covers could be fetched from any web address in RomM's data,
  with your RomM sign-in attached. The console now only connects to your
  RomM server. ([#380](https://github.com/MMagTech/cabinetos/issues/380))
- **Fixed:** Home's Favorites were in alphabetical order, stopped at the
  first 40, and could lose a heart made offline or while Home reloaded. The
  newest come first, all of them count, and an unsent heart stays. ([#476](https://github.com/MMagTech/cabinetos/issues/476))
  ([#405](https://github.com/MMagTech/cabinetos/issues/405))
- **Fixed:** with a RomM collection of your own named Favorites, the console
  retried every five minutes to make its own. It no longer does. ([#474](https://github.com/MMagTech/cabinetos/issues/474))
- **Fixed:** Wii Remotes could not pair when Linux named the Bluetooth radio
  something other than hci0. They pair now. ([#303](https://github.com/MMagTech/cabinetos/issues/303))
- **Fixed:** GameCube games RomM had no game code for kept their saves on
  the console only. The console reads the code off the game and the saves
  travel. ([#484](https://github.com/MMagTech/cabinetos/issues/484))
- **Fixed:** small faults with games: states piling up for games with `:` or
  `+` in their file name, Resume doing nothing on a game this console can't
  play, a failed screenshot stopping every later one, and a download
  starting with no room for it. ([#484](https://github.com/MMagTech/cabinetos/issues/484))
- **Fixed:** after a full disk or a power cut, a sign-in, the PIN, the
  server address or a save could be lost or cut. Files are now written
  whole or not at all. ([#482](https://github.com/MMagTech/cabinetos/issues/482))
- **Fixed:** small faults in Settings, first run and the screen shown while
  the server doesn't answer: a console with no server showed six made-up
  games, a failed account switch showed an internal error, held keys acted
  again and again. Each now behaves as Settings does. ([#485](https://github.com/MMagTech/cabinetos/issues/485))
- **Fixed:** the console could crash on its way out, and rarely a working
  drive was listed as unusable or Eject named one drive and ejected
  another. ([#406](https://github.com/MMagTech/cabinetos/issues/406)) ([#483](https://github.com/MMagTech/cabinetos/issues/483)) ([#404](https://github.com/MMagTech/cabinetos/issues/404))
- **Fixed:** the diagnostic report could say Steam was set up after it was
  removed, miss a server reached only over https, or never arrive on a slow
  console. It matches the console now. ([#486](https://github.com/MMagTech/cabinetos/issues/486))

## 2026.10.18.7 {#v2026-10-18-7}

- **Fixed:** ready for RomM 5.4. After your server moves to RomM 5.4, a
  game's page still shows how long you have played it.
  ([#401](https://github.com/MMagTech/cabinetos/issues/401))
- **Fixed:** a game whose file name on your server begins with # or ? would
  not download. It downloads now.
  ([#402](https://github.com/MMagTech/cabinetos/issues/402))
- **Fixed:** on a server address that redirects (for example to https), saves
  and save states could be marked as sent when RomM never got them. They now
  stay waiting until RomM takes them.
  ([#478](https://github.com/MMagTech/cabinetos/issues/478))
- **Fixed:** when RomM refused a save state, for example because your account
  cannot upload, the console said it would upload when RomM was back. It now
  says RomM refused it. The state is kept on the console.
  ([#477](https://github.com/MMagTech/cabinetos/issues/477))
- **Fixed:** a diagnostic report bigger than about 2.5 MB never finished
  downloading to your phone. It downloads whole now.
  ([#417](https://github.com/MMagTech/cabinetos/issues/417))
- **Fixed:** touching a PS5 controller's touchpad showed a mouse arrow over
  Home and games. There is no arrow now.
  ([#509](https://github.com/MMagTech/cabinetos/issues/509))
- **Fixed:** a cover fixed on your server showed only after the console
  restarted. Open the system again a minute later and it shows.
  ([#387](https://github.com/MMagTech/cabinetos/issues/387))

## 2026.10.18.6 {#v2026-10-18-6}

- **New:** PS1 games get a DualShock. The sticks work in the games made for
  them, and the controller rumbles. Games made for the original pad play as
  they always did. A game that needs the DualShock's ANALOG button pressed
  takes **L1 + R1 + Select**.
  ([#345](https://github.com/MMagTech/cabinetos/issues/345))
- **Fixed:** the Nintendo DS touch screen did nothing. The right stick now
  moves a pointer on it, and pressing the stick (**R3**) touches.
  ([#374](https://github.com/MMagTech/cabinetos/issues/374))
- **New:** Nintendo DS games draw their 3D sharper at the Balanced and
  Quality picture levels, 4 and 6 times the DS's own size. Performance keeps
  the DS's own size, as before.
  ([#219](https://github.com/MMagTech/cabinetos/issues/219))

## 2026.10.18.5 {#v2026-10-18-5}

- **Fixed:** with more than one PS2 BIOS on your server, every game started
  on whichever BIOS the emulator found first. Each game now starts on a BIOS
  for its own region (USA, Europe or Japan), going by the disc code RomM
  reads from the game, whatever the files are called. A game with no BIOS
  for its region uses your USA one.
  ([#416](https://github.com/MMagTech/cabinetos/issues/416))

## 2026.10.18.4 {#v2026-10-18-4}

- **Changed:** the system CabinetOS is built on moves to Bazzite
  44.20261012.1, with Linux 7.2.9. The new kernel has fixes for Radeon
  graphics, Bluetooth and sound, and the libraries that draw the screen,
  download games from RomM and run the Original Xbox and Switch emulators
  are newer versions.
  ([#503](https://github.com/MMagTech/cabinetos/pull/503))

## 2026.10.18.3 {#v2026-10-18-3}

- **Fixed:** a game kept on your RomM server as one file inside its own
  folder now starts. RomM makes such a folder when you upload a manual, a
  soundtrack or screenshots to a game. The console used to hand the
  emulator the soundtrack or the manual instead of the game, and a PS2 game
  alone in its folder showed the red "not a PlayStation or PlayStation 2
  format disc" screen with every BIOS. Now only the game file downloads.
  ([#400](https://github.com/MMagTech/cabinetos/issues/400),
  [#416](https://github.com/MMagTech/cabinetos/issues/416))

## 2026.10.18.2 {#v2026-10-18-2}

- **Fixed:** a console set up over Wi-Fi now gets its Xbox and Switch
  emulators without needing a restart.
- **Fixed:** a game no longer opens on an old save state, or on the wrong
  disc, after a game before it failed to start, or after resuming a Switch,
  PS3 or Xbox game from Home.
- **Fixed:** Resume on Home now says why a game cannot start (for example
  "Not enough space") instead of doing nothing.
- **Fixed:** on a nearly full console, Play no longer deletes the game it is
  about to download and then fail with "Couldn't download this game".
- **Fixed:** in PS3, Switch, Xbox, Xbox 360 and Wii U games, a controller
  switching off now pauses the game and the other players keep their
  numbers; a button held when the game started no longer stays pressed on
  Home afterwards; a message showing when you close the game's pause menu
  no longer stays frozen on the game; and a stray "Paused" box no longer
  shows over a game while A is held.
- **Fixed:** an Xbox game's saves can no longer be lost when they could not
  be copied off its drive the last time it was played.
- **Fixed:** with a USB keyboard, holding an arrow now speeds up on every
  screen, and holding Return or Escape acts once (holding Return on Exit to
  Home no longer starts the game again).
- **Fixed:** downloaded Wii U games now show on Home, the Library and Search
  while the console is offline.
- **Fixed:** a switch to another person that fails now goes back to whoever
  was signed in, instead of mixing the two people's games, saves and RomM
  sign-in.
- **Fixed:** signing out now also forgets each game's picture choices and
  what the console read off its files, so a new server's games never take
  over another server's.
- **Fixed:** in Settings, B on a question goes back to the panel it came
  from, as Cancel does; coming back to Add an account while its code is
  still valid shows that code again; the cursor stays on the controller you
  just gave a new player number; and the Wiki's QR code in How to no longer
  jumps smaller as you move away from it.
- **Fixed:** Home keeps saying "Nothing played yet" until you play
  something, instead of filling Recent with every game you browsed; a Home
  with only favourites starts on them; and games that cannot be played here
  are greyed on Home as they are in a system's games.
- **Fixed:** the Wii games turn bright or greyed the next time you open them
  after you pair or remove a Wii Remote, or a stream starts or ends.
- **Fixed:** on Search, Down from the results brings the keyboard back with
  what you typed, after opening a game or pressing Done.
- **Fixed:** first setup no longer freezes when you press a Wi-Fi network or
  a controller again while it is still joining or pairing, and a pairing
  code that expires or is refused on the phone is replaced by a new one by
  itself.
- **Fixed:** a console whose RomM sign-in has been refused, or whose RomM
  has no systems it plays, now starts to an empty Home and says so, instead
  of restarting over and over with a black screen.
- **Changed:** the grey example in the RomM server address field is now a
  made-up address.
  ([#398](https://github.com/MMagTech/cabinetos/issues/398))

## 2026.10.17.3 {#v2026-10-17-3}

- **Changed:** nothing you should see. The console's code has been
  reorganised into smaller files named for what they do, so others can find
  their way around it and help. Every screen, game and setting works as
  before.
  ([#398](https://github.com/MMagTech/cabinetos/issues/398))
- **Fixed:** a rare fault where, while the console reconnected to your RomM
  server or changed accounts, a cover, a save upload or another request
  could go out with a half-changed server address or sign-in and fail. The
  console now changes them in one step.

## 2026.10.14.5 {#v2026-10-14-5}

- **Added:** when two games on one system have the same name, the heading
  now shows what tells them apart, such as the region, language or revision
  in brackets in their file names on your RomM server: "Metroid Prime
  Hunters (USA) (Rev 1)". It shows in a system's games, collections, search,
  and on Home when both copies are on the same shelf. Games with plain file
  names show their name alone, as before.
- **Added:** the diagnostic report lists the games that share a name, with
  their file names, to help sort out a library where two games look the same.

## 2026.10.14.4 {#v2026-10-14-4}

- **Changed:** the interface sounds are softer and lower, to suit the
  console's quiet look.
- **Fixed:** some places made no sound when you moved or chose something:
  a game's page, opening a game, the Resume card, the power menu on Home,
  the account switcher, the Library's tabs, the on-screen keyboard and first
  setup. They now sound like everywhere else, at the level set in
  Settings. The pause menu stays silent.
  ([#389](https://github.com/MMagTech/cabinetos/issues/389))
- **Changed:** Search no longer shows "Search" twice above the keyboard, and
  its box says "Search…".

## 2026.10.14.3 {#v2026-10-14-3}

- **Fixed:** on some machines the console made no sound at all, because it
  played into a headphone jack or USB sound device with nothing plugged in.
  The sound now always plays on your TV. USB sound devices no longer take it
  from the TV.
  ([#341](https://github.com/MMagTech/cabinetos/issues/341))
- **Changed:** on machines whose headphone jack can tell when headphones are
  plugged in, plugging them in moves the sound to them, and unplugging brings
  it back to the TV. After a Remote Play session this needs a restart of the
  console first ([#390](https://github.com/MMagTech/cabinetos/issues/390)).

## 2026.10.14.2 {#v2026-10-14-2}

- **Changed:** in a platform's game grid, the heading (the platform, how
  many games, and the name of the game you are on) now stays at the top
  while the covers scroll underneath, so you can always see which game is
  selected. The grid moves a whole row at a time, so no row is left half
  cut off under the heading.

## 2026.10.14 {#v2026-10-14}

- **Fixed:** some games showed a blank tile on Home, the shelves and the
  grid, and some showed no cover even on their own page, although your RomM
  server had one. Covers now show in every picture format RomM takes (WebP,
  AVIF, GIF, BMP and TIFF as well as PNG and JPEG), and when a game's small
  cover is missing or broken, its large one is used instead. If a cover
  still does not show, a diagnostic report now says why.
  ([#376](https://github.com/MMagTech/cabinetos/issues/376))

## 2026.10.13.5 {#v2026-10-13-5}

- **Fixed:** a console switched on while the TV was off, on another input or
  unplugged could come up at a lower size and stay blurry on a 4K TV until it
  was restarted. It now comes up at your TV's own size straight away, and
  picks the TV up, picture and sound, as soon as it is on.
  ([#268](https://github.com/MMagTech/cabinetos/issues/268))
- **Changed:** File access, Developer access and Tailscale now start when the
  console starts, if they are on in Settings, so the console can be reached
  even before the TV is on. Remote Play starts as soon as the TV is on; it
  needs a screen to stream.

## 2026.10.12.9 {#v2026-10-12-9}

- **Fixed:** a game kept as a folder on your RomM server (for example a
  Switch game with `update` and `dlc` folders beside it, or a PS1 game as a
  `.cue` and its tracks) downloaded again every time you started it. It now
  downloads once. The first time you start such a game after updating,
  nothing downloads, and the extra copies left on your drive by the old
  downloads are cleared away.
- Updates and DLC kept beside a game are not used yet; only the game itself
  is downloaded. ([#181](https://github.com/MMagTech/cabinetos/issues/181))

## 2026.10.12.8 {#v2026-10-12-8}

- **New:** a **Widescreen** row in the pause menu for PS2 games that play in
  16:9. Some of those games stretch their menus and on-screen display to fit;
  turn it **Off** to play that game in 4:3 as it was made. It is kept for that
  game, and shows only on games that have a widescreen option.
  ([#368](https://github.com/MMagTech/cabinetos/issues/368))
- **Changed:** when you change **Picture** or **Widescreen** in the pause
  menu, the notice now says **Exit and relaunch to apply**.

## 2026.10.12.7 {#v2026-10-12-7}

- **New:** read a game's manual on the TV. When your RomM server has a
  manual for a game, a small book shows on its cover. On the game's page,
  **R1** opens it. **Left** and **Right** turn the page; **A** zooms in, the
  d-pad then moves around the page, and **A** again zooms out. **L1** or **B**
  goes back. Manuals are kept with the game, so they can be read offline too.
  See [Buttons and shortcuts](navigation.md).
  ([#364](https://github.com/MMagTech/cabinetos/issues/364))

## 2026.10.12.5 {#v2026-10-12-5}

- **Fixed:** the console made no sound at all, in menus or games, after
  updating to 2026.10.12.3 or 2026.10.12.4. Sound works again.
  ([#351](https://github.com/MMagTech/cabinetos/issues/351))

## 2026.10.12.4 {#v2026-10-12-4}

- **New:** the diagnostic report (Settings, **System**) now includes your
  sound setup, so a "no sound" report can show where it goes wrong.
- Known problem in this version: no sound. Fixed in 2026.10.12.5.

## 2026.10.12.3 {#v2026-10-12-3}

- **New:** the volume keys on a keyboard (or a Steam Deck's volume buttons)
  change the console's volume, in menus and every game. The console starts
  at full volume each time, so it can never be left silent with no way back
  from a controller. ([#351](https://github.com/MMagTech/cabinetos/issues/351))
- **New:** RomM's smart collections show in **Library**, **Collections**.
  Your own collections come first, then each other person's public ones under
  their name; **L2** and **R2** jump between people. Another person's
  Favorites stays private. ([#352](https://github.com/MMagTech/cabinetos/issues/352))
- Known problem in this version: no sound. Fixed in 2026.10.12.5.

## 2026.10.12 {#v2026-10-12}

- **Fixed:** a GameCube save kept only on your RomM server (after a fresh
  install, or on a second console) loaded as an empty memory card. It loads
  now, and saves made from now on reach your server.
  ([#344](https://github.com/MMagTech/cabinetos/issues/344))

## 2026.10.11.4 {#v2026-10-11-4}

- **New:** games on several discs play as one game, with one save that
  carries on from disc to disc. When the game asks for the next disc, open
  the pause menu and choose **Change disc**: it lists the game's discs with
  the one in the drive marked; pick one and choose **Insert**. The game page
  shows which disc you're on. For PS1, Saturn, Dreamcast, Sega CD, 3DO and
  GameCube; put a game's discs in one folder on your RomM server. See
  [Games on several discs](discs.md).
  ([#162](https://github.com/MMagTech/cabinetos/issues/162))

## 2026.10.11.3 {#v2026-10-11-3}

- **Fixed:** in a system's game list, the letter column showed only near the
  top of the list, and some letters were out of order. It now shows wherever
  you are, in your server's order, and holding **L2** or **R2** keeps jumping
  letter by letter.

## 2026.10.10.10 {#v2026-10-10-10}

- **Fixed:** an Xbox controller connected for the first time after a restart
  could count as two players, so every press happened twice (the pause menu
  opened and closed at once). ([#318](https://github.com/MMagTech/cabinetos/issues/318))
- **Fixed:** newer Xbox controllers (Series X|S) would not pair over
  Bluetooth. They pair now.

## 2026.10.10 {#v2026-10-10}

The first release. See its
[release notes](https://github.com/MMagTech/cabinetos/releases/tag/2026.10.10).
