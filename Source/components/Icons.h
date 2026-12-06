#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
namespace Icons
{
    static constexpr const char* gearSvg = R"SVG(
<svg width="24" height="24" viewBox="0 0 24 24" xmlns="http://www.w3.org/2000/svg">
  <path fill="#AAB2C0" d="M12 15.5a3.5 3.5 0 1 0 0-7 3.5 3.5 0 0 0 0 7zm9-3.5c0-.6-.1-1.1-.2-1.7l2.1-1.7-2-3.5-2.6 1a7.6 7.6 0 0 0-2.9-1.7l-.4-2.8H9l-.4 2.8c-1 .3-2 .9-2.9 1.7l-2.6-1-2 3.5 2.1 1.7c-.1.6-.2 1.1-.2 1.7s.1 1.1.2 1.7L.1 18l2 3.5 2.6-1c.9.8 1.9 1.4 2.9 1.7l.4 2.8h4.6l.4-2.8c1-.3 2-.9 2.9-1.7l2.6 1 2-3.5-2.1-1.7c.1-.6.2-1.1.2-1.7z"/>
</svg>
)SVG";
    inline std::unique_ptr<juce::Drawable> createGear()
    {
        auto svg = juce::parseXML(gearSvg);
        if (svg.get() != nullptr)
            return juce::Drawable::createFromSVG(*svg);
        return {};
    }
}
