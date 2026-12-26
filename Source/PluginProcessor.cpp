#include "PluginProcessor.h"
#include "PluginEditor.h"

GravityProcessor::GravityProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createParameterLayout()),
      params (apvts)
{
}

void GravityProcessor::prepareToPlay (double sampleRate, int)
{
    engine.setSettings (params.load());
    engine.prepare (sampleRate);
}

bool GravityProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

void GravityProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    engine.setSettings (params.load());
    engine.process (buffer, midi);
    engine.publish (orbit);
}

juce::AudioProcessorEditor* GravityProcessor::createEditor()
{
    return new GravityEditor (*this);
}

void GravityProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void GravityProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new GravityProcessor();
}
