#include "MissingFilesWindow.h"
#include "../ui/Brand.h"
#include "../ui/Fonts.h"

namespace
{
using ui::utf8;
namespace brand = ui::brand;
namespace fonts = ui::fonts;
}

MissingFilesWindow::MissingFilesWindow(const GuitarImpulseLoaderAudioProcessor::MissingFiles& paths)
{
    setSize(600, 500);
    setOpaque(true);
    for (size_t i = 0; i < paths.size(); ++i)
        if (paths[i] != juce::File())
            missingFiles.add({ paths[i], static_cast<int>(i), utf8("слот ") + juce::String(i + 1) });
    setupComponents();
    updateCurrentFileDisplay();
    updateFileListDisplay();
}
MissingFilesWindow::~MissingFilesWindow()
{
    locateNextButton.removeListener(this);
    skipAllButton.removeListener(this);
}
void MissingFilesWindow::setupComponents()
{
    titleLabel.setText(utf8("Не найдены файлы импульсов"), juce::dontSendNotification);
    titleLabel.setFont(fonts::strong(18.0f));
    addAndMakeVisible(titleLabel);
    descriptionLabel.setText(utf8("Укажите новое место файлов или пропустите их."), juce::dontSendNotification);
    descriptionLabel.setFont(fonts::text(13.0f));
    descriptionLabel.setColour(juce::Label::textColourId, brand::textMuted);
    addAndMakeVisible(descriptionLabel);
    currentFileLabel.setText(utf8("Сейчас ищем"), juce::dontSendNotification);
    currentFileLabel.setFont(fonts::strong(13.0f));
    addAndMakeVisible(currentFileLabel);
    filePathEditor.setReadOnly(true);
    filePathEditor.setMultiLine(false);
    filePathEditor.setFont(fonts::text(13.0f));
    addAndMakeVisible(filePathEditor);
    fileListEditor.setReadOnly(true);
    fileListEditor.setMultiLine(true);
    fileListEditor.setFont(fonts::text(12.0f));
    addAndMakeVisible(fileListEditor);
    locateNextButton.setButtonText(utf8("Найти файл…"));
    locateNextButton.setColour(juce::TextButton::buttonColourId, brand::accent);
    locateNextButton.setColour(juce::TextButton::textColourOffId, brand::onAccent);
    locateNextButton.addListener(this);
    addAndMakeVisible(locateNextButton);
    skipAllButton.setButtonText(utf8("Пропустить все"));
    skipAllButton.addListener(this);
    addAndMakeVisible(skipAllButton);
    progressLabel.setFont(fonts::text(12.0f));
    progressLabel.setColour(juce::Label::textColourId, brand::textMuted);
    addAndMakeVisible(progressLabel);
}
void MissingFilesWindow::paint(juce::Graphics& g)
{
    g.fillAll(brand::bg);
}
void MissingFilesWindow::resized()
{
    auto bounds = getLocalBounds().reduced(20);
    titleLabel.setBounds(bounds.removeFromTop(28));
    descriptionLabel.setBounds(bounds.removeFromTop(24));
    bounds.removeFromTop(16);
    currentFileLabel.setBounds(bounds.removeFromTop(22));
    filePathEditor.setBounds(bounds.removeFromTop(32));
    progressLabel.setBounds(bounds.removeFromTop(22));
    bounds.removeFromTop(8);
    auto buttonRow = bounds.removeFromBottom(32);
    locateNextButton.setBounds(buttonRow.removeFromRight(150));
    buttonRow.removeFromRight(8);
    skipAllButton.setBounds(buttonRow.removeFromRight(150));
    bounds.removeFromBottom(12);
    fileListEditor.setBounds(bounds);
}
void MissingFilesWindow::buttonClicked(juce::Button* button)
{
    if (button == &locateNextButton)
    {
        showFileChooserForCurrentFile();
    }
    else if (button == &skipAllButton)
    {
        if (onClose) onClose();
    }
}
void MissingFilesWindow::updateCurrentFileDisplay()
{
    if (currentFileIndex < missingFiles.size())
    {
        auto& fileInfo = missingFiles.getReference(currentFileIndex);
        filePathEditor.setText(formatFilePath(fileInfo.originalFile));
        updateProgress();
    }
    else
    {
        filePathEditor.setText(utf8("Все файлы обработаны"));
        locateNextButton.setEnabled(false);
    }
}
void MissingFilesWindow::updateProgress()
{
    int resolvedCount = 0;
    for (const auto& fileInfo : missingFiles)
        if (fileInfo.isResolved) ++resolvedCount;
    progressLabel.setText(utf8("Найдено ") + juce::String(resolvedCount) + utf8(" из ") + juce::String(missingFiles.size()), juce::dontSendNotification);
}
void MissingFilesWindow::showFileChooserForCurrentFile()
{
    if (currentFileIndex >= missingFiles.size())
        return;
    auto& fileInfo = missingFiles.getReference(currentFileIndex);
    fileChooser = std::make_unique<juce::FileChooser>(
        utf8("Файл для: ") + fileInfo.slotName + ", " + fileInfo.originalFile.getFileName(),
        fileInfo.originalFile.getParentDirectory(),
        "*.wav;*.aif;*.aiff;*.mp3;*.flac",
        true);
    const juce::Component::SafePointer<MissingFilesWindow> window(this);
    fileChooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [window, index = currentFileIndex](const juce::FileChooser& chooser)
        {
            if (window == nullptr)
                return;
            const auto result = chooser.getResult();
            auto& currentFile = window->missingFiles.getReference(index);
            window->fileChooser.reset();
            if (result == juce::File())
                return;

            if (window->onLocate && window->onLocate(currentFile.slotIndex, currentFile.originalFile, result))
            {
                currentFile.isResolved = true;
                window->updateFileListDisplay();
                window->moveToNextFile();
            }
            else
            {
                juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,
                    utf8("Поиск файла"), utf8("Не удалось загрузить:\n") + result.getFullPathName(),
                    {}, window.getComponent());
            }
        });
}

void MissingFilesWindow::moveToNextFile()
{
    ++currentFileIndex;
    if (currentFileIndex < missingFiles.size())
        updateCurrentFileDisplay();
    else if (onClose)
        onClose();
}

void MissingFilesWindow::updateFileListDisplay()
{
    juce::String listText;
    for (int i = 0; i < missingFiles.size(); ++i)
    {
        const auto& fileInfo = missingFiles[i];
        const auto status = fileInfo.isResolved ? utf8("найден") : utf8("не найден");
        auto slotInfo = " (" + fileInfo.slotName + ")";
        listText += fileInfo.originalFile.getFileName() + slotInfo + ": " + status + "\n";
        listText += "    " + fileInfo.originalFile.getFullPathName() + "\n\n";
    }
    fileListEditor.setText(listText);
}
juce::String MissingFilesWindow::formatFilePath(const juce::File& file)
{
    return file.getFullPathName();
}
