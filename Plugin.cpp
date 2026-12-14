#include "Plugin.h"
#include <cstdlib>
using namespace juce;
using namespace pan;
Panaphill::Panaphill()
    : AudioProcessor(BusesProperties().withOutput("Output", AudioChannelSet::stereo(), true)) {
    for (auto &slot : ccTarget)
        slot.store(-1);
    for (int i = 0; i < Count; ++i) {
        auto s = spec[i];
        ParameterID id{s.id, i >= Model ? 2 : 1};
        if (i == Manual || i == Mode || i == Output || options(i)) {
            StringArray choices;
            for (int j = 0; j <= int(s.hi); ++j)
                choices.add(i == Manual   ? playing[j]
                            : i == Mode   ? modes[j]
                            : i == Output ? routing[j]
                                          : options(i)[j]);
            params[i] = new AudioParameterChoice(id, s.name, choices, int(s.init));
        } else if (s.step == 1) {
            params[i] = new AudioParameterBool(id, s.name, s.init != 0);
        } else {
            NormalisableRange<float> range(s.lo, s.hi, s.step);
            if (float centre = skewCentre(i))
                range.setSkewForCentre(centre);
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
    double bpm = 120;
    if (auto *head = getPlayHead())
        if (auto pos = head->getPosition())
            bpm = pos->getBpm().orFallback(120.);
    engine.tempo(bpm);
    int key = mouseKey.load();
    auto bit = [](int n) -> uint64_t { return n >= 36 && n <= 84 ? uint64_t(1) << (n - 36) : 0; };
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
            controller(m.getControllerNumber(), m.getControllerValue());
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
void Panaphill::controller(int cc, int v) {
    // Sustain and channel mode messages must continue to reach the engine.
    if (cc >= 0 && cc < int(ccTarget.size()) && cc != 64) {
        int id = learnTarget.load() >= 0 ? learnTarget.exchange(-1) : -1;
        if (id >= 0) {
            unassign(id);
            ccTarget[cc].store(id);
            if (id >= AttackMs && id <= ReleaseMs && value(EnvOn) < .5f) {
                param(EnvOn).setValueNotifyingHost(1.f);
                engine.setPatch(snapshot());
            }
            if (id == LfoRate && value(LfoSync) > 0) {
                param(LfoSync).setValueNotifyingHost(0.f);
                engine.setPatch(snapshot());
            }
            if (cc == 1 || cc == 11)
                engine.cc(cc, cc == 1 ? 0 : 127);
        } else {
            id = ccTarget[cc].load();
        }
        if (id >= 0) {
            auto &parameter = param(id);
            float normalized = v / 127.f;
            if (id == Output)
                normalized = v >= 64 ? .5f : 0.f;
            float snapped = parameter.convertTo0to1(parameter.convertFrom0to1(normalized));
            if (parameter.getValue() != snapped) {
                parameter.setValueNotifyingHost(snapped);
                engine.setPatch(snapshot());
            }
            return;
        }
    }
    engine.cc(cc, v);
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
        if (i >= OrganPower && !xml->hasAttribute(s.id)) {
            p[i] = s.init; // Earlier projects use the original contour, voicing and no modulation.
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
void Panaphill::getStateInformation(MemoryBlock &data) {
    auto xml = encode(name());
    // Hardware mappings belong to this DAW instance, independent of sound presets.
    auto *map = xml->createNewChildElement("Controllers");
    for (int i = 0; i < Count; ++i) {
        int cc = assignment(i);
        if (cc >= 0)
            map->setAttribute(spec[i].id, cc);
    }
    copyXmlToBinary(*xml, data);
}
void Panaphill::setStateInformation(const void *data, int n) {
    auto xml = getXmlFromBinary(data, n);
    Patch p{};
    if (decode(xml.get(), p)) {
        learn(-1);
        for (auto &slot : ccTarget)
            slot.store(-1);
        if (auto *map = xml->getChildByName("Controllers"))
            for (int i = 0; i < Count; ++i) {
                int cc = map->getIntAttribute(spec[i].id, -1);
                if (cc >= 0 && cc < int(ccTarget.size()) && cc != 64)
                    ccTarget[cc].store(i);
            }
        load(p, xml->getStringAttribute("name", "Restored"), false);
    }
}
AudioProcessor *JUCE_CALLTYPE createPluginFilter() {
    return new Panaphill();
}
