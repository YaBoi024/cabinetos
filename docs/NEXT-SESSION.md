# Next session

Every session: what CLAUDE.md's "Read first" names for its job, or the build brief if it has one.
`docs/decisions/` is what is decided and why, one small file each, with an
index; `docs/PROJECT.md` is the older record, frozen on 2026-10-23: look up
the question in hand (its index, at the top, gives every section and
numbered question with where it ended), never read it through. Name every
issue and pull request by
its title as well as its number, every time. Replies to reporters are in
MMagTech's voice ("I"), ask them to test, and never claim a fix nobody
reproduced. RomM's documentation together with RomM's behaviour is the
source of truth for anything on RomM's data.

## Where things stand

**2026-11-27.** The newest release is 2026.11.13.2. The last image with a
change a player can see is 2026.11.28: #764, "Arcade: Windows arcade board
games play in windowsarcadeloader (#762)", which closed #762. Read the newest
image from the registry, not from here. Its room checks came from a read of
every route's ask before a download; what that read found and this change
did not close is #766, "A full drive leaves no room for saves, save states
or a system update", #767, "A game kept as a zip inside a folder unpacks
without asking for room", #768, "Xbox: a full disc dump is cut down without
asking for room" and #769, "Download chooses a drive by a zipped game's zip
size, not by what it unpacks to". When windowsarcadeloader's pin or its
runner (GE-Proton) next moves, run the
image's install script as root in a container before the testing push
(the first testing image for #764 stopped there twice). The day before,
2026.11.26.4: #759, "Arcade: Sega Lindbergh games play in Linux Loader
(#620)", which closed #620. Before it, the same day, #756, "Arcade:
Sega Chihiro games play in xemu-chihiro (#619)" (2026.11.26.3), which closed
#619; #755, "Naomi, Naomi 2 and Atomiswave games earn RetroAchievements
(#740)" (2026.11.26.2), which closed #740; #754,
"Reports hide a PS3 game's licence key and save data keys (#750)"
(2026.11.26), which closed #750; #753, "PS3 trials play as the full game, and
installed games download only the game (#748, #749)" (2026.11.25.3), which
closed #748 and #749; #752, "Arcade high
scores and every file of a board's save go to RomM (#353)" (2026.11.25.2),
which closed #353; and #751,
"FinalBurn Neo games keep high scores, and CPS3 save states load clean (#608)"
(2026.11.25), which closed #608; on 2026-11-24: #747,
"Screenshot and Save state no longer stop the game (#726)" (2026.11.24.4), which
closed #726; and on 2026-11-23: #746, "Vertical arcade games,
and the pictures sent to RomM, get the game's own shape (#725)" (2026.11.24.3),
which closed #725; #745, "Xbox saves go back onto the drive with the right time
(#728)" (2026.11.24.2), which closed #728; #744, "Home and the Library keep up with
RomM without a restart (#730)" (2026.11.24), which closed #730; and #528, "Revoke the console's RomM token on re-pair, Remove account
and Sign out (#545; waiting on RomM)" (2026.11.23.3), which closed #545 and
carried #743, "Checks from RomM and Sigil: a new test is seen failing, a memory
check, the RomM API check (#729)" and #739, "Fix the NoCore comment: Switch,
PS3 and Vita now have
emulators". On 2026-11-22, four merges reached
`main`, each promoting its tested image: #722, "Save channels: the
console's saves move to RomM's channels (#346, steps 2 to 12)" (2026.11.22.2,
which closed #346 and carried #723, "LinkUp's interop check: the wrong
invite is never the right one"); #727, "Guitars play PS2 and PS3 games as
guitars" (2026.11.22.3); #736, "Saves: another app's GBA and Mega Drive
saves load when they fit the emulator's" (2026.11.22.4); and #734, "A crash as
an emulator closes sends the console straight back to Home" (2026.11.23).
#735, "Rules: test what varies in a system, one PR per testing image, RomM
updates", landed with them, docs only. Save channels need RomM 5.5 or newer; a console on an older RomM holds it back (#721). What players
should know is kept in the pinned Discussion #731, "Save channels: known
gaps", updated as RomM and Sigil land. docs/wiki/changelog.md lists every
image with a change a player can see. What the A9 runs now is not written here: read it from the
console before a test. The machines' addresses are in his local notes. His
standing rule: every check and every comment is written out in full each
time it is asked for, never referred to.

**His rules from 2026-10-19 and 2026-10-20:** anything mechanical (a
measurement, a build, research) runs in an Opus session, never in the Fable
parent; an unattended run never waits on a prompt; decisions one at a time,
mechanics first, in a player's words, never with options he did not ask
for; a feature with hidden state is shown on the TV; no issue is opened
unless he asks. Every loop launch past a minute records time played on his
RomM: keep test launches under a minute, or have his go.

## Next

1. **After save channels, small, each on his word:**
   - When RomM moves its Sigil pin: vendor Sigil again at RomM's pin,
     update `savetable.cpp`'s "rows waiting in Sigil" comment, and rerun
     the Switch check, what changed only.
   - When a RomM release carries rommapp/romm#5719 and the console needs
     that release: ask him whether aa2dcea0's rule stays (a state RomM
     refuses no longer holds the save back).
   - The diagnostic report's privacy filter turns every "LinkUp" into
     `<linkup server name>` when a person's LinkUp server is named
     "LinkUp" (since #654). It errs safe; only the report reads worse.
   - The clean-up review: what future testing keeps of the save channels
     kits, sessions and branches; the audited list is in his research
     notes. Nothing is deleted before his yes.
2. **LinkUp: two server tidy-ups, no issue.** The internet test, step 6 of
   #654, passed twice: his console and his friend's, two servers linking up
   and playing a game (his word, 2026-11-10). Left: `.dockerignore` lets
   `docs/` into the server's build stage, and the relay's block list lacks
   3fff::/20.
3. **Kirby's first save, inside Mario Kart 7's.** Before the folder fix,
   Kirby: Planet Robobot saved into Mario Kart 7's folder. Read on RomM on
   2026-10-25: Mario Kart 7's save (uploaded 2026-10-22) still carries
   Kirby's save data and its extra data, four files. He wants them gone
   (2026-10-20). Each Mario Kart 7 start unpacks RomM's copy over the
   folder, so deleting them on the A9 alone does not last: Mario Kart 7's
   save on RomM has to be replaced. Restate exactly what goes and wait for
   his yes before anything is deleted.
4. **Words from him, one at a time, no work:** which of the 36 faults the
   PROJECT.md scan found with no issue (2026-10-22) become issues, none
   filed until he says. That list is in the
   notes of the session that made it ("Faults recorded in PROJECT.md with no
   GitHub issue"). Ten were checked in the code and still hold; five wait on
   an emulator or library.

## Waiting, not for the next session unless MMagTech raises them

- **Needs the TV or a device:** #575, "Sinden light guns: plug in and
  play gun games (waiting on the guns)".
- **Waiting on others:** #297 (Sunshine), #362, "Discuss later: sharing a save
  with another person on the server", the Azahar patch
  (azahar-emu/azahar#2694, unanswered; #534 closed),
  eden-emulator/Issue-Reports#739 (a Switch controller connected mid-game),
  Eden's close crash and hang, fixed in its development code on 2026-09-11
  (`c95ad020fb`, Eden's pull request 4395) and in no release yet: move the Flathub pin
  when flathub/dev.eden_emu.eden builds a release after v0.2.1 (lessons,
  emulators, "Switch (Eden)"),
  #203 closed until libretro/dolphin#508 moves; and Flycast's fixed state
  size (flyinghead/flycast#2561, in its code since 2026-10-20 and in no
  release): #222, "A failed save state says "No save states for this system";
  Flycast may refuse a state now and then", closed, waits for it by MMagTech's
  decision of 2026-11-23. When our Flycast moves past it, check that a
  Dreamcast or Naomi state is never refused, and that the bigger states (36,
  76 and 108 MiB) are fine; its numbers are on #222. And RomM's first
  release after 5.5.0-beta.1, which carries rommapp/romm#5746 and #5747: then
  Recalculate hashes on the Naomi2 and NaomiGD folders, and the five Naomi
  games with a CHD gain their achievements (#740); nothing changes on the
  console.
- **Filed, not scheduled:** #675, "Arcade: a Naomi or Atomiswave game with
  a plain joystick moves only on the d-pad", the fix agreed in principle on
  2026-10-28 and written on the issue.
- **With the next real core change:** the comments #490, "Code comments
  that say what the code no longer does, and machine details left in
  comments", left in the core and PCSX2 build files and `core*.cpp`, kept
  so players do not download those layers again for comments alone. Still
  stale on 2026-10-25; the list is the issue's checklist.
- **The Vectrex stall:** no fix. Only if it comes back: his evening journal
  of 2026-10-19 read for what ran just before each stall (PROJECT.md, the
  Vectrex record under "The 4K misses measured again").
- **PROJECT.md moved out all at once:** priced at about 4 million Sonnet
  tokens, about 12% of a week, and left for a later call of his. Until
  then an old decision moves out when a session relies on it.
- **An idea of his, 2026-10-19, not scheduled:** a channel-change animation
  when a game starts and when it exits, on the console's own layers only,
  silent, no setting; pause stays instant.
- **The game page's launch messages, later** (MMagTech, 2026-10-19, at the
  TV): "Disc can't be read" sits as a loose grey line under Download, as do
  all ten or so reasons Play or Download fails. He wants their placement
  (the Play row's right end, in amber, was offered; or the bottom pill) and
  their wording reviewed together, with a way to cycle through each on the
  TV first, like `--notice-gallery`. Not an issue.

**After a console is installed fresh** it has no key: About, press Version
seven times, Developer access, PIN; then from the Mac, with the password on
the TV, `ssh-copy-id -i ~/.ssh/cabinetos.pub -p 2222 cabinet@<address>`.
Password logins and sudo are MMagTech's to type, never the assistant's.

Never run a headless frontend on the A9 while MMagTech is at the TV: it reads
the same controllers. Never press anything on the A9 he did not ask for.
