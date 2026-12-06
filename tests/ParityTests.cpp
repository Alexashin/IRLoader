#include "PluginProcessor.h"
#include "ParityScenarios.h"

namespace
{
using Processor = GuitarImpulseLoaderAudioProcessor;
constexpr float tolerance = 0.001f;

void prepare(Processor& processor)
{
    processor.setRateAndBufferSizeDetails(parity::rate, parity::blockSize);
    processor.prepareToPlay(parity::rate, parity::blockSize);
}

bool configure(Processor& processor, const parity::Scenario& scenario, const juce::File& directory)
{
    const auto set = [&](const juce::String& id, float value)
    {
        auto* parameter = processor.getParameters().getParameter(id);
        parameter->setValueNotifyingHost(parameter->convertTo0to1(value));
    };
    set("gain", scenario.gainDb);
    set("autoPhase", scenario.automatic ? 1.0f : 0.0f);
    set("autoPhasePositive", scenario.positive ? 1.0f : 0.0f);

    for (int i = 0; i < parity::slotCount; ++i)
    {
        const auto& slot = scenario.slots[static_cast<size_t>(i)];
        if (*slot.ir != '\0' && !processor.loadImpulse(i, parity::impulseFile(directory, slot.ir)))
            return false;
        const auto setSlot = [&](juce::StringRef id, float value)
        {
            set(Processor::slotParameterID(i, id), value);
        };
        setSlot("volume", slot.volumeDb);
        setSlot("lowcut", slot.lowCut);
        setSlot("highcut", slot.highCut);
        setSlot("delay", slot.delayMs);
        setSlot("phase", slot.inverted ? 1.0f : 0.0f);
        setSlot("bypass", slot.bypassed ? 1.0f : 0.0f);
    }

    if (scenario.solo >= 0)
        processor.soloSlot(scenario.solo);
    return true;
}

bool restoreFixturePaths(juce::ValueTree tree, const juce::File& directory)
{
    if (tree.getNumChildren() != parity::slotCount)
        return false;

    for (int i = 0; i < parity::slotCount; ++i)
    {
        auto slot = tree.getChildWithName(parity::slotName(i));
        if (!slot.isValid() || !slot.hasProperty("filePath"))
            return false;
        const auto stored = slot.getProperty("filePath").toString();
        if (stored.isEmpty())
            continue;
        const auto name = stored.fromFirstOccurrenceOf(parity::pathPrefix, false, false);
        if (!stored.startsWith(parity::pathPrefix) || name.isEmpty() || name.containsAnyOf("/\\"))
            return false;
        const auto impulse = parity::impulseFile(directory, name);
        if (!impulse.existsAsFile())
            return false;
        slot.setProperty("filePath", impulse.getFullPathName(), nullptr);
    }
    return true;
}

struct Error
{
    float peak = 0.0f;
    float maximum = 0.0f;
    double squaredError = 0.0;
    double squaredReference = 0.0;

    void add(float expected, float actual)
    {
        const double difference = static_cast<double>(actual) - expected;
        peak = juce::jmax(peak, std::abs(expected));
        maximum = juce::jmax(maximum, static_cast<float>(std::abs(difference)));
        squaredError += difference * difference;
        squaredReference += static_cast<double>(expected) * expected;
    }

    float relativePeakError() const { return maximum / peak; }

    juce::String describe() const
    {
        const double rmsDb = squaredError > 0.0 ? 10.0 * std::log10(squaredError / squaredReference) : -300.0;
        return "max/peak=" + juce::String(relativePeakError(), 8) + ", RMS error=" + juce::String(rmsDb, 2) + " dB";
    }
};

Error measure(const juce::AudioBuffer<float>& reference, int referenceStart,
              const juce::AudioBuffer<float>& actual, int actualStart)
{
    Error error;
    const int referenceCount = reference.getNumSamples() - referenceStart;
    const int count = actual.getNumSamples() - actualStart;
    jassert(referenceCount <= count);
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < count; ++i)
            error.add(i < referenceCount ? reference.getSample(ch, referenceStart + i) : 0.0f,
                      actual.getSample(ch, actualStart + i));
    return error;
}

class ParityTests final : public juce::UnitTest
{
public:
    ParityTests() : juce::UnitTest("IRLoader parity with 0fc4d2d", "IRLoader") {}

    void runTest() override
    {
        for (const auto& scenario : parity::scenarios)
            compareScenario(scenario);

        testPresetRoundTrip();
        for (const auto& scenario : parity::scenarios)
            if (juce::String(scenario.name) != "all-bypassed")
                testExport(scenario);
        testSensitivity();
    }

private:
    const juce::File directory { IRLOADER_REF_DATA };

    void compareScenario(const parity::Scenario& scenario)
    {
        beginTest("Parity " + juce::String(scenario.name));
        const auto base = juce::String(scenario.name);
        const auto reference = parity::readWave(directory.getChildFile(base + ".wav"));
        if (!expectReference(reference))
            return;

        {
            Processor processor;
            juce::MemoryBlock bytes;
            const auto file = directory.getChildFile(base + ".bin");
            if (expectResult(file.loadFileAsData(bytes), "Read legacy state"))
            {
                auto tree = juce::ValueTree::readFromData(bytes.getData(), bytes.getSize());
                if (expectResult(tree.hasType("PluginState") && restoreFixturePaths(tree, directory),
                                 "Relocate legacy state"))
                {
                    const auto relocated = parity::serialise(tree);
                    processor.setStateInformation(relocated.getData(), static_cast<int>(relocated.getSize()));
                    checkSettings(processor, scenario, true);
                    compareRender("old .bin", processor, scenario, reference);
                }
            }
        }
        {
            Processor processor;
            const auto xml = juce::XmlDocument::parse(directory.getChildFile(base + ".xml"));
            if (expectResult(xml != nullptr && xml->hasTagName("Preset") && xml->getIntAttribute("version") == 1,
                             "Read legacy preset"))
            {
                auto tree = juce::ValueTree::fromXml(*xml);
                juce::TemporaryFile relocated(".xml");
                if (expectResult(restoreFixturePaths(tree, directory) && tree.createXml()->writeTo(relocated.getFile()),
                                 "Relocate legacy preset")
                    && expectResult(processor.loadPreset(relocated.getFile()), "Load legacy preset"))
                {
                    checkSettings(processor, scenario, true);
                    compareRender("old .xml", processor, scenario, reference);
                }
            }
        }
        {
            Processor processor;
            if (expectResult(configure(processor, scenario, directory), "Set APVTS parameters and IRs"))
            {
                checkSettings(processor, scenario, false);
                compareRender("new APVTS", processor, scenario, reference);
            }
        }
    }

    bool expectResult(bool result, const juce::String& message)
    {
        expect(result, message);
        return result;
    }

    bool expectReference(const juce::AudioBuffer<float>& reference)
    {
        return expectResult(reference.getNumChannels() == 2 && reference.getNumSamples() == parity::renderLength,
                            "Read stereo 48 kHz reference at the expected length");
    }

    void checkSettings(Processor& processor, const parity::Scenario& scenario, bool legacy)
    {
        expectWithinAbsoluteError(processor.getGlobalGain(), parity::linear(scenario.gainDb), 1.0e-5f, "gain");
        expectEquals(static_cast<int>(processor.getAutoPhaseEnabled()), static_cast<int>(scenario.automatic), "autoPhase");
        expectEquals(static_cast<int>(processor.getAutoPhasePositive()), static_cast<int>(scenario.positive), "autoPhasePositive");
        expectEquals(processor.getSoloedSlot(), legacy ? -1 : scenario.solo, "solo");
        for (int i = 0; i < parity::slotCount; ++i)
        {
            const auto& expected = scenario.slots[static_cast<size_t>(i)];
            const auto actual = processor.getSlot(i);
            const auto label = "slot " + juce::String(i + 1) + " ";
            const auto file = *expected.ir == '\0' ? juce::File() : parity::impulseFile(directory, expected.ir);
            const bool bypassed = legacy && scenario.solo >= 0 ? i != scenario.solo : expected.bypassed;
            expect(actual.impulseFile == file, label + "IR path");
            expectEquals(static_cast<int>(actual.bypassed), static_cast<int>(bypassed), label + "bypass");
            expectEquals(static_cast<int>(actual.phaseInverted), static_cast<int>(expected.inverted), label + "phase");
            expectWithinAbsoluteError(actual.volume, parity::linear(expected.volumeDb), 1.0e-5f, label + "volume");
            expectWithinAbsoluteError(actual.lowCutFreq, expected.lowCut, 0.001f, label + "lowcut");
            expectWithinAbsoluteError(actual.highCutFreq, expected.highCut, 0.01f, label + "highcut");
            expectWithinAbsoluteError(actual.delayTime * 1000.0f, expected.delayMs, 1.0e-5f, label + "delay");
        }
    }

    void compareRender(const juce::String& route, Processor& processor, const parity::Scenario& scenario,
                       const juce::AudioBuffer<float>& reference)
    {
        prepare(processor);
        const auto actual = parity::render(processor, scenario.signal);
        checkAudio(route, measure(reference, parity::warmup, actual, parity::warmup));
    }

    void checkAudio(const juce::String& label, const Error& error)
    {
        const auto message = label + ": " + error.describe();
        logMessage(message);
        expect(error.peak > 1.0e-4f && std::isfinite(error.squaredError)
               && error.relativePeakError() <= tolerance, message);
    }

    void testPresetRoundTrip()
    {
        beginTest("New preset round-trip");
        for (auto scenario : parity::scenarios)
        {
            const int solo = scenario.solo;
            Processor source, restored;
            juce::TemporaryFile preset(".xml");
            if (!expectResult(configure(source, scenario, directory), scenario.name)
                || !expectResult(source.savePreset(preset.getFile()), "Save new preset"))
                continue;
            const auto xml = juce::XmlDocument::parse(preset.getFile());
            expect(xml != nullptr && xml->hasTagName("Preset") && xml->getIntAttribute("version") == 2, "Preset v2");
            if (!expectResult(restored.loadPreset(preset.getFile()), "Load new preset"))
                continue;

            // Solo is transient in new presets, including when a bypassed slot was soloed.
            scenario.solo = -1;
            checkSettings(restored, scenario, false);
            if (solo < 0)
            {
                prepare(source);
                const auto expected = parity::render(source, scenario.signal);
                compareRender(scenario.name, restored, scenario, expected);
            }
        }
    }

    void testExport(const parity::Scenario& scenario)
    {
        beginTest("Steady-state IR export " + juce::String(scenario.name));
        Processor processor;
        if (!expectResult(configure(processor, scenario, directory), "Configure export"))
            return;
        prepare(processor);
        juce::TemporaryFile wave(".wav");
        if (!expectResult(processor.exportSummedImpulse(wave.getFile()), "Export without dialog"))
            return;

        auto exported = parity::readWave(wave.getFile());
        if (!expectResult(exported.getNumChannels() == 2, "Read exported stereo 48 kHz WAV"))
            return;
        exported.applyGain(0.5f); // render injects a half-scale dirac after the warm-up.
        const auto actual = parity::render(processor, parity::Signal::dirac, parity::renderLength + parity::warmup);
        checkAudio("export", measure(exported, 0, actual, parity::warmup));
    }

    void testSensitivity()
    {
        beginTest("Parity detects audible parameter and routing changes");
        auto altered = parity::fourSlots;
        const auto reference = parity::readWave(directory.getChildFile("four-slots.wav"));
        if (!expectReference(reference))
            return;

        const auto detects = [&](const juce::String& change)
        {
            Processor processor;
            if (expectResult(configure(processor, altered, directory), change))
            {
                prepare(processor);
                const auto actual = parity::render(processor, altered.signal);
                const auto result = measure(reference, parity::warmup, actual, parity::warmup);
                expect(std::isfinite(result.squaredError) && result.relativePeakError() > tolerance,
                       change + ": " + result.describe());
            }
            altered = parity::fourSlots;
        };
        altered.slots[1].inverted = false;
        detects("Wrong phase");
        altered.gainDb += 1.0f;
        detects("Wrong gain");
        altered.slots[0].lowCut = 20.0f;
        detects("Wrong low cut");
        altered.slots[1].highCut = 20000.0f;
        detects("Wrong high cut");
        altered.slots[1].delayMs = 0.0f;
        detects("Lost delay");
        std::swap(altered.slots[0].ir, altered.slots[1].ir);
        detects("IRs swapped between slots");
    }
};

ParityTests parityTests;
}
