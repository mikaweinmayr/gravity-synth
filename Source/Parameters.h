#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "GravityEngine.h"

namespace ParamIDs
{
    inline const juce::String gravity  { "gravity" };
    inline const juce::String mass     { "mass" };
    inline const juce::String space    { "space" };

    inline const juce::String sun      { "sun" };
    inline const juce::String collapse { "collapse" };
    inline const juce::String escape   { "escape" };
    inline const juce::String dist     { "dist" };
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

// Raw atomic pointers into the APVTS, read lock-free from the audio thread.
struct SynthParams
{
    std::atomic<float>* gravity  = nullptr;
    std::atomic<float>* mass     = nullptr;
    std::atomic<float>* space    = nullptr;
    std::atomic<float>* sun      = nullptr;
    std::atomic<float>* collapse = nullptr;
    std::atomic<float>* escape   = nullptr;
    std::atomic<float>* dist     = nullptr;

    explicit SynthParams (juce::AudioProcessorValueTreeState& apvts);

    GravitySettings load() const;
};
