#include "PluginProcessor.h"
#include "ParityScenarios.h"

namespace
{
bool makeImpulses(const juce::File& directory)
{
    if (directory.getChildFile("ir").createDirectory().failed())
        return false;
    for (const juce::String name : { "dirac", "decay", "stereo", "negative", "right-only" })
    {
        const bool stereo = name == "stereo" || name == "right-only";
        juce::AudioBuffer<float> samples(stereo ? 2 : 1, name == "decay" ? 1536 : 128);
        samples.clear();
        if (name == "dirac")
            samples.setSample(0, 0, 0.75f);
        else if (name == "decay")
        {
            uint32_t seed = 0x7d3123a9u;
            for (int i = 0; i < samples.getNumSamples(); ++i)
                samples.setSample(0, i, 0.13f * parity::noise(seed) * std::exp(-i / 260.0f));
            samples.setSample(0, 3, 0.65f);
        }
        else if (name == "stereo")
        {
            samples.setSample(0, 7, 0.70f);
            samples.setSample(0, 57, -0.17f);
            samples.setSample(1, 21, -0.60f);
            samples.setSample(1, 73, 0.23f);
        }
        else if (name == "negative")
        {
            samples.setSample(0, 0, 0.19f);
            samples.setSample(0, 31, -0.72f);
            samples.setSample(0, 79, 0.11f);
        }
        else
            samples.setSample(1, 13, 0.72f);

        if (!parity::writeWave(parity::impulseFile(directory, name + ".wav"), samples))
            return false;
    }
    return true;
}

void makePortable(juce::ValueTree tree)
{
    tree.removeProperty("globalIRFolder", nullptr);
    for (auto slot : tree)
    {
        const auto path = slot.getProperty("filePath").toString();
        if (path.isNotEmpty())
            slot.setProperty("filePath", parity::pathPrefix + juce::File(path).getFileName(), nullptr);
    }
}

bool generate(const juce::File& directory, const parity::Scenario& scenario)
{
    GuitarImpulseLoaderAudioProcessor processor;
    const auto output = [&](const char* extension)
    {
        return directory.getChildFile(juce::String(scenario.name) + extension);
    };

    // Load through the old host path so reference generation does not update
    // the real plugin's recent-file preferences.
    juce::ValueTree initial("PluginState");
    for (int i = 0; i < parity::slotCount; ++i)
    {
        const auto& slot = scenario.slots[static_cast<size_t>(i)];
        auto child = initial.getOrCreateChildWithName(parity::slotName(i), nullptr);
        if (*slot.ir != '\0')
            child.setProperty("filePath", parity::impulseFile(directory, slot.ir).getFullPathName(), nullptr);
    }
    const auto bytes = parity::serialise(initial);
    processor.setStateInformation(bytes.getData(), static_cast<int>(bytes.getSize()));

    processor.setRateAndBufferSizeDetails(parity::rate, parity::blockSize);
    processor.updateConvolution();
    processor.prepareToPlay(parity::rate, parity::blockSize);
    processor.setGlobalGain(parity::linear(scenario.gainDb));
    processor.setAutoPhaseEnabled(scenario.automatic);
    processor.setAutoPhasePositive(scenario.positive);
    for (int i = 0; i < parity::slotCount; ++i)
    {
        const auto& slot = scenario.slots[static_cast<size_t>(i)];
        if (*slot.ir != '\0' && !processor.getSlot(i).hasImpulse())
            return false;
        processor.setSlotVolume(i, parity::linear(slot.volumeDb));
        processor.setSlotLowCut(i, slot.lowCut);
        processor.setSlotHighCut(i, slot.highCut);
        processor.setSlotDelay(i, slot.delayMs / 1000.0f);
        processor.setSlotPhaseInverted(i, slot.inverted);
        processor.setSlotBypassed(i, slot.bypassed);
    }
    if (scenario.solo >= 0)
        processor.soloSlot(scenario.solo);

    // The old prepareToPlay queues duplicate IR loads. Give the worker time
    // to publish them and run their JUCE crossfades on silence before capture.
    juce::Thread::sleep(50);
    juce::AudioBuffer<float> silence(2, parity::blockSize);
    juce::MidiBuffer midi;
    for (int i = 0; i < 8; ++i)
    {
        silence.clear();
        processor.processBlock(silence, midi);
    }

    if (!parity::writeWave(output(".wav"), parity::render(processor, scenario.signal)))
        return false;
    juce::MemoryBlock state;
    processor.getStateInformation(state);
    auto tree = juce::ValueTree::readFromData(state.getData(), state.getSize());
    if (!tree.hasType("PluginState"))
        return false;
    makePortable(tree);
    const auto portable = parity::serialise(tree);
    if (!output(".bin").replaceWithData(portable.getData(), portable.getSize()))
        return false;

    const auto presetFile = output(".xml");
    if (!processor.savePreset(presetFile))
        return false;
    const auto xml = juce::XmlDocument::parse(presetFile);
    if (xml == nullptr || !xml->hasTagName("Preset") || xml->getIntAttribute("version") != 1)
        return false;
    auto preset = juce::ValueTree::fromXml(*xml);
    makePortable(preset);
    juce::XmlElement::TextFormat format;
    format.newLineChars = "\n";
    return preset.createXml()->writeTo(presetFile, format);
}
}

int main(int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc < 2 || argc > 3)
    {
        std::cerr << "Usage: RefRender <output-directory> [scenario]\n";
        return 1;
    }

    const auto directory = juce::File::getCurrentWorkingDirectory().getChildFile(juce::String(argv[1]));
    if (directory.createDirectory().failed() || !makeImpulses(directory))
        return 1;
    bool found = false;
    for (const auto& scenario : parity::scenarios)
        if (argc == 2 || juce::String(argv[2]) == scenario.name)
        {
            found = true;
            if (!generate(directory, scenario))
            {
                std::cerr << "Failed: " << scenario.name << '\n';
                return 1;
            }
            std::cout << "Generated " << scenario.name << '\n';
        }
    if (!found)
        std::cerr << "Unknown scenario: " << argv[2] << '\n';
    return found ? 0 : 1;
}
