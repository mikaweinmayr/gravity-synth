#include "PluginEditor.h"

using namespace juce;

namespace
{
    constexpr int windowWidth  = 680;
    constexpr int windowHeight = 668;
    constexpr int margin       = 24;

    // 24 x 24 stroke icons, matching the mockup.
    const char* sunIcon      = "M12 7.5a4.5 4.5 0 1 0 0.001 0Z M12 2.5v2.5M12 19v2.5M2.5 12H5M19 12h2.5M5.3 5.3l1.8 1.8M16.9 16.9l1.8 1.8M5.3 18.7l1.8-1.8M16.9 7.1l1.8-1.8";
    const char* collapseIcon = "M12 10a2 2 0 1 0 0.001 0Z M3 3l5.5 5.5M21 3l-5.5 5.5M3 21l5.5-5.5M21 21l-5.5-5.5M8.5 4.5v4h-4M15.5 4.5v4h4M8.5 19.5v-4h-4M15.5 19.5v-4h4";
    const char* escapeIcon   = "M5 19a9 9 0 0 1 4-12 M19 19a9 9 0 0 0-4-12 M12 15V3M8.5 6.5L12 3l3.5 3.5";

    void drawPanel (Graphics& g, Rectangle<int> area)
    {
        g.setColour (Theme::panel);
        g.fillRoundedRectangle (area.toFloat(), 14.0f);
        g.setColour (Theme::border);
        g.drawRoundedRectangle (area.toFloat().reduced (0.5f), 14.0f, 1.0f);
    }
}

GravityEditor::GravityEditor (GravityProcessor& p)
    : AudioProcessorEditor (p),
      gravityProcessor (p),
      orbitView (p.getOrbitSnapshot(), *p.apvts.getRawParameterValue (ParamIDs::dist)),
      pad (*p.apvts.getParameter (ParamIDs::space), *p.apvts.getParameter (ParamIDs::mass)),
      sunButton ("Sun", sunIcon),
      collapseButton ("Collapse", collapseIcon),
      escapeButton ("Escape", escapeIcon)
{
    setLookAndFeel (&lookAndFeel);

    addAndMakeVisible (orbitView);
    addAndMakeVisible (pad);
    pad.onChange = [this] { repaint (padPanel); };

    setUpKnob (gravityKnob, ParamIDs::gravity, true);
    setUpKnob (distKnob, ParamIDs::dist, false);
    gravityAttachment = std::make_unique<SliderAttachment> (p.apvts, ParamIDs::gravity, gravityKnob);
    distAttachment    = std::make_unique<SliderAttachment> (p.apvts, ParamIDs::dist, distKnob);

    for (auto* b : { &sunButton, &collapseButton, &escapeButton })
        addAndMakeVisible (b);

    sunAttachment      = std::make_unique<ButtonAttachment> (p.apvts, ParamIDs::sun, sunButton);
    collapseAttachment = std::make_unique<ButtonAttachment> (p.apvts, ParamIDs::collapse, collapseButton);
    escapeAttachment   = std::make_unique<ButtonAttachment> (p.apvts, ParamIDs::escape, escapeButton);

    setSize (windowWidth, windowHeight);
}

GravityEditor::~GravityEditor()
{
    setLookAndFeel (nullptr);
}

void GravityEditor::setUpKnob (Slider& slider, const String& paramID, bool bipolar)
{
    slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    slider.getProperties().set ("bipolar", bipolar);
    slider.setTitle (gravityProcessor.apvts.getParameter (paramID)->getName (32));

    if (auto* param = gravityProcessor.apvts.getParameter (paramID))
        slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));

    slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible (slider);
}

String GravityEditor::readout (const String& paramID) const
{
    return gravityProcessor.apvts.getParameter (paramID)->getCurrentValueAsText().toUpperCase();
}

void GravityEditor::resized()
{
    auto area = getLocalBounds().reduced (margin);

    header = area.removeFromTop (56);
    area.removeFromTop (16);

    auto controls = area.removeFromTop (260);
    gravityPanel = controls.removeFromLeft ((controls.getWidth() - 16) / 2);
    controls.removeFromLeft (16);
    padPanel = controls;

    gravityKnob.setBounds (Rectangle<int> (180, 170).withCentre ({ gravityPanel.getCentreX(), gravityPanel.getY() + 42 + 85 }));
    pad.setBounds (Rectangle<int> (200, 200).withCentre ({ padPanel.getCentreX(), padPanel.getY() + 20 + 100 }));
    area.removeFromTop (12);

    // One row: the three toggles and the Dist knob, evenly spaced. The toggles have room above
    // their circle (centre 46 px down) so the glow is not clipped; the Dist knob lines up with it.
    auto row = area.removeFromTop (112);
    const int step = row.getWidth() / 4;
    auto slot = [&] (int i) { return row.getX() + step * i + step / 2; };
    sunButton.setBounds      (Rectangle<int> (100, 100).withCentre ({ slot (0), row.getY() + 50 }));
    collapseButton.setBounds (Rectangle<int> (100, 100).withCentre ({ slot (1), row.getY() + 50 }));
    escapeButton.setBounds   (Rectangle<int> (100, 100).withCentre ({ slot (2), row.getY() + 50 }));
    distKnob.setBounds (Rectangle<int> (80, 72).withCentre ({ slot (3), row.getY() + 42 }));
    area.removeFromTop (12);

    orbitView.setBounds (area);
}

void GravityEditor::paint (Graphics& g)
{
    g.fillAll (Theme::background);

    // Header: orbit logo, title, tagline, divider.
    {
        // Logo drawn in a 26-unit box (as in the mockup), scaled up.
        constexpr float logoScale = 38.0f / 26.0f;
        const Point<float> logoCentre { (float) header.getX() + 19.0f, (float) header.getCentreY() - 7.0f };
        Path orbit;
        orbit.addEllipse (-11.5f * logoScale, -5.0f * logoScale, 23.0f * logoScale, 10.0f * logoScale);
        orbit.applyTransform (AffineTransform::rotation (degreesToRadians (-25.0f)).translated (logoCentre));
        g.setColour (Theme::accent.withAlpha (0.6f));
        g.strokePath (orbit, PathStrokeType (1.6f));
        g.setColour (Theme::accent);
        g.drawEllipse (Rectangle<float> (9.0f * logoScale, 9.0f * logoScale).withCentre (logoCentre), 2.2f);
        g.fillEllipse (Rectangle<float> (4.6f, 4.6f).withCentre (logoCentre + Point<float> (10.0f, -4.0f) * logoScale));

        auto titleRow = header.withTrimmedBottom (14).toFloat();
        g.setFont (Theme::font (Theme::Face::bold, 30.0f, 0.3f));
        g.setColour (Theme::title);
        g.drawText ("GRAVITY", titleRow.withTrimmedLeft (54.0f), Justification::centredLeft);


        g.setColour (Theme::border);
        g.fillRect (header.getX(), header.getBottom() - 1, header.getWidth(), 1);
    }

    drawPanel (g, gravityPanel);
    drawPanel (g, padPanel);

    const auto sectionFont = Theme::font (Theme::Face::medium, 12.0f, 0.24f);
    const auto monoSmall   = Theme::font (Theme::Face::mono, 10.0f, 0.1f);
    const auto monoValue   = Theme::font (Theme::Face::mono, 13.0f, 0.08f);

    // Gravity panel.
    {
        auto inner = gravityPanel.reduced (20);
        g.setFont (sectionFont);
        g.setColour (Theme::label);
        g.drawText ("GRAVITY", inner.removeFromTop (16), Justification::centredLeft);

        const auto knob = gravityKnob.getBounds();
        auto ends = Rectangle<int> (knob.getX() - 6, knob.getBottom() - 20, knob.getWidth() + 12, 14);
        g.setFont (monoSmall);
        g.setColour (Theme::muted);
        g.drawText ("REPEL", ends, Justification::centredLeft);
        g.drawText ("ATTRACT", ends, Justification::centredRight);

        g.setFont (monoValue);
        g.setColour (Theme::accent);
        g.drawText (readout (ParamIDs::gravity), Rectangle<int> (inner.getX(), knob.getBottom() + 6, inner.getWidth(), 18),
                    Justification::centred);
    }

    // Mass / Space panel: just the pad and its readout.
    {
        const auto padArea = pad.getBounds();
        const auto mass  = gravityProcessor.apvts.getParameter (ParamIDs::mass)->getValue();
        const auto space = gravityProcessor.apvts.getParameter (ParamIDs::space)->getValue();
        g.setFont (monoValue);
        g.setColour (Theme::accent);
        g.drawText ("MASS " + String (roundToInt (mass * 100.0f)) + String::fromUTF8 ("%  ·  SPACE ") + String (roundToInt (space * 100.0f)) + "%",
                    Rectangle<int> (padPanel.getX(), padArea.getBottom() + 8, padPanel.getWidth(), 18), Justification::centred);
    }

    // Dist label and readout under its knob.
    {
        const auto knob = distKnob.getBounds();
        g.setFont (Theme::font (Theme::Face::medium, 11.5f, 0.2f));
        g.setColour (Theme::label);
        g.drawText ("DIST", Rectangle<int> (knob.getX() - 20, knob.getBottom() + 2, knob.getWidth() + 40, 16), Justification::centred);
        g.setFont (Theme::font (Theme::Face::mono, 12.0f));
        g.setColour (Theme::accent);
        g.drawText (readout (ParamIDs::dist), Rectangle<int> (knob.getX() - 20, knob.getBottom() + 18, knob.getWidth() + 40, 16),
                    Justification::centred);
    }
}
