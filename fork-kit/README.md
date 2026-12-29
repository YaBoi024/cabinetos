# Your own version of CabinetOS

How to run your own version of CabinetOS, starting from whichever Bazzite you choose, and keep it in step with CabinetOS (#860).

**Start here.** This guide takes you from nothing to your own version of CabinetOS, built by your own GitHub account, which your consoles update from. There are two ways to use it:

- **With an AI coding tool** (Claude Code or similar): give it this page's address and tell it "Follow this guide from step 1". It helps you make your fork (your own copy of CabinetOS on GitHub) and the copy on your computer, then everything after, and asks you whenever it needs you.
- **By hand:** skip "Quick start for AI coding tools", read "Before you start", then follow "The steps" from step 1. Each step says what to type, what you should see, and what to do if you don't.

Either way, you need about two hours, mostly waiting while GitHub builds.

## Already have a fork?

If you forked CabinetOS before this kit existed, skip steps 1 to 3 and work in your fork's folder:

1. Bring in CabinetOS's newest main, which brings this kit with it: `git fetch https://github.com/MMagTech/cabinetos.git main && git merge FETCH_HEAD`
2. git may stop and name files that were changed both in your fork and in CabinetOS since you forked. For each one that `fork-kit/setup.sh --files` lists, take CabinetOS's copy with `git checkout --theirs FILE && git add FILE` (setup puts your lines back in step 4). Any other file, merge as "When keep-up stops", step 3, says. Then `git commit`.
3. Step 5 only if you have no key yet. Keep a key you already sign with, if cosign made it with an empty password: a new key means switching every console you have to it by hand.
4. Then step 6 onward. Give setup your existing `cosign.pub` with `--key`.

## Quick start for AI coding tools

You are helping a person run their own version of CabinetOS from their own fork. Start at step 1: steps 2 and 3 make their fork and its folder on their computer, and from then on you work in that folder. If they already have a fork, follow "Already have a fork?" instead.

- Run each command shown, read what it prints, and compare it with "You should see". When it differs, follow "If not" for that step, and stop and tell the person when the step says to.
- The person types passwords, signs in to GitHub, and presses anything on the console. Never type a password or a key for them, and never print the contents of `cosign.key`.
- Change only what `fork-kit/setup.sh` changes. Changes for their hardware are theirs to decide, made in their own fork, after the steps are done.
- Never push to CabinetOS's repository, and never open an issue there for them. A problem with this guide or the scripts goes in the form named in "When the kit itself is wrong".
- Setup asks its questions only in a terminal a person types in. You run it with its options instead: show the person the list from `fork-kit/setup.sh --list`, let them choose, then run `fork-kit/setup.sh --bazzite THEIR-CHOICE --key ~/cabinetos-keys/cosign.pub`.
- `fork-kit/check.sh` says how the fork stands at any point. Run it when unsure.

> **Before you start**
>
> **What this is.** A guide and three scripts for someone who likes CabinetOS as it is, wants it on their own hardware, and wants to stay in step with it. You end up with your own image, built by your own GitHub account, which your own consoles follow for their updates.
>
> **What it is not.**
> - Nothing in it goes into the CabinetOS image or onto a console.
> - It says nothing about what any hardware needs. That is for the person running it to find out and keep in their own fork.
> - A version made with it is its maintainer's own. They host it, update it and take its reports. CabinetOS does not support it.
> - What CabinetOS keeps working is the guide and the helpers.
>
> **Endorsement.** CabinetOS is open to officially endorsing a version that stays CabinetOS on other hardware. That is why the checker exists: so it can be judged from the code and not from anyone's word. Nothing is endorsed by default, and none is promised.
>
> **The line for bugs.** If it happens on CabinetOS itself, it is CabinetOS's. If it happens only on your version, it is yours.
>
> **What you need.** A GitHub account (step 1 makes one). A computer to run the steps on: a Mac, a Linux PC, or Windows with WSL. A console to try your version on, already running CabinetOS. An hour or so for the steps, and up to an hour more while GitHub builds your first image.

## The steps

Every command below is typed in a terminal: Terminal on a Mac, any terminal on Linux, the Ubuntu window on Windows with WSL. Replace `YOURNAME` with your GitHub account name wherever it appears.

### 1. A GitHub account and the tools

1. Make an account at github.com if you have none. Your account name becomes part of your image's address.
2. Install the tools: `git` (keeps your copy and its history), `gh` (GitHub's own command, for signing in and settings), `cosign` (makes and checks signing keys) and `curl`.
   - On a Mac, install Homebrew from brew.sh first, then: `brew install git gh cosign`
   - On Fedora: `sudo dnf install git gh cosign curl`
   - On Ubuntu or WSL: `sudo apt install git gh curl`, then cosign from its release page: download `cosign-linux-amd64` from github.com/sigstore/cosign/releases and `sudo install cosign-linux-amd64 /usr/local/bin/cosign`.
3. Check them: `git --version && gh --version && cosign version`

You should see a version line from each (cosign's is the one starting `GitVersion:`, under a large banner). If one says "command not found", install that one again.

### 2. Fork CabinetOS

1. Open github.com/MMagTech/cabinetos and press **Fork**.
2. Leave the name as `cabinetos`, and press **Create fork**.

You should see github.com/YOURNAME/cabinetos. If you gave it another name, rename it (Settings, General, Repository name): the build names your image after it, and setup stops on any other name.

### 3. Your copy, on your computer

1. Sign in: `gh auth login`, choose GitHub.com, HTTPS, and log in with a web browser. Then `gh auth setup-git`, so git uses that sign-in.
2. Tell git your name and email, which every commit carries: `git config --global user.name "YOURNAME"` and `git config --global user.email "YOURNAME@users.noreply.github.com"` (GitHub's private address for you; your settings, Emails, shows the exact one).
3. Copy your fork: `gh repo clone YOURNAME/cabinetos && cd cabinetos`

You should see a folder `cabinetos` with `Containerfile` and `fork-kit` in it (`ls`). Every later step is typed in this folder.

### 4. Your fork's settings

On github.com/YOURNAME/cabinetos (the fork's own tabs along the top, not your account's settings):

1. **Actions**: open the Actions tab. If it says workflows are not run on this fork, press **I understand my workflows, go ahead and enable them**.
2. **Settings, Actions, General, Workflow permissions**: choose **Read and write permissions**, and Save. Without it the build cannot publish your image, and stops with "403 (Forbidden)".
3. **Settings, General, Features**: tick **Issues**. Your consoles' diagnostic reports send people here.

### 5. Your signing key

Every image your GitHub publishes is signed with a key of yours, and your consoles take an update only when its signature matches. The key has two halves: `cosign.key`, the secret half, which only GitHub and you keep, and `cosign.pub`, the public half, which goes into your image.

1. Make it with cosign, in a folder of its own, never inside your fork: `mkdir -p ~/cabinetos-keys`, then `(cd ~/cabinetos-keys && COSIGN_PASSWORD="" cosign generate-key-pair)`. The password is empty because the build gives cosign none. A key made another way, such as with openssl, is one the build's cosign cannot read.
2. Give the secret half to your fork: `gh secret set SIGNING_SECRET < ~/cabinetos-keys/cosign.key`

You should see "Private key written to cosign.key" and "Public key written to cosign.pub", and `gh secret list` names `SIGNING_SECRET`. Never commit `cosign.key`, paste it anywhere or show it to anyone, an AI tool included. Keep a copy of the folder somewhere safe, such as a password manager: a lost key means every console has to be switched by hand to a new one.

### 6. Run setup

`fork-kit/setup.sh`

It asks three things:

1. **Which Bazzite to start from.** It lists Bazzite's own images at the version CabinetOS starts from today, and marks the one CabinetOS uses. Bazzite's site, bazzite.gg, says what each is for. Type its number.
2. **Your account**, read from your fork. Nothing to type when it is right.
3. **Your cosign.pub**: type `~/cabinetos-keys/cosign.pub`.

You should see "Set up for" your Bazzite, your image `ghcr.io/yourname/cabinetos` and a list of the files it changed. Run it again: it says "Nothing to change". If it stops instead, it says why; "is not as setup expects" is a fault in the kit ("When the kit itself is wrong").

What it changed: the base the image starts from, your image's address in the places a console reads it for updates, your key in place of CabinetOS's, and the links a console and its diagnostic report carry, so they point at you. Your answers are in `my-version.env` in the `fork-kit` folder, which CabinetOS itself never has.

### 7. Send it to GitHub

`git add -A && git commit -m "Set up my version with fork-kit" && git push origin HEAD:testing`

You should see the push end with `-> testing`. Your `testing` branch is your test channel: everything goes there first, and a console that follows it tries it before any other console does.

### 8. The first build

`gh run watch` and choose the run named **Build** on `testing`.

You should see it end in a tick. The first one builds every emulator from source and can take most of an hour; later builds take about 15 to 30 minutes. If it ends in a cross, `gh run view --log-failed` shows the error:

- "403 (Forbidden)": step 4.2, then run it again: `gh run rerun RUN --failed`, with the run's number from `gh run list`.
- "SIGNING_SECRET" or a signature that does not match: step 5 again, then step 6 with `--key` on the new `cosign.pub`, and push.
- Anything else is a fault in your version or in CabinetOS. Run `fork-kit/check.sh` first: a fork with only setup's changes builds as CabinetOS does.

### 9. Make your image public

Consoles read your image without signing in, so it must be public. The package appears once the first build has pushed. On github.com/YOURNAME, open **Packages**, then **cabinetos**, **Package settings**, **Change visibility**, **Public**.

If a later build stops at "Push to GHCR" with "403 (Forbidden)", the package is not linked to your fork: on the same page, **Manage Actions access**, add `cabinetos` with the **Write** role.

### 10. Make it your main

Your `main` is what every console that follows you gets, and what `keep-up.sh` reads your answers from. Once the first build is good, and, if you can, tried on a console ("A console on your image"):

`git fetch origin && git push origin origin/testing:main`

You should see the push end with `-> main`. Your GitHub then publishes the same image as `latest`, without building it again (`gh run watch` shows a short run). Use `origin/testing` as written: your folder has no `testing` branch of its own.

### 11. Check it

`fork-kit/check.sh`

You should see "Verdict: stays CabinetOS, with only setup's changes", and under "Set up right?" every line "ok". Each "not yet" names the step that fixes it; "not checked" is a question GitHub did not answer, worth asking again later. A verdict that names changes of its own you did not make means your folder holds commits that are not CabinetOS's: `git log origin/main..HEAD` lists them.

## A console on your image

### Developer access and SSH

On the console: Settings, **About**, press **Version** seven times, each within two seconds of the last, and **Developer access** appears. Turn it on (it asks for the console's PIN). The TV shows the console's address and password.

On your computer: `ssh -p 2222 cabinet@ADDRESS`, with that address, and type the password from the TV. You are now in a shell on the console; `sudo` asks for the same password. `exit` leaves it.

### Which image a console runs

`sudo bootc status --json | jq -r .status.booted.image.image.image`

You should see one line naming it: `ghcr.io/mmagtech/cabinetos:latest` is CabinetOS's, `ghcr.io/yourname/cabinetos:testing` is your test channel. (Plain `sudo bootc status` says the same and more.)

### Switching a console to your image

Read, not yet tried end to end: no console has run a version made with this kit yet. A console on CabinetOS's image checks updates against CabinetOS's key only, so it takes two switches:

1. Once, without the check: `sudo bootc switch ghcr.io/yourname/cabinetos:testing`, then `sudo systemctl reboot`. It downloads your image and starts it.
2. With the check, now that the console carries your key: `sudo bootc switch --enforce-container-sigpolicy ghcr.io/yourname/cabinetos:testing`, then `sudo systemctl reboot`.

The command in "Which image a console runs" should name your image. From then on the console takes your testing builds from Settings, System update. A console that should only get what you have tried follows `:latest` in place of `:testing`.

### Going back

- To the image it ran before its last switch or update: `sudo bootc rollback && sudo systemctl reboot`.
- To CabinetOS itself, the same two switches with CabinetOS's image: `sudo bootc switch ghcr.io/mmagtech/cabinetos:latest`, reboot, then `sudo bootc switch --enforce-container-sigpolicy ghcr.io/mmagtech/cabinetos:latest`, reboot.

## The diagnostic report and logs

**The report**: on the console, Settings, System, **Diagnostic report**, and scan the QR code with a phone on the same network to save the file. It replaces private details before it is written, and its first lines say where to attach it: your fork's issues, after setup. Its Summary's Image line names the image the console ran.

**The logs**, over SSH: `sudo journalctl -o cat --since "-40 min" | grep -aE "\[launch\]|\[core\]|\[frontend\]"` for the last 40 minutes, or `sudo journalctl -b -1 -o cat` for the start before this one.

## Taking an update

When CabinetOS has a new version, `fork-kit/check.sh` says how many commits behind you are. To catch up:

1. `fork-kit/keep-up.sh`. It takes CabinetOS's newest main into your version, keeps your own changes, puts setup's lines back, and pushes the result to your `testing`.
2. Your GitHub builds it (step 8).
3. Try it on a console that follows `:testing`.
4. When it is good: `git fetch origin && git push origin origin/testing:main`. Your main then publishes the same image as `latest`, without building it again, and every console that follows you is offered it.

To look at the result before it goes anywhere, `fork-kit/keep-up.sh --no-push` leaves it on a branch of your folder, `fork-kit-keep-up`, and pushes nothing. A keep-up you do not want is undone by not taking step 4: your main and its consoles stay where they were, and the next keep-up starts again from them.

Nothing runs keep-up for you, on purpose: GitHub's own job token may not push a change to a workflow file, and CabinetOS's changes often include one. Do not use GitHub's **Sync fork** button either: it would bring CabinetOS's lines back over setup's.

### When keep-up stops

It stops, and changes nothing, when you and CabinetOS both changed the same file. It names the files. To merge them yourself:

1. Commit or put aside anything you are working on (`git status` shows nothing), then `git fetch origin && git checkout -B update origin/testing` (or `origin/main` if you have no testing yet).
2. `git fetch https://github.com/MMagTech/cabinetos.git main && git merge FETCH_HEAD`
3. git lists each file it could not merge ("CONFLICT ... Merge conflict in FILE"). In each, the two versions sit between lines `<<<<<<<`, `=======` and `>>>>>>>`: yours above the middle line, CabinetOS's below. Edit it to what you want, delete those three marker lines, then `git add FILE`.
4. `git commit`, then `fork-kit/setup.sh` (it takes your saved answers and asks nothing), and if setup changed anything, `git commit -am "fork-kit: setup's lines again"`.
5. `git push origin update:testing`.

## Is it CabinetOS's bug?

When someone reports a fault on your version:

1. `fork-kit/check.sh`. If it says your version runs CabinetOS's own code and is up to date, the fault is likely CabinetOS's.
2. Try it on CabinetOS's own image ("Going back"). If it happens there, report it to CabinetOS with its form and a report made on CabinetOS's image.
3. If it happens only on your version, it is yours.

## An installer of your own

A console can be installed with CabinetOS's own installer and then switched to your image. To make an installer of your own instead:

1. On your fork's Actions tab, choose **Build disk images** on the left, press **Run workflow**, and give the tag `latest` and the type `anaconda-iso`. A new console installed from it follows your image from its first start.
2. The file is an artifact of that run, kept 90 days: `gh run download` fetches it.
3. To offer it as a download, put it on storage of your own. One option the workflow already supports is Cloudflare R2: a bucket named `cabinetos`, and your fork's secrets `R2_ACCESS_KEY_ID`, `R2_SECRET_ACCESS_KEY` and `R2_ACCOUNT_ID`; then run the workflow again with that run's number as `iso_run`.

## Trying new hardware

[results.md](results.md) is a sheet of what to try on a machine CabinetOS was not built for, and where to write what happened. What your hardware needs is yours to find and keep in your own fork.

## When the kit itself is wrong

When a step in this guide is wrong or unclear, or a script fails on a fork with only setup's changes, use the form [A problem with the fork kit](https://github.com/MMagTech/cabinetos/issues/new?template=fork-kit.yml) on CabinetOS's issues. It is for the guide and the three scripts only; a fault on your version goes to your own issues.
