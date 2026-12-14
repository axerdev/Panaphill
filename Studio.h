#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "PanelFont.h"
#include "ConsoleArt.h"
namespace studio {
using namespace juce;
using R = Rectangle<float>;
using Pt = Point<float>;
using C = Colour;
inline C gray(uint8_t v) { return C(v, v, v); }
inline const C white = gray(255), paper = gray(239), highlight = gray(250), dim = gray(190), ink = gray(25);
struct Roboto {
    Typeface::Ptr face =
        Typeface::createSystemTypefaceFor(PanelFont::RobotoBlack_ttf, PanelFont::RobotoBlack_ttfSize);
};
inline Font blackFont(float size) {
    return Font(FontOptions(SharedResourcePointer<Roboto>()->face).withHeight(size));
}
inline void rect(Graphics &g, R r, C color, float radius = 0) {
    g.setColour(color);
    if (radius)
        g.fillRoundedRectangle(r, radius);
    else
        g.fillRect(r);
}
inline void grad(Graphics &g, R r, C a, C b, float radius = 0, bool sideways = false) {
    g.setGradientFill(ColourGradient(a, r.getX(), r.getY(), b, sideways ? r.getRight() : r.getX(),
                                     sideways ? r.getY() : r.getBottom(), false));
    if (radius)
        g.fillRoundedRectangle(r, radius);
    else
        g.fillRect(r);
}
inline void line(Graphics &g, float x, float y, float a, float b, C c, float w = 1) {
    g.setColour(c);
    g.drawLine(x, y, a, b, w);
}
inline void label(Graphics &g, String s, R r, float size, C color, int align = Justification::centred,
                  float tracking = 0.f) {
    g.setFont(blackFont(size).withExtraKerningFactor(tracking));
    g.setColour(color);
    g.drawText(s, r, align, true);
}
inline void dot(Graphics &g, float x, float y, float r, C c) {
    g.setColour(c);
    g.fillEllipse(x - r, y - r, 2 * r, 2 * r);
}
inline void glow(Graphics &g, float x, float y, float r, C c) {
    g.setGradientFill(ColourGradient(c, x, y, c.withAlpha(0.f), x + r, y, true));
    g.fillEllipse(x - r, y - r, 2 * r, 2 * r);
}
inline Path poly(std::initializer_list<Pt> pts) {
    Path p;
    p.startNewSubPath(*pts.begin());
    for (auto it = pts.begin() + 1; it != pts.end(); ++it)
        p.lineTo(*it);
    p.closeSubPath();
    return p;
}
inline void fill(Graphics &g, Path p, C c) {
    g.setColour(c);
    g.fillPath(p);
}
inline void shade(Graphics &g, R r, float radius) {
    for (int i = 14; i > 0; --i)
        rect(g, r.expanded(float(i)).translated(2, 8), Colours::black.withAlpha(.036f), radius + i);
}
// Colour belongs to the physical instrument, including its preview in the browser.
inline C rgb(unsigned v) { return C(0xff000000u | v); }
inline const C cream = rgb(0xffeed1), coral = rgb(0xff8a54), mint = rgb(0x99e2be);
inline void screw(Graphics &g, float x, float y) {
    dot(g, x, y + 1, 3.8f, Colours::black.withAlpha(.4f));
    dot(g, x, y, 3.3f, rgb(0xb4a494));
    line(g, x - 2, y + 1, x + 2, y - 1, rgb(0x443832), 1.2f);
}
inline void studioRoom(Graphics &g) {
    // Keep the studio floor anchored to the meter strip and crop excess ceiling.
    auto stage = ImageFileFormat::loadFrom(ConsoleArt::Spotlight_png, ConsoleArt::Spotlight_pngSize);
    g.setImageResamplingQuality(Graphics::highResamplingQuality);
    g.drawImage(stage, R(0, 78, 1240, 511), RectanglePlacement::fillDestination | RectanglePlacement::yBottom | RectanglePlacement::xMid);
    // Short patch cables and moulded jack boots.
    for (float x : {723.f, 921.f, 1234.f}) {
        Path cable;
        // Andaz has its real side jacks above the neighbouring devices' sockets.
        if (x == 723.f) {
            cable.startNewSubPath(697, 372);
            cable.cubicTo(725, 366, 701, 540, 736, 540);
            cable.cubicTo(764, 540, 692, 314, 724, 314);
        } else if (x == 921.f) {
            cable.startNewSubPath(928, 314);
            cable.cubicTo(951, 314, 885, 540, 934, 540);
            cable.cubicTo(965, 540, 912, 390, 944, 390);
        } else {
            cable.startNewSubPath(x - 21, 390);
            cable.cubicTo(x - 3, 390, x - 30, 543, x + 14, 540);
            cable.cubicTo(x + 37, 537, x - 3, 369, x + 27, 363);
        }
        for (int i = 0; i < 2; i++) {
            g.setColour(rgb(i ? 0x2a2523 : 0x100d0d));
            g.strokePath(cable, PathStrokeType(i ? 5.f : 10.f));
        }
        if (x == 723.f) {
            grad(g, {681, 360, 34, 17}, rgb(0x918377), rgb(0x141519), 3);
            grad(g, {710, 305, 14, 18}, rgb(0x706b67), rgb(0x121010), 4);
        } else if (x == 921.f) {
            grad(g, {923, 382, 22, 16}, rgb(0x918377), rgb(0x141519), 3);
            grad(g, {928, 305, 12, 18}, rgb(0x706b67), rgb(0x121010), 4);
        } else {
            grad(g, {x - 22, 382, 42, 16}, rgb(0x918377), rgb(0x141519), 3);
        }
    }
    // Contact shadow and feet beneath the rendered cabinet.
    shade(g, {31, 327, 669, 145}, 9);
    for (float x : {67.f, 617.f})
        rect(g, {x, 470, 48, 9}, rgb(0x0a0909), 3);
}

// The outer lip, bevel and recessed fields use integer coordinates at 100%.
inline void plate(Graphics &g, R r, int top, int bottom, bool recessed = false) {
    rect(g, r, gray(recessed ? 15 : 40));
    r = r.reduced(1);
    grad(g, r, gray(uint8_t(top)), gray(uint8_t(bottom)));
    rect(g, r.withHeight(1), recessed ? gray(28) : white.withAlpha(.22f));
    rect(g, r.withTop(r.getBottom() - 1), recessed ? white.withAlpha(.09f) : ink.withAlpha(.4f));
}
inline void arrow(Graphics &g, float x, float y, int dir, C c, float size = 5) {
    Path p;
    p.startNewSubPath(-size, -size * .52f);
    p.lineTo(0, size * .52f);
    p.lineTo(size, -size * .52f);
    g.setColour(c);
    g.strokePath(p, PathStrokeType(2.4f),
                 AffineTransform::rotation(dir * MathConstants<float>::halfPi).translated(x, y));
}
inline void star(Graphics &g, Pt centre, bool selected, C c) {
    Path p;
    p.addStar(centre, 5, 5.f, 10.5f);
    g.setColour(gray(23));
    g.strokePath(p, PathStrokeType(3.2f));
    g.setColour(selected ? white : c);
    if (selected)
        g.fillPath(p);
    else
        g.strokePath(p, PathStrokeType(1.6f));
}
inline void cross(Graphics &g, Pt pos, C c) {
    for (float dy : {-6.f, 6.f})
        line(g, pos.x - 6, pos.y - dy, pos.x + 6, pos.y + dy, c, 2.7f);
}
// The white artwork is the die. Cache the recess, inner shadow and lower metal lip
// at three times the nominal toolbar size, shared by every editor.
struct StampedMark {
    Image plateImage{Image::ARGB, 672, 168, true};
    StampedMark() {
        auto source = ImageFileFormat::loadFrom(ConsoleArt::PanaphillMark_png,
                                                ConsoleArt::PanaphillMark_pngSize);
        if (!source.isValid())
            return;
        auto die = source.getClippedImage({48, 80, 1632, 408});
        Image mask(Image::SingleChannel, die.getWidth(), die.getHeight(), false);
        {
            Image::BitmapData input(die, Image::BitmapData::readOnly);
            Image::BitmapData output(mask, Image::BitmapData::writeOnly);
            for (int y = 0; y < input.height; ++y) {
                auto *row = output.getLinePointer(y);
                for (int x = 0; x < input.width; ++x) {
                    const auto pixel = input.getPixelColour(x, y);
                    row[x] = uint8_t(jlimit(0, 255, (pixel.getRed() * pixel.getAlpha() / 255 - 125) * 3));
                }
            }
        }
        mask = mask.rescaled(672, 168, Graphics::highResamplingQuality);
        Image::BitmapData pixels(mask, Image::BitmapData::readOnly);
        Image::BitmapData out(plateImage, Image::BitmapData::writeOnly);
        auto coverage = [&](int x, int y) {
            return pixels.getLinePointer(jlimit(0, 167, y))[jlimit(0, 671, x)] / 255.f;
        };
        for (int y = 0; y < out.height; ++y) {
            for (int x = 0; x < out.width; ++x) {
                float depth = coverage(x, y);
                float above = coverage(x - 1, y - 3);
                float below = coverage(x + 1, y + 3);
                float light = jmax(0.f, above - depth);
                float shadow = jmax(0.f, below - depth);
                float alpha = depth + .64f * light + .44f * shadow;
                if (alpha <= 0) continue;
                float floor = 10 + 25 * above + 17 * y / 168.f;
                float grey = (depth * floor + .64f * light * 235) / alpha;
                out.setPixelColour(x, y, gray(uint8_t(grey)).withAlpha(jmin(1.f, alpha)));
            }
        }
    }
    void draw(Graphics &g, R bounds) const {
        Graphics::ScopedSaveState save(g);
        g.setImageResamplingQuality(Graphics::highResamplingQuality);
        g.drawImage(plateImage, bounds);
    }
};
inline void divider(Graphics &g, float x, float y, float height) {
    rect(g, {x, y, 1, height}, gray(21));
    rect(g, {x + 1, y, 1, height}, white.withAlpha(.15f));
}
inline void strip(Graphics &g, R r) {
    grad(g, r, gray(86), gray(56));
    rect(g, r.withHeight(1), gray(161));
    rect(g, r.withY(r.getBottom() - 3).withHeight(3), gray(23));
    rect(g, r.withY(r.getBottom() - 4).withHeight(1), gray(119));
}

} // namespace studio
