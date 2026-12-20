#pragma once
#include "Capture.h"
#include "Preview.h"
#include <atomic>

namespace rubler
{
using State = juce::AudioProcessorValueTreeState;
struct Snapshot
{
    float rms = 0, pitch = -1, clarity = 0, peak = 0;
    int note = -1, hit = -1, hitSerial = 0, sent = 0, events = 0;
    double bpm = 120, beats = 0;
    bool full = false, recording = false;
    std::array<float, 4> shape {};
    std::array<int, 12> histogram {};
    std::array<int, 8> examples {};
    std::array<bool, 128> held {};
};

class Processor final : public juce::AudioProcessor
{
public:
    Processor();
    ~Processor() override;
    const juce::String getName() const override { return "Rubler Studio 2"; }
    void prepareToPlay(double, int) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return true; }
    double getTailLengthSeconds() const override { return 0.6; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;
    bool restore(const void*, int);
    State state;
    float value(const juce::String& key) const { return state.getRawParameterValue(key)->load(); }
    void set(const juce::String&, float);
    Snapshot snapshot();
    Take copyTake();
    bool loadInstrument(const juce::File&, juce::String&);
    void unloadInstrument();
    juce::String instrumentName();
    juce::String rememberedName();
    juce::AudioProcessorEditor* instrumentEditor();
    std::function<void()> devicePanel;
    std::atomic<int> audition {-2}, pad {-1}, learn {-1}, clearPad {-1}, capture {0};
    std::atomic<bool> stop {false}, clearKey {false};
    int inputLatency = 0;
private:
    using Raw = std::atomic<float>*;
    struct Parameters
    {
        Raw gate, gain, stick, sensitivity, root, scale, custom, octave, bend, range,
            harmony, inversion, channel, chordChannel, drumChannel, pitch, triggers, open,
            separate, fixed, low, high, audio, midi, level, preset, source, sync, tempo;
        std::array<Raw, 12> voicings;
        std::array<Raw, 8> pads;
        std::array<Raw, 4> cc, min, max;
    } p {};
    Settings readParameters() const;
    static State::ParameterLayout layout();
    Engine engine;
    Preview preview;
    Take take;
    Snapshot live;
    juce::MidiBuffer instrumentMidi;
    juce::AudioBuffer<float> instrumentAudio;
    std::unique_ptr<juce::AudioPluginInstance> instrument;
    juce::String savedName;
    juce::MemoryBlock savedData;
    bool wasRunning = false, wasSending = true, prepared = false;
    double sr = 48000;
    int maxBlock = 512;
    float outputGain = 0.5f;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Processor)
};
} // namespace rubler
