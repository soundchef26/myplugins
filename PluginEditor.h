#pragma once
#include "PluginProcessor.h"

class VocalRiderAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit VocalRiderAudioProcessorEditor (VocalRiderAudioProcessor&);
    ~VocalRiderAudioProcessorEditor() override { stopTimer(); }

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    struct Knob
    {
        juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
    };

    void addKnob (Knob&, const char* paramId, const juce::String& text);

    VocalRiderAudioProcessor& proc;
    Knob target, upper, lower, speed, vocSens, musSens, look, output;
    juce::ToggleButton bypass { "Bypass" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAtt;

    float shownGainDb = 0.0f, shownVocalDb = -120.0f;
    juce::Rectangle<int> meterArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VocalRiderAudioProcessorEditor)
};
