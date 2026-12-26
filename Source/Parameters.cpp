#include "Parameters.h"

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    using APF = juce::AudioParameterFloat;
    using APB = juce::AudioParameterBool;

    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    // Gravity is bipolar: left of centre repels, right attracts, centre is a plain additive synth.
    layout.add (std::make_unique<APF> (juce::ParameterID { ParamIDs::gravity, 1 }, "Gravity",
                                       juce::NormalisableRange<float> { -1.0f, 1.0f }, 0.5f,
                                       juce::AudioParameterFloatAttributes()
                                           .withStringFromValueFunction ([] (float v, int)
                                           {
                                               const auto amount = juce::String (juce::roundToInt (std::abs (v) * 100.0f)) + "%";
                                               return v < -0.005f ? "Repel " + amount
                                                    : v >  0.005f ? "Attract " + amount
                                                                  : juce::String ("Off");
                                           })));
    layout.add (std::make_unique<APF> (juce::ParameterID { ParamIDs::mass, 1 },  "Mass",  juce::NormalisableRange<float> { 0.0f, 1.0f }, 0.4f));
    layout.add (std::make_unique<APF> (juce::ParameterID { ParamIDs::space, 1 }, "Space", juce::NormalisableRange<float> { 0.0f, 1.0f }, 0.3f));

    layout.add (std::make_unique<APB> (juce::ParameterID { ParamIDs::sun, 1 },      "Sun",      false));
    layout.add (std::make_unique<APB> (juce::ParameterID { ParamIDs::collapse, 1 }, "Collapse", false));
    layout.add (std::make_unique<APB> (juce::ParameterID { ParamIDs::escape, 1 },   "Escape",   false));
    layout.add (std::make_unique<APF> (juce::ParameterID { ParamIDs::dist, 1 }, "Dist", juce::NormalisableRange<float> { 0.0f, 1.0f }, 0.0f,
                                       juce::AudioParameterFloatAttributes()
                                           .withStringFromValueFunction ([] (float v, int)
                                           {
                                               return v < 0.005f ? juce::String ("Off")
                                                                 : juce::String (juce::roundToInt (v * 100.0f)) + "%";
                                           })));

    return layout;
}

SynthParams::SynthParams (juce::AudioProcessorValueTreeState& apvts)
{
    auto get = [&apvts] (const juce::String& id)
    {
        auto* p = apvts.getRawParameterValue (id);
        jassert (p != nullptr);
        return p;
    };

    gravity  = get (ParamIDs::gravity);
    mass     = get (ParamIDs::mass);
    space    = get (ParamIDs::space);
    sun      = get (ParamIDs::sun);
    collapse = get (ParamIDs::collapse);
    escape   = get (ParamIDs::escape);
    dist     = get (ParamIDs::dist);
}

GravitySettings SynthParams::load() const
{
    GravitySettings s;
    s.gravity  = gravity->load();
    s.mass     = mass->load();
    s.space    = space->load();
    s.sun      = sun->load() > 0.5f;
    s.collapse = collapse->load() > 0.5f;
    s.escape   = escape->load() > 0.5f;
    s.dist     = dist->load();
    return s;
}
