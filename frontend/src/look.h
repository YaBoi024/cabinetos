// What the menus are drawn in: the signed-in person's colour, and whether the
// console is dark. #75 and #129, built together on 2026-09-27.
//
// COLOUR IS PERSONAL, APPEARANCE IS THE ROOM. MMagTech chose colour per
// account on 2026-09-24 (the console changes colour when somebody else signs
// in, which also says who is playing), and dark mode belongs to the console,
// because it is about the lights being off, not about who is holding the pad.
//
// EIGHT HAND-PICKED COLOURS, NOT A PICKER, in order round the colour wheel:
// purple (the brand), blue, teal, green, amber, red, wine and graphite. The
// first five were purple, blue, teal, wine and graphite; MMagTech asked for a
// few more the same evening, and the three added fill the wheel's gaps rather
// than sitting beside one already there. Red is a deep crimson, kept dark so
// it does not read as an error screen.
//
// THEN FIVE BRIGHT ONES, for children: MMagTech, the same evening, *"the
// colors just seem to lack some fun ones like ones my kids might like"*.
// Pink, Sky, Lime, Orange, and Sunset, the one with three hues down the
// screen. Brighter only at the top, where the bar's white text sits, so
// Lime and Orange are kept deeper than a crayon; the middle and bottom stay
// dark for the covers and the words.
//
// SUNSET WAS THE FUN ONE (*"oh the gradient is fun"*), so three more with a
// hue for each stop: Ocean, Aurora and Fire. All sixteen kept: MMagTech
// offered a cut and declined, *"its not that bad to scroll through them"*.
//
// DARK IS ONE RULE OVER ANY COLOUR, not a second hand-tuned set: the
// background goes toward black, the game-art glow and the covers at rest sit
// further back, and text and the focused cover stay as they are. Each look is
// judged once, not once per appearance. Menus only: a game's picture is the game's.
//
// AND EVERY WHITE SURFACE GOES DOWN WITH IT, by one number (`sheen`). Before,
// dark turned down only the background, so the rows, pills, panels and tiles
// drawn on it kept their light-mode brightness. MMagTech, 2026-12-04, in Dark
// with Pink: *"it's dark mode... I don't feel like it's truly representing
// dark"*, and not only in Settings: *"even the library, the platform views"*.
// One exception: the boxes of a panel's buttons and rows (panels.h, menuButton).
//
// NOT HERE: the startup screen and first run stay purple. Before anybody has
// signed in there is nobody's colour to use, and the startup screen is the
// brand.

#pragma once

#include <string>

#include "ui.h"

namespace look {

enum class Colour {
    Purple = 0, Blue, Teal, Green, Amber, Red, Wine, Graphite,
    Pink, Sky, Lime, Orange, Sunset, Ocean, Aurora, Fire
};
constexpr int kColourCount = 16;
const char* colourName(Colour c);                 // "Purple", for the screen
const char* colourWord(Colour c);                 // "purple", for the file
Colour colourFromWord(const std::string& word);   // anything unknown is Purple

enum class Appearance { Standard = 0, Dark, Scheduled };
constexpr int kAppearanceCount = 3;
const char* appearanceName(Appearance a);
const char* appearanceWord(Appearance a);
Appearance appearanceFromWord(const std::string& word);

// Whether Scheduled is dark at `hour` (0-23, local time), dark from `from`
// until `until`. A span that crosses midnight is the normal case.
bool scheduledDark(int hour, int from, int until);

// "8 PM", for the From and Until rows.
std::string hourName(int hour);

// What to draw in. A change fades over a second and a half unless `instant`,
// which is for startup, or over `seconds`, which is for Who's playing?, where it
// follows the highlight (whosplaying.h).
constexpr float kChangeSeconds = 1.5f;
void setColour(Colour c, bool instant = false, float seconds = kChangeSeconds);
void setDark(bool dark, bool instant = false);
Colour colour();
void tick(float dt);

// The menus' background and panel colour, as they are this frame.
ui::Gradient backdrop();
ui::Color surface();

// 0 standard to 1 dark, eased, for the things dark turns down.
float darkness();
float artFill(float standard);    // the game-art glow behind a browsing screen
float artScrim(float standard);   // the black laid over that glow
float restDim(float standard);    // the black over a cover nobody is on

// A WHITE SURFACE, as dark has it: the opacity to draw glass tints, row and
// pill grounds, panel rims and edge lights at. One rule for every one of them
// on every screen, so dark is dark everywhere and nobody tunes a box by hand.
// Focus, selection and rest all go down together, so their order stays; the
// focus rim, text, covers and anything a person reads or aims at (a button's
// disc, a tick, a QR code, the light-gun screens) keep their strength.
float sheen(float standard);

}  // namespace look
