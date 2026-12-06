#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>

struct SlotParams
{
    juce::File impulseFile;
    bool bypassed = false;
    bool phaseInverted = false;
    float volume = 1.0f;
    float lowCutFreq = 20.0f;
    float highCutFreq = 20000.0f;
    float delayTime = 0.0f;
};
