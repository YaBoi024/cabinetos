// The light guns' calibration screen (#575 rules 12 and 13): over everything,
// a game paused under it, opened by the Light guns panel's Calibrate row or by
// a gun's D-pad held left three seconds in a light-gun game, never in the
// menus, where the D-pad only moves through them (lightgun::calibrateHere).
// Sinden's software runs while it is open (gunaim.h): opened from Settings,
// its copies start as it opens, so the guns aim about three seconds later;
// in a light-gun game it runs already, and calibrates on the same hold that
// opens the screen.
// docs/decisions/2026-11-28-light-gun-calibration-screen.md.
//
// THE BORDER around a black screen, a target at its middle, and a crosshair
// for each gun plugged in that Sinden's software aims, in that gun's own
// colour, where the gun points. This is the console's own setup screen, so it shows
// crosshairs, which games never do (#575: the gun aims for real); and it says
// how to re-aim a gun, which nothing else on the console does (rule 13: in a
// game the hold works with nothing on screen about it).
//
// TWO STEPS, IN ORDER, NEVER BOTH AT ONCE, each named ("Step 1 of 2"):
//
//   1. "Setting the camera for this room": "Keep aiming at the target." The
//      camera of a gun aimed at the screen for a second, or whose trigger is
//      pulled while its camera cannot see the screen, or that has not seen the
//      screen for three seconds, as if its trigger were pulled, is swept
//      (guncamera.h, stepOne). The target's outer ring fills in the
//      gun's colour as it goes (the inner ring for a second gun at once), the
//      crosshair kept, a little dimmed, where it was last seen while the
//      exposures that cannot see the border lose the aim. Then the target's
//      middle becomes a check, "Camera set for this room", and step 2. When no
//      gun's camera saw the border, "Couldn't see the screen", or could be set
//      at all, "Couldn't set the camera", and "Pull the trigger to try again".
//   2. "Check your aim": "Look down your sights at the target. If the
//      crosshair isn't on it, hold the D-pad left for 3 seconds." A gun's
//      D-pad held left fills the target's ring in its colour, counting the
//      three seconds. Once Sinden's software holds that gun's aim at the
//      middle (lightgun::parked, its calibration), "Line up your sights on the
//      target and pull the trigger."; when it lets go, which is Sinden setting
//      it (its pump would have left the screen), "Aim set" with the check for
//      a second. "Pull the trigger to finish" throughout, but while Sinden
//      holds an aim, when the trigger is Sinden's.
//
// A HOLD OPENS IT AT STEP 2, Sinden already calibrating, and no step 1 follows:
// in a light-gun game the camera is kept and followed already (guncamera.h),
// and the player came to re-aim. From Settings, at step 1, Sinden calibrating
// during step 1 (the D-pad held there) moves it to step 2's words at once,
// since the camera cannot be judged meanwhile, and step 1 follows the set.
//
// THE FINISH: the target's middle becomes the check for half a second, then
// the screen closes with the pause menu's own fade (design::kOverlayFade),
// into a game too. Every close fades the same way. The pump or B leaves at any
// time, but while Sinden holds a gun's aim only that gun can leave, or Sinden
// would set its calibration at the gun's next shot wherever it pointed.
//
// EITHER ANSWER WORKS on whether Sinden's software sees the D-pad held left
// while the console holds the gun's input devices: the console opens the
// screen from the hold it reads itself. The log says which, within a second
// and a half of the hold: "held at the middle by Sinden" or "not held at the
// middle".
//
// NOTHING MOVES BETWEEN STATES: the step, its name, two lines of words and the
// last line each have a place of their own, filled or left empty.

#include "app.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "guncamera.h"
#include "lightgun.h"
#include "panels.h"
#include "screenparts.h"
#include "sound.h"

using namespace design;   // NOLINT: the design system's names (design.h, motion.h, card.h)

namespace {

static_assert(lightgun::kMaxGuns == 2, "App::GunCalibration holds two guns");

// The shot that sets Sinden's calibration can come in the same report as the
// aim it lets go of: a shot this soon after the aim left the middle is still
// Sinden's.
constexpr int64_t kShotLetGoMs = 500;
// How long after the hold the log waits for Sinden's software to hold the
// aim at the middle before it says Sinden is not calibrating: its own three
// seconds start from the same press as the console's.
constexpr int64_t kSindenHoldsMs = 1500;
// How long a step's check shows ("Camera set for this room", "Aim set"), and
// the finish's.
constexpr int64_t kCheckMs = 1000;
constexpr int64_t kFinishMs = 500;

// Each gun's own colour: gun 1 the console's cyan, gun 2 its amber.
const ui::Color kGunColour[2] = {ui::palette::kScreenCyan, ui::palette::kMarqueeAmber};

// The target's two rings, across, and the width of their line.
constexpr float kOuter = 220.0f, kInner = 120.0f, kRingLine = 6.0f;
constexpr float kPi = 3.14159265f;

// Where each line of words sits: below the target, each in its own place.
constexpr float kStepBase = 714.0f, kTitleBase = 768.0f, kLine1Base = 826.0f,
                kLine2Base = 868.0f, kPromptBase = 962.0f;

// A RING `d` ACROSS FILLED A SHARE `f`, clockwise from the top, over the
// target's own ring of that size: dots stamped along the middle of its line,
// a little wider than it, as Downloads' tick stamps its check (the renderer
// draws no arcs).
void fillRing(ui::Renderer& r, float cx, float cy, float d, float f, ui::Color c) {
    const float radius = d * 0.5f - kRingLine * 0.5f;
    const float dot = kRingLine + 3.0f;
    const float len = 2.0f * kPi * radius * std::clamp(f, 0.0f, 1.0f);
    const int n = static_cast<int>(len / 1.5f);
    for (int i = 0; i <= n; ++i) {
        const float a = -kPi * 0.5f + (n ? len / radius * i / n : 0.0f);
        const float x = cx + radius * std::cos(a), y = cy + radius * std::sin(a);
        r.draw(ui::Rect{x - dot * 0.5f, y - dot * 0.5f, dot, dot, dot * 0.5f, c});
    }
}

}  // namespace

void App::openGunCalibration(int gun) {
    using Camera = GunCalibration::Camera;
    const int64_t t = lightgun::clockMs();
    const bool was = gunCal.open();
    if (!was) {
        for (GunCalibration::Gun& g : gunCal.guns) g = GunCalibration::Gun{Camera::Waiting, t};
        gunCal.view = {};
        gunCal.isOpen = true;
        gunCal.byHold = gun >= 0;
        gunCal.step = gunCal.byHold ? 2 : 1;
        gunCal.cameraDone = false;
        gunCal.cameraSetAt = -1;
        gunCal.sindenHeld = false;
        gunCal.aimSetUntil = -1;
        gunCal.cameraAfterAim = false;
        gunCal.finishUntil = -1;
        gunCal.gunInUse = gun >= 0 || lastPressFromGun;
        // A direction held in the pause menu as the D-pad was held left stops
        // repeating behind the screen; every press is the screen's now.
        letGoOfHeld();
        // The pause menu's own fade, in and out.
        gunCal.shown.smooth = true;
        gunCal.shown.retarget(1.0f, kOverlayFade);
        sound::play(sound::Cue::Activate);
    }
    // A HOLD, for the log; what Sinden does with it, the screen follows.
    if (gun >= 0 && gun < lightgun::kMaxGuns) {
        GunCalibration::Gun& g = gunCal.guns[gun];
        g.heldAt = t;
        g.sawHeld = g.saidHeld = false;
        gunCal.gunInUse = true;
    }
    std::fprintf(stderr, "[guncal] open%s%s%s, step %d\n", was ? " again" : "",
                 gun < 0 ? " from Settings" : (gun == 0 ? " by gun 1's hold" : " by gun 2's hold"),
                 playing || standalonePaused ? ", the game paused" : "", gunCal.step);
}

void App::closeGunCalibration(const char* why) {
    if (!gunCal.open()) return;
    for (int n = 0; n < lightgun::kMaxGuns; ++n)
        if (gunCal.guns[n].camera == GunCalibration::Camera::Setting) guncamera::cancel(n);
    std::fprintf(stderr, "[guncal] closed: %s\n", why);
    gunCal.isOpen = false;
    gunCal.finishUntil = -1;
    // It fades out over whatever is behind it, a game going again included,
    // as the pause menu does; what it shows stays as it was meanwhile.
    gunCal.shown.smooth = true;
    gunCal.shown.retarget(0.0f, kOverlayFade);
    gunCal.capture = false;
}

void App::followGunCalibration(float dt) {
    using Camera = GunCalibration::Camera;
    using View = GunCalibration::View;
    using Words = View::Words;
    gunCal.shown.tick(dt);
    if (!gunCal.open()) return;
    const int64_t t = lightgun::clockMs();
    if (gunCal.finishUntil >= 0) {
        if (t >= gunCal.finishUntil) closeGunCalibration("finished");
        return;
    }
    if (gunCal.capture) return;
    const unsigned plugged = lightgun::plugged();
    if (plugged == 0) {
        closeGunCalibration("no gun is plugged in");
        return;
    }
    View v;
    bool setting = false, set = false, unseen = false, notSet = false, held = false;
    for (int n = 0; n < lightgun::kMaxGuns; ++n) {
        GunCalibration::Gun& g = gunCal.guns[n];
        if (!(plugged & (1u << n))) {
            if (g.camera == Camera::Setting) guncamera::cancel(n);
            g = GunCalibration::Gun{Camera::Waiting, t};
            continue;
        }
        const bool parked = lightgun::parked(n);
        held = held || parked;
        // WHAT SINDEN'S SOFTWARE DID WITH THE HOLD, for the log.
        if (parked && !g.sawHeld) {
            g.sawHeld = g.saidHeld = true;
            std::fprintf(stderr, "[guncal] gun %d's aim is held at the middle by Sinden: it is "
                                 "calibrating\n",
                         n + 1);
        } else if (!parked && !g.saidHeld && g.heldAt >= 0 && t - g.heldAt >= kSindenHoldsMs) {
            g.saidHeld = true;
            std::fprintf(stderr, "[guncal] gun %d's aim not held at the middle %lld ms after the "
                                 "hold: Sinden is not calibrating\n",
                         n + 1, static_cast<long long>(kSindenHoldsMs));
        } else if (!parked && g.sawHeld) {
            g.sawHeld = false;
            std::fprintf(stderr, "[guncal] gun %d's aim moves again: Sinden set its "
                                 "calibration\n",
                         n + 1);
        }
        // STEP 1, THE CAMERA: not judged while Sinden holds an aim, since the
        // reading says nothing of it then; set for a gun aimed at the screen,
        // and for one that has not seen it for three seconds (stepOne).
        if (parked || gunCal.step != 1) {
            if (g.camera == Camera::Setting) {
                guncamera::cancel(n);
                g.camera = Camera::Waiting;
            }
            if (g.camera == Camera::Waiting) g.waitingSince = t;
        } else if (g.camera == Camera::Waiting) {
            const guncamera::StepOne start =
                guncamera::stepOne(t - g.waitingSince, lightgun::sight(n, t - guncamera::kAimedMs),
                                   lightgun::sight(n, t - guncamera::kUnseenMs));
            if (start == guncamera::StepOne::Aimed)
                std::fprintf(stderr, "[guncal] gun %d aimed at the screen: setting its camera\n",
                             n + 1);
            else if (start == guncamera::StepOne::Unseen)
                std::fprintf(stderr, "[guncal] gun %d has not seen the screen for %lld ms: "
                                     "setting its camera\n",
                             n + 1, static_cast<long long>(guncamera::kUnseenMs));
            if (start != guncamera::StepOne::Wait) {
                g.camera = Camera::Setting;
                guncamera::calibrate(n);
            }
        } else if (g.camera == Camera::Setting) {
            const guncamera::Progress p = guncamera::progress(n);
            if (p.done) {
                g.camera = p.noCamera        ? Camera::NotSet
                           : p.exposure >= 0 ? Camera::Set
                                             : Camera::Unseen;
                std::fprintf(stderr, "[guncal] gun %d: %s\n", n + 1,
                             p.noCamera          ? "no camera to set"
                             : p.exposure >= 0   ? "camera set"
                                                 : "the border seen at no exposure");
            }
        }
        setting = setting || g.camera == Camera::Setting;
        set = set || g.camera == Camera::Set;
        unseen = unseen || g.camera == Camera::Unseen;
        notSet = notSet || g.camera == Camera::NotSet;
        // ITS CROSSHAIR: live, or while its camera is set, kept where the
        // gun was last seen on the screen, dimmed.
        const lightgun::Gun aim = lightgun::gun(n);
        if (aim.present && aim.seen) {
            g.last[0] = aim.x;
            g.last[1] = aim.y;
            g.haveLast = true;
        }
        const bool keep = g.camera == Camera::Setting && g.haveLast;
        v.aimShown[n] = aim.present && (aim.seen || keep);
        v.aimDim[n] = g.camera == Camera::Setting;
        v.aim[n][0] = aim.seen ? aim.x : g.last[0];
        v.aim[n][1] = aim.seen ? aim.y : g.last[1];
    }

    // SINDEN CALIBRATING: step 2's "Line up your sights", whatever the step;
    // its letting go is "Aim set", then step 1 if its camera is still to set.
    if (held && !gunCal.sindenHeld && gunCal.step == 1) {
        gunCal.step = 2;
        gunCal.cameraAfterAim = !gunCal.cameraDone && !gunCal.byHold;
        std::fprintf(stderr, "[guncal] Sinden is calibrating: step 2\n");
    }
    if (!held && gunCal.sindenHeld) {
        gunCal.aimSetUntil = t + kCheckMs;
        std::fprintf(stderr, "[guncal] aim set\n");
    }
    gunCal.sindenHeld = held;
    if (gunCal.aimSetUntil >= 0 && t >= gunCal.aimSetUntil) {
        gunCal.aimSetUntil = -1;
        if (gunCal.cameraAfterAim) {
            gunCal.cameraAfterAim = false;
            gunCal.step = 1;
            gunCal.cameraSetAt = -1;
            std::fprintf(stderr, "[guncal] step 1, its camera still to set\n");
        }
    }

    if (held) {
        v.words = Words::LineUp;
    } else if (gunCal.aimSetUntil >= 0) {
        v.words = Words::AimSet;
        v.check = true;
    } else if (gunCal.step == 1) {
        const bool settled = !setting;
        if (settled && set) {
            // The camera set: the check, then step 2.
            if (gunCal.cameraSetAt < 0) gunCal.cameraSetAt = t;
            v.words = Words::CameraSet;
            v.check = true;
            if (t - gunCal.cameraSetAt >= kCheckMs) {
                gunCal.step = 2;
                gunCal.cameraDone = true;
                std::fprintf(stderr, "[guncal] step 2\n");
            }
        } else {
            gunCal.cameraSetAt = -1;
            v.words = settled && unseen   ? Words::CameraUnseen
                      : settled && notSet ? Words::CameraNotSet
                                          : Words::Camera;
            if (v.words != Words::Camera) v.prompt = View::Prompt::TryAgain;
            for (int n = 0; n < lightgun::kMaxGuns; ++n)
                if (gunCal.guns[n].camera == Camera::Setting)
                    v.fill[n] = guncamera::progress(n).along;
        }
    }
    if (gunCal.step == 2 && !held && gunCal.aimSetUntil < 0) {
        // CHECK YOUR AIM: a D-pad held left counts up to the three seconds.
        v.words = Words::Aim;
        v.prompt = View::Prompt::Finish;
        for (int n = 0; n < lightgun::kMaxGuns; ++n) {
            const int64_t heldFor = (plugged & (1u << n)) ? lightgun::leftHeldMs(n) : 0;
            if (heldFor > 0)
                v.fill[n] = std::min(1.0f, static_cast<float>(heldFor) /
                                               static_cast<float>(lightgun::kCalibrateHoldMs));
        }
    }
    gunCal.view = v;
}

bool App::gunCalibrationTakes(const SDL_Event& e) {
    using Camera = GunCalibration::Camera;
    using View = GunCalibration::View;
    if (!gunCal.open()) return false;
    bool a = false, b = false;
    int from = -1;   // the gun that pressed, -1 for a pad or the keyboard
    switch (e.type) {
        case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
            from = lightgun::gunOf(e.gbutton.which);
            a = e.gbutton.button == SDL_GAMEPAD_BUTTON_SOUTH;
            b = e.gbutton.button == SDL_GAMEPAD_BUTTON_EAST;
            break;
        case SDL_EVENT_KEY_DOWN:
            if (e.key.key == SDLK_POWER || e.key.key == SDLK_SLEEP) return false;
            if (e.key.repeat) return true;
            a = e.key.key == SDLK_RETURN;
            b = e.key.key == SDLK_ESCAPE || e.key.key == SDLK_BACKSPACE;
            break;
        case SDL_EVENT_GAMEPAD_BUTTON_UP:
        case SDL_EVENT_KEY_UP:
        case SDL_EVENT_GAMEPAD_AXIS_MOTION:
            return true;
        default:
            return false;
    }
    // Finishing: nothing more to press.
    if ((!a && !b) || gunCal.finishUntil >= 0) return true;
    gunCal.gunInUse = from >= 0;
    // A GUN SINDEN'S SOFTWARE IS CALIBRATING ends only from that gun.
    int heldBy = -1;
    for (int g = 0; g < lightgun::kMaxGuns && heldBy < 0; ++g)
        if (lightgun::parked(g)) heldBy = g;
    if (b) {
        if (heldBy >= 0 && from != heldBy) return true;
        sound::play(sound::Cue::Back);
        closeGunCalibration(from >= 0 ? "the gun's pump" : "Back");
        return true;
    }
    if (from >= 0 && lightgun::parkedLately(from, kShotLetGoMs)) {
        std::fprintf(stderr, "[guncal] gun %d shot with its aim held by Sinden: Sinden's "
                             "calibration\n",
                     from + 1);
        return true;
    }
    if (heldBy >= 0 || gunCal.aimSetUntil >= 0) return true;
    if (gunCal.step == 1) {
        // A GUN SHOOTING AT A SCREEN ITS CAMERA CANNOT SEE is in use, and has
        // its camera set at once, as when "Pull the trigger to try again" asks.
        if (from >= 0) {
            GunCalibration::Gun& g = gunCal.guns[from];
            if ((g.camera == Camera::Waiting || g.camera == Camera::Unseen ||
                 g.camera == Camera::NotSet) &&
                !lightgun::gun(from).seen) {
                std::fprintf(stderr, "[guncal] gun %d shot with the screen unseen: setting its "
                                     "camera\n",
                             from + 1);
                sound::play(sound::Cue::Activate);
                g.camera = Camera::Setting;
                guncamera::calibrate(from);
                return true;
            }
        }
        if (gunCal.view.prompt == View::Prompt::TryAgain) {
            sound::play(sound::Cue::Activate);
            for (GunCalibration::Gun& g : gunCal.guns)
                if (g.camera == Camera::Unseen || g.camera == Camera::NotSet) {
                    g.camera = Camera::Waiting;
                    g.waitingSince = lightgun::clockMs();
                }
            std::fprintf(stderr, "[guncal] trying again\n");
        }
        return true;
    }
    if (gunCal.view.prompt == View::Prompt::Finish) {
        // THE FINISH, then the fade (followGunCalibration).
        sound::play(sound::Cue::Activate);
        gunCal.finishUntil = lightgun::clockMs() + kFinishMs;
        gunCal.view.check = true;
        gunCal.view.prompt = View::Prompt::None;
        gunCal.view.fill[0] = gunCal.view.fill[1] = -1.0f;
        std::fprintf(stderr, "[guncal] finishing\n");
    }
    return true;
}

void App::drawGunCalibration(float sc) {
    using View = GunCalibration::View;
    using Words = View::Words;
    // Drawn while it shows at all: it fades out after it closes.
    const float alpha = gunCal.shown.value();
    if (alpha <= 0.001f) return;
    const View& v = gunCal.view;
    const float w = ui::kCanvasWidth, h = ui::kCanvasHeight;
    // Black, so the border is the one bright frame the camera finds.
    renderer.draw(ui::Rect{0, 0, w, h, 0, ui::Color::black(alpha)});
    renderer.setContentAlpha(alpha);
    drawGunBorder(gunBorderEdge(static_cast<int>(std::lround(sc * h))));
    const float cx = w * 0.5f, cy = h * 0.5f;
    auto centred = [&](const char* s, ui::TextStyle st, float base, ui::Color c) {
        if (*s) text.draw(renderer, s, (w - text.measure(s, st, sc)) * 0.5f, base, st, c, sc);
    };

    // THE TARGET: two rings and a dot at the middle, grey enough that the
    // border stays the brightest thing the camera sees; or the outer ring
    // around a check, as bright as the rings.
    const ui::Color ring = ui::Color::white(0.7f);
    auto circle = [&](float d) {
        ui::Rect r{cx - d * 0.5f, cy - d * 0.5f, d, d, d * 0.5f, ui::Color::white(0)};
        r.border = kRingLine;
        r.borderColor = ring;
        renderer.draw(r);
    };
    circle(kOuter);
    if (v.check) {
        screens::Ctx ctx{renderer, text, images, sc, &cards};
        screens::drawTick(ctx, cx - kInner * 0.5f, cy, kInner, true, 0.75f);
    } else {
        circle(kInner);
        renderer.draw(ui::Rect{cx - 9.0f, cy - 9.0f, 18.0f, 18.0f, 9.0f, ring});
    }
    // EACH GUN'S RING, filling clockwise from the top in its colour: its
    // camera in step 1, its D-pad's hold in step 2. The outer ring for the
    // first gun filling, the inner for the second.
    {
        int ringAt = 0;
        for (int n = 0; n < lightgun::kMaxGuns; ++n) {
            if (v.fill[n] < 0.0f) continue;
            fillRing(renderer, cx, cy, ringAt++ == 0 ? kOuter : kInner, v.fill[n],
                     kGunColour[n]);
        }
    }

    // THE WORDS, each line in its own place.
    const bool first = v.words == Words::Camera || v.words == Words::CameraUnseen ||
                       v.words == Words::CameraNotSet || v.words == Words::CameraSet;
    const char* title = "";
    const char* line1 = "";
    const char* line2 = "";
    ui::Color line2Colour = ui::Color::white(0.72f);
    switch (v.words) {
        case Words::Camera:
            title = "Setting the camera for this room";
            line1 = "Keep aiming at the target.";
            break;
        case Words::CameraUnseen:
        case Words::CameraNotSet:
            title = "Setting the camera for this room";
            line1 = "Keep aiming at the target.";
            line2 = v.words == Words::CameraUnseen ? "Couldn't see the screen"
                                                   : "Couldn't set the camera";
            line2Colour = ui::Color::white(0.92f);
            break;
        case Words::CameraSet:
            title = "Camera set for this room";
            break;
        case Words::Aim:
            title = "Check your aim";
            line1 = "Look down your sights at the target.";
            line2 = "If the crosshair isn't on it, hold the D-pad left for 3 seconds.";
            break;
        case Words::LineUp:
            title = "Check your aim";
            line1 = "Line up your sights on the target and pull the trigger.";
            break;
        case Words::AimSet:
            title = "Aim set";
            break;
    }
    centred(first ? "Step 1 of 2" : "Step 2 of 2", ui::TextStyle::Callout, kStepBase,
            ui::Color::white(0.55f));
    centred(title, ui::TextStyle::Title3, kTitleBase, ui::Color::white(0.92f));
    centred(line1, ui::TextStyle::Callout, kLine1Base, ui::Color::white(0.72f));
    centred(line2, ui::TextStyle::Callout, kLine2Base, line2Colour);
    if (v.prompt != View::Prompt::None) {
        const bool finish = v.prompt == View::Prompt::Finish;
        if (gunCal.gunInUse)
            centred(finish ? "Pull the trigger to finish" : "Pull the trigger to try again",
                    ui::TextStyle::Title3, kPromptBase, ui::Color::white(0.92f));
        else
            drawPressPrompt(renderer, text, sc, "Press", finish ? "to finish" : "to try again",
                            kPromptBase, 1.0f);
    }

    // EACH GUN'S CROSSHAIR, over the rest, in its own colour and ringed in
    // black so it shows on the target and the border too; dimmed while its
    // camera is set.
    for (int n = 0; n < lightgun::kMaxGuns; ++n) {
        if (!v.aimShown[n]) continue;
        const float x = v.aim[n][0] * w, y = v.aim[n][1] * h;
        const float d = 60.0f, arm = 22.0f, thick = 5.0f;
        ui::Color col = kGunColour[n];
        col.a = v.aimDim[n] ? 0.75f : 1.0f;
        ui::Rect shade{x - d * 0.5f - 3.0f, y - d * 0.5f - 3.0f, d + 6.0f, d + 6.0f,
                       d * 0.5f + 3.0f, ui::Color::white(0)};
        shade.border = thick + 6.0f;
        shade.borderColor = ui::Color::black(0.8f);
        renderer.draw(shade);
        ui::Rect r{x - d * 0.5f, y - d * 0.5f, d, d, d * 0.5f, ui::Color::white(0)};
        r.border = thick;
        r.borderColor = col;
        renderer.draw(r);
        // A short arm out of the ring on each side, and a dot at its middle.
        renderer.draw(ui::Rect{x - d * 0.5f - arm, y - thick * 0.5f, arm, thick, 0, col});
        renderer.draw(ui::Rect{x + d * 0.5f, y - thick * 0.5f, arm, thick, 0, col});
        renderer.draw(ui::Rect{x - thick * 0.5f, y - d * 0.5f - arm, thick, arm, 0, col});
        renderer.draw(ui::Rect{x - thick * 0.5f, y + d * 0.5f, thick, arm, 0, col});
        renderer.draw(ui::Rect{x - 5.0f, y - 5.0f, 10.0f, 10.0f, 5.0f, col});
    }
    renderer.setContentAlpha(1.0f);
}
