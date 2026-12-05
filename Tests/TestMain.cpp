#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include "EveryverbUnitTests.h"
#include <exception>
#include <iostream>

namespace
{
class ConsoleUnitTestRunner final : public juce::UnitTestRunner
{
public:
    void logMessage(const juce::String& message) override
    {
        std::cout << message << std::endl;
    }
};
} // namespace

int main()
{
    try
    {
        juce::ScopedJuceInitialiser_GUI juceInit;

        ConsoleUnitTestRunner runner;
        runner.setAssertOnFailure(false);
        runner.runTestsInCategory("Everyverb");

        int totalFailures = 0;
        for (int i = 0; i < runner.getNumResults(); ++i)
            if (const auto* res = runner.getResult(i))
                totalFailures += res->failures;

        std::cout << "Total test suites: " << runner.getNumResults()
                  << ", total failures: " << totalFailures << std::endl;

        return (totalFailures == 0) ? 0 : 1;
    }
    catch (const std::exception& e)
    {
        std::cerr << "Unhandled exception in EveryverbTests: " << e.what() << std::endl;
        return 1;
    }
    catch (...)
    {
        std::cerr << "Unknown unhandled exception in EveryverbTests." << std::endl;
        return 1;
    }
}
