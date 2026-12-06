#include "PluginProcessor.h"
#include "PluginEditor.h"
GuitarImpulseLoaderAudioProcessor::GuitarImpulseLoaderAudioProcessor()
{
    juce::PropertiesFile::Options opts;
    opts.applicationName = JucePlugin_Name;
    opts.filenameSuffix = "settings";
    opts.folderName = JucePlugin_Manufacturer;
    opts.osxLibrarySubFolder = "Application Support";
    opts.storageFormat = juce::PropertiesFile::storeAsXML;
    opts.millisecondsBeforeSaving = 0;
    prefs = std::make_unique<juce::PropertiesFile>(opts);
    for (auto& slot : slots)
        slot.reset();
    auto path = prefs->getValue("globalIRFolder");
    if (path.isNotEmpty())
        globalIRFolder = juce::File(path);
    auto lastBrowsed = prefs->getValue("lastBrowsedDirectory");
    if (lastBrowsed.isNotEmpty())
        lastBrowsedDirectory = juce::File(lastBrowsed);
}
GuitarImpulseLoaderAudioProcessor::~GuitarImpulseLoaderAudioProcessor() = default;
void GuitarImpulseLoaderAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    juce::dsp::ProcessSpec spec;
    spec.sampleRate = sampleRate;
    spec.maximumBlockSize = static_cast<juce::uint32> (samplesPerBlock);
    spec.numChannels = 2;
    mixBuffer.setSize(2, samplesPerBlock);
    const int maxDelaySamples = static_cast<int> (sampleRate * MAX_DELAY_SECONDS) + 1;
    for (auto& engine : slotEngines)
    {
        engine.convolution.prepare(spec);
        engine.lowCutFilter.prepare(spec);
        engine.highCutFilter.prepare(spec);
        engine.delayLine.setMaximumDelayInSamples(maxDelaySamples);
        engine.delayLine.prepare(spec);
        engine.scratchBuffer.setSize(2, samplesPerBlock);
    }
    loadAvailableImpulses();
    updateConvolution();
}
void GuitarImpulseLoaderAudioProcessor::releaseResources()
{
    for (auto& engine : slotEngines)
    {
        engine.convolution.reset();
        engine.lowCutFilter.reset();
        engine.highCutFilter.reset();
        engine.delayLine.reset();
    }
}
void GuitarImpulseLoaderAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer,
    juce::MidiBuffer& )
{
    juce::ScopedNoDenormals noDenormals;
    bool anyActive = false;
    for (auto& s : slots)
        if (s.isActive()) { anyActive = true; break; }
    if (!anyActive)
        return;
    const int numChannels = buffer.getNumChannels();
    const int numSamples = buffer.getNumSamples();
    mixBuffer.setSize(numChannels, numSamples, false, false, true);
    mixBuffer.clear();
    for (int i = 0; i < NUM_SLOTS; ++i)
    {
        if (!slots[i].isActive())
            continue;
        auto& engine = slotEngines[i];
        engine.scratchBuffer.setSize(numChannels, numSamples, false, false, true);
        for (int ch = 0; ch < numChannels; ++ch)
            engine.scratchBuffer.copyFrom(ch, 0, buffer, ch, 0, numSamples);
        juce::dsp::AudioBlock<float>             block(engine.scratchBuffer);
        juce::dsp::ProcessContextReplacing<float> ctx(block);
        engine.convolution.process(ctx);
        if (slots[i].lowCutFreq > 20.0f)
            engine.lowCutFilter.process(ctx);
        if (slots[i].highCutFreq < 20000.0f)
            engine.highCutFilter.process(ctx);
        engine.delayLine.process(ctx);
        bool shouldInvert = slots[i].phaseInverted;
        if (autoPhaseEnabled)
            shouldInvert = (engine.detectedPositivePolarity != autoPhasePositive);
        const float slotGain = globalGain * slots[i].volume * (shouldInvert ? -1.0f : 1.0f);
        engine.scratchBuffer.applyGain(slotGain);
        for (int ch = 0; ch < numChannels; ++ch)
            mixBuffer.addFrom(ch, 0, engine.scratchBuffer, ch, 0, numSamples);
    }
    for (int ch = 0; ch < numChannels; ++ch)
        buffer.copyFrom(ch, 0, mixBuffer, ch, 0, numSamples);
}
const juce::String GuitarImpulseLoaderAudioProcessor::getName() const
{
    return JucePlugin_Name;
}
double GuitarImpulseLoaderAudioProcessor::getTailLengthSeconds() const
{
    return MAX_IMPULSE_SECONDS + static_cast<double> (MAX_DELAY_SECONDS);
}
void GuitarImpulseLoaderAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    updateState();
    juce::MemoryOutputStream stream(destData, false);
    state.writeToStream(stream);
}
void GuitarImpulseLoaderAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    juce::MemoryInputStream stream(data, static_cast<size_t> (sizeInBytes), false);
    state = juce::ValueTree::readFromStream(stream);
    if (state.isValid())
    {
        loadFromState();
        updateConvolution();
        checkAndReloadMissingFiles();
    }
}
bool GuitarImpulseLoaderAudioProcessor::loadImpulse(int slotIndex, const juce::File& file)
{
    if (!juce::isPositiveAndBelow(slotIndex, NUM_SLOTS))
    {
        DBG("loadImpulse: invalid slot " << slotIndex);
        return false;
    }
    if (!file.existsAsFile())
    {
        DBG("loadImpulse: file not found " << file.getFullPathName());
        return false;
    }
    juce::AudioFormatManager formatManager;
    formatManager.registerBasicFormats();
    if (auto reader = std::unique_ptr<juce::AudioFormatReader>(formatManager.createReaderFor(file)))
    {
        auto& slot = slots[slotIndex];
        const auto maxByTime = static_cast<juce::int64> (reader->sampleRate * MAX_IMPULSE_SECONDS);
        auto numSamplesToRead = static_cast<int> (juce::jmin(reader->lengthInSamples, maxByTime));
        numSamplesToRead = juce::jlimit(1, MAX_IMPULSE_SAMPLES, numSamplesToRead);
        slot.impulse.setSize(2, numSamplesToRead);
        reader->read(&slot.impulse, 0, numSamplesToRead, 0, true, true);
        slot.impulseFile = file;
        addRecentIR(slotIndex, file);
        updateState();
        loadSlotConvolution(slotIndex);
        refreshSlotEngineParams(slotIndex);
        return true;
    }
    DBG("loadImpulse: failed to create reader for " << file.getFullPathName());
    return false;
}
void GuitarImpulseLoaderAudioProcessor::clearImpulse(int slotIndex)
{
    if (!juce::isPositiveAndBelow(slotIndex, NUM_SLOTS))
        return;
    slots[slotIndex].reset();
    slotEngines[slotIndex].convolution.reset();
    updateState();
}
void GuitarImpulseLoaderAudioProcessor::setSlotBypassed(int i, bool v)
{
    if (juce::isPositiveAndBelow(i, NUM_SLOTS)) { slots[i].bypassed = v; updateState(); }
}
void GuitarImpulseLoaderAudioProcessor::setSlotVolume(int i, float g)
{
    if (juce::isPositiveAndBelow(i, NUM_SLOTS)) { slots[i].volume = g; updateState(); }
}
void GuitarImpulseLoaderAudioProcessor::setSlotPhaseInverted(int i, bool v)
{
    if (juce::isPositiveAndBelow(i, NUM_SLOTS)) { slots[i].phaseInverted = v; updateState(); }
}
void GuitarImpulseLoaderAudioProcessor::setSlotLowCut(int i, float hz)
{
    if (!juce::isPositiveAndBelow(i, NUM_SLOTS))
        return;
    slots[i].lowCutFreq = hz;
    if (getSampleRate() > 0.0)
        *slotEngines[i].lowCutFilter.state =
            *juce::dsp::IIR::Coefficients<float>::makeHighPass(getSampleRate(), juce::jmax(20.0f, hz));
    updateState();
}
void GuitarImpulseLoaderAudioProcessor::setSlotHighCut(int i, float hz)
{
    if (!juce::isPositiveAndBelow(i, NUM_SLOTS))
        return;
    slots[i].highCutFreq = hz;
    if (getSampleRate() > 0.0)
        *slotEngines[i].highCutFilter.state =
            *juce::dsp::IIR::Coefficients<float>::makeLowPass(getSampleRate(), juce::jmin(20000.0f, hz));
    updateState();
}
void GuitarImpulseLoaderAudioProcessor::setSlotDelay(int i, float seconds)
{
    if (!juce::isPositiveAndBelow(i, NUM_SLOTS))
        return;
    slots[i].delayTime = seconds;
    if (getSampleRate() > 0.0)
        slotEngines[i].delayLine.setDelay(
            juce::jlimit(0.0f, MAX_DELAY_SECONDS, seconds) * static_cast<float> (getSampleRate()));
    updateState();
}
void GuitarImpulseLoaderAudioProcessor::setGlobalGain(float g)
{
    globalGain = g;
    updateState();
}
void GuitarImpulseLoaderAudioProcessor::setAutoPhaseEnabled(bool v)
{
    autoPhaseEnabled = v;
    updateState();
}
void GuitarImpulseLoaderAudioProcessor::setAutoPhasePositive(bool v)
{
    autoPhasePositive = v;
    updateState();
}
void GuitarImpulseLoaderAudioProcessor::checkAndReloadMissingFiles(std::function<void()> completionCallback)
{
    if (isLoading)
        return;
    isLoading = true;
    missingFilesCompletionCallback = completionCallback;
    juce::StringArray missingPaths, slotNames;
    juce::Array<int>  missingIndices;
    for (int i = 0; i < NUM_SLOTS; ++i)
    {
        auto& f = slots[i].impulseFile;
        if (f.getFullPathName().isNotEmpty() && !f.existsAsFile())
        {
            missingPaths.add(f.getFullPathName());
            slotNames.add("Slot " + juce::String(i + 1));
            missingIndices.add(i);
        }
    }
    if (missingPaths.isEmpty())
    {
        isLoading = false;
        if (completionCallback)
            completionCallback();
        return;
    }
    showMissingFilesDialog(missingPaths, slotNames, missingIndices, completionCallback);
}
void GuitarImpulseLoaderAudioProcessor::showMissingFilesDialog(const juce::StringArray& missingFiles,
    const juce::StringArray& slotNames,
    const juce::Array<int>& slotIndices,
    std::function<void()>    )
{
    auto* window = new MissingFilesWindow(missingFiles, slotNames, slotIndices);
    window->onLocateNext = [this](int slotIndex, const juce::File& newFile)
        {
            if (juce::isPositiveAndBelow(slotIndex, NUM_SLOTS))
                loadImpulse(slotIndex, newFile);
        };
    window->onSkipAll = [this]
        {
            for (int i = 0; i < NUM_SLOTS; ++i)
            {
                if (slots[i].impulseFile.getFullPathName().isNotEmpty() &&
                    !slots[i].impulseFile.existsAsFile())
                {
                    slots[i].impulseFile = juce::File();
                    slots[i].impulse.setSize(0, 0);
                    slotEngines[i].convolution.reset();
                }
            }
            updateState();
            isLoading = false;
            if (missingFilesCompletionCallback)
                missingFilesCompletionCallback();
        };
    juce::DialogWindow::LaunchOptions options;
    options.content.setOwned(window);
    options.dialogTitle = "Missing Impulse Response Files";
    options.componentToCentreAround = nullptr;
    options.escapeKeyTriggersCloseButton = true;
    options.useNativeTitleBar = false;
    options.resizable = false;
    options.dialogBackgroundColour = juce::Colour(0xff323e44);
    window->setSize(600, 500);
    options.launchAsync();
}
void GuitarImpulseLoaderAudioProcessor::setGlobalIRFolder(const juce::File& directory)
{
    if (!directory.isDirectory())
        return;
    {
        const juce::ScopedLock lock(globalIRMutex);
        globalIRFolder = directory;
    }
    updateState();
    globalIRListeners.call([](juce::ChangeListener& l) { l.changeListenerCallback(nullptr); });
    if (prefs)
        prefs->setValue("globalIRFolder", directory.getFullPathName());
}
juce::File GuitarImpulseLoaderAudioProcessor::getGlobalIRFolder() const
{
    const juce::ScopedLock lock(globalIRMutex);
    return globalIRFolder;
}
void GuitarImpulseLoaderAudioProcessor::setLastBrowsedDirectory(const juce::File& dir)
{
    if (!dir.isDirectory())
        return;
    lastBrowsedDirectory = dir;
    if (prefs)
        prefs->setValue("lastBrowsedDirectory", dir.getFullPathName());
}
juce::File GuitarImpulseLoaderAudioProcessor::getLastBrowsedDirectory() const
{
    if (lastBrowsedDirectory.isDirectory())
        return lastBrowsedDirectory;
    if (prefs)
    {
        const auto stored = prefs->getValue("lastBrowsedDirectory");
        if (stored.isNotEmpty())
        {
            juce::File f(stored);
            if (f.isDirectory())
                return f;
        }
    }
    const auto globalIR = getGlobalIRFolder();
    if (globalIR.isDirectory())
        return globalIR;
    return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory);
}
juce::Array<juce::File> GuitarImpulseLoaderAudioProcessor::getIRFilesInGlobalFolder() const
{
    const juce::ScopedLock lock(globalIRMutex);
    juce::Array<juce::File> files;
    if (!globalIRFolder.isDirectory())
        return files;
    juce::RangedDirectoryIterator iter(globalIRFolder, false,
        "*.wav;*.aif;*.aiff;*.flac;*.mp3",
        juce::File::findFiles);
    for (auto& entry : iter)
        files.add(entry.getFile());
    files.sort();
    return files;
}
void GuitarImpulseLoaderAudioProcessor::addGlobalIRFolderListener(juce::ChangeListener* l)
{
    if (l) globalIRListeners.add(l);
}
void GuitarImpulseLoaderAudioProcessor::removeGlobalIRFolderListener(juce::ChangeListener* l)
{
    if (l) globalIRListeners.remove(l);
}
void GuitarImpulseLoaderAudioProcessor::loadSlotConvolution(int i)
{
    if (getSampleRate() <= 0.0 || !slots[i].hasImpulse())
        return;
    auto& engine = slotEngines[i];
    juce::AudioBuffer<float> irCopy;
    irCopy.makeCopyOf(slots[i].impulse);
    engine.detectedPositivePolarity = detectImpulsePolarity(irCopy);
    engine.convolution.loadImpulseResponse(std::move(irCopy),
        getSampleRate(),
        juce::dsp::Convolution::Stereo::yes,
        juce::dsp::Convolution::Trim::no,
        juce::dsp::Convolution::Normalise::no);
}
void GuitarImpulseLoaderAudioProcessor::refreshSlotEngineParams(int i)
{
    if (getSampleRate() <= 0.0)
        return;
    auto& engine = slotEngines[i];
    auto& p = slots[i];
    *engine.lowCutFilter.state =
        *juce::dsp::IIR::Coefficients<float>::makeHighPass(getSampleRate(), juce::jmax(20.0f, p.lowCutFreq));
    *engine.highCutFilter.state =
        *juce::dsp::IIR::Coefficients<float>::makeLowPass(getSampleRate(), juce::jmin(20000.0f, p.highCutFreq));
    engine.delayLine.setDelay(
        juce::jlimit(0.0f, MAX_DELAY_SECONDS, p.delayTime) * static_cast<float> (getSampleRate()));
}
void GuitarImpulseLoaderAudioProcessor::updateConvolution()
{
    for (int i = 0; i < NUM_SLOTS; ++i)
    {
        loadSlotConvolution(i);
        refreshSlotEngineParams(i);
    }
}
void GuitarImpulseLoaderAudioProcessor::applySlotProcessing(juce::AudioBuffer<float>& buffer,
    double sampleRate,
    const SlotParams& params) const
{
    if (params.delayTime > 0.0f)
    {
        const float clamped = juce::jlimit(0.0f, MAX_DELAY_SECONDS, params.delayTime);
        const int   delaySamples = static_cast<int> (clamped * sampleRate);
        if (delaySamples > 0)
        {
            juce::AudioBuffer<float> delayed(buffer.getNumChannels(),
                buffer.getNumSamples() + delaySamples);
            delayed.clear();
            for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
                delayed.copyFrom(ch, delaySamples, buffer, ch, 0, buffer.getNumSamples());
            buffer = std::move(delayed);
        }
    }
    const bool needsHP = params.lowCutFreq > 20.0f;
    const bool needsLP = params.highCutFreq < 20000.0f;
    if (!needsHP && !needsLP)
        return;
    juce::dsp::ProcessSpec spec;
    spec.sampleRate = sampleRate;
    spec.numChannels = static_cast<juce::uint32>(buffer.getNumChannels());
    spec.maximumBlockSize = static_cast<juce::uint32>(buffer.getNumSamples());
    if (needsHP)
    {
        juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>,
            juce::dsp::IIR::Coefficients<float>> hp;
        hp.state = juce::dsp::IIR::Coefficients<float>::makeHighPass(sampleRate, params.lowCutFreq);
        hp.prepare(spec);
        juce::dsp::AudioBlock<float>              block(buffer);
        juce::dsp::ProcessContextReplacing<float> ctx(block);
        hp.process(ctx);
    }
    if (needsLP)
    {
        juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>,
            juce::dsp::IIR::Coefficients<float>> lp;
        lp.state = juce::dsp::IIR::Coefficients<float>::makeLowPass(sampleRate, params.highCutFreq);
        lp.prepare(spec);
        juce::dsp::AudioBlock<float>              block(buffer);
        juce::dsp::ProcessContextReplacing<float> ctx(block);
        lp.process(ctx);
    }
}
bool GuitarImpulseLoaderAudioProcessor::detectImpulsePolarity(const juce::AudioBuffer<float>& buffer) const
{
    const int n = juce::jmin(512, buffer.getNumSamples());
    if (n == 0) return true;
    float peak = 0.0f;
    int   peakIdx = 0;
    for (int i = 0; i < n; ++i)
    {
        const float abs = std::abs(buffer.getSample(0, i));
        if (abs > peak) { peak = abs; peakIdx = i; }
    }
    return buffer.getSample(0, peakIdx) > 0.0f;
}
juce::AudioBuffer<float> GuitarImpulseLoaderAudioProcessor::buildProcessedSummedImpulse() const
{
    bool anyActive = false;
    for (auto& s : slots)
        if (s.isActive()) { anyActive = true; break; }
    if (!anyActive || getSampleRate() <= 0.0)
        return {};
    int maxLength = 0;
    for (auto& s : slots)
        if (s.isActive())
            maxLength = juce::jmax(maxLength, s.impulse.getNumSamples());
    if (maxLength <= 0)
        return {};
    juce::AudioBuffer<float> summed(2, maxLength);
    summed.clear();
    for (int i = 0; i < NUM_SLOTS; ++i)
    {
        if (!slots[i].isActive())
            continue;
        juce::AudioBuffer<float> processed;
        processed.makeCopyOf(slots[i].impulse);
        applySlotProcessing(processed, getSampleRate(), slots[i]);
        bool shouldInvert = slots[i].phaseInverted;
        if (autoPhaseEnabled)
            shouldInvert = (slotEngines[i].detectedPositivePolarity != autoPhasePositive);
        if (shouldInvert)
            processed.applyGain(-1.0f);
        const float slotGain = globalGain * slots[i].volume;
        const int   copyLen = juce::jmin(processed.getNumSamples(), summed.getNumSamples());
        for (int ch = 0; ch < juce::jmin(2, processed.getNumChannels()); ++ch)
            summed.addFrom(ch, 0, processed, ch, 0, copyLen, slotGain);
    }
    return summed;
}
void GuitarImpulseLoaderAudioProcessor::updateState()
{
    state.removeAllChildren(nullptr);
    state.removeAllProperties(nullptr);
    for (int i = 0; i < NUM_SLOTS; ++i)
    {
        auto s = state.getOrCreateChildWithName("Slot" + juce::String(i), nullptr);
        s.setProperty("filePath", slots[i].impulseFile.getFullPathName(), nullptr);
        s.setProperty("bypassed", slots[i].bypassed, nullptr);
        s.setProperty("volume", slots[i].volume, nullptr);
        s.setProperty("phaseInverted", slots[i].phaseInverted, nullptr);
        s.setProperty("lowCutFreq", slots[i].lowCutFreq, nullptr);
        s.setProperty("highCutFreq", slots[i].highCutFreq, nullptr);
        s.setProperty("delayTime", slots[i].delayTime, nullptr);
    }
    state.setProperty("gain", globalGain, nullptr);
    state.setProperty("autoPhaseEnabled", autoPhaseEnabled, nullptr);
    state.setProperty("autoPhasePositive", autoPhasePositive, nullptr);
    {
        const juce::ScopedLock lock(globalIRMutex);
        if (globalIRFolder.exists())
            state.setProperty("globalIRFolder", globalIRFolder.getFullPathName(), nullptr);
    }
}
void GuitarImpulseLoaderAudioProcessor::loadFromState()
{
    globalGain = state.getProperty("gain", juce::Decibels::decibelsToGain(-13.0f));
    autoPhaseEnabled = state.getProperty("autoPhaseEnabled", true);
    autoPhasePositive = state.getProperty("autoPhasePositive", true);
    {
        const juce::String folder = state.getProperty("globalIRFolder").toString();
        if (folder.isNotEmpty())
        {
            const juce::ScopedLock lock(globalIRMutex);
            globalIRFolder = juce::File(folder);
        }
    }
    for (int i = 0; i < NUM_SLOTS; ++i)
    {
        auto s = state.getChildWithName("Slot" + juce::String(i));
        if (s.isValid())
        {
            slots[i].impulseFile = juce::File(s.getProperty("filePath").toString());
            slots[i].bypassed = s.getProperty("bypassed", false);
            slots[i].volume = s.getProperty("volume", 1.0f);
            slots[i].phaseInverted = s.getProperty("phaseInverted", false);
            slots[i].lowCutFreq = s.getProperty("lowCutFreq", 20.0f);
            slots[i].highCutFreq = s.getProperty("highCutFreq", 20000.0f);
            slots[i].delayTime = s.getProperty("delayTime", 0.0f);
        }
    }
    loadAvailableImpulses();
}
void GuitarImpulseLoaderAudioProcessor::loadAvailableImpulses()
{
    juce::AudioFormatManager formatManager;
    formatManager.registerBasicFormats();
    for (int i = 0; i < NUM_SLOTS; ++i)
    {
        if (!slots[i].impulseFile.existsAsFile())
            continue;
        if (auto reader = std::unique_ptr<juce::AudioFormatReader>(
            formatManager.createReaderFor(slots[i].impulseFile)))
        {
            const auto maxByTime = static_cast<juce::int64> (reader->sampleRate * MAX_IMPULSE_SECONDS);
            auto numSamplesToRead = static_cast<int>(juce::jmin(reader->lengthInSamples, maxByTime));
            numSamplesToRead = juce::jlimit(1, MAX_IMPULSE_SAMPLES, numSamplesToRead);
            slots[i].impulse.setSize(2, numSamplesToRead);
            reader->read(&slots[i].impulse, 0, numSamplesToRead, 0, true, true);
            loadSlotConvolution(i);
        }
    }
}
juce::File GuitarImpulseLoaderAudioProcessor::getPreferencesFile()
{
    auto dir = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
        .getChildFile(JucePlugin_Manufacturer)
        .getChildFile(JucePlugin_Name);
    dir.createDirectory();
    return dir.getChildFile("Preferences.settings");
}
void GuitarImpulseLoaderAudioProcessor::soloSlot(int i)
{
    if (!juce::isPositiveAndBelow(i, NUM_SLOTS))
        return;
    if (soloedSlot == i)
    {
        soloedSlot = -1;
        for (int s = 0; s < NUM_SLOTS; ++s)
            slots[s].bypassed = slots[s].bypassedBeforeSolo;
    }
    else
    {
        for (int s = 0; s < NUM_SLOTS; ++s)
        {
            slots[s].bypassedBeforeSolo = slots[s].bypassed;
            slots[s].bypassed = (s != i);
        }
        soloedSlot = i;
    }
    updateState();
}
void GuitarImpulseLoaderAudioProcessor::clearSolo()
{
    if (soloedSlot == -1) return;
    soloedSlot = -1;
    for (int s = 0; s < NUM_SLOTS; ++s)
        slots[s].bypassed = slots[s].bypassedBeforeSolo;
    updateState();
}
void GuitarImpulseLoaderAudioProcessor::addRecentIR(int slotIndex, const juce::File& file)
{
    if (!juce::isPositiveAndBelow(slotIndex, NUM_SLOTS) || !file.existsAsFile())
        return;
    if (!prefs) return;
    const juce::String prefix = "recentIR_" + juce::String(slotIndex) + "_";
    const int maxRecent = 10;
    juce::Array<juce::File> current = getRecentIRs(slotIndex);
    current.removeAllInstancesOf(file);
    current.insert(0, file);
    while (current.size() > maxRecent)
        current.removeLast();
    for (int i = 0; i < maxRecent; ++i)
        prefs->removeValue(prefix + juce::String(i));
    for (int i = 0; i < current.size(); ++i)
    {
        prefs->setValue(prefix + juce::String(i),
            juce::URL(current[i]).toString(false));
    }
    prefs->saveIfNeeded();
}
juce::Array<juce::File> GuitarImpulseLoaderAudioProcessor::getRecentIRs(int slotIndex) const
{
    juce::Array<juce::File> result;
    if (!juce::isPositiveAndBelow(slotIndex, NUM_SLOTS) || !prefs)
        return result;
    const juce::String prefix = "recentIR_" + juce::String(slotIndex) + "_";
    const int maxRecent = 10;
    for (int i = 0; i < maxRecent; ++i)
    {
        const juce::String val = prefs->getValue(prefix + juce::String(i));
        if (val.isEmpty())
            break;
        juce::File f;
        if (val.startsWith("file:"))
            f = juce::URL(val).getLocalFile();
        else
            f = juce::File(val);
        if (f != juce::File{})
            result.add(f);
    }
    return result;
}
juce::File GuitarImpulseLoaderAudioProcessor::getDefaultPresetsFolder()
{
    auto folder = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
        .getChildFile(JucePlugin_Manufacturer)
        .getChildFile(JucePlugin_Name)
        .getChildFile("Presets");
    folder.createDirectory();
    return folder;
}
bool GuitarImpulseLoaderAudioProcessor::savePreset(const juce::File& file) const
{
    juce::ValueTree preset("Preset");
    preset.setProperty("version", 1, nullptr);
    preset.setProperty("gain", globalGain, nullptr);
    preset.setProperty("autoPhaseEnabled", autoPhaseEnabled, nullptr);
    preset.setProperty("autoPhasePositive", autoPhasePositive, nullptr);
    for (int i = 0; i < NUM_SLOTS; ++i)
    {
        auto s = preset.getOrCreateChildWithName("Slot" + juce::String(i), nullptr);
        s.setProperty("filePath", slots[i].impulseFile.getFullPathName(), nullptr);
        s.setProperty("bypassed", slots[i].bypassed, nullptr);
        s.setProperty("volume", slots[i].volume, nullptr);
        s.setProperty("phaseInverted", slots[i].phaseInverted, nullptr);
        s.setProperty("lowCutFreq", slots[i].lowCutFreq, nullptr);
        s.setProperty("highCutFreq", slots[i].highCutFreq, nullptr);
        s.setProperty("delayTime", slots[i].delayTime, nullptr);
    }
    if (auto xml = preset.createXml())
        return xml->writeTo(file, juce::XmlElement::TextFormat());
    return false;
}
bool GuitarImpulseLoaderAudioProcessor::loadPreset(const juce::File& file)
{
    if (!file.existsAsFile())
        return false;
    auto xml = juce::XmlDocument::parse(file);
    if (xml == nullptr || xml->getTagName() != "Preset")
        return false;
    auto preset = juce::ValueTree::fromXml(*xml);
    if (!preset.isValid())
        return false;
    globalGain = preset.getProperty("gain", juce::Decibels::decibelsToGain(-13.0f));
    autoPhaseEnabled = preset.getProperty("autoPhaseEnabled", true);
    autoPhasePositive = preset.getProperty("autoPhasePositive", true);
    for (int i = 0; i < NUM_SLOTS; ++i)
    {
        auto s = preset.getChildWithName("Slot" + juce::String(i));
        if (s.isValid())
        {
            slots[i].impulseFile = juce::File(s.getProperty("filePath").toString());
            slots[i].bypassed = s.getProperty("bypassed", false);
            slots[i].volume = s.getProperty("volume", 1.0f);
            slots[i].phaseInverted = s.getProperty("phaseInverted", false);
            slots[i].lowCutFreq = s.getProperty("lowCutFreq", 20.0f);
            slots[i].highCutFreq = s.getProperty("highCutFreq", 20000.0f);
            slots[i].delayTime = s.getProperty("delayTime", 0.0f);
        }
        else
        {
            slots[i].reset();
        }
    }
    loadAvailableImpulses();
    updateConvolution();
    updateState();
    checkAndReloadMissingFiles();
    return true;
}
void GuitarImpulseLoaderAudioProcessor::exportSummedImpulse()
{
    auto snapshot = buildProcessedSummedImpulse();
    if (snapshot.getNumSamples() == 0)
    {
        juce::AlertWindow::showMessageBoxAsync(
            juce::MessageBoxIconType::WarningIcon,
            "Export",
            "No impulse response to export.\nLoad at least one IR file first.");
        return;
    }
    exportFileChooser = std::make_unique<juce::FileChooser>(
        "Export summed impulse response as WAV",
        juce::File::getSpecialLocation(juce::File::userDesktopDirectory)
            .getChildFile("summed_ir.wav"),
        "*.wav", true);
    const double sr = getSampleRate() > 0.0 ? getSampleRate() : 44100.0;
    exportFileChooser->launchAsync(
        juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
        [this, snapshot = std::move(snapshot), sr](const juce::FileChooser& fc) mutable
        {
            auto dest = fc.getResult();
            if (dest.getFullPathName().isEmpty()) { exportFileChooser.reset(); return; }
            if (!dest.hasFileExtension("wav")) dest = dest.withFileExtension("wav");
            dest.deleteFile();
            juce::WavAudioFormat wavFormat;
            auto stream = std::unique_ptr<juce::FileOutputStream>(dest.createOutputStream());
            if (!stream) { exportFileChooser.reset(); return; }
            auto writer = std::unique_ptr<juce::AudioFormatWriter>(
                wavFormat.createWriterFor(stream.get(), sr,
                    snapshot.getNumChannels(), 32, {}, 0));
            if (!writer) { exportFileChooser.reset(); return; }
            stream.release();
            writer->writeFromAudioSampleBuffer(snapshot, 0, snapshot.getNumSamples());
            writer.reset();
            juce::AlertWindow::showMessageBoxAsync(
                juce::MessageBoxIconType::InfoIcon,
                "Export complete",
                "Saved to:\n" + dest.getFullPathName());
            exportFileChooser.reset();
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
