# Controllers and Bluetooth

![Controllers in Settings](../media/settings-controllers.webp)

## Which controllers work

**Officially supported: Xbox, PlayStation (PS4 and PS5) and Switch
controllers**, over Bluetooth or USB, and the **8BitDo Arcade Stick** (see
[Fight sticks](#fight-sticks)). These are the ones CabinetOS Handheld is built and
tested around. Guitar Hero and Rock Band guitars play PlayStation 2 and 3
games as guitars (see [Guitars](#guitars)), and a dance mat plays
PlayStation and PlayStation 2 dance games with jumps (see
[Dance mats](#dance-mats)).

Other pads in the [SDL controller list](https://github.com/mdqinc/SDL_GameControllerDB)
usually work too, with no setup; the console knows hundreds of pads from
it. The original Steam Controller is expected to work; the
2026 Steam Controller needs a system update that has not arrived yet. If a pad
is not recognised or misbehaves, [report it](troubleshooting.md): the
newest list may already have it. Buttons are matched by
position, so the bottom face button is always **A** (Cross on PlayStation, B
on Nintendo). There is no button-mapping screen, except in arcade games:
their pause menu's [Controls](pause-menu.md#controls) moves the game's
buttons.

Wii Remotes and the Wii Balance Board have their own pairing, below.

## Pair a Bluetooth controller

1. Settings, Controllers, **Controllers**, **Add a controller**.
2. Put the controller into pairing mode (see its manual).
3. Its name appears in the list. Press **A** on it. *Paired successfully. Press
   a button on it.*
4. Press any button on the new controller. The console says which player it is.

A wired pad needs nothing: plug it in.

**8BitDo pads with a mode switch, such as the Pro 2:** pair them in Switch
mode. Hold **Start + Y** as you switch the pad on, then pair it as above. In
another mode the pad shows in the list but the pairing fails.

## Players

Up to **four players**. Each controller takes the next free number as it
connects.

**Whoever starts the game is player 1.** Press Play (or a save on a game's
page, or Resume on Home) with any controller, and that controller is player
1 for the game. It trades numbers with the controller that was player 1, and
nobody else moves: with four players, if player 3 starts, players 3 and 1
trade, and 2 and 4 stay. When you leave the game, the numbers go back as
they were. Changing to another disc keeps the same player 1. A light gun
starting the game changes nothing. A Wii Remote has a rule of its own: see
[Wii Remotes](#wii-remotes).

In a game, a controller that switches off keeps its place, and if
it was used in that game, the game pauses until any pad resumes it. A
controller nobody touched in the game can go to sleep, or be switched off
with its Home button, without pausing it.

**Turn on every controller before you press Play.** A controller turned on
after the game starts may do nothing in it until you start the game again.

On PS1, PS2, Saturn, SNES and NES, players 3 and 4 only work in games made for more than two players, as on the real console. On Genesis, they work in the four-player games the console knows (more are added as they are tried); any other Genesis game keeps two players. If a controller doesn't work in a game, turn off every controller except the two playing, and restart the game.

Settings, Controllers, **Controllers** lists each controller with its player.
Press a Bluetooth controller to **Forget** it (unpair it).

Every controller plays as the person signed in. See
[Players and accounts](players.md).

## Batteries

The top bar on Home, the Library, Search and Settings shows the battery of
each controller that reports one (**P1** to **P4**, Wii Remotes **W1** to
**W4**, a Wii Balance Board **WB**), with a bolt while charging. A notice says
when one runs low. Some controllers do not report their battery, such as an 8BitDo pad in one of its
modes; those show their player number alone, so you still see they are
connected.

## Rumble

Settings, Controllers, **Rumble**: on or off for every controller and every
system. It is on to start with.

## Motion

PS4, PS5 and Switch controllers have motion sensors; Xbox controllers do not.
In the games made for tilting or turning the handheld, player 1's controller
does it: Game Boy Advance cartridges with a tilt or gyro sensor, 3DS games
that use the 3DS's gyro, such as aiming by moving it, and PS Vita games that
use the Vita's. Tilt or turn the controller as the game asks.

In PlayStation 3, PlayStation 4 and Switch games every player's controller moves as that
console's controller did: tilt or turn it where a game asks you to move the
controller, such as steering, balancing or aiming. Each player's own
controller moves only their part of the game.

In Wii U games player 1's controller is the GamePad, so tilting it is tilting
the GamePad: aiming, looking around or steering where a game asks. The other
players hold Pro Controllers, which had no motion on a Wii U.

In [LinkUp](linkup.md) your friend's controller moves their part of a Switch,
PlayStation 3 or PlayStation 4 game the same way, when both consoles have the newest update.
In Wii U and PS Vita games your friend is player 2, so their controller does
not tilt the game.

With a controller that has no motion sensors those games play as before, and
the parts made for motion do nothing.

## Fight sticks

The **8BitDo Arcade Stick**, paired over Bluetooth in **X mode**, plays arcade
games with a fight-stick layout: the game's buttons in the game's own order
along the top row, then the bottom. A Street Fighter-style game, which numbers
its punches first, gets its punches on top and its kicks below; other games
follow their own numbering, so Mortal Kombat II's top row is Low Punch, Low
Kick, High Punch. A game with four buttons, such as a Neo Geo game, uses the
bottom row, as the cabinet's one row did; one with one to three uses the
bottom row too. Moves that need two buttons at once take two buttons, as on
the cabinet: the combination buttons a pad gets in these games are not on the
stick. To put a game's buttons elsewhere, use [Controls](pause-menu.md#controls)
in its pause menu. Tap **Home** for the pause menu in any game. Other
games play it as an Xbox pad. Wired, or on its 2.4G receiver, it is treated as
an ordinary pad everywhere.

## Guitars

A Guitar Hero or Rock Band guitar plays every **PlayStation 2** and
**PlayStation 3** game as a guitar: the frets, the strum bar, Start, star
power, the whammy bar and tilt, over Bluetooth, a cable or the guitar's own
receiver. There is nothing to set: turn the guitar on, then start the game.
Two guitars work the same way, one per player. In every other system the
guitar plays as the controller it says it is, and it moves through the menus
like any pad.

- **Star power:** tilt the neck up, or press the guitar's View or Select
  button.
- **Pause menu:** tap **Home**, in any game.
- **Turn it on first.** A guitar turned on after the game has started plays
  as a pad until you start the game again.
- **Start the game with the guitar.** Then the guitar is player 1 for that
  game, even with other controllers on, and a second guitar is player 2.
  Guitar Hero only listens to player 1 during a song. Started with any other
  controller, that controller is player 1 and trades numbers with the
  guitar. The numbers go back as they were when you leave the game.
- **Rock Band or Guitar Hero.** PlayStation 3 games see a Rock Band guitar,
  which every Rock Band and every Guitar Hero from World Tour on takes, so
  tilt works in all of them. Guitar Hero III and Guitar Hero: Aerosmith,
  which came before the two kinds worked together, see a Guitar Hero guitar.
  Guitar Hero Live needs its own six-button guitar.
- Settings, Controllers, **Controllers** lists it as **Guitar**.

The console knows a guitar when it says it is one: an Xbox 360 guitar, or a
controller with "Guitar" in its name.

**CRKD Les Paul (Multi Platform edition):** set the platform slider to **PC**
and the mode dial to **8**. After moving the dial, pair it again over
Bluetooth (Settings, Controllers, **Controllers**, **Add a controller**).
Dial 1 works too, but there its tilt can send nothing (always over
Bluetooth), so use View for star power.

RedOctane's Xbox 360 **Guitar Hero X-plorer** should play the same way, from
how it is documented; it has not been tried on a console yet. A wireless Xbox
360 guitar on Microsoft's own Xbox 360 receiver shows as a pad and plays as
one.

## Dance mats

A USB dance mat plays every **PlayStation** and **PlayStation 2** dance game
as a mat, jumps included: step on left and right, or up and down, together
and the game gets both. There is nothing to set: plug in the mat, then start
the game. In the menus its arrows move like a D-pad.

- **Pause menu:** hold the mat's **Select** for two seconds. Hold it again to
  close the menu. A shorter press is the game's Select.
- **Player 1 is whoever presses Play**, as with any controller. Start the
  game with a controller and the mat is player 2.
- Settings, Controllers, **Controllers** lists it as **Dance mat**.
- In the games that run as [programs of their own](systems.md#programs-of-their-own)
  (PlayStation 3, Xbox and Xbox 360 among them) the mat plays as a pad with
  no jumps, and holding Select does not pause: use a controller's pause
  there.

The console knows a mat when it says it is one: Konami's PlayStation 3 mat,
or a controller with "Dance" in its name. Konami's PlayStation 3 mat is the
one tried. Another mat whose arrows are four buttons should get its jumps
through as any controller's buttons do; it has not been tried.

## Sinden light guns

Plug in one or two Sinden light guns to play light-gun games: see
[Sinden light guns](light-guns.md). For playing with a gun and a controller
at once, see
[Guns and controllers together](light-guns.md#guns-and-controllers-together).
While a gun is plugged in, Settings, Controllers has a **Light guns** row:
each gun with its player, calibration and recoil.

## Kinect

Xbox 360 games made for the Kinect are played with a real one, by hand: see
[Kinect](kinect.md). You still pick the game and press Play with a controller.

## Wii Remotes

Real Wii Remotes play Wii games, pointer included. **TechKen's Wii Remote Plus
copies are the only officially supported Wii Remote**, MotionPlus included.
Other Wii Remotes, Nintendo's own included, may work, but no fixes or promises
are made for them. On Nintendo's own Remotes MotionPlus cannot work: Linux
turns it off whenever a game turns it on.

1. Settings, Controllers, **Wii controllers**, **Pair a Wii controller**.
2. Press the red **sync** button on the Remote (under the battery cover).
3. *Wii Remote paired.* After the first one, the console asks where your
   **sensor bar** is: above or below the TV.

In the menus a Wii Remote held upright works like a pad: the d-pad moves, **A**
selects, **B** (the trigger) goes back, **+** is Start. It switches itself off
after five minutes untouched outside a Wii game.

Wii games that need a Remote are greyed while no Remote is on, and light up as
soon as one is: *Turn on a Wii Remote* when one is paired, *Needs a Wii Remote*
when none is. A game started with the Remote off could not see it come on, so
it waits for the Remote. A game that requires MotionPlus, such as Wii Sports
Resort, Red Steel 2 or Skyward Sword, is greyed (*Needs MotionPlus*) until a
TechKen Remote is paired, and plays while one is on; a Nintendo Remote alone
does not un-grey it. A game where MotionPlus
is optional plays on either. In any game, hold the Remote's **HOME** button for
a second for the console's pause menu. In a Wii game a short press is the
game's own HOME menu. A Wii Remote starts only Wii games: Play on any other
game says *Needs a controller*. While only Wii Remotes are on,
any other game says *Needs a controller* after its name, until another
controller is on.

Some Wii games take a Wii Remote and a regular controller. In those, **whoever
starts the game is player 1**: press Play with the Remote and it is player 1,
with the other controllers after it in their order. Press Play with another
controller and the Remotes come after the controllers. If another Remote you
used since turning on the console is off, the controllers come first: turn that
Remote on before you press Play. A game that takes only Wii Remotes skips the
other controllers, so there is no need to turn them off.

## Wii Balance Board

Nintendo's Wii Balance Board plays the Wii games made for it, such as Wii Fit
Plus. It is an extra, not a controller: it is no player, it does nothing in the
menus, and the game still needs its Wii Remote.

1. Settings, Controllers, **Wii controllers**, **Pair a Wii controller**.
2. Press the red **sync** button on the board (under the battery cover).
3. *Balance Board paired.*

Turn the board on with its front button, before you start the game or during it.
Its blue light stays on while it is connected, and its battery shows in the top
bar as **WB**. It stays on when you quit a game, so the next board game takes
it without a press. A game gets the board about ten seconds after it starts, or
as soon as it will take one after that. If a game asks for the board later,
press its front button.
Left on for five minutes with no Wii game running, it is
switched off; the front button brings it back.

## In-game shortcuts

Off to start with. Turn on **In-game shortcuts** in Settings, Controllers, and
the Home (Guide) button gains shortcuts for save states, rewind, fast forward
and screenshots. See [Buttons and shortcuts](navigation.md#in-game-shortcuts).
