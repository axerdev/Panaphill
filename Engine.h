#pragma once
#include "Modulation.h"
#include <cstdint>
namespace pan {
struct Filter {
    // Topology-preserving state-variable filter, evaluated on the summed bus.
    float a = 0, b = 0, c = 0, k = 0, z1 = 0, z2 = 0;
    void init(float f, float q, float rate) {
        float g = std::tan(.5f * tau * f / rate);
        k = 1 / q;
        a = 1 / (1 + g * (g + k));
        b = g * a;
        c = g * b;
        z1 = z2 = 0;
    }
    void reset() { z1 = z2 = 0; }
    struct Output {
        float lo, bp, hi;
    };
    Output run(float x) {
        float v = x - z2, h = a * z1 + b * v, l = z2 + b * z1 + c * v;
        z1 = 2 * h - z1;
        z2 = 2 * l - z2;
        return {l, h, x - k * h - l};
    }
};
class Engine {
    float sr = 48000;
    // The accumulator is stored at the lowest divider tap. Multiplication by
    // powers of two recovers the upper stages without cumulative octave error.
    double ph[12]{}, step[12]{};
    float drift[12]{}, lfo = 0, bend = 0, wheel = 0, pedal = 1, expr = 1;
    struct Key {
        bool down = false, sustain = false, listed = false;
        Contour adsr;
        float envelope = 0;
    };
    Key keys[49]{};
    Modulation mod;
    float bpm = 120, contourPeak = 0;
    bool sustain = false;
    int live[49]{}, nLive = 0;
    float attack = 0, release = 0, slew = 0, clickFade = 0, click = 0, air = 0;
    uint32_t random = 1;
    Filter v1, v2, v3, v4a, v4b, v5a, v5b, bass;
    Filter covered, bright, fill, soloA, soloB, mixA, mixB;
    LP high, dc, noise;
    SpringTank tank;
    Andaz fuzz;
    Vitalis space;
    Patch target = defaults(), p = defaults();
    float trim = 1, trimTarget = 1, dcRate = 0, noiseRate = 0;
    int clock = 0;
    static float wave(float x, float dt) {
        // RC charge curvature with a zero-mean correction and a polynomial
        // BLEP on the rapid discharge edge.
        float y = 2 * x - 1 + .37f * (x * (1 - x) - 1.f / 6);
        if (x < dt) {
            float u = 1 - x / dt;
            y += u * u;
        } else if (x > 1 - dt) {
            float u = 1 + (x - 1) / dt;
            y -= u * u;
        }
        return y;
    }
    float tap(int n, float factor) const {
        int pc = n % 12, ratio = 1 << (n / 12);
        double x = ph[pc] * ratio;
        return wave(float(x - int(x)), float(step[pc] * ratio * factor));
    }
    void edge() {
        random = 1664525u * random + 1013904223u;
        click += float(int(random >> 16) - 32768) / 32768.f;
    }
    static float safe(float a) {
        float x = std::abs(a);
        return x < .85f ? a : std::copysign(.85f + .14f * std::tanh((x - .85f) / .14f), a);
    }

  public:
    void prepare(double rate, const Patch &initial = defaults()) {
        sr = float(rate);
        attack = coeff(148, sr);
        release = coeff(62, sr);
        slew = coeff(25, sr);
        clickFade = 1 - coeff(204, sr);
        air = coeff(7600, sr);
        dcRate = coeff(22, sr);
        noiseRate = coeff(2300, sr);
        for (int i = 0; i < 12; ++i) {
            step[i] = 440.0 * std::exp2((i - 33) / 12.0) / rate;
            ph[i] = std::fmod(.317 + .61803398875 * i, 1.);
        }
        v1.init(570, .72f, sr);
        v2.init(1760, .68f, sr);
        v3.init(1650, .66f, sr);
        v4a.init(770, 2.1f, sr);
        v4b.init(1260, 2.55f, sr);
        v5a.init(2350, 1.8f, sr);
        v5b.init(3580, 1.6f, sr);
        // Alternative AG7500 tone filters. Frequencies are listening choices.
        covered.init(445, .86f, sr);
        bright.init(2150, .76f, sr);
        fill.init(1960, .77f, sr);
        soloA.init(660, 2.45f, sr);
        soloB.init(1410, 2.8f, sr);
        mixA.init(1970, 2.05f, sr);
        mixB.init(3350, 1.65f, sr);
        bass.init(575, .72f, sr);
        tank.init(sr);
        fuzz.init(sr);
        space.init(sr);
        p = initial;
        setPatch(p);
        trim = trimTarget;
        reset();
        lfo = 0;
        random = 1;
        wheel = bend = 0;
        expr = pedal = 1;
    }
    void reset() {
        for (auto &k : keys)
            k = {};
        mod = {};
        contourPeak = 0;
        nLive = clock = 0;
        click = 0;
        sustain = false;
        high = dc = noise = {};
        for (auto *f : {&v1, &v2, &v3, &v4a, &v4b, &v5a, &v5b, &bass, &covered, &bright, &fill, &soloA,
                        &soloB, &mixA, &mixB})
            f->reset();
        tank.clear();
        space.clear();
        fuzz.init(sr);
    }
    void tempo(double rate) { bpm = std::isfinite(rate) && rate > 0 ? float(std::min(rate, 999.0)) : 120.f; }
    void setPatch(const Patch &next) {
        target = next;
        trimTarget = target[OrganPower] < .5f || target[Master] <= -59.99f ? 0 : db(target[Master]);
        for (int i = 0; i < 12; ++i)
            drift[i] = std::sin(i * 4.77f + .31f) * .000028f * target[Age];
    }
    void note(int midi, bool on) {
        if (midi < 36 || midi > 84)
            return;
        auto &k = keys[midi - 36];
        if (on) {
            if (!k.listed) {
                live[nLive++] = midi - 36;
                k.listed = true;
            }
            k.adsr.enter(Contour::rising);
            k.down = true;
            k.sustain = false;
            edge();
        } else if (k.down) {
            k.down = false;
            k.sustain = sustain;
            if (!sustain)
                edge();
        }
    }
    void pitch(int value) { bend = (value - 8192) * (200.f / 8192.f); }
    void cc(int c, int val) {
        if (c == 11)
            pedal = val / 127.f;
        if (c == 1)
            wheel = val / 127.f;
        if (c == 64 || c == 121) {
            sustain = c == 64 && val >= 64;
            if (!sustain)
                for (auto &k : keys)
                    k.sustain = false;
        }
        if (c == 121) {
            bend = wheel = 0;
            pedal = 1;
        }
        if (c == 120)
            reset();
        if (c == 123) {
            for (auto &k : keys)
                k.down = k.sustain = false;
            sustain = false;
        }
    }
    uint64_t active() const {
        uint64_t bits = 0;
        for (int i = 0; i < 49; i++)
            if (keys[i].down || keys[i].sustain)
                bits |= uint64_t(1) << i;
        return bits;
    }
    Stereo tick() {
        for (int i = 0; i < Count; ++i)
            p[i] += slew * (target[i] - p[i]);
        expr += slew * (pedal - expr);
        trim += slew * (trimTarget - trim);
        if ((clock++ & 31) == 0) {
            fuzz.control(p, sr);
            auto fx = p;
            fx[Mode] = target[Mode];
            space.control(fx);
        }
        if (clock == 65536)
            clock = 0;
        lfo += p[Rate] / sr;
        if (lfo >= 1)
            lfo -= 1;
        mod.advance(p, target, contourPeak, sr, bpm, 2 * slew);
        contourPeak = 0;
        float cents =
            p[Tune] + 100 * mod.pitch + bend + (p[Vibrato] * p[Depth] + wheel * 26) * std::sin(tau * lfo);
        float speed = std::exp2(cents / 1200);
        for (int i = 0; i < 12; i++) {
            ph[i] += step[i] * (speed + drift[i]);
            if (ph[i] >= 1)
                ph[i] -= 1;
        }
        float e = 0, f = 0, t = 0, low = 0;
        const int manual = int(target[Manual]);
        // Chord contacts use close inversions; -1 is an unused contact.
        static constexpr int chords[17][5] = {
            {0, 4, 7, -1, -1},  {1, 4, 7, 9, -1},  {2, 5, 9, -1, -1},  {3, 7, 10, -1, -1}, {4, 7, 11, -1, -1},
            {5, 9, 12, -1, -1}, {2, 6, 9, -1, -1}, {2, 7, 11, -1, -1}, {2, 4, 8, 11, -1},  {4, 9, 12, -1, -1},
            {2, 5, 10, -1, -1}, {2, 5, 7, 11, -1}, {0, 3, 7, -1, -1},  {1, 3, 6, 9, 11},   {2, 7, 10, -1, -1},
            {3, 5, 9, 12, -1},  {0, 4, 7, 10, -1}};
        for (int j = 0; j < nLive;) {
            int i = live[j];
            auto &k = keys[i];
            if (k.down || k.sustain)
                k.envelope += attack * (1 - k.envelope);
            else
                k.envelope *= 1 - release;
            float env = k.adsr.advance(k.down || k.sustain, 1000.f / sr, p);
            contourPeak = std::max(contourPeak, env);
            if (!k.down && !k.sustain && k.envelope < .00001f &&
                (env == 0 ||
                 (p[EnvOn] < .00001f && std::abs(p[EnvAmtA]) < .00001f && std::abs(p[EnvAmtB]) < .00001f))) {
                k = {};
                live[j] = live[--nLive];
                continue;
            }
            ++j;
            float v = k.envelope + p[EnvOn] * (env - k.envelope);
            if (manual && i < 17) {
                if (manual == 1)
                    low += v * (tap(i + 12, speed) + .48f * tap(i + 24, speed));
                else
                    for (int n : chords[i])
                        if (n >= 0)
                            low += v * .57f * (tap(n + 12, speed) + .3f * tap(n + 24, speed));
            } else {
                e += v * tap(i, speed);
                f += v * tap(i + 12, speed);
                t += v * tap(i + 24, speed);
            }
        }
        float bus = e * p[Eight] + .68f * f * p[Four] + .43f * t * p[Two];
        float reg = v1.run(bus).lo * p[Vox1] + v2.run(bus).lo * .82f * p[Vox2];
        reg += v3.run(t).hi * p[Vox3] * .49f;
        reg += (v4a.run(bus).bp * .43f + v4b.run(bus).bp * .31f + bus * .08f) * p[Vox4];
        reg += (v5a.run(bus).bp * .56f + v5b.run(bus).bp * .65f + bus * .12f) * p[Vox5];
        float voices = p[Vox1] + p[Vox2] + p[Vox3] + p[Vox4] + p[Vox5];
        // Keep both banks warm for click-free changes during sustained chords.
        float altBus = e * p[Eight] + .78f * f * p[Four] + .55f * t * p[Two];
        float alt = covered.run(altBus).lo * p[Vox1] + bright.run(altBus).lo * .78f * p[Vox2];
        alt += fill.run(t).hi * p[Vox3] * .56f;
        alt += (soloA.run(altBus).bp * .35f + soloB.run(altBus).bp * .34f + altBus * .06f) * p[Vox4];
        alt += (mixA.run(altBus).bp * .47f + mixB.run(altBus).bp * .63f + altBus * .16f) * p[Vox5];
        reg += (alt - reg) * p[Model];
        reg /= 1 + .37f * std::max(0.f, voices - 1.f);
        float left = bass.run(low).lo;
        float mix =
            manual ? reg * std::min(1.f, (100 - p[Balance]) * .02f) + left * std::min(1.f, p[Balance] * .02f)
                   : reg;
        random = random * 1664525u + 1013904223u;
        float contact = click * (float(int(random >> 16) - 32768) / 32768.f);
        click *= clickFade;
        float gate = std::min(1.f, voices) * std::min(1.f, p[Eight] + p[Four] + p[Two] + p[Vox3]);
        mix += (contact - noise.run(contact, noiseRate)) * (1 - p[EnvOn]) * p[Contact] * .004f *
               (manual ? 1 : gate);
        float cutoff = std::abs(mod.tone) < .00001f
                           ? air
                           : coeff(std::clamp(7600.f * std::exp2(4 * mod.tone), 45.f, .46f * sr), sr);
        float x = high.run(mix, cutoff) * .202f;
        x = .84f * (std::tanh(x + .09f) - .089757785f);
        x = (x - dc.run(x, dcRate)) * expr * (p[Expression] * .01f);
        x *= std::clamp(1.f + mod.level, 0.f, 2.f);
        float wet = tank.tick(x) * std::clamp(p[Spring] + 100 * mod.spring, 0.f, 100.f) * .014f * p[Reverbeo];
        float dry = x + wet;
        float mono = dry + p[FuzzOn] * (fuzz.tick(dry) - dry);
        Stereo tail = space.tick(mono * p[SpaceOn], target[Freeze] > .5f && target[SpaceOn] > .5f);
        float blend = p[SpaceOn] * p[Blend] * .01f;
        Stereo result{mono * (1 - blend) + tail.l * blend, mono * (1 - blend) + tail.r * blend};
        if (target[Output] == 1)
            result.l = result.r = .5f * (result.l + result.r);
        if (target[Output] == 2)
            result = {x, wet};
        return {safe(result.l * trim), safe(result.r * trim)};
    }
};
} // namespace pan
