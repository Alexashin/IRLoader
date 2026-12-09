#include "PluginProcessor.h"

#include <thread>

#if JUCE_WINDOWS && !defined(__SANITIZE_ADDRESS__)
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
 #include <psapi.h>
#endif

namespace
{
    // Временный WAV с одиночным импульсом (дираком) в позиции `pos`.
    juce::File makeDiracWav(const juce::File& dir, const juce::String& name,
                            double sampleRate, int numSamples, int pos, float amp = 1.0f, int channels = 1)
    {
        auto file = dir.getChildFile(name);
        file.deleteFile();
        juce::AudioBuffer<float> b(channels, numSamples);
        b.clear();
        for (int channel = 0; channel < channels; ++channel)
            b.setSample(channel, pos, amp);

        juce::WavAudioFormat wav;
        std::unique_ptr<juce::OutputStream> out(file.createOutputStream());
        auto writer = wav.createWriterFor(out, juce::AudioFormatWriterOptions{}
                                                   .withSampleRate(sampleRate)
                                                   .withNumChannels(channels)
                                                   .withBitsPerSample(32));
        return writer != nullptr && writer->writeFromAudioSampleBuffer(b, 0, numSamples) ? file : juce::File();
    }

    void prepare(GuitarImpulseLoaderAudioProcessor& p, double sr, int block)
    {
        p.setRateAndBufferSizeDetails(sr, block);
        p.prepareToPlay(sr, block);
    }

    // Прогоняет дирак через процессор. Свёртка подгружается асинхронно, поэтому
    // повторяем, пока не появится ненулевой выход (до ~3 с). Возвращает позицию пика или -1.
    int measurePeakPosition(GuitarImpulseLoaderAudioProcessor& p, int block)
    {
        juce::MidiBuffer midi;
        for (int attempt = 0; attempt < 300; ++attempt)
        {
            juce::AudioBuffer<float> buf(2, block);
            buf.clear();
            buf.setSample(0, 0, 1.0f);
            buf.setSample(1, 0, 1.0f);
            p.processBlock(buf, midi);

            int peakPos = -1;
            float peak = 1.0e-4f;
            for (int i = 0; i < block; ++i)
                if (std::abs(buf.getSample(0, i)) > peak) { peak = std::abs(buf.getSample(0, i)); peakPos = i; }

            // Дирак на входе без активной свёртки проходит как есть в позиции 0 с амплитудой 1.
            if (peakPos > 0 && peak < 0.999f)
                return peakPos;
            juce::Thread::sleep(10);
        }
        return -1;
    }

    juce::MemoryBlock serialise(const juce::ValueTree& tree)
    {
        juce::MemoryBlock bytes;
        juce::MemoryOutputStream stream(bytes, false);
        tree.writeToStream(stream);
        stream.flush();
        return bytes;
    }

    juce::int64 exportedLength(const GuitarImpulseLoaderAudioProcessor& p, const juce::File& dir)
    {
        const auto file = dir.getChildFile("length.wav");
        if (!p.exportSummedImpulse(file))
            return -1;
        juce::WavAudioFormat format;
        std::unique_ptr<juce::AudioFormatReader> reader(format.createReaderFor(file.createInputStream().release(), true));
        return reader != nullptr ? reader->lengthInSamples : -1;
    }

    int peakPosition(const juce::AudioBuffer<float>& buffer)
    {
        int position = 0;
        for (int i = 1; i < buffer.getNumSamples(); ++i)
            if (std::abs(buffer.getSample(0, i)) > std::abs(buffer.getSample(0, position)))
                position = i;
        return position;
    }

   #if JUCE_WINDOWS && !defined(__SANITIZE_ADDRESS__)
    size_t privateBytes()
    {
        PROCESS_MEMORY_COUNTERS_EX memory {};
        const auto size = static_cast<DWORD>(sizeof(memory));
        return GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&memory), size)
            ? memory.PrivateUsage : 0;
    }
   #endif
}

struct ProcessorTests : public juce::UnitTest
{
    ProcessorTests() : juce::UnitTest("IRLoader processor", "IRLoader") {}

    void runTest() override
    {
        beginTest(juce::String::fromUTF8("битый блоб состояния не уничтожает сессию (п.7)"));
        const auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory)
            .getNonexistentChildFile("IRLoaderTests", "", false);
        expect(dir.createDirectory().wasOk());
        const auto ir44 = makeDiracWav(dir, "ir44.wav", 44100.0, 2048, 441);
        const auto ir48 = makeDiracWav(dir, "ir48.wav", 48000.0, 1024, 10);
        const auto stereo = makeDiracWav(dir, "stereo.wav", 48000.0, 1024, 37, 0.5f, 2);

        {
            GuitarImpulseLoaderAudioProcessor p;
            prepare(p, 48000.0, 512);
            p.setGlobalGain(juce::Decibels::decibelsToGain(-6.0f));

            juce::MemoryBlock good;
            p.getStateInformation(good);
            expect(good.getSize() > 0, juce::String::fromUTF8("исходное состояние непустое"));

            p.setStateInformation(nullptr, -1);
            p.setStateInformation(good.getData(), static_cast<int>(good.getSize()) - 1);
            const auto foreign = serialise(juce::ValueTree("OtherPlugin"));
            p.setStateInformation(foreign.getData(), static_cast<int>(foreign.getSize()));

            const char junk[] = "this is not a ValueTree";
            p.setStateInformation(junk, (int) sizeof(junk));

            juce::MemoryBlock after;
            p.getStateInformation(after);
            expect(after.getSize() > 0, juce::String::fromUTF8("после битых данных состояние всё ещё сохраняется"));
            expectWithinAbsoluteError(p.getGlobalGain(), juce::Decibels::decibelsToGain(-6.0f), 1.0e-4f);
        }

        beginTest(juce::String::fromUTF8("частота IR учитывается: IR 44.1 кГц в проекте 48 кГц (п.13)"));
        {
            // Дирак на 441-м сэмпле при 44.1 кГц = 10 мс. В проекте 48 кГц ожидаем пик около сэмпла 480.
            GuitarImpulseLoaderAudioProcessor p;
            prepare(p, 48000.0, 1024);
            expect(p.loadImpulse(0, ir44));
            const int pos = measurePeakPosition(p, 1024);
            expect(pos >= 0, juce::String::fromUTF8("свёртка выдала сигнал"));
            expect(std::abs(pos - 480) <= 6, juce::String::fromUTF8("пик на ~480, получено ") + juce::String(pos));
        }

        beginTest(juce::String::fromUTF8("пустой слот после загрузки пресета не звучит старым IR (п.8)"));
        {
            GuitarImpulseLoaderAudioProcessor p;
            prepare(p, 48000.0, 512);
            expect(p.loadImpulse(0, ir48));
            expect(measurePeakPosition(p, 512) >= 0, juce::String::fromUTF8("до пресета слот звучит"));

            // Пресет, где в слоте 0 путь пуст: слот должен очиститься, а не звучать прежним IR.
            auto preset = dir.getChildFile("empty_preset.xml");
            preset.replaceWithText("<Preset version=\"1\" gain=\"0.2\"><Slot0 filePath=\"\" volume=\"1\"/></Preset>");
            expect(p.loadPreset(preset));

            juce::MidiBuffer midi;
            juce::AudioBuffer<float> buf(2, 512);
            buf.clear();
            buf.setSample(0, 0, 1.0f);
            p.processBlock(buf, midi);
            expectWithinAbsoluteError(buf.getSample(0, 0), 1.0f, 1.0e-6f);
        }

        beginTest(juce::String::fromUTF8("миграция PluginState и круговой проход APVTS (п.7, п.8, п.21)"));
        {
            juce::ValueTree legacy("PluginState");
            legacy.setProperty("globalIRFolder", dir.getFullPathName(), nullptr);
            legacy.setProperty("gain", 0.5, nullptr);
            legacy.setProperty("autoPhaseEnabled", false, nullptr);
            legacy.setProperty("autoPhasePositive", false, nullptr);
            juce::ValueTree slot("Slot0");
            slot.setProperty("filePath", ir44.getFullPathName(), nullptr);
            slot.setProperty("volume", 0.5, nullptr);
            slot.setProperty("delayTime", 0.050, nullptr);
            slot.setProperty("phaseInverted", true, nullptr);
            slot.setProperty("lowCutFreq", 80.0, nullptr);
            slot.setProperty("highCutFreq", 12000.0, nullptr);
            legacy.appendChild(slot, nullptr);
            const auto oldBlob = serialise(legacy);

            GuitarImpulseLoaderAudioProcessor source;
            expect(source.loadImpulse(1, ir48));
            std::thread restore([&]
            {
                source.setStateInformation(oldBlob.getData(), static_cast<int>(oldBlob.getSize()));
            });
            restore.join();

            const auto migrated = source.getSlot(0);
            expect(migrated.impulseFile == ir44);
            expect(source.getSlot(1).impulseFile == juce::File());
            expect(source.getGlobalIRFolder() == dir);
            expectWithinAbsoluteError(source.getGlobalGain(), 0.5f, 0.003f);
            expectWithinAbsoluteError(migrated.volume, 0.5f, 0.003f);
            expectWithinAbsoluteError(migrated.delayTime, 0.005f, 1.0e-6f);
            expectEquals(migrated.lowCutFreq, 80.0f);
            expectEquals(migrated.highCutFreq, 12000.0f);
            expect(migrated.phaseInverted);
            expect(!source.getAutoPhaseEnabled() && !source.getAutoPhasePositive());

            juce::MemoryBlock newBlob;
            source.getStateInformation(newBlob);
            GuitarImpulseLoaderAudioProcessor restored;
            restored.setStateInformation(newBlob.getData(), static_cast<int>(newBlob.getSize()));
            juce::MemoryBlock savedAgain;
            restored.getStateInformation(savedAgain);
            const auto first = juce::ValueTree::readFromData(newBlob.getData(), newBlob.getSize());
            const auto second = juce::ValueTree::readFromData(savedAgain.getData(), savedAgain.getSize());
            expect(first.hasType("IRLoaderState"));
            expect(first.isEquivalentTo(second));
            expect(restored.getSlot(0).impulseFile == ir44);
            expect(restored.getGlobalIRFolder() == dir);
        }

        beginTest(juce::String::fromUTF8("пресет v1 без SlotN очищает слот, пропавший путь хранится отдельно (п.4, п.8, п.10)"));
        {
            GuitarImpulseLoaderAudioProcessor p;
            expect(p.loadImpulse(2, ir48));
            const auto missing = dir.getChildFile("missing.wav");
            juce::XmlElement preset("Preset");
            preset.setAttribute("version", 1);
            auto* slot = preset.createNewChildElement("Slot0");
            slot->setAttribute("filePath", missing.getFullPathName());
            slot->setAttribute("bypassed", 1);
            const auto file = dir.getChildFile("missing.xml");
            expect(preset.writeTo(file));
            expect(p.loadPreset(file));
            expect(p.getSlot(0).bypassed);
            expect(p.getSlot(2).impulseFile == juce::File());
            const auto unresolved = p.getMissingFiles();
            expect(unresolved[0] == missing);
            expect(!p.locateMissingFile(0, missing, dir.getChildFile("still-missing.wav")));
            expect(p.locateMissingFile(0, missing, ir44));
            p.skipMissingFiles(unresolved);
            expect(p.getSlot(0).impulseFile == ir44);
            expect(p.getMissingFiles()[0] == juce::File());
            expect(p.loadPreset(file));
            p.skipMissingFiles(p.getMissingFiles());
            expect(p.getSlot(0).impulseFile == juce::File());
            expect(p.getSlot(0).bypassed);
        }

        beginTest(juce::String::fromUTF8("Solo не изменяет и не сериализует bypass (п.9)"));
        {
            GuitarImpulseLoaderAudioProcessor p;
            p.setSlotBypassed(0, true);
            p.soloSlot(0);
            expectEquals(p.getSoloedSlot(), 0);
            expect(p.getSlot(0).bypassed && !p.getSlot(1).bypassed);
            p.soloSlot(1);
            expectEquals(p.getSoloedSlot(), 1);
            expect(p.getSlot(0).bypassed && !p.getSlot(1).bypassed);

            GuitarImpulseLoaderAudioProcessor restored;
            juce::MemoryBlock blob;
            p.getStateInformation(blob);
            restored.setStateInformation(blob.getData(), static_cast<int>(blob.getSize()));
            expectEquals(restored.getSoloedSlot(), -1);
            expect(restored.getSlot(0).bypassed && !restored.getSlot(1).bypassed);

            const auto preset = dir.getChildFile("solo.xml");
            expect(p.savePreset(preset));
            expect(restored.loadPreset(preset));
            expect(restored.getSlot(0).bypassed && !restored.getSlot(1).bypassed);
            p.clearSolo();
            expectEquals(p.getSoloedSlot(), -1);
            expect(p.getSlot(0).bypassed && !p.getSlot(1).bypassed);
        }

        beginTest(juce::String::fromUTF8("экспорт ресемплирует IR и сохраняет хвост после задержки (п.14)"));
        {
            const auto input = makeDiracWav(dir, "tail.wav", 44100.0, 882, 850, 0.5f);
            GuitarImpulseLoaderAudioProcessor p;
            prepare(p, 48000.0, 64);
            expect(p.loadImpulse(0, input));
            p.setSlotDelay(0, 0.005f);
            const auto output = dir.getChildFile("export.wav");
            expect(p.exportSummedImpulse(output));

            juce::WavAudioFormat format;
            std::unique_ptr<juce::AudioFormatReader> reader(format.createReaderFor(output.createInputStream().release(), true));
            expect(reader != nullptr);
            if (reader != nullptr)
            {
                expectEquals(reader->sampleRate, 48000.0);
                expectEquals(reader->lengthInSamples, static_cast<juce::int64>(1200));
                juce::AudioBuffer<float> samples(2, static_cast<int>(reader->lengthInSamples));
                expect(reader->read(&samples, 0, samples.getNumSamples(), 0, true, true));
                const int expectedPeak = juce::roundToInt(850.0 * 48000.0 / 44100.0) + 240;
                expect(std::abs(peakPosition(samples) - expectedPeak) <= 1);
                expect(samples.getMagnitude(0, 1100, 100) > 0.05f);
            }
        }

        beginTest(juce::String::fromUTF8("длина IR: обрезка, звук, состояние проекта и пресет"));
        {
            // Дирак на 300 мс: за пределами 100 и 200 мс, внутри 400.
            const auto input = makeDiracWav(dir, "long.wav", 48000.0, 24000, 14400, 0.5f);
            GuitarImpulseLoaderAudioProcessor p;
            prepare(p, 48000.0, 16384);
            expectEquals(p.getImpulseLengthMs(), 100);
            expect(p.loadImpulse(0, input));
            expectEquals(exportedLength(p, dir), static_cast<juce::int64>(4800));
            p.setImpulseLengthMs(200);
            expectEquals(exportedLength(p, dir), static_cast<juce::int64>(9600));
            p.setImpulseLengthMs(400);
            expectEquals(exportedLength(p, dir), static_cast<juce::int64>(19200));
            expectWithinAbsoluteError(p.getTailLengthSeconds(), 0.405, 1.0e-9);
            expectEquals(measurePeakPosition(p, 16384), 14400);
            p.setImpulseLengthMs(250);
            expectEquals(p.getImpulseLengthMs(), 100);
            p.setImpulseLengthMs(400);

            juce::MemoryBlock blob;
            p.getStateInformation(blob);
            GuitarImpulseLoaderAudioProcessor restored;
            restored.setStateInformation(blob.getData(), static_cast<int>(blob.getSize()));
            expectEquals(restored.getImpulseLengthMs(), 400);

            const auto preset = dir.getChildFile("long.xml");
            expect(p.savePreset(preset));
            GuitarImpulseLoaderAudioProcessor fromPreset;
            expect(fromPreset.loadPreset(preset));
            expectEquals(fromPreset.getImpulseLengthMs(), 400);

            // Пресет, сохранённый до появления настройки, возвращает 100 мс.
            auto xml = juce::XmlDocument::parse(preset);
            xml->removeAttribute("irLengthMs");
            expect(xml->writeTo(preset));
            expect(fromPreset.loadPreset(preset));
            expectEquals(fromPreset.getImpulseLengthMs(), 100);
        }

        beginTest(juce::String::fromUTF8("моно, несовместимая раскладка и блок больше подготовленного (п.3)"));
        {
            GuitarImpulseLoaderAudioProcessor p;
            auto layout = p.getBusesLayout();
            layout.inputBuses.set(0, juce::AudioChannelSet::mono());
            expect(!p.isBusesLayoutSupported(layout));
            layout.outputBuses.set(0, juce::AudioChannelSet::mono());
            expect(p.setBusesLayout(layout));
            expect(p.loadImpulse(0, stereo));
            prepare(p, 48000.0, 32);
            juce::AudioBuffer<float> buffer(1, 1501);
            juce::MidiBuffer midi;
            buffer.clear();
            p.processBlock(buffer, midi); // слот включается с нарастанием gain, прогреваем
            buffer.clear();
            buffer.setSample(0, 0, 1.0f);
            p.processBlock(buffer, midi);
            expectEquals(peakPosition(buffer), 37);
            expectWithinAbsoluteError(buffer.getSample(0, 37), 0.5f * p.getGlobalGain(), 1.0e-4f);
        }

        beginTest(juce::String::fromUTF8("10 секунд загрузок, очисток и автоматизации при обработке (п.1, п.2, п.5, п.15)"));
        {
            GuitarImpulseLoaderAudioProcessor p;
            prepare(p, 48000.0, 64);
            std::atomic<bool> stop { false };
            int blocks = 0;
            bool finite = true;
            std::thread audio([&]
            {
                juce::AudioBuffer<float> buffer(2, 64);
                juce::MidiBuffer midi;
                while (!stop.load())
                {
                    buffer.clear();
                    buffer.setSample(0, 0, 0.1f);
                    p.processBlock(buffer, midi);
                    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
                        finite = finite && std::isfinite(buffer.getSample(0, sample));
                    ++blocks;
                    std::this_thread::sleep_for(std::chrono::milliseconds(1));
                }
            });

            const std::array<juce::File, 3> files { ir44, ir48, stereo };
            const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(10);
            int iterations = 0;
            bool loaded = true;
            while (std::chrono::steady_clock::now() < end)
            {
                const int slot = iterations % GuitarImpulseLoaderAudioProcessor::NUM_SLOTS;
                if (iterations % 5 == 0)
                    p.clearImpulse(slot);
                else
                    loaded = p.loadImpulse(slot, files[static_cast<size_t>(iterations % 3)]) && loaded;
                p.setSlotVolume(slot, 0.25f + 0.01f * static_cast<float>(iterations % 70));
                p.setSlotBypassed(slot, iterations % 7 == 0);
                p.setSlotLowCut(slot, static_cast<float>(20 + iterations % 900));
                p.setSlotHighCut(slot, static_cast<float>(1000 + iterations % 19000));
                p.setSlotDelay(slot, 0.001f * static_cast<float>(iterations % 6));
                p.setAutoPhaseEnabled(iterations % 2 == 0);
                p.setSlotPhaseInverted(slot, iterations % 3 == 0);
                ++iterations;
                std::this_thread::sleep_for(std::chrono::milliseconds(2));
            }
            stop.store(true);
            audio.join();
            expect(loaded);
            expect(iterations > 100 && blocks > 100);
            expect(finite);
        }

        beginTest(juce::String::fromUTF8("200 циклов создания и удаления процессора с редактором"));
        {
            auto cycle = []
            {
                GuitarImpulseLoaderAudioProcessor p;
                std::unique_ptr<juce::AudioProcessorEditor> editor(p.createEditorAndMakeActive());
                return editor != nullptr;
            };
            for (int i = 0; i < 10; ++i)
                cycle();
            // ASan резервирует отдельные страницы и удерживает освобождённые блоки.
            // Private bytes сравниваются при работе с обычным аллокатором.
           #if JUCE_WINDOWS && !defined(__SANITIZE_ADDRESS__)
            const auto before = privateBytes();
           #endif
            bool created = true;
            for (int i = 0; i < 200; ++i)
                created = cycle() && created;
            expect(created);
           #if JUCE_WINDOWS && !defined(__SANITIZE_ADDRESS__)
            const auto after = privateBytes();
            constexpr size_t budget = 32 * 1024 * 1024;
            expect(before != 0 && after != 0);
            expect(after <= before + budget,
                   "Private bytes: " + juce::String(static_cast<juce::int64>(before)) + juce::String::fromUTF8(" → ")
                   + juce::String(static_cast<juce::int64>(after)));
           #endif
        }

        expect(dir.deleteRecursively());
    }
};

static ProcessorTests processorTests;
