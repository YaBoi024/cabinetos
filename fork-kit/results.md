# What to try on new hardware

A sheet of what to try when your version first runs on a machine CabinetOS was not built for, so you know what works before anyone else relies on it. Copy it into your own fork and fill it in there; it stays yours.

It names what CabinetOS does, not what any hardware needs. When something fails, the diagnostic report and the logs (fork-kit/README.md, "The diagnostic report and logs") are where to start, and the fix is yours to find and keep in your fork.

Try them in this order: each one leans on those above it.

| # | Try | It works when | Result | Notes |
|---|---|---|---|---|
| 1 | Switch the console to your image and restart | `sudo bootc status` names your image, and the console starts to Home | | |
| 2 | The picture on the TV | Home fills the screen at the TV's own size, with no tearing when the focus moves | | |
| 3 | Sound | A menu click is heard from the TV, and the volume keys change it | | |
| 4 | A controller, by cable and by Bluetooth | Each one moves the focus, and the battery shows for a wireless one | | |
| 5 | The network, wired and Wi-Fi | The console signs in to RomM and the Library fills | | |
| 6 | A game per kind | One system that plays inside CabinetOS (such as SNES or PlayStation) and one run as a program of its own (Switch, PlayStation 3, Xbox, Xbox 360 or Wii U), each with sound and the pad, and the pause menu opens | | |
| 7 | Saves reaching RomM | A save made in each game of row 6 is on the server after the game is left | | |
| 8 | Leaving a game and starting another | A second game starts after the first is left, without a restart | | |
| 9 | Power | The Power menu's restart and shut down work, and the screen turns off when idle and back on with a press | | |
| 10 | Remote Play, if you use it | A device connects and plays a game with sound | | |
| 11 | An update | A newer build of yours on `testing` is offered in Settings, System update, and the console starts on it | | |
| 12 | Going back | `sudo bootc rollback` and a restart bring back the image before | | |
| 13 | The diagnostic report | It is made, and its Image line names your image | | |

Write each result as it happened: what you did, what the screen showed, and the report's file name for anything that failed.
