# Xbox 360 games that need a Kinect play in a second Xenia, and no other game does

- **Decided:** A game marked by Microsoft as requiring a Kinect, and the console's Avatar Editor and Kinect ID setup, play in the Kinect build of Xenia Edge (`MMagTech/xenia-edge`, branch `kinect`), as its own emulator beside the one every other Xbox 360 game keeps. Without a Kinect such a game is greyed, "Needs a Kinect". A game that can also be played without one stays in the ordinary Xenia, Kinect plugged in or not.
- **Date:** 2026-12-25 (MMagTech)
- **Why:** The Kinect build is experimental and made from a later Edge than ours, which no longer has four settings our games are drawn with, so putting every game on it would change games that work. The mark is in the game's own file, so no list of games is kept.
- **Which Kinect:** the Kinect for Xbox 360, model 1414. The slim one, 1473, is told apart and says "Slim Kinect not supported yet".
- **The Kinect and the light guns take turns:** a Kinect whose camera is only switched on takes the USB room the Sinden guns' cameras need. The console keeps the camera switched off, and stops the guns' software for as long as a Kinect game runs (`kinect.h`).
- **Microsoft's system update comes from the server:** the zip Microsoft published, as Xbox 360 firmware on RomM. Nothing of Microsoft's is in the image.
- **One save name, `xenia`:** both send saves under Xenia's tag. A game plays in only one of the two, and if Edge takes the Kinect work in one day one Xenia plays both, with nobody's save moved. The console tells RomM a core name Sigil does not know (`xenia_kinect`), so RomM hands the save back as it was sent instead of converting it and dropping the avatar.
- **Each person has their own profile ID:** two people can be signed in to a Kinect game at once, which the one shared ID of the ordinary Xenia does not allow.
- **Saved faces never leave the console:** they are kept outside the save, and in no log or report.
- **Numbers:** #890 (Play Kinect games: a second Xbox 360 emulator, for games that need a Kinect)
- **Replaces:** none
