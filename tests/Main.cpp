#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>

// Запуск всех juce::UnitTest. Код возврата 0 только если не упал ни один тест.
int main()
{
    juce::ScopedJuceInitialiser_GUI init;

    struct ConsoleRunner : juce::UnitTestRunner
    {
        void logMessage(const juce::String& m) override { std::cout << m.toStdString() << std::endl; }
    };

    ConsoleRunner runner;
    runner.setAssertOnFailure(false);
    runner.runTestsInCategory("IRLoader");

    int failures = 0;
    for (int i = 0; i < runner.getNumResults(); ++i)
        if (auto* r = runner.getResult(i))
            failures += r->failures;

    std::cout << "\nИтого провалов: " << failures << std::endl;
    return failures == 0 ? 0 : 1;
}
