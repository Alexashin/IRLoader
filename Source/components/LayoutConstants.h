#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
namespace LayoutConstants
{
    constexpr int WINDOW_WIDTH  = 1000;
    constexpr int WINDOW_HEIGHT = 650;
    constexpr int MARGIN        = 10;
    constexpr int MAIN_CONTROLS_HEIGHT = 120;
    constexpr int GAIN_CONTROL_WIDTH   = 180;
    constexpr int PHASE_CONTROLS_WIDTH = 250;
    constexpr int COMPONENT_HEIGHT     = 50;
    constexpr int PADDING              = 5;
    constexpr int SLOT_PADDING           = 12;
    constexpr int SLOT_BUTTON_HEIGHT     = 35;
    constexpr int SLOT_CHECKBOX_HEIGHT   = 25;
    constexpr int SLOT_CLEAR_BUTTON_HEIGHT = 25;
    constexpr int SLOT_ROTARY_HEIGHT     = 80;
    constexpr int SLOT_LABEL_HEIGHT      = 20;
    constexpr int SLOT_FILE_LABEL_HEIGHT = 25;
    constexpr int SLOT_ROW_HEIGHT        = 100;
    constexpr int HEADER_HEIGHT          = 50;
    const juce::Colour BACKGROUND_COLOR  = juce::Colour (40, 42, 50);
    const juce::Colour SLOT_BORDER_COLOR = juce::Colour (60, 63, 70);
    const juce::Colour TEXT_COLOR        = juce::Colours::white;
    const juce::Colour ACCENT_COLOR      = juce::Colour (100, 150, 220);
    constexpr float TITLE_FONT_SIZE    = 24.0f;
    constexpr float HEADER_FONT_SIZE   = 16.0f;
    constexpr float LABEL_FONT_SIZE    = 14.0f;
    constexpr float SMALL_FONT_SIZE    = 11.0f;
    constexpr int TOOLTIP_DELAY_MS      = 500;
}
