#include "PluginProcessor.h"

namespace
{
    // Временный WAV с одиночным импульсом (дираком) в позиции `pos`.
    juce::File makeDiracWav(const juce::File& dir, const juce::String& name,
                            double sampleRate, int numSamples, int pos, float amp = 1.0f)
    {
        auto file = dir.getChildFile(name);
        file.deleteFile();
        juce::AudioBuffer<float> b(1, numSamples);
        b.clear();
        b.setSample(0, pos, amp);

        juce::WavAudioFormat wav;
        std::unique_ptr<juce::OutputStream> out(file.createOutputStream());
        auto writer = wav.createWriterFor(out, juce::AudioFormatWriterOptions{}
                                                   .withSampleRate(sampleRate)
                                                   .withNumChannels(1)
                                                   .withBitsPerSample(32));
        writer->writeFromAudioSampleBuffer(b, 0, numSamples);
        return file;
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
            if (peakPos >= 0 && peak < 0.999f)
                return peakPos;
            juce::Thread::sleep(10);
        }
        return -1;
    }

    juce::File tempDir()
    {
        auto d = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("IRLoaderTests");
        d.createDirectory();
        return d;
    }
}

struct ProcessorTests : public juce::UnitTest
{
    ProcessorTests() : juce::UnitTest("IRLoader processor", "IRLoader") {}

    void runTest() override
    {
        auto dir = tempDir();

        beginTest("битый блоб состояния не уничтожает сессию (п.7)");
        {
            GuitarImpulseLoaderAudioProcessor p;
            prepare(p, 48000.0, 512);
            p.setGlobalGain(juce::Decibels::decibelsToGain(-6.0f));

            juce::MemoryBlock good;
            p.getStateInformation(good);
            expect(good.getSize() > 0, "исходное состояние непустое");

            const char junk[] = "this is not a ValueTree";
            p.setStateInformation(junk, (int) sizeof(junk));

            juce::MemoryBlock after;
            p.getStateInformation(after);
            expect(after.getSize() > 0, "после битых данных состояние всё ещё сохраняется");
            expectWithinAbsoluteError(p.getGlobalGain(), juce::Decibels::decibelsToGain(-6.0f), 1.0e-4f);
        }

        beginTest("частота IR учитывается: IR 44.1 кГц в проекте 48 кГц (п.13)");
        {
            // Дирак на 441-м сэмпле при 44.1 кГц = 10 мс. В проекте 48 кГц ожидаем пик около сэмпла 480.
            auto wav = makeDiracWav(dir, "ir44.wav", 44100.0, 2048, 441);
            GuitarImpulseLoaderAudioProcessor p;
            prepare(p, 48000.0, 1024);
            expect(p.loadImpulse(0, wav));
            const int pos = measurePeakPosition(p, 1024);
            expect(pos >= 0, "свёртка выдала сигнал");
            expect(std::abs(pos - 480) <= 6, "пик на ~480, получено " + juce::String(pos));
        }

        beginTest("пустой слот после загрузки пресета не звучит старым IR (п.8)");
        {
            auto wav = makeDiracWav(dir, "ir48.wav", 48000.0, 1024, 10);
            GuitarImpulseLoaderAudioProcessor p;
            prepare(p, 48000.0, 512);
            expect(p.loadImpulse(0, wav));
            expect(measurePeakPosition(p, 512) >= 0, "до пресета слот звучит");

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
    }
};

static ProcessorTests processorTests;
