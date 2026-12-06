// Утилита для проверки в DAW: пишет блок состояния процессора с загруженным IR в слот 0.
// Использование: IRLoaderStateDump <папка IR> <файл IR> <выход .bin> [volumeDb] [вход.wav выход.wav [блок [подготовленный]]]
// Если заданы вход.wav и выход.wav, вход ещё и прогоняется через процессор блоками по 512.
#include "PluginProcessor.h"
#include <iostream>

int main(int argc, char** argv)
{
    if (argc < 4)
        return 2;
    juce::ScopedJuceInitialiser_GUI init;
    GuitarImpulseLoaderAudioProcessor p;
    const int block = argc > 7 ? std::atoi(argv[7]) : 512;
    const int prepared = argc > 8 ? std::atoi(argv[8]) : 512;
    p.setRateAndBufferSizeDetails(48000.0, prepared);
    p.prepareToPlay(48000.0, prepared);
    p.setGlobalIRFolder(juce::File(argv[1]));
    if (!p.loadImpulse(0, juce::File(argv[2])))
        return 3;
    if (argc > 4)
        p.setSlotVolume(0, juce::Decibels::decibelsToGain(static_cast<float>(std::atof(argv[4]))));
    juce::MemoryBlock blob;
    p.getStateInformation(blob);
    juce::File(argv[3]).replaceWithData(blob.getData(), blob.getSize());
    if (argc > 6)
    {
        juce::AudioFormatManager fm;
        fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> reader(fm.createReaderFor(juce::File(argv[5])));
        if (reader == nullptr)
            return 4;
        const int total = static_cast<int>(reader->lengthInSamples);
        juce::AudioBuffer<float> all(2, total);
        reader->read(&all, 0, total, 0, true, true);
        juce::MidiBuffer midi;
        for (int pos = 0; pos < total; pos += block)
        {
            const int n = juce::jmin(block, total - pos);
            juce::AudioBuffer<float> block(all.getArrayOfWritePointers(), 2, pos, n);
            p.processBlock(block, midi);
            if (pos == 0)
                juce::Thread::sleep(300); // свёртка подгружается асинхронно
        }
        juce::WavAudioFormat wav;
        juce::File(argv[6]).deleteFile();
        std::unique_ptr<juce::OutputStream> out(juce::File(argv[6]).createOutputStream());
        auto writer = wav.createWriterFor(out, juce::AudioFormatWriterOptions{}.withSampleRate(48000.0).withNumChannels(2).withBitsPerSample(32));
        writer->writeFromAudioSampleBuffer(all, 0, total);
    }
    std::cout << "blob " << blob.getSize() << std::endl;
    p.releaseResources();
    return 0;
}
