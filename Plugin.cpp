#include "Plugin.h"
#include <cstdlib>
using namespace juce;
using namespace pan;
Panaphill::Panaphill()
    : AudioProcessor(BusesProperties().withOutput("Output", AudioChannelSet::stereo(), true)) {
    for (int i = 0; i < Count; ++i) {
        auto s = spec[i];
        ParameterID id{s.id, 1};
        if (i == Manual || i == Mode || i == Output) {
            StringArray choices;
            for (int j = 0; j <= int(s.hi); ++j)
                choices.add(i == Manual ? playing[j] : i == Mode ? modes[j] : routing[j]);
            params[i] = new AudioParameterChoice(id, s.name, choices, int(s.init));
        } else if (s.step == 1) {
            params[i] = new AudioParameterBool(id, s.name, s.init != 0);
        } else {
            NormalisableRange<float> range(s.lo, s.hi, s.step);
            if (i == Predelay)
                range.setSkewForCentre(210);
            if (i == pan::Time)
                range.setSkewForCentre(3);
            params[i] = new AudioParameterFloat(id, s.name, range, s.init,
                                                AudioParameterFloatAttributes().withLabel(s.unit));
        }
        addParameter(params[i]);
    }
}
Patch Panaphill::snapshot() const {
    Patch v{};
    for (int i = 0; i < Count; ++i)
        v[i] = value(i);
    return v;
}
void Panaphill::prepareToPlay(double sr, int) {
    engine.prepare(sr, snapshot());
    mouseWas = -1;
    midiHeld = 0;
    notes = held = attacks = 0;
    for (auto &peak : peaks)
        peak.store(0);
}
void Panaphill::processBlock(AudioBuffer<float> &out, MidiBuffer &midi) {
    ScopedNoDenormals noDenormals;
    out.clear();
    if (out.getNumChannels() < 2) {
        midi.clear();
        return;
    }
    if (panic.exchange(false))
        reset();
    engine.setPatch(snapshot());
    int key = mouseKey.load();
    auto bit = [](int n) -> uint64_t {
        return n >= 36 && n <= 84 ? uint64_t(1) << (n - 36) : 0;
    };
    uint64_t started = 0;
    if (key != mouseWas) {
        if (!(midiHeld & bit(mouseWas)))
            engine.note(mouseWas, false);
        engine.note(key, true);
        mouseWas = key;
    }
    auto *l = out.getWritePointer(0);
    auto *r = out.getWritePointer(1);
    float ml = 0, mr = 0;
    int sample = 0;
    auto render = [&](int end) {
        while (sample < end) {
            auto s = engine.tick();
            l[sample] = s.l;
            r[sample++] = s.r;
            ml = std::max(ml, std::abs(s.l));
            mr = std::max(mr, std::abs(s.r));
        }
    };
    for (const auto meta : midi) {
        render(jlimit(0, out.getNumSamples(), meta.samplePosition));
        if (meta.numBytes > 3)
            continue;
        auto m = meta.getMessage();
        if (m.isNoteOnOrOff()) {
            const int n = m.getNoteNumber();
            if (m.isNoteOn()) {
                started |= bit(n);
                midiHeld |= bit(n);
                engine.note(n, true);
            } else {
                midiHeld &= ~bit(n);
                if (n != key)
                    engine.note(n, false);
            }
        } else if (m.isPitchWheel())
            engine.pitch(m.getPitchWheelValue());
        else if (m.isController()) {
            if (m.getControllerNumber() == 120 || m.getControllerNumber() == 123) {
                started = midiHeld = 0;
                attacks.store(0);
                mouseWas = -1;
            }
            engine.cc(m.getControllerNumber(), m.getControllerValue());
        }
    }
    render(out.getNumSamples());
    midi.clear();
    notes.store(engine.active());
    held.store(midiHeld);
    if (started)
        attacks.fetch_or(started);
    peaks[0].store(std::max(peaks[0].load(), ml));
    peaks[1].store(std::max(peaks[1].load(), mr));
}
void Panaphill::load(const Patch &p, String s, bool notify) {
    for (int i = 0; i < Count; ++i)
        if (std::abs(value(i) - p[i]) > .0001f)
            change(i, p[i], notify);
    rename(s);
}
std::unique_ptr<XmlElement> Panaphill::encode(String s) const {
    auto xml = std::make_unique<XmlElement>("Panaphill");
    xml->setAttribute("version", 1);
    xml->setAttribute("name", s);
    for (int i = 0; i < Count; ++i)
        xml->setAttribute(spec[i].id, double(value(i)));
    return xml;
}
bool Panaphill::decode(const XmlElement *xml, Patch &p) {
    if (!xml || !xml->hasTagName("Panaphill") || xml->getIntAttribute("version") != 1)
        return false;
    for (int i = 0; i < Count; ++i) {
        auto s = spec[i];
        if (i == OrganPower && !xml->hasAttribute(s.id)) {
            p[i] = s.init; // Presets created before the physical power switch.
            continue;
        }
        String field = xml->getStringAttribute(s.id);
        if (field.isEmpty() || !field.containsOnly("0123456789.-+eE"))
            return false;
        auto *start = field.toRawUTF8();
        char *end = nullptr;
        double v = std::strtod(start, &end);
        if (end == start || *end || !std::isfinite(v) || v < s.lo - .00001 || v > s.hi + .00001)
            return false;
        if (s.step == 1 && std::floor(v) != v)
            return false;
        p[i] = float(v);
    }
    return true;
}
void Panaphill::getStateInformation(MemoryBlock &data) { copyXmlToBinary(*encode(name()), data); }
void Panaphill::setStateInformation(const void *data, int n) {
    auto xml = getXmlFromBinary(data, n);
    Patch p{};
    if (decode(xml.get(), p))
        load(p, xml->getStringAttribute("name", "Restored"), false);
}
AudioProcessor *JUCE_CALLTYPE createPluginFilter() { return new Panaphill(); }
