#include "PluginEditor.h"

namespace { const juce::Colour bg (0xff1b1d22), panel (0xff262a31), accent (0xff4fd1c5), warn (0xffff9f43); }

VocalRiderAudioProcessorEditor::VocalRiderAudioProcessorEditor (VocalRiderAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    addKnob (target,  ids::target,  "Target");
    addKnob (upper,   ids::upper,   "Upper Range");
    addKnob (lower,   ids::lower,   "Bottom Range");
    addKnob (speed,   ids::speed,   "Speed");
    addKnob (vocSens, ids::vocSens, "Vocal Sens.");
    addKnob (musSens, ids::musSens, "Music Sens.");
    addKnob (look,    ids::look,    "Lookahead");
    addKnob (output,  ids::output,  "Output");

    addAndMakeVisible (bypass);
    bypassAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, ids::bypass, bypass);

    setSize (640, 330);
    startTimerHz (30);
}

void VocalRiderAudioProcessorEditor::addKnob (Knob& k, const char* id, const juce::String& text)
{
    k.slider.setColour (juce::Slider::rotarySliderFillColourId, accent);
    k.slider.setColour (juce::Slider::textBoxTextColourId, juce::Colours::white);
    k.slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 18);
    k.slider.setDoubleClickReturnValue (true, proc.apvts.getParameter (id)->convertFrom0to1 (
                                                   proc.apvts.getParameter (id)->getDefaultValue()));
    k.label.setText (text, juce::dontSendNotification);
    k.label.setJustificationType (juce::Justification::centred);
    k.label.setColour (juce::Label::textColourId, juce::Colours::lightgrey);
    addAndMakeVisible (k.slider);
    addAndMakeVisible (k.label);
    k.att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, k.slider);
}

void VocalRiderAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (bg);
    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (20.0f, juce::Font::bold));
    g.drawText ("VocalRider Plus", 16, 8, 300, 28, juce::Justification::left);

    g.setColour (panel);
    g.fillRoundedRectangle (meterArea.toFloat(), 6.0f);

    // Gain-Anzeige: Mitte = 0 dB, oben = Anhebung, unten = Absenkung (±12 dB)
    const auto m = meterArea.reduced (6);
    const float mid = (float) m.getCentreY();
    const float pxPerDb = (float) m.getHeight() / 24.0f;
    const float h = std::abs (shownGainDb) * pxPerDb;
    g.setColour (shownGainDb >= 0 ? accent : warn);
    g.fillRect ((float) m.getX(), shownGainDb >= 0 ? mid - h : mid, (float) m.getWidth(), h);
    g.setColour (juce::Colours::white.withAlpha (0.6f));
    g.drawHorizontalLine ((int) mid, (float) m.getX(), (float) m.getRight());
    g.setFont (11.0f);
    g.drawText (juce::String (shownGainDb, 1) + " dB", meterArea.removeFromBottom (16), juce::Justification::centred);
}

void VocalRiderAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (12);
    area.removeFromTop (30);
    bypass.setBounds (getWidth() - 100, 10, 88, 24);

    meterArea = area.removeFromRight (56).withTrimmedBottom (4);
    area.removeFromRight (8);

    const int cellW = area.getWidth() / 4, cellH = area.getHeight() / 2;
    Knob* ks[] { &target, &upper, &lower, &speed, &vocSens, &musSens, &look, &output };
    for (int i = 0; i < 8; ++i)
    {
        auto cell = juce::Rectangle<int> (area.getX() + (i % 4) * cellW, area.getY() + (i / 4) * cellH, cellW, cellH).reduced (4);
        ks[i]->label.setBounds (cell.removeFromTop (18));
        ks[i]->slider.setBounds (cell);
    }
}

void VocalRiderAudioProcessorEditor::timerCallback()
{
    const float g = proc.meterGainDb.load(), v = proc.meterVocalDb.load();
    if (std::abs (g - shownGainDb) > 0.05f || std::abs (v - shownVocalDb) > 0.1f)
    {
        shownGainDb = g; shownVocalDb = v;
        repaint (meterArea);
    }
}
