# Remote Play

![Streaming in Settings, with Remote Play on](../media/settings-remoteplay.webp)

Play the console from a phone, tablet or computer with
[Moonlight](https://moonlight-stream.org). The whole console streams: Home, the
Library, every game. The device's controllers (or its touch controls) are the
players while it is connected.

Remote Play is off to start with, and nothing listens on the network until you
turn it on. It needs a screen to stream, so it starts once the TV is on: with
the TV off, a device cannot find the console.

## Turn it on

Settings, **Streaming**, **Remote Play** (the PIN, if one is set). The row then
reads *Moonlight app · CabinetOS*: CabinetOS is the name Moonlight shows.

## Pair a device

1. Install Moonlight on the device, on the same network as the console.
2. In Moonlight, pick **CabinetOS** (or add it by the console's address, from
   Settings, Network). Moonlight shows four digits.
3. The TV opens a number pad by itself: *Pair a device. Enter the code from
   Moonlight.* Type the four digits.
4. Name the device on the TV's keyboard. *Paired with ...*.

**Paired devices** lists them; press one to rename or remove it. Pairing does
not open while a game is being played on the TV.

## While a device is streaming

- The device joins the game as the next player. If a controller is player 1
  and the Deck's own controls are player 2, the friend is seated second and
  the Deck's controls move to third, so the friend still has a port in
  two-player games such as PlayStation 2. Connect your friend before you
  start the game. The console's own controls
  stay as they are, and the game keeps playing. A one-player game cannot be
  played from a device.
- The console keeps playing its own sound, and the device plays it too. The
  device's volume is set on the device.
- Controllers, Wii Remotes and light guns at the TV do nothing in the menus, and
  cannot open the pause menu, until the stream ends.
- For 3 seconds after the first device connects, its buttons do nothing in
  the menus.
- **Hold Select** on the device's controller for the console's
  [pause menu](pause-menu.md), in every game.
- The Streaming section in Settings is greyed, marked *In use*, and so is the
  Tailscale row in Network.
- Wii games that need a Wii Remote, and light-gun games, cannot be played from a
  device: they are greyed while it streams.
- Nothing needs setting in Moonlight: the quality (resolution, frame rate,
  codec) is set in Moonlight, not on the console. While a device is connected, the
  console lowers the picture quality of games it plays itself (PlayStation 2
  and the heavier systems) so the stream keeps up. It takes effect from the
  next game you start, and goes back when the device leaves.
- With no press from anyone for the time in Settings, **Display**, **Turn off
  screen after**, the stream ends, even in a game, and the game keeps playing.
  The screen dims after 5 minutes first.

## Several players on one device

Up to four controllers on one device play as players 1 to 4. On PS1, PS2,
Saturn, SNES, NES and the four-player Genesis games, players 3 and 4 play
through the console's adapter, as in the room (see
[Controllers](controllers.md#players)).

Each Moonlight app numbers its controllers in its own way, and the console
takes them in the order Moonlight gives them:

- **Moonlight on a computer:** in the order the controllers were connected.
- **Android:** in the order each controller is first pressed.
- **iPhone, iPad and Apple TV:** in the order they were connected, four at
  most.

So connect the controllers, or press a button on each, in player order
before you start a game.

Each app has a setting for several controllers, on to start with. With it
off, every controller is player 1:

- **Computer:** *Force gamepad #1 always connected* must be off.
- **Android:** *Automatic gamepad presence detection* must be on.
- **iPhone and iPad:** *Multi-Controller Mode* must be *Auto*.
- **Apple TV:** *Automatic Game Controller Detection* must be on.

This comes from each app's code; several controllers on one device are
untried with the apps themselves.

### Each player on their own device

Players can also each play from a Moonlight device of their own, all at once
on one console. Their controllers are numbered in the order the devices
connect, and one device leaving does not stop the others.

The console stays in Remote Play while any device is still connected, and the
TV's controllers wait until the last one leaves. The console can end the
stream only for everyone at once, never for one device. Removing a device from
**Paired devices** does not end its stream either, unless it is the last one
paired; it only stops it connecting again.

So quit the stream in Moonlight when you are done. Closing Moonlight or losing
the connection counts as leaving after a few seconds, but a stream left open
in the middle of a game keeps the console.

If someone forgets and you need the console back, restart the console: that
ends the stream for everyone. With no press from anyone for the time in
Settings, **Display**, **Turn off screen after**, the stream ends by itself,
even in a game, and the game keeps playing.

Several devices at once are untried with the apps themselves.

## Away from home: Tailscale

[Tailscale](https://tailscale.com) lets a device reach the console from
anywhere without opening your router.

1. Install Tailscale on the device and sign in.
2. Sign the console in to Tailscale: Settings, Network, **Tailscale**
   ([how](network.md#tailscale)).
3. The row shows the console's Tailscale address. Add that address in Moonlight.

Only Remote Play's ports are open over Tailscale. Turning Remote Play off
leaves Tailscale on; turn it off in Network.

## Streaming Steam

Steam's Big Picture streams too, after **Switch to Steam** (see [Steam](steam.md)).
Steam's screen is in HDR: turn on **HDR** in Moonlight's settings, or Steam looks
washed out on the device.
