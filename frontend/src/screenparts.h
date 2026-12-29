// The parts more than one screen draws: the press prompt, and the caption,
// focus, kept-mark, tick, cover and focused-game-line helpers the screens' files and
// Home (home.cpp) share. Moved out of main.cpp and screens.cpp in the
// restructure (#398).
// choice.cpp keeps its own near-copy of the prompt (another button letter, no
// fade), as it was.

#pragma once

#include <string>
#include <vector>

#include "image.h"
#include "screens.h"

void drawPressPrompt(ui::Renderer& r, ui::TextRenderer& text, float sc, const char* before,
                     const char* after, float base, float alpha, const char* button = "A");

namespace screens {

float pillWidth(ui::TextRenderer& text, const std::string& label, float sc);
float pillHeight(ui::TextRenderer& text, float sc);
void drawPill(Ctx& c, const std::string& label, float x, float y, bool selected, float f);

// Defined in screenparts.cpp, each with what it does and why.
std::vector<std::string> wrapTwoLines(ui::TextRenderer& text, const std::string& s,
                                      ui::TextStyle style, float sc, float width);
// A PERSON: their picture on a round ground, or the first letter of their name
// where there is none or it is not in yet, or Guest's (guest::kPicture).
// `ground` is the disc behind a picture or a letter and `ink` the letter, both
// as they are to be drawn; `alpha` fades a picture, Guest's too.
void drawFace(ui::Renderer& r, ui::TextRenderer& text, ui::ImageCache& images, float sc,
              const std::string& name, const std::string& avatar, float x, float y, float d,
              ui::TextStyle letter, ui::Color ground, ui::Color ink, float alpha);
void applyArtworkFocus(ui::Rect& rect, float f, bool rim);
void drawKeptMark(Ctx& c, const design::Card& card, float x, float y, float w, float radius,
                  float f);
void drawTick(Ctx& c, float x, float cy, float size, bool on, float a);
// `zoom` is how much bigger than at rest the caller drew it (focus and press),
// so a made-up cover's name grows with it rather than being laid out again.
void drawCover(Ctx& c, const design::Card& card, float x, float y, float w, float h,
               float radius, float f, float zoom, bool rim, bool large = false);
// A card's cover asked for before it is on the screen, where a scroll is
// heading (ui::Want::Ahead): loaded after what is shown, dropped if the
// scroll turns back.
void wantCover(Ctx& c, const design::Card& card);

// MEASURED ONLY WITH --cover-meter: what the covers on the screen did since
// the last take: a cover that came in while its tile was on the screen, the
// longest any tile was blank first, and of the tiles drawn each frame how
// many were blank.
struct CoverMeter {
    int arrived = 0;
    float longestBlank = 0.0f;
    int tileFrames = 0, blankFrames = 0;
};
void setCoverMeter(bool on);
CoverMeter takeCoverMeter();
// A COVER THAT RomM CHANGED with the console on keeps its old picture until the
// new one is in (#730): `was`, when it is still in hand. The picture to draw
// under one not fully in yet, or nothing; which of the two to light the room
// with; and that for a card, by its large cover.
const ui::Image* coverUnder(ui::ImageCache& images, const ui::Image& now, const std::string& was);
std::string coverInHand(ui::ImageCache& images, const std::string& cover, const std::string& was);
std::string roomCover(ui::ImageCache& images, const design::Card& card);
void drawFocusedLine(ui::Renderer& r, ui::TextRenderer& text, float sc, const design::Card& card,
                     bool tags, LineNames names, ControllersOn on, float x, float baseline,
                     float room, float nameAlpha);

}  // namespace screens
