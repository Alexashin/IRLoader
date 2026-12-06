#pragma once

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_processors/juce_audio_processors.h>

namespace parity
{
constexpr double rate = 48000.0;
constexpr int blockSize = 512;
constexpr int warmup = 4 * blockSize;
constexpr int renderLength = 16 * blockSize;
constexpr int slotCount = 4;
constexpr auto pathPrefix = "ref-ir/";

enum class Signal { dirac, noise, sine };

struct Slot
{
    const char* ir = "";
    float volumeDb = 0.0f;
    float lowCut = 20.0f;
    float highCut = 20000.0f;
    float delayMs = 0.0f;
    bool inverted = false;
    bool bypassed = false;
};

struct Scenario
{
    const char* name;
    Signal signal;
    std::array<Slot, slotCount> slots;
    float gainDb;
    bool automatic = false;
    bool positive = true;
    int solo = -1;
};

inline constexpr Scenario fourSlots {
    "four-slots", Signal::noise, {{ { "dirac.wav", -12.0f, 1000, 7600, 0.73f },
                                     { "decay.wav", -7.0f, 120, 4500, 4.65f, true },
                                     { "negative.wav", 0.0f, 20, 20000, 0, false, true },
                                     { "stereo.wav", -4.0f, 530, 1000, 2.75f } }}, -5.0f
};

inline constexpr Scenario scenarios[] {
    { "dirac", Signal::dirac, {{ { "dirac.wav", -3.0f } }}, -7.0f },
    { "filtered-noise", Signal::noise, {{ { "decay.wav", -6.0f, 740, 3300, 3.37f } }}, -4.0f },
    { "stereo-invert", Signal::sine, {{ { "stereo.wav", -2.0f, 310, 9100, 1.21f, true } }}, -8.0f },
    { "auto-positive", Signal::dirac, {{ { "negative.wav", -5.0f, 20, 20000, 5 } }}, -3.0f, true, true },
    { "auto-negative", Signal::noise, {{ { "stereo.wav", -3.0f, 20, 20000, 0, true },
                                        { "negative.wav", -9.0f, 160, 12500, 0.53f } }}, -6.0f, true, false },
    fourSlots,
    { "solo-bypassed", Signal::noise, {{ { "decay.wav" }, { "negative.wav" },
                                        { "stereo.wav", -4.0f, 420, 5100, 2.35f, true, true } }}, -6.0f, false, true, 2 },
    { "all-bypassed", Signal::sine, {{ { "negative.wav", 0.0f, 20, 20000, 0, false, true } }}, -20.0f },
    { "right-only-auto", Signal::dirac, {{ { "right-only.wav" } }}, -6.0f, true, true }
};

inline juce::Identifier slotName(int i) { return { "Slot" + juce::String(i) }; }
inline juce::File impulseFile(const juce::File& directory, const juce::String& name)
{
    return directory.getChildFile("ir").getChildFile(name);
}

inline float linear(float db) { return juce::Decibels::decibelsToGain(db); }

inline juce::MemoryBlock serialise(const juce::ValueTree& tree)
{
    juce::MemoryOutputStream stream;
    tree.writeToStream(stream);
    return stream.getMemoryBlock();
}

inline bool writeWave(const juce::File& file, const juce::AudioBuffer<float>& samples)
{
    if (!file.deleteFile())
        return false;
    std::unique_ptr<juce::OutputStream> stream = file.createOutputStream();
    auto writer = juce::WavAudioFormat().createWriterFor(stream, juce::AudioFormatWriterOptions()
        .withSampleRate(rate).withBitsPerSample(32).withNumChannels(samples.getNumChannels()));
    return writer != nullptr && writer->writeFromAudioSampleBuffer(samples, 0, samples.getNumSamples());
}

inline juce::AudioBuffer<float> readWave(const juce::File& file)
{
    auto stream = file.createInputStream();
    if (stream == nullptr)
        return {};
    juce::WavAudioFormat format;
    std::unique_ptr<juce::AudioFormatReader> reader(format.createReaderFor(stream.release(), true));
    if (reader == nullptr || reader->sampleRate != rate || reader->numChannels != 2
        || reader->lengthInSamples <= 0 || reader->lengthInSamples > renderLength)
        return {};

    const auto length = static_cast<int>(reader->lengthInSamples);
    juce::AudioBuffer<float> samples(2, length);
    return reader->read(&samples, 0, length, 0, true, true) ? std::move(samples) : juce::AudioBuffer<float>();
}

// Fixed integer generator, independent of the platform's standard library distributions.
inline float noise(uint32_t& seed)
{
    seed = 1664525u * seed + 1013904223u;
    return static_cast<float>(seed >> 8u) / 8388608.0f - 1.0f;
}

inline juce::AudioBuffer<float> render(juce::AudioProcessor& processor, Signal signal,
                                       int length = renderLength)
{
    jassert(length >= warmup && length % blockSize == 0);
    juce::AudioBuffer<float> output(2, length), block(2, blockSize);
    juce::MidiBuffer midi;
    uint32_t seed = 0xd52f31ccu;
    for (int offset = 0; offset < length; offset += blockSize)
    {
        block.clear();
        if (offset >= warmup)
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < blockSize; ++i)
                {
                    const int t = offset - warmup + i;
                    float value = 0.0f;
                    switch (signal)
                    {
                        case Signal::dirac: value = t == 0 ? 0.5f : 0.0f; break;
                        case Signal::noise: value = 0.24f * noise(seed); break;
                        case Signal::sine:
                        {
                            const double angle = juce::MathConstants<double>::twoPi * t / rate;
                            value = static_cast<float>(0.12 * std::sin(angle * (ch == 0 ? 123 : 287))
                                                     + 0.15 * std::sin(angle * (ch == 0 ? 1777 : 2531))
                                                     + 0.10 * std::sin(angle * (ch == 0 ? 11219 : 9137)));
                            break;
                        }
                    }
                    block.setSample(ch, i, value);
                }
        processor.processBlock(block, midi);
        for (int ch = 0; ch < 2; ++ch)
            output.copyFrom(ch, offset, block, ch, 0, blockSize);
    }
    return output;
}
}
