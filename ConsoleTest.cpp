#include "Plugin.h"
#include <iostream>
using namespace juce;
using namespace pan;
#define VERIFY(x)                                                                                            \
    do {                                                                                                     \
        if (!(x)) {                                                                                          \
            std::cerr << "Failed at " << __LINE__ << ": " #x << std::endl;                                   \
            return 1;                                                                                        \
        }                                                                                                    \
    } while (0)

int main() {
    ScopedJuceInitialiser_GUI gui;
    Panaphill p;
    p.prepareToPlay(48000, 256);
    std::unique_ptr<AudioProcessorEditor> editor(p.createEditor());
    auto snap = [&] { return editor->createComponentSnapshot(editor->getLocalBounds()); };
    float scale = 1.f;
    bool zoom = false;
    auto point = [&](float x, float y) {
        float k = zoom ? .52f : .314f;
        return Point<float>((zoom ? 620.f : 365.f) + (x - 1152) * k, (zoom ? 337.f : 350.f) + (y - 432) * k) *
               scale;
    };
    auto mouse = [&](Point<float> pt, Point<float> start, int count = 1) {
        auto t = juce::Time::getCurrentTime();
        return MouseEvent(Desktop::getInstance().getMainMouseSource(), pt, ModifierKeys::leftButtonModifier,
                          1, 0, 0, 0, 0, editor.get(), editor.get(), t, start, t, count, pt != start);
    };
    auto touch = [&](float x, float y, float drag = 0, int clicks = 1) {
        auto a = point(x, y), z = a.translated(0, scale * drag);
        editor->mouseDown(mouse(a, a, clicks));
        if (drag != 0)
            editor->mouseDrag(mouse(z, a, clicks));
        editor->mouseUp(mouse(z, a, clicks));
    };
    auto timer = [] {
        Thread::sleep(19);
        Timer::callPendingTimersSynchronously();
    };
    snap();
    AudioBuffer<float> audio(2, 256);
    MidiBuffer midi;
    auto process = [&]() { p.processBlock(audio, midi); };
    auto play = [&](int note, bool on) {
        midi.addEvent(on ? MidiMessage::noteOn(1, note, (uint8)100) : MidiMessage::noteOff(1, note), 0);
    };
    for (float k : {1.f, .7f, 1.6f}) {
        scale = k;
        editor->setSize(roundToInt(k * 1240), roundToInt(k * 686));
        for (bool large : {false, true}) {
            zoom = false;
            p.load(defaults(), "First Light", true);
            snap();
            if (large)
                touch(1100, 160);
            zoom = large;
            snap();
            int white = 0;
            for (int i = 0; i < 49; ++i) {
                bool sharp = (0x54a & (1 << (i % 12))) != 0;
                const float dx[] = {0, -2.25f, 0, 2.25f, 0, 0, -3.15f, 0, 0, 0, 3.15f, 0};
                auto pt = sharp ? point(1152 + ((white - 14.5f) * 23.28f + dx[i % 12]) * 2.74f, 550)
                                : point(1152 + (white++ - 14) * 66.5f, 636);
                auto ev = mouse(pt, pt);
                editor->mouseDown(ev);
                VERIFY(p.mouseKey.load() == 36 + i);
                process();
                VERIFY(p.notes.load() == (uint64_t(1) << i));
                editor->mouseDrag(mouse(point(1152, 637), pt));
                VERIFY(p.mouseKey.load() == 60);
                editor->mouseUp(ev);
                process();
                VERIFY(p.mouseKey.load() == -1 && p.notes.load() == 0);
            }
            int xs[] = {446, 510, 574, 693, 755, 816, 877, 939, 1000, 1062};
            int ids[] = {Eight, Four, Two, Vox1, Vox2, Vox3, Vox4, Vox5, Vibrato, Reverbeo};
            for (int i = 0; i < 10; ++i) {
                touch(xs[i], 355);
                VERIFY(p.value(ids[i]) == 0);
                touch(xs[i], 421);
                VERIFY(p.value(ids[i]) == 1);
            }
            touch(345, 432);
            VERIFY(p.value(OrganPower) == 0);

            touch(345, 432);
            VERIFY(p.value(OrganPower) == 1);
            int dial[] = {1205, 1360, 1515, 1669, 1826, 1981};
            int parameters[] = {Spring, Depth, Manual, Output, pan::Expression, Balance};
            for (int i = 0; i < 6; ++i) {
                int id = parameters[i];
                touch(dial[i], 410, -180);
                VERIFY(p.value(id) == (id == Output ? 1 : spec[id].hi));
                touch(dial[i], 410, 180);
                VERIFY(p.value(id) == spec[id].lo);
                if (id == Manual || id == Output) {
                    touch(dial[i], 410);
                    VERIFY(p.value(id) == 1);
                } else {
                    touch(dial[i], 410, 0, 2);
                    VERIFY(std::abs(p.value(id) - spec[id].init) < .01f);
                }
            }
            if (large) {
                VERIFY(editor->keyPressed(KeyPress(KeyPress::escapeKey)));
                snap();
            }
        }
        std::cout << "All 49 mouse keys, glissando, stops, power, six dials passed in both views at " << k
                  << std::endl;
    }
    p.load(defaults(), "First Light", true);
    scale = 1;
    zoom = false;
    editor->setSize(1240, 686);
    snap();
    touch(1100, 160);
    zoom = true;
    auto rest = snap();
    auto xml = p.encode("Legacy");
    xml->removeAttribute("power");
    Patch legacy{};
    VERIFY(Panaphill::decode(xml.get(), legacy) && legacy[OrganPower] == 1);
    for (int n : {36, 37, 48, 55, 60, 61, 64, 67, 70, 83, 84})
        play(n, true);
    process();
    timer();
    auto half = snap();
    timer();
    auto down = snap();
    auto differs = [](const Image &a, const Image &z, Rectangle<int> area) {
        for (int x = area.getX(); x < area.getRight(); ++x)
            for (int y = area.getY(); y < area.getBottom(); ++y)
                if (a.getPixelAt(x, y) != z.getPixelAt(x, y))
                    return true;
        return false;
    };
    VERIFY(differs(rest, half, {606, 445, 28, 40}));
    VERIFY(differs(half, down, {606, 445, 28, 40}));
    VERIFY(differs(rest, down, {633, 358, 16, 62}));
    p.param(Spring).setValueNotifyingHost(.83f);
    p.param(Two).setValueNotifyingHost(1.f);
    auto automated = snap();
    VERIFY(differs(down, automated, {630, 304, 36, 36}));
    VERIFY(differs(down, automated, {304, 285, 30, 62}));
    midi.addEvent(MidiMessage::controllerEvent(1, 64, 127), 0);
    for (int n = 36; n <= 84; n++)
        play(n, false);
    process();
    VERIFY(p.notes.load() != 0 && !p.held.load());
    timer();
    timer();
    auto released = snap();
    VERIFY(rest.getPixelAt(620, 462) == released.getPixelAt(620, 462));
    midi.addEvent(MidiMessage::controllerEvent(1, 64, 0), 0);
    process();
    VERIFY(!p.notes.load());
    play(60, true);
    play(60, false);
    process();
    VERIFY(p.held.load() == 0 && p.attacks.load() != 0);
    timer();
    auto brief = snap();
    VERIFY(rest.getPixelAt(620, 462) != brief.getPixelAt(620, 462));
    timer();
    timer();
    play(60, true);
    process();
    p.mouseKey = 60;
    process();
    p.mouseKey = -1;
    process();
    VERIFY(p.notes.load() != 0);
    play(60, false);
    process();
    VERIFY(!p.notes.load());
    p.change(OrganPower, 0);
    play(64, true);
    process();
    for (int i = 0; i < 55; ++i)
        process();
    VERIFY(audio.getMagnitude(0, 256) < .00001f);
    p.change(OrganPower, 1);
    for (int i = 0; i < 12; ++i)
        process();
    VERIFY(audio.getMagnitude(0, 256) > .01f);
    p.panic = true;
    process();
    VERIFY(!p.held.load() && !p.notes.load() && !p.attacks.load());
    std::cout << "MIDI, sustain, short notes, power mute, legacy preset and panic passed" << std::endl;
    return 0;
}
