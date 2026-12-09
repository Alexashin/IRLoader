cmake_minimum_required(VERSION 3.22)

project(IRLoader VERSION 2.2.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# JUCE лежит в соседнем проекте; путь можно переопределить: -DIRLOADER_JUCE_DIR=...
set(IRLOADER_JUCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../AudioPlugins_Workspace/libs/JUCE"
    CACHE PATH "Каталог с исходниками JUCE (с CMakeLists.txt)")
option(IRLOADER_BUILD_TESTS "Собирать тесты (ctest)" ON)
option(IRLOADER_ASAN "AddressSanitizer (только MSVC, Debug)" OFF)

if(IRLOADER_ASAN AND MSVC)
    # Проверки /RTC несовместимы с MSVC AddressSanitizer.
    foreach(language C CXX)
        string(REGEX REPLACE "[/-]RTC[1csu]+" "" CMAKE_${language}_FLAGS_DEBUG
            "${CMAKE_${language}_FLAGS_DEBUG}")
    endforeach()
endif()

# Runtime Visual C++ вшивается в бинарник: плагин не зависит от версии msvcp140.dll на компьютере пользователя.
# Сборка свежим MSVC со старой msvcp140.dll (до 14.40) роняет хост на первом std::mutex.
# Задаётся до add_subdirectory, чтобы действовать и на цели JUCE. ASan оставлен на динамическом runtime.
if(NOT IRLOADER_ASAN)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

if(NOT EXISTS "${IRLOADER_JUCE_DIR}/CMakeLists.txt")
    message(FATAL_ERROR "JUCE не найден: ${IRLOADER_JUCE_DIR}. Задайте -DIRLOADER_JUCE_DIR=<путь>")
endif()
add_subdirectory("${IRLOADER_JUCE_DIR}" juce EXCLUDE_FROM_ALL)

# Русские строки в исходниках лежат в UTF-8.
add_compile_options($<$<CXX_COMPILER_ID:MSVC>:/utf-8>)

# Шрифты (OFL) и знак Samplit для интерфейса.
juce_add_binary_data(IRLoaderAssets SOURCES
    assets/fonts/PlexSans-Regular.ttf
    assets/fonts/PlexSans-Medium.ttf
    assets/fonts/JetBrainsMono-Regular.ttf
    assets/fonts/JetBrainsMono-Medium.ttf
    assets/mark.svg)
set_target_properties(IRLoaderAssets PROPERTIES POSITION_INDEPENDENT_CODE ON)

# Версия 2 это отдельный плагин: другие имя, имя файла и код плагина (Mhn2), поэтому DAW показывает его
# рядом со старым (Manu/Mhnk, "IRLoader") и не подменяет его. Старые сессии остаются на старом плагине;
# состояние и пресеты старого формата новая версия читает (миграция), если загрузить их вручную.
juce_add_plugin(IRLoader
    ICON_BIG                "${CMAKE_CURRENT_SOURCE_DIR}/assets/icon-512.png"
    ICON_SMALL              "${CMAKE_CURRENT_SOURCE_DIR}/assets/icon-48.png"
    COMPANY_NAME            "studio600"
    PLUGIN_MANUFACTURER_CODE Manu
    PLUGIN_CODE             Mhn2
    PLUGIN_NAME             "IRLoader 2"
    PRODUCT_NAME            "GuitarImpulseLoader 2"
    FORMATS                 VST3 Standalone
    IS_SYNTH                FALSE
    NEEDS_MIDI_INPUT        FALSE
    NEEDS_MIDI_OUTPUT       FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE)

set(IRLOADER_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/Source/PluginProcessor.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Source/PluginEditor.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Source/components/MainControlsComponent.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Source/components/MissingFilesWindow.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Source/components/SlotComponent.cpp")
target_sources(IRLoader PRIVATE ${IRLOADER_SOURCES})
target_include_directories(IRLoader PRIVATE Source)

target_compile_definitions(IRLoader PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_STRICT_REFCOUNTEDPOINTER=1)

target_link_libraries(IRLoader
    PRIVATE
        IRLoaderAssets
        juce::juce_audio_basics
        juce::juce_audio_devices
        juce::juce_audio_formats
        juce::juce_audio_plugin_client
        juce::juce_audio_processors
        juce::juce_audio_utils
        juce::juce_core
        juce::juce_data_structures
        juce::juce_dsp
        juce::juce_events
        juce::juce_graphics
        juce::juce_gui_basics
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

if(IRLOADER_ASAN AND MSVC)
    target_compile_options(IRLoader PUBLIC /fsanitize=address)
    target_link_options(IRLoader INTERFACE /INCREMENTAL:NO)
endif()

# Окно установщика: нужен собранный движок (tools/make_setup.ps1)
if(IRLOADER_PAYLOAD)
    add_subdirectory(tools/installer)
endif()

if(IRLOADER_BUILD_TESTS AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tests/CMakeLists.txt")
    enable_testing()
    add_subdirectory(tests)
endif()
