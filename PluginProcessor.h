#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "RiderEngine.h"

namespace ids
{
    inline constexpr const char* target   = "target";
    inline constexpr const char* upper    = "upper";
    inline constexpr const char* lower    = "lower";
    inline constexpr const char* speed    = "speed";
    inline constexpr const char* vocSens  = "vocalSens";
    inline constexpr const char* musSens  = "musicSens";
    inline constexpr const char* look     = "lookahead";
    inline constexpr const char* output   = "output";
    inline constexpr const char* bypass   = "bypass";
}

class VocalRiderAudioProcessor : public juce::AudioProcessor
{
public:
    VocalRiderAudioProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    using AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "VocalRider Plus"; }
    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;
    juce::AudioProcessorParameter* getBypassParameter() const override { return bypassParam; }

    juce::AudioProcessorValueTreeState apvts;

    // Meter (Audio-Thread schreibt, GUI liest)
    std::atomic<float> meterVocalDb { -120.0f };
    std::atomic<float> meterGainDb  { 0.0f };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    vr::RiderEngine engine;
    juce::AudioProcessorParameter* bypassParam = nullptr;

    juce::AudioBuffer<float> delayBuf;
    int delayWrite = 0, delaySize = 0, currentLookSamples = 0;
    juce::SmoothedValue<float> outGain, bypassMix;
    double sr = 44100.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VocalRiderAudioProcessor)
};
