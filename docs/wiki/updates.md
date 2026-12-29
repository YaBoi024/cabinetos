# System updates

![System in Settings](../media/settings-system.webp)

CabinetOS Handheld updates as one piece: the system, the console and its emulators
arrive together as a single image, so they always match. (Eden and xemu come
from Flathub, at the versions the image names.) A small change downloads small.

## Update the console

Settings, **System**, **System update**. What each update changed:
[What's new](changelog.md), also on the console: Settings, **About**,
**What's new**, then scan the code with your phone.

1. The row checks and says *Up to date* or *Update available*, with the new
   version and its size. If it says *Needs RomM 5.5 or newer.* (or another
   version), the update needs a newer [RomM](romm.md) than your server
   runs: update the server first, and within a minute Download is back. The
   console keeps working as it is until then.
2. **Download** (the PIN, if one is set). The row shows the progress, then
   *Installing...*. You can keep playing meanwhile.
3. *Update ready*: **Restart now**, or **Later** to have it apply at the next
   restart or power off.

After the restart a notice says *Updated to ...*. If it says *Update didn't
apply*, the console is still on the version it had, and works as before.

**Check for updates**: **Manual** (the start) or **Weekly**. Weekly only
checks, on Home with no game running; downloading is always your choice.

The version is in Settings, **About**: the console's version, and the
[Bazzite](https://bazzite.gg) version it is built on.

## Roll back a bad update

If an update broke something, go back to the version before it: Settings,
**System**, **Roll back to ...** (the PIN, if one is set), then **Restart**.
Your games, saves and settings stay as they are.

- The version you left is skipped. System update says *Skipped ...* and does
  not offer it again. The next version is offered as usual.
- After the restart, Home says once which version was restored and offers a
  **Diagnostic report**. It helps to get the fault fixed.
- The row shows only when there is an older version on the console that can
  roll back too, so it first appears after your second update from the one
  that added it. After a rollback it is gone until the next update.

**If the console doesn't get as far as Settings**, plug in a keyboard. After a
start that went wrong, the next one shows a list of versions for five seconds:
pick the older one with the arrow keys and Enter. If the list doesn't show,
turn the console off as soon as it starts and turn it on again. A version
picked there is used for that start only, so roll back in Settings
afterwards, or update once a fix is out.

## The installer

An installed console never needs the installer again: it updates itself from
GitHub's container registry. A new USB stick is only needed to install another
console.
