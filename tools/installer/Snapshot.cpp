// IRLoaderSetupSnapshot <папка>: PNG каждого шага установщика без установки
#include "Wizard.h"

int main (int argc, char** argv)
{
    if (argc < 2)
        return 1;
    const juce::ScopedJuceInitialiser_GUI gui;
    const auto dir = juce::File::getCurrentWorkingDirectory().getChildFile (juce::String::fromUTF8 (argv[1]));
    dir.createDirectory();

    setup::Wizard wizard;
    int number = 0;
    auto shot = [&] (const char* name)
    {
        juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
        const auto image = wizard.createComponentSnapshot (wizard.getLocalBounds(), true, 1.25f);
        const auto file = dir.getChildFile (juce::String (++number) + "-" + name + ".png");
        file.deleteFile();
        juce::FileOutputStream out (file);
        juce::PNGImageFormat().writeImageToStream (image, out);
    };

    using setup::Step;
    using ui::utf8;
    wizard.demo (Step::Welcome);
    shot ("welcome");
    wizard.demo (Step::Options);
    shot ("options");
    wizard.demo (Step::Review);
    shot ("review");
    wizard.demo (Step::Install);
    shot ("install");
    wizard.demo (Step::Install, true, true, utf8 ("IRLoader 2 установлен."));
    shot ("done");
    wizard.demo (Step::Install, true, false, utf8 ("Файлы установить не удалось."));
    shot ("failed");
    return 0;
}
