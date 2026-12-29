# The console asks who is playing, anyone can have a PIN, and there is one Guest

- **Decided:** With two or more names, the console asks who is playing at start, after Sleep and when the screen comes back from off, never over a game. Lock in the Power menu asks at once. Anyone but Guest can set one PIN of their own, asked when they are picked; the owner's is also the console's, in Settings, as it was. Guest is one name, off until added.
- **Date:** 2026-12-25 (MMagTech, judged on the reference console)
- **Why:** A household shares the console, and starting as whoever played last put one person's play in another's saves. It is a deterrent, not security: anyone who can take the drive out has everything.
- **Not after the dim:** five minutes without a press is somebody making tea; the screen going off is somebody gone.
- **Two looks for the pad:** the whole screen beside the face picked at Who's playing?, where nothing is behind it, and the small panel over Home and Settings, so nobody is pulled away from where they were.
- **A forgotten PIN:** one code for every console, typed in place of the PIN of the face picked, clears that PIN. It is in the wiki, so it needs no phone, server or support. A key for it on the pad was tried and dropped, as it told a child there is a way round. For the same reason changing the code is a command over SSH (`--set-forgot-pin`) and not a row in Settings.
- **Guest is not on RomM:** no login, approval or key. Guest reads the library with the owner's sign-in, sees the owner's systems, and nothing a guest does leaves the console. Whoever picks Guest next is asked whether to keep the saves. It is kept out of `accounts.json`, so an older image, after Roll back, starts as the owner.
- **Developer access still needs the owner to have a PIN as it is turned on**, and turning the PIN off later leaves it on: SSH has a password of its own.
- **Numbers:** none
- **Replaces:** one PIN for the whole console, set by the owner (docs/SETTINGS.md, 2026-09-24), and starting as whoever played last.
