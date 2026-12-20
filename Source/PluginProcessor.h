#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "TTDsp.h"

class TearedTuneProcessor : public juce::AudioProcessor
{
public:
    TearedTuneProcessor();
    ~TearedTuneProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "TearedTune V4"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // Mask (bit0 = C) from the Key/Scale/Custom parameters only.
    uint16_t getScaleMask() const;

    juce::AudioProcessorValueTreeState apvts;

    // Read by the editor (message thread), written by the audio thread.
    std::atomic<float> meterInMidi { -1.0f }, meterOutMidi { -1.0f }, meterShiftCents { 0.0f };
    std::atomic<int>   meterTarget { -1 }, effectiveMask { 0xFFF };

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    tt::AutoTuneEngine engine;
    bool heldNotes[128] {};
    uint16_t midiMask = 0;
    std::atomic<float> *pKey, *pScale, *pSpeed, *pHumanize, *pAmount, *pTranspose, *pDetune,
                       *pRange, *pMix, *pOutput, *pMidi, *pNote[12];

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TearedTuneProcessor)
};
