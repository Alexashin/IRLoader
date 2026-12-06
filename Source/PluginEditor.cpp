#include "PluginEditor.h"
#include "components/MissingFilesWindow.h"

namespace
{
class MissingFilesDialog final : public juce::DialogWindow
{
public:
    MissingFilesDialog()
        : DialogWindow("Missing Impulse Response Files", juce::Colour(0xff323e44), true) {}

    void closeButtonPressed() override
    {
        setVisible(false);
        if (onClose)
            onClose();
    }

    bool escapeKeyPressed() override
    {
        closeButtonPressed();
        return true;
    }

    std::function<void()> onClose;
};
}
GuitarImpulseLoaderAudioProcessorEditor::GuitarImpulseLoaderAudioProcessorEditor(
    GuitarImpulseLoaderAudioProcessor& p)
    : AudioProcessorEditor(&p)
    , audioProcessor(p)
{
    setSize(LayoutConstants::WINDOW_WIDTH, LayoutConstants::WINDOW_HEIGHT);
    initializeComponents();
    setOpaque(true);
    startTimerHz(10);
}
GuitarImpulseLoaderAudioProcessorEditor::~GuitarImpulseLoaderAudioProcessorEditor()
{
    stopTimer();
    missingFilesDialog.reset();
}
void GuitarImpulseLoaderAudioProcessorEditor::initializeComponents()
{
    mainControls = std::make_unique<MainControlsComponent>(audioProcessor, &customLookAndFeel);
    addAndMakeVisible(mainControls.get());
    for (int i = 0; i < GuitarImpulseLoaderAudioProcessor::NUM_SLOTS; ++i)
    {
        slotComponents[static_cast<size_t>(i)] =
            std::make_unique<SlotComponent>(audioProcessor, i, &customLookAndFeel);
        addAndMakeVisible(slotComponents[static_cast<size_t>(i)].get());
    }
    organizationLabel = std::make_unique<juce::Label>(
        "Organization", juce::CharPointer_UTF8("\xC2\xA9 2026 Studio600ru"));
    organizationLabel->setColour(juce::Label::textColourId, LayoutConstants::TEXT_COLOR);
    organizationLabel->setFont(juce::Font(juce::FontOptions(LayoutConstants::SMALL_FONT_SIZE)));
    organizationLabel->setJustificationType(juce::Justification::right);
    organizationLabel->setBorderSize(juce::BorderSize<int>(0));
    addAndMakeVisible(organizationLabel.get());
    emailLabel = std::make_unique<juce::Label>("Email", "600rub@mail.ru");
    emailLabel->setColour(juce::Label::textColourId, LayoutConstants::TEXT_COLOR);
    emailLabel->setFont(juce::Font(juce::FontOptions(LayoutConstants::SMALL_FONT_SIZE)));
    emailLabel->setJustificationType(juce::Justification::right);
    emailLabel->setBorderSize(juce::BorderSize<int>(0));
    addAndMakeVisible(emailLabel.get());
    resized();
}
void GuitarImpulseLoaderAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(LayoutConstants::BACKGROUND_COLOR);
    g.setColour(LayoutConstants::TEXT_COLOR);
    g.setFont(juce::Font(juce::FontOptions(LayoutConstants::TITLE_FONT_SIZE, juce::Font::bold)));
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
    const int slotWidth = bounds.getWidth() / GuitarImpulseLoaderAudioProcessor::NUM_SLOTS;
    for (int i = 0; i < GuitarImpulseLoaderAudioProcessor::NUM_SLOTS; ++i)
    {
        if (slotComponents[static_cast<size_t>(i)])
            slotComponents[static_cast<size_t>(i)]->setBounds(
                bounds.removeFromLeft(slotWidth).reduced(LayoutConstants::SLOT_PADDING));
    }
}
void GuitarImpulseLoaderAudioProcessorEditor::timerCallback()
{
    const auto version = audioProcessor.getStateVersion();
    if (initialSync || displayedVersion != version)
    {
        initialSync = false;
        displayedVersion = version;
        mainControls->refreshFolder();
        for (auto& slot : slotComponents)
            slot->updateControls();
        needsMissingFilesSync = true;
    }

    if (!isShowing())
    {
        if (missingFilesDialog != nullptr)
        {
            missingFilesDialog.reset();
            needsMissingFilesSync = true;
        }
    }
    else if (needsMissingFilesSync)
    {
        needsMissingFilesSync = false;
        updateMissingFilesDialog();
    }

    const bool automatic = audioProcessor.getAutoPhaseEnabled();
    for (auto& slot : slotComponents)
        slot->setAutomaticPhase(automatic);
}

void GuitarImpulseLoaderAudioProcessorEditor::updateMissingFilesDialog()
{
    const auto missing = audioProcessor.getMissingFiles();
    if (missingFilesDialog != nullptr && missingFilesDialog->isVisible() && missing == displayedMissing)
        return;

    missingFilesDialog.reset();
    displayedMissing = missing;
    if (std::none_of(missing.begin(), missing.end(), [](const juce::File& file) { return file != juce::File(); }))
        return;

    auto content = std::make_unique<MissingFilesWindow>(missing);
    auto dialog = std::make_unique<MissingFilesDialog>();
    const juce::Component::SafePointer<GuitarImpulseLoaderAudioProcessorEditor> editor(this);
    const juce::Component::SafePointer<MissingFilesDialog> window(dialog.get());
    dialog->onClose = [editor, missing]
    {
        if (editor != nullptr)
        {
            editor->audioProcessor.skipMissingFiles(missing);
            editor->needsMissingFilesSync = true;
        }
    };
    content->onClose = [window]
    {
        if (window != nullptr)
            window->closeButtonPressed();
    };
    content->onLocate = [editor](int index, const juce::File& original, const juce::File& replacement)
    {
        if (editor == nullptr || !editor->audioProcessor.locateMissingFile(index, original, replacement))
            return false;
        editor->displayedMissing[static_cast<size_t>(index)] = {};
        return true;
    };

    dialog->setUsingNativeTitleBar(false);
    dialog->setResizable(false, false);
    dialog->setContentOwned(content.release(), true);
    dialog->centreAroundComponent(this, dialog->getWidth(), dialog->getHeight());
    dialog->setVisible(true);
    missingFilesDialog = std::move(dialog);
}
