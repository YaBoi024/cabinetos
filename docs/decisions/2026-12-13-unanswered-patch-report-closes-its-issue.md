# An unanswered patch report closes its issue

- **Decided:** A patch's CabinetOS issue is also closed when its upstream report has had no answer for a month. The patch stays, asserted in its build, and its upstream report stays a wait: its row in docs/reference/other-projects.md names the report, so the upstream and update checks still look at it.
- **Date:** 2026-12-13
- **Why:** The open issue added nothing the checks do not already do. When the pin moves, the update check reads every patch row and asks whether its report was fixed, and the build stops if the patch no longer fits. Upstream silence kept the issue open with no end, on a list meant for work still to do.
- **Numbers:** #534, "Azahar patch: each game sets its own folders (until Azahar fixes SetUserPath)", closed by this; azahar-emu/azahar#2694, "libretro: SetUserPath keeps old folders, so a second game uses the first game's saves", filed 2026-10-20, unanswered.
- **Replaces:** in `2026-11-01-declined-patch-gets-no-issue.md`, the issue staying open while upstream has not answered.
