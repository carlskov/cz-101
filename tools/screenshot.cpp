#include "PluginEditor.h"
#include "PluginProcessor.h"

#include <juce_graphics/juce_graphics.h>

/** Renders the editor into a PNG without opening a window.

    usage: cz101_screenshot [image-path] [width] [height] [--tree]
                            [--env8-expanded] [--wave-l1 | --wave-l2 | --wave-mix]
                            [--line-select=N] [--legacy] [--note=N]
                            [--env8-case=release|instant|extreme|sustain-end|keyfollow] */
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

bool applyTimingCase (cz101::CZ101Processor& processor, const std::string& name)
{
    if (name.empty())
        return true;

    auto patch = cz101::Parameters::readPatch (processor.parameters());
    patch.use8StageEnvelopes = true;
    auto& env = patch.dcaEnv8;
    env.enabled = true;
    env.kind = 0;
    env.keyFollowScale = 0;
    env.sustainStep = -1;
    for (auto& step : env.steps)
    {
        step.rate = 50;
        step.level = 0;
        step.directionDown = false;
    }

    if (name == "instant")
    {
        env.endStep = 7;
    }
    else if (name == "extreme")
    {
        env.endStep = 1;
        env.steps[0].rate = 0;
        env.steps[0].level = 99;
        env.steps[1].rate = 99;
        env.steps[1].directionDown = true;
    }
    else if (name == "sustain-end")
    {
        env.endStep = 3;
        env.sustainStep = 3;
        for (int i = 0; i < 4; ++i)
        {
            env.steps[i].rate = 40 + i * 10;
            env.steps[i].level = 20 + i * 20;
            env.steps[i].directionDown = i == 3;
        }
    }
    else if (name == "keyfollow")
    {
        env.endStep = 3;
        env.sustainStep = 1;
        env.keyFollowScale = 255;
        const int rates[] = { 20, 30, 40, 50 };
        const int levels[] = { 30, 80, 50, 0 };
        for (int i = 0; i < 4; ++i)
        {
            env.steps[i].rate = rates[i];
            env.steps[i].level = levels[i];
            env.steps[i].directionDown = i >= 2;
        }
    }
    else if (name == "release")
    {
        env.endStep = 5;
        env.sustainStep = 2;
        const int rates[] = { 40, 55, 70, 35, 80, 99 };
        const int levels[] = { 30, 75, 50, 85, 40, 0 };
        for (int i = 0; i < 6; ++i)
        {
            env.steps[i].rate = rates[i];
            env.steps[i].level = levels[i];
        }
        env.steps[0].directionDown = false;
        env.steps[1].directionDown = false;
        env.steps[2].directionDown = true;
        env.steps[3].directionDown = false;
        env.steps[4].directionDown = true;
        env.steps[5].directionDown = true;
    }
    else
        return false;

    cz101::Parameters::applyPatch (processor.parameters(), patch);
    return true;
}
} // namespace

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;

    std::string path = "cz101_editor.png";
    int width = 1180;
    int height = 720;
    bool dumpTree_ = false;
    bool expanded = false;
    bool legacy = false;
    int lineSelect = -1;
    int note = -1;
    std::string timingCase;
    auto waveView = cz101::WaveformView::mix;

    for (int i = 1; i < argc; ++i)
    {
        const std::string arg = argv[i];

        if (arg == "--tree") { dumpTree_ = true; continue; }
        if (arg == "--env8-expanded") { expanded = true; continue; }
        if (arg == "--legacy") { legacy = true; continue; }
        if (arg == "--wave-l1") { waveView = cz101::WaveformView::line1; continue; }
        if (arg == "--wave-l2") { waveView = cz101::WaveformView::line2; continue; }
        if (arg == "--wave-mix") { waveView = cz101::WaveformView::mix; continue; }
        if (arg.rfind ("--line-select=", 0) == 0)
        {
            lineSelect = std::atoi (arg.substr (arg.find ('=') + 1).c_str());
            continue;
        }
        if (arg.rfind ("--note=", 0) == 0)
        {
            note = std::atoi (arg.substr (arg.find ('=') + 1).c_str());
            continue;
        }
        if (arg.rfind ("--env8-case=", 0) == 0)
        {
            timingCase = arg.substr (arg.find ('=') + 1);
            continue;
        }
        if (i == 1)          { path = arg; continue; }
        if (i == 2)          { width = std::atoi (argv[i]); continue; }
        if (i == 3)          { height = std::atoi (argv[i]); continue; }
    }

    cz101::CZ101Processor processor;
    if (! applyTimingCase (processor, timingCase))
    {
        std::fprintf (stderr, "unknown --env8-case=%s\n", timingCase.c_str());
        return 1;
    }
    if (lineSelect >= 0)
    {
        if (auto* parameter = processor.parameters().getParameter ("line_select"))
            parameter->setValueNotifyingHost (parameter->convertTo0to1 ((float) juce::jlimit (0, 3, lineSelect)));
    }

    if (legacy)
        processor.setEnvelopeMode (false);

    processor.prepareToPlay (48000.0, 512);

    // Let a chord sound so the scope has something to show. A single-note
    // override makes key-follow timing deterministic in screenshot fixtures.
    if (note >= 0)
        processor.keyboard().noteOn (1, juce::jlimit (0, 127, note), 0.9f);
    else
    {
        processor.keyboard().noteOn (1, 48, 0.9f);
        processor.keyboard().noteOn (1, 60, 0.9f);
        processor.keyboard().noteOn (1, 64, 0.9f);
    }

    {
        juce::AudioBuffer<float> block (2, 512);
        juce::MidiBuffer midi;

        for (int i = 0; i < 200; ++i)
            processor.processBlock (block, midi);
    }

    std::unique_ptr<juce::AudioProcessorEditor> editor (cz101::makeEditor (processor));
    if (auto* czEditor = dynamic_cast<cz101::CZ101Editor*> (editor.get()))
    {
        czEditor->setEnvelopeExpanded (expanded);
        czEditor->setWaveformView (waveView);
    }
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
