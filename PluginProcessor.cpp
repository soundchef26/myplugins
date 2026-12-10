#include "PluginProcessor.h"
#include "PluginEditor.h"

using APVTS = juce::AudioProcessorValueTreeState;

APVTS::ParameterLayout VocalRiderAudioProcessor::createLayout()
{
    using P  = juce::AudioParameterFloat;
    using NR = juce::NormalisableRange<float>;
    auto pid = [] (const char* s) { return juce::ParameterID { s, 1 }; };
    auto dbText = [] (float x, int) { return juce::String (x, 1) + " dB"; };
    auto pctText = [] (float x, int) { return juce::String (juce::roundToInt (x * 100.0f)) + " %"; };
    auto msText = [] (float x, int) { return juce::String (x, 1) + " ms"; };

    APVTS::ParameterLayout l;
    l.add (std::make_unique<P> (pid (ids::target),  "Target",        NR (-40.0f, -6.0f, 0.1f), -18.0f,
                                juce::AudioParameterFloatAttributes().withStringFromValueFunction (dbText)));
    l.add (std::make_unique<P> (pid (ids::upper),   "Upper Range",   NR (0.0f, 12.0f, 0.1f), 9.0f,
                                juce::AudioParameterFloatAttributes().withStringFromValueFunction (dbText)));
    l.add (std::make_unique<P> (pid (ids::lower),   "Bottom Range",  NR (0.0f, 24.0f, 0.1f), 12.0f,
                                juce::AudioParameterFloatAttributes().withStringFromValueFunction (dbText)));
    l.add (std::make_unique<P> (pid (ids::speed),   "Speed",         NR (0.0f, 1.0f, 0.01f), 0.5f,
                                juce::AudioParameterFloatAttributes().withStringFromValueFunction (pctText)));
    l.add (std::make_unique<P> (pid (ids::vocSens), "Vocal Sensitivity", NR (0.0f, 1.0f, 0.01f), 0.5f,
                                juce::AudioParameterFloatAttributes().withStringFromValueFunction (pctText)));
    l.add (std::make_unique<P> (pid (ids::musSens), "Music Sensitivity", NR (0.0f, 1.0f, 0.01f), 0.0f,
                                juce::AudioParameterFloatAttributes().withStringFromValueFunction (pctText)));
    l.add (std::make_unique<P> (pid (ids::look),    "Lookahead",     NR (0.0f, 20.0f, 0.5f), 5.0f,
                                juce::AudioParameterFloatAttributes().withStringFromValueFunction (msText)));
    l.add (std::make_unique<P> (pid (ids::output),  "Output",        NR (-12.0f, 12.0f, 0.1f), 0.0f,
                                juce::AudioParameterFloatAttributes().withStringFromValueFunction (dbText)));
    l.add (std::make_unique<juce::AudioParameterBool> (pid (ids::bypass), "Bypass", false));
    return l;
}

VocalRiderAudioProcessor::VocalRiderAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",     juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output",    juce::AudioChannelSet::stereo(), true)
                          .withInput  ("Sidechain (Musik)", juce::AudioChannelSet::stereo(), false)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    bypassParam = apvts.getParameter (ids::bypass);
}

bool VocalRiderAudioProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto mainOut = l.getMainOutputChannelSet();
    if (mainOut != juce::AudioChannelSet::mono() && mainOut != juce::AudioChannelSet::stereo())
        return false;
    if (l.getMainInputChannelSet() != mainOut)
        return false;
    const auto sc = l.getChannelSet (true, 1);
    return sc.isDisabled() || sc == juce::AudioChannelSet::mono() || sc == juce::AudioChannelSet::stereo();
}

void VocalRiderAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    engine.prepare (sampleRate);

    delaySize = (int) std::ceil (0.020 * sampleRate) + samplesPerBlock + 8;
    delayBuf.setSize (juce::jmax (1, getTotalNumOutputChannels()), delaySize);
    delayBuf.clear();
    delayWrite = 0;

    outGain.reset (sampleRate, 0.02);
    outGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (apvts.getRawParameterValue (ids::output)->load()));
    bypassMix.reset (sampleRate, 0.01);
    bypassMix.setCurrentAndTargetValue (apvts.getRawParameterValue (ids::bypass)->load() > 0.5f ? 1.0f : 0.0f);

    currentLookSamples = (int) std::lround (apvts.getRawParameterValue (ids::look)->load() * 0.001 * sampleRate);
    setLatencySamples (currentLookSamples);
}

void VocalRiderAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    auto mainBus = getBusBuffer (buffer, true, 0);
    auto scBus   = getBusBuffer (buffer, true, 1);
    const bool hasSidechain = getBus (true, 1) != nullptr && getBus (true, 1)->isEnabled() && scBus.getNumChannels() > 0;
    const int numCh = juce::jmin (mainBus.getNumChannels(), delayBuf.getNumChannels());
    const int n = buffer.getNumSamples();

    auto val = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };

    vr::RiderParams p;
    p.targetDb  = val (ids::target);
    p.upperDb   = val (ids::upper);
    p.lowerDb   = val (ids::lower);
    p.speed     = val (ids::speed);
    p.vocalSens = val (ids::vocSens);
    p.musicSens = val (ids::musSens);
    engine.setParams (p);

    const int look = juce::jlimit (0, delaySize - n - 1, (int) std::lround (val (ids::look) * 0.001 * sr));
    if (look != currentLookSamples) { currentLookSamples = look; setLatencySamples (look); }

    outGain.setTargetValue (juce::Decibels::decibelsToGain (val (ids::output)));
    bypassMix.setTargetValue (val (ids::bypass) > 0.5f ? 1.0f : 0.0f);

    float lastGainDb = 0.0f, lastVocalDb = -120.0f;

    for (int i = 0; i < n; ++i)
    {
        // Detektor: Mono-Summe des (unverzögerten) Eingangs -> stereo-verlinkt, kein Pegel-Drift L/R
        float vocal = 0.0f;
        for (int c = 0; c < numCh; ++c) vocal += mainBus.getReadPointer (c)[i];
        vocal /= (float) juce::jmax (1, numCh);

        float music = 0.0f;
        if (hasSidechain)
        {
            for (int c = 0; c < scBus.getNumChannels(); ++c) music += scBus.getReadPointer (c)[i];
            music /= (float) scBus.getNumChannels();
        }

        const float g   = engine.process (vocal, music, hasSidechain);
        const float og  = outGain.getNextValue();
        const float byp = bypassMix.getNextValue();

        const int readPos = (delayWrite - look + delaySize) % delaySize;
        for (int c = 0; c < numCh; ++c)
        {
            auto* d = delayBuf.getWritePointer (c);
            auto* io = mainBus.getWritePointer (c);
            const float dry = io[i];
            d[delayWrite] = dry;
            const float delayed = d[readPos];
            const float wet = delayed * g * og;
            io[i] = wet + byp * (delayed - wet); // bypass bleibt latenzrichtig
        }
        delayWrite = (delayWrite + 1) % delaySize;

        lastGainDb  = engine.getGainDb();
        lastVocalDb = engine.getVocalDb();
    }

    meterGainDb.store  (lastGainDb);
    meterVocalDb.store (lastVocalDb);
}

juce::AudioProcessorEditor* VocalRiderAudioProcessor::createEditor() { return new VocalRiderAudioProcessorEditor (*this); }

void VocalRiderAudioProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, dest);
}

void VocalRiderAudioProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new VocalRiderAudioProcessor(); }
