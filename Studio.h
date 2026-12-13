#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "PanelFont.h"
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
    grad(g, {0, 0, 1240, 690}, rgb(0x100f10), rgb(0x644232));
    for (int i = 0; i < 42; i++) {
        float x = i * 31.f;
        grad(g, {x, 73, 28, 338}, rgb(0x382820), rgb(0x1b1716), 0, true);
        line(g, x + 1, 78, x + 1, 396, rgb(0x4c382a));
    }
    for (float x : {75.f, 937.f}) {
        grad(g, {x, 95, 230, 260}, rgb(0x211c19), rgb(0x060707), 18);
        for (int i = 0; i < 2; ++i) {
            float y = 145.f + i * 120, r = 42.f + i * 36;
            dot(g, x + 115, y, r, rgb(0x423930));
            dot(g, x + 115, y, r - 3, rgb(0x131213));
            glow(g, x + 115, y, r - 5, rgb(0x554435));
            dot(g, x + 115, y, r * .36f, rgb(0x110f0d));
        }
    }
    rect(g, {337, 79, 505, 235}, rgb(0x0e0e0e), 12);
    grad(g, {345, 85, 489, 215}, rgb(0x332820), rgb(0x191715), 9);
    for (int i = 0; i < 8; i++) {
        float x = 365.f + 62 * i;
        glow(g, x, 110, 24, rgb(0xffac60).withAlpha(.28f));
        dot(g, x, 110, 3.5f, rgb(0xf6c385).withAlpha(.7f));
    }
    glow(g, 418, 34, 296, rgb(0xffab5d).withAlpha(.22f));
    glow(g, 1225, 116, 256, rgb(0xc782ff).withAlpha(.19f));
    grad(g, {0, 317, 1240, 300}, rgb(0x483126), rgb(0x261e1b));
    Random rng(6543);
    for (int i = 0; i < 500; i++) {
        float y = 319 + 278 * rng.nextFloat(), x = 1240 * rng.nextFloat();
        line(g, x, y, x + 15 + 200 * rng.nextFloat(), y - .5f, cream.withAlpha(.032f));
    }
    for (int i = -5; i < 7; i++)
        line(g, 620 + i * 150.f, 317, 620 + i * 228.f, 597, rgb(0x130f10).withAlpha(.43f), 2);
    glow(g, 313, 365, 333, rgb(0xc88549).withAlpha(.35f));
    // Short patch cables and moulded jack boots.
    for (float x : {723.f, 921.f, 1234.f}) {
        Path cable;
        cable.startNewSubPath(x - 26, 372);
        cable.cubicTo(x - 3, 366, x - 30, 543, x + 14, 540);
        cable.cubicTo(x + 37, 537, x - 3, 369, x + 27, 363);
        for (int i = 0; i < 2; i++) {
            g.setColour(rgb(i ? 0x2a2523 : 0x100d0d));
            g.strokePath(cable, PathStrokeType(i ? 5.f : 10.f));
        }
        grad(g, {x - 34, 360, 68, 17}, rgb(0x918377), rgb(0x141519), 3);
    }
    // A tilted console with removable wood, switch plate and key layers.
    shade(g, {39, 170, 660, 321}, 12);
    fill(g,
         poly({{30, 494}, {57, 159}, {92, 136}, {657, 136}, {691, 159}, {718, 494}, {712, 519}, {35, 519}}),
         rgb(0x6a371c));
    fill(g, poly({{57, 160}, {92, 135}, {656, 135}, {691, 160}}), rgb(0xbf8150));
    for (int i = 0; i < 20; i++)
        line(g, 88, 137.f + i, 654, 137.f + i, cream.withAlpha(rng.nextFloat() * .13f));
    grad(g, {55, 157, 639, 212}, rgb(0xd8965f), rgb(0x754421), 6);
    grad(g, {67, 167, 615, 190}, rgb(0xfff6df), rgb(0xc4b49b), 4);
    rect(g, {66, 339, 617, 35}, rgb(0x2a211c), 3);
    rect(g, {63, 351, 622, 13}, rgb(0x791e19));
    for (int side = 0; side < 2; side++) {
        Graphics::ScopedSaveState save(g);
        if (side)
            g.addTransform(AffineTransform(-1, 0, 748, 0, 1, 0));
        fill(g, poly({{31, 491}, {55, 158}, {68, 168}, {68, 348}, {56, 491}}), rgb(0xc47a42));
        line(g, 55, 162, 32, 490, rgb(0xeeae75), 2);
        for (int i = 0; i < 21; i++)
            line(g, 54.f + .49f * i, 166, 32.f + i, 489, rgb(0x482719).withAlpha(rng.nextFloat() * .25f));
        screw(g, 79, 178);
        screw(g, 79, 328);
    }
    grad(g, {30, 490, 688, 29}, rgb(0xcb844b), rgb(0x723e27), 4);
    for (int i = 0; i < 20; i++)
        line(g, 36, 492.f + i, 713, 492.f + i, rgb(0x4e2c1a).withAlpha(.11f * rng.nextFloat()));
    line(g, 30, 491, 717, 491, rgb(0xf8c68a), 2);
    for (float x : {71.f, 635.f})
        rect(g, {x, 519, 48, 8}, rgb(0x0a0909), 3);
    // Stompbox chassis.
    R fuzz(740, 204, 173, 290), verb(935, 151, 275, 343);
    for (auto box : {fuzz, verb}) {
        shade(g, box.translated(0, 12), 11);
        grad(g, box.translated(0, 16), rgb(0x473745), box == fuzz ? rgb(0x74230e) : rgb(0x241d42), 12);
        grad(g, box, box == fuzz ? rgb(0xff9554) : rgb(0x48427e), box == fuzz ? rgb(0xc94b24) : rgb(0x211c42),
             12);
        g.setColour(cream.withAlpha(.4f));
        g.drawRoundedRectangle(box.reduced(1), 11, 1.3f);
        for (auto x : {box.getX() + 12, box.getRight() - 12})
            for (auto y : {box.getY() + 12, box.getBottom() - 12})
                screw(g, x, y);
    }
    for (int i = 0; i < 7; i++) {
        float pad = i * 4.f;
        Path arch;
        arch.startNewSubPath(953 + pad, 411);
        arch.lineTo(953 + pad, 267);
        arch.quadraticTo(953 + pad, 195, 1072, 161 + pad);
        arch.quadraticTo(1192 - pad, 195, 1192 - pad, 267);
        arch.lineTo(1192 - pad, 411);
        g.setColour(rgb(0xafa6f8).withAlpha(.18f));
        g.strokePath(arch, PathStrokeType(1.f));
    }
    for (int i = 0; i < 18000; i++) {
        float x = rng.nextFloat() * 1240, y = 78 + rng.nextFloat() * 508;
        rect(g, {x, y, 1, 1}, (i % 2 ? Colours::black : Colours::white).withAlpha(.046f));
    }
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
inline void logo(Graphics &g) {
    // Negative-space sharps cut through the white keys.
    for (int i = 0; i < 5; ++i) {
        float x = 25.f + 8 * i;
        rect(g, {x, 23, 7, 32}, white);
    }
    for (float x : {30.f, 38.f, 54.f})
        rect(g, {x, 23, 5, 19}, gray(44));
    label(g, "PANAPHILL", {77, 14, 174, 50}, 29, white, Justification::centredLeft, .025f);
}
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
