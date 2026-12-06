# Архитектура IRLoader

Актуально на 2026-12-06 (после ревью, см. `CODE_REVIEW.md`). Собрано и проверено тестами на Windows (Debug, Release, ASan).

## Общая схема
```
Host/DAW ──► GuitarImpulseLoaderAudioProcessor ──► PluginEditor
                │  APVTS (параметры)                  ├ MainControlsComponent
                │  4 × SlotEngine                     ├ 4 × SlotComponent
                │  paths (узел состояния, пути IR)    └ MissingFilesWindow (владелец: редактор)
```
Сборка: CMake (`juce_add_plugin`, VST3 + Standalone), версия 2.0.0, плагин «IRLoader 2», коды `Manu`/`Mhn2` (отдельный плагин рядом со старым `Manu`/`Mhnk`), компания studio600. Тесты: цель `IRLoaderTests`, компилирует исходники плагина напрямую.

## Процессор (`PluginProcessor.*`)
- **Параметры (APVTS, ParameterID версии 1):** на слот `slotN_bypass`, `slotN_volume` (дБ, −24..+12), `slotN_phase`, `slotN_lowcut` (20..1000 Гц), `slotN_highcut` (1..20 кГц), `slotN_delay` (0..5 мс); общие `gain` (дБ, по умолчанию −13), `autoPhase`, `autoPhasePositive`. Видны хосту, автоматизируются.
- **Не-параметры:** пути IR и папка IR хранятся дочерним узлом состояния и меняются только в control-потоке под `controlLock`. Solo в отдельном атомике, не сохраняется.
- **Загрузка IR:** файл читается в control-потоке с его частотой; обрезка до 0.1 с и 262144 сэмплов; `Convolution::loadImpulseResponse` (потокобезопасна, ресемплинг делает JUCE); флаг `hasIR` включает слот. Все четыре свёртки используют один `ConvolutionMessageQueue`. Полярность IR определяется по пику первых 512 сэмплов левого канала.
- **processBlock (аудиопоток):** без аллокаций и блокировок. Для активного слота: свёртка → HPF/LPF (коэффициенты пересчитываются на месте каждые 32 сэмпла при движении ручки, `SmoothedValue`) → `DelayLine` (линейная интерполяция, сглаженная) → gain со знаком фазы и рампой → сумма. При включении слота движок сбрасывается и gain нарастает 10 мс. Блоки больше подготовленного режутся на куски. Раскладки: моно и стерео.
- **Нет активных слотов:** вход проходит без изменений; при Solo на пустом слоте тишина.
- **Состояние и пресеты:** `getStateInformation` пишет состояние APVTS и узел путей. `setStateInformation` проверяет блоб (`validateTree`) до применения; битые данные игнорируются; старый `PluginState` мигрирует (линейные значения в дБ, задержка из секунд в мс с ограничением 5 мс). Пресеты XML: читаются v1 и v2, пишется v2; слот без `SlotN` очищается.
- **Пропавшие файлы:** процессор хранит список, диалог показывает редактор.
- **Настройки:** общий `ApplicationProperties` (SharedResourcePointer): папка IR, последняя папка, Recent по 10 на слот.
- **Экспорт суммарного IR:** тот же порядок обработки, что в реальном времени, с ресемплингом к частоте хоста, длиной с учётом задержки и хвоста фильтров, 32-битный WAV.

## UI
Окно 1000x650: `MainControlsComponent` (gain, Auto Phase, папка IR, Export IR, пресеты) и четыре `SlotComponent` (Load/Clear/Bypass/Solo/Phase, `<` `>` Recent, ComboBox папки, 4 ручки). Слайдеры и кнопки привязаны через attachments; таймер редактора сверяет пути, папку, Solo и пропавшие файлы. Есть `TooltipWindow`. Footer с копирайтом автора не менять.

## Зависимости
JUCE 9 (модули audio_basics/devices/formats/plugin_client/processors/utils, core, data_structures, dsp, events, graphics, gui_basics, gui_extra). Внешних библиотек нет.

## Что не сделано
См. «Не исправлено» в `CODE_REVIEW.md`: затухание при выключении слота, блокировка во время чтения файла, жёсткая проверка схемы состояния. Не проверены pluginval и работа в реальной DAW.
