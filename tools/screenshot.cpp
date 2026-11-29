#include "PluginEditor.h"
#include "PluginProcessor.h"

#include <juce_graphics/juce_graphics.h>

/** Renders the editor into a PNG without opening a window.

    usage: cz101_screenshot [image-path] [width] [height] [--tree] */
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>

namespace
{
// Walks the component tree the way a real repaint would: each component is
// painted in its own coordinate space (one translation per level, relative to
// its parent) and clipped to its own bounds, which also clips grandchildren
// to their ancestors.
void paintTree (juce::Graphics& g, juce::Component& c)
{
    juce::Graphics::ScopedSaveState state (g);
    g.reduceClipRegion (0, 0, c.getWidth(), c.getHeight());
    c.paint (g);

    for (auto* child : c.getChildren())
    {
        if (! child->isVisible())
            continue;

        juce::Graphics::ScopedSaveState childState (g);
        g.addTransform (juce::AffineTransform::translation ((float) child->getX(),
                                                            (float) child->getY()));
        paintTree (g, *child);
    }
}

void draw (const juce::Image& image, juce::Component& editor)
{
    juce::Graphics g (image);
    paintTree (g, editor);
}

// Debug aid: prints the component tree with bounds so layout problems can be
// diagnosed without opening a window or attaching a debugger.
void dumpTree (const juce::Component& c, int depth)
{
    std::printf ("%*s(%d, %d) %dx%d%s\n", depth * 2, "",
                 c.getX(), c.getY(), c.getWidth(), c.getHeight(),
                 c.isVisible() ? "" : "  (hidden)");

    for (auto* child : c.getChildren())
        dumpTree (*child, depth + 1);
}
} // namespace

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;

    std::string path = "cz101_editor.png";
    int width = 1180;
    int height = 720;
    bool dumpTree_ = false;

    for (int i = 1; i < argc; ++i)
    {
        const std::string arg = argv[i];

        if (arg == "--tree") { dumpTree_ = true; continue; }
        if (i == 1)          { path = arg; continue; }
        if (i == 2)          { width = std::atoi (argv[i]); continue; }
        if (i == 3)          { height = std::atoi (argv[i]); continue; }
    }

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
    editor->setSize (width, height);

    if (dumpTree_)
        dumpTree (*editor, 0);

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
    std::printf ("wrote %s (%dx%d)\n", file.getFullPathName().toRawUTF8(), width, height);
    return 0;
}
