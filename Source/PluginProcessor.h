#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "BuiltInDrums.h"
#include <array>
#include <atomic>

class DrumLooperProcessor : public juce::AudioProcessor
{
public:
    static constexpr int numChannels  = 10;
    static constexpr int numSteps     = 16;   // 16 steps = 1 maat van 16e noten
    static constexpr int firstMidiNote = 36;  // C1 = kanaal 1, C#1 = kanaal 2, ...

    DrumLooperProcessor();
    ~DrumLooperProcessor() override = default;

    // --- AudioProcessor ---
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Drum Looper"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // --- Samples ---
    bool loadSample (int channel, const juce::File& file);
    void loadBuiltIn (int channel, int builtInIndex);   // gesynthetiseerd geluid, zie BuiltInDrums.h
    void clearSample (int channel);
    juce::String getSampleName (int channel) const;
    void requestPreview (int channel) { previewRequest[(size_t) channel].store (true); }

    // --- Patroon ---
    bool getStep (int channel, int step) const
    {
        return (pattern[(size_t) channel].load() & (1u << step)) != 0;
    }
    void setStep (int channel, int step, bool on)
    {
        const uint32_t bit = 1u << step;
        if (on) pattern[(size_t) channel].fetch_or (bit);
        else    pattern[(size_t) channel].fetch_and (~bit);
    }
    void clearPattern() { for (auto& p : pattern) p.store (0); }
    int getCurrentStep() const { return currentStepDisplay.load(); }

    juce::AudioProcessorValueTreeState apvts;

private:
    struct Channel
    {
        juce::AudioBuffer<float> buffer;
        double fileSampleRate = 44100.0;
        juce::String path, name;
        double pos = 0.0;
        float velocity = 1.0f;
        bool playing = false;
    };

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    juce::AudioFormatManager formatManager;
    mutable juce::CriticalSection sampleLock;
    std::array<Channel, numChannels> channels;

    std::array<std::atomic<uint32_t>, numChannels> pattern;
    std::array<std::atomic<bool>, numChannels> previewRequest;
    std::atomic<int> currentStepDisplay { -1 };

    std::atomic<float>* bpmParam    = nullptr;
    std::atomic<float>* masterParam = nullptr;
    std::atomic<float>* playParam   = nullptr;
    std::atomic<float>* followParam = nullptr;
    std::array<std::atomic<float>*, numChannels> volParams {}, panParams {}, muteParams {};

    double currentSampleRate = 44100.0;
    double samplesToNextStep = 0.0;
    int stepIndex = 0;
    bool wasPlaying = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DrumLooperProcessor)
};
