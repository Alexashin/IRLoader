#pragma once

// Окно установки по шагам: приветствие → параметры → проверка → установка. Разметка повторяет Samplit Installer
// (samplit/tools/installer/Wizard.h). Файлы ставит и удаляет движок Inno Setup, вшитый в этот exe
#include "components/CustomLookAndFeel.h"

#include <BinaryData.h>
#include <PayloadData.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace setup
{
    namespace brand = ui::brand;
    namespace fonts = ui::fonts;
    using ui::utf8;

    enum class Step { Welcome, Options, Review, Install };

    inline juce::File localAppData()
    {
        return juce::File (juce::SystemStats::getEnvironmentVariable ("LOCALAPPDATA", {}));
    }
    inline juce::File programExe()  { return localAppData().getChildFile ("Programs\\IRLoader 2\\GuitarImpulseLoader 2.exe"); }
    inline juce::File pluginFolder() { return localAppData().getChildFile ("Programs\\Common\\VST3\\GuitarImpulseLoader 2.vst3"); }
    inline juce::File pluginBinary() { return pluginFolder().getChildFile ("Contents\\x86_64-win\\GuitarImpulseLoader 2.vst3"); }

    // Загруженный exe или модуль плагина нельзя открыть на запись
    inline bool inUse (const juce::File& file)
    {
        return file.existsAsFile() && juce::FileOutputStream (file).failedToOpen();
    }

    class Wizard : public juce::Component, private juce::Timer
    {
    public:
        Wizard()
        {
            juce::LookAndFeel::setDefaultLookAndFeel (&look);
            setLookAndFeel (&look);
            logo = juce::Drawable::createFromImageData (BinaryData::mark_svg, (size_t) BinaryData::mark_svgSize);

            for (auto* l : { &note, &status })
            {
                l->setColour (juce::Label::textColourId, brand::textMuted);
                l->setFont (fonts::text (15.0f));
                l->setJustificationType (juce::Justification::topLeft);
                l->setMinimumHorizontalScale (1.0f);
                l->setBorderSize ({});
                addChildComponent (*l);
            }
            note.setColour (juce::Label::textColourId, brand::text);

            desktop.setButtonText (utf8 ("Ярлык IRLoader 2 на рабочем столе"));
            startMenu.setButtonText (utf8 ("Папка IRLoader 2 в меню «Пуск»"));
            for (auto* t : { &desktop, &startMenu })
            {
                t->setColour (juce::ToggleButton::textColourId, brand::text);
                t->setColour (juce::ToggleButton::tickColourId, brand::accent);
                t->setColour (juce::ToggleButton::tickDisabledColourId, brand::lineStrong);
                t->setToggleState (true, juce::dontSendNotification);
                addChildComponent (*t);
            }

            back.setButtonText (utf8 ("Назад"));
            back.onClick = [this] { backward(); };
            next.onClick = [this] { forward(); };
            extra.setButtonText (utf8 ("Открыть IRLoader 2"));
            extra.onClick = [] { programExe().startAsProcess(); juce::JUCEApplicationBase::quit(); };
            for (auto* b : { &back, &next, &extra })
                addChildComponent (*b);

            bar.setColour (juce::ProgressBar::foregroundColourId, brand::accent);
            bar.setColour (juce::ProgressBar::backgroundColourId, brand::surface);
            bar.setPercentageDisplay (false);
            addChildComponent (bar);

            setSize (720, 520);
            goTo (Step::Welcome);
        }

        ~Wizard() override
        {
            setLookAndFeel (nullptr);
            juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
        }

        bool isInstalling() const { return step == Step::Install && ! finished; }

        // Для снимков: показать шаг без установки
        void demo (Step s, bool isFinished = false, bool good = false, const juce::String& message = {})
        {
            finished = isFinished;
            succeeded = good;
            goTo (s);
            if (message.isNotEmpty())
                showStatus (message, ! good, good);
        }

        void paint (juce::Graphics& g) override
        {
            g.fillAll (brand::bg);
            if (logo != nullptr)
                logo->drawWithin (g, { 24.0f, 14.0f, 28.0f, 28.0f }, juce::RectanglePlacement::centred, 1.0f);
            g.setColour (brand::text);
            g.setFont (fonts::strong (22.0f));
            g.drawText ("IRLoader 2", 62, 14, 200, 28, juce::Justification::centredLeft);

            // Полоса шагов: номер и название, пройденные светлее, текущий с чертой акцента
            static const char* names[] = { "Параметры", "Проверка", "Установка" };
            auto strip = juce::Rectangle<int> (24, 52, getWidth() - 48, 28);
            const int width = strip.getWidth() / 3;
            for (int i = 0; i < 3; ++i)
            {
                auto cell = strip.removeFromLeft (width).withTrimmedRight (8);
                const int current = (int) step - 1;
                g.setColour (i == current ? brand::accent : brand::line);
                g.fillRect (cell.removeFromBottom (i == current ? 2 : 1));
                g.setColour (i == current ? brand::text : (i < current ? brand::textMuted : brand::textFaint));
                g.setFont (fonts::mono (12.0f));
                g.drawText (juce::String (i + 1), cell.removeFromLeft (18), juce::Justification::centredLeft);
                g.setFont (fonts::strong (13.0f));
                g.drawText (utf8 (names[i]), cell, juce::Justification::centredLeft);
            }

            g.setColour (brand::text);
            g.setFont (fonts::strong (20.0f));
            g.drawText (heading(), 24, 96, getWidth() - 48, 28, juce::Justification::centredLeft);

            g.setColour (brand::line);
            g.fillRect (0, getHeight() - 61, getWidth(), 1);
        }

        void resized() override
        {
            auto footer = getLocalBounds().removeFromBottom (60).reduced (24, 13);
            back.setBounds (footer.removeFromLeft (110));
            next.setBounds (footer.removeFromRight (160));
            footer.removeFromRight (8);
            extra.setBounds (footer.removeFromRight (180));

            auto r = getLocalBounds().withTrimmedTop (136).withTrimmedBottom (72).reduced (24, 0);
            switch (step)
            {
                case Step::Welcome: note.setBounds (r); break;
                case Step::Options:
                    desktop.setBounds (r.removeFromTop (28));
                    r.removeFromTop (6);
                    startMenu.setBounds (r.removeFromTop (28));
                    r.removeFromTop (20);
                    note.setBounds (r);
                    break;
                case Step::Review:
                    status.setBounds (r.removeFromBottom (44));
                    note.setBounds (r);
                    break;
                case Step::Install:
                    if (bar.isVisible())
                    {
                        bar.setBounds (r.removeFromTop (14));
                        r.removeFromTop (14);
                    }
                    status.setBounds (r);
                    break;
            }
        }

    private:
        juce::String heading() const
        {
            switch (step)
            {
                case Step::Welcome: return utf8 ("Установка IRLoader 2, версия ") + IRLOADER_VERSION;
                case Step::Options: return utf8 ("Параметры установки");
                case Step::Review:  return utf8 ("Проверьте перед установкой");
                case Step::Install: break;
            }
            return utf8 (! finished ? "Идёт установка" : (succeeded ? "Готово" : "Установка не закончена"));
        }

        void goTo (Step s)
        {
            step = s;
            status.setText ({}, juce::dontSendNotification);
            if (s == Step::Welcome)
                note.setText (utf8 ("Будут установлены плагин VST3 и отдельное приложение для гитарных импульсов.\n\n"
                                    "Права администратора не нужны. Старый «IRLoader», если он есть, останется как был.\n\n"
                                    "Перед установкой закройте DAW и IRLoader 2."),
                              juce::dontSendNotification);
            if (s == Step::Options)
                note.setText (utf8 ("Программа: ") + programExe().getParentDirectory().getFullPathName()
                                  + utf8 ("\nПлагин VST3: ") + pluginFolder().getParentDirectory().getFullPathName(),
                              juce::dontSendNotification);
            if (s == Step::Review)
                note.setText (utf8 ("Плагин VST3 «IRLoader 2» и отдельное приложение.\n\n"
                                    "Ярлык на рабочем столе: ") + utf8 (desktop.getToggleState() ? "да" : "нет")
                                  + utf8 ("\nПапка в меню «Пуск»: ") + utf8 (startMenu.getToggleState() ? "да" : "нет")
                                  + utf8 ("\n\nУдалить можно через «Параметры» → «Приложения»."),
                              juce::dontSendNotification);

            const bool install = s == Step::Install;
            note.setVisible (! install);
            status.setVisible (install || s == Step::Review);
            desktop.setVisible (s == Step::Options);
            startMenu.setVisible (s == Step::Options);
            bar.setVisible (install && ! finished);
            back.setVisible (s == Step::Options || s == Step::Review || (install && finished && ! succeeded));
            next.setVisible (! install || finished);
            next.setButtonText (utf8 (s == Step::Welcome ? "Начать" : s == Step::Options ? "Далее"
                                      : s == Step::Review ? "Установить" : succeeded ? "Закрыть" : "Повторить"));
            const bool offerOpen = install && finished && succeeded;
            extra.setVisible (offerOpen);
            next.setColour (juce::TextButton::buttonColourId, brand::accent);
            next.setColour (juce::TextButton::textColourOffId, brand::onAccent);
            resized();
            repaint();
        }

        void forward()
        {
            switch (step)
            {
                case Step::Welcome: goTo (Step::Options); break;
                case Step::Options: goTo (Step::Review); break;
                case Step::Review:  install(); break;
                case Step::Install:
                    if (succeeded)
                        juce::JUCEApplicationBase::quit();
                    else
                        install();
                    break;
            }
        }

        void backward()
        {
            if (step == Step::Options)
                goTo (Step::Welcome);
            else if (step == Step::Review)
                goTo (Step::Options);
            else
                goTo (Step::Review);
        }

        void install()
        {
            // Движок в тихом режиме не должен сам закрывать DAW, поэтому занятость проверяется здесь
            if (inUse (programExe()) || inUse (pluginBinary()))
            {
                const auto busy = utf8 ("IRLoader 2 сейчас открыт. Закройте DAW и IRLoader 2 и нажмите ещё раз.");
                if (step != Step::Review)
                    goTo (Step::Review);
                showStatus (busy, true);
                return;
            }

            finished = succeeded = false;
            goTo (Step::Install);
            showStatus (utf8 ("Копирую файлы…"), false);

            const auto temp = juce::File::getSpecialLocation (juce::File::tempDirectory);
            workDir = temp.getNonexistentChildFile ("IRLoaderSetup", {});
            logFile = temp.getChildFile ("IRLoader2-install.log");
            const auto engine = workDir.getChildFile ("IRLoader-2-Engine.exe");
            logFile.deleteFile();
            // Размер берётся из самих данных: константа в PayloadData.h вшивается в код при компиляции окна
            int size = 0;
            const auto* data = PayloadData::getNamedResource ("IRLoader2Engine_exe", size);

            if (data == nullptr || ! workDir.createDirectory() || ! engine.replaceWithData (data, (size_t) size))
                return finish (utf8 ("не удалось записать во временную папку ") + temp.getFullPathName());

            const juce::StringArray command {
                engine.getFullPathName(), "/VERYSILENT", "/SUPPRESSMSGBOXES", "/NORESTART", "/NOCLOSEAPPLICATIONS",
                juce::String ("/MERGETASKS=") + (desktop.getToggleState() ? "desktop" : "!desktop")
                    + (startMenu.getToggleState() ? ",startmenu" : ",!startmenu"),
                "/LOG=" + logFile.getFullPathName()
            };
            if (! process.start (command, 0))
                return finish (utf8 ("Windows не дала запустить установку (возможно, мешает антивирус)"));
            startTimer (200);
        }

        void timerCallback() override
        {
            if (process.isRunning())
                return;
            stopTimer();
            const auto code = process.getExitCode();
            finish (code == 0 ? juce::String() : utf8 ("код ошибки ") + juce::String ((juce::int64) code));
        }

        // Пустая причина: установка прошла
        void finish (const juce::String& problem)
        {
            const bool ok = problem.isEmpty();
            workDir.deleteRecursively();
            finished = true;
            succeeded = ok;
            goTo (Step::Install);
            if (ok)
                showStatus (utf8 ("IRLoader 2 установлен.\n\nПерезапустите DAW и найдите «IRLoader 2» (производитель studio600) "
                                  "в списке плагинов. Если его нет, пересканируйте плагины."), false, true);
            else
                showStatus (utf8 ("Файлы установить не удалось: ") + problem + utf8 (".\n\nЗакройте DAW и повторите.")
                                + (logFile.existsAsFile() ? utf8 ("\nЖурнал установки: ") + logFile.getFullPathName() : juce::String()), true);
        }

        void showStatus (const juce::String& text, bool error, bool good = false)
        {
            status.setColour (juce::Label::textColourId, error ? brand::err : (good ? brand::ok : brand::textMuted));
            status.setText (text, juce::dontSendNotification);
        }

        ui::CustomLookAndFeel look;
        std::unique_ptr<juce::Drawable> logo;
        Step step = Step::Welcome;
        bool finished = false, succeeded = false;
        juce::Label note, status;
        juce::ToggleButton desktop, startMenu;
        juce::TextButton back, next, extra;
        double progress = -1.0;   // отрицательное: бегущая полоса
        juce::ProgressBar bar { progress };
        juce::ChildProcess process;
        juce::File workDir, logFile;
    };
}
