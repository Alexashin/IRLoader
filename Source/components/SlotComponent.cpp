#include "SlotComponent.h"

namespace
{
using ui::utf8;
namespace brand = ui::brand;

juce::String number(double value, int decimals)
{
    return juce::String(value, decimals).replaceCharacter('.', ',');
}

double parseNumber(const juce::String& text)
{
    const auto value = text.replaceCharacter(',', '.').getDoubleValue();
    return text.containsIgnoreCase(utf8("к")) ? value * 1000.0 : value;
}

juce::String frequency(double hz)
{
    return hz < 1000.0 ? juce::String(juce::roundToInt(hz)) + utf8(" Гц") : number(hz / 1000.0, 1) + utf8(" кГц");
}
}

SlotComponent::SlotComponent(GuitarImpulseLoaderAudioProcessor& processor, int slotIdx)
    : audioProcessor(processor)
    , slotIndex(slotIdx)
    , volumeKnob(utf8("Громкость"))
    , delayKnob(utf8("Задержка"))
    , lowCutKnob(utf8("Срез НЧ"))
    , highCutKnob(utf8("Срез ВЧ"))
{
    jassert(juce::isPositiveAndBelow(slotIndex, GuitarImpulseLoaderAudioProcessor::NUM_SLOTS));
    setupControls();
    auto& state = audioProcessor.getParameters();
    const auto id = [this](juce::StringRef key)
    {
        return GuitarImpulseLoaderAudioProcessor::slotParameterID(slotIndex, key);
    };
    bypassAttachment.emplace(state, id("bypass"), bypassButton);
    phaseAttachment.emplace(state, id("phase"), phaseButton);
    volumeAttachment.emplace(state, id("volume"), volumeKnob.getSlider());
    lowCutAttachment.emplace(state, id("lowcut"), lowCutKnob.getSlider());
    highCutAttachment.emplace(state, id("highcut"), highCutKnob.getSlider());
    delayAttachment.emplace(state, id("delay"), delayKnob.getSlider());
    for (auto* knob : { &volumeKnob, &delayKnob, &lowCutKnob, &highCutKnob })
        knob->refresh();
    updateControls();
    setAutomaticPhase(audioProcessor.getAutoPhaseEnabled());
}

SlotComponent::~SlotComponent()
{
    fileChooser.reset();
}

void SlotComponent::setupControls()
{
    loadButton.onClick = [this] { loadImpulse(); };
    clearButton.setButtonText(utf8("Убрать"));
    clearButton.setTooltip(utf8("Убрать IR из слота"));
    clearButton.onClick = [this] { clearImpulse(); };
    clearButton.setEnabled(false);
    soloButton.setClickingTogglesState(false);
    soloButton.setTooltip(utf8("Слушать только этот слот"));
    soloButton.onClick = [this] { audioProcessor.soloSlot(slotIndex); };
    bypassButton.setTooltip(utf8("Выключить слот"));
    bypassButton.onStateChange = [this] { updateBypassLook(); };
    phaseButton.setButtonText(utf8("Фаза"));
    phaseButton.setTooltip(utf8("Инвертировать фазу слота"));
    prevIRButton.setButtonText(utf8("‹"));
    nextIRButton.setButtonText(utf8("›"));
    prevIRButton.setTooltip(utf8("Предыдущий файл в папке"));
    nextIRButton.setTooltip(utf8("Следующий файл в папке"));
    prevIRButton.onClick = [this] { stepIR(-1); };
    nextIRButton.onClick = [this] { stepIR(+1); };
    recentButton.setButtonText(utf8("Недавние"));
    recentButton.onClick = [this] { showRecentMenu(); };

    volumeKnob.format = [](double v) { return number(v, 1) + utf8(" дБ"); };
    delayKnob.format = [](double v) { return number(v, 2) + utf8(" мс"); };
    lowCutKnob.format = frequency;
    highCutKnob.format = frequency;
    for (auto* knob : { &volumeKnob, &delayKnob, &lowCutKnob, &highCutKnob })
        knob->parse = parseNumber;

    irDropdown.setTextWhenNoChoicesAvailable(utf8("Папка не выбрана"));
    irDropdown.onChange = [this]
    {
        const int index = irDropdown.getSelectedId() - 1;
        if (juce::isPositiveAndBelow(index, folderFiles.size()))
        {
            audioProcessor.loadImpulse(slotIndex, folderFiles[index]);
            updateFileLabel();
        }
    };

    for (auto* child : std::initializer_list<juce::Component*>{ &loadButton, &prevIRButton, &nextIRButton, &recentButton,
             &clearButton, &irDropdown, &bypassButton, &soloButton, &phaseButton, &volumeKnob, &delayKnob,
             &lowCutKnob, &highCutKnob })
        addAndMakeVisible(child);
}

void SlotComponent::resized()
{
    auto bounds = getLocalBounds().reduced(LayoutConstants::SLOT_PADDING);
    captionArea = bounds.removeFromTop(20);
    bounds.removeFromTop(8);
    loadButton.setBounds(bounds.removeFromTop(52));
    bounds.removeFromTop(8);
    auto navRow = bounds.removeFromTop(brand::controlHeight);
    prevIRButton.setBounds(navRow.removeFromLeft(32));
    navRow.removeFromLeft(4);
    nextIRButton.setBounds(navRow.removeFromLeft(32));
    navRow.removeFromLeft(4);
    clearButton.setBounds(navRow.removeFromRight(64));
    navRow.removeFromRight(4);
    recentButton.setBounds(navRow);
    bounds.removeFromTop(8);
    irDropdown.setBounds(bounds.removeFromTop(brand::controlHeight));
    bounds.removeFromTop(12);
    dividerY = bounds.getY();
    bounds.removeFromTop(14);

    auto ledRow = bounds.removeFromTop(brand::controlHeight);
    const int ledWidth = (ledRow.getWidth() - 8) / 3;
    bypassButton.setBounds(ledRow.removeFromLeft(ledWidth));
    ledRow.removeFromLeft(4);
    soloButton.setBounds(ledRow.removeFromLeft(ledWidth));
    ledRow.removeFromLeft(4);
    phaseButton.setBounds(ledRow);
    bounds.removeFromTop(36);

    const auto placeRow = [&bounds](ui::Knob& left, ui::Knob& right)
    {
        auto row = bounds.removeFromTop(left.preferredHeight());
        left.setBounds(row.removeFromLeft(row.getWidth() / 2).withSizeKeepingCentre(80, left.preferredHeight()));
        right.setBounds(row.withSizeKeepingCentre(80, right.preferredHeight()));
    };
    placeRow(volumeKnob, delayKnob);
    bounds.removeFromTop(34);
    placeRow(lowCutKnob, highCutKnob);
}

void SlotComponent::paint(juce::Graphics& g)
{
    const bool soloed = audioProcessor.getSoloedSlot() == slotIndex;
    const auto panel = getLocalBounds().toFloat();
    g.setColour(brand::surface);
    g.fillRoundedRectangle(panel, brand::radiusM);
    g.setColour(soloed ? brand::accent : brand::line);
    g.drawRoundedRectangle(panel.reduced(0.5f), brand::radiusM, 1.0f);
    g.setColour(brand::line);
    g.fillRect(LayoutConstants::SLOT_PADDING, dividerY, getWidth() - 2 * LayoutConstants::SLOT_PADDING, 1);
    ui::drawSectionCaption(g, utf8("СЛОТ ") + juce::String(slotIndex + 1), captionArea);
}

void SlotComponent::updateBypassLook()
{
    const float alpha = bypassButton.getToggleState() && audioProcessor.getSoloedSlot() != slotIndex ? 0.45f : 1.0f;
    for (auto* knob : { &volumeKnob, &delayKnob, &lowCutKnob, &highCutKnob })
        knob->setAlpha(alpha);
}

void SlotComponent::updateFileLabel()
{
    const auto file = audioProcessor.getSlot(slotIndex).impulseFile;
    const bool hasFile = file != juce::File();
    loadButton.setButtonText(hasFile ? file.getFileNameWithoutExtension() : utf8("Выбрать IR…"));
    loadButton.setTooltip(hasFile ? file.getFullPathName() : utf8("Загрузить импульс в этот слот"));
    clearButton.setEnabled(hasFile);
    irDropdown.setTextWhenNothingSelected(folderFiles.isEmpty() ? utf8("Папка не выбрана") : utf8("Файл из папки…"));
    irDropdown.setSelectedId(folderFiles.indexOf(file) + 1, juce::dontSendNotification);
}

void SlotComponent::loadImpulse()
{
    fileChooser = std::make_unique<juce::FileChooser>(
        utf8("Выберите файл импульса"), audioProcessor.getLastBrowsedDirectory(), "*.wav;*.aif;*.aiff;*.flac;*.mp3");
    const SafePointer<SlotComponent> component(this);
    fileChooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [component](const juce::FileChooser& chooser)
        {
            if (component == nullptr)
                return;
            const auto file = chooser.getResult();
            component->fileChooser.reset();
            if (file.existsAsFile())
            {
                component->audioProcessor.setLastBrowsedDirectory(file.getParentDirectory());
                if (component->audioProcessor.loadImpulse(component->slotIndex, file))
                    component->updateFileLabel();
            }
        });
}

void SlotComponent::clearImpulse()
{
    audioProcessor.clearImpulse(slotIndex);
    updateFileLabel();
}

void SlotComponent::updateControls()
{
    auto files = audioProcessor.getIRFilesInGlobalFolder();
    if (files != folderFiles)
    {
        folderFiles = std::move(files);
        irDropdown.clear(juce::dontSendNotification);
        for (int i = 0; i < folderFiles.size(); ++i)
            irDropdown.addItem(folderFiles[i].getFileName(), i + 1);
    }
    irDropdown.setEnabled(!folderFiles.isEmpty());
    prevIRButton.setEnabled(folderFiles.size() > 1);
    nextIRButton.setEnabled(folderFiles.size() > 1);
    soloButton.setToggleState(audioProcessor.getSoloedSlot() == slotIndex, juce::dontSendNotification);
    updateBypassLook();
    updateFileLabel();
    repaint();
}

void SlotComponent::setAutomaticPhase(bool enabled)
{
    if (phaseButton.isEnabled() != enabled)
        return;

    phaseButton.setEnabled(!enabled);
    phaseButton.setButtonText(enabled ? utf8("Авто") : utf8("Фаза"));
    phaseButton.setTooltip(enabled ? utf8("Фазой управляет автофаза") : utf8("Инвертировать фазу слота"));
}

void SlotComponent::stepIR(int delta)
{
    if (folderFiles.isEmpty())
        return;

    const int size = folderFiles.size();
    const int current = irDropdown.getSelectedId() - 1;
    const int next = current >= 0 ? (current + delta + size) % size : (delta > 0 ? 0 : size - 1);
    audioProcessor.loadImpulse(slotIndex, folderFiles[next]);
    updateFileLabel();
}

void SlotComponent::showRecentMenu()
{
    auto recents = audioProcessor.getRecentIRs(slotIndex);
    juce::PopupMenu menu;
    menu.addSectionHeader(utf8("Недавние, слот ") + juce::String(slotIndex + 1));
    if (recents.isEmpty())
        menu.addItem(utf8("Пока пусто"), false, false, nullptr);
    for (int i = 0; i < recents.size(); ++i)
        menu.addItem(i + 1, recents[i].getFileName());
    menu.setLookAndFeel(&getLookAndFeel());

    const SafePointer<SlotComponent> component(this);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(recentButton),
        [component, recents = std::move(recents)](int result)
        {
            if (component == nullptr || result <= 0 || result > recents.size())
                return;
            const auto& file = recents[result - 1];
            if (component->audioProcessor.loadImpulse(component->slotIndex, file))
                component->updateFileLabel();
            else
                juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::WarningIcon, utf8("Недавние"),
                    utf8("Не удалось загрузить:\n") + file.getFullPathName(), {}, component.getComponent());
        });
}
