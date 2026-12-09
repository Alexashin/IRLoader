# IRLoader 2: Guitar Impulse Loader

Плагин (VST3 и Standalone) для загрузки импульсных откликов гитарных кабинетов. Четыре независимых слота, свёртка в реальном времени, сумма на выходе. Сделан на JUCE (C++).

**Готовые сборки и инструкция:** страница Releases. Установка и использование: `docs/INSTRUCTION.md`. Что изменилось и зачем: `docs/CHANGELOG.md`.

Версия 2 это отдельный плагин («IRLoader 2», свой идентификатор): ставится рядом со старым «IRLoader», не заменяя его.

Установщик собирается одной командой: `.\tools\make_setup.ps1` (сам делает Release-сборку; нужен Inno Setup 6.6 или новее), результат в `build/dist`.

## Возможности
- 4 слота IR (WAV, AIFF, FLAC, MP3), загрузка кнопкой, из глобальной папки (выпадающий список, кнопки `<` / `>`) или из списка последних файлов (10 на слот).
- На слот: громкость от −24 до +12 дБ, фильтры Low Cut (20–1000 Гц) и High Cut (1–20 кГц), задержка до 5 мс, инверсия фазы, Bypass, Solo, Clear.
- Общий gain по умолчанию −13 дБ. Если активных слотов нет, вход проходит с исходным уровнем. Auto Phase выравнивает полярность IR по пику в режиме NORMAL или INVERTED.
- Export IR: рендер суммы всех активных слотов (с фильтрами, задержкой, фазой и gain) в 32-битный WAV.
- Пресеты (XML): Save / Load Preset, папка по умолчанию `Документы/studio600/IRLoader 2/Presets`.
- Состояние сессии хранится в проекте DAW; при пропаже файла IR показывается окно поиска (Locate / Skip All).

## Структура
```
CMakeLists.txt                 сборка VST3, Standalone и тестов
Source/
  PluginProcessor.*            DSP, слоты, состояние, пресеты, экспорт
  PluginEditor.*               главное окно 1000x650
  SlotParams.h                 данные слота
  components/                  SlotComponent, MainControlsComponent,
                               MissingFilesWindow, CustomLookAndFeel, ...
docs/ARCHITECTURE.md           устройство подробнее
docs/INSTRUCTION.md            инструкция пользователя
docs/CHANGELOG.md              что изменилось, простыми словами
docs/CODE_REVIEW.md            технический разбор находок
```

## Сборка
На Windows запустите `powershell -NoProfile -ExecutionPolicy Bypass -File .\tools\build.ps1`. Нужны Visual Studio с поддержкой C++, CMake и Ninja. JUCE не входит в репозиторий: по умолчанию CMake ищет его в `../AudioPlugins_Workspace/libs/JUCE`, свой путь задайте параметром `-DIRLOADER_JUCE_DIR=<путь к JUCE>` (нужен JUCE 8 или новее).

Из корня репозитория запустите `ctest --test-dir build/Debug --output-on-failure`, чтобы проверить состояние, пресеты, экспорт и DSP.
