// Renders the editor to ui_snapshot_dist<N>.png (optional arg: dist 0..1) with a chord held, for checking the UI without a DAW.
#include "../Source/PluginProcessor.h"
#include "../Source/UI/OrbitView.h"

int main (int argc, char* argv[])
{
    const float dist = argc > 1 ? (float) std::atof (argv[1]) : 0.25f;

    juce::ScopedJuceInitialiser_GUI gui;

    GravityProcessor processor;
    processor.setPlayConfigDetails (0, 2, 48000.0, 512);
    processor.prepareToPlay (48000.0, 512);
    processor.apvts.getParameter ("sun")->setValueNotifyingHost (1.0f);
    processor.apvts.getParameter ("dist")->setValueNotifyingHost (dist);

    juce::AudioBuffer<float> buffer (2, 512);
    juce::MidiBuffer midi;
    for (int note : { 48, 52, 55 })
        midi.addEvent (juce::MidiMessage::noteOn (1, note, 0.8f), 0);

    for (int block = 0; block < 48000 * 2 / 512; ++block)
    {
        processor.processBlock (buffer, midi);
        midi.clear();
    }

    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    for (auto* child : editor->getChildren())
        if (auto* orbit = dynamic_cast<OrbitView*> (child))
            for (int frame = 0; frame < 40; ++frame)   // let the colour easing settle
                orbit->refresh();

    const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 2.0f);
    auto file = juce::File::getCurrentWorkingDirectory().getChildFile ("ui_snapshot_dist" + juce::String (juce::roundToInt (dist * 100)) + ".png");
    file.deleteFile();
    juce::FileOutputStream out (file);
    juce::PNGImageFormat().writeImageToStream (image, out);
    std::printf ("wrote %s (%d x %d)\n", file.getFullPathName().toRawUTF8(), image.getWidth(), image.getHeight());
    return 0;
}
