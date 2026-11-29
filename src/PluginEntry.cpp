/*  Entry point translation unit for the plugin formats.

    JUCE generates the format-specific wrapper (VST3, AU, Standalone) for this
    target; the processor itself lives in PluginProcessor.cpp so the same code
    can be reused by tests and tools. */

#include "PluginProcessor.h"
#include <JuceHeader.h>
