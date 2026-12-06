# IRLoader: Guitar Impulse Loader

Плагин (VST3 и Standalone) для загрузки импульсных откликов гитарных кабинетов. Четыре независимых слота, свёртка в реальном времени, сумма на выходе. Сделан на JUCE (C++).

## Возможности
- 4 слота IR (WAV, AIFF, FLAC, MP3), загрузка кнопкой, из глобальной папки (выпадающий список, кнопки `<` / `>`) или из списка последних файлов (10 на слот).
- На слот: громкость от −24 до +12 дБ, фильтры Low Cut (20–1000 Гц) и High Cut (1–20 кГц), задержка до 5 мс, инверсия фазы, Bypass, Solo, Clear.
- Общий gain по умолчанию −13 дБ. Если активных слотов нет, вход проходит с исходным уровнем. Auto Phase выравнивает полярность IR по пику в режиме NORMAL или INVERTED.
- Export IR: рендер суммы всех активных слотов (с фильтрами, задержкой, фазой и gain) в 32-битный WAV.
- Пресеты (XML): Save / Load Preset, папка по умолчанию `Документы/studio600/IRLoader/Presets`.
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
graphify-out/                  граф кода (GRAPH_REPORT.md, graph.html)
docs/ARCHITECTURE.md           устройство подробнее
CLAUDE.md                      контекст для работы с ИИ-ассистентом
```

## Сборка
На Windows запустите `powershell -NoProfile -ExecutionPolicy Bypass -File .\tools\build.ps1`. Нужны Visual Studio с поддержкой C++, CMake и Ninja. CMake ищет JUCE в `../AudioPlugins_Workspace/libs/JUCE`. Другой путь можно задать параметром `IRLOADER_JUCE_DIR`.

Из корня репозитория запустите `ctest --test-dir build/Debug --output-on-failure`, чтобы проверить состояние, пресеты, экспорт и DSP.
