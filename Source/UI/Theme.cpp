#include "Theme.h"
#include "BinaryData.h"

namespace
{
    // Typefaces are shared between editor instances and released with the last one.
    struct Typefaces
    {
        static juce::Typeface::Ptr load (const char* data, int size)
        {
            return juce::Typeface::createSystemTypefaceFor (data, (size_t) size);
        }

        juce::Typeface::Ptr regular = load (BinaryData::SpaceGroteskRegular_ttf, BinaryData::SpaceGroteskRegular_ttfSize);
        juce::Typeface::Ptr medium  = load (BinaryData::SpaceGroteskMedium_ttf,  BinaryData::SpaceGroteskMedium_ttfSize);
        juce::Typeface::Ptr bold    = load (BinaryData::SpaceGroteskBold_ttf,    BinaryData::SpaceGroteskBold_ttfSize);
        juce::Typeface::Ptr mono    = load (BinaryData::JetBrainsMonoRegular_ttf, BinaryData::JetBrainsMonoRegular_ttfSize);
    };
}

juce::Font Theme::font (Face face, float size, float tracking)
{
    juce::SharedResourcePointer<Typefaces> faces;

    juce::Typeface::Ptr typeface;
    switch (face)
    {
        case Face::regular: typeface = faces->regular; break;
        case Face::medium:  typeface = faces->medium;  break;
        case Face::bold:    typeface = faces->bold;    break;
        case Face::mono:    typeface = faces->mono;    break;
    }

    return juce::Font (juce::FontOptions (typeface).withPointHeight (size).withKerningFactor (tracking));
}

void Theme::glow (juce::Graphics& g, const juce::Path& path, juce::Colour colour, int radius)
{
    juce::DropShadow (colour, radius, {}).drawForPath (g, path);
}
