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
    std::cout << "Engine checks passed.\n";
}
