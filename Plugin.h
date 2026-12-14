#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Engine.h"

class Panaphill final : public juce::AudioProcessor {
    pan::Engine engine;
    std::array<juce::RangedAudioParameter *, pan::Count> params{};
    // Indexed by controller number. Learn is consumed by the next eligible CC.
    std::array<std::atomic<int>, 120> ccTarget{};
    std::atomic<int> learnTarget{-1};
    void controller(int cc, int value);
    int mouseWas = -1;
    uint64_t midiHeld = 0;
    juce::String patchName = pan::presets[0];
    mutable juce::CriticalSection nameLock;

  public:
    std::atomic<float> peaks[2]{};
    std::atomic<uint64_t> notes{0};
    // Physical keys are independent of sustain. Capture attacks shorter than a UI frame.
    std::atomic<uint64_t> held{0}, attacks{0};
    std::atomic<int> mouseKey{-1};
    std::atomic<bool> panic{false};
    Panaphill();
    int learning() const { return learnTarget.load(); }
    void learn(int id) { learnTarget.store(id >= 0 && id < pan::Count ? id : -1); }
    int assignment(int id) const {
        for (int cc = 0; cc < int(ccTarget.size()); ++cc)
            if (ccTarget[cc].load() == id)
                return cc;
        return -1;
    }
    void unassign(int id) {
        for (auto &slot : ccTarget) {
            int expected = id;
            slot.compare_exchange_strong(expected, -1);
        }
    }
    const juce::String getName() const override { return "Panaphill"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 30.; }
    bool isBusesLayoutSupported(const BusesLayout &b) const override {
        return b.getMainInputChannelSet().isDisabled() &&
               b.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
    }
    void prepareToPlay(double, int) override;
    void releaseResources() override {}
    void reset() override {
        engine.reset();
        mouseWas = -1;
        midiHeld = 0;
        notes = held = attacks = 0;
    }
    void processBlock(juce::AudioBuffer<float> &, juce::MidiBuffer &) override;
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor *createEditor() override;
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return name(); }
    void changeProgramName(int, const juce::String &s) override { rename(s); }
    void getStateInformation(juce::MemoryBlock &) override;
    void setStateInformation(const void *, int) override;
    auto &param(int i) const { return *params[size_t(i)]; }
    float value(int i) const { return param(i).convertFrom0to1(param(i).getValue()); }
    void change(int i, float x, bool gesture = true) {
        auto &v = param(i);
        if (gesture)
            v.beginChangeGesture();
        v.setValueNotifyingHost(v.convertTo0to1(x));
        if (gesture)
            v.endChangeGesture();
    }
    pan::Patch snapshot() const;
    juce::String name() const {
        juce::ScopedLock l(nameLock);
        return patchName;
    }
    void rename(juce::String s) {
        juce::ScopedLock l(nameLock);
        patchName = s.substring(0, 64);
    }
    void load(const pan::Patch &, juce::String, bool);
    std::unique_ptr<juce::XmlElement> encode(juce::String) const;
    static bool decode(const juce::XmlElement *, pan::Patch &);
};
