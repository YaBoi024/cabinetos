#include "sound.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <functional>
#include <mutex>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <string>
#include <vector>

namespace sound {
namespace {

// 48 kHz because it is what the A9's HDMI audio runs at and what every other
// device this is likely to meet runs at. Mono, because a navigation click has
// no business having a position: it is the interface speaking, not something in
// the scene. SDL widens it to the device's channel count.
constexpr int kRate = 48000;

bool gReady = false;
bool gEnabled = true;
float gVolume = 0.22f;
SDL_AudioStream* gStream = nullptr;

// One cue, as samples.
struct Voice {
    std::vector<int16_t> pcm;
};
Voice gVoices[5];

// THE TUNES, as MIDI notes (69 is A4, 440 Hz), all made up for this console.
// Each is played one note per move and starts over at its end.
constexpr int kLowNote = 36, kHighNote = 100;
const std::vector<int> kTunes[4] = {
    // Home, D major: a gentle rise, a step down, a rise to the top, home.
    {69, 74, 78, 76, 74, 71, 69, 71, 74, 76, 78, 81, 78, 76, 73, 74},
    // The Library and a grid of games, G major, a bit livelier.
    {71, 74, 79, 74, 76, 79, 83, 81, 79, 76, 74, 76, 79, 78, 74, 79},
    // Settings and the pause menu, F major, calm and stepwise.
    {65, 67, 69, 72, 69, 67, 65, 64, 65, 69, 72, 74, 72, 69, 67, 65},
    // A game's page, A minor pentatonic, a small call and answer.
    {69, 72, 76, 74, 72, 69, 67, 69, 72, 74, 76, 79, 76, 74, 72, 69},
};
Tune gTune = Tune::Home;
// Each tune's home note: the end-of-row bump, the letter jumps, A and B are
// built on it, so they sound like part of the tune.
constexpr int kTonic[4] = {74, 79, 65, 69};
constexpr Uint64 kFastMs = 110;   // moves closer than this get short notes
Uint64 gLastMove = 0;

// A SOUND THEME: one voice for every cue, so they all match. Notes are built
// only for the pitches the tunes use.
struct Theme {
    Voice notes[kHighNote - kLowNote + 1], shorts[kHighNote - kLowNote + 1];
    Voice edge[4], up[4], down[4], choose[4], back[4], type[4];
    int shift = 0;
};
Theme gThemes[5];   // Cosmic, Marimba, Dreamy, Chiptune, Twinkle
Style gStyle = Style::Clicks;
size_t gTunePlace[4] = {};
// THE MIXER. Every sound still ringing, added together when the device asks
// for more (feed). A new sound joins the ones playing rather than clearing
// the stream and sending a remixed copy, which put a step in the waveform at
// every press, heard as static when flipping quickly (MMagTech, 2026-12-04).
// The voices are built once at start and never change, so a pointer to one
// is safe on the audio thread.
struct Playing {
    const std::vector<int16_t>* pcm;
    size_t at;
    float gain;
};
std::mutex gMixLock;
std::vector<Playing> gPlaying;
constexpr size_t kMaxPlaying = 16;   // a held direction at its fastest

void SDLCALL feed(void*, SDL_AudioStream* stream, int additional, int) {
    if (additional <= 0) return;
    static thread_local std::vector<float> mix;
    static thread_local std::vector<int16_t> out;
    const size_t n = static_cast<size_t>(additional) / sizeof(int16_t);
    mix.assign(n, 0.0f);
    {
        std::lock_guard<std::mutex> hold(gMixLock);
        for (Playing& p : gPlaying) {
            const size_t left = p.pcm->size() - p.at;
            const size_t take = std::min(left, n);
            for (size_t i = 0; i < take; ++i)
                mix[i] += static_cast<float>((*p.pcm)[p.at + i]) * p.gain;
            p.at += take;
        }
        gPlaying.erase(std::remove_if(gPlaying.begin(), gPlaying.end(),
                                      [](const Playing& p) { return p.at >= p.pcm->size(); }),
                       gPlaying.end());
    }
    out.resize(n);
    for (size_t i = 0; i < n; ++i) out[i] = static_cast<int16_t>(std::clamp(mix[i], -32767.0f, 32767.0f));
    SDL_PutAudioStreamData(stream, out.data(), static_cast<int>(n * sizeof(int16_t)));
}

// Starts a sound now, at this strength, over whatever is still ringing.
void start(const Voice& v, float gain) {
    if (v.pcm.empty() || gain <= 0.0f) return;
    std::lock_guard<std::mutex> hold(gMixLock);
    if (gPlaying.size() >= kMaxPlaying) gPlaying.erase(gPlaying.begin());
    gPlaying.push_back({&v.pcm, 0, gain});
}
Voice gChime;
Voice gInvite;

// A cue is two sine partials under one exponential envelope, and that is the
// whole synthesiser.
//
// WHY TWO PARTIALS AND NOT ONE. A single sine reads as a test tone — it is too
// pure to sound like an object. A quiet partial a fifth or an octave above the
// first gives it an edge that a television's speakers can actually reproduce,
// which matters more here than it would on headphones.
//
// WHY AN EXPONENTIAL DECAY AND A 3 MS ATTACK. Everything physical that makes a
// short sound decays exponentially, and starting a waveform at full amplitude
// puts a step in the signal that comes out as a click on top of the click. The
// 3 ms ramp costs nothing and removes it.
//
// `bend` slides the pitch across the sound: up for a choice, down for leaving.
// It is what makes Activate and Back read as opposites rather than as two
// unrelated noises.
void build(Voice& v, float hz, float partialHz, float partialGain,
           float seconds, float bend) {
    const int n = static_cast<int>(seconds * kRate);
    v.pcm.resize(static_cast<size_t>(n));
    const int attack = static_cast<int>(0.003f * kRate);
    // Phase is accumulated rather than computed from t, because the pitch bend
    // means the frequency is different at every sample and sin(2*pi*f*t) with a
    // moving f is not a continuous waveform — it jumps, and the jumps are
    // audible as a buzz.
    double phase = 0.0, phase2 = 0.0;
    for (int i = 0; i < n; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(n);
        const float f = hz * (1.0f + bend * t);
        const float f2 = partialHz * (1.0f + bend * t);
        phase += 2.0 * M_PI * f / kRate;
        phase2 += 2.0 * M_PI * f2 / kRate;
        // Decays to about 1% of full by the end, whatever the length is.
        float env = std::exp(-4.6f * t);
        if (i < attack) env *= static_cast<float>(i) / static_cast<float>(attack);
        const float s = env * (static_cast<float>(std::sin(phase)) +
                               partialGain * static_cast<float>(std::sin(phase2)));
        // Headroom for the two partials summing, before the runtime volume.
        v.pcm[static_cast<size_t>(i)] =
            static_cast<int16_t>(SDL_clamp(s * 0.55f, -1.0f, 1.0f) * 32767.0f);
    }
}

// COSMIC'S NOTE, tuned by MMagTech on the TV, 2026-12-04: two copies 4 cents
// apart, so it shimmers, the pitch wobbling 16 cents five times a second, a
// bright octave above that fades faster, a soft 12 ms attack, and an echo at
// 160 ms that comes back twice, quieter each time. `slide` moves the pitch
// that many octaves over its first 120 ms (a letter jump); `echoes` scales
// the echo, and `bright` the octave above.
void buildCosmic(Voice& v, float hz, float ring, float bright, float slide, float echoes) {
    const float wobble = 16.0f, rate = 5.0f, shimmer = 4.0f;
    const float echo = 0.16f;
    const float slideN = 0.12f * kRate;
    const int n = static_cast<int>((ring + echo * 2.0f) * kRate);
    const int one = static_cast<int>(ring * kRate);
    const int attack = static_cast<int>(0.012f * kRate);
    std::vector<float> dry(static_cast<size_t>(one));
    const float cents = std::pow(2.0f, shimmer / 1200.0f);
    double a = 0.0, b = 0.0, o = 0.0;
    for (int i = 0; i < one; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(one);
        const float x = std::min(1.0f, static_cast<float>(i) / slideN);
        const float wob = std::pow(2.0f, wobble * std::sin(2.0f * static_cast<float>(M_PI) * rate *
                                                          static_cast<float>(i) / kRate) / 1200.0f) *
                          std::pow(2.0f, slide * (1.0f - (1.0f - x) * (1.0f - x)));
        a += 2.0 * M_PI * hz * cents * wob / kRate;
        b += 2.0 * M_PI * hz / cents * wob / kRate;
        o += 2.0 * M_PI * hz * 2.0 * wob / kRate;
        float env = std::exp(-5.0f * t);
        if (i < attack) env *= static_cast<float>(i) / static_cast<float>(attack);
        dry[static_cast<size_t>(i)] =
            env * (0.5f * static_cast<float>(std::sin(a)) + 0.5f * static_cast<float>(std::sin(b)) +
                   bright * std::exp(-9.0f * t) * static_cast<float>(std::sin(o)));
    }
    std::vector<float> mix(static_cast<size_t>(n), 0.0f);
    const int gap = static_cast<int>(echo * kRate);
    const float gains[3] = {1.0f, 0.32f * echoes, 0.12f * echoes};
    for (int e = 0; e < 3; ++e)
        for (int i = 0; i < one && e * gap + i < n; ++i)
            mix[static_cast<size_t>(e * gap + i)] += gains[e] * dry[static_cast<size_t>(i)];
    v.pcm.resize(mix.size());
    for (size_t i = 0; i < mix.size(); ++i)
        v.pcm[i] = static_cast<int16_t>(SDL_clamp(mix[i] * 0.55f, -1.0f, 1.0f) * 32767.0f);
}

// ANY VOICE AS A SUM OF PARTIALS (Chiptune, Twinkle): each partial a pitch ratio,
// a strength and how much faster than the note it dies away; `decay` is how
// quickly the note itself does, `slide` moves the pitch that many octaves
// over its first 120 ms, `echoes` is an echo at 160 ms, 0 for none.
struct Partial {
    float ratio, gain, faster;
};
void buildPartials(Voice& v, float hz, float ring, float decay, float slide, float echoes,
                   const std::vector<Partial>& parts) {
    const int one = static_cast<int>(ring * kRate);
    const int gap = static_cast<int>(0.16f * kRate);
    const int n = one + (echoes > 0.0f ? gap * 2 : 0);
    const int attack = static_cast<int>(0.004f * kRate);
    const float slideN = 0.12f * kRate;
    std::vector<double> phase(parts.size(), 0.0);
    std::vector<float> dry(static_cast<size_t>(one));
    for (int i = 0; i < one; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(one);
        const float x = std::min(1.0f, static_cast<float>(i) / slideN);
        const float f = hz * std::pow(2.0f, slide * (1.0f - (1.0f - x) * (1.0f - x)));
        float env = std::exp(-decay * t);
        if (i < attack) env *= static_cast<float>(i) / static_cast<float>(attack);
        float sum = 0.0f;
        for (size_t p = 0; p < parts.size(); ++p) {
            const float pf = f * parts[p].ratio;
            if (pf > kRate * 0.45f) continue;
            phase[p] += 2.0 * M_PI * pf / kRate;
            sum += parts[p].gain * std::exp(-decay * (parts[p].faster - 1.0f) * t) *
                   static_cast<float>(std::sin(phase[p]));
        }
        dry[static_cast<size_t>(i)] = env * sum;
    }
    std::vector<float> mix(static_cast<size_t>(n), 0.0f);
    const float gains[3] = {1.0f, 0.3f * echoes, 0.1f * echoes};
    for (int e = 0; e < 3; ++e)
        for (int i = 0; i < one && e * gap + i < n; ++i)
            mix[static_cast<size_t>(e * gap + i)] += gains[e] * dry[static_cast<size_t>(i)];
    v.pcm.resize(mix.size());
    for (size_t i = 0; i < mix.size(); ++i)
        v.pcm[i] = static_cast<int16_t>(SDL_clamp(mix[i] * 0.5f, -1.0f, 1.0f) * 32767.0f);
}

// THE CHIME: two bell notes a fifth apart, the second struck 110 ms after the
// first and both left to ring, which is the shape a "you got something" sound
// has on every console that has one. Built from the same two-partial voice,
// with a third partial a little above the octave so it reads as a bell rather
// than a beep, and longer: it is an occasion, not punctuation.
void buildChime(Voice& v) {
    const float seconds = 0.9f;
    const int n = static_cast<int>(seconds * kRate);
    std::vector<float> mix(static_cast<size_t>(n), 0.0f);
    auto strike = [&](float hz, float at, float gain) {
        const int start = static_cast<int>(at * kRate);
        const int attack = static_cast<int>(0.003f * kRate);
        double p1 = 0.0, p2 = 0.0, p3 = 0.0;
        for (int i = start; i < n; ++i) {
            const int k = i - start;
            const float t = static_cast<float>(k) / static_cast<float>(n - start);
            float env = std::exp(-5.0f * t);
            if (k < attack) env *= static_cast<float>(k) / static_cast<float>(attack);
            p1 += 2.0 * M_PI * hz / kRate;
            p2 += 2.0 * M_PI * hz * 2.0 / kRate;
            p3 += 2.0 * M_PI * hz * 2.76 / kRate;
            mix[static_cast<size_t>(i)] +=
                gain * env * (static_cast<float>(std::sin(p1)) +
                              0.30f * static_cast<float>(std::sin(p2)) +
                              0.12f * static_cast<float>(std::sin(p3)) * std::exp(-12.0f * t));
        }
    };
    strike(1046.5f, 0.0f, 0.55f);    // C6
    strike(1568.0f, 0.11f, 0.55f);   // G6
    v.pcm.resize(mix.size());
    for (size_t i = 0; i < mix.size(); ++i)
        v.pcm[i] = static_cast<int16_t>(SDL_clamp(mix[i] * 0.55f, -1.0f, 1.0f) * 32767.0f);
}

// THE LINKUP INVITE: somebody reaching you, so it says more than a click and less than
// the achievement's bell. Two notes rising a major third, in the menu clicks' wooden
// voice (a partial at 2.75 times the pitch, quiet), so it belongs with them.
void buildInvite(Voice& v) {
    const float seconds = 0.65f;
    const int n = static_cast<int>(seconds * kRate);
    std::vector<float> mix(static_cast<size_t>(n), 0.0f);
    auto strike = [&](float hz, float at, float gain) {
        const int start = static_cast<int>(at * kRate);
        const int attack = static_cast<int>(0.004f * kRate);
        double p1 = 0.0, p2 = 0.0;
        for (int i = start; i < n; ++i) {
            const int k = i - start;
            const float t = static_cast<float>(k) / static_cast<float>(n - start);
            float env = std::exp(-5.5f * t);
            if (k < attack) env *= static_cast<float>(k) / static_cast<float>(attack);
            p1 += 2.0 * M_PI * hz / kRate;
            p2 += 2.0 * M_PI * hz * 2.75 / kRate;
            mix[static_cast<size_t>(i)] +=
                gain * env * (static_cast<float>(std::sin(p1)) +
                              0.22f * static_cast<float>(std::sin(p2)) * std::exp(-9.0f * t));
        }
    };
    strike(523.25f, 0.0f, 0.60f);    // C5
    strike(659.25f, 0.17f, 0.60f);   // E5
    v.pcm.resize(mix.size());
    for (size_t i = 0; i < mix.size(); ++i)
        v.pcm[i] = static_cast<int16_t>(SDL_clamp(mix[i] * 0.55f, -1.0f, 1.0f) * 32767.0f);
}

}  // namespace

bool init() {
    SDL_AudioSpec spec{};
    spec.format = SDL_AUDIO_S16;
    spec.channels = 1;
    spec.freq = kRate;
    gStream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, feed, nullptr);
    if (!gStream) {
        // Not an error. Say it once and let every play() be a no-op.
        std::fprintf(stderr, "[sound] no audio device, the interface is silent: %s\n",
                     SDL_GetError());
        return false;
    }
    SDL_ResumeAudioStreamDevice(gStream);

    // THE SET, AND WHAT EACH ONE IS TRYING TO BE.
    //
    // CALMER SINCE #389 (MMagTech, 2026-10-14): the first set (Move at 880 Hz
    // over a 1320 Hz partial) read as "too jarring" against a quiet, minimal
    // screen. He chose, by ear, a blend halfway between an octave lower and a
    // marimba-like "wood": each voice's partial is 2.75 times its pitch, and
    // pitch, partial level, length and bend sit halfway between the two. The
    // first set's numbers, if it is ever wanted back: Move 880/1320 0.30
    // 45 ms; Activate 520/780 0.35 110 ms +0.18; Back 620/930 0.30 90 ms
    // -0.22; Edge 320/480 0.12 55 ms -0.10.
    //
    // MOVE is the one that plays hundreds of times an evening, so it is the
    // shortest and the highest: about 50 ms, and gone before the focus
    // animation it accompanies has finished. Anything longer turns a run along
    // a shelf into a drum roll.
    build(gVoices[0], 482.0f, 1324.0f, 0.185f, 0.0525f, 0.0f);
    // ACTIVATE is lower, longer and rises. It is the sound of something opening
    // and it is allowed to be heard.
    build(gVoices[1], 326.0f, 897.0f, 0.24f, 0.120f, 0.115f);
    // BACK is the same shape falling instead of rising, which is the whole
    // reason it reads as the opposite of Activate rather than as another noise.
    build(gVoices[2], 375.0f, 1031.0f, 0.185f, 0.100f, -0.15f);
    // EDGE is focus hitting a wall — a duller, quieter thud with no partial to
    // speak of, so it reads as "nothing there" rather than as a move that
    // worked. Without it, a controller pressed against the end of a row is
    // silent, which feels like the console stopped listening.
    build(gVoices[3], 211.0f, 580.0f, 0.08f, 0.0625f, -0.075f);
    // TYPE is a key on the on-screen keyboard: Move's voice cut to 20 ms, a
    // tick. An address or a Wi-Fi password is dozens of presses in a row, and
    // anything longer gets tiring (MMagTech: "just like a really short tick").
    // A keyboard with sounds of its own (a wood tap) was tried on the TV,
    // 2026-10-14, and read as "too weird switching": it stays in the family.
    build(gVoices[4], 482.0f, 1324.0f, 0.185f, 0.020f, 0.0f);
    // THE THEMES. Each is one voice, `note(v, hz, ring, bright, slide, echo)`,
    // played at the lengths and slides each cue needs: `ring` long, the
    // octave above at `bright`, the pitch moving `slide` octaves, `echo`
    // scaling the echo where the voice has one.
    using Note = std::function<void(Voice&, float, float, float, float, float)>;
    auto makeTheme = [](Theme& theme, int shift, float ring, const Note& note) {
        theme.shift = shift;
        auto hzOf = [](int m) { return 440.0f * std::pow(2.0f, static_cast<float>(m - 69) / 12.0f); };
        for (const std::vector<int>& tune : kTunes)
            for (const int t : tune) {
                const int m = std::clamp(t + shift, kLowNote, kHighNote);
                if (!theme.notes[m - kLowNote].pcm.empty()) continue;
                note(theme.notes[m - kLowNote], hzOf(m), ring, 0.35f, 0.0f, 1.0f);
                note(theme.shorts[m - kLowNote], hzOf(m), std::max(0.08f, ring * 0.3f), 0.25f, 0.0f, 0.25f);
            }
        for (int k = 0; k < 4; ++k) {
            const float hz = hzOf(kTonic[k] + shift);
            // The end of a row: a soft, dull bump, sagging a little.
            note(theme.edge[k], hz, std::max(0.07f, ring * 0.4f), 0.0f, -0.08f, 0.5f);
            // R2 and L2: a slide of an octave, up or down.
            note(theme.up[k], hz, std::max(0.12f, ring * 0.55f), 0.2f, 1.0f, 0.6f);
            note(theme.down[k], hz * 2.0f, std::max(0.12f, ring * 0.55f), 0.2f, -1.0f, 0.6f);
            // A: the home note then the fifth, 70 ms apart; B the other way.
            Voice lo, hi;
            note(lo, hz, std::max(0.1f, ring * 0.65f), 0.3f, 0.0f, 0.6f);
            note(hi, hz * 1.4983f, std::max(0.1f, ring * 0.65f), 0.3f, 0.0f, 0.6f);
            auto two = [](Voice& out, const Voice& first, const Voice& second) {
                const size_t at = static_cast<size_t>(0.07f * kRate);
                out.pcm.assign(std::max(first.pcm.size(), at + second.pcm.size()), 0);
                for (size_t i = 0; i < out.pcm.size(); ++i) {
                    float x = i < first.pcm.size() ? first.pcm[i] * 0.7f : 0.0f;
                    if (i >= at && i - at < second.pcm.size()) x += second.pcm[i - at] * 0.7f;
                    out.pcm[i] = static_cast<int16_t>(std::clamp(x, -32767.0f, 32767.0f));
                }
            };
            two(theme.choose[k], lo, hi);
            two(theme.back[k], hi, lo);
            // The keyboard: a tiny tick an octave up, no echo.
            note(theme.type[k], hz * 2.0f, 0.05f, 0.1f, 0.0f, 0.0f);
        }
    };
    // COSMIC: shimmer, a gentle wobble, a bright octave and an echo, an
    // octave below the tunes as written (tuned by MMagTech on the TV).
    makeTheme(gThemes[0], -12, 0.45f, [](Voice& v, float hz, float ring, float bright, float slide, float echo) {
        buildCosmic(v, hz, ring, bright, slide, echo);
    });
    // MARIMBA: the clicks' wooden voice as notes, dry, a fourth below the
    // tunes as written ("too Calypso and high-pitched" at their own pitch).
    makeTheme(gThemes[1], -5, 0.18f, [](Voice& v, float hz, float ring, float bright, float slide, float) {
        build(v, hz, hz * 2.75f, 0.185f * (0.4f + bright), ring, std::pow(2.0f, slide) - 1.0f);
    });
    // DREAMY: plain and round, an octave down, a long soft ring.
    makeTheme(gThemes[2], -12, 0.30f, [](Voice& v, float hz, float ring, float bright, float slide, float) {
        build(v, hz, hz * 2.0f, 0.15f * bright, ring, std::pow(2.0f, slide) - 1.0f);
    });
    // CHIPTUNE: an old console's square wave, its odd harmonics, held rather
    // than ringing, and dry. An octave below the tunes as written.
    makeTheme(gThemes[3], -12, 0.16f, [](Voice& v, float hz, float ring, float bright, float slide, float) {
        buildPartials(v, hz, ring, 2.5f, slide, 0.0f,
                      {{1, 0.62f, 1}, {3, 0.21f, 1}, {5, 0.12f + 0.05f * bright, 1},
                       {7, 0.09f, 1}, {9, 0.07f, 1}, {11, 0.05f, 1}});
    });
    // TWINKLE: a music box, a small comb's tine, bright and quick, with the faint
    // out-of-tune partials that make it tinkle, and a little room.
    makeTheme(gThemes[4], 0, 0.40f, [](Voice& v, float hz, float ring, float bright, float slide, float echo) {
        buildPartials(v, hz, ring, 6.0f, slide, echo * 0.5f,
                      {{1, 0.8f, 1}, {2, 0.18f + 0.2f * bright, 1.6f}, {5.4f, 0.10f, 3},
                       {8.9f, 0.05f, 4}});
    });
    buildChime(gChime);
    buildInvite(gInvite);

    gReady = true;
    std::fprintf(stderr, "[sound] interface audio at %d Hz\n", kRate);
    return true;
}

// THE LEVELS, as volumes. Medium is the 0.22 the console always had. The steps
// are about 10 dB apart (0.07, 0.22, 0.65), because loudness is heard as a
// ratio: equal steps in volume would make Quiet to Medium sound like a much
// bigger move than Medium to Loud. The first try was 5 dB (0.12, 0.40), and
// MMagTech on the TV, 2026-09-24: "the steps are too close in volume".
// The cues keep their own headroom, so anything up to 1.0 does not clip.
float gLevelVolume[kLevelCount] = {0.0f, 0.07f, 0.22f, 0.65f};
constexpr const char* kLevelName[kLevelCount] = {"Off", "Quiet", "Medium", "Loud"};
constexpr const char* kLevelWord[kLevelCount] = {"off", "quiet", "medium", "loud"};
Level gLevel = Level::Medium;
constexpr const char* kStyleName[kStyleCount] = {"Clicks", "Cosmic", "Marimba", "Dreamy", "Chiptune", "Twinkle"};
constexpr const char* kStyleWord[kStyleCount] = {"clicks", "cosmic", "marimba", "dreamy", "chiptune", "twinkle"};
void setStyle(Style st) { gStyle = st; }
Style style() { return gStyle; }
const char* styleName(Style st) { return kStyleName[static_cast<int>(st)]; }
Style styleFromWord(const std::string& word) {
    for (int i = 0; i < kStyleCount; ++i)
        if (word == kStyleWord[i]) return static_cast<Style>(i);
    return Style::Clicks;
}
const char* styleWord(Style st) { return kStyleWord[static_cast<int>(st)]; }

void setLevel(Level l) {
    gLevel = l;
    gEnabled = (l != Level::Off);
    if (gEnabled) gVolume = gLevelVolume[static_cast<int>(l)];
}
Level level() { return gLevel; }
const char* levelName(Level l) { return kLevelName[static_cast<int>(l)]; }
const char* levelWord(Level l) { return kLevelWord[static_cast<int>(l)]; }
bool levelFromWord(const std::string& word, Level* out) {
    for (int i = 0; i < kLevelCount; ++i)
        if (word == kLevelWord[i]) { *out = static_cast<Level>(i); return true; }
    return false;
}

void setLevelVolumes(float quiet, float medium, float loud) {
    gLevelVolume[1] = quiet;
    gLevelVolume[2] = medium;
    gLevelVolume[3] = loud;
    setLevel(gLevel);
}

Level gChimeLevel = Level::Medium;
void setChimeLevel(Level l) { gChimeLevel = l; }
Level chimeLevel() { return gChimeLevel; }

void playChime() {
    const float volume = gLevelVolume[static_cast<int>(gChimeLevel)];
    if (!gReady || volume <= 0.0f || gChime.pcm.empty()) return;
    // Mixed with anything else ringing, like every sound, so nothing cuts it short.
    start(gChime, volume);
}

void playInvite() {
    if (!gReady || !gEnabled || gVolume <= 0.0f || gInvite.pcm.empty()) return;
    start(gInvite, gVolume);
}

void setEnabled(bool on) { gEnabled = on; }
static bool gTouchQuiet = false;
void setTouchQuiet(bool on) { gTouchQuiet = on; }
void setVolume(float v) { gVolume = v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }

void setTune(Tune t) { gTune = t; }

namespace {

// A cue at the interface level, scaled by `gain`.
void push(const Voice& v, float gain) { start(v, gVolume * gain); }

const Voice& nextNote(const Theme& theme, bool fast) {
    const std::vector<int>& tune = kTunes[static_cast<int>(gTune)];
    size_t& at = gTunePlace[static_cast<int>(gTune)];
    const int m = std::clamp(tune[at % tune.size()] + theme.shift, kLowNote, kHighNote);
    at = (at + 1) % tune.size();
    return fast ? theme.shorts[m - kLowNote] : theme.notes[m - kLowNote];
}

}  // namespace

void play(Cue c) {
    if (!gReady || !gEnabled || gVolume <= 0.0f) return;
    if (gTouchQuiet && (c == Cue::Move || c == Cue::Edge)) return;
    const Voice& v = gVoices[static_cast<int>(c)];
    if (v.pcm.empty()) return;

    // DO NOT LET CLICKS QUEUE UP. SDL's stream is a queue, so pushing a cue
    // while one is still playing appends it rather than mixing it — and a
    // controller held on the d-pad would build a backlog that keeps ticking
    // after the person has stopped moving, which is the same failure the 180 ms
    // focus tempo exists to prevent. If there is already more than one cue's
    // worth of audio waiting, clear it and start this one now.
    const int queued = SDL_GetAudioStreamQueued(gStream);
    if (queued > static_cast<int>(v.pcm.size() * sizeof(int16_t)))
        SDL_ClearAudioStream(gStream);

    // Scaled here rather than at build time so the volume can move without
    // rebuilding the cues — which is what a Settings slider would want.
    std::vector<int16_t> out(v.pcm.size());
    for (size_t i = 0; i < v.pcm.size(); ++i)
        out[i] = static_cast<int16_t>(static_cast<float>(v.pcm[i]) * gVolume);
    SDL_PutAudioStreamData(gStream, out.data(),
                           static_cast<int>(out.size() * sizeof(int16_t)));
}

}  // namespace sound
