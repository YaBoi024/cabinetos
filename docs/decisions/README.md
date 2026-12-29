# Decisions

What the project decided and why, one small file for each decision. The older ones are in [docs/PROJECT.md](../PROJECT.md), frozen on 2026-10-23: look there when nothing here covers the question.

## When to write one

When you or MMagTech chose between real options and a later reader would ask why it is this way. Not for a bug fix, a choice with no alternative, research, a fault or a build log. Settings decisions stay in [docs/SETTINGS.md](../SETTINGS.md) and "Decided against" stays in [docs/ROADMAP.md](../ROADMAP.md); this folder is for the rest.

## The file

Named `YYYY-MM-DD-short-name.md`, at most 60 lines, in this form:

```
# The decision in a few words

- **Decided:** what, in one to three sentences.
- **Date:** YYYY-MM-DD
- **Why:** the reason a later reader needs.
- **Numbers:** the issues and pull requests, each with its title, or "none" for a decision made at the TV.
- **Replaces:** the decision it replaces, or "none".
```

A decision moved from docs/PROJECT.md names its old question number under Numbers, and the one-line pointer left in PROJECT.md names the new file.

A decision that no longer holds is rewritten or deleted in the same pull request (CLAUDE.md, rule 5), and its line in the index with it.

## Index

One line per file, under the area it belongs to, in the form `- [name](file.md): the decision in a few words.`

### Emulators and cores

- [when-an-emulator-pin-moves](2026-10-23-when-an-emulator-pin-moves.md): a pin moves only for a major feature, a bug or slowness we have seen, more games playing, a patch fixed upstream, or a move we do not choose, a security fix for any hole outside data can reach among them.
- [3ds-games-get-no-network](2026-10-20-3ds-games-get-no-network.md): a 3DS game never reaches a server named in the game; by a patch to Azahar until 2026-10-26, by the block for every emulator since.
- [emulators-get-no-network](2026-10-26-emulators-get-no-network.md): one block keeps every emulator off the network, inside the console's program by who asked and outside it by starting each with no network.
- [arcade-emulator-from-the-zip](2026-10-28-arcade-emulator-from-the-zip.md): an arcade game's emulator comes from its zip's name and files, in a fixed order, never from its folder; a Chihiro game's from its converted image's name and ID.
- [emulator-updates-and-saves](2026-10-28-emulator-updates-and-saves.md): every emulator update is taken to break saves and states, so it needs a reason, a run first and a changelog warning.
- [prebuilt-mame-core](2026-10-28-prebuilt-mame-core.md): MAME 0.289 is libretro's own build, the one core we do not build.
- [model-2-and-model-3](2026-10-28-model-2-and-model-3.md): Model 2 plays in sm2-emu and Model 3 in Supermodel, both built into the image.
- [model-3-net-board-linked-to-itself](2026-10-29-model-3-net-board-linked-to-itself.md): Model 3's net board is on, linked to itself, inside the empty network every emulator gets.
- [xbox-360-unreal-engine-3-fix](2026-11-01-xbox-360-unreal-engine-3-fix.md): every Xbox 360 game draws at the Xenos sample positions with the window offset in the viewport, so Unreal Engine 3 games lose their black patches.
- [dirt-devils-supermodel-patch](2026-11-01-dirt-devils-supermodel-patch.md): a patch to Supermodel runs a machine linked to itself as the only cabinet, so Dirt Devils plays.
- [chihiro-in-the-xemu-fork](2026-11-26-chihiro-in-the-xemu-fork.md): Chihiro plays in Tovarichtch's xemu fork, built here at a pin, one converted image per game, both BIOS zips for every game.
- [lindbergh-in-linux-loader](2026-11-26-lindbergh-in-linux-loader.md): Lindbergh plays in Linux Loader (its official AppImage until 2026-12-13), unpacked into the image with the image's libraries taken out, one settings file for every game, quit by its own ExitGame on Guide, each game a folder, zip or 7z fetched as one file; experimental.
- [linux-loader-games-at-normal-priority](2026-12-13-linux-loader-games-at-normal-priority.md): a thread a Linux Loader game asks for at real-time priority starts at normal priority, by the console's own preloaded library, which keeps itself in the preload list Linux Loader sets; no real-time rights.
- [linux-loader-from-aderumiers-fork](2026-12-13-linux-loader-from-aderumiers-fork.md): Linux Loader is aderumier's fork at a pinned release over the official AppImage's libraries; its new games come from RomM's TeknoParrot platform when they hold no `.windowsloader` file, read guns and pads by name, and run under each person's own layer.
- [triforce-in-dolphin](2026-12-15-triforce-in-dolphin.md): Triforce plays in the Dolphin core at its pin, its games picked by RomM's `triforce` folder, segaboot.gcm required and copied where the core reads it, its cards and board memory the save, no states, Test and Service kept from the pad.
- [triforce-patch-codes](2026-12-15-triforce-patch-codes.md): the two tested Mario Kart Arcade GP copies start with fan-made patch codes on, for everyone, as OnFrame patches the image carries; a planned exception to one rule for every game.
- [windows-arcade-in-windowsarcadeloader](2026-11-26-windows-arcade-in-windowsarcadeloader.md): Windows arcade boards play in windowsarcadeloader, built at a pin with GE-Proton beside it, each person's game under a layer of their own over the game's folder and the one Windows setup.
- [linux-arcade-files-from-the-admin](2026-12-13-linux-arcade-files-from-the-admin.md): PhysX and FMOD, which some Linux Loader games load, are never shipped; the library's owner packs them with CabinetOS's script into one file in RomM's TeknoParrot firmware; a game needing it with none says so, any other missing library goes to the log.
- [windows-files-from-the-admin](2026-11-26-windows-files-from-the-admin.md): the Windows files a Windows arcade game needs are never shipped or downloaded by the console; the library's owner packs them with CabinetOS's script and puts them in RomM's firmware.
- [windows-arcade-in-romms-teknoparrot-platform](2026-11-27-windows-arcade-in-romms-teknoparrot-platform.md): every Windows arcade game goes under RomM's own TeknoParrot platform, each a zip or 7z of its folder, in the Arcade tile, with the Windows files as that platform's firmware.
- [windowsarcadeloader-newest-release](2026-12-11-windowsarcadeloader-newest-release.md): Windows Arcade's loader moves to its newest release with the runner it names, run game by game on the old and new version first; a runner change refreshes each Windows setup.
- [wines-windows-files-labelled-in-the-image](2026-11-30-wines-windows-files-labelled-in-the-image.md): GE-Proton's Windows files are labelled `textrel_shlib_t` in the image, so Wine loads them from composefs `/usr`; nothing else is relabelled and Wine is never copied out.
- [ps3-filtering-as-the-game-asked](2026-11-06-ps3-filtering-as-the-game-asked.md): on PS3 the anisotropic filter is the game's own, not the forced 16x, and buffers up to 320 pixels stay unscaled, so Unreal Engine 3 games draw without red.
- [rpcs3-settings-database-snapshot](2026-11-06-rpcs3-settings-database-snapshot.md): the RPCS3 team's per-game settings ride in the image as a committed snapshot, refreshed by a tool only when RPCS3's pin moves, held to that pin by the build and CI, never fetched by the console or the build.
- [a-game-is-shown-in-its-emulators-shape](2026-11-23-a-game-is-shown-in-its-emulators-shape.md): a game is drawn, and every picture of it made, in the shape its emulator declares, a vertical arcade game's too.
- [a-state-is-a-whole-one](2026-11-25-a-state-is-a-whole-one.md): every core is told a state is a whole one, whatever it is for, and CPS3 states from before that are refused.
- [no-core-file-for-emulators](2026-11-22-no-core-file-for-emulators.md): an emulator run as a program leaves no core file when it crashes, so a crash as it closes sends the console straight back to Home.
- [pinball-on-the-vpx-10-9-beta](2026-12-07-pinball-on-the-vpx-10-9-beta.md): pinball tables play in Visual Pinball X 10.9.0's BGFX build, pinned to one beta build, not the stable 10.8, until 10.9.0 is released.
- [pinball-quality-at-1440-lines](2026-12-08-pinball-quality-at-1440-lines.md): a pinball table draws at 1080 lines at Performance and 1440 at Balanced and Quality, never 4K, with every effect at every level.
- [pinball-a-tables-own-memory-starts-a-new-player](2026-12-08-pinball-a-tables-own-memory-starts-a-new-player.md): a pinball table's own machine memory file, kept aside as its folder is unpacked, starts each new player with no Reset; a table that comes with none gets empty memory and a Reset.
- [pinball-a-machines-own-volume-is-the-players](2026-12-09-pinball-a-machines-own-volume-is-the-players.md): the console never changes a pinball machine's own volume or operator settings; a player does it with a keyboard, unsupported, and the wiki says how in a few lines.
- [no-rewind-for-openbor](2026-12-09-no-rewind-for-openbor.md): OpenBOR games have save states but no rewind, since AnyBOR's 64 MiB states leave the big games about 4 seconds of it.
- [a-refused-openbor-game-closes](2026-12-09-a-refused-openbor-game-closes.md): a game AnyBOR will not play is closed with "Couldn't start this game", known by AnyBOR's error line, checked at every pin.
- [cd-i-in-opencdi](2026-12-10-cd-i-in-opencdi.md): CD-i plays in OpenCDi, not same_cdi, with two patches of ours offered back: changing discs, and the PLAY CD-I click its own program makes.
- [cd-i-pal-or-ntsc-by-region](2026-12-10-cd-i-pal-or-ntsc-by-region.md): a CD-i game runs NTSC when RomM lists USA or Japan, PAL otherwise, never by its file name.
- [dolphin-remote-comes-back-on-a-press](2026-12-22-dolphin-remote-comes-back-on-a-press.md): one patch to Dolphin lets a button press bring back a real Wii Remote or board a game let go, as on a Wii.

### Controls

- [a-pads-battery-from-the-first-place-that-knows](2026-12-12-a-pads-battery-from-the-first-place-that-knows.md): a pad's battery comes from the kernel, then SDL, then bluez's Battery Service reading, asked once a minute only for a pad the first two have nothing for; UPower stays off.
- [wii-remote-outside-wii-games](2026-10-24-wii-remote-outside-wii-games.md): a Wii Remote starts only Wii games, holding HOME on one opens the pause menu in every game, and a game's line says *Needs a controller* when only Remotes are on.
- [wii-remote-games-grey-while-off](2026-12-04-wii-remote-games-grey-while-off.md): a Wii game that needs a Wii Remote is greyed whenever no Remote is on and lights up as one comes on, saying *Turn on a Wii Remote* or *Needs a Wii Remote*.
- [turn-controllers-on-before-play](2026-12-12-turn-controllers-on-before-play.md): a controller turned on after a game starts is not made to join it; the wiki tells players to turn every controller on before Play (#590).
- [the-left-stick-moves-a-naomi-lever](2026-12-12-the-left-stick-moves-a-naomi-lever.md): in Flycast, a port whose game declares a d-pad and no left-stick axis gets the stick as the d-pad past half travel, outside a light-gun game; Flycast is not patched (#675).
- [search-follows-the-tile](2026-12-04-search-follows-the-tile.md): Search finds a game its system's grid shows greyed, greyed and saying why, rather than leaving it out.
- [fight-stick-layout](2026-10-24-fight-stick-layout.md): the 8BitDo Arcade Stick over Bluetooth plays arcade games with a fixed fight-stick layout, and every other pad as before.
- [windows-arcade-pad-layout](2026-11-27-windows-arcade-pad-layout.md): in a Windows arcade game whose profile lays out no pad, a pad gets buttons 1 to 4 on A, B, X and Y and 5 to 8 on L1, R1, L2 and R2, as in the other arcade games; a known fight stick and a game's own layout are left as the loader has them.
- [four-player-adapters](2026-12-04-four-player-adapters.md): PS1, PS2, Saturn, SNES and NES take players 3 and 4 through their console's adapter only when a third player is seated as the game starts and no guitar or light gun is in it; otherwise nothing changes. Genesis too, but only for the games on a hand-kept list of tried cartridges.
- [four-player-adapters-in-remote-play](2026-12-17-four-player-adapters-in-remote-play.md): the adapter rule holds during a Remote Play stream as in the room, players in the order the device's Moonlight app gives them.
- [whoever-presses-play-leads](2026-12-05-whoever-presses-play-leads.md): the controller that starts a game is player 1 for it, trading with the old player 1, a guitar's start puts every guitar first, and the numbers go back after; no "Make player N" for controllers.
- [a-wii-remote-leads-too](2026-12-24-a-wii-remote-leads-too.md): a Wii Remote that presses Play is player 1 in a Wii game that also takes regular controllers, which follow it in their order; a game that takes one kind only is as before.
- [guitars-on-ps2-and-ps3](2026-11-20-guitars-on-ps2-and-ps3.md): a controller that says it is a guitar plays every PS2 and PS3 game as one, RPCS3's Rock Band guitar for every PS3 game but Guitar Hero III and Aerosmith, which get its Guitar Hero guitar, and every other system and pad as before.
- [dance-mats-told-by-what-they-say](2026-12-17-dance-mats-told-by-what-they-say.md): a controller that says it is a dance mat, or Konami's PS3 mat by its id, gets its arrows from its own raw report when that report is Konami's, so jumps reach PS1 and PS2 games, and Select held two seconds pauses.
- [hold-start-opens-arcade-settings](2026-10-25-hold-start-opens-arcade-settings.md): holding Start in an arcade game opens the emulator's own menu, never one of the console's.
- [home-light-gun-games-by-fingerprint](2026-11-28-home-light-gun-games-by-fingerprint.md): one list says which home games take a light gun, made from Batocera's list and the dump databases at pins, official releases only, and a game is known by its ROM's CRC, its disc's product code or its CD's data track, never by its name.
- [light-gun-rear-right-on-release](2026-11-27-light-gun-rear-right-on-release.md): a light gun's rear right button reaches a game as it is let go, a coin on a tap, and held a second it opens the pause menu and the game gets nothing.
- [no-crosshair-in-light-gun-games](2026-11-28-no-crosshair-in-light-gun-games.md): the console adds no crosshair to a light gun game and every emulator's own stays off, so each game looks as its cabinet did, its own cursor where it draws one.
- [light-gun-border-stays-for-the-game](2026-11-27-light-gun-border-stays-for-the-game.md): in a light-gun game the border goes up when a gun is in and stays until the game is left, so a gun dropping off USB never moves the picture.
- [light-guns-for-emulators-of-their-own](2026-11-28-light-guns-for-emulators-of-their-own.md): an emulator run as a program never gets the real guns: one that reads guns gets two virtual guns, one that reads only a pad gets each gun on its player's right stick, laid onto its picture by the console; gun 1 also presses player 1's controller.
- [light-gun-border-over-a-program](2026-11-28-light-gun-border-over-a-program.md): over an emulator of its own the border is the console's, around the whole screen over the program's picture, covering its edge; windowsarcadeloader draws its own with the picture inside it.
- [ps3-guns-as-playstation-move](2026-11-28-ps3-guns-as-playstation-move.md): a PS3 gun game a gun started gets each gun as a PlayStation Move in RPCS3, two players; RPCS3's GunCon 3 is not used, so a GunCon-3-only game is left off the list and plays with pads.
- [gun-games-drawn-flat](2026-11-28-gun-games-drawn-flat.md): in a light-gun game with a gun in, a screen look that bends the picture is drawn with its curve at zero, its scanlines kept, so shots land where the gun aims; every other game as chosen.
- [light-gun-camera-sets-itself](2026-11-28-light-gun-camera-sets-itself.md): the console keeps each gun's camera at the middle of the exposures its readings stayed on the screen at, swept from calibration and when the border keeps being lost in a game, per gun and TV, and set again after Sinden's software starts.
- [light-guns-numbered-as-controllers](2026-11-28-light-guns-numbered-as-controllers.md): gun 1 and gun 2 follow the controllers' rule with the controllers' own code, a lone gun outside a game gun 1, a swap kept while both stay in and not across a restart, and a gun back within 3 seconds never away.
- [light-gun-calibration-screen](2026-11-28-light-gun-calibration-screen.md): the calibration screen opens from Settings, and from the D-pad held left in a light-gun game, never in the menus, a hold anywhere else dropped; each gun's crosshair once Sinden's software aims it, then two named steps in order, the camera and then the aim, the hold opening at the aim.
- [light-gun-pump-is-the-second-button](2026-11-28-light-gun-pump-is-the-second-button.md): a light gun's pump is the game's second button in every emulator and never libretro's off-screen shot, which the MAMEs make a trigger pull; a game reloads by the trigger aimed off the picture.
- [mame-crosshair-off-in-the-games-settings](2026-11-28-mame-crosshair-off-in-the-games-settings.md): in a MAME 0.289 light-gun game every player's crosshair is turned off in the game's own MAME settings file before it loads, the rest of that file kept.
- [saturn-gun-games-show-the-whole-picture](2026-11-28-saturn-gun-games-show-the-whole-picture.md): a Saturn light-gun game shows all 240 lines, where Beetle Saturn's aim lands true; every other Saturn game keeps its default crop.
- [light-gun-port-from-the-core](2026-11-28-light-gun-port-from-the-core.md): a core that knows its gun games keeps its choice of port, FCEUmm's in every NES game and Genesis Plus GX's on a Genesis or Sega CD in a game a gun started; the gun answers where the core reads one.
- [master-system-light-phaser-port](2026-11-28-master-system-light-phaser-port.md): in a Master System game the home list names, gun 1's Light Phaser, once in, goes in port 1 and gun 2's in port 2 once gun 2's own trigger brings it in, with a pad in port 2 until then, which gun 1 and player 1's pad press.
- [light-gun-presses-the-pad-beside-it](2026-11-28-light-gun-presses-the-pad-beside-it.md): gun 1 presses the pad beside it with Start, Select and the D-pad, and a trigger-only gun's second and third buttons are that pad's B and A, the M.A.C.S. rifle's A and B.
- [ps2-gun-rear-right-is-the-calibration-shot](2026-11-28-ps2-gun-rear-right-is-the-calibration-shot.md): in a PS2 game played with a light gun as the GunCon 2, a tap of the rear right button is PCSX2's calibration shot, not Select, so the GunCon 2 calibration games open at start-up can be passed.
- [ps2-gun-game-drawn-by-the-console](2026-11-28-ps2-gun-game-drawn-by-the-console.md): a PS2 gun game a gun started is drawn by the console inside the border, PCSX2 held at 3x; started any other way it keeps PCSX2's own window.
- [home-guns-placed-by-who-starts](2026-11-29-home-guns-placed-by-who-starts.md): in a home light-gun game a gun's start has the guns in from the start; any other start keeps every controller in its port with no gun, and a gun comes in on its first trigger pull where its emulator takes one mid-game; on the 3DO the start orders the guns and the controllers; arcade games as before; in any game a gun takes the port of the pad beside gun 1 only on its own trigger, the Master System's gun 2 alone.
- [lindbergh-gun-start-is-action](2026-11-29-lindbergh-gun-start-is-action.md): in a Lindbergh light-gun game each gun's Start also presses its player's Action button, as Let's Go Jungle's own Start is its action button, since Start does nothing while a player plays and Action is asked for only then.
- [ps3-gun-answers-the-ps3s-boxes](2026-11-29-ps3-gun-answers-the-ps3s-boxes.md): in a PS3 light-gun game a gun started, with no controller seated, gun 1's front right also presses Cross on player 1's virtual controller, so the PS3's own boxes, which read a controller and never a Move, can be answered; with a controller seated, nothing changes.
- [stand-in-dualsense-id](2026-11-10-stand-in-dualsense-id.md): the controller the console gives Eden, Cemu and Vita3K is a stand-in DualSense Edge over USB, Sony's id and the console's name, so the kernel's own driver makes the sensor pair SDL needs; the console tells its stand-ins apart by name.
- [a-pad-without-sensors-gives-none](2026-11-11-a-pad-without-sensors-gives-none.md): a player whose controller has no motion sensors gets a stand-in on which the emulator finds none, so a Switch, Wii U or Vita game reads no tilt from it.
- [wii-u-and-vita-tilt-is-player-ones](2026-11-11-wii-u-and-vita-tilt-is-player-ones.md): in Wii U and Vita games only player 1's controller tilts the game, as on a GamePad or a Vita held by one person.
- [no-remapping](2026-09-26-no-remapping.md): no button remapping on any system but arcade games, which have Controls.
- [no-mapping-screen](2026-09-26-no-mapping-screen.md): nobody maps a controller; the image carries the community's controller list, and a missing pad is added to it.
- [arcade-controls](2026-10-25-arcade-controls.md): an arcade game's pause menu has a Controls row that moves its buttons, per game, kind of controller and person.
- [model-2-and-model-3-controls](2026-10-30-model-2-and-model-3-controls.md): Model 2 and Model 3 games with buttons have Controls, numbered from their emulator's list, played from the next start.
- [rewind-only-with-shortcuts](2026-10-29-rewind-only-with-shortcuts.md): a game keeps a rewind history only while In-game shortcuts are on, and rewind has no switch of its own.
- [ds-3ds-screen-view](2026-10-26-ds-3ds-screen-view.md): L3 shows a DS or 3DS game's top screen alone, the bottom alone, then both, and the DS's lid moves to R2.
- [controls-guide-is-a-pdf](2026-10-27-controls-guide-is-a-pdf.md): the printable one-page controls guide is a PDF on the wiki, made from an HTML file beside it.
- [instruction-booklet-is-a-pdf](2026-12-06-instruction-booklet-is-a-pdf.md): the instruction booklet is a dark PDF on the wiki for reading on screens, made from an HTML file beside it, each page linking to its wiki page.
- [a-wake-is-not-a-choice](2026-10-27-a-wake-is-not-a-choice.md): the presses that come with a wake do nothing in a menu: the first on a dimmed screen, and every press for 3 seconds after the screen was off, after Sleep and after a device starts streaming.
- [wii-played-with-wii-remotes](2026-10-22-wii-played-with-wii-remotes.md): Wii games are played with Wii Remotes, the TechKen copies officially; no gyro stands in, and Wii gun games use the Remotes' pointer.
- [the-balance-board-is-not-a-player](2026-12-21-the-balance-board-is-not-a-player.md): a real Wii Balance Board goes through the Wii bridge and pairs where Remotes do, but is no player, does nothing in the menus and greys or un-greys no game.
- [wii-u-reported-bugs-only](2026-10-22-wii-u-reported-bugs-only.md): player 1 is the GamePad in every Wii U game, and Wii U work goes no further than a reported bug.
- [cd-i-buttons-on-a-and-b](2026-12-10-cd-i-buttons-on-a-and-b.md): the CD-i's buttons 1 and 2 are A and B, X both, by a swap in the console, not a patch.

### Sound and display

- [ps2-widescreen-from-pcsx2s-patches](2026-10-02-ps2-widescreen-from-pcsx2s-patches.md): PCSX2's own widescreen and no-interlacing patches ship on, each only in a game that has one, as the PCSX2 team curates them; no other system's widescreen hacks.
- [ps2-widescreen-row](2026-10-12-ps2-widescreen-row.md): a PS2 game with a widescreen patch gets Widescreen: On / Off in the pause menu, kept per game, from the next start; no list of good and bad patches.
- [no-widescreen-in-guncon-2-games](2026-11-28-no-widescreen-in-guncon-2-games.md): a GunCon 2 game never gets PCSX2's widescreen patch nor the row, since the patch widens the picture and not the game's hit test.
- [sound-themes](2026-12-04-sound-themes.md): a Sounds row offers Clicks or one of five themes that play a tune per screen, each person's like Color, and Sound is a Settings category of its own.
- [one-sound-rule](2026-11-04-one-sound-rule.md): the screen the picture is on plays the sound, an output that reports a plug takes over, nothing else; one script reads what each output reports, on every PC.
- [sound-backup-output](2026-10-26-sound-backup-output.md): the image starts pipewire-pulse at login, so a backup output catches the console's sound while the TV's is gone.
- [games-draw-on-the-screens-gpu](2026-11-06-games-draw-on-the-screens-gpu.md): on a PC with two GPUs, games draw on the one the screen is on, matched by device UUID; one GPU is unchanged; the old order is the fallback.
- [glow-always-on-at-strong](2026-10-04-glow-always-on-at-strong.md): the glow in the bars around a game is always on at Strong, with no setting.
- [a-look-gets-the-picture-at-its-size](2026-11-28-a-look-gets-the-picture-at-its-size.md): a screen look is never handed a picture larger than the space it draws into; a side that would shrink is made that size first, by the Plain look's own scaling, and a side drawn larger is left as it comes.
- [an-untouched-stream-ends-mid-game](2026-12-18-an-untouched-stream-ends-mid-game.md): while a device streams, a running game is timed as a menu, so a stream with no press for the screen-off time ends even mid-game and the game waits paused; several devices at once stay unofficial.
- [steam-settings-are-honoured](2026-10-12-steam-settings-are-honoured.md): a mode chosen inside Steam is Steam's; a Steam display fault is fixed by making that mode work, never by taking the choice away.

### LinkUp

- [linkup-streams-the-game](2026-11-02-linkup-streams-the-game.md): a friend plays by streaming, with GStreamer's webrtcbin fed by LinkUp's own capture, not by an emulator's netplay or Remote Play.
- [linkup-built-whole](2026-11-02-linkup-built-whole.md): LinkUp is designed, built and tested as one piece and ships once, in its final form.
- [linkup-needs-romm](2026-11-03-linkup-needs-romm.md): both consoles need a RomM server, theirs or a shared one, and LinkUp is greyed while the console cannot reach it.
- [linkup-own-program-and-hard-off](2026-11-03-linkup-own-program-and-hard-off.md): LinkUp is a program of its own, off on every new console, and a firewall table of its own blocks it while it is off.
- [linkup-self-run-server](2026-11-03-linkup-self-run-server.md): the server is a container anyone runs, from a repository of its own; the project runs no service.
- [linkup-server-in-go-with-pion](2026-11-03-linkup-server-in-go-with-pion.md): the server is one small Go program with Pion's relay inside, in a nearly empty container, and not coturn.
- [linkup-one-person-on-every-console](2026-11-12-linkup-one-person-on-every-console.md): a console has one server, set by the admin; a RomM account is one person on every console, with one code that never expires, the owner looks after people, a knock rings the console used last, and Offline chosen holds on all.
- [linkup-servers-link-two-accounts](2026-11-03-linkup-servers-link-two-accounts.md): linking two servers connects the two accounts picked and nobody else, with no chain to a third.
- [linkup-pairing-by-the-owners-code](2026-11-03-linkup-pairing-by-the-owners-code.md): the owner makes a code that becomes the person's own once used, or stops after 7 days unused; each side proves it with a slow hash and the code never travels.
- [linkup-change-server](2026-11-08-linkup-change-server.md): Change server with another server's address asks for that server's code, and the old server stays until it pairs.
- [linkup-pin-guards-what-is-new](2026-11-03-linkup-pin-guards-what-is-new.md): with a PIN set, turning LinkUp on, changing the server and Leave ask for it, and playing with friends asks nothing.
- [linkup-works-like-a-friends-house](2026-11-04-linkup-works-like-a-friends-house.md): a game starts by inviting an Online friend and waiting for them to join, and the console never chases anyone.
- [linkup-friend-sees-only-the-game](2026-11-04-linkup-friend-sees-only-the-game.md): the friend sees only the game and "Waiting for" the host whenever the host's console shows anything else.
- [linkup-friend-is-player-two](2026-11-04-linkup-friend-is-player-two.md): the friend is always player two with no third seat, and the game, its saves and its achievements stay the host's.
- [linkup-no-voice-chat](2026-11-04-linkup-no-voice-chat.md): LinkUp has no voice chat, ever.
- [linkup-one-at-a-time-with-remote-play](2026-11-04-linkup-one-at-a-time-with-remote-play.md): Sunshine is stopped for the length of a LinkUp session, and friends grey during a Remote Play stream.
- [linkup-pause-and-drops](2026-11-05-linkup-pause-and-drops.md): either console's pause stops the game for both, and a drop over about 2 seconds pauses it with "Reconnecting".
- [linkup-session-outlives-a-game](2026-11-05-linkup-session-outlives-a-game.md): quitting a game keeps the session for the next one, and a friend leaving ends it.
- [linkup-idle-time](2026-11-02-linkup-idle-time.md): after 10 minutes with no press the game pauses on both screens, and 15 more end the session.
- [linkup-game-list](2026-11-05-linkup-game-list.md): the list leaves out games a friend cannot play, and one-player games stay.
- [linkup-status](2026-11-05-linkup-status.md): Status is each account's, on every console it signs in on, and a console also says Offline after 15 minutes with no press, with the screen off, asleep or in Steam.
- [linkup-friends-list](2026-11-05-linkup-friends-list.md): friends are ordered by status, each has a colour worked out from their name, and the empty screen stays.
- [linkup-where-it-lives](2026-11-05-linkup-where-it-lives.md): a top-bar screen and rows in Settings' Streaming section, and while LinkUp is off only its switch shows.
- [linkup-versions-and-the-pinned-server](2026-11-04-linkup-versions-and-the-pinned-server.md): the protocol only adds, a console names who is behind, no update is forced, and CI runs against one pinned server image.
- [linkup-paths-tried-together](2026-11-03-linkup-paths-tried-together.md): IPv6, a reachable port, hole punching and the relay are tried together by ICE, and a player never picks one.
- [linkup-direct-game-shows-addresses](2026-11-05-linkup-direct-game-shows-addresses.md): everything is encrypted, a direct game shows each console the other's address, and the server never learns what anyone plays.
- [linkup-ports-mapped-by-the-program](2026-11-04-linkup-ports-mapped-by-the-program.md): the program maps its own port with a lease it renews, libnice's UPnP is off, and the ICE agent keeps to fixed ports.
- [linkup-stun-in-the-container](2026-11-03-linkup-stun-in-the-container.md): the STUN list lives in the server, Cloudflare then Google by default, in an order the owner sets.
- [linkup-relay-in-the-container](2026-11-03-linkup-relay-in-the-container.md): the relay is a program in the server, off until the owner turns it on, and it is the answer for carrier-grade NAT.
- [linkup-any-network](2026-11-03-linkup-any-network.md): LinkUp works over any network and is built around none, with nothing built or promised for Tailscale or WireGuard.
- [linkup-h265-up-to-1080p](2026-11-02-linkup-h265-up-to-1080p.md): the picture is H.265 at the host's own size up to 1080p, with H.264 as the fallback.
- [linkup-one-bitrate-rule](2026-11-03-linkup-one-bitrate-rule.md): one rule for every game, a steady bitrate up to 18 Mbit/s with a quality floor, and no tiers by system.
- [linkup-picture-floor](2026-11-07-linkup-picture-floor.md): a LinkUp picture never goes below 720p at 3.5 Mbit/s; below that both consoles say *Slow connection* and the game carries on.
- [linkup-friends-picture-in-opengl](2026-11-05-linkup-friends-picture-in-opengl.md): the friend's picture is drawn with OpenGL, because Vulkan costs 20 to 40 ms more delay to be as smooth; emulators keep Vulkan.
- [linkup-friend-draws-the-glow](2026-11-10-linkup-friend-draws-the-glow.md): the host says where its game sits, and the friend's console draws black bars and the glow around it over the stream's.
- [linkup-friend-sound-queue](2026-11-08-linkup-friend-sound-queue.md): a friend plays the sound from LinkUp's own queue at the host's pace, keeping 40 ms, more after a Wi-Fi stall, at most 100.
- [linkup-host-sound-through-pulse](2026-11-08-linkup-host-sound-through-pulse.md): a host captures its sound with pulsesrc, because pipewiresrc lost more and more of it on the mini PC.
- [linkup-server-small-surface](2026-11-03-linkup-server-small-surface.md): the server holds no logins and has no public page, runs without admin rights, and its worst case cannot reach anyone's RomM.
- [linkup-server-log-without-names](2026-11-03-linkup-server-log-without-names.md): the server's log is a capped file in its data folder and never holds codes, keys, addresses, usernames or game titles.
- [linkup-admin-page](2026-11-06-linkup-admin-page.md): the admin page has no setup code, a layout for phones and for computers, CabinetOS's look with four themes, and Copy as its only button.
- [linkup-first-run-by-home-name](2026-11-09-linkup-first-run-by-home-name.md): until a password is set, a server's admin page opens only by an address or a home name, so a stray web page cannot claim a new server.

### RomM and the library

- [arcade-discs-one-folder](2026-10-28-arcade-discs-one-folder.md): an arcade game with a disc is one folder with its CHD at the top, the only layout RomM documents.
- [arcade-sets-non-merged](2026-09-27-arcade-sets-non-merged.md): arcade sets are non-merged, for every emulator.
- [one-arcade-tile](2026-10-29-one-arcade-tile.md): every arcade folder is one Library tile, Arcade, whose grid names each game's folder; everywhere else an arcade game's system is Arcade.
- [recent-is-always-full](2026-12-28-recent-is-always-full.md): Home's Recent never shows a gap: enough older games are read ahead that one is there the moment another can't be played.
- [library-keeps-up-with-romm](2026-11-23-library-keeps-up-with-romm.md): Home and the Library ask RomM again as they come into view or somebody presses there, at most once a minute, and change in place.
- [romm-owns-management](2026-10-21-romm-owns-management.md): the console uses what RomM offers and never manages it: no gallery, list or manager of its own.
- [game-gone-from-romm](2026-11-01-game-gone-from-romm.md): a game deleted in RomM leaves the console at the next start with the server there, a played copy or a download, with its saves, states and screenshots.
- [one-download-or-one-game-at-a-time](2026-11-09-one-download-or-one-game-at-a-time.md): the console does one download or one game at a time, no queue, no download behind a game and none pausing for one; Stop on the row gets the console back.
- [installed-games-download-only-the-game](2026-11-25-installed-games-download-only-the-game.md): a PS3, Vita or original Xbox game downloads the files RomM marks as the game, as every other system does, and a PS3 game its updates and DLC too.
- [updates-newest-and-every-dlc](2026-12-04-updates-newest-and-every-dlc.md): a Switch, PS3, PS4 or Xbox 360 game uses the newest update and every DLC in RomM's `update/` and `dlc/`, picked by the console from inside each file, with no setting; what is left out goes to the log and the report, never the screen.
- [no-nsz-updates](2026-12-04-no-nsz-updates.md): a Switch update or DLC is used only as `.nsp` or `.xci`; an `.nsz` is left out and logged.
- [ps4-games-are-zar-only](2026-12-28-ps4-games-are-zar-only.md): a PS4 game, its update and its DLC are each a `.zar`, read as it is; no `.pkg`, zip or folder, and nothing unpacked.
- [ps3-reinstall-when-an-update-leaves](2026-12-04-ps3-reinstall-when-an-update-leaves.md): a PS3 game whose installed update or DLC left RomM is installed again from what RomM lists now, the disc image, saves and licences kept.
- [switch-updates-in-their-own-folders](2026-12-05-switch-updates-in-their-own-folders.md): the wiki recommends a Switch game's updates and DLC as their own files, not a bundle, because a replaced bundle loses the game's save channel.
- [cache-keeps-room-for-saves-and-updates](2026-11-30-cache-keeps-room-for-saves-and-updates.md): every step that writes a game clears the cache down to the save floor and system reserve on the console's own drive (the save floor alone on a games drive, which a keep is held to too), and an update does before it downloads; *Not enough space* only when the step itself does not fit; Download counts what a game unpacks to.
- [power-cut-caught-at-the-next-start](2026-11-14-power-cut-caught-at-the-next-start.md): a game starts at once after a download, unpacking or install; what its drive may not have yet is listed on the console's own drive and fetched again at its next start after a power cut.
- [save-channels](2026-11-15-save-channels.md): saves and states live in RomM's save channels; a game starts from the newest save from any device, the one made later goes on top, nothing is deleted on RomM, and the console builds no converter of its own.
- [follow-romm-and-sigil-docs](2026-11-17-follow-romm-and-sigil-docs.md): every save that leaves or reaches the console follows RomM's and Sigil's documentation; other apps are only tested against, and a gap in Sigil is closed in Sigil.
- [romm-converts-saves](2026-11-20-romm-converts-saves.md): RomM converts another app's save for the console for every system but Switch, which the console converts itself with a pinned Sigil; the console writes nothing about a game to RomM.
- [kinect-games-in-a-second-xenia](2026-12-25-kinect-games-in-a-second-xenia.md): Xbox 360 games marked as needing a Kinect play in the Kinect build of Xenia beside the ordinary one, greyed without a Kinect; the Kinect and the light guns take turns; saves under `xenia`, never converted; faces never leave the console.
- [everyone-in-a-kinect-game](2026-12-25-everyone-in-a-kinect-game.md): everyone with an account is in a Kinect game's list of names, no PIN asked, each with their own avatar and save, sent to their own account; anybody else is a guest and nothing is kept; the avatar comes from the Avatar Editor's save.
- [sigil-says-where-a-save-belongs](2026-12-24-sigil-says-where-a-save-belongs.md): which folder or name a game's save goes under is read off the game's file by Sigil, never assumed for a system or kept as a list of games.
- [sigil-pin-follows-romm](2026-11-22-sigil-pin-follows-romm.md): the console builds in the Sigil commit the RomM release it needs builds in, moving with that release or ahead of it only for one of the five pin reasons.
- [arcade-saves-cabinetos-only](2026-11-20-arcade-saves-cabinetos-only.md): an arcade game takes no other app's save, whichever emulator it names; saves between CabinetOS consoles travel as before.
- [an-arcade-boards-save-picture-as-it-is-left](2026-11-29-an-arcade-boards-save-picture-as-it-is-left.md): the save's picture of a Lindbergh, Chihiro or Windows arcade game is taken as the game is left, never while it plays, since the board writes its memory with nobody saving.
- [arcade-saves-in-romms-form](2026-11-25-arcade-saves-in-romms-form.md): every file of an arcade game's save goes to RomM, the board's memory, the high scores and a player's card, in RomM's and Sigil's form; settings and hard disks stay.
- [another-apps-blank-card-is-no-save](2026-11-22-another-apps-blank-card-is-no-save.md): another app's save that RomM says holds none of the game's saves, such as a blank memory card, is no save: the console starts from its own, says nothing, and saves on top of it.
- [another-apps-battery-fits-the-emulator](2026-11-22-another-apps-battery-fits-the-emulator.md): another app's battery save is used when it is no longer than the emulator's battery as the game starts, the rest left blank; a longer one is refused.
- [other-apps-saves-outside-channels](2026-11-20-other-apps-saves-outside-channels.md): another app's save in no channel stays on RomM as it is; the console copies nothing into a channel.
- [owed-saves-go-with-their-owners-login](2026-12-18-owed-saves-go-with-their-owners-login.md): what the console owes RomM is sent for everyone on it, each with their own login, whoever is signed in; switching person no longer waits for an upload.
- [tokens-owed-a-revoke](2026-11-22-tokens-owed-a-revoke.md): a token the console is done with is owed a revoke on the disk and revokes itself once nothing uses it; Sign out gives each one try.
- [channels-on-every-file](2026-11-20-channels-on-every-file.md): a game's channels are listed on every one of its files in one request, a push names its channel's own file, and RomM's file for new channels is used only for a new one.
- [a-channel-on-no-file-is-left](2026-12-14-a-channel-on-no-file-is-left.md): a save channel RomM lists on none of the game's files (its file changed in RomM) is left; the next save goes into the person's own channel of that name on the game's files now, as RomM's web player does.
- [a-press-writes-off-the-frame-thread](2026-11-24-a-press-writes-off-the-frame-thread.md): Save state and Screenshot take the state and the frame, and workers write the files, the picture and the marker while the game runs; said once on the drive, finished as the game is left.
- [every-image-format-romm-accepts](2026-10-13-every-image-format-romm-accepts.md): the console shows every image format RomM accepts, checked again when RomM updates.
- [ask-romm-only-for-small-gaps](2026-10-14-ask-romm-only-for-small-gaps.md): when RomM almost has what a feature needs, RomM is asked and that piece waits; no stand-in, and no new features asked of RomM.
- [offline-is-for-a-down-server](2026-11-14-offline-is-for-a-down-server.md): offline is for a server that is down and for games downloaded ahead; browsing the rest of the library away from home is not a goal.
- [the-console-never-alters-the-library](2026-11-20-the-console-never-alters-the-library.md): the console asks RomM for no write access to the library and never for `me.write`; it changes only a person's own data.
- [a-library-outside-romms-docs](2026-11-25-a-library-outside-romms-docs.md): a library laid out outside RomM's documentation is not accounted for; RomM's own mark on a file settles what it is.
- [romm-converts-what-we-cannot-open](2026-12-23-romm-converts-what-we-cannot-open.md): a game in a format no emulator here opens comes down converted by RomM, from one list; one it cannot convert is greyed with the reason, never hidden; nothing is converted to save space, and the library is never changed.
- [states-on-gamecube-wii-and-ps2](2026-12-23-states-on-gamecube-wii-and-ps2.md): save states on all three, with a warning that an update can break one, no rewind, no fast forward, and a GameCube state's own disc put in first.
- [resume-from-the-newest-state](2026-11-26-resume-from-the-newest-state.md): Resume starts a game from its newest state, on CabinetOS and Cabinet Go alike.
- [file-names-read-as-utf-8](2026-12-14-file-names-read-as-utf-8.md): the whole program reads file names as UTF-8 (LC_CTYPE alone), so every archive's names outside ASCII unpack, and nothing else of the locale changes.

### Screens and settings

- [sharp-covers-made-to-tile-size](2026-12-06-sharp-covers-made-to-tile-size.md): shelves, grids and Search draw the large cover shrunk to tile size and fetched ahead, with no soft stand-in; a blank tile is the theme's colour with the game's name when it has no cover; covers stay under 1 GB on the drive while the console runs.
- [focused-game-names-its-system](2026-10-25-focused-game-names-its-system.md): the focused game's line names its system on Home, in a collection and in Search, and not in a system's own grid.
- [keyboard-field-above-the-digits](2026-11-08-keyboard-field-above-the-digits.md): Up from the digits moves into the field on every on-screen keyboard, where a cursor moves; on Search, Up from the field goes to the results.
- [back-to-search-as-it-was-left](2026-12-14-back-to-search-as-it-was-left.md): B from a game's page opened from Search comes back to the results on that game, the keyboard below with what was typed.
- [keyboard-shift-by-presses](2026-11-08-keyboard-shift-by-presses.md): Shift is off, one capital, then capitals locked, a press each with no timing; the key reads abc, Abc or ABC underlined.
- [no-ui-for-the-few](2026-10-13-no-ui-for-the-few.md): an option only a few players would use never goes on Home, a grid or a game's page.
- [stop-a-download-from-its-row](2026-11-06-stop-a-download-from-its-row.md): A on the row that is filling asks "Stop downloading?", Continue focused; no other button stops a download.
- [tailscale-own-switch](2026-11-15-tailscale-own-switch.md): Tailscale is its own switch in Network, apart from Remote Play, and runs whenever it is on; the update turns off a Tailscale whose row read Off.
- [game-events](2026-11-15-game-events.md): the console sends what is happening in a game to one app at home, at an address the owner types and only while it is on their own network, and that app does the rest; no Discord, switches or QR code on the console.
- [grids-and-search-glide](2026-12-04-grids-and-search-glide.md): a grid of games and Search's results glide as their games move, a grid's covers sliding across rows, and every glide takes 0.52 s.
- [settings-rows-glide](2026-11-28-settings-rows-glide.md): a Settings row or a panel's answer that comes or goes glides as Home's rows do, what stayed sliding and what came or went fading, the rows above a change in Settings never moving and a panel growing about its middle.
- [several-people-share-a-console](2026-11-03-several-people-share-a-console.md): a console is shared by a household; choices include playful ones, and any account that is not the owner's is treated as a child's.
- [kept-mark-is-a-corner-tab](2026-12-04-kept-mark-is-a-corner-tab.md): a downloaded game is marked by a cyan tab in its cover's top-right corner, 80% opaque with a soft shadow, growing with a focused cover.
- [library-keeps-its-grid-across-tabs](2026-12-04-library-keeps-its-grid-across-tabs.md): a grid left with L1, R1 or the bar opens again on the same game; Back, choosing Library again, an account switch and a restart forget it.
- [dark-turns-every-surface-down](2026-12-04-dark-turns-every-surface-down.md): in Dark every white surface on every screen is drawn at 55% of its Standard strength by one rule; text, covers, the focus rim and the boxes on panels keep theirs.
- [focus-fades-out-keys-snap](2026-12-04-focus-fades-out-keys-snap.md): what focus leaves fades out on every screen, the PIN pad's and keyboard's keys snap, and the top bar's selected pill is white 40%.
- [every-list-glides-as-it-scrolls](2026-12-05-every-list-glides-as-it-scrolls.md): every list longer than its window glides a row as focus moves and is cut at its window's ends; the pop-up panels, Downloads and first-time setup's lists no longer jump.
- [a-focused-tile-grows-as-it-is](2026-12-15-a-focused-tile-grows-as-it-is.md): a tile or cover growing on focus keeps its words' layout from rest and grows them smoothly, made at the focused size and shrunk on the way.
- [hide-a-system](2026-12-25-hide-a-system.md): Y on a system in the Library hides it for that person on that console, with no PIN, always by hand; Settings, System brings it back; collections count exactly what is left.
- [whos-playing-pins-and-guest](2026-12-25-whos-playing-pins-and-guest.md): with two names or more the console asks who is playing at start, after Sleep and after the screen was off; anyone can set their own PIN, one published code clears a forgotten one, and one Guest keeps everything on the console.

### The image and updates

- [no-help-pages](2026-11-04-no-help-pages.md): the image carries no manual pages and no job rebuilding their index, since nothing on a console reads them.
- [access-password-is-the-admin-password](2026-11-01-access-password-is-the-admin-password.md): File access and Developer access share one password that is also the console user's admin password, readable by the console's own programs; accepted for now.
- [sinden-software-in-the-image](2026-11-02-sinden-software-in-the-image.md): Sinden's light-gun software ships in the image with Sinden's permission, and source Sinden sends for its camera library is never shared.
- [one-sinden-copy-per-gun](2026-11-27-one-sinden-copy-per-gun.md): each Sinden gun gets its own copy of Sinden's software, stopped with the gun's serial port, in a world holding only that gun and its own camera, so every gun is Sinden's gun 1, whatever is plugged in later; a copy not streaming from its camera is started again.
- [recoil-shortcut-left-to-sinden](2026-11-29-recoil-shortcut-left-to-sinden.md): with Recoil off, Sinden's own shortcut, the D-pad held up five seconds, still turns recoil on in a game until it ends; the console does not undo it, and the wiki says so.
- [sinden-runs-only-while-aimed](2026-11-28-sinden-runs-only-while-aimed.md): each gun's copy of Sinden's software runs only while a light-gun game or the calibration screen wants its aim, and whenever what the console wants loaded into the gun changes (the gun coming, the Recoil switch) until its camera streams, started and stopped by the console, and a gun is taken as not aimed until its camera streams; the D-pad hold opens calibration only in a light-gun game, where Sinden's software runs.
- [first-time-setup-in-the-os](2026-11-03-first-time-setup-in-the-os.md): the account and the update source are the image's, not the installer's, so the ISO and a disk image share one copy; a new console follows `latest`, signed, and one that updated is never moved.
- [running-from-a-usb-drive](2026-11-03-running-from-a-usb-drive.md): a portable install hides the PC's own drives through udisks, fills its USB drive at its first start, asks the time zone on first run's first screen, and keeps the PC's clock in local time as Windows does.
- [portable-disk-image](2026-11-03-portable-disk-image.md): the file a tester writes is one `.img.xz`, cut to what it holds after the builder, booting as an ISO install does, adding nothing to the PC's boot list, and booted by CI before a run can pass.
- [portable-first-start](2026-11-04-portable-first-start.md): what a first start would write on a USB stick is done when the file is made, or waits: the boot setting, the update source, the filesystem's layout, and the emulators, 15 minutes in at idle priority; the log stays on.
- [portable-for-others-as-an-alpha](2026-11-04-portable-for-others-as-an-alpha.md): anyone may try the portable install from its wiki page, which calls it an alpha and lists what has and has not been tried.
- [portable-secure-boot](2026-11-04-portable-secure-boot.md): with Secure Boot on, a portable drive brings up shim's key screen by itself and the tester enrols the key once per PC; nobody is asked to change Secure Boot, and everybody is told to save their BitLocker key first.
- [wifi-scans-and-power-saving](2026-11-08-wifi-scans-and-power-saving.md): Wi-Fi scans only when the signal drops below -70 dBm, then every 6 minutes, in place of NetworkManager's every 5 minutes on a home with two access points; Wi-Fi power saving is off.
- [romm-version-needed](2026-11-17-romm-version-needed.md): the console needs the RomM the wiki names, or newer; an update that needs a newer one waits, Download greyed out, until the server is updated.
- [roll-back-and-the-boot-menu](2026-12-22-roll-back-and-the-boot-menu.md): Settings rolls back to the version before, only an older one that has this too, and never offers the version left again; the boot menu shows only after a start that went wrong.
- [other-hardware-runs-from-a-fork](2026-12-19-other-hardware-runs-from-a-fork.md): CabinetOS stays one image for AMD Radeon; other hardware runs from a person's own fork with the fork kit, starting from Bazzite's own image of their choice, never in the image, saying nothing about any hardware, theirs to host and support, open to endorsement by the checker.

### Building and checking

- [installer-iso-repacked](2026-11-02-installer-iso-repacked.md): the installer ISO is repacked after the builder, for CabinetOS's boot menu and look, with nothing the builder made rebuilt.
- [portable-download](2026-11-05-portable-download.md): the portable's download is the file from a finished run, which was tried, not a new build; it sits beside the ISO on R2 for about 4 cents a month.
- [scheduled-checks-monthly](2026-11-10-scheduled-checks-monthly.md): Steam's spare is checked on the 1st of each month with the Bazzite base, not every Monday.
- [flathub-pins-held-and-watched](2026-11-10-flathub-pins-held-and-watched.md): every console ends with exactly the Flathub builds pinned, Flathub's Mesa included, and a monthly check fails while a pin is near the end of what Flathub keeps.
- [when-the-downloads-are-cut](2026-11-12-when-the-downloads-are-cut.md): the ISO and the portable are cut again together after each month's base update, and at once for a fix to the installer, first run or privacy, each published by hand from the run that was checked.
- [a-release-page-per-download](2026-11-13-a-release-page-per-download.md): each cut of the downloads gets a GitHub release page for the version the ISO installs, tagged at its image's commit, linking the SHA-256 rather than typing it.
- [controller-list-on-report](2026-11-14-controller-list-on-report.md): the controller list is updated to the community's newest by hand, when a player reports a pad the console does not know, not on a schedule.
- [romm-api-checked-against-a-copy](2026-11-22-romm-api-checked-against-a-copy.md): what the client sends and reads is a list, held on every pull request to a cut copy of RomM's own API description at the tested release, and each month to RomM's newest.
- [memory-check-on-testing-pushes](2026-11-22-memory-check-on-testing-pushes.md): the self-tests run under AddressSanitizer on each push to testing, beside the image build, never on pull requests, with its library added in the job and not to the builder's recipe.
- [a-files-length-is-not-the-test](2026-11-15-a-files-length-is-not-the-test.md): a file is judged by whether it does one job, not by its length; no new line-count threshold.
- [a-test-moves-when-it-crowds-its-file](2026-12-12-a-test-moves-when-it-crowds-its-file.md): a self-test stays in its feature's file until it gets in the way of reading it, or sits away from what it checks, then moves to `<feature>_test.cpp`.

### How we work

- [comments-and-docs-held-by-a-check](2026-11-03-comments-and-docs-held-by-a-check.md): comments and docs are kept true by a CI check on what each pull request touches and a read-only skill, not by a new rule.
- [declined-patch-gets-no-issue](2026-11-01-declined-patch-gets-no-issue.md): a patch upstream declined, or one for no upstream fault, has no open issue; its row in docs/reference/other-projects.md, its decision file and its recipe are its record.
- [unanswered-patch-report-closes-its-issue](2026-12-13-unanswered-patch-report-closes-its-issue.md): a patch's issue also closes when its upstream report has gone a month with no answer; the report stays on the upstream checks' list through its row.
- [wiki-side-list-groups](2026-12-28-wiki-side-list-groups.md): the wiki's side list has seven groups, each with one rule for what goes in it, all open to start with and closed by a click.
- [a-system-gets-its-own-wiki-page](2026-12-09-a-system-gets-its-own-wiki-page.md): a system gets a wiki page of its own only when it needs more than its row on the systems page; today the three arcade pages, Pinball and OpenBOR, never a page for each system.
- [an-alpha-may-break-a-setup](2026-10-24-an-alpha-may-break-a-setup.md): while CabinetOS is an alpha, a cleaner design may break existing setups, named once in the pull request and the changelog.
- [a-feature-ships-whole](2026-11-03-a-feature-ships-whole.md): each piece of a feature is in or out, never "later", and docs never call a shipped thing new or a first version.
- [read-by-job](2026-12-08-read-by-job.md): sessions read the every-session list and their job's row in CLAUDE.md, not whole files; look-up lists live in docs/reference/.
- [planning-ends-with-a-build-brief](2026-12-08-planning-ends-with-a-build-brief.md): work planned in one session and built in another ends with a build brief per phase, which the build session reads instead of the issue thread.
