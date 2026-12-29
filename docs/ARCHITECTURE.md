# CabinetOS architecture

How the code is laid out, what each part owns and must never do, and what
happens, step by step, in the flows that matter most. Written from the code
at the restructure of #398 ("Audit the code and restructure it for
contributors (main.cpp is 20,000 lines)"), October 2026. Start with
[CONTRIBUTING.md](../CONTRIBUTING.md) if you have not.

**When you change the layout, change this file in the same pull request**:
a new file, a moved job, a renamed part, or a change to who calls whom.

## 1. The map

### The repository

| Folder or file | What is in it | Where it ends up |
|---|---|---|
| `frontend/` | The console's one program, in C++20: `src/` (462 files, one folder; the Makefile compiles these, rcheevos and Sigil), `data/` (shaders, controller lists, `vectrex-overlays.json`, which Vectrex game takes which screen sheet, and `light-gun-games.txt`, which home games take a light gun, made by `tools/light-gun-games.py` with `light-gun-games-checked.txt`, the hand-kept changes to Batocera's list it reads, `four-player-games.txt`, which Genesis games take four players through which adapter, kept by hand, and `triforce-game-settings/`, the Dolphin game settings files with the patch codes two Triforce games need, one per game id, #618), `third_party/rcheevos/` (RetroAchievements, vendored), `third_party/sigil/` (Sigil, RomM's save library, vendored at the commit RomM builds in, for Switch saves), `covers/` (the stand-in library's covers), `tools/fake-nmcli/` (a stand-in network tool for trying first run) | `/usr/bin/cabinetos-frontend` |
| `frontend/ps2/` | The PlayStation 2 host around PCSX2, compiled by `cores/build-pcsx2.sh` into `cabinetos-ps2.so`, not by the frontend's Makefile (so a pull request to `main` never compiles it) | `/usr/lib/cabinetos/cores/` |
| `wiibridge/` | `cabinetos-wii-bridge`, a stand-in for each real Wii Remote and Balance Board: `bridge.cpp` finds each, makes its stand-in and runs the loop, `remote.cpp` holds a Remote's rules, which a board follows too, `board.cpp` the board's own, waiting for a starting game and offered until it takes it among them, and `mii.cpp` the Miis; GPL, its own program | `/usr/libexec/cabinetos-wii-bridge` |
| `linkup/` | `cabinetos-linkup`, LinkUp's own program, so a firewall can tell it from the frontend and off can mean off (#654): `conductor.cpp` (what it does: the frontend's commands, the server's events, one game with a friend), `noise.cpp` (Noise and the slow hash on OpenSSL; `noise-test.cpp` holds it to `noise-vectors.txt` and `proof-vectors.txt`, and `friend_sound.cpp` to a host's clock), `server_link.cpp` and `pairing.cpp` (every request to the LinkUp server), `keys.cpp` (what it keeps, in `/var/lib/cabinetos/linkup`), `box.cpp` (what two consoles seal for each other), `rtc.cpp` (webrtcbin, its ports, the links it gathers on: the cable when one is connected, never a tunnel; and its data channels), `capture.cpp`, `stream_host.cpp`, `stream_friend.cpp`, `friend_sound.cpp` (the friend's sound: a queue of its own, played through PipeWire at the host's pace), `bitrate.cpp`, `portmap.cpp`, `local_socket.cpp`, `hexutil.h` and `jsonutil.h` (hex, base64 and a few words over json-c), and `probe.cpp` (a console on the command line, for `tools/linkup-interop.sh`, not in the image). What it says to a server is `PROTOCOL.md` in MMagTech/cabinet-linkup, whose one tested release is pinned in `ci/linkup-server.txt` | `/usr/libexec/cabinetos-linkup` |
| `normalpriority/` | `libcabinetos-normal-priority.so`, 32- and 64-bit, which the console preloads into Linux Loader so a thread its games ask for at real-time priority starts at normal priority, and which keeps itself in the preload list Linux Loader sets for each game (#840); built and tested beside the frontend (`build-frontend.yml`) | `/usr/lib/cabinetos/linuxloader/normalpriority/` |
| `cores/` | How every emulator the image carries is built: `build-core.sh` (25 libretro cores, each pinned by commit in its `case` arm, OpenCDi's built with cargo, and FinalBurn Neo's list of where each game keeps its high scores), `fetch-mame.sh` (one more, MAME 0.289, libretro's own build fetched and checked at its pins, with its plugins and catalogue), `build-pcsx2.sh`, `build-cemu.sh`, `build-sm2emu.sh` (sm2-emu, Sega Model 2's emulator, a program of its own), `build-supermodel.sh` (Supermodel, Sega Model 3's, a program of its own too, with SDL2_net beside it), `build-xemu-chihiro.sh` (xemu-chihiro, Tovarichtch's xemu fork for Sega Chihiro, a program of its own too), `build-windowsarcadeloader.sh` (windowsarcadeloader, Windows Arcade's launcher and its Windows payloads, a program of its own, built by its own `build.sh` in `windowsarcadeloader-builder/`'s two containers, Fedora 45 and, for the one payload it compiles with Mono, Ubuntu 24.04's Mono), `build-shadps4.sh` (shadPS4, PlayStation 4's emulator, a program of its own, with three patches), `build-sunshine.sh` and their builder containers; `options/<core>.txt`, every option each core declares at its pin; `arcade-sets.sh`, each arcade emulator's catalogue from its own list at its pin (CI), Linux Loader's from aderumier's fork's source at the release `build_files/install-linuxloader.sh` pins, its makers' tables and Unity games among it, and windowsarcadeloader's from its source at the commit `build-windowsarcadeloader.sh` pins, with the files its games' Windows setups install, read from the loader's own installer code, tracked as `windows-arcade-files.txt`, which `tools/windows-arcade-admin.sh` reads | `/usr/lib/cabinetos/cores/` and the emulators' folders |
| `build_files/` | The image build's scripts: `build.sh` and the scripts it calls (remove the desktop, the storefronts and the help pages, set up the session, the branding), `install-*.sh` (one per piece the image carries; `install-linkup.sh` adds the one package LinkUp needs and fails the build if a GStreamer element it builds from is not there; `install-sinden.sh` adds Mono, which Sinden's light-gun software runs on, and fails the build if Sinden's files are not the ones it pins or a command the software runs is missing; `install-mame.sh` puts MAME 0.289 beside the cores, in a layer of its own; `install-sm2emu.sh` puts sm2-emu in `/usr/lib/cabinetos/sm2emu` and its catalogue beside the cores, `install-shadps4.sh` shadPS4 in `/usr/lib/cabinetos/shadps4`, `install-supermodel.sh` Supermodel in `/usr/lib/cabinetos/supermodel` and its catalogue the same way, `install-xemu-chihiro.sh` xemu-chihiro in `/usr/lib/cabinetos/xemu-chihiro` and its catalogue the same way, `install-linuxloader.sh` Linux Loader, aderumier's fork's release laid over the official AppImage, unpacked into `/usr/lib/cabinetos/linuxloader` with the image's libraries taken out and its catalogue beside the cores, and, called from `build.sh` with `packages`, the 32-bit packages it uses and pipewire-alsa's 32-bit half, `install-windowsarcadeloader.sh` windowsarcadeloader in `/usr/lib/cabinetos/windowsarcadeloader` in the loader's own layout, with GE-Proton11-17's Wine tree, pinned by checksum, in `wine-runners/`, Wine's and vkd3d's Windows files labelled `textrel_shlib_t` so Wine can load them from the composefs `/usr` (#772), and its catalogue and files list beside the cores, in a layer of its own, `install-rpcs3.sh` RPCS3 in `/usr/lib/cabinetos/rpcs3` with `rpcs3-config-database.json` beside it as `config_database.dat`: the snapshot of the RPCS3 team's per-game settings, which `tools/fetch-rpcs3-config-database.py` refreshes when the pin moves, with the pin it was taken against in `rpcs3-config-database.pin`, `install-xenia.sh` and `install-xenia-kinect.sh` the ordinary Xenia Edge in `/usr/lib/cabinetos/xenia` and its Kinect build in `/usr/lib/cabinetos/xenia-kinect` (#890), each its own release pinned by checksum, both unpacked by `lib.sh`'s `install_xenia_appimage`), `require-*.sh` (checks that fail the build), `sound-output-rule.sh` (the build fails if a WirePlumber update changes what the sound rule stands on, #655), `sound-backup-output.sh` (pipewire-pulse starts at login, so a backup output catches the sound while the TV's is gone, #228), `wifi-scan-rule.sh` (the build fails if a NetworkManager or wpa_supplicant update changes what the Wi-Fi scan rule replaces or stands on, or the power saving setting is not read, #666), `labels-old-consoles-know.sh` (the Containerfile's last step but the version: any file whose SELinux label is of a type Fedora 44's policy lacks gets the label Fedora 44's own rules give it, from `selinux-fedora44/types` and `selinux-fedora44/file_contexts`, so a console on an updater from before #785 can still put the image in; the build fails if one is left) | run once, inside the image build |
| `system_files/` | Files copied over the image as they are: the session script, systemd units, the root helpers in `usr/libexec/`, polkit rules, udev rules, the diagnostic report, which output plays the sound (`usr/share/wireplumber/`, a WirePlumber script and its setting file), Wi-Fi's background scans and power saving (`usr/lib/NetworkManager/`, a dispatcher script and a setting file), Sinden's light-gun software (`usr/lib/cabinetos/sinden/`, as Sinden ships it but for its camera library, rebuilt for Fedora) and what runs one copy of it for each gun while a light-gun game or the calibration screen wants the gun's aim (`usr/libexec/cabinetos-sinden`, `cabinetos-sinden@.service`, which the console starts and stops, and the polkit rule `70-cabinetos-sinden.rules` that lets it), the rule that keeps a gun's mouse and keyboard for the console alone (`72-cabinetos-light-gun.rules`), and a few files in `etc/` (the SSH settings, the update signing key, `adjtime`: the PC's clock in local time where no installer set it) | `/usr` and `/etc` |
| `ci/` | What the workflows run: collecting the build outputs (`stage-image-payload.sh`), the installer ISO repacked in CabinetOS's look after bootc-image-builder makes it (`brand-installer-iso.sh`, `build-disk.yml`; `tools/installer-vm.sh repack` runs it for test ISOs), the file a tester writes to a USB drive, made from the builder's raw disk and then booted in a VM (`make-portable-image.sh`, `check-portable-boots.sh`, `build-disk.yml`), the downloads put on Cloudflare R2 (`publish-to-r2.sh`, `build-disk.yml`), the key each core's build is cached under (`core-cache-key.sh`, `build-core.yml`), the outside files the image build needs, fetched once and kept in CI's cache (`fetch-pinned.sh`), what each layer of the image holds, failing the build if the build context is in one (`layer-report.sh`), and how much a console holding one image downloads to update to another (`compare-images.sh`), version numbers (`next-version.sh`), promoting the tested image (`promote-tested.sh`), watching the Bazzite base (`check-base-update.sh`, with `base-report.py` writing the pull request's notes and checks), whether each Flathub pin can still be downloaded (`check-flatpak-pins.sh`, `flatpak-pins.yml`), whether Sigil's pin is the commit the RomM the console needs builds in (`check-sigil-follows-romm.sh`, `sigil-pin.yml`), the checks every pull request runs (`checks.yml`: `check-romm-paths.sh`, `check-romm-api.py`, which holds what the RomM client sends and reads, `romm-api-uses.txt`, to RomM's own description of its API, `romm-api.json` (taken again by `fetch-romm-api.sh`), and which `romm-api.yml` runs each month against RomM's newest release, found by `newest-romm.sh` as `check-sigil-follows-romm.sh` finds it, `check-doc-paths.py`, `check-project-index.sh`, `check-long-files.sh`, `check-docs-list.sh`, `check-decisions.sh`, `check-licences.sh`, `check-rpcs3-snapshot.sh`, `check-vendored-copies.sh`, that each library copied into `frontend/third_party` is its own files unchanged, `check-code-and-docs-agree.py`, which holds what a pull request touches to the comments naming what is there, each header's functions being defined and no private address, and reads the whole tree for the skill of the same name, `check-linkup-no-network.sh`, that the frontend's LinkUp files hold no internet, and, inline in `checks.yml`, that the diagnostic report leaves saved faces out and whether the tracked Windows Arcade files list, `cores/windows-arcade-files.txt`, is the one the pins make), the one LinkUp server release the console is tested against (`linkup-server.txt`, by digest; `build-frontend.yml` runs `tools/linkup-interop.sh` against it), and the frontend's checks and reports (`build-frontend.yml`: `check-new-warnings.sh`, `run-self-tests.sh`, which `memory-check.yml` also runs on a build with AddressSanitizer on each push to `testing`, `list-arcade-changes.sh`, every arcade game whose emulator a catalogue change would move, `report-unused-code.sh`, which calls `warn-unused-touched.sh`) | GitHub Actions |
| `.github/` | The workflows, the issue form for players and the one for the fork kit's own faults, and the pull request template | GitHub |
| `fork-kit/` | The kit for running a version of one's own in a fork (#860): `README.md`, the guide; `setup.sh`, which makes a fork's changes (its Bazzite, its image, its key, its links) and keeps the answers in `my-version.env`, which CabinetOS never has; `keep-up.sh`, which takes CabinetOS's main into a fork and pushes to its `testing`; `check.sh`, which says how a fork stands against CabinetOS; `results.md`, what to try on new hardware. `.github/workflows/fork-kit.yml` runs them on CabinetOS's pull requests and only warns | nowhere; run on a person's own computer |
| `tools/` | Test and maintenance tools, run by hand; they take their machines from the environment (CONTRIBUTING.md, "Running and testing"). One also runs in the image build: `fetch-vectrex-overlays.py`, which `build.yml` runs to fetch the Vectrex screen sheets (#224) into the payload. `light-gun-games.py` makes the home light-gun list (`frontend/data/light-gun-games.txt`) from Batocera's list and the dump databases at their pins, run by hand when a pin moves or the hand-kept changes do. One is run by people outside the project: `windows-arcade-admin.sh`, the library owner's script for RomM's TeknoParrot platform, on a Mac, Linux or Windows through WSL, with three jobs, `files` (downloads every Windows file the pinned loader's games need, as `cores/windows-arcade-files.txt` lists them, checks each and packs them into `windows-arcade-files.tar` for RomM's firmware), `games` (writes a game's `<gameid>.windowsloader` file into its folder, zip or 7z, the game picked from the loader's own list by name) and `linux-files` (packs the PhysX and FMOD libraries Linux Loader's games load, from the owner's own TeknoParrot folder and FMOD download, into `linux-arcade-files.tar` for RomM's firmware). It runs nothing of Windows and changes nothing else in a game; the wiki walks the owner through it | nowhere |
| `disk_config/` | The installer, test-disk and portable-disk layouts (`iso.toml`, `disk.toml`, `portable.toml`), and the installer's look, which `ci/brand-installer-iso.sh` puts on the ISO: its boot menu (`grub.cfg`, with `grub-theme.txt` and `grub-background.png` under UEFI), Anaconda's settings, stylesheet and logo (`installer.conf`, `installer.css`, `installer-logo.png` and its `@2x`), and its title without Fedora's version (`installer-en.po`), and the line with moving dots while it loads (`installer-wait.sh`, `installer-wait.service`). The pictures are drawn by `tools/make-installer-art.py` | the installer ISO |
| `licences/` | The full licence texts the image ships, and `SOURCES`, where each comes from | `/usr/share/licenses/` |
| `docs/` | The decisions (`decisions/`, one small file each) and the old record they replace (`PROJECT.md`, frozen on 2026-10-23), the lessons, `reference/` (long lists to look one thing up in: what leans on other projects, every self-test), the website (`index.html`, `wiki/`, and `assets/` with its styles and the wiki's search, `search.js`; served by GitHub Pages), and `history/`: docs that describe the project as it was, each saying what replaced it | only `docs/LICENCES.md` |
| `Containerfile` | The image: the Bazzite base pinned by digest, then the build scripts in several layers | |
| `Justfile`, `cabinetos.env` | The build recipes CI calls, and their parameters | |
| `base-manifest.txt` | The base image's package list, for the monthly base-update check | |
| `AGENTS.md`, `CLAUDE.md` | What an AI coding tool reads before it changes anything: `AGENTS.md` for any tool, `CLAUDE.md` for Claude Code, which holds the seven rules for every change that both point to | nowhere |
| `.claude/skills/` | One folder per skill, named for the job it does, each a `SKILL.md` of plain Markdown that any AI tool can read as instructions; the first is `check-emulator-update`, `check-code-and-docs-agree` is the full read-only audit of the code against the docs, for before a release or with the monthly base update, and `check-security-fixes` reads every pin of ours that takes in outside data (Sunshine, rcheevos, the emulators) for publicly known security holes, with the monthly base update, which covers what comes from Bazzite | nowhere |

### frontend/src

Each file opens with a comment saying what it holds; read that first.
Where a screen and the App's side of the same feature would share a name,
the screen's file says so: `libraryscreen.cpp`, `searchscreen.cpp` and
`detailscreen.cpp` are screens, and `library.cpp`, `search.cpp` and
`detail.cpp` are the App's side. A `*flow.cpp` file is the App's side of
one feature, most of them reached from Settings. Every App member function
is in the file named for its feature, and
`grep -n 'App::name(' frontend/src/*.cpp` finds it.

| Area | Files |
|---|---|
| Start and the frame | `main.cpp` (main() and App::run, the start-up in order), `cli.cpp` (every flag but `--check-option-tables`, which `main()` answers before the App exists), `startup.cpp` (start-up and shutdown steps), `frame.cpp` (the frame loop; its order is the behaviour), `input.cpp` (every event, in the order that decides who gets it), `nav.cpp`, `bar.cpp` (the top bar), `curtain.cpp` |
| The App | `app.h` (everything the program holds, as one struct), `actions.cpp` (the one place a screen's request is answered) |
| Screens | `screens.h` (what they share), `libraryscreen.cpp`, `grid.cpp` (a grid of games, a platform's, a collection's or the Arcade tile's, and where a press moves its focus, `gridStep`: a fresh Right or Left reads on across the rows, a held one, `App::navigate` told so by `App::repeatHeld`, stops at the row's end, #765), `searchscreen.cpp`, `detailscreen.cpp` (a game's page), `settings.cpp`, `accountpanel.cpp`, `whosplaying.cpp` (Who's playing?: the names in a row, one of them beside their PIN pad, and when it asks, `whosplaying::ask` and `cameBack`), `qrlink.cpp`, `choice.cpp`, `pin.cpp`, `keyboard.cpp`, `downloads.cpp`, `manualview.cpp` (a game's manual; its pages are `manual.cpp`, the base image's `pdfinfo` and `pdftoppm` run on a worker), `achlist.cpp`, `startscreen.cpp` |
| App code that draws its own screen | `home.cpp` (Home), `setup.cpp` (first run; its rules are `firstrun.cpp`, with `firstrun_internal.h`), `serverwait.cpp` (the wait for the server at start). These act as well as draw: first run pairs and joins networks, the wait talks to the server |
| Drawing | `ui.h`/`ui.cpp` (the primitives), `design.h` (the design system's numbers), `motion.h`, `text.cpp`, `image.cpp` (covers: what is on the screen loaded first, what a scroll passed taken off the queue unloaded, `ui::Want`), `imagecodec.cpp`, `card.h`, `panels.h`, `screenparts.cpp` (what more than one screen draws: a cover, in the menus' colour while it loads and with the game's name on it when it has none, its kept mark (`drawKeptMark`), and its old picture kept until a cover RomM changed is in (`coverUnder`, `coverInHand`, #730); the Library's pills (`drawPill`); the cover meter `--cover-meter` reads (`setCoverMeter`); the press prompt, a tick (Downloads' rows, the light guns' calibration finish), and the focused game's line beside a heading that Home, a grid and Search share, which ends with a greyed game's reason, or with the controller it needs and nobody has on, from `App::controllersOn` in `launch.cpp`: *Needs a controller*, *Needs a Wii Remote*), `look.cpp` (the menus' colour), `looks.cpp` (a system's screen looks, and beside each look that bends the picture the settings that draw it flat), `vectrexsheets.cpp` (a Vectrex game's screen sheet over its picture, the picture fitted inside it, and the pause menu's Overlays choice, #224), `backdrop.cpp`, `notice.cpp` and `noticegallery.h` (the short messages), `qr.cpp` and `qrtexture.h`, `timewords.cpp`, `capture.h` (the SIGUSR1 picture), `shaders.inc` |
| The RomM client | `romm.h` (its face and its rules), `romm_types.h` (what it hands back), `romm_internal.h`, `romm_http.cpp` (every request goes out here, and only to the RomM server, #380; and which tokens are still in use, `romm::tokenHeld`), `romm_pairing.cpp` (reaching and pairing, and a token revoking itself), `romm_library.cpp`, `romm_playdata.cpp`, `romm_snapshots.cpp` (RomM 5.5's save channels: a game's channels listed, a channel's history, a snapshot pushed and RomM's answer read, RomM's content hash of a save or a state, and a game's channels written back in RomM's form for the console's copy of them, #346), `romm_codes.cpp` (the codes RomM has none of, read off a Wii, GameCube or Wii U game's file, and whether an Xbox 360 game needs a Kinect, by `xex.cpp`; a folder game's off its own game file by its id, from its list of files, #863), `romm_codes_test.cpp` (`--game-codes-test`), `convert.cpp` (the formats no emulator here opens and what RomM converts each to, one list; whether RomM converts, kept for a start with no server; what is greyed for it, and the fetch, #877), `convert_test.cpp` (`--convert-test`), `romm_racetest.cpp`, `romm_snapshots_test.cpp` (`--romm-snapshots-test`), `romm_tokens_test.cpp` (`--token-revoke-test`, for `tokenrevoke.cpp` and what the client does for it) |
| Library data | `library.cpp` (the store of cards, the shelves, and the Library's tiles: one per platform, and one, Arcade, for every arcade folder, `teknoparrot`, the Windows arcade games', among them, `tileGroups`; what Home and the Library are made from asked of RomM and built in two halves, `readLibrary` and `putLibrary`, whole at start, at an account switch and back online, and in place while the console is on; the read also learns, once per game, each Lindbergh game's program and each Windows arcade game's id, `lindberghprograms.cpp`; for a game kept as one zip or 7z that RomM listed nothing inside, the answer, none, is held in memory only, so it shows Not supported at once and is asked of RomM again at every read), `libraryrefresh.cpp` (when Home and the Library may ask RomM again, the one read out and its answer put into the live library, and where Home's highlight goes; the same lists built again from what is in hand as the light guns or the Wii Remotes come and go or RomM starts or stops converting, `whatPlaysNow` and `followWhatPlaysOnScreen`, #575, #781, #877; `--library-refresh-test`, #730), `hiddensystems.cpp` (the systems a person has hidden, #886: their list, `hidden-systems.json` in the person's folder; what is added to a request so RomM leaves their games out, `ask`; which games are theirs, for the collections' counts, `fetchGames` and `left`; and the App's side, Y's question, the panel in Settings and what is on the screen following at once, `App::setHidden`; `--hidden-systems-test`, `hiddensystems_test.cpp`), `romm_standin.h` (a stand-in RomM on loopback, which that test and `--library-refresh-test` ask), `glide.cpp` (how a row of Home, the Library's tiles, Settings' rows, a panel's answers, a grid of games and Search's results get to what a change made of them: what stayed slides, what came or went fades; which is which, `glide::follow`, by each screen's own rule, `rowsFrom` in `settings.cpp` and `answersFrom` in `choice.cpp`), `catalog.cpp` and `catalog_internal.h` (which platforms play, on which core), `arcadematch.cpp` (which emulator plays an arcade game, from its zip's name for a grid and its files at Play, a light-gun game only on an emulator handed a gun while one is plugged in and greyed otherwise (`setGunReady`, which `startup.cpp` sets from `lightgun.h`), the greyed one still naming the emulator that plays it, in its answer and in `catalog.cpp`'s coverage, so its save is fetched for offline (`offline_sync.cpp`), a converted Chihiro image's name and the ID in its boot.id, a Lindbergh game's program and its fingerprint, and that version's own picture size, `lindberghSize`, or a Windows arcade game's `<gameid>.windowsloader` file, by its name among RomM's list of the game's files for a grid and found at the top of its folder or one folder down at Play, or for a TeknoParrot game with no such file a program or a Unity game Linux Loader lists (`teknoParrotNamed` for a grid; `linuxLoaderGame`, `playerBeside` and `linuxLoaderVersion`, the code's fingerprint, a 64-bit g7 program's dynamic section's address (`g7Fingerprint`), else the whole file's, at Play), against the catalogues `cores/arcade-sets.sh` makes; whether a platform is the Windows arcade games', RomM's own `teknoparrot`, `isWindowsSlug`; what windowsarcadeloader's catalogue gives a Windows game's setup and start, its Windows setup's name, the verbs the loader installs in it, picture options and runner, `windowsGame`, and the files `windowsarcadeloader.files` lists, `windowsFiles`; and reading a zip's or 7z's files, a CHD's SHA1 and a Chihiro image's ID), `covercache.cpp` (covers kept on the drive, held under 1 GB as they are written, the least recently used going first), `covertiles.cpp` (the cover a shelf, a grid or Search draws: RomM's large cover shrunk once to the most a tile shows and kept on the drive under a name of its own, `romm::coverOfSize`; and every game's made ahead, one at a time, while no game is on, up to three quarters of the drive's budget, `covertiles::Ahead`), `coverfill.cpp` (the Library's platform covers, and the games' tile covers offered to `covertiles::Ahead`, `App::pumpCoversAhead`), `search.cpp`, `codecache.cpp` and `gametdb.cpp` (game codes and controller lists read off files), `samplelibrary.h` (the stand-in library) |
| A launch and a game in play | `launch.cpp` (the frame thread's half; FinalBurn Neo's list of where each game keeps its high scores linked into the system folder), `launch_routes.cpp` (the worker; a Lindbergh game's, a Windows arcade game's and a pinball table's whole folder share `wholeFolder`, the table's found in it by `pinballFolder`; a Lindbergh game, and a TeknoParrot game with no `.windowsloader` file, chosen in Linux Loader by its program's fingerprint or its Unity data folder, `linuxLoaderFolder`; room for what AnyBOR unpacks from an OpenBOR zip), `play.cpp` (in play, and leaving; a game AnyBOR refused closed, `watchCoreRefusal`), `arcadesettings.cpp` (holding Start in an arcade game opens its own settings), `mamehome.cpp` (MAME 0.289's home folder before each of its games: its plugins, the ini that starts its high scores, and this person's scores; and in a light-gun game every player's crosshair off in the game's own settings file, `crosshairsOff`, `--mame-home-test`), `screenview.cpp` (L3 shows a DS or 3DS game's screens both, top or bottom; the DS's lid on R2), `pace.cpp` (the game frame), `pausemenu.cpp`, `gamesession.h`, `romfile.cpp` (what to hand a core), `lindberghprograms.cpp` (what each Lindbergh game and each TeknoParrot game in RomM holds, a Lindbergh game's program, a Windows game's `.windowsloader` id, or for a TeknoParrot game without one the Linux Loader program or Unity data folder it holds, asked of RomM once and kept with the size RomM gave the game, in `config/lindbergh-programs.json` and `config/windows-arcade-games.json`, for the grids and Play), `ncch.cpp` (whether a 3DS file is one Azahar plays: an encrypted dump or a CIA is refused before the core; and whether a name is a CIA's, the games `catalog.cpp` hides from every list), `disc.cpp`, `discs.cpp`, `rewind.cpp`, `states.cpp`, `presswriter.cpp` (what a press of Save state or Screenshot leaves, written off the frame thread), `rumble.cpp` |
| The libretro host | `core.h`, `core.cpp`, `core_state.h`, `core_*.cpp` (discs, hardware rendering, input, memory, options, picture, PS2; the input with the RetroPad's A and Y swapped for CD-i, `swapAAndY`, which `core.cpp` turns on by OpenCDi's name), `netblock.cpp` (no emulator in the program reaches the network: the program's own `socket`, name lookups and `pthread_create`, exported for every library, refuse an emulator library's; `core.cpp` and `ps2.cpp` tell it what they load), `vkhost.cpp`, `vkhost_state.h`, `vkbridge.cpp`, `libretro.h` and `libretro_vulkan.h` (the libretro API, the RetroArch team's), and the console's three option tables: `coreoptions.cpp` (set on purpose for every game, and `regionOptions`, a CD-i game's PAL or NTSC from its regions in RomM, which `launch.cpp` lays over them and Picture quality's), `quality.cpp` (Picture quality) and `sysopts.cpp` (a system's pause-menu options); `screenfx.cpp` (screen looks: RetroArch's presets run, each handed the game's picture no larger than the space it draws into, with a look's flat settings over them in a light-gun game) |
| PlayStation 2 | `ps2.cpp`, `ps2window.cpp`, `overlaywin.cpp`, and `frontend/ps2/` (its `CabinetPS2Bios.cpp` chooses each game's BIOS by the game's region; its `CabinetPS2Gun.cpp` makes a light gun the GunCon 2 in a USB port; its `CabinetPS2Slots.h` is the one table of which PCSX2 controller slots each player is in, without the multitaps and with one in each port, which `ps2.cpp` includes too) |
| Emulators run as programs | `standalone.h`, `standalone.cpp`, `standalone_internal.h` (what the emulators' own files share), `updates.cpp` (a Switch, PS3, PS4 or Xbox 360 game's updates and DLC, #181: which of RomM's files they are, where they go in the game's folder, dropping one the server no longer lists, the log's one line per file at each Play, `updates::say`, and the note of which update each person's saves were made on, `updates::noteSaveUpdate`; called by `launch_routes.cpp` and the three emulators' files), `standalone_play.cpp` (also the pause over the game, for its pause menu or the light guns' calibration screen, `pauseStandalone`, and what the console draws over the game in play: the dim, the pointer for a game touched through the console, the Vita's, and the light gun's border around the whole screen over a light-gun game handed the guns, which cannot shrink the program's picture, unless the program draws its own, `ownGunBorder`; and the guns handed to that game, made with it and gone with it, `endProgramGuns`, #575; for a program that reads no gun, only a stick, each gun's aim laid onto its picture on its player's right stick and its buttons pressed on that player's virtual controller, and for one handed the virtual guns, gun 1's Start, coin and D-pad pressed on player 1's too, by `lightgun::padPresses`, rule 4, and on the PS3 with no pad seated its front right as Cross, for the PS3's own boxes, `standalone::gunPadPresses`, `gunsOnPads`; and the launch curtain held over a pinball table until VPX says it is up, a first start's Reset pressed behind it, `followPinballCurtain`), `standalone_eden.cpp`, `standalone_xemu.cpp`, `standalone_rpcs3.cpp`, `standalone_xenia.cpp` (also what both of Xenia's builds are given, `edgeArgs`), `standalone_kinect.cpp` (Xbox 360 games that need a Kinect, #890, in Xenia's Kinect build: Microsoft's system update found in `bios/` and handed over at every start, `isSystemUpdate`, the one content folder it is handed, links to each person's own folder for the game and to the saved faces, which stay in its home and out of every save, `kinectContent`, the file of keys two games want, `titleKeysBeside`, the person's own profile ID, and what its own exit codes mean, `kinectEnd`), `kinectpeople.cpp` (everybody in a Kinect game, #890: each person's save of it and of the Avatar Editor fetched with their own sign-in before the start, `fetch`, on the launch worker; put in their own folders with their avatar, `Others::begin`; and what each one other than whoever pressed Play changed sent to their own account after it, `Others::end`, both from `standalone_play.cpp`; `kinectpeople_test.cpp`, `--kinect-people-test`), `standalone_cemu.cpp`, `standalone_vita3k.cpp`, `standalone_shadps4.cpp` (PlayStation 4, #710: shadPS4's settings and its four people, each person's folder for a game as its `home`, the game with its newest update and its add-ons as links under the names it looks for, another program of the same game started when it asks over its output, and the last whole copy of each save, put back when one was cut off), `standalone_sm2emu.cpp` (Sega Model 2: sm2-emu's settings, written whole in the person's folder for the game, with a game's buttons on a fight stick where the stick's rules put them, and in a light-gun game its gun mode on the virtual guns, `sm2emuGunLines`), `standalone_supermodel.cpp` (Sega Model 3: Supermodel's settings, written whole in its home, which is its working folder, with the person's NVRAM folder for the game linked in, and its buttons laid out the same way; in a light-gun game each gun's aim first on its player's right stick, and where it draws the game, `supermodelGunPicture`, for laying the aim there), `standalone_chihiro.cpp` (Sega Chihiro: xemu-chihiro's settings, written whole in the person's folder for the game, which is its data folder, `chihiroSettings`; the board's files taken out of RomM's BIOS zips into its home once for everyone; a player's card found again by its name; its shader caches linked to one folder in its home; in a light-gun game each player's gun the virtual gun it names by its ids, `chihiroGunIdentity`, and its buttons by the fork's pointer numbers, `gunButton`), `standalone_lindbergh.cpp` (Sega Lindbergh and the TeknoParrot games of other boards: Linux Loader's settings and controls, written whole before every start in its home's `run/`, a path with no space, the same for every game of a board, the other boards' inputs read by each virtual controller's and gun's event node, which `vpad.cpp` and `vgun.cpp` give (`eventNode`), `evdevControls`, and their guns as virtual guns (`standalone.cpp`, `gunsFor`); Linux Loader started with the console's normal-priority library preloaded (`normalpriority/`) and the library owner's PhysX and FMOD on its games' library path, `linux-arcade-files.tar` from RomM's TeknoParrot firmware unpacked in `bios/linux-arcade-files/`, a game that asks for one with no such file stopped and any other library it asks for that is nowhere named in the log (`linuxArcadeFiles`, which `launch_routes.cpp`, `linuxLoaderFolder`, asks before a start); a TeknoParrot game's folder under this person's layer, `lindberghBeforeStart`; the board's files and a player's cards in the person's folder for the game; and its sandbox's own empty `/var/tmp`, never a place for a game's folder; a light-gun game's guns on each player's right stick, and where the loader draws a version of its own size, `lindberghGunPicture`), `standalone_windows.cpp` (Windows arcade boards: windowsarcadeloader's root in its home, links to the image's files and a real Windows setup folder, and its settings layer, written whole before every start, the same for every game but for the game's own picture options, set by the level, `windowsLayer`; the game's folder under this person's layer through fuse-overlayfs, `layGameFolder`, which Linux Loader's TeknoParrot games share, and the one Windows setup under another through bwrap's overlay, in a process space of its own, so neither is ever written; the game's own registry keys kept and laid back; what of the two layers is the save, `windowsSaveFile`; in a light-gun game its own gun reader on the virtual guns and its own border, `windowsGunInput` and `windowsGunEnv`; and the Windows setup built once from the library owner's file with no network, `windowsSetup`, pass after pass for as long as each puts in a verb the last left out, every pass in `logs/windowsarcadeloader-setup.log`, and `--windows-setup-test`), `standalone_vpx.cpp` (pinball tables, #812: Visual Pinball X's `VPinballX.ini` written whole in its home before every start, and the table's own `<table>.ini` handed to it as `table.ini` there with the console's settings over it, so nothing is written in the table's folder for settings, `prepareVpx`; the same controls on every player's virtual controller, its Guide VPX's Reset; the picture's size by the level, `quality::vpinballLines`; the score corner by the player's Score row in the pause menu (`pausemenu.cpp`), kept in `config/vpinball-score.json`, else on for a table with no machine ROM; what of the table's folder is the save, PinMAME's `pinmame/nvram/` and `pinmame/cfg/` and the script's `user/VPReg.ini`, put in before a start and taken out after it with the note in the game's folder, as for xemu, `vpxBeforeStart` and `vpxAfterEnd`; the machine memory a table's folder came with, copied aside in the folder (`.cabinetos-memory/`) as it is unpacked, `keepTableMemory`, which a person with no machine memory in their save starts from; and whether a start is a table's first for this person on a machine with nothing to start from, no memory in their save and none the folder came with, `pressesResetFirst`), `vpad.cpp` (the virtual controllers: the plain uinput ones, and beside each one for RPCS3 a motion device that carries the player's tilt, #683, and a guitar's seat sent in a PS3 guitar's shape, its tilt on its own motion device (`guitar.h`), and for xemu-chihiro the d-pad moving the left stick too, and for a Windows arcade game whose profile lays out no pad of its own, each pad player's eight buttons turned to where the console's other arcade systems put them, judged per player at each press so a known fight stick is sent as it is, `arcadePadButton`; which kind an emulator gets, whether it is told about guitars, and the d-pad on the stick, are switches on its row, and the Windows arcade game's turn is asked of `standalone.cpp` per game, `turnsArcadePads`), `vdualsense.cpp` (the stand-in DualSense Eden, Cemu, Vita3K and shadPS4 are given in place of the plain controller, #669: a `/dev/uhid` device with Sony's id, which the kernel's own PlayStation driver turns into a gamepad, a motion device and a touchpad sharing one uniq, so the emulator's SDL pairs the player's tilt by itself, and for a pad without sensors one whose motion device the emulator cannot open; its report thread, the driver's three questions answered, rumble back, and `--dualsense-test`), `vtouch.cpp` (the virtual touch screen the pointer touches with, and gamescope passing touch through), `vgun.cpp` (the virtual light guns, one per player in a light-gun game of a program that reads guns itself, each written from the gun reader's own thread as the game sees the gun, #575; `--virtual-gun-test`), `standalone_guns_test.cpp` (`--program-gun-test`: what each program's settings say of the guns), `standalone_settings_test.cpp` (`--program-settings-test`: each settings file written for a program holds each table once and each key once in it), `standalone_vpx_test.cpp` (`--pinball-memory-test`: a pinball table's own machine memory starts each new player, and no player's memory reaches another), `standalone_shadps4_test.cpp` (`--ps4-test`: a PS4 game's update, add-ons, people and saves, on `.zar` files it makes), `xtitles.cpp`, `xboxhdd.cpp`, `x360profile.cpp` (the Xbox 360 profile a game is signed in to: one ID for every person in the ordinary Xenia, a person's own in the Kinect build), `x360avatar.cpp` (the avatar in a profile's dashboard file: read, replaced or added, the rest left as it is), `xex.cpp` (an Xbox 360 game's own header, off the disk or off RomM: its title and edition, and the mark that it needs a Kinect, which is what sends it to the Kinect build, and an update's and DLC's package; `xex_test.cpp`, `--xbox-kinect-mark-test`), `dolphinprep.cpp` (Dolphin before a GameCube, Wii or Triforce game boots: its settings, its shader cache, the Balance Board's slot, and for Triforce the board's BIOS copied where the core reads it and the Mario Karts' patch codes laid over the person's game settings, `prepareTriforce`) |
| Saves and states | `savetable.cpp` (what each core writes, where, which of its files it writes only as the game closes, which save is an arcade board's own memory that the emulator writes as the board runs (`SaveForm::boardMemory`), whose battery travels with the cartridge's clock or with Saturn's cartridge beside it, and its two tags on RomM: `emulatorTag` for states, `saveTag` for saves; how RomM hands each core another emulator's save, the core's name in Sigil's spelling with the options and profile a request names, `saveForm`, and the check such a save must pass, `SaveCheck`; which files under a folder save's root are the save, `inDirectorySave`, windowsarcadeloader's by `standalone::windowsSaveFile`; which systems have states and rewind, `snapshotsAllowed` and `rewindAllowed`), `saves.cpp` (gathering and restoring all three kinds of save: `syncSave`, `syncDirSave` and `syncFileSaves` each write this console's copy when the save changed and send nothing, a battery that is the same save in another length being no change (`sameBattery`); and, for a start, fetching what RomM holds of the game's save, another emulator's asked of RomM in this console's form and checked, `toOwnForm`, writing the one the start continues from, keeping a save it replaces aside first, and the notes the start leaves), `savepick.cpp` (which save a start continues from, the one rule: RomM's save channels and its saves from before them weighed together, another emulator's in a channel, in none or kept out of one named to be asked for, but never a snapshot whose push named this console's emulator nor the snapshot the console holds, whatever name RomM files its save under (`ownForm`), a save not yet sent winning when the start could not send it first, a save of the console's own that RomM kept beside a channel's current never losing to an older one, and whether the start says "Continuing from another device"; and which of RomM's saves from before channels a start brings into a channel, #346), `savepush.cpp` (leaving a game: what a session left marked as one owed snapshot, where it is aimed, and RomM's answer settled, one push of a game at a time, a state RomM cannot hash left on the console; a start's own push of what it still owes, before it picks, `settleBeforeStart`; a save from before channels brought into a channel by the start that took it, and a save's marker from before them made the game's push; a state marked owed in it as Save state makes it, and the states a game offers and a push names: the three newest under the console's own name, from that push and from wherever they are on RomM; with `--save-push-test` in `savepush_test.cpp`, #346), `savepicture.cpp` (the save's own picture: the game's save looked at once a second, a battery by `sameBattery` while it runs, and a picture of the game taken about a second after it stops changing, or only as the game is left for an arcade board's memory, which changes with nobody saving, the core's frame or, for an emulator run as a program and PlayStation 2 in its own window while it plays, gamescope's, asked from a worker so the main loop that feeds PS2's sound never waits, and cut to the game when the black down both its sides proves to be bars (`cutBars`), kept in the person's pending folder until it goes with that save; with `--save-picture-test` in `savepicture_test.cpp`, #346), `dirsave.cpp` and `filesave.cpp` (their helpers; a folder save's zip in Sigil's unit for Wii, 3DS and Switch, `ZipShape`; a folder whose one file travels as that file, Chihiro's, `aloneInFolder` in `saves.cpp`), `switchsave.cpp` (Switch, the one system converted on the console: a game's title ID read from its dump with the keys Eden is given, and another app's save restored for Eden, through Sigil), `states.cpp` (Save state and Load latest state, and screenshots: what the core is asked for), `presswriter.cpp` (what they leave on the drive, written by workers while the game runs: a state, marked owed as soon as it is there, then its picture; a screenshot, then queued; all of it finished as the game is left, #726), `statefile.cpp` (a state file's layout: the core's bytes alone, or RetroArch's RASTATE blocks with the achievement progress), `savemirror.cpp` (RomM's saves and save channels as last seen, and the snapshot the console holds of each game), `uploader.cpp` (the queue: a game's snapshot, with its save and states, screenshots, time played and favourites), `pending.cpp` (the markers), `offline_sync.cpp`, `playtime.cpp`, `favorites.cpp`; the requests themselves are in `romm_playdata.cpp`, and RomM 5.5's save channels and snapshots in `romm_snapshots.cpp` |
| Storage | `storage.h` (where everything lives, and `pointAt`, a link made or moved), `storage_internal.h`, `locations.cpp`, `cache.cpp`, `drives.cpp`, `drives_fs.cpp`, `udisks.cpp`, `users.cpp`, `accounts.cpp` (each person: name, picture, colour and sound theme, and their PIN if they set one; the code for a forgotten PIN, which `--set-forgot-pin` changes over SSH; and whose sign-in the console uses, `signInId`), `guest.cpp` (Guest, somebody with no name on RomM: whether there is one, what they left, starting fresh and removing them; a client signed in for Guest is refused everything of a person's in `romm_http.cpp`, and the upload queue takes nothing of theirs, `Uploader::enqueue`), `accountremove.cpp`, `tokenrevoke.cpp` (the tokens the console is done with, revoked on RomM: a re-pairing's old one, a removed person's, and everybody's at Sign out, #545), `fileio.cpp` (every file the console replaces goes through its `writeBytes`: a temporary, fsync, a rename, the folder synced so the name is on the drive too; `syncDrive` waits for one drive, and `keepsSizeWithBytes` says which drives need no care after a power cut, #559; `readToEnd` reads a sysfs file whole, which says it is bigger than it is), `unsettled.cpp` (the files a launch marked complete that their drive may not have yet, listed on the console's own drive and deleted at that game's next start after a power cut, #559), `prefs.cpp`, `gonegames.cpp` (a game RomM no longer has leaves the drive at a start with the server there, with its record, covers, saves, states and screenshots, #625) |
| Controllers | `kinect.cpp` (the Kinect for Xbox 360 as a device, #890, on a thread of its own: whether one that works is plugged in, its camera switched on for a Kinect game and off at every other time, the light guns' software held back until it is, `gunaim::setHeld`, and its projector and light off after a game however it ended; `kinect_test.cpp`, `--kinect-test`), `multitap.cpp` (four players through the console's own adapter on PS1, PS2, Saturn, SNES, NES and Genesis: one rule, `multitap::decide`, asked by `launch.cpp` as a game starts, on Genesis only for a game on `four-player-games.txt`, which `launch_routes.cpp` asks by the cartridge's fingerprint as the worker finishes (`multitap::listed`, through `lightgun_games.cpp`'s `cartridgeFingerprint`), the list saying EA's 4 Way Play or Sega's Team Player in port 1 or port 2, which gives the core options it adds and the device `core_input.cpp`'s `padDeviceAt` puts in each player's port, and says one `[multitap]` line; on PS1 player 2 is also in the console's second socket, which `core_input.cpp` answers through `copyOf`; on Saturn the adapter is in the second socket, and `core_memory.cpp`'s `Core::loadState` tells every port again after a state, since Beetle Saturn's states carry their devices; with fewer than three players, a guitar or a light-gun game it changes nothing), `players.cpp` (which pad is which player, and whoever presses Play leading the game, player 1 for it, or with every guitar first for a guitar's start, #782, from `LaunchJob::startedByPad`, which `actions.cpp`'s Play, `states.cpp`'s state, `home.cpp`'s Resume and `linkupsession.cpp`'s start of a LinkUp host's game, from the controller that picked it in `linkup.cpp`, set from `input.cpp`'s note of the press, and `discs.cpp`'s Start over on disc N from the player 1 the game had, and `launch.cpp` hands it as the game starts, `players::startedBy`, which `linkup.cpp` also calls with the controller that pressed a LinkUp friend's Join, `frame.cpp` counting the friend's session as a game so the order holds to its end; a Wii Remote, which has no number here, leads by `launch.cpp` giving it the first port in a Wii game it can play, `Core::setRealRemotes` and `tellRemotePorts` in `core_input.cpp`, #873, `--wii-remote-leads-test` in `core_input_test.cpp`; the Controllers panel, `controllers.cpp`, sets no number; it refuses to seat the console's own stand-in controllers, told by their name, since the stand-in DualSense carries a real pad's id; and which pads were used in the game, marked at a press other than Home by `input.cpp`, and by `standalone_play.cpp` while an emulator of its own has the controllers, and asked by both as a pad goes off: only a pad used in the game pauses it), `tilt.cpp` (a seated pad's motion sensors, its accelerometer and gyroscope, turned on for a player's seat when a game asks and read in SDL's own units; it knows no core or emulator, and `core_input.cpp` answers libretro's sensor interface from it, for mGBA and Azahar, and `vpad.cpp` writes it into each PS3 player's motion device and each Switch, Wii U, Vita and PS4 player's stand-in DualSense; a LinkUp friend's seat on the host is a pad with the friend's sensors, read the same way (`linkup_pad.cpp`); its test pads serve `--motion-device-test` and `--dualsense-test` too), `core_input.cpp` (its joypad answer also presses the d-pad from the left stick, past half travel, in a Flycast port whose game declares a d-pad and no left-stick axis, a Naomi or Atomiswave joystick game, outside a light-gun game (#675, `gLeverOnStick`, from the descriptors `keepDescriptors` keeps; `--stick-lever-test`, in `core_input_test.cpp`), `fightstick.cpp` (the table of known fight sticks, and an arcade game's buttons laid out on one), `guitar.cpp` (which controllers are guitars, by the XInput subtype in their USB descriptors or the word "guitar" in their USB product string or the kernel's name for them, read once as `players.cpp` opens a pad, which then names it "Guitar"; a guitar's whammy and tilt in the shape PCSX2's guitar takes, which `core_input.cpp` hands a guitar's port, and in a PS3 guitar's shape, which `vpad.cpp` sends a guitar's seat, with RPCS3's two guitars, which `standalone_rpcs3.cpp` writes; `core_ps2.cpp` and `vpad.cpp` read each seat's kind as a game starts; `--guitar-test`), `dancemat.cpp` (which controllers are dance mats, #854: Konami's PS3 mat by its id, or the word "dance" in what it says, `guitar::says`, read once as `players.cpp` opens a pad, which then names it "Dance mat"; Konami's mat's buttons, which SDL's controller list lacks, given to SDL as `players.cpp` loads that list (`dancemat::addMapping`); for a mat whose HID report descriptor is Konami's, its hidraw node, which `72-cabinetos-dance-mat.rules` opens to the seat for that id, opened by `play.cpp`'s readGameInput as the mat plays in a game and closed as the game ends, and the seat's d-pad made from the report's four arrow bytes, so a jump reaches the game, until then SDL's; the mat's Select held two seconds, which readGameInput turns into the pause menu, a shorter press reaching the game as a tap; `--dance-mat-test`), `controls.cpp` (Controls: an arcade game's buttons moved per game, kind of controller and person, kept in `users/<id> - <name>/controls/`; `play.cpp`'s readGameInput reads each pad through it, `launch.cpp`'s startPlaying reads the game's file, and for sm2-emu and Supermodel `standalone_play.cpp`'s startStandalone reads it before `standalone_sm2emu.cpp` and `standalone_supermodel.cpp` write each player's buttons from it into the program's settings), `controlsflow.cpp` (its panel over the pause menu, and the press it listens for, which `controllers.cpp` hands it before anything else sees it), `controllers.cpp`, `bluetooth.cpp`, `btagent.h`, `battery.cpp` (each pad's battery, `battery::pad`, which `batteryrow.cpp`'s top bar and `controllers.cpp`'s low-battery notice ask: the kernel's entry, then SDL's, then for a Bluetooth LE pad bluez's, through `bluetooth.cpp`, all read on its own worker, #815; and a Balance Board's, `battery::board`, from Linux's Wii driver outside Wii games), `batteryrow.cpp`, `shortcuts.cpp`, `wiiremote.cpp` (starts the Wii bridge, and tells it with SIGUSR1 and SIGUSR2 when a Wii game is starting and when it is well up, so a Balance Board waits meanwhile: `holdBoards`, from `launch.cpp`, `play.cpp` and `states.cpp`, #866), `lightgun.cpp` (Sinden light guns, #575: found by their USB product string, each gun's mouse and keyboard paired by the USB device they hang from and grabbed from gamescope, read on a thread of its own, from the folder `CABINETOS_LIGHT_GUNS` names instead of `/sys` and `/dev` when it is set; gun 1 and gun 2 by the controllers' rule, `players.cpp`'s Seats with two seats, each gun known by its USB port and a gun back within three seconds never away, and so still there to play with for those three seconds (`lightgun::playable`), and swapped in Settings, Controllers, Light guns, where `gunpanel.cpp` lists each as Light gun (`lightgun::swap`); each in the top bar as G1 or G2, beside the pads' P1, `batteryrow.cpp`'s, while in its seat (`lightgun::seated`, `seatPort`); in the menus their buttons pushed as SDL gamepad presses from a pad id no real pad has, as the Wii Remote's are, and in a game read by state: `play.cpp`'s readGameInput lays each gun's aim onto the picture `drawGamePicture` last drew and hands it to `core_input.cpp` (`Core::setGun`), which answers a core's `RETRO_DEVICE_LIGHTGUN`, and OpenCDi's `RETRO_DEVICE_POINTER` on port 0 for CD-i's one gun, the trigger as pressed and the pump on that port's pad (`Takes::secondOnPad`), and tells PCSX2's GunCon 2 its aim (`ps2::setGun`); `launch.cpp` hands every game's core its gun rules, `lightgun::takes` (`Core::setGuns`): a light-gun game the lists name gets the device the console puts in, in each port with a gun, and the options `lightgun::coreOptions` names, which only a gun game gets, once the arcade pick has looked inside it (`Core::addOptionOverrides`): FinalBurn Neo; MAME 2003-Plus and MAME 0.289, whose guns are options and whose gun ports keep the pad, MAME 0.289 taking a gun's Start and coin as that pad's, `lightgun::startAndCoinOnPad`, and its crosshair off in the game's settings file, `mamehome::crosshairsOff`; Genesis Plus GX on a Master System, in a game the home list names (`lightgun::homeGame`, which `launch_routes.cpp` asks of the game's file as the worker finishes); PCSX2, its GunCon 2 in the gun's USB port (`ps2.h`), in a game the home list or PCSX2's own GunCon 2 table names (`ps2::gunGame`); PCSX ReARMed's GunCon or Konami gun in each player's port, and Snes9x's Super Scope, M.A.C.S. rifle or two Justifiers in ports 2 and 3 beside player 1's pad, as the home list's gun word says (`HomeGame::gunGame`, `lightgun::Kind`), a Super Scope game's buttons reversed where it says so (`lightgun::coreOptions`); Beetle Saturn's Virtua Gun, its whole picture shown, and Flycast's light gun, for the Dreamcast, Naomi and Atomiswave, in each player's port; whoever started a home game deciding whether its guns are in (`lightgun::gunsWaitForTrigger`, from `LaunchJob::startedByGun`, which `actions.cpp`'s Play sets from `input.cpp`'s note of a gun's press): one a gun did not start loads with no gun in, and each gun comes in on its first trigger pull in the game (`Core::gunWaits`, `Core::letGunIn`, taken by `play.cpp`'s `followGunsInGame`), but for Opera's 3DO gun, in from the start before or after the controllers as whoever started the game decides (`lightgun::portsFor`); a gun whose port is the pad beside gun 1, the Master System's gun 2, comes in the same way on its own trigger however the game started, the pad there until then; and a core that puts its own gun in has its ports left to it (FCEUmm in every game; Genesis Plus GX on a Genesis or Sega CD in a game a gun started), `core_input.cpp` then answering each gun on a port the core reads a gun from and pressing the pad beside gun 1 with gun 1's buttons (`lightgun::padPresses`, rule 4; what each core is answered, `Core::gunAnswersTest`), and sending the rumble and sensors a core asks of a port to the controller in it and none from a gun's (`playerAt`); in a light-gun game each port is told again what it holds after a state loads (`Core::loadState`), since Beetle Saturn's states carry their devices; `play.cpp`'s followGunsInGame opens the pause menu on the rear right button held a second, counts a press for the dim, plugs a gun that came mid-game, and keeps the border up, which `drawGamePicture` draws around the screen with the picture inside it, and over an emulator of its own `standalone_play.cpp`'s drawOverGame on the console's window, the border and the cameras both by one test, `gunGameHasScreen`: a light-gun game has the screen, a core's or an emulator of its own's; `players.cpp` never seats a gun, and `players::setAside`, which `startup.cpp`'s event filter asks, drops a gun's and a Wii Remote's presses in the menus while a device streams, as `lightgun::takePauseHold` and `wiiremote::takeHomeHold` drop their holds (#897); `startup.cpp` starts it and tells `arcadematch.cpp` an arcade gun game plays while a gun its emulator is handed is there to play with, plugged in and nobody streaming, a core's or an emulator of its own's (`lightgun::readyFor`, `standalone::takesGuns`, which the game's page follows); for an emulator of its own, each gun as the game sees it told to a follower on the reader's own thread (`setFollower`), which `vgun.cpp` writes into that player's virtual gun, and no gun while a menu has the guns; it also keeps each gun's sight, when its reading was on the screen and when at its edge, its shots, the D-pad held left three seconds and the aim held at the middle while Sinden's software calibrates, and the Recoil switch, which Sinden's launcher reads; a gun not aimed while Sinden's software does not stream from its camera, as `gunaim.cpp` tells it (`setAimed`), reading at the screen's edge with nothing it reports counted; `--light-gun-test`), `guncamera.cpp` (each gun's camera kept at an exposure it sees the border at, #575 rule 12: a sweep of eleven exposures taking the middle of those that saw it, started by the calibration screen or, in a game, by the border flickering or shots with it unseen; the camera found on the gun's own hub and set again whenever it is not at the exposure kept, as after Sinden's software starts again; remembered per gun and per TV in `config/lightgun-cameras.json`; whether the camera streams, from its USB streaming interface's alternate setting (`streams`); on a thread of its own, touching a camera only while `play.cpp`'s followGunsInGame says a light-gun game shows its border and is played, a game of ours or an emulator of its own's, or the calibration screen is open; `--gun-camera-test`), `gunaim.cpp` (Sinden's software run only while a gun's aim is wanted or its settings load, #575: each numbered gun's `cabinetos-sinden@<port>.service` started over D-Bus (`unit.h`) as `play.cpp`'s followGunsInGame says a light-gun game has the screen (`gunGameHasScreen`), a core's or an emulator of its own's handed the guns, paused or not, or the calibration screen is open, and as `launch.cpp` loads a light-gun game or `standalone_play.cpp` starts one, and stopped after; and whenever what the console wants loaded into a gun changes, the gun coming (at the console's start, plugged in, or back after a drop, told by its USB device number) or the Recoil switch (`lightgun::setRecoil`, which calls `gunaim::settingsChanged`), the gun's copy started, or a running one stopped and started again once it has gone, until its camera streams or for 30 s, then stopped unless the aim is wanted; copies a console before it left running stopped at its start; each gun told aimed or not by `guncamera.cpp`'s `streams`, never while no aim is wanted; on a thread of its own, looking four times a second; its rule run with made-up guns by `--light-gun-test`), `guncalibration.cpp` (the light guns' calibration screen, #575 rule 13: a crosshair for each gun where it points, then two steps in order, step 1 each gun's camera swept once it is aimed at the screen, shoots at one it cannot see or has not seen it for three seconds (`guncamera::stepOne`), step 2 the aim, the D-pad's hold counted on the target and Sinden's calibration followed by `lightgun::parked`, a check to finish and the pause menu's fade out; opened by the Light guns panel's Calibrate row and by a gun's D-pad held left over a light-gun game (`gunGameHasScreen`), never in the menus, a hold anywhere else dropped but on the open screen (`lightgun::calibrateHere`): a game of ours, which `pace.cpp` pauses under it, or an emulator of its own, which `standalone_play.cpp` pauses as for its pause menu (`openStandaloneCalibration`); `input.cpp` hands it every press first), `gunpanel.cpp` (the Light guns panel, opened by Settings, Controllers' Light guns row while a gun is in its seat, a drop's three seconds included, as Wii controllers opens its own: each gun with its player and the swap, Recoil and Calibrate, kept in step with the guns in their seats, a drop's three seconds changing nothing, `lightgun::seated`), `wiiboard.cpp` (the Wii Balance Board: which are paired and on, and switching one off that is left on; never a Remote; `--wii-board-test` is in `wiiboard_test.cpp`), `wiipair.cpp`, `wiipanel.cpp` (the Wii controllers panel), `wiimii.cpp`, `wii.cpp`, `wiiu.cpp` |
| The machine | `net.cpp`, `wifi.cpp`, `power.cpp`, `power_menu.cpp`, `powerprofile.cpp`, `volume.cpp`, `sound.cpp` (the interface's sounds, generated at start: the clicks and the sound themes, a tune per screen that `frame.cpp` names with `sound::setTune`, the theme each person's from `accounts.cpp`), `gpu.cpp`, `cpus.cpp`, `idle.cpp`, `proc.cpp` (running a program with no shell, and the processes under one in `/proc`, `findDescendant` and `descendants`), `unit.cpp` (asking systemd for a root job), `timezone.cpp` (the time zone first run asks on a console with none: its regions and cities from the tz database, and setting one through `cabinetos-timezone@.service`), `update.cpp` (System update, the console's side), `rollback.cpp` (which version Roll back offers, and which is skipped), `files.cpp` (File access, the console's side), `server.cpp` and `serveraddress.cpp` (the RomM server this console belongs to) |
| RetroAchievements | `achievements.cpp` (the sign-in and rcheevos' client; its console table names every system), `achievements_ui.cpp`, `ra_list.cpp`, `ra_net.cpp`, `ra_state.h` |
| Settings features | `settingsflow.cpp` (the rows and their dispatch), `settingsids.h`, `about.cpp`, `credits.h`, `access.cpp` (File access and Developer access), `wikiqrview.cpp` and `wikiqr.h` (the Wiki's and What's new's QR codes, made by `tools/make-wiki-qr.py`; How to and the link screen draw them), and one `*flow.cpp` per feature: `accountsflow.cpp` (Who's playing? asked and answered, switching, Guest, adding, removing and signing out), `downloadsflow.cpp`, `drivesflow.cpp`, `pinflow.cpp`, `serveraddressflow.cpp`, `remoteplayflow.cpp`, `tailscaleflow.cpp`, `steamflow.cpp`, `updateflow.cpp`, `rollbackflow.cpp` (its row, the restart, Home's question after it, and telling root a start went well), `reportflow.cpp`, `gameeventsflow.cpp`; `choiceflow.cpp` asks a question over any screen |
| LinkUp (#654) | `linkupscreen.cpp` (its top-bar screen, and what a console shows in a session with no game to show), `linkup.cpp` (the App's side: the top bar, inviting, answering an invite, the next game, the panels over a game, and all of it moved on each frame, `tickLinkUp`), `linkupflow.cpp` (the Settings rows), `linkupsession.cpp` (the live side: the program's answers, a session with a friend, the friend's seat and picture, `--linkup-script`), `linkup_link.cpp` (the local socket to the program, the only way the frontend reaches it), `linkup_wire.h` (what the two programs say, which both include), `linkup_pad.cpp` (the friend's controller at both ends: what the friend's console sends, its presses, sticks and tilt, and the host's seat for it, a virtual pad with the motion sensors the friend's controller has; what counts as a press for the idle rule; `--linkup-pad-test`), `linkuprules.cpp` (the rules and words, with no SDL), `linkupgallery.cpp` (`--linkup-gallery`: every screen with made-up friends). All the network is `linkup/` |
| Game events (#716) | `gameevents.h` (its face and its rules), `gameevents.cpp` (the messages, the knock on each network, and the one thread that sends them in order), `gameevents_wire.cpp` (one message on the wire: the name looked up, every address it gives held to the home rule, the POST pinned to those addresses, no redirect, no proxy), `gameevents_internal.h` (what those two and the test share), `gameevents_test.cpp` (`--game-events-test`), and `gameeventsflow.cpp` (the Settings row and the App's side of each message). Who calls it: `launch.cpp` and `standalone_play.cpp` beside `playClock.begin` (started), `play.cpp` and `standalone_play.cpp` beside `playtime::close` (ended, which Sleep, Restart and Power off reach too), `frame.cpp` once a frame (the pause menu over a game) and for Done's check, `achievements_ui.cpp` as each pop-up is taken, `linkupsession.cpp` on a LinkUp friend's console (the host's `starting` and `quit`, and the session's end), `power_menu.cpp` (Sleep waits for what is waiting), `startup.cpp` (the exit) and `main.cpp` (the start) |
| Remote Play, Tailscale, Steam, the report | `remoteplay.cpp`, `sunshinelog.cpp`, `tailscale.cpp` (the `tailscale` command, and the rule for when tailscaled runs, which `cabinetos-saved-services` follows at boot), `steam.cpp`, `report.cpp`, `samenames.cpp` |
| Test instruments | `probes.cpp` (runs the probes and calls most self-tests; `--same-names-test`, `--whos-playing-test`, `--guest-test`, `--linkup-test`, `--linkup-pad-test`, `--arcade-tile-test`, `--library-refresh-test`, `--hidden-systems-test`, `--rows-glide-test`, `--grid-moves-test`, `--fightstick-test`, `--guitar-test`, `--sunshine-log-test`, `--dance-mat-test`, `--light-gun-test`, `--ps2-widescreen-test`, `--ps2-multitap-test`, `--mame-home-test`, `--program-gun-test`, `--program-settings-test`, `--pinball-memory-test`, `--virtual-gun-test`, `--gun-camera-test`, `--tilt-test`, `--multitap-test`, `--motion-device-test`, `--dualsense-test`, `--arcade-pad-test`, `--windows-setup-test`, `--arcade-settings-test`, `--stick-lever-test`, `--wii-remote-leads-test`, `--arcade-match-test`, `--arcade-changes`, `--screen-view-test`, `--screen-look-test`, `--look-input-test`, `--controls-test`, `--netblock-test`, `--idle-test`, `--keyboard-test`, `--gone-games-test`, `--save-notes-test`, `--save-pick-test`, `--save-push-test`, `--save-picture-test`, `--press-writer-test`, `--game-events-test`, `--romm-race-test`, `--romm-snapshots-test`, `--convert-test`, `--xbox-kinect-mark-test`, `--kinect-test`, `--kinect-people-test` and `--token-revoke-test` run from `cli.cpp`), `selftests.cpp`, `saves_test.cpp`, `coretests.cpp`, `testhooks.cpp`, `discrig.cpp`, `optcheck.cpp` (the option-table check CI runs). Most self-tests live in their feature's own file (`players::test` in `players.cpp`, `tilt::test` in `tilt.cpp`, `multitap::test` in `multitap.cpp`, `vpad::motionTest` and `vpad::arcadePadTest` in `vpad.cpp`, `guitar::test` in `guitar.cpp`, `remoteplay::logTest` in `sunshinelog.cpp`, `dancemat::test` in `dancemat.cpp`, `lightgun::test` in `lightgun.cpp` with `gunaim::test` in `gunaim.cpp` and `Core::gunAnswersTest` in `core_input.cpp`, `Core::stickLeverTest` and `Core::remoteLeadsTest` in `core_input_test.cpp`, `mamehome::test` in `mamehome.cpp`, `ps2::widescreenTest` and `ps2::multitapTest` in `ps2.cpp`, `vgun::test` in `vgun.cpp`, `standalone::gunTest` in `standalone_guns_test.cpp`, `standalone::settingsTest` in `standalone_settings_test.cpp`, `guncamera::test` in `guncamera.cpp`, `vdualsense::test` in `vdualsense.cpp`, `linkuppad::test` in `linkup_pad.cpp`, `gameevents::test` in `gameevents_test.cpp`, `libraryrefresh::test` in `libraryrefresh_test.cpp`, `screens::rowsGlideTest` in `settings.cpp`, `screens::gridMovesTest` in `grid.cpp`, `screenfx::test` in `screenfx.cpp`, `screenfx::looksTest` in `looks.cpp`, `romm::snapshotsTest` in `romm_snapshots_test.cpp`, `tokenrevoke::test` in `romm_tokens_test.cpp`, `savepick::test` in `savepick_test.cpp`, the table `--save-pick-test` runs before its restores, which are in `saves_test.cpp` with `--save-notes-test`, `savepush::test` in `savepush_test.cpp`, `rollback::test` in `rollback_test.cpp`, `savepicture::test` in `savepicture_test.cpp`, `presswriter::test` in `presswriter_test.cpp`, `ps3InstallTest` in `standalone_rpcs3_test.cpp`, `standalone::windowsSetupTest` in `standalone_windows.cpp`, and so on). They ship in the program and run only from a flag |

### Where it starts

1. systemd starts `cabinetos-session.service` on the first virtual console,
   as the console's own user (`system_files/usr/lib/systemd/system/`).
2. `cabinetos-session` (`system_files/usr/bin/`) reads
   `/etc/cabinetos/session.env`, then starts gamescope on the screen with the
   frontend inside it. When the machine has no Vulkan device gamescope
   accepts, it falls back to cage (software rendered), and last to a headless
   gamescope so the session stays alive.
3. The frontend's `main()` (`frontend/src/main.cpp`) sets LC_CTYPE alone to
   C.UTF-8, so file names outside ASCII are read as UTF-8
   (`docs/decisions/2026-12-14-file-names-read-as-utf-8.md`), then builds
   the App and calls `App::run`.

## 2. What each part owns, and must never do

- **A screen draws, owns its own focus and scroll, and returns an Action.**
  It never touches the network, the disk or a core. (This is the rule for
  the screens past Home in screens.h; Home, first run and the server wait
  are App code, section 1.) `App::apply`
  (`actions.cpp`) is the one place a request is answered, so a screen cannot
  start a download by accident and can be drawn in a test (screens.h's
  header).
- **The App** (`app.h`) owns everything a screen may not: the RomM client,
  the core, the workers, the cache, the navigation. Its member order is its
  destruction order, members point at other members, and threads hold
  `this`, so it is never copied or moved, and a new member goes where its
  dependencies allow (app.h's header).
- **The frame thread must never wait on the network** (romm.h: "IT MUST
  NEVER BLOCK THE FRAME LOOP"). Downloads, uploads, cover loads and most RomM
  requests run on workers; the frame loop reads their state once a frame
  (`job.h`, `launch.h`). **Not yet true everywhere:** a launch loads the core
  on the frame thread at the press (10 to 80 ms measured, #481, "The picture
  freezes while the console waits on the network or a helper"); the game's
  saves are fetched by the launch worker and only written behind the curtain
  (section 6).
- **While a game runs, the frame thread makes no PNG and writes nothing a
  press asked for** (#726, `presswriter.h`): it is what feeds the game's sound,
  of which a frame or two is waiting. A press keeps it only for the core's own
  state and the frame's read.
- **The RomM client is the only code that talks to RomM.** It is synchronous
  and owns no thread; callers run it on workers. No password ever reaches it
  (RomM's device pairing gives it a token). Plain HTTP must work. It is
  called from many threads at once: the address and the token are read and
  written only under its lock, and a request takes both together (romm.h's
  header). A token the console is done with revokes itself, once no client
  has it and no request is on its way with it (`tokenrevoke.h`,
  `romm::tokenHeld`): after that RomM answers it 401, and a 401 is how the
  console tells another server from its own. Known exceptions are listed
  under "Known gaps".
- **LinkUp's program owns everything on LinkUp's network, and the frontend none of it.** The frontend's
  LinkUp files hold no internet call (`ci/check-linkup-no-network.sh`), and reach `linkup/` over one
  local socket, polled once a frame. The program never draws a menu and never decides a word on the
  screen; the frontend never holds a key. **Off means off:** the program is not running, nothing listens
  and nothing is contacted, and the firewall lock (`cabinetos-linkup-firewall`, loaded at every boot
  before the network) drops everything from its group and everything to its ports whether or not it is
  running. The program asks the lock before anything else, a name lookup included, and exits if it is
  closed. It is walled off from the home folder and the rest of the console's data by its unit.
- **The libretro host** (`core.h`, `core*.cpp`) runs one core at a time
  (`Core::shared()`); libretro's callbacks are plain C, so its state is
  process-wide on purpose (`core_state.h`).
- **Emulators run as programs** are started, watched by their window titles
  and stopped by `standalone*.cpp`; a game in one of them is a game like any
  other to the rest of the console. windowsarcadeloader's runs in a process
  space of its own (`ownPidSpace`), since Wine's server and services belong
  to no process group of the game's: a pause and a stop reach every process
  in it, and nothing of Wine's outlives it.
- **No emulator reaches the network** (#557,
  `docs/decisions/2026-10-26-emulators-get-no-network.md`). Inside the
  program, `netblock.cpp` refuses an internet socket or a name lookup that an
  emulator library's code asks for, its threads included, and leaves the
  console's own requests alone; a library is an emulator's because
  `Core::load` or `ps2::load` loaded it. An emulator run as a program is
  started with no network by the three `proc::spawn` calls that start one
  (`standalone.cpp`, `standalone_xemu.cpp`): bwrap for the image's
  (`noNetwork`), `flatpak run --unshare=network` for the Flatpaks;
  windowsarcadeloader's bwrap adds a process space of its own. A PS3 or
  Vita install and a Windows arcade game's Windows setup, the times an
  emulator runs to do anything but play, go under the same bwrap
  (`noNetworkInstall`; `rpcs3Headless`, `vitaHeadless`, and
  `standalone_windows.cpp`'s `setupSandbox`, with a process space of its
  own), so the setup is built from the library owner's file alone.
  A new core or emulator program is covered by going through those, with
  nothing of its own.
- **No emulator run as a program leaves a core file**
  (`docs/decisions/2026-11-22-no-core-file-for-emulators.md`): `proc::spawn`
  sets its core-file limit to 0 for it and everything it starts, so a crash
  as it closes ends it at once rather than holding the console while the
  system copies its memory. The console's own program, and the cores inside
  it, keep theirs.
- **A Sinden light gun is aimed by Sinden's software and read by the console**
  (#575). Each gun gets its own copy of Sinden's software, in a world
  holding only that gun and its camera (`cabinetos-sinden`, run as its own
  user, `sysusers.d/cabinetos-sinden.conf`,
  `docs/decisions/2026-11-27-one-sinden-copy-per-gun.md`), run only while a
  light-gun game plays or the calibration screen is open, and whenever what
  the console wants loaded into a gun changes (the gun coming, the Recoil
  switch) until its camera streams, since the gun keeps what a copy last
  loaded into it, its buttons and its recoil among them, and a gun that has
  lost power has none of it: the console starts and stops each copy's unit,
  never in the middle of its start, while it talks to the gun
  (`gunaim.cpp`,
  `docs/decisions/2026-11-28-sinden-runs-only-while-aimed.md`), and takes a
  gun as not aimed until its camera streams. The copy watches the
  camera and sets the gun's aim over its serial port, and since it sees one
  gun, every gun is its gun 1 and sends gun 1's keys. The console never opens
  a gun's serial port, and the two never talk to each other. The console
  reads each gun's mouse and keyboard itself, grabbed from gamescope, and
  tells two guns apart by their USB port, never by their keys or the order
  Sinden's software found them (`lightgun.cpp`). The aim is laid on the flat
  rectangle the picture is drawn in, so while the border is up a screen look
  that bends the picture is drawn flat (`looks.cpp`). The camera's exposure,
  which Sinden's software sets only as it starts, is the console's: it sets
  it while a light-gun game shows its border and is played, a game the
  console draws or one in an emulator of its own, and on the calibration
  screen, and at no other time
  (`guncamera.cpp`). The Light guns panel's Recoil switch reaches Sinden's
  software through the launcher, which reads
  it from the console's `settings.json` as each copy starts; the console
  runs each gun's copy again when it changes (`gunaim.cpp`).
- **Storage** (`storage.h`) decides where everything lives. Eviction only ever
  walks `cache/`; kept games (`roms/`) and save data are never evicted. The
  cache is cleared only by a room check, the same one before every step
  that writes a game (`cache::makeRoom`): what the step will peak at, and on
  top the room the drive keeps for itself (`cache::keptFree`, #766): the save
  floor on every drive (an Xbox game writes its saves into the drive image in
  its own folder, and a pinball table into its folder), and the system reserve on the console's own drive only, so
  saves, states and the system update keep their room; it says "Not enough space" only when the step itself does not
  fit. A system update's download clears the cache down to that room first
  (`updateflow.cpp`, `startUpdate`). The
  one other removal is a game RomM no longer has, kept or played, at a start
  with the server there, with its saves, states and screenshots, once the
  upload queue has tried what that start owed (`gonegames.h`).
  A save, a state or a screenshot owed to RomM is a marker on disk before
  the upload is tried (`pending.h`), so a crash or a power cut cannot lose
  it; time played and favourites are owed in their own files
  (`playtime.json`, `favorites-owed.json`).
- **The frontend never runs anything as root.** It runs as the console's
  user. For a root job it starts one named systemd unit (`unit.h`) whose
  script in `system_files/usr/libexec/` answers in a status file; otherwise
  it asks a system service (NetworkManager, udisks) directly. Either way a
  polkit rule in `system_files/usr/share/polkit-1/rules.d/` names what the
  console's user may do, and anything else is refused.
- **Tailscale is its own switch, in Network**
  (`docs/decisions/2026-11-15-tailscale-own-switch.md`). Only two things
  start or stop `tailscaled.service`: `cabinetos-saved-services` starts it
  at boot, and `tailscaleflow.cpp` starts and stops it from its row, its
  sign-in and the app's start. Remote Play and LinkUp never touch it, so a
  console that reaches its RomM server at a Tailscale address keeps it
  whatever Remote Play is. Both read the same rule, `tailscale::runs`.
- **Game events sends to one address and nowhere else**
  (`docs/decisions/2026-11-15-game-events.md`): the one the owner typed, and
  only when every address its name gives is private, local or Tailscale,
  checked at every send, on a network that answered the knock
  (`gameevents_wire.cpp`, `gameevents.cpp`). It never listens. Off means its
  thread is never started and every call returns at once. It sends nothing
  about one console's setup over LinkUp, and nothing on disk waits to go.
- **Running another program goes through `proc.h`, never a shell.**
  Exceptions today: the `--first-run-writes` and `--playtime-test` self-tests
  remove their scratch folders with `std::system`; the Wii bridge is started
  with `fork` and `execl` (`wiiremote.cpp`); and the frontend restarts itself
  with `execv("/proc/self/exe")` (`startup.cpp`, `serverwait.cpp`).
- **The image** (`Containerfile`, `build_files/`) puts what it installs in
  `/usr`, which every update replaces, and a few settings files in `/etc`
  (`system_files/etc/`, and the signing policy written by
  `require-signed-updates.sh`). Nothing goes in `/var`, which an update never
  touches (lessons rule 9). The `require-*.sh` scripts fail the build rather
  than ship an image that cannot work.
- **CI** builds, stages and promotes. The scheduled jobs (the base check
  and Steam's spare, both monthly on the 1st) open pull requests and never
  merge them; the Flathub pins' check, the same day, opens nothing and fails
  while a pin is near the end of what Flathub keeps. The controller list's
  update runs only by hand, for a pad a player reported, and also only opens
  a pull request.

## 3. The main flows, step by step

### Start-up, to Home

`App::run` (`main.cpp`) calls, in this order:

1. `parseCommandLine` (`cli.cpp`). A flag that exits ends the parse there.
2. `resolveCoresAndServer` (`cli.cpp`): where the cores are (`--core-dir`,
   else `cores/build` or `../cores/build` when it exists from the working
   folder, else `/usr/lib/cabinetos/cores`), and the server's address:
   `--romm`, else `CABINETOS_ROMM`, else `/etc/cabinetos/session.env`, else the console's
   `config/server.json` (`serveraddress.cpp`).
3. `earlyProbe` (`probes.cpp`): the tests and probes that need no storage
   and no window run and exit here.
4. `startStorage`, then `storageProbe`: the storage tree, then the probes
   that need it.
5. `startDisplay`: the window and the GL context.
6. `runFirstRun`: first run, if the console is not set up (`firstrun.h` for
   its rules, `setup.cpp` for its screens). On a console with no time zone
   (one running from a USB drive) it opens at the time zone, before the
   network. After a Sign out it first clears what was that server's
   (`server::finishSignOut`), which begins with every account's token revoked
   on RomM, one try each and three seconds at most (`tokenrevoke::signOut`).
7. `startStartupScreen`, then `connectToServer`: the console waits for its
   server; when there is a game on the drive to play, it goes offline after
   15 seconds and tries the server in the background, otherwise it keeps
   waiting (`serverwait.cpp`).
8. `startBrowsing`; `startSync`, which starts the upload queue and sends
   first whatever an earlier run still owed (`uploader.resendOwed`), and
   with the server there starts the backfill (`offline_sync.h`): the games
   RomM no longer has asked about and removed first (`gonegames.h`), then
   what offline needs fetched; its reconnect thread also sends any revoke of
   a token the console still owes RomM, now and every few seconds after
   (`tokenrevoke::sendOwed`);
   `recoverPowerCutSaves`, which finishes the saves a crash or a power cut
   left in an emulator run as a program (an Xbox game's drive or a pinball
   table's folder, by the note in it, through `recoverDriveSaves`, which
   that game's launch also runs) or in a core
   whose save is files (`finishInterruptedPlay`, which that game's launch
   also runs, both by `finishInterruptedPlays`: this person's, and in a
   Kinect game's folders everybody's); then the rest of the start-up steps, the last of them Who's
   playing? (`App::askWhosPlaying`), for the start-up screen to lift onto.
9. `runFrameLoop` (`frame.cpp`) until the console exits or restarts; then the
   game is left, the emulators closed, the core unloaded, and `shutDown`
   (`startup.cpp`): the uploads are sent and RetroAchievements' unlocks put
   on disk first, then the workers are stopped. That rest is given two
   seconds (#305), except for a restart in place; past them the process ends
   and names what it was waiting on.

### Who's playing?

1. `App::askWhosPlaying` (`accountsflow.cpp`) is called at the start
   (`main.cpp`), around Sleep (`App::pollPower`), when the screen comes
   back from off (`startup.cpp`, `whosplaying::cameBack`) and by Lock in the
   Power menu (`power_menu.cpp`). `whosplaying::ask` decides
   (`App::whoToAsk`): two names or more, the names; one with a PIN, their PIN;
   one without, or a game up, nothing, and then the menu has no Lock. A run
   that a flag sends to a screen is asked only by Lock (`App::whoAsksHere`).
2. It backs out of whatever is open and puts Home under itself, so choosing
   who is already in only fades it away.
3. A name with a PIN asks for it (`App::askPinOf`, `pinflow.cpp`): they move to
   the left (`WhoScreen::setBeside`) and the pad is drawn on the right with no
   panel (`PinScreen::Ask::beside`). Settings and the bar's list ask in the
   panel. Where a name was chosen, and never in Settings, the code for a
   forgotten PIN does as well (`accounts::forgotPin`): it clears that PIN and
   asks for a new one (`App::askNewPin`). Then Guest with saves left is asked
   whether to keep them (`App::askKeepGuestSaves`), and anybody else than who
   is in goes through the bar's own switch: `startSwitch`, the curtain,
   `switchAccount`.
4. Guest is `storage::kGuestId`, a folder and nobody on RomM
   (`storage::User::hasFolder`, `valid`). `accounts::signIn` hands the client
   the owner's token marked for Guest, `accounts.json` names the owner
   meanwhile, Home's Recent comes from Guest's own folder
   (`guest::played`, `loadLibrary`), and the systems hidden are the owner's
   (`hiddensystems::of`).

### Home and the Library keeping up with RomM

What changes in RomM shows with no restart (#730,
`docs/decisions/2026-11-23-library-keeps-up-with-romm.md`). On the frame
thread, once a frame (`App::followLibrary`, `libraryrefresh.cpp`):

1. `libraryrefresh::When` says whether this frame asks for a read: Home or the
   Library came into view, somebody pressed on one of them, or RomM answered
   again after being away, with one of the two up. A minute must
   have gone since the last one ended, by a clock that counts the time asleep
   (`power::upSeconds`); one that never reached RomM is not counted. A start,
   an account switch and the server coming back, which load everything
   (`loadLibrary`), start the minute over (`App::libraryLoaded`).
2. `App::startLibraryRead` hands the ask (`askAgain`: what is already in hand,
   and the newest time RomM gave) to a worker (`job.h`) with a client of its
   own, the live one's sign-in as it is now (`romm::Client::copySignIn`,
   `stopWhen`). The worker only asks (`readLibrary`): the platforms, the two
   lists of collections, the last 16 played, and the favourites RomM changed
   since; more only for a new favourite's entry, a system that hides some
   games whose count moved, a game played here that RomM does not list, and
   what was played before those 16, 16 at a time and six asks at most, until
   16 are in hand that play whatever is plugged in (#896, `readRecent`,
   `catalog::needsAccessory`).
3. A game, an account switch, a sign-out, a new server address and the console
   going off drop it at once and wait for nothing (`App::dropLibraryRead`); it
   ends within a second by itself, and an answer read for somebody else is
   thrown away.
4. Its answer waits until nothing is in front of the library
   (`App::libraryMayChange`: no launch, Who's playing?, panel, PIN, question, Downloads or
   menu, no LinkUp pick or session), a minute at most, and is then put into the
   live library (`putLibrary`): the cards are only added to, a part that did
   not come keeps what was there, a game left here goes by the later of RomM's
   time and the console's (`PlayedHere`), and a heart pressed meanwhile wins.
   `App::keepHomePlace` and `LibraryScreen::refresh` keep the highlight, and a
   changed cover keeps its old picture until the new one is in
   (`Card::coverWas`, `screens::drawCover`). A row or the tiles on screen glide
   to their new places (`glide::Glide`, `App::glideRow`); the covers of games
   new to Home are waited for first, a second and a half at most
   (`App::newCoversIn`), only those the row will show
   (`libraryrefresh::recentRow`). The log says only what changed.
5. The same lists follow what plays, with no read (#575 rule 8, #781, #877,
   `App::followWhatPlaysOnScreen`): as `App::whatPlaysNow` changes, a gun
   coming, the last going for longer than a drop's three seconds, a Wii
   Remote paired, turned on or going off (`wiiremote::anyOn`), a stream
   starting or ending, or RomM's converter turned on or off (`convert::on`),
   and once nothing is in front of the library (step 4),
   Home's rows are taken again from what was read (`showPlayable`, from
   `Library::recentAll` and `favoritesAll`, which keep the games greyed here
   in their places; Recent stays full, the older games step 2 read taking the
   empty places in the same movement, their covers loaded while Home is up,
   `Library::recentNext`, #896), the grid open or under a game's page is put in its order
   again (`gridOrder`, `GridScreen::reorder`) and Search's results are shown
   again from its last answer (`App::searchShown`, `searchOrder`, which keeps
   the games a grid shows greyed, #758, `SearchScreen::replaceResults`); `App::keepHomePlace`, and the grid and
   Search themselves, keep focus on the game it was on. A game's page follows
   by itself (`App::followWhatPlaysOnDetail`).
6. A system hidden or brought back (#886, `App::setHidden`,
   `hiddensystems.cpp`) changes the same lists from what is in hand, at once:
   its tile set aside whole (`Library::hiddenTiles`, `arrangePlatformTiles`),
   its games off Home's rows (`showPlayable`). A read on its way is dropped
   and the next press on Home or the Library may ask again
   (`libraryrefresh::When::due`). A worker asks for the hidden systems' games
   (`App::askHiddenGames`), and with its answer the collections' tiles take
   their exact counts (`App::takeHiddenGames`, `buildCollectionTiles`). Every
   later read asks for them itself, and when the first 16 played hold hidden
   games, the rest of Recent is asked of the systems still shown.

### Pressing Play on a game

1. The game's page returns an Action; `App::apply` (`actions.cpp`) asks
   `refuseStartWithoutController` (`launch.cpp`), which stops a Wii Remote's
   press on a game that isn't a Wii game, and any press on a Wii game that
   needs a Remote while none is on, then calls `launchById`, which calls
   `beginLaunch` (`launch.cpp`). On the frame
   thread and with no curtain, `beginLaunch` sets the core's options and
   loads the core (not for an emulator run as a program), refuses a
   Download the console cannot keep ("Needs 3.2 GB more space",
   `cache::mayKeep`, against the same room the drive keeps for itself, so a
   games drive needs no system reserve) and records its keep, decides where the game goes
   (`cache::keepLocation`), both by what the game takes at its peak, its
   download and what that unpacks to (`keptBytes`, #769, by the members of
   its archive the game's page read from RomM, `Facts::unpacked`), and
   starts the launch worker.
2. The worker (`launch_routes.cpp`) fetches the platform's firmware from RomM
   first, after asking room for the files not yet in `bios/` at RomM's size
   (`cache::roomForMissing`; "Not enough space" when there is none); a
   Triforce game with no segaboot.gcm then ends ("No Triforce BIOS on the
   server"), since its core would start without it. Then it
   takes one of seven routes, in this order: a game on several
   discs, a game installed before it runs (PS3, Vita, original Xbox), a
   Lindbergh game, a Windows arcade game, a pinball table, a folder of files,
   one file. Every route but those three whole folders takes the game's own files
   (`disc::plan`), and a Switch, PS3, PS4 or Xbox 360 game's `update/` and `dlc/`
   too (`updates.h`, #181): the emulator is handed the newest update and
   every DLC (`standalone_eden.cpp`, `standalone_rpcs3.cpp`,
   `standalone_xenia.cpp`, `standalone_shadps4.cpp`), one the server no longer lists is dropped
   (`updates::dropGone`), a PS3 game whose installed one left is installed
   again (`standalone::reinstallIfGone`), and each file gets one line in the
   log at every Play (`updates::say`), which the diagnostic report gathers
   per game. Anything else beside the game stays on the server. A Lindbergh
   game is its hard drive's whole folder, subfolders and all, a Windows
   arcade game its folder with its `<gameid>.windowsloader` file, and a
   pinball table its folder with its one `.vpx` (`pinballFolder`, #812;
   none or more than one is "Couldn't start this game"); each
   comes down as one file, the zip RomM makes of the folder or the zip or 7z
   it keeps, unpacked and noted as whole (`wholeFolder`; a pinball table's
   own machine memory copied aside in its folder before the note,
   `standalone::keepTableMemory`): a cache folder
   not noted whole is first emptied of what an earlier try left
   (`emptiesBeforeRoom`; never a kept game's, one holding saves still only
   in it, `cache::holdsSavesInPlay`, or one a TeknoParrot game is mounted from,
   `standalone::gameFolderMounted`), then room is asked
   for the download and what it unpacks to, by the sizes RomM listed
   for an archive's members, kept with the name (`cache::roomToUnpack`), else the
   download's own size again, and asked again by the archive's own index
   once it is down, after (for the two arcade kinds) the name its
   files give, learned once from RomM's list of its files
   (`lindberghprograms.cpp`: a Lindbergh game's program, a TeknoParrot
   game's Windows id or Linux Loader name; for a game that is one zip or 7z RomM listed nothing inside, held in
   memory only and asked again at Play), has said it is no gun game. A Windows game's Windows setup is then
   built, once for every game that shares it, from the Windows files the
   firmware step brought down, with no network (`standalone.h`,
   `windowsSetup`), after room for it is asked on the console's own storage
   (`windowsSetupRoom`: the Windows files unpacked and the setup's measured
   size), "Not enough space" when there is none; the game's page says "Setting up Windows…" while it is
   (`LaunchJob::Stage::SettingUpWindows`), and "No Windows files on the
   server", "The Windows files on the server are out of date" or "Couldn't
   set up Windows" when it cannot be.
   The bytes go straight to disk: under `cache/` for a game pulled to play,
   under `roms/` for a game kept, on the console's own storage or a drive.
   Nothing a power cut may have left half written is trusted (#559): on an
   exFAT or NTFS drive a download is listed before its `.part` is renamed
   into place (`romm_http.cpp`, `fetchToFile`), and so are an unpacked
   game's files before they are stamped and, on any drive, an install's
   note (`standalone.cpp`, `writeInstalledNote`). The list (`unsettled.cpp`)
   is begun before the worker runs and settled when it ends (`launch.cpp`),
   and a list left from an earlier boot deletes what it names at that
   game's next start, so it is downloaded, unpacked or installed again.
   A file no emulator here opens is fetched converted by RomM (`convert.cpp`,
   #877; in a folder game, one file by its id and the rest as they are): the
   job is `LaunchJob::Stage::Converting`, "Converting…" on the page, while
   RomM answers 202, asked again every five seconds, and the room is asked
   again at the converted size once RomM declares it (`fetchConverted`). The
   game's record keeps that size beside the size of the file it came from
   (`romm::ConvertedFile`), which is what "already downloaded" goes by. With
   the server's conversion off it is greyed, or for a folder ends the job, with
   "Needs conversion turned on in RomM"; refused by RomM (406), "The server
   couldn't convert this game".
   A folder of files asks, before its first byte, for its files and what
   the one it starts unpacks to when that is a zip or 7z the core does not
   open itself (`romfile::unpacksByName`; RomM lists nothing inside an
   archive in a folder, so its own size again), and again by the archive's
   own index before it unpacks (#767). An installed game asks for its
   files and what installing them writes; an Xbox full disc dump, once it
   is down, for the game partition it is cut to (`standalone::installRoom`,
   #768). An archive the core does not open itself is unpacked beside it
   (`romfile.cpp`, `prepareFile`), each file stamped with the archive's own
   time; an archive that stops before its end, on a warning as on an error,
   fails the unpacking and is never noted whole. A download (`fetchToFile`) or an unpacking whose write, flush or
   close the drive refuses for want of room (ENOSPC or EDQUOT, `cab::noRoom`,
   the error the write itself got) says "Not enough space", in every route
   and the firmware step; any other failure "Couldn't download this game" or
   "Couldn't open this game's file", and a firmware file that fails for
   another reason is passed over as before; a later start that finds every file at its size with that time
   skips the unpacking and its room check (`alreadyUnpacked`, #530).
   With the game on the disk, a home game that takes a light gun is known
   by what its file holds (`lightgun_games.cpp`, `lightgun::homeGame`: a
   cartridge's CRC, a disc's product code, a CD's data track when its code
   is not on the list), and `LaunchJob::homeGun` and `lightGunGame` say so,
   and a Genesis game on the list of four-player games by its cartridge's
   fingerprint too (`multitap::listed`, `LaunchJob::fourPlayerAdapter`);
   a 3DS file Azahar cannot play (an encrypted
   dump, or a CIA its name did not give away) ends the job with its reason (`ncch.cpp`); an OpenBOR
   game's zip asks room on the console's own drive for what AnyBOR unpacks
   into the save folder as it starts, and ends the job with "Not enough
   space" when none can be made (#819); otherwise it
   fetches what RomM holds of the game's save (`fetchLaunchSaves`;
   `saves.cpp`, `fetchSaves`): its save channels (RomM 5.5, #346), asked on
   every game file of the game as its record remembers them
   (`romm::ChannelFiles`), since a channel stays on the file it was made on
   when a file added to the game moves the one RomM makes new channels on,
   and its saves from before channels, both at once; a save of the game
   this console has not sent yet goes to RomM first and both are asked
   again (`savepush::settleBeforeStart`), so a console back from a trip
   does not play on from an older save; then the save the start continues
   from, by the one rule in `savepick.cpp` (the newest, whichever device
   or app made it; a save this console could not send first wins), and that
   save's bytes: another emulator's asked of RomM in this console's form
   and checked (`toOwnForm`), the newest this console can use as stored
   when it fails. The same for the Mii Channel of a Wii game, and in a
   Kinect game for everybody on the console, with their avatars
   (`kinectpeople::fetch`). An Xbox 360
   game is asked again, off its file and before its saves, whether it needs a
   Kinect (`pickKinect`, #890), which picks its emulator; one that does asks
   for the Kinect while the saves come and waits last for its camera and for the light guns' software to be gone
   (`waitForKinect`; `App::followKinect` asks `kinect.cpp` for both, once a
   frame, until the game's emulator has ended). Then
   it marks the job Ready.
3. Each frame, `pumpLaunch` (`launch.cpp`) reads the job. A stop (Stop on
   the page's filling row, `pressStopDownload` in `downloadsflow.cpp`;
   Escape on a keyboard, `input.cpp`; Eject of the drive it is going to,
   #404) sets the job's cancel, which the worker answers at every step
   (#472); the job ends Failed, and a cancel says nothing. A failed job is
   undone (the keep record comes out; the bytes stay, to be evicted). A
   Download that was not a Play stops when the game is on disk. A game the
   person walked away from finishes quietly and does not start. A launch
   that loads no game here (these three, a core that refuses the game, an
   emulator run as a program) forgets what its press asked for: a picked
   state, Home's Resume, a start disc (`forgetLaunchAsks`).
4. The curtain comes down before the rest of the work on the frame thread
   (writing the fetched saves and loading the game), so the person sees a
   curtain, not a frozen screen; nothing behind it asks the network. A game for an emulator run as a program starts it here
   (`standalone_play.cpp`) and ends this flow; an Xbox game or a pinball
   table whose last saves are still in its folder has them taken out first (`recoverDriveSaves`,
   `startup.cpp`): to this person's folder and the server, or to the folder
   of the person they belong to, who sends them at their next start. Only a
   folder that will not give them up stops the game.
5. For a core: this person's save folder for this game and core is made, a
   folder save is written from the fetch and the starting disc chosen
   (`prepareSaveDirAndDiscs`); then the file saves (most saves) are written
   and Dolphin's settings and the Miis, and for a Triforce game its
   segaboot.gcm and patch codes (`prepareTriforce` in `dolphinprep.cpp`,
   #618), all before the load (`restoreBeforeLoad`), which also says what each player's port holds: a
   pad's device, real Wii Remotes after the pads, and the light guns as the
   game's core takes them (#575, `setUpGuns` in `launch.cpp`, which the
   developer launch, `--core`, calls too: `lightgun::takes`, `Core::setGuns`): the
   gun's device in each port with a gun in a light-gun game the lists name
   (for PlayStation 2, a GunCon 2 in the gun's USB port, `Core::startPs2Game`),
   with the options that turn the core's gun on and its crosshair off
   (`lightgun::coreOptions`, `Core::addOptionOverrides`; MAME 0.289's
   crosshair in the game's own settings file, `mamehome::crosshairsOff`), or
   the ports a core that puts its own gun in fills itself; and in a light-gun
   game Sinden's software is asked for, its camera's seconds passing as the
   game loads (`gunaim.h`). Each restore
   writes the save the worker picked;
   a save of this console's that it replaces with another is copied to
   `saves/<platform>/<romId>/replaced/` first, one copy a game
   (`keepAside` in `saves.cpp`).
6. The core loads the game (`loadLaunchedGame`); `setUpLoadedGame` sets up
   the session; then the battery save is written into the core, and onto
   the console's own copy of it when it came from RomM and differs, with a
   Game Boy cartridge's clock (#346, step 11; `restoreClock`), and the
   start leaves its notes (`noteStart` in `saves.cpp`): the channel and
   snapshot it continued from, in the session, for the push when the game
   is left; and that snapshot as the one this console holds
   (`savemirror::Held`). A start that put RomM's save from before channels
   in place owes the game's push that brings it into a channel, and queues
   it at once (`savepush::markOldSave`, "Saves and states reaching RomM"
   step 3). Then the options the core was given are logged,
   sound and pacing open, and play starts (`startPlaying`), with the pill
   "Continuing from another device" when the console's own note, or RomM's
   when it has none, says the save was made somewhere else, and the game's
   save watched for its picture from there (`savepicture::Watch`, looked at
   once a frame from `frame.cpp`). An emulator run as a program does the
   same in `startStandalone`, its save watched from `watchStandalone`. The restore order and
   its rules are one comment on `pumpLaunch`. An OpenBOR game AnyBOR
   cannot start still loads, its reason on AnyBOR's own screen; the reason's
   line in AnyBOR's log (`Core::refusedGame`) has the game left as any game
   is and the start end on "Couldn't start this game" (`watchCoreRefusal`
   in `play.cpp`, once a frame from `frame.cpp`; #819).

### Leaving a game

`App::finishExit` (`play.cpp`), in order: a save that changed since its
last picture takes one while the game is still on screen
(`savepicture::Watch::leaving`); the time played is closed and
queued for RomM; the battery save is read out of the core and written on the
console (`syncSave`), with a Game Boy cartridge's clock, whose change alone
is no new save; the disc in the drive is remembered for the next Play,
and the drive put back on its first disc (not on PS2, which starts on a
disc's own file); RetroAchievements stops reading
memory; the game unloads and the core shuts down (`Core::unload`:
`retro_unload_game`, then `retro_deinit`, as RetroArch's Close Content
does); then folder saves and file saves are gathered, after both, because
that is when a core flushes them (`syncDirSave`, `syncFileSaves`, all in
`saves.cpp`); libretro MAME writes its NVRAM, settings and high scores only
in `retro_deinit`. Each of the three writes the console's copy only when the
save changed, and sends nothing. The save's picture still being made is
finished (`savepicture::Watch::finish`), and so is everything a press of Save
state or Screenshot left (`PressWriter::finish`; a PS2 screenshot's frame
before the game unloads, `framesTaken`). Last, what the session left is marked as
one snapshot owed to RomM and queued (`savepush::leave`, `savepush.cpp`),
the save with its picture,
with the states made in it, which Save state marked owed as it made them
(`savepush::markState`, from `presswriter.cpp`'s worker): no save changed and no state
made means nothing sent. Powering off or restarting mid-game
leaves through the same function (`leaveGameAtExit`). A game in an emulator
run as a program does the same when the program ends (`finishStandalone` in
`standalone_play.cpp`, and `finishInterruptedSave` in `saves.cpp` after a
power cut, the picture its sitting took read from its playing note); every
close the console asks of the program goes through `stopStandaloneGame`,
which asks gamescope for the save's picture first. A game in a core whose
save is files the core writes while it runs (DS, Dreamcast, PlayStation 2,
PSP, 3DS, GameCube, Wii, OpenBOR, and Saturn's backup cartridge) has a playing note
of its own, written once the
start's restores are done (`notePlaying`, from `setUpLoadedGame`) and taken
away here; one a crash or a power cut left is read at the game's next start,
before its restores, and at start-up (`finishInterruptedPlay`): what the
core wrote after the note is gathered as the leave would have, unless a
file fails the save check another app's save gets, and goes up as the
session's snapshot, made when the core wrote it, so the start keeps it
rather than putting RomM's older save over it (#346, step 9).

The snapshot goes up on the upload queue's thread (`savepush::send`), into
the channel the save it was made from is in, naming the snapshot this
console holds as the current it builds on (`savemirror::Held`), or into the
person's channel named "default" when the console holds none, wherever it
is among the game's files, and into the person's own of the same name when
RomM refuses the one held as on none of them, its file changed in RomM (#841);
a push names its channel's own file, and only a
channel it makes the file RomM names for new ones. When RomM
answers that the channel moved on, it has already kept the push beside the
channel's current; the console puts it on top with a second push that sends
no bytes only if its save was made later, and never for a session that could
not use the newest save. A push of states alone goes onto the channel's
current as RomM lists it when it is sent, beside another device's newer
save, and the console's note of the save it last had stays its own; not
onto a save of another emulator's, nor from a session that could not use the
newest. A hardcore channel is never saved into: the save
goes into the person's channel named "softcore". The order, the answers and
the reasons are the head of `savepush.h`.

### A game with a friend (LinkUp)

Nothing here is on the frontend's network: each step on the wire is the program's (`linkup/`), and
the frontend asks for it over the local socket (`linkup_wire.h`, `linkupsession.cpp`).

1. **Inviting.** A press on an Online friend, then a game, comes to `linkupPickedGame` (`linkup.cpp`),
   which goes to the waiting screen and sends `invite` to the program. The game list has a system only
   when a friend can play one of its games (`inviteHasSystem` in `gridfill.cpp`, the rules in
   `linkuprules.cpp`: `friendCanPlay` leaves out a game greyed here, a Wii game that needs a Remote
   and a light-gun game, the card's `lightGun` from `catalog::Coverage`); the systems judged game by game are read ahead as the LinkUp tab opens
   (`readAheadForInvite`, from `goToDestination`). The program picks the invite's id,
   seals the game's name for that friend (`box.cpp`) and knocks (`conductor.cpp`). A game not on the drive
   starts downloading (`linkupFetchGame`).
2. **Answering.** The friend's program hears the knock on its long request (`waitLoop`), fetches the
   list, opens the box, and tells its frontend: a pill, and an Invited line. Join sends `join`, and the
   friend's program sends its first sealed word: what it can decode. The controller that pressed Join is
   player one on the friend's console to the end of the session (`players::startedBy`), and the numbers
   go back as it ends.
3. **Connecting.** Both ask the server for its STUN list and a way through its relay. The host chooses
   the codec, builds its pipeline with black frames going in (`stream_host.cpp`, because webrtcbin makes no
   offer until the encoder's caps reach it) and makes the offer. Offer, answer and candidates pass as
   sealed boxes through the server (`sendSignal`, `onSignalBox`), and from there the game does not go
   through it. A console with a cable connected makes its candidates on the cable alone (`rtc.cpp`).
   `connected` reaches both frontends.
4. **The game starts.** The host's frontend waits for the friend's first pad state, which says what motion
   sensors their controller has (a second at most, `linkupFollowGame`), seats the friend as player two with
   those sensors (`linkupSeatFriend`, a virtual SDL pad, `linkup_pad.cpp`; `players.h`) and launches as for
   any Play, led by the controller that picked the game (`linkupLead`). Before each later game the seat is made again if those sensors changed. The friend's frontend hands the television to the
   program's window, as to an emulator run as a program, and waits on top as gamescope's overlay
   (`linkupFriendHandover`).
5. **The picture is off unless the game alone is on the host's screen** (`linkupFollowGame`, before the
   frame draws): `picture` turns the capture off and drops the sound, and the friend's console says Waiting.
   Where the game sits on the host's screen passes over the reliable data channel (`linkupTellPlace`, from
   the picture's draw), and the friend's console draws black bars and the letterbox glow around it, over
   the stream's own (`LinkUpPlayScreen::drawPlace`), because the encoder turns the host's glow into steps.
6. **Presses and tilt.** The friend's frontend reads its player one's pad, tilt included (`linkupSendPad`,
   `linkup_pad.cpp`), sends its whole state to its program, and that goes over the unreliable data channel
   to the host's program and frontend (`linkupFriendPadChanged`), into the virtual pad a core reads, or
   `vpad.h` for an emulator run as a program; `tilt.h` reads the friend's tilt from that pad as from any, so
   a Switch or PS3 game gets it the way it gets a pad's on the host. Only a press keeps the session from
   its idle pause. Rumble comes back the other way.
7. **Ending.** A pause, a leave and the rest pass between the two frontends over the reliable data channel
   (`linkupFromPeer`). A game's end keeps the session (`linkupHostGameEnded`); `end` closes it, and Remote
   Play, which it stopped, comes back (`linkupSessionClosed`).

### Saves and states reaching RomM

1. A save, a state or a screenshot is written on disk, and a marker saying
   what to send is written before the upload is tried (`pending.h`; the
   markers are in `users/<id> - <name>/pending/`). A screenshot has a
   marker of its own. A game's save and its states have one marker per
   person and game, for the snapshot they go up in on RomM 5.5's save
   channels (#346, `cache::OwedPush`, written by `savepush::mark` and
   `savepush::markState`): a newer one replaces it and carries its states,
   and it is cleared only by the push that sent it. It names the save's
   picture (`savepicture.h`), a file beside it that it owns: a newer marker
   naming another deletes it, and so does the marker's clearing.
2. The upload queue (`uploader.h`) sends it on its own thread as the person
   who made it, with their own login whoever is signed in by then
   (`Uploader::signInAs`), and removes the marker when RomM has it: a screenshot
   through `romm_playdata.cpp`, a game's snapshot through
   `savepush::send` and `romm_snapshots.cpp`, which also settles what RomM
   answered ("Leaving a game", above). A start sends its game's owed push
   itself before it picks ("Pressing Play", step 2), never while the queue
   sends the same one. The save's picture goes in the same
   push as RomM's `save_screenshot` part, and RomM keeps it with the save's
   row, which is what its website shows on the channel's tile. What the
   queue sends again is everyone's on the console, not only the signed-in
   person's (docs/decisions/2026-12-18-owed-saves-go-with-their-owners-login.md);
   Remove and Sign out send a person's themselves and hold them out of the
   queue meanwhile (`Uploader::hold`); a person who stays (Cancel, Back) is
   let go and what they owe is sent at once (`Uploader::release`). A marker
   left by a crash is sent
   again at the next start (`startSync`). One that failed is sent again
   every five minutes, when the server comes back, when RomM gains save
   channels (step 4) and after a person's next upload works; one RomM refused (an HTTP 4xx) keeps its marker and waits
   for the next start or a new save of it, unless RomM no longer has the
   game: then, once the queue has tried it that start, the file goes with
   the game (`gonegames.h`). A snapshot owed for a game that is being
   played waits until the game is left: its save can be the file the core
   is writing. A save's or a state's marker from before save channels, one
   per file, becomes its game's owed push before anything is sent
   (`savepush::adoptOldSaves`, `adoptOldStates`): a save's files as its
   save, made when the console wrote them; a state as one of its states.
   States go up inside the snapshot, under the console's own name (the
   core's state tag) in slots 1 to 3, so other apps' states in it are
   carried as they are. The game's page, Load latest state and Resume offer
   the three newest under that name wherever they are on RomM (RomM's list
   of the game's states, every snapshot's and the ones from before
   channels), with the ones made here and still owed; offline, the
   console's own files (`savepush::offeredStates`). A push names those same
   three, always with the ones made since, each one RomM holds by its
   content hash, read off the console's copy, the channels' currents or the
   channel's history (`GET /api/snapshots`), since RomM's list carries
   none. The console deletes no state on RomM; RomM's own history keeps the
   older ones, and the console lets go of its copies of the ones the push
   did not name.
3. Each core's saves, where it writes them and the tag they carry on RomM are
   one table, `savetable.cpp`. An arcade game's several files (#353) go up as
   one zip with no folders in it, the only one holding anything as it is
   (`savepush.cpp`, `travelsAlone`; `catalog::bareFile` puts it back), and
   MAME 0.289's as a folder save, which is no new save when it holds what
   RomM last gave or took (`syncDirSave`), as a program's board is not
   either (Model 2, Model 3, Chihiro, Lindbergh, Windows Arcade). Chihiro's and Lindbergh's
   folders hold only the emulator's own files, no folder in it: one goes up as it is and comes back
   under the emulator's name for it, several as a zip (`aloneInFolder`,
   `SaveForm::aloneAsItIs`). A Windows arcade game's folder is this
   person's two layers, over the game's own folder (`game/`) and over the
   Windows setup (`prefix/`), and goes up as one zip of its folders: what
   the game wrote in its folder, its run folder and Wine's user folders,
   with the game's own registry keys as one file among them, less logs,
   caches and programs (`standalone::windowsSaveFile`,
   `standalone_windows.cpp`). A save goes onto a channel's
   current that holds none, so the states there go on with it
   (`savepush::send`). A battery goes up as it is, or as one zip
   with what travels beside it (#346, step 11; decided 2026-10-12): a Game
   Boy cartridge's clock, Gambatte's own `<game>.rtc` beside `<game>.srm`,
   and Saturn's backup cartridge, Beetle Saturn's `<game>.bcr`, which is
   never sent while it holds no save, beside the Saturn's own memory under
   Sigil's names, `backup.ram` and `cart.ram`, as Argosy sends them (Sigil
   matches Beetle's own names for Beetle only); a change to the clock alone is no new
   save, and a save that carries no clock or cartridge leaves this
   console's as they are (`savepush.cpp`, gather; `saves.cpp`,
   `restoreClock`). A folder save goes up as one zip, in Sigil's unit for
   its system where the console's folder differs from it (Wii, 3DS and
   Switch; `dirsave.h`, `ZipShape`): a Switch game's holds the profile's
   saves as `<title>/...` and the device's, which every profile on a
   Switch shares (Animal Crossing's island), as `device/<title>/...`, and
   never the size file Eden keeps beside a save. A Wii save's zip leaves out
   the folder for its kind of title, so the launch worker reads it off the
   game's file through Sigil before the saves are fetched (`wii::saveKind`,
   `LaunchJob::wiiKind`), and sets aside a copy an earlier version put in the
   wrong one (`setStrayWiiSaveAside`, #881). Which save a launch restores is one rule,
   `savepick.cpp`: the newest RomM holds for this person that this console
   can use, among the current snapshots of the game's save channels and
   the saves from before channels under the core's tag (RomM lists a
   snapshot's save among a game's saves too, with its channel named, and
   that one is never taken for an old one); this console's own copy wins
   while it is still owed to RomM, and is used when RomM has none. A
   snapshot's save is dated by the save's own row among the game's saves,
   when RomM first stored those bytes (`savepick::dateSaves`): a snapshot
   that changed only its states carries an older save. ANOTHER EMULATOR'S
   SAVE (#346, step 8), in a channel or another app's in no channel, is
   asked of RomM in this console's form, through the save library RomM
   builds in, Sigil (`fetchSaves`, `toOwnForm`): RomM converts it for the
   core as Sigil names it (`catalog::saveForm`), hands a cartridge
   system's over as stored, and says when it converts nothing for a
   system, whose file then travels as it is; the answer is checked for
   the size, the marks and a save in it (`catalog::SaveCheck`,
   `cab::passesCheck`), a battery for being no longer than the loaded
   core's as the game starts (`coreReadsBattery`). One that fails leaves
   the start to the newest this console can use as stored, and the start
   says "Couldn't use the newest save" (the session's
   `couldNotUseNewest`); one RomM says holds none of the game's saves,
   such as another app's blank memory card, is no save
   of it, and the start says nothing (`holdsNoneOfTheGame`,
   `savepick::Others::HoldsNone`). Where Sigil names a
   difference RomM does not convert yet (DS, Game Boy Advance, the Mega
   Drive family), a save handed over as stored is used only when this
   core made it, RomM's own `may_load` rule (`savepick::mayLoad`); an
   arcade game takes no other app's save at all (`OwnForm::arcade`). A
   Switch game's is the one the console converts itself (`switchsave.h`,
   `takeOtherSwitch`): RomM converts a Switch save only when it knows the
   game's title ID, which it never reads with a player's keys, so the
   console asks RomM for the save as stored, reads the ID from the game's
   dump with the keys Eden is given, and has the Sigil it carries restore
   the save for Eden; nothing about the game is written to RomM. Every
   push names the core in Sigil's spelling beside the tag. What RomM holds and the
   picked save's bytes are fetched on the launch worker (`fetchSaves`) and
   written on the frame thread (`saves.cpp`); a save of the game that lands
   on RomM between the two makes the fetch stale, and the console's copy
   stands. The game's page reads its "Saved" line through the same rule
   (`listSaves`). A start that put RomM's save from before channels in
   place brings it into the channel this console saves into, the first
   time the game is started after the update (decision 2 of 2026-11-15):
   the restores note each row they took, the rule says what goes
   (`savepick::oldSaveToCopy`), and the game's owed push names the row for
   RomM to copy (`copy_of`), no byte sent and the row left as it is for a
   console still on the old version; a save that was several rows (Sega
   CD's two) goes as one zip of them (`savepush::markOldSave`). The game's
   states from before channels go into that first snapshot with it, from
   this console's copies, as their bytes, since RomM holds them in no
   snapshot (answer 5 of 2026-11-17). It is no
   save this console owes, so the next start still takes RomM's newest, and
   it is sent only while RomM still has each row as the start took it.
4. Offline, the console uses its copy of RomM's saves and save channels as
   last seen (`savemirror.h`), so a launch decides as it would online. What
   offline will need is fetched while online: every game on the drive's
   saves, its channels, and the bytes of the save the same rule picks
   (`offline_sync.cpp`); the server is tried in the background while it is
   away, and what is owed waits as markers on disk. Back online it goes at
   once, and the save made later wins (`savepush::send`, step 2 of
   "Leaving a game"): the console's goes on top when its save was made
   after the other device's push reached RomM, else RomM keeps it beside
   the current as a branch, 30 days by RomM's
   `SNAPSHOT_BRANCH_LIFETIME_DAYS`; the save it replaces on top stays in
   the channel's history, which RomM trims to `SNAPSHOT_RETENTION` (10).
   A RomM TOO OLD FOR SAVE CHANNELS (no `SAVE_SYNC` in its heartbeat) is
   neither read nor written for a save or a state (#346, step 9; decision 7
   of 2026-11-15, answer 4 of 2026-11-17; `romm::serverTakesSaves`): a
   start goes by the copy as last seen, as offline, the game's page and
   Load latest state by the console's own states, the offline download
   fetches no save, and a push waits with nothing asked
   (`savepush::Sent::Waits`). Nothing is said on the TV. The heartbeat the
   reconnect thread asks once a minute notices the server gaining channels,
   and what waited goes at once (`App::followServer`). `savemirror.h` also
   keeps one note of the console's own, which forgetting RomM's copy
   leaves: the snapshot it holds of the game, written by a start from one,
   with the content hash of every save of the game it has held. RomM keeps
   a note of what each device holds too, but every CabinetOS console is one
   device there, so only the console's own note can tell a save another
   console made, or tell one of its own that RomM's website put back on top
   (a new snapshot with the same save inside).

### System update

1. The frontend (`updateflow.cpp`, through `update.cpp`) starts
   `cabinetos-update-check.service` with `unit::start`, by hand or weekly
   when that setting is on.
2. The unit runs `/usr/libexec/cabinetos-update check` as root, in the
   SELinux domain `unconfined_t` as Bazzite's own updater runs, so a new
   image's labels can be written: `bootc
   upgrade --check`, the size of what is missing, and the RomM version the
   new image needs, its `cabinetos.romm-needed` label (the Justfile puts it
   on every image, from `cabinetos.env`, and stops the build when
   `docs/wiki/romm.md` names another). It writes the answer to
   `/run/cabinetos-update/status`; a label it cannot read fails the check.
3. The root script decides: it reports an update whenever bootc finds a
   different image (bootc compares digests, not versions), and "ready" when
   one is already staged. An image downloaded but never staged, left by a
   download stopped while staging, is still reported as an update, though
   bootc's check says "No changes" for it: the script reads it from `bootc
   status` (the booted deployment's `cachedUpdate`), and Download stages it
   without fetching it again. The frontend shows what the file says, and between
   checks still offers a version it found earlier if that is not the one
   running. It holds back an update that needs a newer RomM than the
   server's (`update::rommFor`): "Needs RomM 5.5 or newer." and Download
   greyed out. The server's version is the newest heartbeat's from any
   client this run (`romm::heardServerVersion`), which the frontend writes
   down in `settings.json` for a start with RomM out of reach.
4. Download starts `cabinetos-update-download.service`, which checks again
   and stages the newest image; the next restart or power off applies it.
   It stops a download in which nothing has moved for 60 seconds, and
   allows 10 minutes once bootc is staging, which can wait that long on a
   slow disk with nothing to show for it. An
   image newer than the one on screen that needs another RomM is not
   fetched: the script reports it as available instead, and the frontend
   decides again.
5. **Roll back** (#862, `rollbackflow.cpp`) starts
   `cabinetos-update-rollback.service` behind the Power menu's fade to
   black. The script writes `/var/lib/cabinetos-update/rolled-back` (from,
   to, when), runs `bootc rollback`, and reads back that the older version
   starts next; then the frontend asks for the restart. The check and the
   download refuse the version in that record (`state=skipped`), and once
   there is one they ask the registry, not `cachedUpdate`, what "No changes"
   stands for. The row's version is `rollback::offer` (`rollback.cpp`), read
   from the boot entries and the deployments, since `bootc status` answers
   only root; root looks again itself. The first start on the older version
   (`noticeRolledBack`, before `noticeAppliedUpdate`) forgets an update that
   was waiting, and Home asks once about a diagnostic report.

**The boot menu** (`docs/decisions/2026-12-22-roll-back-and-the-boot-menu.md`).
`cabinetos-boot-menu.service` runs `/usr/libexec/cabinetos-boot-menu start`
at every start, which keeps `/usr/share/cabinetos/boot-menu.cfg` copied to
`/boot/grub2/cabinetos.cfg` and one line in `custom.cfg` that reads it. Two
minutes after Home is up the frontend starts `cabinetos-boot-good.service`
(`App::markGoodStart`), which sets `cabinetos_good` in `grubenv`; GRUB hides
the menu when it is set, and takes it back at every start. ostree leaves the
old names on its boot entries when two versions share a kernel, so
`cabinetos-boot-names.service` has the same script put each entry's own
version in its title at shutdown, after ostree's last write, and every start
looks again.

Where a console takes its updates from is set once, at the first start of a
new console, however the image reached its drive: the installer ISO, or a
disk image (`docs/decisions/2026-11-03-first-time-setup-in-the-os.md`).
`cabinetos-update-source.service` runs `/usr/libexec/cabinetos-update-source`
at the first start of each deployment, alongside systemd-sysusers, which
makes the account (`system_files/usr/lib/sysusers.d/cabinetos.conf`; its
home is `tmpfiles.d/cabinetos.conf`'s). On a console with one deployment
that does not follow a signed CabinetOS image yet, it points it at
`ghcr.io/mmagtech/cabinetos:latest`, signed, offline; every console that
updated into the image it leaves as it is.

How a change gets into that image is in CONTRIBUTING.md, "How a change
reaches a console".

### Running from a USB drive

A portable install is the disk image written to a USB drive and booted on
somebody's PC (`docs/decisions/2026-11-03-running-from-a-usb-drive.md`).
`build-disk.yml`'s `portable` type makes that file: bootc-image-builder makes
a raw disk with no account and no size (`disk_config/portable.toml`),
`ci/make-portable-image.sh` shrinks it, gives it an ISO install's boot line,
does beforehand or delays what a first start would otherwise write
(`docs/decisions/2026-11-04-portable-first-start.md`),
takes out the boot file that would add an entry to the PC's boot list, adds
the key screen a PC with Secure Boot on needs
(`docs/decisions/2026-11-04-portable-secure-boot.md`) and compresses it, and
`ci/check-portable-boots.sh` boots the result in a VM, with Secure Boot on and
with it off, and fails the run unless both reach first run
(`docs/decisions/2026-11-03-portable-disk-image.md`).
What tells a portable apart at run time is one test, `cabinetos-system-disk portable`: the drive
the system is on can be unplugged (the console's own test,
`storage::isExternalDevice`). Then, at each start:

1. udev runs `/usr/libexec/cabinetos-system-disk` on every drive
   (`90-cabinetos-system-disk.rules`). The console's own drive was hidden from
   udisks already (#223); on a portable every drive of the PC that cannot be
   unplugged is too. The console mounts, lists and formats only what udisks
   does not ignore (`drives.cpp`, `consider`), Steam's Storage page leaves it
   out, and Steam is given libraries only on drives the console mounted
   (`cabinetos-steam-libraries`).
2. `cabinetos-grow-root.service`, early, grows the system's partition and
   filesystem into free space directly after it (`cabinetos-grow-root`); after
   the first start it finds none.
3. On a start with no time zone, chrony does not start
   (`chronyd.service.d/50-cabinetos.conf`). First run opens at the time zone;
   the city chosen starts `cabinetos-timezone@<zone>.service`
   (`68-cabinetos-timezone.rules`), which sets the zone and reads the system
   clock again from the PC's clock, which stays in local time
   (`system_files/etc/adjtime`), and leaves that clock alone.

An install from the ISO is on the PC's own drive and has the installer's
zone and clock setting, so none of this happens there.

## 4. Where to look for the most common changes

| To change | Look in |
|---|---|
| Words or layout on a screen | the screen's file (section 1), its numbers in `design.h`; judged on the television |
| A Settings row | `settingsflow.cpp` (the rows and what each does), the feature's `*flow.cpp`, docs/SETTINGS.md; a row or a panel's answer coming or going glides in `settings.cpp` (`setCategories`) and `choice.cpp` (`replace`), by `glide.h`, `--rows-glide-test` |
| What a button does, or where it goes | `input.cpp` (who gets the event), `nav.cpp`, `actions.cpp`; then About, How to, `docs/wiki/navigation.md`, the printable guide (`docs/wiki/controls.html`, made into `controls.pdf`), and the instruction booklet (`docs/wiki/booklet.html`, made into `booklet.pdf`) |
| Which core plays a platform | `catalog.cpp` (the platform table), `savetable.cpp` (its saves' tag); for an arcade game, `arcadematch.cpp` and `cores/arcade-sets.sh` (`docs/decisions/2026-10-28-arcade-emulator-from-the-zip.md`), but a Triforce game, the Dolphin core's by its folder (`arcadematch::playsByFolder`, #618), for MAME 0.289's pins `cores/fetch-mame.sh`, for sm2-emu's `cores/build-sm2emu.sh`, for Supermodel's `cores/build-supermodel.sh`, and for xemu-chihiro's `cores/build-xemu-chihiro.sh` |
| An option the console sets on a core | `coreoptions.cpp`, `quality.cpp`, `sysopts.cpp`, `wii.cpp` (Dolphin's rumble for Wii) and `vectrexsheets.cpp` (the Vectrex picture fitted to its sheet): the five sources `launch.cpp` merges, in that order, with `coreoptions.cpp`'s `regionOptions` between the second and the third, with a test's `--core-option` laid on top of all five by the core host (`Core::setCommandLineOption`), and `--check-option-tables` checks against `cores/options/` (`optcheck.cpp`); a libretro core in `catalog.cpp`'s table with no list there fails it |
| The shape a game is drawn in, or a picture of it made in | `core_picture.cpp` (`cab::shownAspect`, the shape, and `cab::pictureSize`, a picture's size; `Core::readFrame` reads the frame and `cab::finishFrame`, on any thread, makes the picture of it; `Core::snapshot` is both at once), `play.cpp` (`App::drawGamePicture` draws the game); PCSX2's frame comes in its shape (`frontend/ps2/CabinetPS2Host.cpp`, `ReadBackFrame`); `docs/decisions/2026-11-23-a-game-is-shown-in-its-emulators-shape.md` |
| A new libretro core | `cores/build-core.sh` (a `case` arm, and any patches in an `if [ "$CORE" = <core> ]` block of its own; its name there is the core's name everywhere, and the file is that name without a trailing `_libretro`, plus `_libretro.so`; nothing else in that file changes, or CI rebuilds every core: `ci/core-cache-key.sh`), `build-core.yml`'s list, the two counts of 25 (`ci/stage-image-payload.sh`'s `EXPECTED` and `build_files/install-frontend.sh`), `cores/options/<core>.txt` (made from what `tools/core-options.c` prints for the built core; `cores/check-options.sh` runs it), `catalog.cpp` (the platform's row; the table is positional, read its struct first), `savetable.cpp` (its two tags), `coreoptions.cpp`, `achievements.cpp`'s console table for a new system, `docs/wiki/systems.md`, and the licences (CONTRIBUTING.md, "Duties") |
| Moving a core's pin | its `COMMIT` in `cores/build-core.sh`; in the same commit `cores/options/<core>.txt`, and the same commit in `licences/SOURCES` (then `tools/fetch-licences.py`) and `docs/LICENCES.md` |
| An emulator run as a program | `standalone.h`, its `standalone_<name>.cpp`, its `build_files/install-*.sh` or `system_files/usr/share/cabinetos/flatpaks.list`, its row in `catalog.cpp` |
| The RPCS3 team's settings for a PS3 game | `build_files/rpcs3-config-database.json`, the snapshot of RPCS3's per-game settings database, refreshed by `tools/fetch-rpcs3-config-database.py` only when RPCS3's pin moves (CONTRIBUTING.md, "Duties"), with the pin it was taken against in `build_files/rpcs3-config-database.pin`, which `ci/check-rpcs3-snapshot.sh` and the image build hold to the pinned one; `build_files/install-rpcs3.sh` puts it beside RPCS3, and `standalone_rpcs3.cpp` (`prepareRpcs3`) copies it into RPCS3's config folder before every start; `docs/decisions/2026-11-06-rpcs3-settings-database-snapshot.md` |
| What an emulator may reach on the network | `netblock.cpp` (inside the program), `standalone.cpp` and `standalone_xemu.cpp` (programs: bwrap, `flatpak run --unshare=network`); `docs/decisions/2026-10-26-emulators-get-no-network.md` |
| A RomM request or field | the client (`romm.h`, `romm_*.cpp`, `romm_types.h`); RomM's documentation and behaviour decide; the map of every request is #398's Part 5, section 48 (the audit's comments on #398 each start "Audit, Part N", and sections are numbered across the parts) |
| What Home and the Library show, or when they ask RomM again | `library.cpp` (`readLibrary`, what is asked; `putLibrary`, what is built; `showPlayable`, Home's rows from what plays now), `libraryrefresh.cpp` (when, Home's highlight, and following the light guns and the Wii Remotes), `libraryscreen.cpp` (`refresh`, the Library's), `glide.cpp` (how they move there); `--library-refresh-test` holds each case; a hidden system's part in each, `hiddensystems.cpp`, `--hidden-systems-test` |
| Saves and states | `savetable.cpp` (what and where), `saves.cpp` (gathering and restoring), `savepick.cpp` (which save a start continues from), `savepush.cpp` (the snapshot a game's save goes up in when it is left, and RomM's answer), `savepicture.cpp` (the save's own picture), `states.cpp`, `presswriter.cpp` (what Save state and Screenshot leave on the drive), `statefile.cpp` (what a state file holds), `uploader.cpp` (the queue), `pending.cpp` (the markers), `romm_playdata.cpp` (the requests), `standalone_play.cpp` (emulators run as programs) |
| Something in the image (a package, a unit, a rule) | `build_files/`, `system_files/`; an image build, so it is proven on `testing` |
| Which output plays the sound (the TV, headphones, a speaker or jack that cannot sense a plug, a backup while the TV's is gone) | `system_files/usr/share/wireplumber/scripts/cabinetos-sound-output.lua` (the rule, and why each step exists), `system_files/usr/share/wireplumber/wireplumber.conf.d/60-cabinetos-sound-output.conf` (what else the rule needs, and how it loads), `build_files/sound-output-rule.sh` (the build fails if a WirePlumber update changes what the rule stands on) and `build_files/sound-backup-output.sh` (pipewire-pulse started at login, so PipeWire's Dummy Output catches the sound while the screen sleeps or the TV is off; the build fails if PipeWire moves either); `docs/decisions/2026-11-04-one-sound-rule.md`; `docs/decisions/2026-10-26-sound-backup-output.md` |
| Wi-Fi's background scans and power saving | `system_files/usr/lib/NetworkManager/dispatcher.d/50-cabinetos-wifi-scans` (the scan rule set after each connect, and why), `system_files/usr/lib/NetworkManager/conf.d/50-cabinetos-wifi.conf` (power saving off), `build_files/wifi-scan-rule.sh` (the build fails if NetworkManager or wpa_supplicant moves what either stands on); `docs/decisions/2026-11-08-wifi-scans-and-power-saving.md` |
| Something the console must do as root | a script in `system_files/usr/libexec/`, its unit, a polkit rule naming the unit, `unit::start` from the frontend, and a status file |
| A Sinden light gun | What the console does with it: `lightgun.cpp` (finding the guns, reading them, their buttons in the menus and in a game, the rear right button's tap and hold, gun 1 and gun 2 and their swap, each gun's sight, the D-pad hold, the Recoil switch), `settingsflow.cpp` (Settings, Controllers' Light guns row, under Wii Remotes, while a gun is in its seat; focus on it as it goes passes to the row that takes its place, `SettingsScreen::setCategories`), `gunpanel.cpp` (the panel it opens: each gun as Light gun and Make player N, Recoil, Calibrate), `guncalibration.cpp` (the calibration screen), `guncamera.cpp` (each gun's camera exposure, kept per gun and TV, and whether it streams), `gunaim.cpp` (Sinden's software started and stopped as a gun's aim is wanted and whenever what a gun should hold changes, its coming or the Recoil switch, and each gun aimed or not), `batteryrow.cpp` (G1 then G2 in the top bar, left of the pads, for each gun in its seat, a drop's three seconds included, coming and going as the pads do), `play.cpp` (`followGunsInGame`: the pause hold, the calibration hold, a gun plugged in mid-game, the border, when the cameras are kept, whether a gun's aim is wanted; `gunGameHasScreen`: a light-gun game has the screen, a core's or an emulator of its own's; `readGameInput`: the aim laid onto the picture; `drawGamePicture`: the screen look drawn flat while the border is up, from `looks.cpp`'s settings), `core_input.cpp` (`Core::setGun`, libretro's light gun and pointer, and PlayStation 2's; `gunPresses`, gun 1 pressing the pad beside it, rule 4), `launch.cpp` (`lightgun::takes`, each game's gun rules: each gun's device in the port its core takes it in, in a home game only once a gun started it or that gun's trigger brought it in (`lightgun::gunsWaitForTrigger`, `LaunchJob::startedByGun`), in the port of the pad beside gun 1 only once its own trigger brought it in, on the 3DO where whoever started the game puts it (`lightgun::portsFor`), as the home list's gun word says, or the ports a core that puts its own gun in fills itself; a PS2 gun game by the home list or PCSX2's own GunCon 2 table, drawn by the console when a gun starts it; MAME 0.289's crosshairs off in the game's own settings file, `mamehome.cpp`; and Sinden's software asked for as a light-gun game loads), PlayStation 2's GunCon 2 (`ps2.cpp`, with `ps2::widescreenFor`, a GunCon 2 game never given PCSX2's widescreen patch; `pausemenu.cpp`, no Widescreen row in one; `ps2window.cpp`, the border over PCSX2's own window when a gun comes mid-game; `frontend/ps2/CabinetPS2Gun.cpp`, the GunCon 2 in each USB port with a gun, its aim, its buttons, the rear right its calibration shot; `frontend/ps2/compile.sh`, PCSX2's table of GunCon 2 games read at the pin), `lightgun_games.cpp` (which home games take a gun and which gun, by what their files hold, from `/usr/share/cabinetos/light-gun-games.txt`, made by `tools/light-gun-games.py`; `docs/decisions/2026-11-28-home-light-gun-games-by-fingerprint.md`; its `cartridgeFingerprint` is also how `multitap.cpp` knows a Genesis game on the four-player list), `arcadematch.cpp` (`setGunReady`: an arcade gun game plays only in an emulator handed a gun, and only while one is plugged in), `detail.cpp` (`followWhatPlaysOnDetail`: an open game's page asks that again as a gun comes or goes, Play or *Needs a light gun*), `system_files/usr/lib/udev/rules.d/72-cabinetos-light-gun.rules` (the gun kept from gamescope and SDL, and the virtual guns marked a gun and given to the console's user); over an emulator of its own, `standalone_play.cpp` (the guns handed to a light-gun game, a home one, PS3, only when a gun's press on Play started it, the border on the console's window over it, the calibration screen over it, `openStandaloneCalibration`, and Sinden's software asked for as it starts), `vgun.cpp` (the virtual guns that game's program reads) and each program's file for what its settings say of them (`standalone_sm2emu.cpp`, `standalone_supermodel.cpp`, `standalone_chihiro.cpp`, `standalone_windows.cpp`, `standalone_lindbergh.cpp`, and `standalone_rpcs3.cpp`, whose Move reads the virtual guns in a layout of RPCS3's codes, in a world where no other mouse is one); `docs/decisions/2026-11-27-light-gun-rear-right-on-release.md`, `docs/decisions/2026-11-27-light-gun-border-stays-for-the-game.md`, `docs/decisions/2026-11-28-gun-games-drawn-flat.md`, `docs/decisions/2026-11-28-no-crosshair-in-light-gun-games.md` (the emulators' crosshairs off: FinalBurn Neo's, FCEUmm's, Snes9x's, Beetle Saturn's, Flycast's and Opera's in `coreoptions.cpp`, MAME 2003-Plus's by `lightgun::coreOptions`, MAME 0.289's in `mamehome.cpp`, the board programs' in their settings), `docs/decisions/2026-11-28-light-gun-pump-is-the-second-button.md`, `docs/decisions/2026-11-28-mame-crosshair-off-in-the-games-settings.md`, `docs/decisions/2026-11-28-light-gun-port-from-the-core.md`, `docs/decisions/2026-11-28-light-gun-presses-the-pad-beside-it.md`, `docs/decisions/2026-11-28-master-system-light-phaser-port.md`, `docs/decisions/2026-11-28-saturn-gun-games-show-the-whole-picture.md`, `docs/decisions/2026-11-29-home-guns-placed-by-who-starts.md`, `docs/decisions/2026-11-28-no-widescreen-in-guncon-2-games.md`, `docs/decisions/2026-11-28-ps2-gun-game-drawn-by-the-console.md`, `docs/decisions/2026-11-28-ps2-gun-rear-right-is-the-calibration-shot.md`, `docs/decisions/2026-11-28-light-guns-numbered-as-controllers.md`, `docs/decisions/2026-11-28-light-guns-for-emulators-of-their-own.md`, `docs/decisions/2026-11-28-light-gun-border-over-a-program.md`, `docs/decisions/2026-11-28-ps3-guns-as-playstation-move.md`, `docs/decisions/2026-11-28-light-gun-camera-sets-itself.md`, `docs/decisions/2026-11-28-light-gun-calibration-screen.md`, `docs/decisions/2026-11-28-sinden-runs-only-while-aimed.md`. Sinden's software, which aims it (which gun and camera a copy drives, its settings, its world, a copy restarted when it does not stream from its camera or its camera leaves USB): `system_files/usr/libexec/cabinetos-sinden` (the launcher: the gun's camera, the settings it changes, recoil as the console's Recoil switch says, the world it builds, the watch that stops a copy not streaming from its camera, the wait before a start after failed ones), `system_files/usr/lib/systemd/system/cabinetos-sinden@.service` (one copy per gun, started and stopped by `gunaim.cpp`, stopped with its serial port, restarted when it stops) and `system_files/usr/share/polkit-1/rules.d/70-cabinetos-sinden.rules` (the console may start and stop it), `build_files/install-sinden.sh` (Mono, and Sinden's files pinned); `docs/decisions/2026-11-27-one-sinden-copy-per-gun.md`, `docs/decisions/2026-11-02-sinden-software-in-the-image.md`. Its buttons on the screen and the page: How to (`about.cpp`), `docs/wiki/navigation.md` (the two holds in a game), `docs/wiki/light-guns.md` (everything a player needs about the guns) and the printable guide |
| The Kinect | the device, its camera and the light guns' turn: `kinect.cpp`; which games: `xex.cpp` (the mark), `catalog.cpp` (`coverageFor`: greyed without one); its emulator: `standalone_kinect.cpp`; who is in it, their saves and avatars: `kinectpeople.cpp`, `x360avatar.cpp`; when it is wanted, and no dimming while it plays: `App::followKinect` in `standalone_play.cpp`; its device rule: `72-cabinetos-kinect.rules`; why: `docs/decisions/2026-12-25-kinect-games-in-a-second-xenia.md`, `docs/decisions/2026-12-25-everyone-in-a-kinect-game.md` |
| LinkUp | the words and screens: `linkuprules.cpp`, `linkupscreen.cpp`, `linkup.cpp`; a session: `linkupsession.cpp`; anything on the network or a key: `linkup/`, and what it says to a server is `PROTOCOL.md` in MMagTech/cabinet-linkup; the stream's settings: the top of `stream_host.h`, `stream_friend.h` and `friend_sound.h`, and #654's third comment for why each is what it is |
| A Game events message or field | `gameevents.cpp` (the messages: a field is added, never renamed or removed, and a break is `format` 2), `gameevents_test.cpp` (every field is checked there), `docs/decisions/2026-11-15-game-events.md` |
| A command-line flag or a self-test | `cli.cpp` (the flag), `probes.cpp` (where a probe or test is called), the feature's own file for its test (`players.cpp`'s `players::test`), `selftests.cpp`, `testhooks.cpp`. There is no test framework: a test is a flag that exits with 0 when it passes |

## 5. Decisions, and why

Each with where it is recorded.

- **Screens return Actions; the App acts.** So a screen cannot start a
  download by accident (main.cpp's and screens.h's headers).
- **One program, which owns the frame and hosts the cores itself**, instead
  of a skin on RetroArch or another frontend (docs/PROJECT.md, "Constraints
  and principles", 4; "How Cabinet hosts cores").
- **Big emulators run as programs, played as games** (docs/PROJECT.md, open
  question 32).
- **Pulled games are a cache; kept games stay** (docs/PROJECT.md, "The
  backend model"; `cache.h`), until RomM no longer has the game
  (`docs/decisions/2026-11-01-game-gone-from-romm.md`).
- **Home and the Library ask RomM again while the console is on**, only when
  somebody is looking, and change in place
  (`docs/decisions/2026-11-23-library-keeps-up-with-romm.md`).
- **gamescope, not Bazzite's gamescope-session-plus** (cabinetos-session's
  header; docs/PROJECT.md, open question 3).
- **The on-disk layout** (docs/PROJECT.md, open question 18; `storage.h`).
- **Vulkan first in the core host** (docs/PROJECT.md, open question 20).
- **The tested image is what ships**; a merge promotes it instead of building
  again (docs/SETTINGS.md, System, "THE TESTED IMAGE IS WHAT SHIPS").
- **Updates are signed, and the console checks** (`build_files/require-signed-updates.sh`).
- **First-time setup is the image's, not the installer's**: the account and
  the update source, so the ISO and a disk image share one copy
  (`docs/decisions/2026-11-03-first-time-setup-in-the-os.md`).
- **A portable install leaves the PC alone**: its drives hidden through
  udisks, its clock in local time, the time zone asked on first run
  (`docs/decisions/2026-11-03-running-from-a-usb-drive.md`), and no boot entry
  written into its firmware (`docs/decisions/2026-11-03-portable-disk-image.md`).
  The one thing that can stay is the key a tester enrols on a PC with Secure
  Boot on (`docs/decisions/2026-11-04-portable-secure-boot.md`).
- **No emulator settings page; three picture levels** (docs/SETTINGS.md, "The
  screen"; `quality.h`).
- **Settings, as built** (docs/PROJECT.md, open question 31; docs/SETTINGS.md
  is the final state).

## 6. Known gaps

- **The frame thread loads the core at the press** (`beginLaunch`, 10 to
  80 ms measured) and loads the game behind the curtain (`pumpLaunch`). The
  game's saves have come from the launch worker since #481; nothing behind
  the curtain asks the network (`launch.cpp`, `saves.cpp`).
- **RomM paths spelled outside the client:** the firmware and one-file game
  downloads (`launch_routes.cpp`), `probes.cpp`, the manual (`manual.cpp`),
  avatars (`startup.cpp`), a cover's address in a log line (`image.cpp`) and
  the cover cache's key (`covercache.cpp`). They should move into the client.
  `ci/check-romm-paths.sh` lists them and fails a pull request that adds
  another.
- **CI runs the option tables and the self-tests `ci/run-self-tests.sh`
  lists;** the tests it names as needing a screen, a core, a game or a server
  are run by hand. No Python is tested, and neither are
  `tools/` and `disk_config/`.
  A pull request to `main` never builds the cores, `frontend/ps2`, Cemu,
  sm2-emu, Supermodel, xemu-chihiro, Sunshine or the image, so a fault there first shows at the maintainer's
  testing push, including a core's options list that no longer matches
  (`cores/check-options.sh` runs inside the core build).
- **No test framework and no single local check command:** a test is a flag
  in the shipped program. The compiler's warnings are listed, not counted
  against a baseline.
- **Some test tools lean on state the maintainer set up by hand** on his
  console: `tools/ui-loop.sh` (a folder of cores and the builder image),
  `tools/check-applied.sh` (the builder image) and the disc rig
  (`tools/disc-rig/README.md`). Their machines come from the environment
  (CONTRIBUTING.md, "Running and testing").
- **A fork's image carries the project's key and image name until the fork
  runs `fork-kit/setup.sh`:** they are written into tracked files, which
  `fork-kit/setup.sh --files` lists.
- **A test stand-in is not in the repository:** the frame-time tool many
  comments cite as `frames.py`. (`racemock.py`, which `--romm-race-test`
  needs, is `tools/racemock.py` since #488.)
- **Not built yet:** choosing a different core for a game, and exporting
  (`detailscreen.cpp`'s note).
- **The test instruments ship in the program**, run only by a flag.
- **A scratch `--storage-root` does not isolate a run on a console:** the
  sign-in tokens and the PIN live in `~/.config/cabinetos/` and Remote
  Play's files in `/var/lib/cabinetos`, whatever the storage root
  (`accounts.cpp`, `remoteplay.cpp`), so a headless test on a signed-in
  console acts as that console's person. A scratch `HOME` and
  `CABINETOS_DRIVES` separate the sign-in and the drives, and
  `CABINETOS_LIGHT_GUNS` at an empty folder the console's light guns
  (CONTRIBUTING.md, "Running and testing"); Remote Play's files stay.
- **No documented way to run your own build on your own console without
  an image build** (your own image, from a fork, is `fork-kit/README.md`),
  and the environment variables a run off a console needs (`CABINETOS_SHADERS`,
  `CABINETOS_PAD_DB`, `CABINETOS_ASSETS`, `CABINETOS_STORAGE`,
  `CABINETOS_DRIVES` and others; `grep -n 'getenv("CABINETOS_' frontend/src/*.cpp`)
  are written down nowhere.
- **Positional data that an ordinary edit can break silently:** the App's
  member order (app.h) and the rows of catalog.cpp's table.
- **Building leaves files in the tree:** the Makefile writes `.o` and `.d`
  files beside the sources, not in `build/`; git ignores them
  (`frontend/.gitignore`).
- **The faults the audit recorded** are on #398, Parts 3 to 5, and become
  pull requests or issues next.

## 7. Where the docs and the code disagree

None is known. The audit (#398, Part 5 sections 44 and 45) found the two
apart in many places. The docs tidy (#427, "Docs tidy: every doc true to the
code, or marked as history (#398)", 2026-10-17) put the docs right, and moved
what describes the project as it was to `docs/history/`. The code comments
it left were put right by 2026-11-03.

`docs/PROJECT.md` is frozen, so an old line there can still differ from the
code; its index gives where each question ended. A disagreement found from
now on is fixed in the same pull request, or listed here until it is.

## 8. What leans on other projects

Moved to [reference/other-projects.md](reference/other-projects.md):
everything CabinetOS has built that works only because another project
behaves a way it does not promise, and where each is checked when that
project moves.
