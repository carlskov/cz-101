#include "Test.h"

#include <juce_events/juce_events.h>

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

    return testing::failureCount() == 0 ? 0 : 1;
}
