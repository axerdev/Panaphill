#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "Controls.h"
#include <iostream>
using namespace juce;
int main(int argc, char **argv) {
    ScopedJuceInitialiser_GUI gui;
    if (argc < 3) {
        std::cerr << "CheckHost <VST3 bundle> <new WAV path>\n";
        return 1;
    }
    File dir = File::getCurrentWorkingDirectory();
    VST3PluginFormat format;
    OwnedArray<PluginDescription> desc;
    format.findAllTypesForFile(desc, dir.getChildFile(argv[1]).getFullPathName());
    if (desc.size() != 1 || !desc[0]->isInstrument)
        return 2;
    constexpr int sr = 48000, block = 256;
    String err;
    auto p = format.createInstanceFromDescription(*desc[0], sr, block, err);
    if (!p) {
        std::cerr << err;
        return 3;
    }
    std::cout << desc[0]->name << ": " << p->getTotalNumInputChannels() << " inputs, "
              << p->getTotalNumOutputChannels() << " outputs\n";
    auto &params = p->getParameters();
    if (params.size() < pan::Count || p->getTotalNumOutputChannels() != 2)
        return 4;
    for (int i = 0; i < pan::Count; i++)
        if (params[i]->getName(80) != String(pan::spec[i].name)) {
            std::cerr << "Parameter " << i << " was " << params[i]->getName(80) << "\n";
            return 5;
        }
    p->setNonRealtime(true);
    p->prepareToPlay(sr, block);
    auto assign = [&](int n) {
        auto patch = pan::factory(n);
        for (int i = 0; i < pan::Count; i++) {
            auto s = pan::spec[i];
            float v = (patch[i] - s.lo) / (s.hi - s.lo);
            if (i == pan::Time || i == pan::Predelay)
                v = std::pow(v, std::log(.5f) / std::log((i == pan::Time ? 3.f : 210.f) / s.hi));
            params[i]->setValueNotifyingHost(v);
        }
    };
    assign(6);
    MemoryBlock data;
    p->getStateInformation(data);
    assign(1);
    p->setStateInformation(data.getData(), int(data.getSize()));
    if (params[pan::FuzzOn]->getValue() < .9f) {
        std::cerr << "Host state restore failed\n";
        return 6;
    }
    std::cout << "Restored " << data.getSize() << " bytes of state\n";
    auto file = dir.getChildFile(argv[2]);
    if (file.exists())
        return 7;
    auto stream = file.createOutputStream();
    if (!stream || !stream->openedOk())
        return 8;
    WavAudioFormat wav;
    std::unique_ptr<AudioFormatWriter> writer(wav.createWriterFor(stream.release(), sr, 2, 24, {}, 0));
    if (!writer)
        return 9;
    AudioBuffer<float> audio(2, block);
    MidiBuffer midi;
    midi.ensureSize(4096);
    double total = 0;
    float maxPeak = 0;
    for (int n : {1, 0, 6, 9}) {
        assign(n);
        p->reset();
        MidiBuffer score;
        auto note = [&](int key, double beat, double len) {
            score.addEvent(MidiMessage::noteOn(1, key, (uint8)100), int(beat * sr * .5));
            score.addEvent(MidiMessage::noteOff(1, key), int((beat + len) * sr * .5));
        };
        for (int k : {41, 57, 60, 64})
            note(k, 0, 1.64);
        for (int k : {40, 55, 59, 62})
            note(k, 2, 1.35);
        for (int k : {38, 53, 57, 60})
            note(k, 4, 1.67);
        for (int k : {43, 55, 59, 65})
            note(k, 6, .83);
        for (int k : {36, 52, 55, 59, 62})
            note(k, 7, 2.1);
        note(69, .55, .44);
        note(72, 1.2, .6);
        note(71, 2, .75);
        note(67, 3, .48);
        note(65, 4.45, .49);
        note(69, 5, .65);
        note(71, 6, .45);
        note(72, 7.05, 1.8);
        double rms = 0, width = 0;
        int samples = (n == 9 ? 10 : 6) * sr;
        for (int offset = 0; offset < samples; offset += block) {
            int count = std::min(block, samples - offset);
            midi.clear();
            midi.addEvents(score, offset, count, -offset);
            audio.clear();
            p->processBlock(audio, midi);
            for (int i = 0; i < count; i++) {
                float a = audio.getSample(0, i), b = audio.getSample(1, i);
                if (!std::isfinite(a) || !std::isfinite(b))
                    return 10;
                width += std::abs(a - b);
                rms += a * a;
                maxPeak = std::max({std::abs(a), std::abs(b), maxPeak});
            }
            if (offset + count > samples - sr / 2)
                audio.applyGainRamp(0, count, jmin(1.f, (samples - offset) / (sr * .5f)),
                                    (samples - offset - count) / (sr * .5f));
            if (!writer->writeFromAudioSampleBuffer(audio, 0, count))
                return 11;
        }
        total += rms;
        std::cout << pan::presets[n] << " rms " << std::sqrt(rms / samples) << " stereo difference "
                  << width / samples << "\n";
        if (rms < .01 || (n == 9 && width < .1))
            return 12;
    }
    std::cout << "Peak " << maxPeak << "\n";
    p->releaseResources();
    return maxPeak >= 1 || total < 1 ? 13 : 0;
}
