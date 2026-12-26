#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

// Colours and type from the approved mockup: dark grey ground, one purple accent.
namespace Theme
{
    inline const juce::Colour background   { 0xff141418 };
    inline const juce::Colour panel        { 0xff1a1a20 };
    inline const juce::Colour display      { 0xff0c0c10 };
    inline const juce::Colour padGround    { 0xff101014 };
    inline const juce::Colour grid         { 0xff22212b };
    inline const juce::Colour border       { 0xff2a2833 };
    inline const juce::Colour borderStrong { 0xff34313f };
    inline const juce::Colour knobBody     { 0xff202027 };
    inline const juce::Colour track        { 0xff2e2c38 };
    inline const juce::Colour toggleOff    { 0xff3a3746 };
    inline const juce::Colour tick         { 0xff5b5868 };
    inline const juce::Colour title        { 0xfff3f0fa };
    inline const juce::Colour text         { 0xffece9f5 };
    inline const juce::Colour label        { 0xffb9b5c8 };
    inline const juce::Colour muted        { 0xff8e8ba0 };
    inline const juce::Colour accent       { 0xffa77bff };

    // Note colours in the orbit view run from light lavender (lowest note) to deep violet.
    inline const juce::Colour noteLight    { 0xffe2d6ff };
    inline const juce::Colour noteDeep     { 0xff7f61d9 };

    // With rising Dist the orbit view heats up from purple towards these reds.
    inline const juce::Colour hotLight     { 0xffffc4b8 };
    inline const juce::Colour hotDeep      { 0xffe5484d };
    inline const juce::Colour hotAccent    { 0xffff5f5a };

    enum class Face { regular, medium, bold, mono };

    // `size` is in CSS-like points; `tracking` is letter spacing as a fraction of the size.
    juce::Font font (Face face, float size, float tracking = 0.0f);

    // Soft glow behind a path, used for active arcs, buttons and the pad dot.
    void glow (juce::Graphics& g, const juce::Path& path, juce::Colour colour, int radius);
}
