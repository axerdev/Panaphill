#pragma once
#include <array>
#include <algorithm>
#include <cmath>
namespace pan {
enum Id {
    Eight,
    Four,
    Two,
    Vox1,
    Vox2,
    Vox3,
    Vox4,
    Vox5,
    Manual,
    Balance,
    Vibrato,
    Rate,
    Depth,
    Reverbeo,
    Spring,
    Expression,
    Contact,
    Tune,
    Age,
    FuzzOn,
    Drive,
    Tone,
    Level,
    SpaceOn,
    Mode,
    Blend,
    Time,
    Damping,
    Feedback,
    Predelay,
    Freeze,
    Output,
    Master,
    OrganPower,
    Model,
    EnvOn,
    AttackMs,
    DecayMs,
    SustainPct,
    ReleaseMs,
    LfoRate,
    LfoShape,
    LfoSync,
    EnvDestA,
    EnvAmtA,
    EnvDestB,
    EnvAmtB,
    LfoDestA,
    LfoAmtA,
    LfoDestB,
    LfoAmtB,
    Count
};
struct Spec {
    const char *id, *name;
    float lo, hi, step, init;
    const char *unit = "";
};
inline constexpr Spec spec[] = {{"eight", "8' Coupler", 0, 1, 1, 1},
                                {"four", "4' Coupler", 0, 1, 1, 1},
                                {"two", "2' Coupler", 0, 1, 1, 0},
                                {"v1", "Vox 1 - Covered", 0, 1, 1, 1},
                                {"v2", "Vox 2 - Bright", 0, 1, 1, 1},
                                {"v3", "Vox 3 - Fill", 0, 1, 1, 0},
                                {"v4", "Vox 4 - Solo", 0, 1, 1, 0},
                                {"v5", "Vox 5 - Mixture", 0, 1, 1, 0},
                                {"manual", "Manual", 0, 2, 1, 0},
                                {"balance", "Bass balance", 0, 100, 0.1f, 47, "%"},
                                {"vibrato", "Vibrato", 0, 1, 1, 1},
                                {"rate", "Vibrato rate", 3, 9, 0.01f, 6, "Hz"},
                                {"depth", "Vibrato depth", 0, 40, 0.1f, 10, "ct"},
                                {"reverbeo", "Reverbeo", 0, 1, 1, 1},
                                {"spring", "Spring return", 0, 100, 0.1f, 26, "%"},
                                {"expression", "Swell", 0, 100, 0.1f, 100, "%"},
                                {"contact", "Key contact", 0, 100, 0.1f, 32, "%"},
                                {"tune", "Fine tuning", -50, 50, 0.1f, 0, "ct"},
                                {"age", "Oscillator spread", 0, 100, 0.1f, 20, "%"},
                                {"andaz", "Andaz Fuzz", 0, 1, 1, 0},
                                {"drive", "Fuzz", 0, 100, 0.1f, 66, "%"},
                                {"tone", "Fuzz tone", 0, 100, 0.1f, 53, "%"},
                                {"level", "Fuzz level", -24, 9, 0.1f, -5, "dB"},
                                {"vitalis", "Vitalis Stereo Reverb", 0, 1, 1, 0},
                                {"mode", "Reverb mode", 0, 7, 1, 2},
                                {"blend", "Blend", 0, 100, 0.1f, 32, "%"},
                                {"time", "Reverb time", 0, 15, 0.01f, 3.8f, "s"},
                                {"damping", "Damping / Tone", 0, 100, 0.1f, 56, "%"},
                                {"feedback", "Pre-delay feedback", 0, 97, 0.1f, 9, "%"},
                                {"predelay", "Pre-delay", 0, 2000, 0.1f, 29, "ms"},
                                {"freeze", "Infinite hold", 0, 1, 1, 0},
                                {"output", "Output", 0, 2, 1, 0},
                                {"master", "Master level", -60, 12, 0.1f, -4, "dB"},
                                {"power", "Organ power", 0, 1, 1, 1},
                                {"model", "Organ model", 0, 1, 1, 0},
                                {"envOn", "Amplifier ADSR", 0, 1, 1, 0},
                                {"attack", "Attack", 0, 5000, .1f, 20, "ms"},
                                {"decay", "Decay", 0, 5000, .1f, 320, "ms"},
                                {"sustain", "Sustain", 0, 100, .1f, 72, "%"},
                                {"release", "Release", 0, 10000, .1f, 480, "ms"},
                                {"lfoRate", "LFO 2 rate", .05f, 20, .01f, 3.5f, "Hz"},
                                {"lfoShape", "LFO 2 waveform", 0, 4, 1, 0},
                                {"lfoSync", "LFO 2 clock", 0, 6, 1, 0},
                                {"envDestA", "Envelope destination A", 0, 4, 1, 2},
                                {"envAmtA", "Envelope amount A", -100, 100, .1f, 0, "%"},
                                {"envDestB", "Envelope destination B", 0, 4, 1, 0},
                                {"envAmtB", "Envelope amount B", -100, 100, .1f, 0, "%"},
                                {"lfoDestA", "LFO 2 destination A", 0, 4, 1, 1},
                                {"lfoAmtA", "LFO 2 amount A", -100, 100, .1f, 0, "%"},
                                {"lfoDestB", "LFO 2 destination B", 0, 4, 1, 0},
                                {"lfoAmtB", "LFO 2 amount B", -100, 100, .1f, 0, "%"}};
inline constexpr const char *models[]{"AG7400", "AG7500"};
inline constexpr const char *waves[]{"Sine", "Triangle", "Saw up", "Saw down", "Square"};
inline constexpr const char *divisions[]{"Free", "1/1", "1/2", "1/4", "1/8", "1/8 T", "1/16"};
inline constexpr const char *destinations[]{"None", "Level", "Tone", "Pitch", "Spring"};
inline const char *const *options(int i) {
    switch (i) {
    case Model:
        return models;
    case LfoShape:
        return waves;
    case LfoSync:
        return divisions;
    case EnvDestA:
    case EnvDestB:
    case LfoDestA:
    case LfoDestB:
        return destinations;
    default:
        return nullptr;
    }
}
static_assert(sizeof(spec) / sizeof(Spec) == Count);
inline constexpr const char *modes[] = {"Grail Spring", "Accu Spring", "Hall",  "Room",
                                        "Plate",        "Reverse",     "Flerb", "Echo"};
inline constexpr const char *routing[] = {"Stereo", "Mono", "Dry L / Spring R"};
inline constexpr const char *playing[] = {"Organ", "Split", "Chords"};
inline constexpr const char *chordNames[] = {"C",  "A7", "Dm", "Eb", "Em", "F",  "D",  "G", "E7",
                                             "Am", "Bb", "G7", "Cm", "B9", "Gm", "F7", "C7"};
using Patch = std::array<float, Count>;
inline float skewCentre(int i) {
    switch (i) {
    case AttackMs:
        return 120.f;
    case DecayMs:
    case ReleaseMs:
        return 450.f;
    case LfoRate:
    case Time:
        return 3.f;
    case Predelay:
        return 210.f;
    default:
        return 0.f;
    }
}
inline Patch defaults() {
    Patch p{};
    for (int i = 0; i < Count; ++i)
        p[i] = spec[i].init;
    return p;
}
inline constexpr const char *presets[] = {
    "First Light",    "Bare Contacts",    "Velvet Flute",    "Vox Humana",
    "Sunday Split",   "One Finger Waltz", "Orange Crush",    "Seaside Tank",
    "Midnight Plate", "Glass Cathedral",  "Half Speed Tape", "Reverse Bloom",
    "Drifting Flerb", "Small Room",       "Slow Glass",      "Clockwork Pipes"};
inline constexpr int bankSize = int(sizeof(presets) / sizeof(*presets));
inline Patch factory(int index) {
    auto p = defaults();
    auto vox = [&](int mask) {
        for (int i = 0; i < 5; i++)
            p[Vox1 + i] = float((mask >> i) & 1);
    };
    auto space = [&](int mode, float t, float b) {
        p[SpaceOn] = 1;
        p[Mode] = float(mode);
        p[Time] = t;
        p[Blend] = b;
    };
    switch (index) {
    case 1:
        p[Reverbeo] = p[Vibrato] = p[Four] = 0;
        vox(2);
        break;
    case 2:
        p[Four] = 0;
        vox(1);
        p[Depth] = 5;
        p[Spring] = 17;
        break;
    case 3:
        vox(9);
        p[Depth] = 19;
        p[Rate] = 5.6f;
        p[Spring] = 35;
        break;
    case 4:
        p[Manual] = 1;
        p[Two] = 1;
        vox(19);
        p[Balance] = 42;
        break;
    case 5:
        p[Manual] = 2;
        vox(11);
        p[Balance] = 37;
        p[Spring] = 33;
        break;
    case 6:
        p[FuzzOn] = 1;
        p[Drive] = 78;
        p[Tone] = 58;
        p[Spring] = 9;
        vox(10);
        break;
    case 7:
        p[Reverbeo] = 0;
        space(1, 2.4f, 38);
        p[Predelay] = 0;
        vox(7);
        break;
    case 8:
        space(4, 4.2f, 37);
        p[Spring] = 11;
        vox(17);
        break;
    case 9:
        space(2, 8.5f, 54);
        p[Two] = 1;
        p[Predelay] = 61;
        p[Age] = 60;
        vox(27);
        break;
    case 10:
        space(7, 0, 39);
        p[Predelay] = 375;
        p[Feedback] = 48;
        p[Damping] = 34;
        vox(3);
        break;
    case 11:
        space(5, 3.5f, 68);
        p[Predelay] = 45;
        vox(9);
        break;
    case 12:
        space(6, 4.0f, 44);
        vox(18);
        p[Depth] = 4;
        break;
    case 13:
        space(3, 0.9f, 31);
        p[Predelay] = 11;
        p[Reverbeo] = 0;
        vox(6);
        break;
    case 14:
        p[Model] = p[EnvOn] = 1;
        vox(11);
        p[AttackMs] = 370;
        p[DecayMs] = 760;
        p[SustainPct] = 75;
        p[ReleaseMs] = 1100;
        p[EnvAmtA] = -38;
        p[LfoDestA] = 3;
        p[LfoRate] = .42f;
        p[LfoAmtA] = 5;
        p[Spring] = 39;
        break;
    case 15:
        p[Model] = p[EnvOn] = 1;
        vox(19);
        p[AttackMs] = 4;
        p[DecayMs] = 260;
        p[SustainPct] = 46;
        p[ReleaseMs] = 180;
        p[EnvAmtA] = -52;
        p[LfoShape] = 1;
        p[LfoSync] = 4;
        p[LfoAmtA] = 48;
        p[LfoDestB] = 4;
        p[LfoAmtB] = 12;
        break;
    }
    return p;
}
} // namespace pan
