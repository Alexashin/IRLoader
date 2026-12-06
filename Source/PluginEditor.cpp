#include "PluginEditor.h"
GuitarImpulseLoaderAudioProcessorEditor::GuitarImpulseLoaderAudioProcessorEditor(
    GuitarImpulseLoaderAudioProcessor& p)
    : AudioProcessorEditor(&p)
    , audioProcessor(p)
{
    setSize(LayoutConstants::WINDOW_WIDTH, LayoutConstants::WINDOW_HEIGHT);
    initializeComponents();
    setOpaque(true);
}
GuitarImpulseLoaderAudioProcessorEditor::~GuitarImpulseLoaderAudioProcessorEditor() = default;
void GuitarImpulseLoaderAudioProcessorEditor::initializeComponents()
{
    mainControls = std::make_unique<MainControlsComponent>(audioProcessor, &customLookAndFeel);
    addAndMakeVisible(mainControls.get());
    for (int i = 0; i < audioProcessor.NUM_SLOTS; ++i)
    {
        slotComponents[static_cast<size_t>(i)] =
            std::make_unique<SlotComponent>(audioProcessor, i, &customLookAndFeel);
        addAndMakeVisible(slotComponents[static_cast<size_t>(i)].get());
    }
    organizationLabel = std::make_unique<juce::Label>(
        "Organization", juce::CharPointer_UTF8("\xC2\xA9 2026 Studio600ru"));
    organizationLabel->setColour(juce::Label::textColourId, LayoutConstants::TEXT_COLOR);
    organizationLabel->setFont(juce::Font(LayoutConstants::SMALL_FONT_SIZE));
    organizationLabel->setJustificationType(juce::Justification::right);
    organizationLabel->setBorderSize(juce::BorderSize<int>(0));
    addAndMakeVisible(organizationLabel.get());
    emailLabel = std::make_unique<juce::Label>("Email", "600rub@mail.ru");
    emailLabel->setColour(juce::Label::textColourId, LayoutConstants::TEXT_COLOR);
    emailLabel->setFont(juce::Font(LayoutConstants::SMALL_FONT_SIZE));
    emailLabel->setJustificationType(juce::Justification::right);
    emailLabel->setBorderSize(juce::BorderSize<int>(0));
    addAndMakeVisible(emailLabel.get());
    resized();
}
void GuitarImpulseLoaderAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(LayoutConstants::BACKGROUND_COLOR);
    g.setColour(LayoutConstants::TEXT_COLOR);
    g.setFont(juce::Font(LayoutConstants::TITLE_FONT_SIZE, juce::Font::bold));
    g.drawText("IMPULSE LOADER",
        getLocalBounds().removeFromTop(LayoutConstants::HEADER_HEIGHT),
        juce::Justification::centred);
}
void GuitarImpulseLoaderAudioProcessorEditor::resized()
{
    auto bounds = getLocalBounds().reduced(LayoutConstants::MARGIN);
    bounds.removeFromTop(LayoutConstants::HEADER_HEIGHT);
    if (mainControls)
        mainControls->setBounds(bounds.removeFromTop(LayoutConstants::MAIN_CONTROLS_HEIGHT));
    constexpr int FOOTER_HEIGHT = 30;
    constexpr int LABEL_WIDTH = 200;
    constexpr int LABEL_HEIGHT = 20;
    auto footerArea = bounds.removeFromBottom(FOOTER_HEIGHT);
    if (organizationLabel && emailLabel)
    {
        emailLabel->setBounds(footerArea.getRight() - LABEL_WIDTH,
            footerArea.getBottom() - LABEL_HEIGHT,
            LABEL_WIDTH, LABEL_HEIGHT);
        organizationLabel->setBounds(footerArea.getRight() - LABEL_WIDTH,
            footerArea.getBottom() - 2 * LABEL_HEIGHT,
            LABEL_WIDTH, LABEL_HEIGHT);
    }
    const int slotWidth = bounds.getWidth() / audioProcessor.NUM_SLOTS;
    for (int i = 0; i < audioProcessor.NUM_SLOTS; ++i)
    {
        if (slotComponents[static_cast<size_t>(i)])
            slotComponents[static_cast<size_t>(i)]->setBounds(
                bounds.removeFromLeft(slotWidth).reduced(LayoutConstants::SLOT_PADDING));
    }
}
std::array<SlotComponent*, 4> GuitarImpulseLoaderAudioProcessorEditor::getSlotComponents()
{
    std::array<SlotComponent*, 4> result;
    for (int i = 0; i < 4; ++i)
        result[static_cast<size_t>(i)] = slotComponents[static_cast<size_t>(i)].get();
    return result;
}
void GuitarImpulseLoaderAudioProcessorEditor::refreshAllComponents()
{
    if (mainControls)
        mainControls->refreshFromProcessor();
    for (auto& slot : slotComponents)
        if (slot)
            slot->updateControls();
}
