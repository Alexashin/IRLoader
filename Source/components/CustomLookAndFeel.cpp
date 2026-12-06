#include "CustomLookAndFeel.h"
CustomLookAndFeel::CustomLookAndFeel()
{
    setColour(juce::Slider::thumbColourId, LayoutConstants::ACCENT_COLOR);
    setColour(juce::Slider::rotarySliderFillColourId, LayoutConstants::ACCENT_COLOR);
    setColour(juce::Slider::trackColourId, juce::Colour(70, 70, 80));
    setColour(juce::TextButton::buttonColourId, juce::Colour(70, 75, 85));
    setColour(juce::TextButton::buttonOnColourId, LayoutConstants::ACCENT_COLOR);
    setColour(juce::ToggleButton::tickColourId, LayoutConstants::ACCENT_COLOR);
}
void CustomLookAndFeel::drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                                        float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                                        juce::Slider& slider)
{
    auto radius = juce::jmin(width / 2, height / 2) - 4.0f;
    auto centreX = x + width * 0.5f;
    auto centreY = y + height * 0.5f;
    auto rx = centreX - radius;
    auto ry = centreY - radius;
    auto rw = radius * 2.0f;
    auto angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);
    g.setColour(juce::Colour(50, 52, 60));
    g.fillEllipse(rx, ry, rw, rw);
    g.setColour(juce::Colour(80, 82, 90));
    g.drawEllipse(rx, ry, rw, rw, 2.0f);
    juce::Path filledArc;
    filledArc.addPieSegment(rx, ry, rw, rw, rotaryStartAngle, angle, 0.7f);
    g.setColour(findColour(juce::Slider::rotarySliderFillColourId));
    g.fillPath(filledArc);
    juce::Path thumb;
    auto thumbWidth = radius * 0.2f;
    thumb.addRectangle(-thumbWidth * 0.5f, -radius, thumbWidth, radius * 0.5f);
    thumb.applyTransform(juce::AffineTransform::rotation(angle).translated(centreX, centreY));
    g.setColour(getSliderThumbColor(slider.isMouseOverOrDragging()));
    g.fillPath(thumb);
}
void CustomLookAndFeel::drawLinearSlider(juce::Graphics& g, int x, int y, int width, int height,
                                        float sliderPos, float , float ,
                                        const juce::Slider::SliderStyle , juce::Slider& slider)
{
    auto isHorizontal = slider.isHorizontal();
    auto trackWidth = juce::jmin(6.0f, isHorizontal ? height * 0.25f : width * 0.25f);
    juce::Point<float> startPoint(isHorizontal ? x : x + width * 0.5f,
                                 isHorizontal ? y + height * 0.5f : height + y);
    juce::Point<float> endPoint(isHorizontal ? width + x : startPoint.x,
                               isHorizontal ? startPoint.y : y);
    juce::Path backgroundTrack;
    backgroundTrack.startNewSubPath(startPoint);
    backgroundTrack.lineTo(endPoint);
    g.setColour(juce::Colour(50, 52, 60));
    g.strokePath(backgroundTrack, { trackWidth, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });
    juce::Path filledTrack;
    auto kx = isHorizontal ? sliderPos : (x + width * 0.5f);
    auto ky = isHorizontal ? (y + height * 0.5f) : sliderPos;
    juce::Point<float> minPoint(isHorizontal ? x : kx, isHorizontal ? ky : height + y);
    juce::Point<float> maxPoint(kx, ky);
    filledTrack.startNewSubPath(minPoint);
    filledTrack.lineTo(maxPoint);
    g.setColour(findColour(juce::Slider::rotarySliderFillColourId));
    g.strokePath(filledTrack, { trackWidth, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });
    auto thumbWidth = trackWidth * 2.5f;
    juce::Rectangle<float> thumbRect(maxPoint.x - thumbWidth * 0.5f, maxPoint.y - thumbWidth * 0.5f, thumbWidth, thumbWidth);
    g.setColour(getSliderThumbColor(slider.isMouseOverOrDragging()));
    g.fillEllipse(thumbRect);
}
void CustomLookAndFeel::drawButtonBackground(juce::Graphics& g, juce::Button& button,
    const juce::Colour& ,
    bool shouldDrawButtonAsHighlighted,
    bool shouldDrawButtonAsDown)
{
    auto bounds = button.getLocalBounds().toFloat().reduced(1.0f);
    auto baseColour = getButtonColor(button, shouldDrawButtonAsHighlighted, shouldDrawButtonAsDown);
    if (button.getButtonText() == "CLEAR")
    {
        baseColour = juce::Colour(180, 80, 80);
        if (shouldDrawButtonAsDown)
            baseColour = baseColour.darker(0.3f);
        else if (shouldDrawButtonAsHighlighted)
            baseColour = baseColour.brighter(0.2f);
    }
    g.setColour(baseColour);
    g.fillRoundedRectangle(bounds, 4.0f);
    g.setColour(baseColour.brighter(0.1f));
    g.drawRoundedRectangle(bounds, 4.0f, 1.0f);
}
void CustomLookAndFeel::drawToggleButton(juce::Graphics& g, juce::ToggleButton& button,
    bool ,
    bool )
{
    auto fontSize = juce::jmin(14.0f, button.getHeight() * 0.75f);
    auto tickWidth = fontSize * 1.1f;
    auto boxBounds = juce::Rectangle<float>(2.0f, (button.getHeight() - tickWidth) * 0.5f,
        tickWidth, tickWidth);
    g.setColour(button.findColour(juce::ToggleButton::tickColourId));
    g.drawRect(boxBounds, 1.0f);
    if (button.getToggleState())
    {
        juce::Path tick;
        tick.startNewSubPath(boxBounds.getX() + 2.0f, boxBounds.getCentreY());
        tick.lineTo(boxBounds.getCentreX(), boxBounds.getBottom() - 2.0f);
        tick.lineTo(boxBounds.getRight() - 2.0f, boxBounds.getY() + 2.0f);
        g.strokePath(tick, juce::PathStrokeType(2.0f));
    }
    g.setColour(LayoutConstants::TEXT_COLOR);
    g.setFont(juce::Font(juce::FontOptions(fontSize)));
    if (!button.isEnabled())
        g.setOpacity(0.5f);
    g.drawFittedText(button.getButtonText(),
        button.getLocalBounds().withTrimmedLeft(juce::roundToInt(tickWidth) + 8)
        .withTrimmedRight(2),
        juce::Justification::centredLeft, 10);
}
void CustomLookAndFeel::drawLabel(juce::Graphics& g, juce::Label& label)
{
    g.fillAll(label.findColour(juce::Label::backgroundColourId));
    if (!label.isBeingEdited())
    {
        auto alpha = label.isEnabled() ? 1.0f : 0.5f;
        const juce::Font font(getLabelFont(label));
        g.setColour(label.findColour(juce::Label::textColourId).withMultipliedAlpha(alpha));
        g.setFont(font);
        auto textArea = getLabelBorderSize(label).subtractedFrom(label.getLocalBounds());
        g.drawFittedText(label.getText(), textArea, label.getJustificationType(),
                        juce::jmax(1, (int)(textArea.getHeight() / font.getHeight())),
                        label.getMinimumHorizontalScale());
        g.setColour(label.findColour(juce::Label::outlineColourId).withMultipliedAlpha(alpha));
    }
    else if (label.isEnabled())
    {
        g.setColour(label.findColour(juce::Label::outlineColourId));
    }
    g.drawRect(label.getLocalBounds());
}
juce::Colour CustomLookAndFeel::getSliderThumbColor(bool isHighlighted)
{
    return isHighlighted ? LayoutConstants::ACCENT_COLOR.brighter(0.2f) : LayoutConstants::ACCENT_COLOR;
}
juce::Colour CustomLookAndFeel::getButtonColor(juce::Button& button, bool isHighlighted, bool isDown)
{
    auto baseColour = findColour(juce::TextButton::buttonColourId);
    if (button.getToggleState())
        baseColour = findColour(juce::TextButton::buttonOnColourId);
    if (isDown)
        return baseColour.darker(0.2f);
    else if (isHighlighted)
        return baseColour.brighter(0.1f);
    return baseColour;
}
