#pragma once
#include "Controls.h"
#include <vector>
namespace pan {
constexpr float tau = 6.28318530718f;
inline float coeff(float hz, float sr) { return 1.f - std::exp(-tau * hz / sr); }
inline float db(float x) { return std::pow(10.f, x * .05f); }
struct LP {
    float z = 0;
    float run(float x, float a) { return z += a * (x - z); }
};
struct Line {
    std::vector<float> data;
    int pos = 0;
    void init(int size) {
        data.assign(std::max(4, size + 3), 0.f);
        pos = 0;
    }
    void clear() {
        std::fill(data.begin(), data.end(), 0.f);
        pos = 0;
    }
    float tap(int delay) const {
        int p = pos - delay;
        if (p < 0)
            p += int(data.size());
        return data[size_t(p)];
    }
    float read(float delay) const {
        int n = (int)delay;
        float a = tap(n);
        return a + (delay - n) * (tap(n + 1) - a);
    }
    void push(float x) {
        data[pos] = x;
        if (++pos == (int)data.size())
            pos = 0;
    }
};
struct Diffuser {
    Line delay;
    int d = 1;
    void init(float ms, float sr) {
        d = int(.001f * sr * ms + .5f);
        delay.init(d);
    }
    float tick(float x, float k) {
        float v = delay.tap(d) - x * k;
        delay.push(x + k * v);
        return v;
    }
};
// Cascaded first order all-passes spread a sharp attack into a spring-like chirp.
template <int N> struct Dispersion {
    float memory[N]{};
    float tick(float x, float k) {
        for (float &z : memory) {
            float y = z - k * x;
            z = x + k * y;
            x = y;
        }
        return x;
    }
};
class SpringTank {
    Line loops[2];
    int d[2]{};
    Dispersion<32> ap[2];
    LP low[2], dc;
    float h = 0, l = 0, feedback[2]{};

  public:
    void init(float sr) {
        h = coeff(135, sr);
        l = coeff(4200, sr);
        dc = {};
        for (int i = 0; i < 2; ++i) {
            d[i] = int(sr * (i ? .04751f : .03479f));
            loops[i].init(d[i]);
            ap[i] = {};
            low[i] = {};
            feedback[i] = std::pow(.001f, d[i] / (sr * 2.f));
        }
    }
    void clear() {
        for (auto &line : loops)
            line.clear();
        for (auto &a : ap)
            a = {};
        for (auto &f : low)
            f = {};
        dc = {};
    }
    float tick(float x) {
        x -= dc.run(x, h);
        float a = loops[0].tap(d[0]), b = loops[1].tap(d[1]);
        float s = low[0].run(ap[0].tick(x * .49f + (a * .92f + b * .392f) * feedback[0], .72f), l);
        float t = low[1].run(ap[1].tick(x * .46f + (b * .92f - a * .392f) * feedback[1], .63f), l);
        loops[0].push(s);
        loops[1].push(t);
        return (a + b) * .71f;
    }
};
// Asymmetric two-stage common-emitter approximation. Input coupling, emitter
// feedback and the post-stage/DC filters keep chord dynamics in the drive.
struct Andaz {
    float last = 0, feed = 0, hp = 0, dc = 0, anti = 0, fb = 0, gain = 1, lp = .5f, vol = 1, returnGain = 0;
    LP in, out, colour, emitter, aa[3];
    void init(float sr) {
        *this = {};
        hp = coeff(42, sr);
        dc = coeff(24, sr);
        anti = coeff(.39f * sr, 4 * sr);
        fb = coeff(2100, 4 * sr);
    }
    void control(const Patch &p, float sr) {
        float amount = p[Drive] * .01f;
        gain = 2.4f + 36 * amount * amount;
        returnGain = .14f - .125f * amount;
        lp = coeff(450.f * std::pow(25.f, p[Tone] * .01f), sr);
        vol = .44f * db(p[Level]);
    }
    float tick(float x) {
        x -= in.run(x, hp);
        float sum = 0;
        for (int i = 1; i <= 4; ++i) {
            float u = last + (x - last) * (.25f * i);
            float first = std::tanh(.16f - gain * (u - feed * returnGain)) - .1586485f;
            float v = std::tanh(-.33f - 2.85f * first) + .31852078f;
            feed = emitter.run(v, fb);
            for (auto &f : aa)
                v = f.run(v, anti);
            sum += v * .25f;
        }
        last = x;
        return colour.run(sum - out.run(sum, dc), lp) * vol;
    }
};
struct Stereo {
    float l = 0, r = 0;
};
class Vitalis {
    // Orthogonal eight-line feedback network. Feedback magnitudes are derived
    // from each path length so the decay setting is independent of sample rate.
    Line pre, rev, fdn[8], flange;
    Diffuser diff[4];
    Dispersion<12> wire[8];
    LP hi[8], bass[8], inputLo, inputHi, echoLo, echoHi;
    int d[8]{}, mode = -1;
    float gain[8]{}, sr = 48000, slow = 0, delay = 1, phase = 0, grain = 0;
    float low = 0, cut = 0, top = 0, bot = 0, fb = 0, hold = 0, smear = 0, span = 1;
    float preTap = 1, preOld = 1, fade = 1, change = 0;

  public:
    void init(float rate) {
        sr = rate;
        slow = coeff(65, sr);
        change = 1.f / (.021f * sr);
        pre.init(int(2.01f * sr));
        rev.init(int(2.05f * sr));
        flange.init(int(.03f * sr));
        const float ms[]{3.13f, 5.21f, 8.29f, 13.07f};
        for (int i = 0; i < 4; i++)
            diff[i].init(ms[i], sr);
        for (auto &line : fdn)
            line.init(int(sr * .11f));
        clear();
    }
    void clear() {
        for (auto &l : fdn)
            l.clear();
        for (auto &a : diff)
            a.delay.clear();
        for (auto &w : wire)
            w = {};
        for (auto &v : hi)
            v = {};
        for (auto &v : bass)
            v = {};
        pre.clear();
        rev.clear();
        flange.clear();
        phase = grain = hold = 0;
        inputLo = inputHi = echoLo = echoHi = {};
        mode = -1;
        fade = 1;
    }
    void control(const Patch &p) {
        int next = int(p[Mode] + .5f);
        const float scale[]{.77f, .97f, 1.35f, .48f, .72f, .91f, 1.f, .55f};
        const float times[]{21.17f, 25.79f, 29.03f, 34.31f, 39.83f, 44.47f, 50.53f, 57.29f};
        float tone = p[Damping] * .01f;
        float rt = std::max(.08f, p[Time]);
        delay = std::clamp(p[Predelay] * .001f * sr, 1.f, 2.f * sr);
        if (mode < 0)
            preOld = preTap = delay;
        if (fade >= 1 && std::abs(delay - preTap) > .01f) {
            preOld = preTap;
            preTap = delay;
            fade = 0;
        }
        mode = next;
        top = coeff(900 * std::pow(18.f, tone), sr);
        bot = coeff(28 + 1200 * std::max(0.f, tone - .58f), sr);
        low = coeff(38, sr);
        cut = coeff((mode < 2 ? 1450 : 2100) * std::pow(6.5f, tone), sr);
        fb = p[Feedback] * .01f;
        smear = std::min(1.f, p[Time] * .23f);
        span = sr * std::min(.99f, .08f + .115f * p[Time]);
        for (int i = 0; i < 8; i++) {
            d[i] = int(sr * .001f * times[i] * scale[mode] + .5f) | 1;
            gain[i] = std::pow(.001f, d[i] / (rt * sr));
        }
    }
    Stereo tick(float input, bool freeze) {
        hold += slow * ((freeze ? 1.f : 0.f) - hold);
        const float open = 1 - hold;
        float a = pre.read(preOld), b = pre.read(preTap);
        float echo = a + (b - a) * fade;
        fade = std::min(1.f, fade + change);
        float filtered = echoLo.run(echo, top);
        filtered -= echoHi.run(filtered, bot);
        pre.push(open * (input + fb * filtered) + (mode == 7 ? hold * echo : 0.f));
        float dryEcho = echo;
        float source = (preTap <= 1.f && fade == 1 && mode != 7) ? input : echo;
        source = inputLo.run(source, top);
        source -= inputHi.run(source, bot);
        if (mode == 5) {
            // Two overlapping heads, each travelling backwards at unity speed.
            rev.push(source);
            grain += 1.f / span;
            if (grain >= 1)
                grain -= 1;
            float other = grain < .5f ? grain + .5f : grain - .5f;
            float w = .5f - .5f * std::cos(tau * grain);
            source = rev.read(1 + 2 * grain * span) * w + rev.read(1 + 2 * other * span) * (1 - w);
        }
        for (int i = 0; i < 4; i++)
            source = diff[i].tick(source, mode == 4 ? .71f : (i % 2 ? .54f : .6f));
        float value[8], sum = 0;
        for (int i = 0; i < 8; i++) {
            float v = fdn[i].tap(d[i]);
            value[i] = v;
            sum += v;
        }
        for (int i = 0; i < 8; i++) {
            float v = value[i] - sum * .25f;
            float f = hi[i].run(v, cut);
            f -= bass[i].run(f, low);
            if (mode < 2)
                f = wire[i].tick(f, (mode == 0 ? .58f : .76f) - .017f * i);
            float u = v * hold + open * (gain[i] * f + source * (i % 3 == 0 ? -.39f : .39f));
            fdn[i].push(std::clamp(u, -4.f, 4.f));
        }
        float l =
            (value[0] + value[1] - value[2] + value[3] - value[4] - value[5] + value[6] - value[7]) * .44f;
        float r =
            (value[0] - value[1] + value[2] + value[3] + value[4] - value[5] - value[6] - value[7]) * .44f;
        if (mode == 6) {
            phase += .21f / sr;
            if (phase >= 1)
                phase -= 1;
            float mod = std::sin(tau * phase) * .0027f;
            flange.push(.5f * (l + r));
            l += flange.read((.004f + mod) * sr) * .8f;
            r += flange.read((.004f - mod) * sr) * .8f;
        }
        if (mode == 7)
            return {dryEcho * .83f + smear * l, dryEcho * .83f + smear * r};
        if (mode == 5) {
            l += source * open * .42f;
            r += source * open * .42f;
        }
        return {l, r};
    }
};
} // namespace pan
