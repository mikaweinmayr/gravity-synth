#include "Controls.h"

using namespace juce;

//==============================================================================
GravityLookAndFeel::GravityLookAndFeel()
{
    setColour (ResizableWindow::backgroundColourId, Theme::background);
}

void GravityLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int width, int height, float sliderPos,
                                           float startAngle, float endAngle, Slider& slider)
{
    const auto bounds = Rectangle<int> (x, y, width, height).toFloat();
    const bool large  = bounds.getWidth() > 140.0f;
    const float line  = large ? 6.0f : 4.0f;
    const float r     = jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f - line - 4.0f;
    const auto centre = Point<float> (bounds.getCentreX(), bounds.getY() + r + line + 4.0f);

    const bool bipolar = slider.getProperties()["bipolar"];
    const float angle  = startAngle + sliderPos * (endAngle - startAngle);
    const float from   = bipolar ? (startAngle + endAngle) * 0.5f : startAngle;

    Path trackArc;
    trackArc.addCentredArc (centre.x, centre.y, r, r, 0.0f, startAngle, endAngle, true);
    g.setColour (Theme::track);
    g.strokePath (trackArc, PathStrokeType (line, PathStrokeType::curved, PathStrokeType::rounded));

    if (std::abs (angle - from) > 0.01f)
    {
        Path valueArc;
        valueArc.addCentredArc (centre.x, centre.y, r, r, 0.0f, jmin (from, angle), jmax (from, angle), true);
        Path stroked;
        PathStrokeType (line, PathStrokeType::curved, PathStrokeType::rounded).createStrokedPath (stroked, valueArc);
        Theme::glow (g, stroked, Theme::accent.withAlpha (0.7f), large ? 10 : 7);
        g.setColour (Theme::accent);
        g.fillPath (stroked);
    }

    if (bipolar)
    {
        // Tick marking the neutral centre.
        g.setColour (Theme::tick);
        g.drawLine (centre.x, centre.y - r - line * 0.5f - 3.0f, centre.x, centre.y - r + line * 0.5f + 3.0f, 2.0f);
    }

    const float body = r * 0.74f;
    g.setColour (Theme::knobBody);
    g.fillEllipse (Rectangle<float> (body * 2.0f, body * 2.0f).withCentre (centre));
    g.setColour (Theme::borderStrong);
    g.drawEllipse (Rectangle<float> (body * 2.0f, body * 2.0f).withCentre (centre), 1.5f);

    if (large)
    {
        const float ring = r * 0.6f;
        g.setColour (Theme::border);
        g.drawEllipse (Rectangle<float> (ring * 2.0f, ring * 2.0f).withCentre (centre), 1.0f);
    }

    const auto inner = centre.getPointOnCircumference (r * (large ? 0.26f : 0.25f), angle);
    const auto outer = centre.getPointOnCircumference (r * (large ? 0.62f : 0.65f), angle);
    g.setColour (Theme::accent);
    g.drawLine ({ inner, outer }, large ? 4.0f : 3.0f);

    if (large)
    {
        g.setColour (Theme::borderStrong);
        g.fillEllipse (Rectangle<float> (10.0f, 10.0f).withCentre (centre));
    }
}

//==============================================================================
XYPad::XYPad (RangedAudioParameter& x, RangedAudioParameter& y)
    : xParam (x), yParam (y),
      xAttachment (x, [this] (float v) { xValue = xParam.convertTo0to1 (v); repaint(); if (onChange) onChange(); }),
      yAttachment (y, [this] (float v) { yValue = yParam.convertTo0to1 (v); repaint(); if (onChange) onChange(); })
{
    setTitle ("Mass and Space");
    setMouseCursor (MouseCursor::CrosshairCursor);
    xAttachment.sendInitialUpdate();
    yAttachment.sendInitialUpdate();
}

Rectangle<float> XYPad::travel() const
{
    // Keep the whole dot inside the pad at the extremes.
    return getLocalBounds().toFloat().reduced (10.0f);
}

void XYPad::paint (Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    Path outline;
    outline.addRoundedRectangle (bounds.reduced (0.5f), 10.0f);

    g.setColour (Theme::padGround);
    g.fillPath (outline);

    {
        Graphics::ScopedSaveState clip (g);
        g.reduceClipRegion (outline);
        g.setColour (Theme::grid);
        const float step = bounds.getWidth() / 8.0f;
        for (int i = 1; i < 8; ++i)
        {
            g.fillRect (bounds.getX() + step * (float) i, bounds.getY(), 1.0f, bounds.getHeight());
            g.fillRect (bounds.getX(), bounds.getY() + step * (float) i, bounds.getWidth(), 1.0f);
        }
    }

    g.setColour (Theme::borderStrong);
    g.strokePath (outline, PathStrokeType (1.0f));

    g.setFont (Theme::font (Theme::Face::mono, 9.5f, 0.08f));
    g.setColour (Theme::muted);
    g.drawText (String::fromUTF8 ("PAD · WIDE"), bounds.reduced (10.0f, 8.0f).removeFromTop (12.0f), Justification::centredRight);
    g.drawText (String::fromUTF8 ("PLUCK · DRY"), bounds.reduced (10.0f, 8.0f).removeFromBottom (12.0f), Justification::centredLeft);

    const auto area = travel();
    const Point<float> dot { area.getX() + xValue * area.getWidth(), area.getBottom() - yValue * area.getHeight() };

    g.setColour (Theme::accent.withAlpha (dragging ? 0.6f : 0.4f));
    g.fillRect (dot.x - 0.5f, bounds.getY(), 1.0f, bounds.getHeight());
    g.fillRect (bounds.getX(), dot.y - 0.5f, bounds.getWidth(), 1.0f);

    Path dotPath;
    dotPath.addEllipse (Rectangle<float> (18.0f, 18.0f).withCentre (dot));
    Theme::glow (g, dotPath, Theme::accent, 14);
    g.setColour (Theme::accent.withAlpha (0.18f));
    g.fillEllipse (Rectangle<float> (28.0f, 28.0f).withCentre (dot));
    g.setColour (Theme::accent);
    g.fillPath (dotPath);
}

void XYPad::setFromMouse (Point<float> position)
{
    const auto area = travel();
    const float nx = jlimit (0.0f, 1.0f, (position.x - area.getX()) / area.getWidth());
    const float ny = jlimit (0.0f, 1.0f, (area.getBottom() - position.y) / area.getHeight());
    xAttachment.setValueAsPartOfGesture (xParam.convertFrom0to1 (nx));
    yAttachment.setValueAsPartOfGesture (yParam.convertFrom0to1 (ny));
}

void XYPad::mouseDown (const MouseEvent& e)
{
    dragging = true;
    xAttachment.beginGesture();
    yAttachment.beginGesture();
    setFromMouse (e.position);
}

void XYPad::mouseDrag (const MouseEvent& e)
{
    setFromMouse (e.position);
}

void XYPad::mouseUp (const MouseEvent&)
{
    dragging = false;
    xAttachment.endGesture();
    yAttachment.endGesture();
    repaint();
}

void XYPad::mouseDoubleClick (const MouseEvent&)
{
    xAttachment.setValueAsCompleteGesture (xParam.convertFrom0to1 (xParam.getDefaultValue()));
    yAttachment.setValueAsCompleteGesture (yParam.convertFrom0to1 (yParam.getDefaultValue()));
}

//==============================================================================
OrbitToggle::OrbitToggle (const String& name, const String& svgIconPath)
    : Button (name), icon (Drawable::parseSVGPath (svgIconPath))
{
    setClickingTogglesState (true);
    setTitle (name);
}

void OrbitToggle::paintButton (Graphics& g, bool isHighlighted, bool)
{
    const bool on = getToggleState();
    const auto bounds = getLocalBounds().toFloat();
    const auto circle = Rectangle<float> (52.0f, 52.0f).withCentre ({ bounds.getCentreX(), bounds.getY() + 46.0f });

    Path ring;
    ring.addEllipse (circle.reduced (0.75f));

    if (on)
    {
        Theme::glow (g, ring, Theme::accent.withAlpha (0.55f), 18);
        g.setColour (Theme::accent.withAlpha (0.16f));
        g.drawEllipse (circle.expanded (2.5f), 4.0f);
    }

    g.setColour (Theme::panel);
    g.fillPath (ring);
    g.setColour (on ? Theme::accent : (isHighlighted ? Theme::muted : Theme::toggleOff));
    g.strokePath (ring, PathStrokeType (1.5f));

    const auto iconBox = Rectangle<float> (24.0f, 24.0f).withCentre (circle.getCentre());
    auto iconPath = icon;
    iconPath.applyTransform (AffineTransform::translation (iconBox.getX(), iconBox.getY()));
    g.setColour (on ? Theme::accent : Theme::muted);
    g.strokePath (iconPath, PathStrokeType (1.6f, PathStrokeType::curved, PathStrokeType::rounded));

    g.setFont (Theme::font (Theme::Face::medium, 11.5f, 0.2f));
    g.setColour (on ? Theme::text : Theme::muted);
    g.drawText (getName().toUpperCase(), bounds.withTop (circle.getBottom() + 8.0f).withHeight (16.0f),
                Justification::centredTop);
}
