# IRLoader: Guitar Impulse Loader

Плагин (VST3 и Standalone) для загрузки импульсных откликов гитарных кабинетов. Четыре независимых слота, свёртка в реальном времени, сумма на выходе. Сделан на JUCE (C++).

## Возможности
- 4 слота IR (WAV, AIFF, FLAC, MP3), загрузка кнопкой, из глобальной папки (выпадающий список, кнопки `<` / `>`) или из списка последних файлов (10 на слот).
- На слот: громкость (0..2), фильтры Low Cut (20 Гц..) и High Cut (..20 кГц), задержка до 1 с, инверсия фазы, Bypass, Solo, Clear.
- Общий gain (по умолчанию -13 дБ) и Auto Phase: выравнивание полярности IR по пику (режимы NORMAL / INVERTED).
- Export IR: рендер суммы всех активных слотов (с фильтрами, задержкой, фазой и gain) в 32-битный WAV.
- Пресеты (XML): Save / Load Preset, папка по умолчанию `Документы/studio600/IRLoader/Presets`.
- Состояние сессии хранится в проекте DAW; при пропаже файла IR показывается окно поиска (Locate / Skip All).

## Структура
```
GuitarImpulseLoader.jucer      проект Projucer (VS2022: VST3 + Standalone)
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
Готовой системы сборки нет. Сейчас доступен только проект Projucer; пути модулей в нём указывают на чужие каталоги (`/home/max/JUCE/modules`, `C:/JUCE/modules`), их нужно заменить на свой JUCE. Нужны модули: audio_basics, audio_devices, audio_formats, audio_plugin_client, audio_processors, audio_utils, core, data_structures, dsp, events, graphics, gui_basics, gui_extra. Целевая платформа в `.jucer`: Visual Studio 2022.

Планируется перевод на CMake (`juce_add_plugin`), чтобы собирать из командной строки.

## Статус
Рабочий прототип без автотестов. Список известных рисков смотрите в `CLAUDE.md` (раздел «Известные риски») и в `docs/ARCHITECTURE.md`.
