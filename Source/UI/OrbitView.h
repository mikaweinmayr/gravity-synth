#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../GravityEngine.h"

// The small display: every partial of the sounding notes as a glowing dot on a pitch axis.
// Partials of different notes that Gravity has pulled together get a lock ring.
class OrbitView : public juce::Component, private juce::Timer
{
public:
    OrbitView (const OrbitSnapshot& snapshot, const std::atomic<float>& distAmount);

    void paint (juce::Graphics&) override;

    // Reads the latest snapshot and repaints (called by the timer, or directly for screenshots).
    void refresh();

private:
    struct Partial
    {
        float pitch, stem, alpha;   // stem: 0..1 of the plot height
        int voice;
        juce::Colour colour;
    };

    struct Voice
    {
        int note;
        float env;
        bool sun;
    };

    void timerCallback() override;
    float xForPitch (float pitch, juce::Rectangle<float> plot) const;
    juce::Colour noteColour (float t) const;
    juce::Colour accent() const;

    const OrbitSnapshot& snapshot;
    const std::atomic<float>& dist;
    float heat = 0.0f;   // smoothed Dist amount
    std::vector<Partial> partials;
    std::vector<Voice> voices;
    std::vector<std::pair<float, float>> locks;   // pitch, stem of the ring
    int lockCount = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OrbitView)
};
