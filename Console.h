#pragma once
#include "ConsoleArt.h"
#include "Controls.h"
#include "Studio.h"

// Coordinates are in the 2304 x 864 player camera exported by Tools/render_console.py.
// Keep both views, the key masks and pointer picking in the same projection.
namespace console_ui {
using namespace juce;
using namespace studio;
using namespace pan;

struct View {
    float scale, cx, cy;
    explicit View(bool large)
        : scale(large ? .52f : .314f), cx(large ? 620.f : 365.f), cy(large ? 337.f : 350.f) {}
    R box(float x, float y, float w, float h) const {
        return {cx + (x - 1152) * scale, cy + (y - 432) * scale, w * scale, h * scale};
    }
    Pt local(Pt p) const { return {(p.x - cx) / scale + 1152, (p.y - cy) / scale + 432}; }
};

struct Images {
    static Image decode(const char *bytes, int size) { return ImageFileFormat::loadFrom(bytes, size); }
    Image body = decode(ConsoleArt::Console_png, ConsoleArt::Console_pngSize);
    Image stops = decode(ConsoleArt::StopsOn_png, ConsoleArt::StopsOn_pngSize);
    // Alternating natural keys allow adjacent keys to travel independently.
    Image keys[2][3] = {{decode(ConsoleArt::Half0_png, ConsoleArt::Half0_pngSize),
                         decode(ConsoleArt::Half1_png, ConsoleArt::Half1_pngSize),
                         decode(ConsoleArt::Half2_png, ConsoleArt::Half2_pngSize)},
                        {decode(ConsoleArt::Down0_png, ConsoleArt::Down0_pngSize),
                         decode(ConsoleArt::Down1_png, ConsoleArt::Down1_pngSize),
                         decode(ConsoleArt::Down2_png, ConsoleArt::Down2_pngSize)}};
    Path mask[49], pick[49];
    int row[49]{};
    Images() {
        int whiteIndex = 0;
        for (int i = 0; i < 49; ++i) {
            if ((0x54a & (1 << (i % 12))) != 0) {
                // Sharps sit off-centre relative to the gaps in the natural keys.
                constexpr float offsets[]{0, -2.25f, 0, 2.25f, 0, 0, -3.15f, 0, 0, 0, 3.15f, 0};
                float mm = (whiteIndex - 14.5f) * 23.28f + offsets[i % 12];
                float back = 1152 + mm * 2.65f, nose = 1152 + mm * 2.77f;
                row[i] = 2;
                pick[i] = poly({{back - 17, 481}, {back + 17, 481}, {nose + 18, 592}, {nose - 18, 592}});
                // Keep the side of the key exposed by a neighbouring natural.
                // Its lower lip belongs to the natural's plate, even in a cluster.
                float shoulder = 1152 + mm * 2.744f;
                mask[i] = poly({{back - 18, 479},
                                {back + 18, 479},
                                {shoulder + 21, 548},
                                {nose + 16, 584},
                                {nose - 16, 584},
                                {shoulder - 21, 548}});
            } else {
                float j = whiteIndex - 14.5f;
                auto edge = [](float v, float pitch) { return 1152 + v * pitch; };
                pick[i] = poly({{edge(j, 61.1f), 503},
                                {edge(j + 1, 61.1f), 503},
                                {edge(j + 1, 67.28f), 653},
                                {edge(j + 1, 66.8f), 721},
                                {edge(j, 66.8f), 721},
                                {edge(j, 67.28f), 653}});
                mask[i] = pick[i];
                row[i] = whiteIndex++ % 2;
            }
        }
    }
    int noteAt(Pt p) const {
        if (p.y < 480 || p.y > 721)
            return -1;
        for (bool sharp : {true, false})
            for (int i = 0; i < 49; ++i)
                if ((row[i] == 2) == sharp && pick[i].contains(p))
                    return 36 + i;
        return -1;
    }
};

inline constexpr int switches[]{Eight, Four, Two, Vox1, Vox2, Vox3, Vox4, Vox5, Vibrato, Reverbeo};
inline constexpr int knobs[]{Spring, Depth, Manual, Output, pan::Expression, Balance};
inline constexpr float dialX[]{1205.49f, 1360.01f, 1514.53f, 1669.05f, 1825.95f, 1981.66f};
inline constexpr int left[]{409, 474, 538, 658, 720, 782, 844, 906, 968, 1030};
inline constexpr int right[]{474, 538, 610, 720, 782, 844, 906, 968, 1030, 1096};

class Console {
    SharedResourcePointer<Images> art;
    Image surface;
    int stops = -1;
    uint64_t halfway = 0, down = 0, paintedHalf = 0, paintedDown = 0;
    std::array<float, 6> angles{};
    static float angle(const Patch &p, int id) {
        if (id == Manual)
            return (p[id] - 1) * 37.f;
        if (id == Output)
            return p[id] == 2 ? 0.f : p[id] * 32.f - 16.f;
        return -150.f + 300.f * (p[id] - spec[id].lo) / (spec[id].hi - spec[id].lo);
    }
    void updateStops(Graphics &g, int mask) {
        g.drawImage(art->body, 285, 306, 829, 154, 285, 306, 829, 154);
        auto replace = [&](int x, int w) { g.drawImage(art->stops, x, 306, w, 154, x - 270, 16, w, 154); };
        if ((mask & 1024) == 0)
            replace(291, 105);
        for (int i = 0; i < 10; ++i)
            if (mask & (1 << i))
                replace(left[i] - (i == 0 || i == 3 ? 10 : 0),
                        right[i] - left[i] + (i == 0 || i == 3 ? 10 : 0));
        stops = mask;
    }
    void updateKeys(Graphics &g) {
        // Restore the keybed, then paint naturals before sharps for correct occlusion.
        g.drawImage(art->body, 154, 470, 1996, 254, 154, 470, 1996, 254);
        for (bool sharp : {false, true}) {
            for (int i = 0; i < 49; ++i) {
                const auto bit = uint64_t(1) << i;
                if (((halfway | down) & bit) == 0 || (art->row[i] == 2) != sharp)
                    continue;
                Graphics::ScopedSaveState save(g);
                g.reduceClipRegion(art->mask[i]);
                g.drawImageAt(art->keys[(down & bit) != 0][art->row[i]], 132, 396);
            }
        }
        paintedHalf = halfway;
        paintedDown = down;
    }

  public:
    int noteAt(Pt p, bool large) const { return art->noteAt(View(large).local(p)); }
    void initialise(uint64_t held) { down = held; }
    bool advance(uint64_t held, uint64_t taps) {
        // At 60 Hz each key passes through the middle pose on both edges.
        auto nextDown = (held & (down | halfway)) | (taps & ~held);
        auto nextHalf = (down ^ held) & ~nextDown & ~halfway;
        bool changed = nextDown != down || nextHalf != halfway;
        down = nextDown;
        halfway = nextHalf;
        return changed;
    }
    void update(const Patch &p) {
        if (surface.isNull())
            surface = art->body.createCopy();
        int mask = p[OrganPower] > .5f ? 1024 : 0;
        for (int i = 0; i < 10; ++i)
            if (p[switches[i]] > .5f)
                mask |= 1 << i;
        if (stops == mask && paintedHalf == halfway && paintedDown == down && dialReady) {
            bool moved = false;
            for (int i = 0; i < 6; ++i)
                moved |= angle(p, knobs[i]) != angles[i];
            if (!moved)
                return;
        }
        Graphics g(surface);
        if (stops != mask)
            updateStops(g, mask);
        if (paintedHalf != halfway || paintedDown != down)
            updateKeys(g);
        for (int i = 0; i < 6; ++i) {
            float a = angle(p, knobs[i]);
            if (a == angles[i] && dialReady)
                continue;
            angles[i] = a;
            int x = roundToInt(dialX[i]) - 40;
            g.drawImage(art->body, x, 368, 80, 87, x, 368, 80, 87);
            // The silver insert is axisymmetric. Its highlight stays fixed as the index turns.
            float rad = degreesToRadians(a);
            float dx = 35.39f * std::sin(rad) + (dialX[i] - 1152) * .00298f * std::cos(rad);
            float dy = -34.08f * std::cos(rad);
            line(g, dialX[i] + dx * .45f, 409.68f + dy * .45f, dialX[i] + dx * .994f, 409.68f + dy * .994f,
                 rgb(0x161311), 5.f);
        }
        dialReady = true;
    }
    void draw(Graphics &g, bool large) const {
        Graphics::ScopedSaveState save(g);
        g.setOpacity(1.f);
        g.setImageResamplingQuality(Graphics::highResamplingQuality);
        g.drawImage(surface, View(large).box(0, 0, 2304, 864));
    }

  private:
    bool dialReady = false;
};
} // namespace console_ui
