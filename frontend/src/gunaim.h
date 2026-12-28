// Sinden's software runs only while it is needed (#575): while a gun's aim is
// wanted, and whenever what the console wants loaded into a gun changes,
// until it is loaded. The console starts each plugged-in gun's copy as a
// light-gun game loads or the calibration screen opens, and stops them as the
// game ends or the screen closes, each once it is through its start: a copy
// stopped while it talks to its gun leaves the gun answering no copy until
// it loses power (throughStart, gunaim.cpp); and a gun that comes (at the
// console's start, plugged in or back after a drop), and every gun when the
// Recoil switch changes, gets its copy until its camera streams, which then
// stops unless the aim is wanted by then. And it tells lightgun.h, gun by
// gun, whether Sinden's software aims the gun now.
//
// WHY: one copy costs about a fifth of one thread and 50 to 60 MB all the time
// it runs (measured on the reference console, 2026-11-28), and nothing but a
// light-gun game and the calibration screen uses the aim. But what Sinden's
// software loads into a gun as it starts, its buttons and its recoil among
// them, the gun keeps until its next copy starts or it loses power, and a
// gun that has lost power has none of it: turned off and on, the reference
// console found both guns and neither's buttons did anything in the menus
// until its copy had run for a few seconds; and the Recoil switch turned off
// in the menus left both guns kicking until the next light-gun game
// (2026-11-29). So a copy runs to load them, until its camera streams, the
// last step Sinden's software logs at its start, after it has talked to the
// gun (its recoil, its calibration, its firmware), and the first the console
// can see; or for 30 s at most, then let go and said in the log
// (kSettingsWithinMs, gunaim.cpp).
// docs/decisions/2026-11-28-sinden-runs-only-while-aimed.md.
//
// HOW: each copy is cabinetos-sinden@<the gun's serial port>.service
// (system_files/usr/lib/systemd/system/), started and stopped over D-Bus
// (unit.h); the polkit rule 70-cabinetos-sinden.rules lets the console's user
// do that and nothing more. The unit stops by itself when its gun's port goes
// (BindsTo=); a gun that comes back gets a fresh copy here, told from the one
// that left by its USB device number, which a replug changes. A copy running
// as the Recoil switch changes is stopped and started again once it has
// gone, since Sinden's software reads its settings only as it starts. Only
// gun 1 and gun 2 get one: a third gun is never read (lightgun.h), and gets
// its copy once it has a number. A gun with no serial port, as a self-test's
// or a capture's, is left alone, its aim taken as it reports.
//
// SINDEN'S SOFTWARE TAKES ABOUT THREE SECONDS TO START ITS CAMERA: 2.65 s from
// its start to its camera streaming on the reference console (2026-11-28).
// Until then, and whenever it stops streaming, what the gun reports is old,
// so lightgun.h is told the gun is not aimed; it is aimed from the moment its
// camera streams (guncamera::streams) while its aim is wanted, and never
// while it is not. A light-gun game asks for its copies as it loads
// (App::restoreBeforeLoad, launch.cpp), so part of the three seconds passes
// behind the curtain.
//
// ON A THREAD OF ITS OWN: a D-Bus call can wait on systemd. It looks four
// times a second, and at once when the aim's being wanted or the settings
// change; with every gun's settings loaded and no aim wanted, a look reads
// only each gun's USB device number.

#pragma once

namespace gunaim {

// Starts the thread, which first stops any copy a console before this one
// left running (one stopped in a light-gun game), then starts each gun's copy
// to load its settings. Idempotent.
void start();

// NO COPY RUNS, whatever is wanted, while a Kinect needs the guns' room on the
// USB bus (kinect.h, #890): none is started, for a gun that comes or a setting
// that changes either, and one running stops once it is through its start.
// A gun left without its settings gets its copy as the hold ends.
void setHeld(bool held);
// Held, and every copy gone.
bool quiet();

// Whether a gun's aim is wanted now: a light-gun game plays, paused or not,
// or the calibration screen is open. Told once a frame
// (App::followGunsInGame), and as a light-gun game loads.
void setWanted(bool wanted);

// WHAT THE CONSOLE LOADS INTO EACH GUN CHANGED: the Recoil switch, told by
// lightgun::setRecoil once it is written down, the one setting of the
// console's that Sinden's launcher writes into Sinden's settings. Each gun's
// copy runs again to load it.
void settingsChanged();

// Run by --light-gun-test: the rule above with made-up guns, units and
// cameras, no thread and no machine.
int test();

}  // namespace gunaim
