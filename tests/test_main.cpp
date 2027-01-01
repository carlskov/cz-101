#include "Test.h"

#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>

#include <cstdlib>

namespace testing
{
int& failureCount()
{
    static int count = 0;
    return count;
}
} // namespace testing

int main()
{
    // Timers, APVTS async updates and the editor all need the message manager.
    const juce::ScopedJuceInitialiser_GUI guiInitialiser;

    // Never read or overwrite the developer's real preset library in tests.
    const auto presetDirectory = juce::File::createTempFile ("CZ101TestPresets");
    presetDirectory.deleteFile();
    if (! presetDirectory.createDirectory().wasOk())
    {
        std::fprintf (stderr, "Could not create temporary preset directory\n");
        return 1;
    }

    const auto presetPath = presetDirectory.getFullPathName();
#if JUCE_WINDOWS
    if (_putenv_s ("CZ101_PRESET_DIR", presetPath.toRawUTF8()) != 0)
#else
    if (::setenv ("CZ101_PRESET_DIR", presetPath.toRawUTF8(), 1) != 0)
#endif
    {
        std::fprintf (stderr, "Could not isolate the test preset directory\n");
        return 1;
    }

    int passed = 0;

    for (const auto& test : testing::registry())
    {
        const int before = testing::failureCount();
        std::printf ("RUN  %s\n", test.name);
        test.fn();

        if (testing::failureCount() == before)
            ++passed;
    }

    const int total = (int) testing::registry().size();
    std::printf ("\n%d/%d tests passed, %d failed checks\n",
                 passed, total, testing::failureCount());

    presetDirectory.deleteRecursively();
    return testing::failureCount() == 0 ? 0 : 1;
}
