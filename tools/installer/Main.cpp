// Установщик IRLoader 2: приложение и окно. Само окно по шагам в Wizard.h
#include "Wizard.h"

namespace
{
    class MainWindow : public juce::DocumentWindow
    {
    public:
        MainWindow() : DocumentWindow ("IRLoader 2 Setup", ui::brand::bg, DocumentWindow::closeButton | DocumentWindow::minimiseButton)
        {
            setUsingNativeTitleBar (true);
            setContentOwned (new setup::Wizard(), true);
            setResizable (false, false);
            centreWithSize (getWidth(), getHeight());
            setVisible (true);
        }
        // Посреди копирования окно не закрывается: установка идёт секунды
        void closeButtonPressed() override
        {
            if (auto* wizard = dynamic_cast<setup::Wizard*> (getContentComponent()))
                if (! wizard->isInstalling())
                    juce::JUCEApplicationBase::quit();
        }
    };

    class SetupApp : public juce::JUCEApplication
    {
    public:
        const juce::String getApplicationName() override { return "IRLoader 2 Setup"; }
        const juce::String getApplicationVersion() override { return IRLOADER_VERSION; }
        bool moreThanOneInstanceAllowed() override { return false; }
        void anotherInstanceStarted (const juce::String&) override { if (window != nullptr) window->toFront (true); }
        void initialise (const juce::String&) override { window = std::make_unique<MainWindow>(); }
        void shutdown() override { window.reset(); }
    private:
        std::unique_ptr<MainWindow> window;
    };
}

START_JUCE_APPLICATION (SetupApp)
