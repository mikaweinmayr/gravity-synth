#pragma once

#include "PluginProcessor.h"
#include "UI/Controls.h"
#include "UI/OrbitView.h"

class GravityEditor : public juce::AudioProcessorEditor
{
public:
    explicit GravityEditor (GravityProcessor&);
    ~GravityEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void setUpKnob (juce::Slider& slider, const juce::String& paramID, bool bipolar);
    juce::String readout (const juce::String& paramID) const;

    GravityProcessor& gravityProcessor;
    GravityLookAndFeel lookAndFeel;

    OrbitView orbitView;
    juce::Slider gravityKnob, distKnob;
    XYPad pad;
    OrbitToggle sunButton, collapseButton, escapeButton;

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;
    std::unique_ptr<SliderAttachment> gravityAttachment, distAttachment;
    std::unique_ptr<ButtonAttachment> sunAttachment, collapseAttachment, escapeAttachment;

    // Layout, filled in by resized() and shared with paint().
    juce::Rectangle<int> header, gravityPanel, padPanel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GravityEditor)
};
