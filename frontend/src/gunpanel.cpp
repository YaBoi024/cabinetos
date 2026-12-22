// The Light guns panel (#575 rules 2 and 11): opened by Settings,
// Controllers' Light guns row, as Wii Remotes opens its own (wiipanel.cpp).
// Each gun plugged in with its player and the swap, Recoil and
// Calibrate, and the panel kept in step with the guns.

#include "app.h"

#include <algorithm>

#include "lightgun.h"

// THE ROWS: "Light gun" and the player whose gun it is, gun 1 first, with
// the dot on the gun last pressed, which is how two guns are told apart. A
// gun is never a pad's seat (rule 3), so its player is the gun's own number.
// Then the two settings, which mean nothing without a gun: Recoil, off to
// start (docs/decisions/2026-11-02-sinden-software-in-the-image.md), and
// Calibrate (guncalibration.cpp) last, so the rows showing a value on the
// right stand together and the one that opens a screen ends the list
// (MMagTech on the TV, 2026-11-28).
// A GUN THAT DROPS OFF USB for a moment keeps its row (lightgun::seated), so
// nothing in the panel moves under the player.
void App::gunsPanelRows(std::vector<std::string>* names, std::vector<std::string>* values) {
    gunsShown.clear();
    gunsPanelGuns = lightgun::seated();
    for (int n = 0; n < lightgun::kMaxGuns; ++n) {
        if (!(gunsPanelGuns & (1u << n))) continue;
        gunsShown.push_back(n);
        names->push_back("Light gun");
        values->push_back(std::string(lightgun::padId(n) == settingsLastPad ? "\xE2\x80\xA2 " : "") +
                          "Player " + std::to_string(n + 1));
    }
    names->push_back("Recoil");
    values->push_back(lightgun::recoil() ? "On" : "Off");
    names->push_back("Calibrate");
    values->push_back("");
    gunsPanelHand = settingsLastPad;
}

// A GUN'S ROW PRESSED: "Make player N" swaps gun 1 and gun 2 (#575 rule
// 11), offered while both are in. A gun alone has nothing to press, as a
// lone wired pad has not. After a swap, back to the panel on the same gun,
// which is now on the other number's row.
void App::pressGunRow(int row) {
    const int n = gunsShown[static_cast<size_t>(row)];
    if (gunsShown.size() < 2) {
        sound::play(sound::Cue::Edge);
        return;
    }
    const int other = 1 - n;
    sound::play(sound::Cue::Activate);
    askChoice("Light gun", "Player " + std::to_string(n + 1),
              {"Make player " + std::to_string(other + 1), "Cancel"}, 0, [&, row, other](int k) {
        if (k != 0 || !lightgun::swap()) {
            openGunsPanelAt(row);
            return;
        }
        if (lightgun::isGun(settingsLastPad))
            settingsLastPad = lightgun::padId(settingsLastPad == lightgun::padId(0) ? 1 : 0);
        int at = 0;
        const unsigned guns = lightgun::seated();
        for (int m = 0; m < other; ++m) at += (guns >> m) & 1u;
        openGunsPanelAt(at);
    });
    choiceBack = [&, row]() { openGunsPanelAt(row); };
}

void App::openGunsPanelAt(int focus) {
    if (lightgun::seated() == 0) return;   // its row has gone with the last gun
    std::vector<std::string> names, values;
    gunsPanelRows(&names, &values);
    const int recoilAt = static_cast<int>(gunsShown.size());
    const int calibrationAt = recoilAt + 1;
    askChoice("Light guns", "", names, std::clamp(focus, 0, calibrationAt), [&](int i) {
        const int guns = static_cast<int>(gunsShown.size());
        if (i >= 0 && i < guns) {
            pressGunRow(i);
        } else if (i == guns + 1) {
            // Over this panel, which is still here when the screen closes.
            openGunCalibration(-1);
        } else if (i == guns) {
            // Flipped in place, as Wii Remotes' Sensor bar is; each gun's
            // copy of Sinden's software runs again to load it
            // (lightgun::setRecoil).
            lightgun::setRecoil(!lightgun::recoil());
            sound::play(sound::Cue::Move);
            std::vector<std::string> same, now;
            gunsPanelRows(&same, &now);
            choiceScreen.setValues(now);
        }
    });
    choiceScreen.setValues(values);
    choiceScreen.setStaysOpen(true);
}

// THE LIGHT GUNS PANEL FOLLOWS THE GUNS while it is open: one plugged in or
// out, a swap, and the dot on the gun last pressed; a drop's three seconds
// change nothing (lightgun::seated). Focus stays on the gun it was on, or the
// setting, since both gun rows read "Light gun". With no gun left it closes,
// as its row in Settings goes.
void App::followGunsPanel() {
    if (!choiceScreen.isOpen() || choiceScreen.title() != "Light guns" ||
        here() != Screen::Settings)
        return;
    const unsigned plugged = lightgun::seated();
    if (plugged == gunsPanelGuns && settingsLastPad == gunsPanelHand) return;
    if (plugged == 0) {
        choiceScreen.close();
        return;
    }
    const int was = choiceScreen.chosen();
    const std::vector<int> before = gunsShown;
    std::vector<std::string> names, values;
    gunsPanelRows(&names, &values);
    int at = was - static_cast<int>(before.size()) + static_cast<int>(gunsShown.size());
    if (was >= 0 && was < static_cast<int>(before.size())) {
        at = 0;
        for (size_t j = 0; j < gunsShown.size(); ++j)
            if (gunsShown[j] == before[static_cast<size_t>(was)]) at = static_cast<int>(j);
    }
    choiceScreen.replace(names, values, "", std::max(at, 0));
}
