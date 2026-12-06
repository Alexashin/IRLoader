# Архитектура IRLoader

Документ описывает код по состоянию на 2026-12-06 (получен чтением исходников, плагин не собирался и не запускался).

## Общая схема

```
DAW / Standalone
      │ processBlock / get/setStateInformation
      ▼
GuitarImpulseLoaderAudioProcessor  ──── slots[4] : SlotParams   (данные слотов)
      │  ├─ slotEngines[4] : SlotEngine (Convolution, HPF, LPF, DelayLine, scratch)
      │  ├─ state : ValueTree "PluginState"   (сохранение в проект DAW)
      │  └─ prefs : PropertiesFile            (папка IR, последняя папка, Recent)
      ▲  вызовы setSlot*/loadImpulse/...
      │
GuitarImpulseLoaderAudioProcessorEditor
      ├─ MainControlsComponent  (gain, auto phase, папка IR, export, пресеты)
      └─ SlotComponent ×4       (управление слотом; слушает смену папки IR)
```

UI не содержит логики: все изменения идут в процессор через сеттеры, каждый сеттер вызывает `updateState()`. Обратная связь UI ← процессор: `refreshAllComponents()` (после загрузки пресета) и `ChangeListener` на смену глобальной папки.

## Процессор (`PluginProcessor.cpp`)

### Жизненный цикл
- `prepareToPlay`: готовит `SlotEngine` (2 канала, `maximumBlockSize`), буфер задержки на 1 с, затем `loadAvailableImpulses()` (читает файлы с диска по путям из слотов) и `updateConvolution()`.
- `processBlock`: см. сигнальный путь ниже. Если ни один слот не активен (`hasImpulse && !bypassed`), буфер не трогается.
- `getTailLengthSeconds` = 0.1 (макс. IR) + 1.0 (макс. задержка).

### Сигнальный путь слота
`вход → Convolution (stereo, без нормализации и триммирования) → HPF (если lowCut>20) → LPF (если highCut<20000) → DelayLine → знак → ×(globalGain·volume) → в mixBuffer`.
Знак: ручная инверсия слота, либо при `autoPhaseEnabled`: инверсия, если полярность IR (`detectedPositivePolarity`) не совпадает с выбранным `autoPhasePositive`.

### Загрузка IR
`loadImpulse` читает файл `AudioFormatManager` (базовые форматы), берёт не более `min(0.1 с · sr_файла, 262144)` сэмплов, пишет в `slot.impulse` (стерео; моно дублируется), вызывает `loadSlotConvolution` (копия IR в `juce::dsp::Convolution`, определение полярности по пику в первых 512 сэмплах канала 0) и `refreshSlotEngineParams`.

### Solo
`soloSlot(i)` запоминает `bypassed` каждого слота в `bypassedBeforeSolo`, выставляет `bypassed = (s != i)`; повторный вызов восстанавливает. Solo реализован через bypass, отдельного состояния в `ValueTree` нет.

### Состояние и пресеты
- Сессия DAW: `updateState()` целиком пересобирает `ValueTree` (`Slot0..3`: filePath, bypassed, volume, phaseInverted, lowCutFreq, highCutFreq, delayTime; корень: gain, autoPhaseEnabled, autoPhasePositive, globalIRFolder). `setStateInformation` → `loadFromState` → `updateConvolution` → `checkAndReloadMissingFiles`.
- Пресет: XML `<Preset version="1">` с теми же полями (без globalIRFolder). Дефолты при чтении: gain -13 дБ, volume 1, фильтры 20/20000, delay 0.
- Сами аудиоданные IR в состояние не сохраняются, только пути. Поэтому нужен механизм пропавших файлов.

### Пропавшие файлы
`checkAndReloadMissingFiles` собирает слоты с несуществующим файлом и показывает `MissingFilesWindow` (DialogWindow). `onLocateNext` → `loadImpulse`, `onSkipAll` → очистка слотов и вызов callback.

### Экспорт
`exportSummedImpulse` строит суммарный IR (`buildProcessedSummedImpulse`: копия IR → задержка и фильтры в `applySlotProcessing` → фаза → gain → сумма), затем `FileChooser` и запись 32-бит WAV на частоте хоста (или 44100, если `prepareToPlay` не вызывался).

## UI
- `LayoutConstants.h`: размеры окна, цвета (тёмный фон `rgb(40,42,50)`, акцент `rgb(100,150,220)`), шрифты, диапазоны слайдеров.
- `SlotComponent`: кнопки Load/Clear/Bypass/Solo/Phase, `<`/`>` по списку файлов глобальной папки, `Recent` (PopupMenu), ComboBox папки, слайдеры Volume/LowCut/HighCut/Delay. При смене глобальной папки обновляет ComboBox.
- `MainControlsComponent`: слайдер gain (дБ), Auto Phase + NORMAL/INVERTED, поле папки IR и `...`, Export IR, Save/Load Preset. После Load Preset вызывает `editor->refreshAllComponents()`.
- Внизу справа: копирайт и контактный e-mail автора (`PluginEditor.cpp`).

## Зависимости
Только JUCE (модули из `.jucer`): `juce_dsp` (Convolution, IIR, DelayLine), `juce_audio_formats` (чтение IR, запись WAV), `juce_audio_processors`, `juce_gui_*`. Опция `JUCE_VST3_CAN_REPLACE_VST2=0`, форматы: VST3 и Standalone.

## Известные проблемы и вопросы
Найдены чтением кода, воспроизведение не проверялось.

| # | Что | Где | Эффект |
|---|-----|-----|--------|
| 1 | Частота IR не учитывается: в `Convolution` передаётся `getSampleRate()` хоста вместо `reader->sampleRate` | `loadSlotConvolution` | IR с частотой ≠ хостовой звучит с искажённой высотой и длиной |
| 2 | Нет синхронизации UI ↔ аудиопоток (`slots`, `globalGain`, `autoPhase*`, коэффициенты фильтров, `slot.impulse`) | сеттеры, `loadImpulse` | гонки данных, возможны щелчки/крэш при загрузке IR во время воспроизведения |
| 3 | Длина суммарного IR без учёта задержки | `buildProcessedSummedImpulse` | хвост слота с delay обрезается при экспорте |
| 4 | `isLoading` сбрасывается только в `onSkipAll` | `checkAndReloadMissingFiles` | после ручного Locate повторная проверка может не запускаться |
| 5 | Параметры не выведены в хост (нет APVTS) | весь процессор | нет автоматизации из DAW |
| 6 | Коэффициенты биквад-фильтров подменяются без сглаживания | `setSlotLowCut/HighCut` | возможные щелчки при движении слайдера |
| 7 | Дублирование кода чтения/записи слота в 4 местах | `updateState`, `loadFromState`, `savePreset`, `loadPreset` | риск расхождения при добавлении параметра |
| 8 | Мёртвый код | `SettingsComponent.h`, `getPreferencesFile()` | не используется, первый не соберётся |
| 9 | Пути модулей в `.jucer` принадлежат другим машинам | `.jucer` | проект не открывается «из коробки» |

## Возможные следующие шаги
1. Перевести сборку на CMake, получить первую успешную сборку VST3/Standalone на Windows.
2. Инициализировать git и зафиксировать исходное состояние.
3. Исправить п.1 (частота IR) и п.2 (потокобезопасность), затем п.3, п.4.
4. Решить вопрос с APVTS (автоматизация), добавить тесты на сериализацию состояния и `buildProcessedSummedImpulse`.
