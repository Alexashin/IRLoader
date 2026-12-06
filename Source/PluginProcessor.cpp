#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
constexpr auto stateType = "IRLoaderState";
constexpr float minimumGainDb = -24.0f;
constexpr float maximumGainDb = 12.0f;
constexpr float defaultGainDb = -13.0f;
constexpr float minimumLowCut = 20.0f;
constexpr float maximumHighCut = 20000.0f;
constexpr float cutoffBoundary = 1000.0f;
constexpr int controlBlockSize = 32;
constexpr int maxRecent = 10;
float delayInSamples(float milliseconds, double rate)
{
    return static_cast<float>(rate * milliseconds / 1000.0);
}

constexpr auto audioExtensions = "*.wav;*.aif;*.aiff;*.flac;*.mp3";

juce::String slotName(int i) { return "Slot" + juce::String(i); }
juce::String recentPrefix(int i) { return "recentIR_" + juce::String(i) + "_"; }

juce::File absoluteFile(const juce::String& path)
{
    return juce::File::isAbsolutePath(path) ? juce::File(path) : juce::File();
}

float gainToDb(float gain)
{
    return juce::Decibels::gainToDecibels(gain, minimumGainDb);
}

float filterFrequency(float hz, double rate)
{
    return juce::jmin(hz, static_cast<float>(rate * 0.499));
}

using ArrayCoefficients = juce::dsp::IIR::ArrayCoefficients<float>;

// ValueTree's decoder trusts child counts and variant lengths. Bound the binary
// structure before passing host-provided data to it. This schema uses scalar variants.
bool readSize(juce::MemoryInputStream& input, int& size)
{
    if (input.isExhausted())
        return false;
    const auto bytes = static_cast<unsigned char>(input.readByte());
    if (bytes > 3 || input.getNumBytesRemaining() < bytes)
        return false;
    size = 0;
    for (unsigned i = 0; i < bytes; ++i)
        size |= static_cast<int>(static_cast<unsigned char>(input.readByte())) << (8 * i);
    return true;
}

bool skipName(juce::MemoryInputStream& input)
{
    const auto start = input.getPosition();
    for (int i = 0; i < 128 && !input.isExhausted(); ++i)
        if (input.readByte() == 0)
            return input.getPosition() > start + 1;
    return false;
}

bool validateTree(juce::MemoryInputStream& input, int depth)
{
    int properties = 0;
    if (depth > 2 || !skipName(input) || !readSize(input, properties) || properties > 32)
        return false;

    for (int i = 0; i < properties; ++i)
    {
        int length = 0;
        if (!skipName(input) || !readSize(input, length) || length < 1
            || length > input.getNumBytesRemaining())
            return false;

        // JUCE's scalar variant markers (int, bool, double, string and int64).
        switch (input.readByte())
        {
            case 1: if (length != 5) return false; break;
            case 2:
            case 3: if (length != 1) return false; break;
            case 4:
            case 6: if (length != 9) return false; break;
            case 5: if (length < 2) return false; break;
            default: return false;
        }
        input.skipNextBytes(length - 1);
    }

    int children = 0;
    if (!readSize(input, children) || children > 32)
        return false;
    for (int i = 0; i < children; ++i)
        if (!validateTree(input, depth + 1))
            return false;
    return true;
}

float readNumber(const juce::ValueTree& tree, const juce::Identifier& property, float fallback)
{
    const auto value = static_cast<float>(tree.getProperty(property, fallback));
    return std::isfinite(value) ? value : fallback;
}

SlotParams readSlot(const juce::ValueTree& tree)
{
    SlotParams result;
    result.impulseFile = absoluteFile(tree.getProperty("filePath").toString());
    result.bypassed = tree.getProperty("bypassed", false);
    result.phaseInverted = tree.getProperty("phaseInverted", false);
    result.volume = readNumber(tree, "volume", 1.0f);
    result.lowCutFreq = readNumber(tree, "lowCutFreq", minimumLowCut);
    result.highCutFreq = readNumber(tree, "highCutFreq", maximumHighCut);
    result.delayTime = readNumber(tree, "delayTime", 0.0f);
    return result;
}

juce::ValueTree writeSlot(int i, const SlotParams& slot)
{
    juce::ValueTree tree(slotName(i));
    tree.setProperty("filePath", slot.impulseFile.getFullPathName(), nullptr);
    tree.setProperty("bypassed", slot.bypassed, nullptr);
    tree.setProperty("phaseInverted", slot.phaseInverted, nullptr);
    tree.setProperty("volume", slot.volume, nullptr);
    tree.setProperty("lowCutFreq", slot.lowCutFreq, nullptr);
    tree.setProperty("highCutFreq", slot.highCutFreq, nullptr);
    tree.setProperty("delayTime", slot.delayTime, nullptr);
    return tree;
}
}

GuitarImpulseLoaderAudioProcessor::Preferences::Preferences()
{
    juce::PropertiesFile::Options opts;
    opts.applicationName = JucePlugin_Name;
    opts.filenameSuffix = "settings";
    opts.folderName = JucePlugin_Manufacturer;
    opts.osxLibrarySubFolder = "Application Support";
    opts.storageFormat = juce::PropertiesFile::storeAsXML;
    opts.millisecondsBeforeSaving = 1000;
    opts.processLock = &processLock;
    properties.setStorageParameters(opts);
    properties.getUserSettings();
}

juce::String GuitarImpulseLoaderAudioProcessor::slotParameterID(int slot, juce::StringRef name)
{
    return "slot" + juce::String(slot) + "_" + name;
}

GuitarImpulseLoaderAudioProcessor::APVTS::ParameterLayout
GuitarImpulseLoaderAudioProcessor::createParameterLayout()
{
    APVTS::ParameterLayout layout;
    auto addBool = [&](const juce::String& id, const juce::String& name, bool value)
    {
        layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID(id, 1), name, value));
    };
    auto addFloat = [&](const juce::String& id, const juce::String& name,
                        juce::NormalisableRange<float> range, float value, const juce::String& unit)
    {
        layout.add(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID(id, 1), name, range, value,
            juce::AudioParameterFloatAttributes().withLabel(unit)));
    };

    const juce::NormalisableRange<float> gainRange { minimumGainDb, maximumGainDb, 0.1f };
    addFloat("gain", "Gain", gainRange, defaultGainDb, "dB");
    addBool("autoPhase", "Auto Phase", true);
    addBool("autoPhasePositive", "Auto Phase Positive", true);
    for (int i = 0; i < NUM_SLOTS; ++i)
    {
        const auto label = "Slot " + juce::String(i + 1) + " ";
        juce::NormalisableRange<float> lowCutRange { minimumLowCut, cutoffBoundary, 1.0f };
        lowCutRange.setSkewForCentre(200.0f);
        addBool(slotParameterID(i, "bypass"), label + "Bypass", false);
        addFloat(slotParameterID(i, "volume"), label + "Volume", gainRange, 0.0f, "dB");
        addBool(slotParameterID(i, "phase"), label + "Phase", false);
        addFloat(slotParameterID(i, "lowcut"), label + "Low Cut", lowCutRange, minimumLowCut, "Hz");
        addFloat(slotParameterID(i, "highcut"), label + "High Cut",
                 { cutoffBoundary, maximumHighCut, 1.0f }, maximumHighCut, "Hz");
        addFloat(slotParameterID(i, "delay"), label + "Delay",
                 { 0.0f, MAX_DELAY_MILLISECONDS, 0.01f }, 0.0f, "ms");
    }
    return layout;
}

GuitarImpulseLoaderAudioProcessor::GuitarImpulseLoaderAudioProcessor()
    : AudioProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::stereo(), true)
                                      .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      parameters(*this, nullptr, stateType, createParameterLayout()),
      slotEngines(createEngines(std::make_index_sequence<NUM_SLOTS>{}))
{
    for (int i = 0; i < NUM_SLOTS; ++i)
    {
        auto raw = [&](juce::StringRef key) { return parameters.getRawParameterValue(slotParameterID(i, key)); };
        slotParameters[static_cast<size_t>(i)] = {
            raw("bypass"), raw("volume"), raw("phase"), raw("lowcut"), raw("highcut"), raw("delay")
        };
    }
    updateFolder(absoluteFile(prefs->properties.getUserSettings()->getValue("globalIRFolder")));
}

GuitarImpulseLoaderAudioProcessor::~GuitarImpulseLoaderAudioProcessor() = default;

GuitarImpulseLoaderAudioProcessor::SlotEngine::~SlotEngine()
{
    delete pending.load();
    reclaim();
}

void GuitarImpulseLoaderAudioProcessor::SlotEngine::reclaim()
{
    auto* request = retired.exchange(nullptr);
    while (request != nullptr)
    {
        auto* next = request->next;
        delete request;
        request = next;
    }
}

void GuitarImpulseLoaderAudioProcessor::SlotEngine::publish(const Impulse& impulse)
{
    reclaim();
    auto request = std::make_unique<LoadRequest>();
    request->impulse = impulse;
    delete pending.exchange(request.release());
}

void GuitarImpulseLoaderAudioProcessor::SlotEngine::consume()
{
    // One control producer (serialised by controlLock) and one DSP consumer.
    // Reclaim consumed requests on the control side, even when several loads coalesce.
    if (pending.load(std::memory_order_relaxed) == nullptr)
        return;

    if (auto* request = pending.exchange(nullptr))
    {
        const bool loaded = request->impulse.samples.getNumSamples() > 0;
        if (loaded)
        {
            positive = request->impulse.positive;
            convolution.loadImpulseResponse(std::move(request->impulse.samples), request->impulse.sampleRate,
                                            juce::dsp::Convolution::Stereo::yes,
                                            juce::dsp::Convolution::Trim::no,
                                            juce::dsp::Convolution::Normalise::no);
        }
        else
        {
            wasActive = false;
        }
        hasIR.store(loaded, std::memory_order_relaxed);

        request->next = retired.load(std::memory_order_relaxed);
        while (!retired.compare_exchange_weak(request->next, request,
                                              std::memory_order_release, std::memory_order_relaxed)) {}
    }
}

void GuitarImpulseLoaderAudioProcessor::SlotEngine::reset()
{
    convolution.reset();
    lowCutFilter.reset();
    highCutFilter.reset();
    delayLine.reset();
}

bool GuitarImpulseLoaderAudioProcessor::isBusesLayoutSupported(const BusesLayout& layout) const
{
    const auto output = layout.getMainOutputChannelSet();
    return layout.getMainInputChannelSet() == output
        && (output == juce::AudioChannelSet::mono() || output == juce::AudioChannelSet::stereo());
}

void GuitarImpulseLoaderAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    const auto channels = getTotalNumOutputChannels();
    const auto preparedBlockSize = juce::jmax(1, samplesPerBlock);
    const juce::dsp::ProcessSpec spec { sampleRate, static_cast<juce::uint32>(preparedBlockSize),
                                                  static_cast<juce::uint32>(channels) };
    processingRate = sampleRate;
    exportRate.store(sampleRate);
    mixBuffer.setSize(channels, preparedBlockSize);

    constexpr std::array<float, 6> identity { 1, 0, 0, 1, 0, 0 };
    for (auto& engine : slotEngines)
    {
        engine.consume();
        engine.convolution.prepare(spec);
        *engine.lowCutFilter.state = identity;
        *engine.highCutFilter.state = identity;
        engine.lowCutFilter.prepare(spec);
        engine.highCutFilter.prepare(spec);
        engine.delayLine.setMaximumDelayInSamples(
            static_cast<int>(std::ceil(delayInSamples(MAX_DELAY_MILLISECONDS, sampleRate))));
        engine.delayLine.prepare(spec);
        engine.scratchBuffer.setSize(channels, preparedBlockSize);
        engine.gain.reset(sampleRate, 0.01);
        engine.lowCut.reset(sampleRate, 0.02);
        engine.highCut.reset(sampleRate, 0.02);
        engine.lastLowCut = engine.lastHighCut = 0.0f;
        engine.wasActive = false;
    }
}

void GuitarImpulseLoaderAudioProcessor::releaseResources()
{
    for (auto& engine : slotEngines)
    {
        engine.reset();
        engine.wasActive = false;
    }
    processingRate = 0.0;
}

void GuitarImpulseLoaderAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int channels = buffer.getNumChannels();
    if (processingRate <= 0.0 || channels != mixBuffer.getNumChannels())
        return;

    const int solo = soloedSlot.load(std::memory_order_relaxed);
    const auto global = getGlobalGain();
    const bool automatic = getAutoPhaseEnabled();
    const bool targetPositive = getAutoPhasePositive();
    std::array<bool, NUM_SLOTS> active {};
    bool anyActive = false;
    for (size_t i = 0; i < active.size(); ++i)
    {
        auto& engine = slotEngines[i];
        engine.consume();
        const auto& slot = slotParameters[i];
        active[i] = engine.hasIR.load(std::memory_order_relaxed)
            && (solo >= 0 ? static_cast<int>(i) == solo : slot.bypass->load() < 0.5f);
        if (active[i])
        {
            anyActive = true;
            const auto signedVolume = signedGain(static_cast<int>(i), engine.positive,
                                                 global, automatic, targetPositive);
            const auto low = slot.lowCut->load();
            const auto high = slot.highCut->load();
            if (!engine.wasActive)
            {
                engine.reset();
                engine.gain.setCurrentAndTargetValue(signedVolume);
                engine.lowCut.setCurrentAndTargetValue(low);
                engine.highCut.setCurrentAndTargetValue(high);
            }
            engine.gain.setTargetValue(signedVolume);
            engine.lowCut.setTargetValue(low);
            engine.highCut.setTargetValue(high);
            engine.delayLine.setDelay(delayInSamples(slot.delay->load(), processingRate));
        }
        engine.wasActive = active[i];
    }
    if (!anyActive)
        return;

    const int preparedBlockSize = mixBuffer.getNumSamples();
    for (int offset = 0; offset < buffer.getNumSamples();)
    {
        const int count = juce::jmin(preparedBlockSize, buffer.getNumSamples() - offset);
        for (int ch = 0; ch < channels; ++ch)
            mixBuffer.clear(ch, 0, count);

        for (size_t i = 0; i < active.size(); ++i)
        {
            if (!active[i])
                continue;
            auto& engine = slotEngines[i];
            auto& scratch = engine.scratchBuffer;
            for (int ch = 0; ch < channels; ++ch)
                scratch.copyFrom(ch, 0, buffer, ch, offset, count);

            auto block = juce::dsp::AudioBlock<float>(scratch).getSubBlock(0, static_cast<size_t>(count));
            engine.convolution.process(juce::dsp::ProcessContextReplacing<float>(block));
            for (int start = 0; start < count; start += controlBlockSize)
            {
                const int size = juce::jmin(controlBlockSize, count - start);
                auto subBlock = block.getSubBlock(static_cast<size_t>(start), static_cast<size_t>(size));
                const juce::dsp::ProcessContextReplacing<float> context(subBlock);
                const float low = engine.lowCut.skip(size);
                const float high = engine.highCut.skip(size);
                if (low > minimumLowCut)
                {
                    if (low != engine.lastLowCut)
                        *engine.lowCutFilter.state = ArrayCoefficients::makeHighPass(processingRate, filterFrequency(low, processingRate));
                    engine.lowCutFilter.process(context);
                }
                if (high < maximumHighCut)
                {
                    if (high != engine.lastHighCut)
                        *engine.highCutFilter.state = ArrayCoefficients::makeLowPass(processingRate, filterFrequency(high, processingRate));
                    engine.highCutFilter.process(context);
                }
                engine.lastLowCut = low;
                engine.lastHighCut = high;
                engine.delayLine.process(context);
                const float startGain = engine.gain.getCurrentValue();
                scratch.applyGainRamp(start, size, startGain, engine.gain.skip(size));
            }

            for (int ch = 0; ch < channels; ++ch)
                mixBuffer.addFrom(ch, 0, scratch, ch, 0, count);
        }
        for (int ch = 0; ch < channels; ++ch)
            buffer.copyFrom(ch, offset, mixBuffer, ch, 0, count);
        offset += count;
    }
}

const juce::String GuitarImpulseLoaderAudioProcessor::getName() const { return JucePlugin_Name; }

double GuitarImpulseLoaderAudioProcessor::getTailLengthSeconds() const
{
    return MAX_IMPULSE_SECONDS + MAX_DELAY_MILLISECONDS / 1000.0;
}

void GuitarImpulseLoaderAudioProcessor::getStateInformation(juce::MemoryBlock& dest)
{
    const juce::ScopedLock lock(controlLock);
    auto snapshot = parameters.copyState();
    snapshot.appendChild(paths.createCopy(), nullptr);
    juce::MemoryOutputStream stream(dest, false);
    snapshot.writeToStream(stream);
}

void GuitarImpulseLoaderAudioProcessor::setStateInformation(const void* data, int size)
{
    if (data == nullptr || size <= 0 || size > 1024 * 1024)
        return;

    juce::MemoryInputStream stream(data, static_cast<size_t>(size), false);
    if (!validateTree(stream, 0) || !stream.isExhausted())
        return;
    stream.setPosition(0);
    auto incoming = juce::ValueTree::readFromStream(stream);

    const juce::ScopedLock lock(controlLock);
    if (incoming.hasType("PluginState"))
    {
        const bool validRoot = incoming.hasProperty("gain") || incoming.hasProperty("globalIRFolder")
            || incoming.hasProperty("autoPhaseEnabled") || incoming.hasProperty("autoPhasePositive");
        bool validSlot = false;
        for (int i = 0; i < NUM_SLOTS && !validSlot; ++i)
            validSlot = incoming.getChildWithName(slotName(i)).isValid();
        if (validRoot || validSlot)
            restoreState(migrateLegacyState(incoming, false));
        return;
    }

    if (!incoming.hasType(stateType) || !incoming.getChildWithName("IRPaths").isValid())
        return;

    // A partial state must not reset live parameters or leave stale adapter values.
    const auto expected = parameters.copyState();
    if (incoming.getNumChildren() != expected.getNumChildren() + 1)
        return;
    for (const auto& parameter : expected)
    {
        const auto id = parameter.getProperty("id");
        const auto child = incoming.getChildWithProperty("id", id);
        const auto value = child.getProperty("value");
        if (!child.hasType("PARAM") || !(value.isDouble() || value.isInt() || value.isInt64())
            || !std::isfinite(static_cast<float>(value)))
            return;
    }
    restoreState(std::move(incoming));
}

juce::ValueTree GuitarImpulseLoaderAudioProcessor::migrateLegacyState(const juce::ValueTree& old,
                                                                       bool isPreset)
{
    auto migrated = parameters.copyState();
    auto set = [&](const juce::String& id, float value)
    {
        const auto& range = parameters.getParameter(id)->getNormalisableRange();
        auto node = migrated.getChildWithProperty("id", id);
        node.setProperty("value", range.snapToLegalValue(juce::jlimit(range.start, range.end, value)), nullptr);
    };

    set("gain", gainToDb(readNumber(old, "gain", juce::Decibels::decibelsToGain(defaultGainDb))));
    set("autoPhase", static_cast<bool>(old.getProperty("autoPhaseEnabled", true)) ? 1.0f : 0.0f);
    set("autoPhasePositive", static_cast<bool>(old.getProperty("autoPhasePositive", true)) ? 1.0f : 0.0f);

    juce::ValueTree newPaths("IRPaths");
    newPaths.setProperty("globalIRFolder",
        isPreset ? paths.getProperty("globalIRFolder")
                 : old.getProperty("globalIRFolder", paths.getProperty("globalIRFolder")), nullptr);
    for (int i = 0; i < NUM_SLOTS; ++i)
    {
        const auto slot = readSlot(old.getChildWithName(slotName(i)));
        auto setSlot = [&](juce::StringRef id, float value) { set(slotParameterID(i, id), value); };
        setSlot("bypass", slot.bypassed ? 1.0f : 0.0f);
        setSlot("volume", gainToDb(slot.volume));
        setSlot("phase", slot.phaseInverted ? 1.0f : 0.0f);
        setSlot("lowcut", slot.lowCutFreq);
        setSlot("highcut", slot.highCutFreq);
        setSlot("delay", juce::jlimit(0.0f, MAX_DELAY_MILLISECONDS, slot.delayTime * 1000.0f));
        newPaths.setProperty(slotName(i), slot.impulseFile.getFullPathName(), nullptr);
    }
    migrated.appendChild(newPaths, nullptr);
    return migrated;
}

void GuitarImpulseLoaderAudioProcessor::restoreState(juce::ValueTree incoming)
{
    // Hosts can restore offline without pumping the message loop. Keep the path
    // snapshot under the control lock and attach it only to serialised APVTS copies.
    const auto newPaths = incoming.getChildWithName("IRPaths");
    incoming.removeChild(newPaths, nullptr);
    std::array<juce::File, NUM_SLOTS> files;
    std::array<Impulse, NUM_SLOTS> decoded;
    for (size_t i = 0; i < files.size(); ++i)
    {
        files[i] = absoluteFile(newPaths.getProperty(slotName(static_cast<int>(i))).toString());
        decoded[i] = readImpulse(files[i]);
    }

    updateFolder(absoluteFile(newPaths.getProperty("globalIRFolder").toString()));
    parameters.replaceState(incoming);
    for (size_t i = 0; i < files.size(); ++i)
        installImpulse(static_cast<int>(i), files[i], std::move(decoded[i]));
    soloedSlot.store(-1);
    ++stateVersion;
}

GuitarImpulseLoaderAudioProcessor::Impulse
GuitarImpulseLoaderAudioProcessor::readImpulse(const juce::File& file)
{
    if (!file.existsAsFile())
        return {};

    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader(formats.createReaderFor(file));
    if (reader == nullptr || !std::isfinite(reader->sampleRate) || reader->sampleRate <= 0.0
        || reader->lengthInSamples <= 0 || reader->numChannels == 0)
        return {};

    const auto length = juce::jmin<double>(MAX_IMPULSE_SAMPLES,
                                         static_cast<double>(reader->lengthInSamples),
                                         reader->sampleRate * MAX_IMPULSE_SECONDS);
    const int count = juce::jmax(1, static_cast<int>(length));
    Impulse impulse { juce::AudioBuffer<float>(2, count), reader->sampleRate, true };
    if (!reader->read(&impulse.samples, 0, count, 0, true, true))
        return {};

    float peak = 0.0f;
    const auto* samples = impulse.samples.getReadPointer(0);
    for (int i = 0; i < juce::jmin(count, 512); ++i)
        if (std::abs(samples[i]) > std::abs(peak))
            peak = samples[i];
    impulse.positive = peak >= 0.0f;
    return impulse;
}

void GuitarImpulseLoaderAudioProcessor::installImpulse(int i, const juce::File& file, Impulse impulse)
{
    const auto index = static_cast<size_t>(i);
    paths.setProperty(slotName(i), file.getFullPathName(), nullptr);
    impulses[index] = std::move(impulse);
    slotEngines[index].publish(impulses[index]);
}

bool GuitarImpulseLoaderAudioProcessor::loadImpulse(int i, const juce::File& file)
{
    if (!juce::isPositiveAndBelow(i, NUM_SLOTS))
        return false;

    const juce::ScopedLock lock(controlLock);
    auto impulse = readImpulse(file);
    if (impulse.samples.getNumSamples() == 0)
        return false;

    installImpulse(i, file, std::move(impulse));
    addRecentIR(i, file);
    ++stateVersion;
    return true;
}

void GuitarImpulseLoaderAudioProcessor::clearImpulse(int i)
{
    if (!juce::isPositiveAndBelow(i, NUM_SLOTS))
        return;

    const juce::ScopedLock lock(controlLock);
    resetSlotParameters(i);
    installImpulse(i, {}, {});
    ++stateVersion;
}

SlotParams GuitarImpulseLoaderAudioProcessor::getSlot(int i) const
{
    if (!juce::isPositiveAndBelow(i, NUM_SLOTS))
        return {};

    const juce::ScopedLock lock(controlLock);
    const auto& slot = slotParameters[static_cast<size_t>(i)];
    return { absoluteFile(paths.getProperty(slotName(i)).toString()), slot.bypass->load() >= 0.5f,
             slot.phase->load() >= 0.5f, juce::Decibels::decibelsToGain(slot.volume->load()),
             slot.lowCut->load(), slot.highCut->load(), slot.delay->load() / 1000.0f };
}

void GuitarImpulseLoaderAudioProcessor::setParameter(const juce::String& id, float value)
{
    if (std::isfinite(value))
    {
        auto* parameter = parameters.getParameter(id);
        parameter->setValueNotifyingHost(parameter->convertTo0to1(value));
    }
}

void GuitarImpulseLoaderAudioProcessor::setSlotParameter(int i, juce::StringRef id, float value)
{
    if (juce::isPositiveAndBelow(i, NUM_SLOTS))
        setParameter(slotParameterID(i, id), value);
}

void GuitarImpulseLoaderAudioProcessor::resetSlotParameters(int i)
{
    for (const auto* key : { "bypass", "volume", "phase", "lowcut", "highcut", "delay" })
    {
        auto* parameter = parameters.getParameter(slotParameterID(i, key));
        parameter->setValueNotifyingHost(parameter->getDefaultValue());
    }
}

void GuitarImpulseLoaderAudioProcessor::setSlotBypassed(int i, bool value) { setSlotParameter(i, "bypass", value ? 1.0f : 0.0f); }
void GuitarImpulseLoaderAudioProcessor::setSlotVolume(int i, float linear) { setSlotParameter(i, "volume", gainToDb(linear)); }
void GuitarImpulseLoaderAudioProcessor::setSlotPhaseInverted(int i, bool value) { setSlotParameter(i, "phase", value ? 1.0f : 0.0f); }
void GuitarImpulseLoaderAudioProcessor::setSlotLowCut(int i, float hz) { setSlotParameter(i, "lowcut", hz); }
void GuitarImpulseLoaderAudioProcessor::setSlotHighCut(int i, float hz) { setSlotParameter(i, "highcut", hz); }
void GuitarImpulseLoaderAudioProcessor::setSlotDelay(int i, float seconds) { setSlotParameter(i, "delay", seconds * 1000.0f); }
void GuitarImpulseLoaderAudioProcessor::setGlobalGain(float linear) { setParameter("gain", gainToDb(linear)); }
void GuitarImpulseLoaderAudioProcessor::setAutoPhaseEnabled(bool value) { setParameter("autoPhase", value ? 1.0f : 0.0f); }
void GuitarImpulseLoaderAudioProcessor::setAutoPhasePositive(bool value) { setParameter("autoPhasePositive", value ? 1.0f : 0.0f); }
float GuitarImpulseLoaderAudioProcessor::getGlobalGain() const noexcept { return juce::Decibels::decibelsToGain(globalGain->load()); }

float GuitarImpulseLoaderAudioProcessor::signedGain(int i, bool positive, float global, bool automatic,
                                                    bool targetPositive) const
{
    const auto& slot = slotParameters[static_cast<size_t>(i)];
    const bool invert = automatic ? positive != targetPositive : slot.phase->load() >= 0.5f;
    return global * juce::Decibels::decibelsToGain(slot.volume->load()) * (invert ? -1.0f : 1.0f);
}

void GuitarImpulseLoaderAudioProcessor::soloSlot(int i)
{
    if (juce::isPositiveAndBelow(i, NUM_SLOTS))
    {
        const juce::ScopedLock lock(controlLock);
        soloedSlot.store(getSoloedSlot() == i ? -1 : i);
        ++stateVersion;
    }
}

void GuitarImpulseLoaderAudioProcessor::clearSolo()
{
    const juce::ScopedLock lock(controlLock);
    if (soloedSlot.exchange(-1) != -1)
        ++stateVersion;
}

GuitarImpulseLoaderAudioProcessor::MissingFiles GuitarImpulseLoaderAudioProcessor::getMissingFiles() const
{
    const juce::ScopedLock lock(controlLock);
    MissingFiles missing;
    for (size_t i = 0; i < missing.size(); ++i)
    {
        const auto file = absoluteFile(paths.getProperty(slotName(static_cast<int>(i))).toString());
        if (file != juce::File() && impulses[i].samples.getNumSamples() == 0)
            missing[i] = file;
    }
    return missing;
}

bool GuitarImpulseLoaderAudioProcessor::locateMissingFile(int i, const juce::File& original,
                                                          const juce::File& replacement)
{
    const juce::ScopedLock lock(controlLock);
    return juce::isPositiveAndBelow(i, NUM_SLOTS) && original != juce::File()
        && getMissingFiles()[static_cast<size_t>(i)] == original && loadImpulse(i, replacement);
}

void GuitarImpulseLoaderAudioProcessor::skipMissingFiles(const MissingFiles& requested)
{
    const juce::ScopedLock lock(controlLock);
    const auto missing = getMissingFiles();
    for (size_t i = 0; i < missing.size(); ++i)
    {
        if (missing[i] != juce::File() && missing[i] == requested[i])
        {
            paths.removeProperty(slotName(static_cast<int>(i)), nullptr);
            ++stateVersion;
        }
    }
}

void GuitarImpulseLoaderAudioProcessor::updateFolder(const juce::File& directory)
{
    paths.setProperty("globalIRFolder", directory.getFullPathName(), nullptr);
    folderFiles.clear();
    if (directory.isDirectory())
    {
        for (const auto& entry : juce::RangedDirectoryIterator(directory, false, audioExtensions, juce::File::findFiles))
            folderFiles.add(entry.getFile());
        folderFiles.sort();
    }
}

void GuitarImpulseLoaderAudioProcessor::setGlobalIRFolder(const juce::File& directory)
{
    if (!directory.isDirectory())
        return;

    const juce::ScopedLock lock(controlLock);
    updateFolder(directory);
    prefs->properties.getUserSettings()->setValue("globalIRFolder", directory.getFullPathName());
    ++stateVersion;
}

juce::File GuitarImpulseLoaderAudioProcessor::getGlobalIRFolder() const
{
    const juce::ScopedLock lock(controlLock);
    return absoluteFile(paths.getProperty("globalIRFolder").toString());
}

juce::Array<juce::File> GuitarImpulseLoaderAudioProcessor::getIRFilesInGlobalFolder() const
{
    const juce::ScopedLock lock(controlLock);
    return folderFiles;
}

void GuitarImpulseLoaderAudioProcessor::setLastBrowsedDirectory(const juce::File& directory)
{
    if (directory.isDirectory())
        prefs->properties.getUserSettings()->setValue("lastBrowsedDirectory", directory.getFullPathName());
}

juce::File GuitarImpulseLoaderAudioProcessor::getLastBrowsedDirectory() const
{
    const auto last = absoluteFile(prefs->properties.getUserSettings()->getValue("lastBrowsedDirectory"));
    if (last.isDirectory())
        return last;
    const auto folder = getGlobalIRFolder();
    return folder.isDirectory() ? folder : juce::File::getSpecialLocation(juce::File::userDocumentsDirectory);
}

void GuitarImpulseLoaderAudioProcessor::addRecentIR(int i, const juce::File& file)
{
    auto& settings = *prefs->properties.getUserSettings();
    const juce::ScopedLock lock(settings.getLock());
    auto recent = getRecentIRs(i);
    recent.removeAllInstancesOf(file);
    recent.insert(0, file);
    const auto prefix = recentPrefix(i);
    for (int j = 0; j < maxRecent; ++j)
    {
        const auto key = prefix + juce::String(j);
        if (j < recent.size())
            settings.setValue(key, juce::URL(recent[j]).toString(false));
        else
            settings.removeValue(key);
    }
}

juce::Array<juce::File> GuitarImpulseLoaderAudioProcessor::getRecentIRs(int i) const
{
    juce::Array<juce::File> files;
    if (!juce::isPositiveAndBelow(i, NUM_SLOTS))
        return files;

    auto& settings = *prefs->properties.getUserSettings();
    const juce::ScopedLock lock(settings.getLock());
    const auto prefix = recentPrefix(i);
    for (int j = 0; j < maxRecent; ++j)
    {
        const auto value = settings.getValue(prefix + juce::String(j));
        const juce::URL url(value);
        const auto file = url.isLocalFile() ? url.getLocalFile() : absoluteFile(value);
        if (file != juce::File())
            files.add(file);
    }
    return files;
}

juce::File GuitarImpulseLoaderAudioProcessor::getDefaultPresetsFolder()
{
    auto folder = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
        .getChildFile(JucePlugin_Manufacturer).getChildFile(JucePlugin_Name).getChildFile("Presets");
    folder.createDirectory();
    return folder;
}

bool GuitarImpulseLoaderAudioProcessor::savePreset(const juce::File& file) const
{
    const juce::ScopedLock lock(controlLock);
    juce::ValueTree preset("Preset");
    preset.setProperty("version", 2, nullptr);
    preset.setProperty("gain", getGlobalGain(), nullptr);
    preset.setProperty("autoPhaseEnabled", getAutoPhaseEnabled(), nullptr);
    preset.setProperty("autoPhasePositive", getAutoPhasePositive(), nullptr);
    for (int i = 0; i < NUM_SLOTS; ++i)
        preset.appendChild(writeSlot(i, getSlot(i)), nullptr);
    return preset.createXml()->writeTo(file);
}

bool GuitarImpulseLoaderAudioProcessor::loadPreset(const juce::File& file)
{
    const auto xml = juce::XmlDocument::parse(file);
    if (xml == nullptr || !xml->hasTagName("Preset"))
        return false;
    const int version = xml->getIntAttribute("version", 1);
    if (version != 1 && version != 2)
        return false;

    const juce::ScopedLock lock(controlLock);
    restoreState(migrateLegacyState(juce::ValueTree::fromXml(*xml), true));
    return true;
}

juce::AudioBuffer<float> GuitarImpulseLoaderAudioProcessor::buildProcessedSummedImpulse(double rate) const
{
    const juce::ScopedLock lock(controlLock);
    juce::ScopedNoDenormals noDenormals;
    const int solo = getSoloedSlot();
    const float global = getGlobalGain();
    const bool automatic = getAutoPhaseEnabled();
    const bool targetPositive = getAutoPhasePositive();
    std::array<juce::AudioBuffer<float>, NUM_SLOTS> processed;
    int maxLength = 0;
    for (int i = 0; i < NUM_SLOTS; ++i)
    {
        const auto index = static_cast<size_t>(i);
        const auto& impulse = impulses[index];
        const auto slot = getSlot(i);
        if (impulse.samples.getNumSamples() == 0 || (solo >= 0 ? i != solo : slot.bypassed))
            continue;

        const double ratio = impulse.sampleRate / rate;
        const int length = juce::jmax(1, juce::roundToInt(impulse.samples.getNumSamples() / ratio));
        const float delay = delayInSamples(slotParameters[index].delay->load(), rate);
        const bool lowCut = slot.lowCutFreq > minimumLowCut;
        const bool highCut = slot.highCutFreq < maximumHighCut;
        const int tail = lowCut || highCut ? static_cast<int>(std::ceil(rate * 0.1)) : 0;
        const int count = length + static_cast<int>(std::ceil(delay)) + tail;
        auto& output = processed[index];
        const int channels = impulse.samples.getNumChannels();
        output.setSize(channels, count);
        output.clear();

        for (int ch = 0; ch < channels; ++ch)
        {
            if (ratio == 1.0)
                output.copyFrom(ch, 0, impulse.samples, ch, 0, length);
            else
            {
                juce::WindowedSincInterpolator interpolator;
                const int latency = juce::roundToInt(interpolator.getBaseLatency() / ratio);
                std::vector<float> resampled(static_cast<size_t>(length + latency));
                interpolator.process(ratio, impulse.samples.getReadPointer(ch), resampled.data(),
                                     length + latency, impulse.samples.getNumSamples(), 0);
                output.copyFrom(ch, 0, resampled.data() + latency, length);
                output.applyGain(ch, 0, length, static_cast<float>(ratio));
            }
        }

        const juce::dsp::ProcessSpec spec { rate, static_cast<juce::uint32>(count),
                                                 static_cast<juce::uint32>(channels) };
        juce::dsp::AudioBlock<float> block(output);
        const juce::dsp::ProcessContextReplacing<float> context(block);
        if (lowCut)
        {
            Filter filter;
            *filter.state = ArrayCoefficients::makeHighPass(rate, filterFrequency(slot.lowCutFreq, rate));
            filter.prepare(spec);
            filter.process(context);
        }
        if (highCut)
        {
            Filter filter;
            *filter.state = ArrayCoefficients::makeLowPass(rate, filterFrequency(slot.highCutFreq, rate));
            filter.prepare(spec);
            filter.process(context);
        }
        if (delay > 0.0f)
        {
            juce::dsp::DelayLine<float> delayLine(static_cast<int>(std::ceil(delay)));
            delayLine.prepare(spec);
            delayLine.setDelay(delay);
            delayLine.process(context);
        }

        output.applyGain(signedGain(i, impulse.positive, global, automatic, targetPositive));
        maxLength = juce::jmax(maxLength, count);
    }

    if (maxLength == 0)
        return {};

    juce::AudioBuffer<float> sum(2, maxLength);
    sum.clear();
    for (const auto& output : processed)
        for (int ch = 0; ch < output.getNumChannels(); ++ch)
            sum.addFrom(ch, 0, output, ch, 0, output.getNumSamples());
    return sum;
}

bool GuitarImpulseLoaderAudioProcessor::writeImpulse(const juce::File& destination,
                                                       const juce::AudioBuffer<float>& samples,
                                                       double rate)
{
    if (samples.getNumSamples() == 0)
        return false;

    const juce::TemporaryFile temporary(destination);
    std::unique_ptr<juce::OutputStream> stream = temporary.getFile().createOutputStream();
    juce::WavAudioFormat format;
    auto writer = format.createWriterFor(stream, juce::AudioFormatWriterOptions()
                                             .withSampleRate(rate)
                                             .withNumChannels(samples.getNumChannels())
                                             .withBitsPerSample(32));
    if (writer == nullptr || !writer->writeFromAudioSampleBuffer(samples, 0, samples.getNumSamples()))
        return false;
    writer.reset();
    return temporary.overwriteTargetFileWithTemporary();
}

bool GuitarImpulseLoaderAudioProcessor::exportSummedImpulse(const juce::File& file) const
{
    const auto preparedRate = exportRate.load();
    const double rate = preparedRate > 0.0 ? preparedRate : 44100.0;
    return writeImpulse(file, buildProcessedSummedImpulse(rate), rate);
}

void GuitarImpulseLoaderAudioProcessor::exportSummedImpulse()
{
    const auto preparedRate = exportRate.load();
    const double rate = preparedRate > 0.0 ? preparedRate : 44100.0;
    auto snapshot = buildProcessedSummedImpulse(rate);
    if (snapshot.getNumSamples() == 0)
    {
        juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,
            "Export", "No impulse response to export.\nLoad at least one IR file first.");
        return;
    }

    exportFileChooser = std::make_unique<juce::FileChooser>(
        "Export summed impulse response as WAV",
        juce::File::getSpecialLocation(juce::File::userDesktopDirectory).getChildFile("summed_ir.wav"),
        "*.wav", true);
    exportFileChooser->launchAsync(juce::FileBrowserComponent::saveMode
                                  | juce::FileBrowserComponent::canSelectFiles
                                  | juce::FileBrowserComponent::warnAboutOverwriting,
        [snapshot = std::move(snapshot), rate](const juce::FileChooser& chooser)
        {
            const auto target = chooser.getResult();
            if (target == juce::File())
                return;
            const auto file = target.hasFileExtension("wav") ? target : target.withFileExtension("wav");
            if (writeImpulse(file, snapshot, rate))
                juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::InfoIcon,
                    "Export complete", "Saved to:\n" + file.getFullPathName());
            else
                juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,
                    "Export failed", "Could not write:\n" + file.getFullPathName());
        });
}

juce::AudioProcessorEditor* GuitarImpulseLoaderAudioProcessor::createEditor()
{
    return new GuitarImpulseLoaderAudioProcessorEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new GuitarImpulseLoaderAudioProcessor();
}
