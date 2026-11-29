#include "PluginEditor.h"
#include "PluginProcessor.h"

#include <juce_graphics/juce_graphics.h>

/** Renders the editor into a PNG without opening a window. */
#include <cstdio>
#include <memory>
#include <string>

namespace
{
// JUCE applies the transform for a child component's position itself when
// paint() is called, so only the clip needs to follow the hierarchy.
void paintTree (juce::Graphics& g, juce::Component& c, juce::Point<int> offset)
{
    juce::Graphics::ScopedSaveState state (g);
    g.addTransform (juce::AffineTransform::translation ((float) offset.x, (float) offset.y));
    g.reduceClipRegion (0, 0, c.getWidth(), c.getHeight());
    c.paint (g);

    for (auto* child : c.getChildren())
        if (child->isVisible())
            paintTree (g, *child, offset + child->getPosition());
}

void draw (const juce::Image& image, juce::Component& editor)
{
    juce::Graphics g (image);
    paintTree (g, editor, {});
}
} // namespace

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;

    const std::string path = argc > 1 ? argv[1] : "cz101_editor.png";

    cz101::CZ101Processor processor;
    processor.prepareToPlay (48000.0, 512);

    // Let a chord sound so the scope has something to show.
    processor.keyboard().noteOn (1, 48, 0.9f);
    processor.keyboard().noteOn (1, 60, 0.9f);
    processor.keyboard().noteOn (1, 64, 0.9f);

    {
        juce::AudioBuffer<float> block (2, 512);
        juce::MidiBuffer midi;

        for (int i = 0; i < 200; ++i)
            processor.processBlock (block, midi);
    }

    std::unique_ptr<juce::AudioProcessorEditor> editor (cz101::makeEditor (processor));
    editor->setSize (1180, 720);

    juce::Image image (juce::Image::ARGB, editor->getWidth(), editor->getHeight(), true);
    draw (image, *editor);

    juce::File file (juce::File::getCurrentWorkingDirectory().getChildFile (path));
    file.deleteFile();
    juce::FileOutputStream stream (file);

    if (! stream.openedOk())
    {
        std::printf ("could not open %s\n", file.getFullPathName().toRawUTF8());
        return 1;
    }

    juce::PNGImageFormat png;
    png.writeImageToStream (image, stream);
    std::printf ("wrote %s\n", file.getFullPathName().toRawUTF8());
    return 0;
}
