#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>
struct SlotParams
{
    juce::AudioBuffer<float> impulse;
    juce::File               impulseFile;
    bool  bypassed = false;
    bool  bypassedBeforeSolo = false;
    float volume = 1.0f;
    bool  phaseInverted = false;
    float lowCutFreq = 20.0f;
    float highCutFreq = 20000.0f;
    float delayTime = 0.0f;
    bool hasImpulse() const noexcept { return impulse.getNumSamples() > 0; }
    bool isActive()   const noexcept { return hasImpulse() && !bypassed; }
    void reset()
    {
        impulseFile = juce::File();
        bypassed = false;
        bypassedBeforeSolo = false;
        volume = 1.0f;
        phaseInverted = false;
        lowCutFreq = 20.0f;
        highCutFreq = 20000.0f;
        delayTime = 0.0f;
        impulse.setSize(0, 0);
    }
};
