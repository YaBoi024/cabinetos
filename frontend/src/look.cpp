#include "look.h"

#include <algorithm>
#include <ctime>
#include <string>

#include "app.h"
#include "guest.h"
#include "prefs.h"

namespace look {

namespace {

struct Swatch {
    const char* name;
    const char* word;
    ui::Gradient backdrop;
    ui::Color surface;
};

// STARTING VALUES, to be judged on the television one by one. Each is the
// purple's shape in another hue: a coloured top, a near-black middle at 0.55,
// and a bottom darker still, with the panel colour a step above the middle.
const Swatch kSwatches[kColourCount] = {
    {"Purple", "purple",
     {ui::palette::kBackdropTop, ui::palette::kBackdropMid, ui::palette::kBackdropBottom, 0.55f},
     ui::palette::kSurface},
    {"Blue", "blue",
     {ui::Color::rgb(0x1C3466), ui::Color::rgb(0x0A1226), ui::Color::rgb(0x050914), 0.55f},
     ui::Color::rgb(0x18263F)},
    {"Teal", "teal",
     {ui::Color::rgb(0x144E56), ui::Color::rgb(0x061B1F), ui::Color::rgb(0x030D10), 0.55f},
     ui::Color::rgb(0x143236)},
    {"Green", "green",
     {ui::Color::rgb(0x1F4A2C), ui::Color::rgb(0x0A1A0F), ui::Color::rgb(0x050D07), 0.55f},
     ui::Color::rgb(0x18301F)},
    {"Amber", "amber",
     {ui::Color::rgb(0x5A3514), ui::Color::rgb(0x1E1208), ui::Color::rgb(0x0F0904), 0.55f},
     ui::Color::rgb(0x3A2614)},
    {"Red", "red",
     {ui::Color::rgb(0x581618), ui::Color::rgb(0x1C0708), ui::Color::rgb(0x0E0405), 0.55f},
     ui::Color::rgb(0x381516)},
    {"Wine", "wine",
     {ui::Color::rgb(0x5A1C3A), ui::Color::rgb(0x1E0A14), ui::Color::rgb(0x10050A), 0.55f},
     ui::Color::rgb(0x3A1828)},
    {"Graphite", "graphite",
     {ui::Color::rgb(0x34363C), ui::Color::rgb(0x121316), ui::Color::rgb(0x08090A), 0.55f},
     ui::Color::rgb(0x26282D)},
    {"Pink", "pink",
     {ui::Color::rgb(0xC2367E), ui::Color::rgb(0x3A0F28), ui::Color::rgb(0x1A0612), 0.55f},
     ui::Color::rgb(0x5A1A3E)},
    {"Sky", "sky",
     {ui::Color::rgb(0x1E7FD0), ui::Color::rgb(0x0A2644), ui::Color::rgb(0x051222), 0.55f},
     ui::Color::rgb(0x1A3F66)},
    {"Lime", "lime",
     {ui::Color::rgb(0x3F8A1C), ui::Color::rgb(0x14300A), ui::Color::rgb(0x091705), 0.55f},
     ui::Color::rgb(0x2A5016)},
    {"Orange", "orange",
     {ui::Color::rgb(0xC0581A), ui::Color::rgb(0x3E1C08), ui::Color::rgb(0x1C0D04), 0.55f},
     ui::Color::rgb(0x5E3010)},
    {"Sunset", "sunset",
     {ui::Color::rgb(0xD9487A), ui::Color::rgb(0x3B1650), ui::Color::rgb(0x0E0A26), 0.55f},
     ui::Color::rgb(0x4A1E4E)},
    {"Ocean", "ocean",
     {ui::Color::rgb(0x2A8FD6), ui::Color::rgb(0x0B3A48), ui::Color::rgb(0x06102A), 0.55f},
     ui::Color::rgb(0x163E52)},
    {"Aurora", "aurora",
     {ui::Color::rgb(0x2E9A5A), ui::Color::rgb(0x0C3A44), ui::Color::rgb(0x1A0C34), 0.55f},
     ui::Color::rgb(0x183E46)},
    {"Fire", "fire",
     {ui::Color::rgb(0xD0661A), ui::Color::rgb(0x4A1010), ui::Color::rgb(0x120606), 0.55f},
     ui::Color::rgb(0x4E1A12)},
};

// HOW FAR DARK TURNS THINGS DOWN. Starting values for the television.
constexpr float kDarkTop = 0.40f;      // the background's coloured top, kept
constexpr float kDarkMid = 0.55f;      // its middle
constexpr float kDarkBottom = 0.70f;   // its bottom, already near black
constexpr float kDarkSurface = 0.60f;  // panels
constexpr float kDarkArtFill = 0.50f;  // the game-art glow, kept
constexpr float kDarkArtScrim = 0.20f; // added to the black over it
constexpr float kDarkRestDim = 0.18f;  // added to the black over a resting cover
constexpr float kDarkSheen = 0.55f;    // every white surface drawn on top (sheen)

const char* const kAppearanceNames[kAppearanceCount] = {"Standard", "Dark", "Scheduled"};
const char* const kAppearanceWords[kAppearanceCount] = {"standard", "dark", "scheduled"};

struct Fade {
    float from = 0, to = 0, t = 1;   // t runs 0 to 1
    float seconds = kChangeSeconds;
    void go(float target, bool instant) {
        from = instant ? target : value();
        to = target;
        t = instant ? 1.0f : 0.0f;
    }
    void tick(float dt) { t = std::min(1.0f, t + dt / seconds); }
    float value() const {
        const float e = t * t * (3.0f - 2.0f * t);   // ease in and out
        return from + (to - from) * e;
    }
};

Colour gColour = Colour::Purple;
Fade gColourFade;   // 0 is gFromBackdrop and gFromSurface, 1 is gColour
Fade gDark;
bool gIsDark = false;

ui::Color mix(ui::Color a, ui::Color b, float k) {
    return ui::Color{a.r + (b.r - a.r) * k, a.g + (b.g - a.g) * k, a.b + (b.b - a.b) * k,
                     a.a + (b.a - a.a) * k};
}
ui::Color scale(ui::Color c, float k) { return ui::Color{c.r * k, c.g * k, c.b * k, c.a}; }

const Swatch& swatch(Colour c) {
    const int i = static_cast<int>(c);
    return kSwatches[(i >= 0 && i < kColourCount) ? i : 0];
}

// WHAT THE CHANGE STARTED FROM, as it was drawn, before dark. Another change
// in the middle of one goes on from the mix on the screen; it went on from
// whichever of the two colours was nearer, which jumped as the highlight
// moved quickly along Who's playing?.
ui::Gradient gFromBackdrop = kSwatches[0].backdrop;
ui::Color gFromSurface = kSwatches[0].surface;

ui::Gradient mixedBackdrop() {
    const Swatch& to = swatch(gColour);
    const float k = gColourFade.value();
    ui::Gradient g;
    g.top = mix(gFromBackdrop.top, to.backdrop.top, k);
    g.mid = mix(gFromBackdrop.mid, to.backdrop.mid, k);
    g.bottom = mix(gFromBackdrop.bottom, to.backdrop.bottom, k);
    g.midStop = gFromBackdrop.midStop + (to.backdrop.midStop - gFromBackdrop.midStop) * k;
    return g;
}
ui::Color mixedSurface() {
    return mix(gFromSurface, swatch(gColour).surface, gColourFade.value());
}

}  // namespace

const char* colourName(Colour c) { return swatch(c).name; }
const char* colourWord(Colour c) { return swatch(c).word; }
Colour colourFromWord(const std::string& word) {
    for (int i = 0; i < kColourCount; ++i)
        if (word == kSwatches[i].word) return static_cast<Colour>(i);
    return Colour::Purple;
}

const char* appearanceName(Appearance a) {
    const int i = static_cast<int>(a);
    return kAppearanceNames[(i >= 0 && i < kAppearanceCount) ? i : 0];
}
const char* appearanceWord(Appearance a) {
    const int i = static_cast<int>(a);
    return kAppearanceWords[(i >= 0 && i < kAppearanceCount) ? i : 0];
}
Appearance appearanceFromWord(const std::string& word) {
    for (int i = 0; i < kAppearanceCount; ++i)
        if (word == kAppearanceWords[i]) return static_cast<Appearance>(i);
    return Appearance::Standard;
}

bool scheduledDark(int hour, int from, int until) {
    if (from == until) return false;
    if (from < until) return hour >= from && hour < until;
    return hour >= from || hour < until;
}

std::string hourName(int hour) {
    hour = ((hour % 24) + 24) % 24;
    if (hour == 0) return "12 AM";
    if (hour == 12) return "12 PM";
    return std::to_string(hour % 12) + (hour < 12 ? " AM" : " PM");
}

void setColour(Colour c, bool instant, float seconds) {
    if (instant) {
        gColour = c;
        gColourFade.go(1.0f, true);
        return;
    }
    if (c == gColour) return;
    gFromBackdrop = mixedBackdrop();
    gFromSurface = mixedSurface();
    gColour = c;
    gColourFade.seconds = seconds;
    gColourFade.go(0.0f, true);
    gColourFade.go(1.0f, false);
}

void setDark(bool on, bool instant) {
    if (on == gIsDark && !instant) return;
    gIsDark = on;
    gDark.go(on ? 1.0f : 0.0f, instant);
}

Colour colour() { return gColour; }

void tick(float dt) {
    gColourFade.tick(dt);
    gDark.tick(dt);
}

float darkness() { return gDark.value(); }

ui::Gradient backdrop() {
    const float d = darkness();
    ui::Gradient g = mixedBackdrop();
    g.top = scale(g.top, 1.0f - (1.0f - kDarkTop) * d);
    g.mid = scale(g.mid, 1.0f - (1.0f - kDarkMid) * d);
    g.bottom = scale(g.bottom, 1.0f - (1.0f - kDarkBottom) * d);
    return g;
}

ui::Color surface() {
    return scale(mixedSurface(), 1.0f - (1.0f - kDarkSurface) * darkness());
}

float artFill(float standard) { return standard * (1.0f - (1.0f - kDarkArtFill) * darkness()); }
float artScrim(float standard) { return std::min(1.0f, standard + kDarkArtScrim * darkness()); }
float restDim(float standard) { return std::min(1.0f, standard + kDarkRestDim * darkness()); }
float sheen(float standard) { return standard * (1.0f - (1.0f - kDarkSheen) * darkness()); }

}  // namespace look

// ---- The App's colour and appearance (#398) -------------------------------
// Who is signed in picks the menus' colour; Appearance and its hours pick
// dark. Members of the App (app.h), moved out of main.cpp in batch (d).

int App::savedHour(const char* key, int fallback) {
    const int h = SDL_atoi(prefs::get(key, std::to_string(fallback)).c_str());
    return (h >= 0 && h < 24) ? h : fallback;
}

bool App::wantDark() {
    if (appearance == look::Appearance::Dark) return true;
    if (appearance != look::Appearance::Scheduled) return false;
    const std::time_t now = std::time(nullptr);
    const std::tm* t = std::localtime(&now);
    return t && look::scheduledDark(t->tm_hour, darkFrom, darkUntil);
}

look::Colour App::accountColour(int id) {
    if (id == storage::kGuestId) return look::colourFromWord(guest::colour());
    for (const accounts::Account& a : accounts::all())
        if (a.id == id) return look::colourFromWord(a.colour);
    return look::Colour::Purple;
}

void App::applyAccountColour(bool instant) {
    look::setColour(accountColour(accounts::activeId()), instant);
}
