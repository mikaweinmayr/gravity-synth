#include "OrbitView.h"
#include "Theme.h"

using namespace juce;

namespace
{
    constexpr float lowPitch  = 34.0f;    // a little below C2
    constexpr float highPitch = 106.0f;   // a little above C7
    constexpr float lockGap   = 0.04f;    // semitones: partials this close count as locked
    constexpr float fullLevel = 0.7f;     // partial level drawn at full height
    constexpr float lockMinStem = 0.25f;  // only clearly audible partials get a lock ring
}

OrbitView::OrbitView (const OrbitSnapshot& s, const std::atomic<float>& distAmount)
    : snapshot (s), dist (distAmount)
{
    setTitle ("Orbit view");
    setInterceptsMouseClicks (false, false);
    partials.reserve ((size_t) (GravityEngine::numSlots * GravityEngine::numPartials));
    startTimerHz (60);
}

void OrbitView::timerCallback()
{
    refresh();
}

Colour OrbitView::noteColour (float t) const
{
    return Theme::noteLight.interpolatedWith (Theme::noteDeep, t)
               .interpolatedWith (Theme::hotLight.interpolatedWith (Theme::hotDeep, t), heat);
}

Colour OrbitView::accent() const
{
    return Theme::accent.interpolatedWith (Theme::hotAccent, heat);
}

void OrbitView::refresh()
{
    // Ease towards the Dist value so the colour shift glides instead of jumping.
    heat += 0.2f * (dist.load (std::memory_order_relaxed) - heat);

    voices.clear();
    partials.clear();
    locks.clear();

    struct Slot { int index, note; };
    std::vector<Slot> active;
    for (int i = 0; i < GravityEngine::numSlots; ++i)
    {
        const int note = snapshot.voices[(size_t) i].note.load (std::memory_order_acquire);
        if (note >= 0)
            active.push_back ({ i, note });
    }

    // Lowest note gets the lightest colour.
    std::sort (active.begin(), active.end(), [] (const Slot& a, const Slot& b) { return a.note < b.note; });

    for (size_t n = 0; n < active.size(); ++n)
    {
        const auto& src = snapshot.voices[(size_t) active[n].index];
        const float env = src.env.load (std::memory_order_relaxed);
        const float t = active.size() > 1 ? (float) n / (float) (active.size() - 1) : 0.0f;
        const auto colour = noteColour (t);
        const float alpha = jlimit (0.15f, 1.0f, std::sqrt (env));

        voices.push_back ({ active[n].note, env, src.sun.load (std::memory_order_relaxed) });

        for (size_t k = 0; k < (size_t) GravityEngine::numPartials; ++k)
        {
            const float level = src.level[k].load (std::memory_order_relaxed);
            const float pitch = src.pitch[k].load (std::memory_order_relaxed);
            if (level < 1.0e-4f || pitch < lowPitch || pitch > highPitch)
                continue;

            const float stem = std::sqrt (jmin (1.0f, level / fullLevel));
            partials.push_back ({ pitch, stem, alpha, (int) n, colour });
        }
    }

    // Locks: neighbouring partials of different notes that sit (almost) on the same pitch.
    std::vector<const Partial*> byPitch;
    for (auto& p : partials)
        byPitch.push_back (&p);
    std::sort (byPitch.begin(), byPitch.end(), [] (auto* a, auto* b) { return a->pitch < b->pitch; });

    for (size_t i = 1; i < byPitch.size(); ++i)
    {
        const auto* a = byPitch[i - 1];
        const auto* b = byPitch[i];
        if (a->voice != b->voice && b->pitch - a->pitch < lockGap
            && jmin (a->stem, b->stem) > lockMinStem
            && (locks.empty() || b->pitch - locks.back().first > lockGap))
            locks.push_back ({ 0.5f * (a->pitch + b->pitch), jmax (a->stem, b->stem) });
    }

    lockCount = (int) locks.size();
    repaint();
}

float OrbitView::xForPitch (float pitch, Rectangle<float> plot) const
{
    return plot.getX() + (pitch - lowPitch) / (highPitch - lowPitch) * plot.getWidth();
}

void OrbitView::paint (Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    g.setColour (Theme::display);
    g.fillRoundedRectangle (bounds, 14.0f);

    const float plotHeight = bounds.getHeight() - 26.0f - 34.0f;
    const auto plot = Rectangle<float> (bounds.getX() + 20.0f, bounds.getBottom() - 26.0f - plotHeight,
                                        bounds.getWidth() - 40.0f, plotHeight);
    auto stemHeight = [&] (float stem) { return 6.0f + (plotHeight - 12.0f) * stem; };

    // Header: title left, held notes and lock count right.
    g.setFont (Theme::font (Theme::Face::mono, 10.5f, 0.16f));
    g.setColour (Theme::muted);
    g.drawText ("ORBIT VIEW", Rectangle<float> (16.0f, 10.0f, 200.0f, 14.0f), Justification::centredLeft);

    {
        float right = bounds.getRight() - 16.0f;
        g.setFont (Theme::font (Theme::Face::mono, 10.5f, 0.1f));

        if (! voices.empty())
        {
            const String count = String (lockCount) + " LOCKED";
            const float w = GlyphArrangement::getStringWidth (g.getCurrentFont(), count) + 2.0f;
            g.setColour (accent());
            g.drawText (count, Rectangle<float> (right - w, 10.0f, w, 14.0f), Justification::centredRight);
            right -= w + 14.0f;
        }

        // Up to four note chips, newest information on the right.
        const int shown = jmin (4, (int) voices.size());
        if ((int) voices.size() > shown)
        {
            const String more = "+" + String ((int) voices.size() - shown);
            const float w = GlyphArrangement::getStringWidth (g.getCurrentFont(), more) + 2.0f;
            g.setColour (Theme::muted);
            g.drawText (more, Rectangle<float> (right - w, 10.0f, w, 14.0f), Justification::centredRight);
            right -= w + 14.0f;
        }

        for (int i = shown - 1; i >= 0; --i)
        {
            const auto& v = voices[(size_t) i];
            const float t = voices.size() > 1 ? (float) i / (float) (voices.size() - 1) : 0.0f;
            const String name = MidiMessage::getMidiNoteName (v.note, true, true, 4);
            const float w = GlyphArrangement::getStringWidth (g.getCurrentFont(), name) + 2.0f;
            g.setColour (Theme::muted);
            g.drawText (name, Rectangle<float> (right - w, 10.0f, w, 14.0f), Justification::centredRight);
            g.setColour (noteColour (t));
            g.fillEllipse (right - w - 13.0f, 13.5f, 7.0f, 7.0f);
            right -= w + 13.0f + 14.0f;
        }
    }

    // Pitch axis.
    g.setColour (Theme::border);
    g.fillRect (plot.getX(), plot.getBottom() + 1.0f, plot.getWidth(), 1.0f);
    g.setFont (Theme::font (Theme::Face::mono, 10.0f));
    g.setColour (Theme::muted);
    for (int octave = 2; octave <= 7; ++octave)
    {
        const float x = xForPitch ((float) (12 * (octave + 1)), plot);
        g.drawText ("C" + String (octave), Rectangle<float> (x - 15.0f, plot.getBottom() + 6.0f, 30.0f, 12.0f),
                    Justification::centred);
    }

    if (partials.empty())
    {
        g.setFont (Theme::font (Theme::Face::mono, 10.5f, 0.2f));
        g.setColour (Theme::muted.withAlpha (0.7f));
        g.drawText ("PLAY A FEW NOTES", plot, Justification::centred);
        return;
    }

    // Stems first, then glowing dots on top.
    for (auto& p : partials)
    {
        const float x = xForPitch (p.pitch, plot);
        const float h = stemHeight (p.stem);
        g.setColour (p.colour.withAlpha (0.45f * p.alpha));
        g.fillRect (x - 0.75f, plot.getBottom() - h, 1.5f, h);
    }

    for (auto& p : partials)
    {
        const Point<float> c { xForPitch (p.pitch, plot), plot.getBottom() - stemHeight (p.stem) - 3.0f };
        g.setColour (p.colour.withAlpha (0.12f * p.alpha));
        g.fillEllipse (Rectangle<float> (13.0f, 13.0f).withCentre (c));
        g.setColour (p.colour.withAlpha (0.25f * p.alpha));
        g.fillEllipse (Rectangle<float> (9.0f, 9.0f).withCentre (c));
        g.setColour (p.colour.withAlpha (p.alpha));
        g.fillEllipse (Rectangle<float> (6.0f, 6.0f).withCentre (c));
    }

    // The Sun's fundamental gets a halo.
    for (size_t n = 0; n < voices.size(); ++n)
    {
        if (! voices[n].sun)
            continue;

        for (auto& p : partials)
        {
            if (p.voice == (int) n)
            {
                const Point<float> c { xForPitch (p.pitch, plot), plot.getBottom() - stemHeight (p.stem) - 3.0f };
                g.setColour (accent().withAlpha (0.5f));
                g.drawEllipse (Rectangle<float> (16.0f, 16.0f).withCentre (c), 1.0f);
                g.drawEllipse (Rectangle<float> (24.0f, 24.0f).withCentre (c), 0.75f);
                break;   // partials are pushed lowest first, so this is its lowest visible one
            }
        }
    }

    for (auto& [pitch, stem] : locks)
    {
        const Point<float> c { xForPitch (pitch, plot), plot.getBottom() - stemHeight (stem) - 3.0f };
        g.setColour (accent().withAlpha (0.18f));
        g.drawEllipse (Rectangle<float> (22.0f, 22.0f).withCentre (c), 3.0f);
        g.setColour (accent());
        g.drawEllipse (Rectangle<float> (18.0f, 18.0f).withCentre (c), 1.5f);
    }
}
