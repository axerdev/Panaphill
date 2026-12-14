#pragma once
#include "Effects.h"

namespace pan {
// All ramps start from the current level, including retriggers and pedal releases.
struct Contour {
    enum Phase { rising, falling, holding, releasing };
    Phase phase = releasing;
    float level = 0, start = 0;
    double progress = 0;
    void enter(Phase next) {
        phase = next;
        start = level;
        progress = 0;
    }
    float advance(bool gate, float ms, const Patch &p) {
        if (!gate && phase != releasing)
            enter(releasing);
        float hold = .01f * p[SustainPct];
        if (phase == holding)
            return level = hold;
        float duration = p[phase == rising ? AttackMs : phase == falling ? DecayMs : ReleaseMs];
        float end = phase == rising ? 1.f : phase == falling ? hold : 0.f;
        progress = duration <= ms ? 1. : std::min(1., progress + double(ms) / duration);
        level = start + (end - start) * float(progress);
        if (progress >= 1.f) {
            level = end;
            if (phase != releasing)
                enter(phase == rising ? falling : holding);
        }
        return level;
    }
};

struct Modulation {
    float phase = 0, pitch = 0, tone = 0, level = 0, spring = 0;
    float waveform(int shape) const {
        switch (shape) {
        case 1:
            return 1.f - 4.f * std::abs(phase - .5f);
        case 2:
            return phase * 2 - 1;
        case 3:
            return 1 - phase * 2;
        case 4:
            return phase < .5f ? 1.f : -1.f;
        default:
            return std::sin(tau * phase);
        }
    }
    void advance(const Patch &p, const Patch &target, float peak, float sr, float bpm, float smoothing) {
        constexpr float cyclesPerBeat[]{0, .25f, .5f, 1, 2, 3, 4};
        int sync = int(target[LfoSync]);
        phase += (sync ? bpm / 60 * cyclesPerBeat[sync] : p[LfoRate]) / sr;
        phase -= std::floor(phase);
        float lfo = waveform(int(target[LfoShape]));
        float amounts[5]{};
        for (int id : {EnvDestA, EnvDestB, LfoDestA, LfoDestB})
            amounts[int(target[id])] += (id < LfoDestA ? peak : lfo) * p[id + 1] * .01f;
        // Smooth square edges and destination changes independently of the audio block size.
        level += smoothing * (amounts[1] - level);
        tone += smoothing * (amounts[2] - tone);
        pitch += smoothing * (amounts[3] - pitch);
        spring += smoothing * (amounts[4] - spring);
    }
};
} // namespace pan
