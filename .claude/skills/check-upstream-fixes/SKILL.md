---
name: check-upstream-fixes
description: List every fix CabinetOS is waiting for from another project (a patch, a workaround, a RomM feature) and say which have landed upstream, in a stable release, or in our pin, and which of our own reports and pull requests there have a reply waiting on us. Use when asked to check patches or upstream fixes.
model: sonnet
---

# Check upstream fixes

CabinetOS carries patches and workarounds until another project fixes
something, and leaves features out until RomM ships them. This skill finds each
of those waits and says which have moved, and which of our own reports have a
reply waiting on us. It reads GitHub only. It changes,
posts, closes and files nothing: what to do about a moved wait is the
maintainer's call. It keeps no list of its own; the waits are found fresh each
time.

## Find the waits

1. **Patches:** the rows of `docs/reference/other-projects.md`, "Moved by a pin of ours",
   that name a patch, with the issue and upstream report each names. A row
   that says the patch is not an upstream fault, or that upstream declined
   it, is not a wait. A patch row
   that names no upstream report goes on the list as cannot be checked.
2. **Issues:** open issues that name another project's report:

       gh issue list --state open --limit 200 --json number,title,body

   Look in each body for `owner/repo#N`, or a `github.com/owner/repo/issues/N`
   or `/pull/N` link, to a repository other than `MMagTech/cabinetos`. An issue
   that says it waits on another project but names no report goes on the list
   as cannot be checked.
3. **Code:** comments that name another project's report:

       grep -rnE '[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+#[0-9]+|github\.com/[^/ ]+/[^/ ]+/(issues|pull)/[0-9]+' frontend/src cores build_files system_files wiibridge

   Read the comment around each. A report named as the reason for a
   workaround, a patch or a missing feature is a wait; one cited only as
   history is not.
4. **`docs/NEXT-SESSION.md`, "Waiting on others"**, for waits kept on closed
   issues. A line there can be stale: when its own issue is closed as done
   and nothing it names is still waited on, leave it out.

Merge the four into one list: one line per upstream report, with every place
in CabinetOS that waits on it.

## Check each one

1. **Its state** (this works for a pull request too):

       gh api repos/<owner>/<repo>/issues/<n> --jq '.state, .state_reason, .pull_request.merged_at'

2. **The fix.** For a merged pull request, its merge commit. For a report
   closed as completed, the merged pull request in the same project that
   refers to it:

       gh api --paginate "repos/<owner>/<repo>/issues/<n>/timeline?per_page=100" --jq '.[] | select(.event=="cross-referenced" and .source.issue.repository.full_name=="<owner>/<repo>" and .source.issue.pull_request.merged_at != null) | .source.issue.number'

   then `gh api repos/<owner>/<repo>/pulls/<pr> --jq .merge_commit_sha`. With
   no such pull request, the `closed` event's `commit_id` in the same timeline.
   With neither, say the fix could not be found.
3. **Where the fix is.** Against our pin, when we pin that project (the pins
   are listed in `.claude/skills/check-emulator-update/SKILL.md`, "The list,
   when none is named"), and against the project's newest stable release
   (`gh api repos/<owner>/<repo>/releases/latest --jq .tag_name`, which skips
   pre-releases):

       gh api repos/<owner>/<repo>/compare/<fix>...<pin or tag> --jq .status

   `ahead` or `identical` means it holds the fix; `behind` means the fix came
   after. A project that makes no releases is judged on its default branch. A
   project whose code is not on GitHub gets its report's state only.
4. **A reply waiting on us,** for a report MMagTech opened, or an open one he
   has written in: who spoke last. Read its comments, and for a pull request
   its reviews and review comments too:

       gh api --paginate "repos/<owner>/<repo>/issues/<n>/comments?per_page=100" --jq '.[] | "\(.created_at) \(.user.login) \(.user.type)"'
       gh api --paginate "repos/<owner>/<repo>/pulls/<n>/reviews?per_page=100" --jq '.[] | "\(.submitted_at) \(.user.login) \(.state)"'
       gh api --paginate "repos/<owner>/<repo>/pulls/<n>/comments?per_page=100" --jq '.[] | "\(.created_at) \(.user.login) \(.user.type)"'

   Leave out bots (`user.type` `Bot`). When the newest of all of them is not
   MMagTech's, a reply is waiting on us: give its author, date and the gist
   in a sentence, and say what it asks for (a change, an answer, a test). A
   report someone else opened and he never wrote in is theirs to answer.
5. **What moved,** for every wait, ours or not: read its recent comments,
   reviews, cross-referenced pull requests and, for a pull request, its last
   commit (the same calls as step 4, and the timeline of step 2). Say what
   changed and when, in a sentence. The state alone is not enough: a report
   can stay open after a maintainer writes that it is fixed, or after a
   commit names it. Then that comment's or commit's fix counts as the fix,
   checked as in steps 2 and 3.

## Report

The report is for the maintainer to act on, so it says plainly what he can
do and leaves out what is settled: a wait whose issue is closed as done, or
one he already decided and where nothing has moved since (the decision is on
its issue). Four parts, in this order, each "Nothing." when it is empty:

1. **A reply waiting on us:** someone else spoke last on our own report or
   pull request (step 4). Who, when, what they ask for. What to answer is the
   maintainer's call; offer to draft it.
2. **Can drop:** a patch or workaround whose fix is in our pin already (it
   can go now, nothing moves), or in a stable release or on the default
   branch of a project we pin by commit (it can go with an update: `check-emulator-update <name>`, reason D). Name it and where it
   lives in CabinetOS.
3. **Fixes a broken game or adds games:** a fix in a stable release, or on the
   default branch of a project we pin by commit, that makes a game we know is
   broken play, or brings games that did not play. Name the games and the
   next step, `check-emulator-update <name>`. For RomM, which we do not pin,
   say from which release the console could use it; whether it should is the
   maintainer's call, judged on RomM's documentation.
4. **For your information, nothing for you:** every other wait, one line
   each, in a player's words first: what it is, what moved and when (step 5),
   and where it stands: in a release we can take at the next update of that
   emulator, fixed but not released, still open upstream, closed without a
   fix, or cannot be checked (no report named, or the code is not on GitHub).
   Name each of our issues by its title as well as its number.

End with one line saying whether anything needs the maintainer. Whether a
pin moves is his call under
`docs/decisions/2026-10-23-when-an-emulator-pin-moves.md`; a fix in part 4
is not put to him as a reason on its own. Give the report to whoever asked;
on an issue, the same four parts paste as they are.
