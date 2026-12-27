# Kinect

Xbox 360 games made for the Kinect, played with a real one: you stand in front
of the TV and the game sees you.

**This is experimental.** Some games may not start, or may lose sight of you,
until the emulator improves.

## What you need

- **A Kinect for Xbox 360, model 1414,** with its power supply, plugged into
  the PC by USB. The model is on the label underneath. The slim one, model
  1473, doesn't work yet, and neither does the Xbox One's.
- **Room to stand.** 2 to 3 meters (7 to 10 feet) from the Kinect, with your
  feet in its view.
- **A controller,** to pick the game and press Play. The game itself is played
  by hand.
- **Microsoft's system update on your RomM server.** The library's owner puts
  it there once: [Setting it up](#setting-it-up-for-the-librarys-owner).

Only games that need a Kinect use it. A game that can also be played with a
controller plays with the controller only.

## Playing

1. Plug the Kinect in. Its games are greyed, *Needs a Kinect*, until you do.
2. Press Play, stand in front of the Kinect and raise a hand.
3. You're signed in as yourself, with your own save and avatar. There is no
   list to choose from and nothing to set up first.

**To leave,** open [the pause menu](pause-menu.md) with a controller and choose
Exit, or use the Kinect menu.

**The Kinect menu** is for when no controller is near. Hold your left arm out
to the side, halfway down, for 3 seconds. Most games pause first: hold your arm
out again and the menu opens. From there you can go back to the game, leave it,
sign in as somebody else, or run the **Kinect Tuner**.

**If the game has trouble seeing you,** run the Kinect Tuner. It finds the
floor and the best angle, and remembers them for your next games.

## Playing with other people

- **Whoever pressed Play raises a hand first.** The game can't tell who pressed
  Play, so it takes the first hand it sees for theirs.
- **The next player picks their name** from the game's list and plays as
  themselves. It asks for no PIN.
- **Everyone keeps their own progress.** It goes to their own RomM account,
  whoever pressed Play.
- **No account on the console?** Play as a guest. Nothing is saved.

**If the game took somebody else for you,** they open the Kinect menu, choose
**Sign in** and pick their own name. Your account is then free, and you sign in
as yourself. What they played until then counts as yours.

**If the game asks who you are in the middle of playing,** it lost sight of you
and took you for somebody new. Pick your name and carry on.

## Your avatar

Start the **Avatar Editor** from the Library, make your avatar and leave. It is
in every Kinect game you play that shows avatars, on every console you use.
Without one, the console gives you an avatar of its own. The library's owner
adds the Avatar Editor to the server, below.

## Knowing your face

A game can know you by your face, so it doesn't have to ask who you are.

- **Kinect ID** is the Xbox 360's own face scan, and the only one that lasts.
  It's optional. Start it once, like a game, with a controller at hand, and
  follow what it says. Everyone scans their own.
- **Without it,** a game may learn your face while you play, but forgets it when
  you leave.
- **It doesn't always work yet.** The scan can fail at its last step, and a
  game doesn't always know you. Then sign in as before.
- **Your face stays on the console that saw it.** It is never sent to your
  server or put in a report, so scan it again on each console you play on.

## With light guns

A Kinect and [Sinden light guns](light-guns.md) can both stay plugged in, but
don't work at the same time. The guns are off while a Kinect game runs and come
back when it ends. The Kinect's camera is off outside its games.

## Setting it up, for the library's owner

Nothing is set up on the console. All of it goes on your RomM server.

1. **Download Microsoft's system update** from Microsoft:
   [SystemUpdate_17559_USB.zip](https://download.microsoft.com/download/8/f/4/8f456817-e264-4207-9b95-6efc990fee98/SystemUpdate_17559_USB.zip)
   (116 MB). Every Kinect game needs it.
2. **Put the zip in RomM as Xbox 360 firmware**, as it is. The console fetches
   it the first time somebody plays a Kinect game.
3. **Put the games in your Xbox 360 folder**, with the others. The console sees
   by itself which ones need a Kinect.

That is enough to play. These add to it:

- **The Avatar Editor.** Open the zip. In its `$SystemUpdate` folder are
  `AvatarEditor.xex` and three files that begin with `L.AvatarEditor.xex` and
  end in `.xzp`.
- **Kinect ID.** In the same place are `BiometricSetup.xex` and two files that
  begin with `L.BiometricSetup.xex` and end in `.xzp`.

Each is a game of its own: put its files in one folder, inside RomM's Xbox 360
folder, then scan.

```
xbox360/
  Avatar Editor/
    AvatarEditor.xex
    L.AvatarEditor.xex...xzp   (three files)
  Kinect ID/
    BiometricSetup.xex
    L.BiometricSetup.xex...xzp   (two files)
```

**Dance Central 2 and 3** also need a file of keys, `title_keys.toml`, in the
game's own folder on the server, beside the game.

## When something is wrong

| What you see | What to do |
|---|---|
| *Needs a Kinect* | Plug it in, with its power supply. It also shows during [Remote Play](remote-play.md): Kinect games play only at the TV |
| *Slim Kinect not supported yet* | That is the model 1473. Only the 1414 works |
| *No Xbox 360 system update on the server* | The library's owner adds it: steps 1 and 2 above |
| *Wrong Xbox 360 system update on the server* | Another version is there. Use the one linked above, still zipped |
| *No keys for this game on the server* | Dance Central 2 or 3 has no `title_keys.toml` beside it |
| The Kinect was unplugged during a game, and the game no longer sees you | Plug it back in, leave the game and start it again |
| Kinect ID isn't in the Library | RomM may have taken it for another game, such as Kinect Joy Ride, and hidden it behind that one. In RomM, unmatch it and name it Kinect ID |
