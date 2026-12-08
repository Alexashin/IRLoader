#include "PluginEditor.h"
#include "components/MissingFilesWindow.h"

namespace
{
class MissingFilesDialog final : public juce::DialogWindow
{
public:
    MissingFilesDialog()
        : DialogWindow(ui::utf8("Не найдены файлы импульсов"), ui::brand::bg, true) {}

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
    setLookAndFeel(&customLookAndFeel);
    initializeComponents();
    setSize(LayoutConstants::WINDOW_WIDTH, LayoutConstants::WINDOW_HEIGHT);
    setOpaque(true);
    startTimerHz(10);
}
GuitarImpulseLoaderAudioProcessorEditor::~GuitarImpulseLoaderAudioProcessorEditor()
{
    stopTimer();
    missingFilesDialog.reset();
    setLookAndFeel(nullptr);
}
void GuitarImpulseLoaderAudioProcessorEditor::initializeComponents()
{
    mainControls = std::make_unique<MainControlsComponent>(audioProcessor);
    addAndMakeVisible(mainControls.get());
    for (int i = 0; i < GuitarImpulseLoaderAudioProcessor::NUM_SLOTS; ++i)
    {
        slotComponents[static_cast<size_t>(i)] =
            std::make_unique<SlotComponent>(audioProcessor, i);
        addAndMakeVisible(slotComponents[static_cast<size_t>(i)].get());
    }
    organizationLabel = std::make_unique<juce::Label>(
        "Organization", juce::CharPointer_UTF8("\xC2\xA9 2026 Studio600ru"));
    organizationLabel->setColour(juce::Label::textColourId, ui::brand::textMuted);
    organizationLabel->setFont(ui::fonts::text(12.0f));
    organizationLabel->setJustificationType(juce::Justification::centredLeft);
    organizationLabel->setBorderSize(juce::BorderSize<int>(0));
    addAndMakeVisible(organizationLabel.get());
    emailLabel = std::make_unique<juce::Label>("Email", "600rub@mail.ru");
    emailLabel->setColour(juce::Label::textColourId, ui::brand::textMuted);
    emailLabel->setFont(ui::fonts::mono(12.0f));
    emailLabel->setJustificationType(juce::Justification::centredRight);
    emailLabel->setBorderSize(juce::BorderSize<int>(0));
    addAndMakeVisible(emailLabel.get());
}
void GuitarImpulseLoaderAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(ui::brand::bg);
}
void GuitarImpulseLoaderAudioProcessorEditor::resized()
{
    auto bounds = getLocalBounds();
    if (mainControls)
        mainControls->setBounds(bounds.removeFromTop(LayoutConstants::HEADER_HEIGHT + LayoutConstants::GLOBAL_HEIGHT));
    auto footer = bounds.removeFromBottom(LayoutConstants::FOOTER_HEIGHT).reduced(LayoutConstants::MARGIN, 0);
    if (organizationLabel && emailLabel)
    {
        organizationLabel->setBounds(footer.removeFromLeft(240));
        emailLabel->setBounds(footer.removeFromRight(240));
    }
    bounds = bounds.reduced(LayoutConstants::MARGIN, 0);
    constexpr int count = GuitarImpulseLoaderAudioProcessor::NUM_SLOTS;
    const int slotWidth = (bounds.getWidth() - (count - 1) * LayoutConstants::GAP) / count;
    for (auto& slot : slotComponents)
    {
        if (slot)
            slot->setBounds(bounds.removeFromLeft(slotWidth));
        bounds.removeFromLeft(LayoutConstants::GAP);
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

    dialog->setLookAndFeel(&customLookAndFeel);
    dialog->setUsingNativeTitleBar(false);
    dialog->setResizable(false, false);
    dialog->setContentOwned(content.release(), true);
    dialog->centreAroundComponent(this, dialog->getWidth(), dialog->getHeight());
    dialog->setVisible(true);
    missingFilesDialog = std::move(dialog);
}
