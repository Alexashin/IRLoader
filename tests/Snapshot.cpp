#include "PluginEditor.h"
#include "PluginProcessor.h"
#include "components/MissingFilesWindow.h"

// Рендерит окно плагина и диалог пропавших файлов в PNG (в память, без окна на экране).
namespace
{
void save(juce::Component& component, const juce::File& file)
{
    const auto image = component.createComponentSnapshot(component.getLocalBounds(), true, 1.25f);
    file.deleteFile();
    juce::FileOutputStream stream(file);
    juce::PNGImageFormat().writeImageToStream(image, stream);
}

juce::File makeImpulse(const juce::File& folder, const juce::String& name)
{
    const auto file = folder.getChildFile(name);
    juce::AudioBuffer<float> buffer(1, 512);
    buffer.clear();
    buffer.setSample(0, 0, 0.5f);
    juce::WavAudioFormat format;
    std::unique_ptr<juce::OutputStream> stream = file.createOutputStream();
    if (auto writer = format.createWriterFor(stream, juce::AudioFormatWriterOptions()
            .withSampleRate(48000.0).withNumChannels(1).withBitsPerSample(24)))
        writer->writeFromAudioSampleBuffer(buffer, 0, buffer.getNumSamples());
    return file;
}
}

int main(int argc, char** argv)
{
    if (argc < 2)
        return 1;
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::File output(juce::String::fromUTF8(argv[1]));
    output.createDirectory();
    const auto folder = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("IRLoaderSnapshot");
    folder.createDirectory();

    GuitarImpulseLoaderAudioProcessor processor;
    {
        std::unique_ptr<juce::AudioProcessorEditor> editor(processor.createEditorAndMakeActive());
        save(*editor, output.getChildFile("01-empty.png"));
        processor.editorBeingDeleted(editor.get());
    }

    const auto first = makeImpulse(folder, "Marshall 1960A SM57 cap edge.wav");
    const auto second = makeImpulse(folder, "Mesa 4x12 R121.wav");
    const auto third = makeImpulse(folder, "Room.wav");
    processor.setGlobalIRFolder(folder);
    processor.loadImpulse(0, first);
    processor.loadImpulse(1, second);
    processor.loadImpulse(2, third);
    const auto set = [&processor](const juce::String& id, float value)
    {
        if (auto* parameter = processor.getParameters().getParameter(id))
            parameter->setValueNotifyingHost(parameter->convertTo0to1(value));
    };
    set("autoPhase", 0.0f);
    set(GuitarImpulseLoaderAudioProcessor::slotParameterID(0, "volume"), -3.5f);
    set(GuitarImpulseLoaderAudioProcessor::slotParameterID(0, "lowcut"), 90.0f);
    set(GuitarImpulseLoaderAudioProcessor::slotParameterID(0, "highcut"), 8500.0f);
    set(GuitarImpulseLoaderAudioProcessor::slotParameterID(1, "delay"), 0.45f);
    set(GuitarImpulseLoaderAudioProcessor::slotParameterID(1, "phase"), 1.0f);
    set(GuitarImpulseLoaderAudioProcessor::slotParameterID(2, "bypass"), 1.0f);
    processor.soloSlot(0);
    {
        std::unique_ptr<juce::AudioProcessorEditor> editor(processor.createEditorAndMakeActive());
        save(*editor, output.getChildFile("02-loaded.png"));
        processor.editorBeingDeleted(editor.get());
    }

    ui::CustomLookAndFeel lookAndFeel;
    juce::LookAndFeel::setDefaultLookAndFeel(&lookAndFeel);
    {
        GuitarImpulseLoaderAudioProcessor::MissingFiles missing;
        missing[0] = folder.getChildFile("Lost cabinet.wav");
        missing[2] = folder.getChildFile("Old room.wav");
        MissingFilesWindow window(missing);
        save(window, output.getChildFile("03-missing.png"));
    }
    juce::LookAndFeel::setDefaultLookAndFeel(nullptr);
    folder.deleteRecursively();
    return 0;
}
