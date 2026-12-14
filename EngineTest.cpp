#include "Engine.h"
#include <iostream>
#include <stdexcept>
using namespace pan;
void expect(bool pass, const char *msg) {
    if (!pass)
        throw std::runtime_error(msg);
}
int main() {
    Engine e;
    for (int sr : {44100, 48000, 96000}) {
        auto dry = factory(1);
        dry[Age] = dry[Contact] = 0;
        for (int octave = 0; octave < 3; ++octave) {
            auto p = dry;
            p[Eight] = 0;
            p[Eight + octave] = 1;
            e.prepare(sr, p);
            for (int i = 0; i < 1000; ++i)
                expect(std::abs(e.tick().l) < .00001f, "noise at rest");
            e.note(69, true);
            int count = 0;
            float prev = 0;
            for (int i = 0; i < sr; ++i) {
                float x = e.tick().l;
                if (prev <= 0 && x > 0)
                    count++;
                prev = x;
            }
            std::cout << sr << " Hz, A4 at " << (8 >> octave) << " ft: " << count << " crossings/s\n";
            expect(std::abs(count - (440 << octave)) < 4, "coupler tuning");
            e.cc(64, 127);
            e.note(69, false);
            expect(e.active() != 0, "sustain on");
            e.cc(64, 0);
            expect(!e.active(), "sustain off");
        }
        for (int mode = 0; mode < 8; mode++) {
            auto p = defaults();
            p[Mode] = float(mode);
            p[SpaceOn] = 1;
            p[Blend] = 100;
            p[FuzzOn] = float(mode % 2);
            p[Manual] = float(mode % 3);
            e.prepare(sr, p);
            e.note(36, true);
            e.note(67, true);
            double power = 0, stereo = 0;
            for (int n = 0; n < sr * 2; n++) {
                if (n == sr / 2)
                    e.cc(123, 0);
                if (n == sr) {
                    p[Freeze] = 1;
                    e.setPatch(p);
                }
                auto x = e.tick();
                expect(std::isfinite(x.l) && std::isfinite(x.r) && std::abs(x.l) < 1 && std::abs(x.r) < 1,
                       "invalid output");
                power += x.l * x.l;
                stereo += std::abs(x.l - x.r);
            }
            expect(power > .001 && stereo > .001, "missing stereo return");
            e.reset();
            expect(e.active() == 0 && std::abs(e.tick().l) < 1e-5, "reset");
        }
    }
    e.prepare(48000);
    for (int i = 0; i < 128; i++)
        e.note(i, true);
    expect(e.active() == ((uint64_t(1) << 49) - 1), "manual range");
    for (int i = 0; i < 5000; i++) {
        auto x = e.tick();
        expect(std::abs(x.l) <= 1, "headroom");
    }
    e.cc(120, 0);
    expect(!e.active(), "panic");
    for (int i = 0; i < bankSize; i++) {
        auto p = factory(i);
        for (int j = 0; j < Count; j++)
            expect(p[j] >= spec[j].lo && p[j] <= spec[j].hi, "factory range");
    }
    auto envPatch = defaults();
    envPatch[AttackMs] = 100;
    envPatch[DecayMs] = 200;
    envPatch[SustainPct] = 25;
    envPatch[ReleaseMs] = 400;
    Contour envelope;
    envelope.enter(Contour::rising);
    auto run = [&](int samples, bool gate) {
        while (samples-- > 0)
            envelope.advance(gate, 1000.f / 48000, envPatch);
        return envelope.level;
    };
    expect(std::abs(run(2400, true) - .5f) < .001f, "attack midpoint");
    expect(std::abs(run(2400, true) - 1) < .001f, "attack peak");
    expect(std::abs(run(9602, true) - .25f) < .001f, "decay endpoint");
    expect(std::abs(run(9600, false) - .125f) < .001f, "release midpoint");
    envelope.enter(Contour::rising);
    expect(std::abs(run(1, true) - .125f) < .001f, "retrigger step");
    expect(run(19202, false) == 0, "release silence");
    auto dry = factory(1);
    dry[Contact] = dry[Age] = 0;
    for (int i = Vox1; i <= Vox5; i++)
        dry[i] = 0;
    for (int stop = Vox1; stop <= Vox5; stop++) {
        auto setup = dry;
        setup[stop] = 1;
        float ref[4096]{};
        double difference = 0;
        for (int bank = 0; bank <= 1; bank++) {
            setup[Model] = float(bank);
            e.prepare(48000, setup);
            e.note(60, true);
            double rms = 0;
            for (float &sample : ref) {
                float v = e.tick().l;
                rms += v * v;
                if (bank == 0)
                    sample = v;
                else
                    difference += std::abs(sample - v);
            }
            expect(rms > .00001, "silent timbre");
        }
        expect(difference > .1, "identical model voicing");
    }
    auto modPatch = factory(1);
    modPatch[EnvOn] = 1;
    modPatch[Model] = 1;
    modPatch[SustainPct] = 0;
    modPatch[AttackMs] = modPatch[DecayMs] = 1;
    modPatch[ReleaseMs] = 200;
    e.prepare(48000, modPatch);
    e.note(64, true);
    for (int i = 0; i < 5000; i++)
        e.tick();
    expect(std::abs(e.tick().l) < .00001f, "zero sustain");
    e.note(64, true);
    float peak = 0;
    for (int i = 0; i < 240; i++)
        peak = std::max(peak, std::abs(e.tick().l));
    expect(peak > .001f, "zero sustain retrigger");
    modPatch[SustainPct] = 85;
    for (int shape = 0; shape < 5; shape++) {
        modPatch[LfoShape] = float(shape);
        modPatch[LfoSync] = 3;
        modPatch[EnvDestA] = 2;
        modPatch[EnvAmtA] = -38;
        modPatch[EnvDestB] = 3;
        modPatch[EnvAmtB] = 33;
        modPatch[LfoDestA] = 1;
        modPatch[LfoAmtA] = 100;
        modPatch[LfoDestB] = 4;
        modPatch[LfoAmtB] = -80;
        modPatch[Reverbeo] = 1;
        e.prepare(44100, modPatch);
        e.tempo(135);
        for (int n = 36; n <= 84; n++)
            e.note(n, true);
        for (int i = 0; i < 44100; i++) {
            if (i == 22050)
                e.cc(123, 0);
            float sample = e.tick().l;
            expect(std::isfinite(sample) && std::abs(sample) < 1, "modulation stability");
        }
    }
    std::cout << "Engine checks passed.\n";
}
