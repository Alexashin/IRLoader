#include "MainControlsComponent.h"
#include <BinaryData.h>

namespace
{
using ui::utf8;
namespace brand = ui::brand;
namespace fonts = ui::fonts;
}

MainControlsComponent::MainControlsComponent(GuitarImpulseLoaderAudioProcessor& processor)
    : audioProcessor(processor)
    , mark(juce::Drawable::createFromImageData(BinaryData::mark_svg, BinaryData::mark_svgSize))
    , gainKnob(utf8("Общий уровень"))
    , autoPhaseButton(utf8("Автофаза"))
    , phaseDirection({ utf8("Прямая"), utf8("Инверсия") })
    , lengthSelector({ utf8("100 мс"), utf8("200 мс"), utf8("400 мс") })
{
    setupControls();
    auto& state = audioProcessor.getParameters();
    gainAttachment.emplace(state, "gain", gainKnob.getSlider());
    gainKnob.refresh();
    phaseDirectionAttachment.emplace(*state.getParameter("autoPhasePositive"),
        [this](float positive) { phaseDirection.setSelected(positive >= 0.5f ? 0 : 1); });
    phaseDirection.onChange = [this](int index)
    {
        phaseDirectionAttachment->setValueAsCompleteGesture(index == 0 ? 1.0f : 0.0f);
    };
    autoPhaseButton.onStateChange = [this] { phaseDirection.setEnabled(autoPhaseButton.getToggleState()); };
    autoPhaseAttachment.emplace(state, "autoPhase", autoPhaseButton);
    phaseDirectionAttachment->sendInitialUpdate();
    phaseDirection.setEnabled(autoPhaseButton.getToggleState());
    refreshFolder();
}

void MainControlsComponent::setupControls()
{
    gainKnob.format = [](double v) { return juce::String(v, 1).replaceCharacter('.', ',') + utf8(" дБ"); };
    gainKnob.parse = [](const juce::String& t) { return t.replaceCharacter(',', '.').getDoubleValue(); };
    addAndMakeVisible(gainKnob);
    autoPhaseButton.setTooltip(utf8("Подбирать полярность слотов по импульсам"));
    addAndMakeVisible(autoPhaseButton);
    phaseDirection.setTooltip(utf8("Общая полярность при автофазе"));
    addAndMakeVisible(phaseDirection);
    lengthSelector.setTooltip(utf8("Какая часть импульса используется. Чем длиннее, тем выше нагрузка на процессор"));
    lengthSelector.onChange = [this](int index)
    {
        audioProcessor.setImpulseLengthMs(
            GuitarImpulseLoaderAudioProcessor::IMPULSE_LENGTHS_MS[static_cast<size_t>(index)]);
    };
    addAndMakeVisible(lengthSelector);

    irFolderEditor.setTextToShowWhenEmpty(utf8("Вставьте путь или нажмите «Обзор»"), brand::textFaint);
    irFolderEditor.setFont(fonts::text(13.0f));
    irFolderEditor.setIndents(8, 0);
    irFolderEditor.setJustification(juce::Justification::centredLeft);
    irFolderBrowseButton.setButtonText(utf8("Обзор…"));
    loadPresetButton.setButtonText(utf8("Загрузить пресет"));
    savePresetButton.setButtonText(utf8("Сохранить пресет"));
    exportButton.setButtonText(utf8("Экспорт IR"));
    // Одна главная кнопка на экран
    exportButton.setColour(juce::TextButton::buttonColourId, brand::accent);
    exportButton.setColour(juce::TextButton::textColourOffId, brand::onAccent);

    irFolderEditor.onReturnKey = [this] { applyFolderText(); };
    irFolderEditor.onFocusLost = [this] { applyFolderText(); };
    addAndMakeVisible(irFolderEditor);
    const SafePointer<MainControlsComponent> component(this);
    irFolderBrowseButton.onClick = [this, component]
        {
            irFolderChooser = std::make_unique<juce::FileChooser>(
                utf8("Выберите папку с импульсами"),
                audioProcessor.getLastBrowsedDirectory(),
                "*", true);
            irFolderChooser->launchAsync(
                juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                [component](const juce::FileChooser& chooser)
                {
                    if (component == nullptr)
                        return;
                    const auto directory = chooser.getResult();
                    component->irFolderChooser.reset();
                    if (directory.isDirectory())
                    {
                        component->audioProcessor.setLastBrowsedDirectory(directory);
                        component->audioProcessor.setGlobalIRFolder(directory);
                        component->refreshFolder();
                    }
                });
        };
    addAndMakeVisible(irFolderBrowseButton);
    exportButton.setTooltip(utf8("Сохранить сумму всех слотов одним WAV-файлом"));
    exportButton.onClick = [this] { audioProcessor.exportSummedImpulse(this); };
    addAndMakeVisible(exportButton);
    savePresetButton.onClick = [this, component]
        {
            presetChooser = std::make_unique<juce::FileChooser>(
                utf8("Сохранить пресет"),
                GuitarImpulseLoaderAudioProcessor::getDefaultPresetsFolder(),
                "*.xml");
            presetChooser->launchAsync(
                juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                    | juce::FileBrowserComponent::warnAboutOverwriting,
                [component](const juce::FileChooser& chooser)
                {
                    if (component == nullptr)
                        return;
                    const auto result = chooser.getResult();
                    component->presetChooser.reset();
                    if (result == juce::File())
                        return;
                    const auto file = result.withFileExtension("xml");
                    if (!component->audioProcessor.savePreset(file))
                        juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::WarningIcon,
                            utf8("Сохранить пресет"), utf8("Не удалось сохранить пресет:\n") + file.getFullPathName(),
                            {}, component.getComponent());
                });
        };
    addAndMakeVisible(savePresetButton);
    loadPresetButton.onClick = [this, component]
        {
            presetChooser = std::make_unique<juce::FileChooser>(
                utf8("Загрузить пресет"),
                GuitarImpulseLoaderAudioProcessor::getDefaultPresetsFolder(),
                "*.xml");
            presetChooser->launchAsync(
                juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                [component](const juce::FileChooser& chooser)
                {
                    if (component == nullptr)
                        return;
                    const auto file = chooser.getResult();
                    component->presetChooser.reset();
                    if (file != juce::File() && !component->audioProcessor.loadPreset(file))
                        juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::WarningIcon,
                            utf8("Загрузить пресет"), utf8("Не удалось загрузить пресет:\n") + file.getFullPathName()
                            + utf8("\n\nПроверьте, что это пресет IRLoader."), {}, component.getComponent());
                });
        };
    addAndMakeVisible(loadPresetButton);
}

void MainControlsComponent::paint(juce::Graphics& g)
{
    auto header = getLocalBounds().removeFromTop(LayoutConstants::HEADER_HEIGHT);
    g.setColour(brand::surface);
    g.fillRect(header);
    g.setColour(brand::line);
    g.fillRect(header.removeFromBottom(1));

    header.removeFromLeft(LayoutConstants::MARGIN);
    if (mark != nullptr)
        mark->drawWithin(g, header.removeFromLeft(30).toFloat(), juce::RectanglePlacement::centred, 1.0f);
    header.removeFromLeft(10);
    g.setColour(brand::text);
    g.setFont(fonts::strong(19.0f));
    g.drawText("IR Loader", header.removeFromLeft(160), juce::Justification::centredLeft, false);
    ui::drawSectionCaption(g, utf8("ДЛИНА IR"),
        { lengthSelector.getX() - 80, lengthSelector.getY(), 72, lengthSelector.getHeight() });

    const int top = LayoutConstants::HEADER_HEIGHT + 10;
    ui::drawSectionCaption(g, utf8("ПАПКА IR"), { LayoutConstants::MARGIN, top, 560, 20 });
    ui::drawSectionCaption(g, utf8("ФАЗА"), { 600, top, 272, 20 });
}

void MainControlsComponent::resized()
{
    juce::Rectangle<int> header(0, (LayoutConstants::HEADER_HEIGHT - 32) / 2, getWidth() - LayoutConstants::MARGIN, 32);
    exportButton.setBounds(header.removeFromRight(112));
    header.removeFromRight(LayoutConstants::GAP);
    savePresetButton.setBounds(header.removeFromRight(148));
    header.removeFromRight(LayoutConstants::GAP);
    loadPresetButton.setBounds(header.removeFromRight(148));

    lengthSelector.setBounds(loadPresetButton.getX() - 24 - 204, loadPresetButton.getY(), 204, 32);

    const int row = LayoutConstants::HEADER_HEIGHT + 40;
    irFolderEditor.setBounds(LayoutConstants::MARGIN, row, 472, 32);
    irFolderBrowseButton.setBounds(irFolderEditor.getRight() + LayoutConstants::GAP, row, 80, 32);
    autoPhaseButton.setBounds(600, row, 96, 32);
    phaseDirection.setBounds(704, row, 168, 32);
    gainKnob.setBounds(getWidth() - LayoutConstants::MARGIN - 96, LayoutConstants::HEADER_HEIGHT + 10,
        96, gainKnob.preferredHeight());
}

void MainControlsComponent::refreshFolder()
{
    const auto& lengths = GuitarImpulseLoaderAudioProcessor::IMPULSE_LENGTHS_MS;
    const auto current = std::find(lengths.begin(), lengths.end(), audioProcessor.getImpulseLengthMs());
    lengthSelector.setSelected(static_cast<int>(std::distance(lengths.begin(), current)));
    const auto folder = audioProcessor.getGlobalIRFolder();
    if (folder != displayedFolder)
    {
        displayedFolder = folder;
        irFolderEditor.setText(folder.getFullPathName(), juce::dontSendNotification);
    }
}

void MainControlsComponent::applyFolderText()
{
    const auto path = irFolderEditor.getText().trim();
    if (!juce::File::isAbsolutePath(path))
        return;

    const juce::File folder(path);
    if (folder.isDirectory() && folder != displayedFolder)
    {
        audioProcessor.setGlobalIRFolder(folder);
        refreshFolder();
    }
}
