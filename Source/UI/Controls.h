#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Theme.h"

// Draws the rotary knobs: a track arc, a glowing value arc and a body with a pointer.
// Set the slider property "bipolar" to grow the arc from 12 o'clock instead of the start.
class GravityLookAndFeel : public juce::LookAndFeel_V4
{
public:
    GravityLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height, float sliderPos,
                           float startAngle, float endAngle, juce::Slider&) override;
};

// Two parameters on one square: x = Space, y = Mass. Drag to move, double-click to reset.
class XYPad : public juce::Component
{
public:
    XYPad (juce::RangedAudioParameter& xParam, juce::RangedAudioParameter& yParam);

    std::function<void()> onChange;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    juce::Rectangle<float> travel() const;
    void setFromMouse (juce::Point<float> position);

    juce::RangedAudioParameter& xParam;
    juce::RangedAudioParameter& yParam;
    juce::ParameterAttachment xAttachment, yAttachment;
    float xValue = 0.0f, yValue = 0.0f;
    bool dragging = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (XYPad)
};

// Round icon toggle with its label underneath; glows purple when on.
class OrbitToggle : public juce::Button
{
public:
    OrbitToggle (const juce::String& name, const juce::String& svgIconPath);

    void paintButton (juce::Graphics&, bool isHighlighted, bool isDown) override;

private:
    juce::Path icon;   // in a 24 x 24 box, stroked

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OrbitToggle)
};
