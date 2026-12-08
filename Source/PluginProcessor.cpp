#include "PluginProcessor.h"
#include "PluginEditor.h"

VozProcessor::VozProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createParameterLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout VozProcessor::createParameterLayout()
{
    using F  = juce::AudioParameterFloat;
    using NR = juce::NormalisableRange<float>;

    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;
    params.push_back (std::make_unique<F> ("preamp",     "Preamp",     NR (-12.f, 12.f, 0.01f), 0.f));
    params.push_back (std::make_unique<F> ("out",        "Output",     NR (-12.f,  6.f, 0.01f), 0.f));
    params.push_back (std::make_unique<F> ("eqLow",      "Low",        NR (-12.f, 12.f, 0.01f), 0.f));
    params.push_back (std::make_unique<F> ("eqMid",      "Mid",        NR (-12.f, 12.f, 0.01f), 0.f));
    params.push_back (std::make_unique<F> ("eqHigh",     "High",       NR (-12.f, 12.f, 0.01f), 0.f));
    params.push_back (std::make_unique<F> ("dynThresh",  "Threshold",  NR (-40.f,  0.f, 0.01f), -18.f));
    params.push_back (std::make_unique<F> ("dynRatio",   "Ratio",      NR (  1.f, 10.f, 0.01f),   3.f));
    params.push_back (std::make_unique<F> ("spaceSize",  "Room",       NR (  0.f,  1.f, 0.001f), 0.5f));
    params.push_back (std::make_unique<F> ("spaceMix",   "Space Mix",  NR (  0.f,  1.f, 0.001f), 0.2f));
    params.push_back (std::make_unique<F> ("delayTime",  "Time (ms)",  NR ( 10.f, 1000.f, 1.f), 375.f));
    params.push_back (std::make_unique<F> ("delayFb",    "Feedback",   NR (  0.f, 0.95f, 0.001f), 0.3f));
    params.push_back (std::make_unique<F> ("delayMix",   "Delay Mix",  NR (  0.f,  1.f, 0.001f), 0.15f));

    return { params.begin(), params.end() };
}

void VozProcessor::prepareToPlay (double sr, int samplesPerBlock)
{
    sampleRate = sr;

    juce::dsp::ProcessSpec spec { sr, static_cast<juce::uint32> (samplesPerBlock), 2 };
    preampGain.prepare (spec);
    outputGain.prepare (spec);
    compressor.prepare (spec);
    compressor.setAttack (10.f);
    compressor.setRelease (120.f);

    for (int ch = 0; ch < 2; ++ch)
    {
        lowFilter[ch].reset();
        midFilter[ch].reset();
        highFilter[ch].reset();
    }

    reverb.setSampleRate (sr);
    wetBuffer.setSize (2, samplesPerBlock, false, true, false);
    delayBuffer.setSize (2, static_cast<int> (sr * 2.0) + 1, false, true, false);
    delayWritePos = 0;
}

bool VozProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::mono()
        || layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void VozProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples  = buffer.getNumSamples();
    const int numChannels = juce::jmin (2, buffer.getNumChannels());

    for (int ch = numChannels; ch < buffer.getNumChannels(); ++ch)
        buffer.clear (ch, 0, numSamples);

    const float preDb    = apvts.getRawParameterValue ("preamp")->load();
    const float outDb    = apvts.getRawParameterValue ("out")->load();
    const float lowDb    = apvts.getRawParameterValue ("eqLow")->load();
    const float midDb    = apvts.getRawParameterValue ("eqMid")->load();
    const float highDb   = apvts.getRawParameterValue ("eqHigh")->load();
    const float thrDb    = apvts.getRawParameterValue ("dynThresh")->load();
    const float ratio    = apvts.getRawParameterValue ("dynRatio")->load();
    const float room     = apvts.getRawParameterValue ("spaceSize")->load();
    const float spaceMix = apvts.getRawParameterValue ("spaceMix")->load();
    const float delayMs  = apvts.getRawParameterValue ("delayTime")->load();
    const float delayFb  = apvts.getRawParameterValue ("delayFb")->load();
    const float delayMix = apvts.getRawParameterValue ("delayMix")->load();

    preampGain.setGainDecibels (preDb);
    outputGain.setGainDecibels (outDb);
    compressor.setThreshold (thrDb);
    compressor.setRatio (ratio);

    const float lowGain  = juce::Decibels::decibelsToGain (lowDb);
    const float midGain  = juce::Decibels::decibelsToGain (midDb);
    const float highGain = juce::Decibels::decibelsToGain (highDb);

    // Preamp
    auto block = juce::dsp::AudioBlock<float> (buffer).getSubsetChannelBlock (0, (size_t) numChannels);
    juce::dsp::ProcessContextReplacing<float> ctx (block);
    preampGain.process (ctx);

    // EQ (filtros IIR por canal)
    for (int ch = 0; ch < numChannels; ++ch)
    {
        lowFilter[ch].setCoefficients (juce::IIRCoefficients::makeLowShelf  (sampleRate, 120.0,  0.707, lowGain));
        midFilter[ch].setCoefficients (juce::IIRCoefficients::makePeakFilter (sampleRate, 1500.0, 1.0,   midGain));
        highFilter[ch].setCoefficients (juce::IIRCoefficients::makeHighShelf (sampleRate, 6000.0, 0.707, highGain));

        lowFilter[ch].processSamples  (buffer.getWritePointer (ch), numSamples);
        midFilter[ch].processSamples  (buffer.getWritePointer (ch), numSamples);
        highFilter[ch].processSamples (buffer.getWritePointer (ch), numSamples);
    }

    // Compresor
    compressor.process (ctx);

    // Space (reverb en paralelo)
    if (spaceMix > 0.f)
    {
        if (wetBuffer.getNumSamples() < numSamples)
            wetBuffer.setSize (2, numSamples, false, false, true);

        for (int ch = 0; ch < 2; ++ch)
            wetBuffer.copyFrom (ch, 0, buffer, juce::jmin (ch, numChannels - 1), 0, numSamples);

        juce::Reverb::Parameters rp;
        rp.roomSize = room;
        rp.damping  = 0.5f;
        rp.wetLevel = 1.f;
        rp.dryLevel = 0.f;
        rp.width    = 1.f;
        reverb.setParameters (rp);
        reverb.processStereo (wetBuffer.getWritePointer (0), wetBuffer.getWritePointer (1), numSamples);

        for (int ch = 0; ch < numChannels; ++ch)
        {
            buffer.applyGain (ch, 0, numSamples, 1.f - spaceMix);
            buffer.addFrom (ch, 0, wetBuffer, ch, 0, numSamples, spaceMix);
        }
    }

    // Delay (con feedback y mezcla)
    {
        const int bufLen = delayBuffer.getNumSamples();
        const int delaySamples = juce::jlimit (1, bufLen - 1, static_cast<int> (delayMs * 0.001 * sampleRate));

        for (int i = 0; i < numSamples; ++i)
        {
            const int readPos = (delayWritePos - delaySamples + bufLen) % bufLen;

            for (int ch = 0; ch < numChannels; ++ch)
            {
                auto* d = delayBuffer.getWritePointer (ch);
                const float in      = buffer.getSample (ch, i);
                const float delayed = d[readPos];
                d[delayWritePos] = in + delayed * delayFb;
                buffer.setSample (ch, i, in * (1.f - delayMix) + delayed * delayMix);
            }

            delayWritePos = (delayWritePos + 1) % bufLen;
        }
    }

    // Salida
    outputGain.process (ctx);
}

juce::AudioProcessorEditor* VozProcessor::createEditor()
{
    return new VozEditor (*this);
}

void VozProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void VozProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName (apvts.state.getType()))
        apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VozProcessor();
}
