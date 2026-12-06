# Проверка плагина в REAPER (рендер из командной строки)

Цель: убедиться, что собранный VST3 в настоящей DAW даёт тот же звук, что независимый эталон (свёртка на Python).
Проверено 2026-12-06 на REAPER 7.80 (Release VST3): ошибка −124 дБ, то есть уровень квантования 24 бит.

Порядок (всё на Windows-хосте, REAPER запускается в сессии пользователя через `wingui start`):
1. `python3 tools/daw/make_wavs.py build/daw` создаёт `ir.wav` (стерео 48 кГц, разные каналы, отрицательный пик справа) и `input.wav` (шум, 3 с).
2. Скопировать `build\Release\...\GuitarImpulseLoader 2.vst3` в `%LOCALAPPDATA%\Programs\Common\VST3` (REAPER сканирует эту папку).
3. `tools/daw/setup.lua` запускается как `reaper.exe -nosplash -new setup.lua`: создаёт проект с треком, входом и плагином, по файлу `save.flag` сохраняет `session.rpp`.
4. Блок состояния с загруженным IR выдаёт `IRLoaderStateDump` (цель в `tests/CMakeLists.txt`): `IRLoaderStateDump <папка IR> <ir.wav> state.bin`. Его подставляют в base64-блок `<VST ...>` файла `.rpp`: заменяется ValueTree-блоб после `IRLoaderState`, длины в заголовке (смещения 48 и 60) увеличиваются на разницу размеров.
5. В `.rpp` обязательно `SAMPLERATE 48000 1 0` (второе поле: использовать частоту проекта). Иначе REAPER работает на частоте устройства (44,1 кГц) и ресемплирует сигнал.
6. Рендер: `reaper.exe -nosplash -renderproject session_ir.rpp`, результат в `build/daw/out`.
7. `python3 tools/daw/compare.py build/daw out/render_session_ir.wav` сравнивает с эталоном (gain −13 дБ, фаза без инверсии).

Известные ограничения: нативный диалог выбора файла плагина нельзя заполнить через UI Automation, поэтому IR попадает в проект через блок состояния. Первые 10 мс рендера отличаются от эталона из-за сознательного нарастания gain при включении слота.
