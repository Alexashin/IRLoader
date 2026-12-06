#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "LayoutConstants.h"
class MissingFilesWindow : public juce::Component,
                           public juce::Button::Listener
{
public:
    MissingFilesWindow(const juce::StringArray& missingFiles,
                       const juce::StringArray& slotNames = {},
                       const juce::Array<int>& slotIndices = {});
    ~MissingFilesWindow() override;
    void paint(juce::Graphics& g) override;
    void resized() override;
    void buttonClicked(juce::Button* button) override;
    std::function<void(int, const juce::File&)> onLocateNext;
    std::function<void()> onSkipAll;
private:
    juce::Label titleLabel;
    juce::Label descriptionLabel;
    juce::Label currentFileLabel;
    juce::TextEditor filePathEditor;
    juce::TextEditor fileListEditor;
    juce::TextButton locateNextButton;
    juce::TextButton skipAllButton;
    juce::Label progressLabel;
    struct MissingFileInfo
    {
        juce::File originalFile;
        int slotIndex{};
        juce::String slotName;
        bool isResolved{ false };
        MissingFileInfo() = default;
        MissingFileInfo(const juce::File& f, int idx, const juce::String& name)
            : originalFile(f), slotIndex(idx), slotName(name) {}
    };
    juce::Array<MissingFileInfo> missingFiles;
    int currentFileIndex = 0;
    std::unique_ptr<juce::FileChooser> fileChooser;
    void setupComponents();
    void updateCurrentFileDisplay();
    void updateProgress();
    void showFileChooserForCurrentFile();
    void moveToNextFile();
    bool areAllFilesProcessed() const;
    void updateFileListDisplay();
    static juce::String formatFilePath(const juce::File& file);
};
