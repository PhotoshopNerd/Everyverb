#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include "EveryverbUnitTests.h"

int main()
{
    juce::ScopedJuceInitialiser_GUI juceInit;

    juce::UnitTestRunner runner;
    runner.setAssertOnFailure(false);
    runner.runTestsInCategory("Everyverb");

    int totalFailures = 0;
    for (int i = 0; i < runner.getNumResults(); ++i)
        if (const auto* res = runner.getResult(i))
            totalFailures += res->failures;

    return (totalFailures == 0) ? 0 : 1;
}
