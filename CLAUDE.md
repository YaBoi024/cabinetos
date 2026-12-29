# CabinetOS, for coding sessions

CabinetOS is a console operating system for RomM libraries: a bootc image on
Bazzite that boots into one C++ program, the frontend in `frontend/`, which
draws every screen and hosts the emulators. Everything comes from the
player's RomM server.

## Read first

Read by job, not whole files. To read a section, find its heading with
`grep -n '^#' <file>` and read from it to the next heading of the same
level. An outside contributor reads what AGENTS.md lists instead.

**A build brief comes first.** Work planned in another session has a build
brief: a comment headed "Build brief" on its issue (docs/WORKING.md, "Build
briefs"). Read it first, and not the rest of the issue. What it names to
read replaces the table below; it never replaces this file or the
every-session list.

**Every session reads:**

- [docs/lessons/README.md](docs/lessons/README.md): the ten rules, and which
  lessons file is for what.
- CONTRIBUTING.md, "The rules".
- docs/WORKING.md, "How MMagTech wants this done".

**A session that changes any file also reads** docs/WORKING.md, "Branches,
worktrees and sessions", and CONTRIBUTING.md, "Pull requests and issues".

| Job | Read |
|---|---|
| Planning any piece of work | docs/NEXT-SESSION.md; docs/WORKING.md, "Keeping the cost down", "Build briefs" and "Other projects and players"; docs/ARCHITECTURE.md, sections 2, 4, 5 and 6; the issue. Search docs/decisions/README.md for the area; do not read it through. A new emulator, core or system: the plan-new-emulator skill. |
| Adding an emulator or core | CONTRIBUTING.md, "Building" and "Running and testing"; docs/ARCHITECTURE.md, sections 2 and 4, and in section 3 "Pressing Play on a game" and "Saves and states reaching RomM"; docs/lessons/emulators.md, its first four sections and the one for this emulator if there is one; docs/lessons/testing.md, "Testing emulators headless"; docs/WORKING.md, "Patches to an emulator's code"; the opening of docs/reference/other-projects.md. |
| Building a feature or screen | CONTRIBUTING.md, "Building" and "Running and testing"; docs/ARCHITECTURE.md, sections 2, 4, 6 and 7, and the flow in section 3 it changes; docs/lessons/frontend.md; docs/lessons/testing.md, "Judging what you see"; for a Settings screen, its part of docs/SETTINGS.md. |
| Troubleshooting a bug | CONTRIBUTING.md, "Running and testing", and "Building" to build a fix; docs/ARCHITECTURE.md, sections 2, 4, 6 and 7, and the flow in section 3 where it happens; docs/lessons/testing.md, "Logs", and "The A9 and the TV" if it shows on a console; the lessons file for its area, whole. |
| Image and CI work | CONTRIBUTING.md, "Building", "What CI checks on your pull request" and "How a change reaches a console"; docs/ARCHITECTURE.md, "The repository"; docs/lessons/image-and-ci.md; docs/WORKING.md, "The image, the build and CI"; the opening of docs/reference/other-projects.md, and for a base update its "Moved by the Bazzite base" and "Moved by terra at each image build, or on their own". |
| A testing push or TV run | docs/WORKING.md, "The loop", "At the TV" and "Machines"; docs/lessons/testing.md, "The thirty-second loop on the TV", "Judging what you see", "The A9 and the TV" and "Logs"; docs/lessons/image-and-ci.md, "Promotion, the testing channel and updates"; CONTRIBUTING.md, "Running and testing". |
| Anything else | Ask MMagTech which row fits. If he is away, read the closest row and say which. |

Work that reaches a second area also reads that area's lessons file, as
docs/lessons/README.md lists them.

**Look up, never read through:** docs/ARCHITECTURE.md, "frontend/src"
(every source file: grep it); everything in docs/reference/;
docs/decisions/README.md; docs/SETTINGS.md; docs/PROJECT.md.

**Always:** before a push to `testing` or a merge, read docs/WORKING.md,
"The loop". Before starting other sessions or agents, read docs/WORKING.md,
"Keeping the cost down".

## Build, run, test

- Nothing builds on a Mac and the console's image has no compiler. The
  frontend builds in the `cabinetos-builder` container on Linux
  (CONTRIBUTING.md, "Building"): in CI, or in that container on the
  reference console in the maintainer's loop (`tools/ui-loop.sh`).
- Headless runs: CONTRIBUTING.md, "Running and testing". Every report and self-test flag: docs/reference/self-tests.md.
- Never write to a RomM server you do not own. Test through
  `tools/romm-readonly-relay.py` (its server comes from
  `CABINETOS_RELAY_UP`). A test that has to write goes to the project's
  write-test server in `CABINETOS_TEST_ROMM`, and only there. The tools
  take every machine from the environment (CONTRIBUTING.md, "Running and
  testing").

## Rules for every change

MMagTech's seven, for this code:

1. **Search before you write.** Before a new function or file, grep for one
   that already does the job (`frontend/src`, and `build_files/`, `ci/` and
   `system_files/` for scripts): whole files (`fileio.h`), running a program
   (`proc.h`), where things live (`storage.h`), RomM (`romm.h`), the design's
   numbers (`design.h`), a worker polled once a frame (`job.h`). Use or
   extend it. A new file is named in the pull request, with why.
2. **New code goes where docs/ARCHITECTURE.md puts its job.** A new
   self-contained job gets a file of its own, named for the job, never a few
   hundred lines added to a file that does something else. A new kind of
   place (a folder, a program, a part ARCHITECTURE.md does not name) is
   asked about before it is made: ask MMagTech, or on an issue. A new file
   under docs/ is asked about first, and its one job goes in the first line
   under its title; a decision file in docs/decisions/ (rule 7) is the one
   exception.
3. **Remove what you replace**, in the same change: the old function, its
   declaration, its callers, its flag, its comment. If it must stay, say why
   in the pull request.
4. **No commented-out code**, and no `#if 0`. Git keeps old code.
5. **Docs change with the code.** A change that adds, removes, renames or
   moves a file, or changes who calls whom, updates docs/ARCHITECTURE.md in
   the same pull request. A comment that names a file, a line or a function
   is updated when that thing moves: a stale comment reads exactly like a
   current one (lessons rule 8). A change that makes a line in any doc untrue
   rewrites or deletes that line in the same pull request. It does not add a
   note beside it.
6. **Before saying it is done:** the frontend builds in the builder with no
   new warnings in the files you touched (CI lists every warning in the
   Compile job's summary; there is no count to compare yet);
   shellcheck passes on every script you touched;
   `cabinetos-frontend --check-option-tables cores/options` passes if you
   touched a core or an option; the self-tests your change touches pass;
   each name the unused-code report (the Compile job's summary) lists in the
   files you touched is removed, or kept with the reason in the pull request.
   If you touched docs/PROJECT.md, the pull request says what you added,
   what you removed, and that none of it is a fault.
   List every file created, deleted or moved, and check the docs still
   match. Then read your diff once more and ask three things: does what
   you added serve the purpose of the file it is in; does every comment
   you moved past still sit above what it describes; does a test you
   added still leave the feature the bigger part of its file (if not, it
   moves to a file of its own, docs/decisions/2026-12-12-a-test-moves-when-it-crowds-its-file.md).
   If a check fails, say so; never work around it.
7. **Decisions live in docs/decisions/, one small file each.** Write one
   when you or MMagTech chose between real options and a later reader would
   ask why it is this way: what was decided, the date, why, the issue or
   pull request numbers, and what it replaces. docs/decisions/README.md has
   the template and the index. A decision file holds no fault, no research,
   no build log and no how-it-works. docs/PROJECT.md is the old record and
   is frozen: nothing new goes in it. When your work relies on a decision in
   it, move that decision into a file of its own and replace its text there
   with a one-line pointer. A fault you find and do not fix goes in your
   closing message in issue form (what a player notices, where, how found);
   MMagTech decides whether it becomes an issue, and no session files it
   itself.

The project's own rules (the console connects only to fixed places, no em
dashes on screen, never rely on Steam, Vulkan first, one rule for every
game, and the rest) are in
CONTRIBUTING.md, "The rules". MMagTech's working rules for sessions are in
docs/WORKING.md and docs/NEXT-SESSION.md.

## Machine details

This repository is public, so no new address, host name, password or home
path of anybody's machines goes in a tracked file, and nobody's name, an
account's name included: write "a second account", "a player", "he" or
"she". A public handle somebody posts under, and a credit a licence asks for,
are not names. The same goes for commit messages, issues, pull requests and
comments. The maintainer's machines are in a file in his home folder, loaded
here:

@~/.claude/cabinetos.local.md

[CLAUDE.local.example.md](CLAUDE.local.example.md) says what goes in it. A
session without that file loses nothing but those addresses.
