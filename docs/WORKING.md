# Working on CabinetOS

How MMagTech works on this project: the loop, the testing branch, merges,
and how he wants it done. This changes rarely. New here? Start at
[CONTRIBUTING.md](../CONTRIBUTING.md). What to work on next is
`docs/NEXT-SESSION.md`; what cost hours before is `docs/lessons/`.

## The loop

- **Nothing builds on the Mac.** Frontend changes: `tools/ui-loop.sh` builds on
  the A9 and shows it on the TV in about 30 s (`--restore` puts the console
  back on the image). Anything in the image (cores, units, `tmpfiles.d`, the
  session script) needs an image build: push to `testing`.
- **Anything that runs at every start gets a smoke check on the testing
  image**, whatever was judged in the loop: a menu click is heard, a game
  plays with sound, a pad moves (lessons/testing.md, "The silent day").
- **A merge promotes the tested image; it does not build.** Push the branch's
  final commit to `testing`, have MMagTech judge it on the A9, merge on his
  explicit go. Anything committed after the testing push makes main build
  instead, except documentation: `.md` files and `docs/` are not in the image
  and do not count (#156, "CI: docs changes should not force an image
  build, except LICENCES.md, which is in the image"), apart from
  `docs/LICENCES.md`, which is. Nor does `fork-kit/` (#860). Write
  `NEXT-SESSION.md` inside the work's own branch, before or after the push.
- **One pull request per testing image.** Testing carries one change at a
  time. The next waits until the one on testing is merged or dropped, then
  takes in main before its push, so each image that reaches main is exactly
  the one tested.
- **Every session starts with only `main` and `testing`.** Delete a branch
  once it merges, on GitHub and locally.
- **Check CI yourself** (`gh run list --branch <b>`); never ask him to look at
  Actions. "No checks reported" can be a race, or an event that never fired.
- **PR bodies** lead with what the change does and why, say "Closes #N", and
  each finished issue gets a closing comment.
- **Every change that reaches consoles goes in the changelog**,
  `docs/wiki/changelog.md` (on the site as *What's new*), in the same pull
  request (MMagTech, 2026-10-12). Once its testing image is built, add a
  heading with that image's version (`## 2026.10.12.9 {#v2026-10-12-9}`),
  newest first, and no date line: the version is the date (UTC). **Write it for a player, not for us:** what they
  would have noticed, then what happens now, and the issue number; no
  internal names (`**Fixed:** GameCube saves kept on your server loaded as an
  empty card on a new console. They load now.`). **Name what the change
  covers, not a game.** Every fix is one rule for every game, so an entry
  says which games it reaches by what they share (a system, a board, an
  engine, a kind of controller), never by title: a title reads as a fix for
  that game. A title may appear only as an example of what the screen shows
  (*Metal Slug · NeoGeoMVS*). **A New entry says how to
  use it**, not only how to open it: the buttons, briefly, and a link to its
  wiki page (MMagTech: the manuals entry said R1 and nothing about turning or
  zooming). A pushed-again `testing`
  image moves the heading to the new version; it is a docs change, so it
  does not stop the promotion. **A contributor's pull request** puts its
  entry at the top under `## Next` (CONTRIBUTING.md, "Pull requests and
  issues"), which `changelog.yml` accepts because it checks only that the
  file changed; once that change's testing image is built, MMagTech turns
  `## Next` into the version heading, as above. A change a player
  cannot notice (CI, the build) says `Changelog: none` in its PR body
  instead. The pull request check `changelog.yml` enforces it.
- **The TV**: say every step and what success looks like, then wait for "go".
- **Logs**: `sudo journalctl -o cat --since "-40 min" | grep -aE "\[launch\]|\[core\]"`;
  `-u cabinetos-session` shows almost nothing.
- **Judge a screen on the TV before anything merges.** Show a UI change with
  `tools/ui-loop.sh` and leave its pull request open until MMagTech has
  judged the whole of it. Headless captures check layout first; motion and
  colour are judged only on the TV (2026-09-24).
- **Dry-run an install script before the testing push.** A new or changed
  script in `build_files/` runs as root in a container of the testing image,
  writing into that image's own `/usr`, and the result is checked as the
  console's user (permissions, `test -x`, `--version`). Running it on the
  console itself is not the dry run (2026-09-30; #764, 2026-11-27).
- **Check the author line before every push.** Every commit carries
  MMagTech's GitHub no-reply address. Before any push, to this repository or
  another, run `git log --format='%an <%ae> | %cn <%ce>' <base>..HEAD` and
  stop if any other address shows (2026-11-18).
- **Push to `testing` plainly, never with force.** Check `git merge-base
  --is-ancestor origin/testing <branch>`; if it fails, say so and ask
  (2026-10-05).
- **The push and the merge each need MMagTech's own words:** "push to
  testing" and "merge". Before an unattended run that should reach a testing
  image, ask for "push to testing" up front. A refused push or merge is never
  tried another way: stop and say so. Docs-only pull requests wait for
  "merge" too, and no standing go is offered. Opening a pull request is
  routine and needs no go (2026-09-26, 2026-10-30, 2026-11-07, 2026-11-22).
- **Never offer Auto-fix or auto-merge** on a pull request, whatever the app
  suggests. Watch CI yourself and merge only on MMagTech's go (#214,
  2026-10-02).
- **Two pull requests on one testing image merge through the carrying one.**
  Merge the branch the image was built from, with every changelog heading on
  it, and add nothing to the carried branch; merging the carried one first
  makes main build an untested image (#636, #637, 2026-11-02). Then read
  main's run for "Promote the tested image".
- **After a merge that did not promote, watch main's run to the end.** A
  green testing build does not prove main can build: main cannot read the
  testing branch's cache and rebuilds from source (#686, #700, #701,
  2026-11-12). Judge an automation by running it and reading what it
  produced, not by reading its code.
- **Testing is MMagTech's check, then main.** No outside-tester phase on
  `testing` unless MMagTech asks for one; players' reports catch the fringe
  cases (2026-11-22).

## At the TV

- **Installing a testing image is MMagTech's first step:** Settings,
  System, System update, Download, Restart. A session cannot install it and
  does not look for another route; it reads the console's log to prove the
  new version runs before anything is tested (2026-10-18).
- **Before a merge, check what the console booted.** `rpm-ostree status
  --booted` shows the testing version, and `ps` shows
  `/usr/bin/cabinetos-frontend`, not the loop's `cabinetos-frontend-dev`. If
  not, say so and recommend installing first (#580, 2026-10-25).
- **MMagTech picks the checks on a testing image.** Once it installs, list
  what it carries and the checks that could be run, marking those already
  judged in the loop. The list is never presented as required; the smoke
  check above still applies (2026-10-06).
- **A test is proven live first.** Before asking MMagTech to test, check on
  the A9 that the change runs: the process restarted, and a log line only
  the new version prints is in the journal. Name that line in the message.
  Copying a binary is not deploying it: a child program such as the Wii
  bridge keeps the old one until its parent restarts (2026-09-21,
  2026-10-03).
- **One check at a time.** Hand over a single check, say what it proves and
  what success and failure look like in a player's words, then wait. Write
  it out in full every time, never "the three checks" or "the comment
  above". Anything not obvious goes one button at a time, described by what
  is on screen. Never ask again for a step MMagTech has done several times
  (2026-10-20, 2026-11-20, 2026-11-23).
- **Ask only what a hand must do.** MMagTech presses, plugs in and looks.
  Measuring (light, timings, counts, rows on RomM) is the session's job, and
  so is anything a session can read itself. MMagTech is not the instrument:
  when MMagTech sees a difference (colours, picture), list every link between
  the source and the screen and measure each before asking anything (#304,
  2026-10-09; 2026-11-27). Never ask MMagTech to play to make a test case:
  a score, level or save a test needs is written in by a script (#608,
  2026-11-25).
- **A step that departs from the routine goes first, in bold,** with why and
  who does the next part. Say what a surprising sight means ("the TV may
  show no signal; that is expected"). Before a sitting, ask whether MMagTech
  is at the TV: from anywhere else, a step that turns Remote Play off cannot
  be done (2026-11-15).
- **When MMagTech cannot see the TV,** watch the log and send each step the
  moment its condition is met, in one bold line at the top. Never leave an
  action scheduled on the console that fires after MMagTech has said stop.
- **Physical steps are a short numbered list** naming each control as the
  device labels it and the light to expect. Record the whole run with the
  watcher started before the press; repeat a run only when the first is
  unusable, and say why (2026-10-24).
- **TV time is the scarce thing.** Shorten a timed check without touching
  code (`tools/ui-loop.sh --args "--idle-scale 0.05"`), measure from stills
  where possible, and drop checks the same code path already covers, saying
  which (#606, 2026-10-29).
- **Show hidden state on the TV; do not describe it again.** When a feature
  turns on state MMagTech cannot see, put each version on the TV and let
  MMagTech press it (#313, 2026-10-19).
- **No presses while MMagTech may be playing.** "Check the log" means read
  only. Before a heavy build or a loop deploy, look for a running game (not
  a recent launch) as a command of its own, and ask if in doubt. "Go ahead"
  covers a deploy, not scripted presses while MMagTech is at the TV
  (2026-10-08, 2026-10-12, 2026-11-06).
- **Reversible changes on the reference console need no asking:** taking
  over the screen, restarting the session, a temporary drop-in, as long as
  the console is put back exactly as found on every exit, failure included.
  Ask for what cannot be undone. When a probe keeps returning nothing, ask
  what is on the screen before building a better probe (2026-09-21).
- **The sitting ends on MMagTech's word.** Never `--restore` before then
  (2026-11-10). A fault while people are playing gets the fastest fix first
  and the explanation after (2026-11-28).
- **Test runs and MMagTech's accounts.** A headless or test run uses a
  scratch home, with no Game events address and no RetroAchievements
  sign-in. When a test needs real settings it may use a real
  RetroAchievements sign-in and set off Game events; say first when one will
  (2026-10-20, 2026-11-28).
- **Password logins are MMagTech's to run.** A test that logs in with a
  password over the network (File access's SFTP) is handed over as the exact
  commands and the line that means success, then confirmed from the
  journal. Everything that opens no login (`sshd -t`, the units) is checked
  by the session first (2026-09-25).

## Branches, worktrees and sessions

- **Never switch branches in the shared checkout.** Several sessions work in
  it. Read `git status -sb` and work in a worktree made from `origin/main`
  (2026-10-23).
- **Delete a branch only once its merge is confirmed.** After a merge, read
  `gh pr view --json state` and delete the head only when it says MERGED,
  never chained after the merge command (#671, 2026-11-09).
- **A worktree left after an archive** is removed only when no session uses
  it, it is detached and clean, and its HEAD is in `origin/main`: `git
  worktree remove` without `--force`, then `git worktree prune`. Anything
  else is kept and named (2026-11-09, 2026-11-15).
- **One window talks to MMagTech.** Only the session whose work needs
  MMagTech asks anything. Every other session reports to it, and every
  side-session brief says questions come back to the parent. The asking
  session does the testing push and the merge itself, on MMagTech's word
  there (2026-11-04, 2026-11-09).
- **A conductor covers only the sessions nested below it**, plus any
  MMagTech adds by name. "Update" there means those sessions and the outside
  things it watches, never every open session or every new issue
  (2026-11-23, 2026-12-03).
- **A go is typed in the session that acts, and covers only the step it
  names.** A go relayed through another session does not count. Before
  unattended work, MMagTech types each allowance (TV use, presses, the
  testing push) in the session that will act. A TV deploy, a pull request
  body edit, marking a pull request ready and a GitHub comment are each
  asked for. If the safety check refuses, say so once, give the exact
  sentence to type, and look for no other route (2026-10-20, 2026-11-10).
- **Read the other session's notes before speaking about its work.** Reread
  its notes and linked sessions in the same turn, then say plainly what is
  on which machine and what is not. When two sessions share a sequence, one
  drives and MMagTech talks to that one (2026-11-04). Check GitHub, not a
  note, before saying something is unposted (2026-11-22).
- **Copy a session's notes before its family is archived.** Archiving the
  last live session deletes its notes folder, kits and briefs included.
  Anything that must last goes in the project's work folder or the
  repository, and a session that keeps test scripts or results says where
  (2026-11-22). A brief or survey found only in Downloads, or never read by
  a session, is copied into the work folder at once (2026-11-26).
- **One feature moving to a fresh session gets a prompt to paste, not a
  session card.** Write the brief to a file in the work folder, give the
  prompt, and say this session can be archived. Nested sessions are for one
  big job of many parts that MMagTech agreed to run from one window. A
  session stays on its own feature (2026-11-23, 2026-11-30).

## Machines

The reference console (the A9 Max), the test VM and MMagTech's RomM server,
their addresses, and the hand-made state on them are kept off this public
repository (#398, "Audit the code and restructure it for contributors
(main.cpp is 20,000 lines)", 2026-10-17): they are in a notes file in his
home folder that CLAUDE.md loads. CLAUDE.local.example.md shows what it
holds.

- **The test VM is for sessions to test on.** Install, stop services, use
  sudo, run root podman and change its setup without asking (2026-11-16).
  The one exception is a machine's security settings (SELinux mode, firewall
  policy): say so in one line and give MMagTech a single command that makes
  the change permanent.
- **MMagTech's RomM: read freely, write only on a go.** Reading it needs no
  asking (2026-09-29). Every write needs a go for that write, and a script
  that writes is handed to MMagTech as one command to run. A script that
  needs a login asks only for the password, and a password typed into chat
  is never used.
- **Say what RomM will do before moving a file in MMagTech's library.** RomM
  marks an entry whose file went as missing and joins a new file to an old
  entry only by identical hash, so a converted file becomes a new game with
  no custom cover (#619, 2026-11-26).
- **Long runs use every machine.** Before any run over an hour, give the time
  estimate, and plan it so the reference console (when MMagTech is not at
  the TV) and the test VM both work the whole time. Speed never drops a step
  (#346, 2026-11-16).

Recovery if port 2222 on a console ever fails: at the TV with a keyboard,
Ctrl+Alt+F3, log in as `cabinet` (the password File access and Developer
access show, kept in `/var/lib/cabinetos-files/password`), `sudo bootc
rollback`, `sudo reboot`.

## Going back to an earlier version

Moved to CONTRIBUTING.md, "Going back to an earlier version" (#398,
2026-10-17). The last image before the restructure is 2026.10.14.5, tagged
in git on 72c0c4b.

## How MMagTech wants this done

Plain answers. **Lead with what a change does and why it exists, in terms of
what breaks for the product, not the subsystem.** Keep the detail, after the
plain statement. **Explain how something works as steps.** When he asks how
something happens, answer with the steps in the order a person would see them,
one per line, each saying who does it (RomM or the console), in plain words
with no code names; and say first when it applies only to other people's
setups, not his. Check the running machine before theorising, and say what is
verified and what is assumed. **Use the `MMagTech` handle, never a personal
name**: the repo is public.

### Before building

- **Walk the scenarios.** List the four to six things a real person will do
  with the feature (plug in, pull out, run out, go offline, odd hardware) and
  say what each does under the recorded design. Anything that can lose data
  is never left for bug reports (2026-09-25).
- **Build every case of a rule.** When MMagTech describes a rule with two
  sides, write every case back in one line before building, and build them
  all; none is split off as a follow-up (#589, 2026-10-25). Apply a stated
  principle to every case it fits in one go, updating an older, stricter
  comment that stands in the way (2026-09-23).
- **Offer the smallest version first.** Never build layers on a question
  MMagTech did not ask (2026-11-03). The simpler version usually wins: when
  MMagTech simplifies a design, the answer is usually to delete, not add.
- **Name the systems a feature leaves out.** The first plan names them, why,
  and the options to close the gap with their cost, so the gap is part of
  the yes (#346, 2026-11-19).
- **RomM's way first.** Before bringing any question on RomM's data, saves
  or sync, look up how RomM, its web player, Argosy and Ludo handle it, and
  read RomM's and Sigil's docs at the version RomM builds in. Lead with
  RomM's way and name any other option as the session's own. A plan says at
  its top which sources were read, at which version. Where files go on the
  server is RomM's rule, stated, never asked (2026-11-17, 2026-11-25).
- **Answer before being asked** whether a change keeps the console's agreed
  folder layout and the save names other apps read on RomM
  (docs/CABINET.md), with the paths and names.
- **The standard is the same hardware on Windows.** If the architecture
  costs speed, say so early, and never present a design choice as a
  hardware or Linux limit.
- **Never propose buying or borrowing test hardware.** Other machines are
  reached through players' reports.
- **Hardware on its way holds nothing up.** An item waiting on hardware or
  anything outside the project stays open with a note saying what it waits
  for, and the next milestone starts (#200, 2026-10-01).

### Checking and verdicts

- **Reliability wins over speed or savings.** Moving fast means more work in
  parallel, never less checking. Check a claim against its source before
  passing it on, and give each brief the bar in plain words (2026-11-28).
- **No verdict before the whole check.** A verdict that could lead MMagTech
  to delete, replace or give up on something waits until every cause is
  checked. Label each claim verified or not yet checked; in a design talk,
  say "read, not run" beside a claim from reading code, run the cheap test
  first, and check a thing can be had before asking MMagTech to get it
  (#171, 2026-09-28; #181, 2026-11-24).
- **The code says what exists, not the docs.** Before saying something is
  missing, unbuilt or undecided, or what a screen shows, read the code and
  `git log`. A subagent's report is unverified until spot-checked
  (2026-09-27, 2026-10-14).
- **Quote numbers from the runs.** A duration, size or speed comes from `gh
  run view`, `gh run list` or the machine, never from a comment, a doc or
  memory. Size a session's own work in hours, split into writing and machine
  time, said as an estimate (2026-09-25, 2026-10-27, 2026-11-17).
- **Never "won't run" from a label.** Say a game cannot run only after it was
  launched on the A9 with the pinned build, or the pinned emulator's history
  was searched for the blocker; otherwise say "untested" (2026-09-29).
- **Research when stuck, without asking.** When a test hits a roadblock,
  send a Sonnet research agent at once with broad questions, not the current
  theory, while testing goes on. A fact a plan rests on that was not
  measured comes from a source read (at the pinned commit where there is
  one), never from memory, and the briefs of sessions started say so
  (2026-11-05, 2026-11-08, 2026-11-19).
- **Size a test to the question:** one game per kind, not a sweep
  (2026-09-23).

### Faults, issues and records

- **Nothing new at close-out.** While closing a piece of work, raise a
  finding only if it breaks play, loses data, or makes the pull request
  wrong. Anything else goes in the pull request's notes as not vital. A
  report answers what its session was opened for (#530, 2026-10-22; #730,
  2026-11-23; #181, 2026-11-25).
- **Only faults a real person hits.** Before a fault goes in a closing
  message, name who hits it and how; if nobody real reaches it, leave it out
  (2026-11-22).
- **One numbered list, each fault with its verdict.** Keep one list whose
  numbers never change, grouped by where each stands (ours and open,
  waiting on others, closed), each saying what a player notices, with a
  verdict: new issue, add to issue N, fixed with N, or leave it. One yes for
  the whole list; after that, tell only what changed, by number
  (2026-11-20, 2026-11-25).
- **Every issue a pull request finishes gets its own keyword.** "Closes #1,
  #2" closes only #1: write "Closes #1, closes #2", and check each closed
  after the merge. An issue whose hardware test is still owed stays open
  (PR #252, 2026-09-27).
- **Untested means closed.** An open issue that is only an untested path,
  with no failure seen, is closed with a comment naming what was never tried
  and "Reopen on a report", each shown to MMagTech first (#111, #115,
  2026-10-12).
- **Before saying no issue exists, search the bodies too** (`gh search
  issues`), not only the titles (2026-11-23).
- **Research goes on its issue the same session.** A cause, a measurement or
  upstream research not acted on is written on its issue before the session
  ends. A research comment on an existing issue needs no go: post it, then
  say so (2026-10-26). Not while MMagTech is still talking an idea through
  (2026-11-03). A new issue still needs MMagTech's ask.
- **NEXT-SESSION.md holds only what is next.** A handover replaces its state
  and next-work sections, never adds a block on top. Side items go to
  issues; lessons to docs/lessons/ (2026-09-27). A plan holds only the
  current plan: when a decision changes it, delete what it replaces in the
  same edit; the why goes in a decision file (2026-11-04).
## Other projects and players

- **Prove whose fault it is before naming another project.** Read its code,
  docs, git history and issues (from a full-history clone) and rule out our
  side first. Report another project's bug only when proven, best with a
  tested fix of ours, and never "glaring" from one run (2026-11-16,
  2026-11-21).
- **Drafts first.** Upstream reports and replies are drafted for MMagTech,
  who posts them or gives the go. A report is drafted from the measurements
  already on hand; a console is run only when the report would be wrong
  without it (2026-11-08).
- **Posts to RomM** comment on an existing request before opening a new one,
  with a concrete sketch shaped to RomM's code, and introduce MMagTech as the
  owner and maintainer of CabinetOS. A RomM pull request is made only after a
  RomM maintainer says they would take one (2026-10-21).
- **A pull request to another project says how it was tested:** the exact
  commits, the games by name and code, each direction step by step with what
  the game's own screen showed, the no-save control, test counts, the CI legs
  not run, a check that the new tests fail without the change, and the gaps
  as open items. A game booting is not a test. AI use is said plainly. A
  session may post it under MMagTech's account once MMagTech has seen the
  whole set and given the go at that moment (2026-11-17).
- **No back-and-forth with reporters.** A reporter who confirms or answers
  needs no reply. When the fix ships, one closing comment: the version, what
  happens now, thanks, and reopen if still wrong after updating, shown to
  MMagTech first (#416, 2026-10-18). Reply drafts are optional: MMagTech often
  replies directly, so check whether a reply already went (2026-11-22).
- **Posts that ask players for opinions** say how it looks, how they would
  use it, what it needs from them and any choice that is theirs, with a poll
  where one fits. Measurements stay on the issue (#651, 2026-11-03). When a
  feature ships or changes, check that pinned posts about it still hold,
  on the Discord too (2026-11-28).
- **A leak of a player's private data is told to that player.** Check every
  report attached to issues and comments, edit history too, without printing
  the values, and name who was hit. Take the file off before a note draws
  eyes to it; posting and editing others' issues wait for the go
  (2026-10-30).

## Keeping the cost down

The 3DS (PR #524) cost far more than any core before it, for reasons a
session controls (MMagTech, 2026-10-20). From now on:

- **Settle the choices before building.** Every decision the work needs
  (layout, levels, controls, what plays) is put to MMagTech and answered
  before the build session starts. A change after that is a new piece of
  work, said as such.
- **One fresh session per phase**: research, build, TV run, testing push,
  each started from a build brief ("Build briefs", below). No session
  carries a feature from start to finish.
- **The lead session stays small.** It reads, decides, briefs and reports.
  Past about 300,000 tokens of context it hands over to a fresh lead with a
  written brief, between phases, when no session it started is running.
- **TV runs read logs before pictures.** A screenshot only where only a
  picture can answer, at the smallest scale that answers it.
- **Research only what decides something.** A survey that will not change
  what gets built is offered as a later card, not run.
- **Side findings go to a card or the pull request's notes**, not into the
  running session's work.
- **Sonnet for mechanical pieces** (docs edits, tables, checks, watching
  CI); Opus for code and research; Fable only when MMagTech names it.
  Name the model on every dispatch: one started without it inherits the
  parent's. Fetching web pages is Sonnet's. For a tricky build, pick by
  capability, not price (2026-10-15, 2026-10-20, 2026-11-26). A Sonnet docs
  fix gets an Opus read of every new sentence against the code (2026-11-09).
- **Quote the cost first.** Before a wave of sessions or agents, or a
  review, say what it will cost in the 5-hour window and the weekly bars,
  wait for the go, and offer a cheaper shape with what it misses. A wave
  launches only if it fits under 80 percent of the 5-hour window with a
  reserve for writing; at most ten Opus or Sonnet agents at once, five
  Fable. Each agent writes its own file the moment it finishes (2026-10-14,
  2026-11-09).
- **A small next phase can stay.** The testing push after a build may run in
  the session that just finished it while its context is small (#619,
  2026-11-26).
- **Never thin testing to save cost.** To save, cut or hold scope and say
  so; the testing bar of what is built stays (2026-11-18).

## Build briefs

Planning ends with a build brief for each phase another session will carry
out: a new emulator, a feature, a larger fix. The build session reads the
brief and the files it names, not the issue thread, and goes by the brief
where it and CLAUDE.md's "Read first" table differ. A phase that stays in
the session that just finished the one before ("A small next phase can
stay", above) needs none.

- **One comment on the issue**, headed `## Build brief: <phase>`, shown to
  MMagTech and posted on his yes. It names no machine, address or home path
  (CLAUDE.md, "Machine details").
- **Short: what the build needs and nothing else**, in this order:
  - **Read:** the files and sections, by name. This replaces the table.
  - **Settled:** each choice in one line, with where it was agreed.
  - **Where it goes:** the files to change, and any new file with why.
  - **Done when:** the build, the checks, the self-tests, and what the
    television run must show.
  - **Not in this phase:** what is left for later.
  - **Stop and ask** if the build needs a choice the brief does not settle.
- **A changed plan is a new brief** and a new piece of work, said as such.
  A brief is never edited to say something different; a mistake in one is
  corrected on MMagTech's word, in a reply under it.
- **The build session reads only the brief**, with
  `gh api repos/MMagTech/cabinetos/issues/<n>/comments --jq '.[] | select(.body | startswith("## Build brief")) | .body'`.

## Unattended runs

- **Only on MMagTech's word.** A run is unattended only when MMagTech says
  "unattended" or "autonomous", and the word covers that run only
  (2026-10-09, 2026-10-17).
- **Then it finishes alone.** Give it what it needs, the reference console
  included, with safety rules: check the console is idle before pressing,
  put every setting back, no reboot, update or sudo, and no testing push or
  merge unless the word said so. Plan it that way: parallel sessions for
  work that needs neither the console nor MMagTech, machine checks per step,
  one checklist at the end (2026-10-16).
- **Ask everything once, before MMagTech leaves:** the PIN, the console for
  updates and restarts, the TV session. Say in one line what could still
  stop the run and that a fallback is set. After that, decide, and leave it
  for the checklist.
- **Never wait on a prompt.** Every brief for an unattended wave says: if a
  fetch, a site or an action needs approval, skip it, note it and carry on.
  Right after starting a wave, set a fallback wake-up for the expected
  finish plus a margin; on waking, treat a session stuck on a prompt as
  finished (2026-10-19). A timed turn cannot start a session: say "a card
  will be waiting" (2026-10-15).
## Patches to an emulator's code

MMagTech's rule of 2026-10-20, for any change to an emulator's own source (a
patch applied in `cores/build-core.sh` or any other build script):

- **Named before it is built.** The patch is put to MMagTech first, in plain
  words: what it changes, why, and what happens without it. A condition
  inside research does not count as naming it.
- **Tracked on an issue while upstream might take it.** Each patch he
  approves gets a CabinetOS issue that links the bug or request filed
  upstream (filed on his go), names where the patch lives in the recipe, and
  says what to check when the emulator's pin moves: fixed upstream, so drop
  the patch and close the issue; or adjust the patch to the new code. When
  upstream declines it, leaves it a month with no answer, or it was never an
  upstream fault, the issue is closed: the patch's row in docs/reference/other-projects.md, its decision
  file and its comment in the recipe are its record. Every replacement in a
  patch is asserted, so a pin move never quietly ships without it.
- **No patch first.** Look for a way with no patch, and name a patch only
  when nothing else works (2026-11-05). For a gap upstream could fix,
  recommend asking upstream and keep the shipped behaviour; our fallback goes
  on the issue with its exact code and what to check on the TV (#203,
  2026-10-01). The patches carried are the rows of docs/reference/other-projects.md;
  count from there.

## The image, the build and CI

How the image is built, what it carries and what CI checks on a pull
request are in CONTRIBUTING.md ("Building", "What CI checks on your pull
request", "How a change reaches a console") and docs/ARCHITECTURE.md (the
map), corrected against the workflows on 2026-10-17 (#398). What stays here
is what only the maintainer runs.

**Monthly, on the 1st.** `base-update.yml` checks for a new Bazzite base and
opens a pull request listing what moved. A player's fault that a newer
Bazzite fixes, or a security hole, is taken by hand in between
(`gh workflow run base-update.yml`; docs/PROJECT.md, "Staying current with
Bazzite"). The same day, `terra-fallback-update.yml` keeps the stored
spare of Steam's session (`build_files/terra-fallback/`) current, so both
ride one update. Once the base update has merged, the downloads are cut
again from it (`build-disk.yml`, below). The base update covers only what
comes from Bazzite, so the same day, run the skill `check-security-fixes`
over the pins of our own.

Neither merges anything.

**Run `tools/base-checks.sh <branch>` unprompted** as soon as the reference
console runs a base update's testing image, before handing MMagTech any TV
list; then give only the checks it leaves for eyes or hands (2026-12-04).

**When a player reports a pad the console does not know or maps wrong,**
`gh workflow run pad-db-update.yml` updates the controller list
(`frontend/data/gamecontrollerdb.txt`) to the community's newest and opens
a pull request naming the pads it adds, changes and removes. It runs on no
schedule (docs/decisions/2026-11-14-controller-list-on-report.md). If the
reported pad is not among them, the community's list does not have it
either.

**Also on the 1st, `flatpak-pins.yml`** checks that every Flathub pin (Eden,
xemu, their runtimes and Flathub's Mesa) can still be downloaded. It opens
nothing: a red run means a pin is gone or near the end of what Flathub keeps,
so try a newer build on the A9 and move the pin in
`system_files/usr/share/cabinetos/flatpaks.list`.

**Also on the 1st, `sigil-pin.yml`** checks that the console builds in the
Sigil commit that the RomM it needs builds in. It opens nothing: a red run
means RomM builds in a newer Sigil, and its summary lists the commits
between and which files the console's Switch saves go through changed. The
pin moves in the pull request that checks the console against that RomM
(`frontend/third_party/sigil/VERSION` says how).

**`build-disk.yml`**, by hand only: the installer ISO (`anaconda-iso`, an
artifact kept 90 days, repacked in CabinetOS's look by
`ci/brand-installer-iso.sh`, its SHA-256 beside it), a qcow2, or the file a
tester writes to a USB drive (`portable`, made by `ci/make-portable-image.sh`;
the run fails unless `ci/check-portable-boots.sh` boots it to first run, and
its picture and journal are a small artifact of their own). A build never
publishes. `iso_run` and `portable_run`, each given a finished run's number,
build nothing and put that run's file on Cloudflare R2
(`download.mmagtech.com`, the link the README and the wiki's Install page
give) as `cabinetos.iso` or `cabinetos-portable.img.xz`, with its SHA-256,
and read the size back to check it; one dispatch can take both. Cut both once
each month's base update has merged, and at once for a fix to the installer,
first run or privacy: a new console stays on the image it was installed from
until its player updates it
(`docs/decisions/2026-11-12-when-the-downloads-are-cut.md`). Each cut gets a
GitHub release page for the version the ISO installs, tagged at the commit in
its image's `org.opencontainers.image.revision` label
(`docs/decisions/2026-11-13-a-release-page-per-download.md`). Try installer
changes in a throwaway VM first with `tools/installer-vm.sh`. Before giving a
run as `iso_run`, install that run's ISO in the VM
(`tools/installer-vm.sh install`) and look at its screens: the boot menu,
the drive question, the summary, Time & Date, installing and first run.
The build stops by itself if the installer changed under the branding
(`ci/brand-installer-iso.sh` checks what it relies on); a change in the look
shows only on screen.

Before a second ISO or portable build, read the checked run's image config
digest; if it matches the image wanted, give that run (#784, 2026-12-04).
R2 stays at or near no cost: one file per name, replaced at each cut;
Standard storage class only (Infrequent Access bills reads); no Bot Fight
Mode (it blocks wget and curl). A session cannot publish to R2, so MMagTech
runs the `iso_run` and `portable_run` dispatch. An `InvalidPart` from R2 on
a large upload leaves the old file in place: run it again.

**Repository settings the build depends on.** Settings, Actions, General,
Workflow permissions: **Read and write**, or the push to GHCR fails with a 403.
The GHCR package must be **public**, or installed consoles cannot pull updates.

**The site.** `docs/index.html` (the showcase page), `docs/wiki/` and
`docs/media/` are served by GitHub Pages from `main`'s `docs/` folder;
`docs/_config.yml` keeps these working notes off the site. Media is captured on
the A9: stills with the frontend's own `SIGUSR1` capture, video from
gamescope's PipeWire node with `gst-launch-1.0` (both on the image), encoded to
720p60 H.264 with the image's `ffmpeg`.
A Pages deployment that times out on GitHub's side is a rerun of the same
run, not a fix (2026-11-06).
