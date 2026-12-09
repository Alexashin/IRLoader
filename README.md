# IRLoader 2

Бесплатный загрузчик импульсов гитарных кабинетов: плагин VST3 и отдельная программа для Windows. Четыре слота, у каждого своя обработка, на выходе их сумма. Сделан на JUCE (C++17).

![Окно IRLoader 2 с тремя загруженными импульсами](docs/images/interface.png)

## Скачать

Установщик `IRLoader-2-Setup-<версия>.exe` лежит на странице [Releases](https://github.com/Alexashin/IRLoader/releases/latest). Там же zip-архивы для установки вручную и инструкция.

Нужна Windows 10 или 11 (64 бита). Права администратора не требуются. Установщик не подписан, поэтому SmartScreen может предупредить о неизвестном издателе.

Как установить и пользоваться: [инструкция](docs/INSTRUCTION.md).

## Возможности

- 4 слота IR (WAV, AIFF, FLAC, MP3): выбор файла, перебор файлов из папки, 10 последних на слот.
- Длина импульса 100, 200 или 400 мс на выбор.
- В каждом слоте громкость (от −24 до +12 дБ), срезы низких и высоких частот, задержка до 5 мс, инверсия фазы, Bypass и Solo.
- Автофаза выравнивает полярность импульсов.
- Экспорт суммы слотов в один WAV, 32 бита.
- Пресеты в XML, сохранение настроек в проекте DAW, автоматизация всех регуляторов.
- Если файл импульса переместили, плагин предложит указать новое место.

IRLoader 2 ставится рядом со старым «IRLoader» и не заменяет его.

## Сборка из исходников

Нужны Windows, Visual Studio с нагрузкой «C++ desktop», CMake, Ninja и JUCE 9. JUCE в репозиторий не входит: по умолчанию CMake ищет его в `../AudioPlugins_Workspace/libs/JUCE`, другой путь задаётся параметром `-DIRLOADER_JUCE_DIR=<путь>`.

```powershell
.\tools\build.ps1                    # Debug
.\tools\build.ps1 -Config Release
ctest --test-dir build\Debug --output-on-failure
.\tools\make_setup.ps1               # установщик и архивы в build\dist
```

Для установщика нужен ещё Python 3, Edge (из `docs/INSTRUCTION.md` он печатает инструкцию в PDF) и [Inno Setup](https://jrsoftware.org/isinfo.php) 6.6 или новее (`-Iscc <путь к ISCC.exe>`, если он стоит не в `%USERPROFILE%\InnoSetup`).

## Структура

```
Source/            плагин: обработка звука, состояние, интерфейс
tests/             автотесты и снимки окна без экрана
tools/installer/   окно установщика (JUCE)
tools/setup/       движок установки (Inno Setup)
tools/daw, ref/    проверка в REAPER и эталоны звука
assets/            шрифты и значки
docs/              документация
```

## Документация

- [Инструкция пользователя](docs/INSTRUCTION.md)
- [Что изменилось по версиям](docs/CHANGELOG.md)
- [Архитектура](docs/ARCHITECTURE.md)
- [Ревью кода версии 2.0.0](docs/CODE_REVIEW.md)

Шрифты IBM Plex Sans и JetBrains Mono распространяются по [SIL Open Font License](assets/fonts/README.md).

© 2026 Studio600ru, 600rub@mail.ru
