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
    auto mouse = [&](Point<float> pt, Point<float> start, int count = 1, bool popup = false) {
        auto t = juce::Time::getCurrentTime();
        return MouseEvent(Desktop::getInstance().getMainMouseSource(), pt,
                          popup ? ModifierKeys::rightButtonModifier : ModifierKeys::leftButtonModifier, 1, 0,
                          0, 0, 0, editor.get(), editor.get(), t, start, t, count, pt != start);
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
    editor->keyPressed(KeyPress(KeyPress::escapeKey));
    p.load(defaults(), "First Light", true);
    for (int id = Model; id < Count; ++id)
        xml->removeAttribute(spec[id].id);
    VERIFY(Panaphill::decode(xml.get(), legacy));
    for (int id = Model; id < Count; ++id)
        VERIFY(legacy[id] == spec[id].init);
    auto ui = [&](float x, float y, bool popup = false) {
        auto pt = Point<float>(x, y) * scale;
        auto event = mouse(pt, pt, 1, popup);
        editor->mouseDown(event);
        editor->mouseUp(event);
        snap();
    };
    // Exercise both acute and double-acute accents through the real preset field.
    const auto vowels = String::fromUTF8(u8"\u00c1\u00c9\u00cd\u00d3\u00d6\u0150\u00da\u00dc\u0170"
                                          u8"\u00e1\u00e9\u00ed\u00f3\u00f6\u0151\u00fa\u00fc\u0171");
    snap();
    ui(825, 37);
    TextEditor *field = nullptr;
    for (auto *child : editor->getChildren())
        if (auto *input = dynamic_cast<TextEditor *>(child); input && input->isVisible())
            field = input;
    VERIFY(field && vowels.length() == 18);
    field->selectAll();
    field->insertTextAtCaret(vowels);
    VERIFY(field->getText() == vowels);
    auto face = field->getFont().getTypefacePtr();
    VERIFY(face != nullptr);
    for (auto ch : vowels)
        VERIFY(face->getNominalGlyphForCodepoint(ch).value_or(0) != 0);
    editor->keyPressed(KeyPress(KeyPress::escapeKey));
    const auto oldName = p.name();
    p.rename(vowels);
    MemoryBlock accentedState;
    p.getStateInformation(accentedState);
    p.rename(oldName);
    p.setStateInformation(accentedState.getData(), int(accentedState.getSize()));
    VERIFY(p.name() == vowels);
    p.rename(oldName);
    snap();
    for (float k : {.7f, 1.6f, 1.f}) {
        scale = k;
        editor->setSize(roundToInt(k * 1240), roundToInt(k * 686));
        snap();
        auto hoverAt = [&](float x, float y) {
            auto pt = Point<float>(x, y) * k;
            editor->mouseMove(mouse(pt, pt));
            return snap();
        };
        auto hint = (Rectangle<float>(175, 536, 890, 32) * k).getSmallestIntegerContainer();
        auto idle = hoverAt(112, 120);
        VERIFY(differs(idle, hoverAt(381, 342), hint)); // Organ
        VERIFY(!differs(idle, hoverAt(826, 314), hint)); // Andaz
        VERIFY(!differs(idle, hoverAt(966, 273), hint)); // Vitalis
        VERIFY(!differs(idle, hoverAt(1099, 644), hint)); // Master
        auto dial = Point<float>(381, 342) * k;
        auto pedal = Point<float>(826, 320) * k;
        editor->mouseDown(mouse(dial, dial));
        editor->mouseDrag(mouse(pedal, dial));
        VERIFY(differs(idle, snap(), hint));
        editor->mouseUp(mouse(pedal, dial));
        VERIFY(!differs(idle, snap(), hint));
        editor->mouseDown(mouse(pedal, pedal));
        editor->mouseDrag(mouse(dial, pedal));
        VERIFY(!differs(idle, snap(), hint));
        editor->mouseUp(mouse(dial, pedal));
        ui(1200, 36);
        auto pluginPage = snap();
        ui(800, 182);
        auto body = (Rectangle<float>(350, 240, 535, 230) * k).getSmallestIntegerContainer();
        VERIFY(differs(pluginPage, snap(), body));
        ui(696, 182);
        VERIFY(!differs(pluginPage, snap(), body));
        ui(883, 184);
        ui(1040, 37);
        ui(220, 137);
        VERIFY(p.value(Model) == 1);
        for (int i = 0; i < 8; i++) {
            int id = Eight + i;
            float before = p.value(id);
            ui(i < 3 ? 55.f + 95 * i : 44.f + 57 * (i - 3), i < 3 ? 205.f : 270.f);
            VERIFY(p.value(id) != before);
        }
        ui(721, 102);
        VERIFY(p.value(EnvOn) == 1);
        ui(378, 263);
        ui(397, 400);
        VERIFY(p.value(EnvDestA) == 3);
        ui(1120, 192);
        ui(1120, 327);
        VERIFY(p.value(LfoSync) == 3);
        auto mid = Point<float>(620, 495) * k;
        editor->mouseDown(mouse(mid, mid));
        VERIFY(p.mouseKey.load() == 60);
        editor->mouseUp(mouse(mid, mid));
        ui(1040, 37);
        p.load(defaults(), "First Light", true);
        snap();
    }
    auto cc = [&](int num, int value) {
        midi.addEvent(MidiMessage::controllerEvent(1, num, value), 117);
        process();
    };
    ui(785, 244, true);
    ui(817, 295);
    VERIFY(p.learning() == Drive);
    cc(64, 127);
    VERIFY(p.learning() == Drive);
    cc(64, 0);
    cc(74, 127);
    VERIFY(p.assignment(Drive) == 74 && p.value(Drive) == 100);
    timer();
    cc(74, 0);
    VERIFY(p.value(Drive) == 0);
    p.load(factory(3), presets[3], true);
    VERIFY(p.assignment(Drive) == 74);
    p.change(Model, 1);
    p.change(EnvAmtA, -31);
    p.change(LfoSync, 3);
    p.change(LfoDestB, 4);
    MemoryBlock state;
    p.getStateInformation(state);
    p.unassign(Drive);
    p.load(defaults(), "First Light", true);
    p.setStateInformation(state.getData(), int(state.getSize()));
    VERIFY(p.assignment(Drive) == 74 && p.value(Model) == 1 && p.value(LfoDestB) == 4);
    VERIFY(std::abs(p.value(EnvAmtA) + 31) < .01f && p.value(LfoSync) == 3);
    cc(74, 127);
    VERIFY(p.value(Drive) == 100);
    ui(785, 244, true);
    ui(820, 325);
    VERIFY(p.assignment(Drive) == -1);
    cc(74, 0);
    VERIFY(p.value(Drive) == 100);
    p.learn(Blend);
    cc(21, 127);
    p.learn(Tone);
    cc(21, 0);
    VERIFY(p.assignment(Blend) == -1 && p.value(Tone) == 0 && p.assignment(Tone) == 21);
    p.load(defaults(), "First Light", true);
    for (bool detail : {false, true}) {
        if (detail)
            ui(826, 395);
        auto pt = detail ? Point<float>(620, 495) : Point<float>(826, 434);
        auto ev = mouse(pt, pt);
        auto up = snap();
        editor->mouseDown(ev);
        auto pushed = snap();
        editor->mouseUp(ev);
        Thread::sleep(110);
        auto latched = snap();
        auto region = detail ? Rectangle<int>(598, 469, 45, 43) : Rectangle<int>(813, 422, 24, 24);
        VERIFY(differs(up, pushed, region) && differs(pushed, latched, region) &&
               !differs(up, latched, region));
        VERIFY(p.value(FuzzOn) == (detail ? 0 : 1));
    }
    std::cout << "Advanced controls, legacy presets, CC learn / remove / restore, footswitch passed\n";
    return 0;
}
