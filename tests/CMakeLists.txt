juce_add_console_app(IRLoaderTests PRODUCT_NAME "IRLoaderTests")

# Тесты компилируют исходники плагина напрямую (общая библиотека плагина не отдаёт пути модулей JUCE).
target_sources(IRLoaderTests PRIVATE Main.cpp ProcessorTests.cpp ParityTests.cpp ${IRLOADER_SOURCES})
target_include_directories(IRLoaderTests PRIVATE ${CMAKE_SOURCE_DIR}/Source)
target_compile_definitions(IRLoaderTests PRIVATE
    IRLOADER_REF_DATA="${CMAKE_CURRENT_SOURCE_DIR}/data/ref"
    JUCE_UNIT_TESTS=1
    JUCE_USE_CURL=0
    JUCE_WEB_BROWSER=0
    JUCE_STRICT_REFCOUNTEDPOINTER=1
    JucePlugin_Name="GuitarImpulseLoaderTests"
    JucePlugin_Manufacturer="studio600")
target_link_libraries(IRLoaderTests PRIVATE
    IRLoaderAssets
    juce::juce_audio_basics juce::juce_audio_devices juce::juce_audio_formats
    juce::juce_audio_processors juce::juce_audio_utils juce::juce_core
    juce::juce_data_structures juce::juce_dsp juce::juce_events
    juce::juce_graphics juce::juce_gui_basics juce::juce_gui_extra
    juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

if(IRLOADER_ASAN AND MSVC)
    target_compile_options(IRLoaderTests PRIVATE /fsanitize=address)
    target_link_options(IRLoaderTests PRIVATE /INCREMENTAL:NO)
endif()

add_test(NAME IRLoaderTests COMMAND IRLoaderTests)

# Утилита для проверки в DAW (tools/daw): выдаёт блок состояния с загруженным IR.
juce_add_console_app(IRLoaderStateDump PRODUCT_NAME "IRLoaderStateDump")
target_sources(IRLoaderStateDump PRIVATE StateDump.cpp ${IRLOADER_SOURCES})
target_include_directories(IRLoaderStateDump PRIVATE ${CMAKE_SOURCE_DIR}/Source)
target_compile_definitions(IRLoaderStateDump PRIVATE
    JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0 JUCE_STRICT_REFCOUNTEDPOINTER=1
    JucePlugin_Name="IRLoader" JucePlugin_Manufacturer="studio600")
target_link_libraries(IRLoaderStateDump PRIVATE
    IRLoaderAssets
    juce::juce_audio_basics juce::juce_audio_devices juce::juce_audio_formats
    juce::juce_audio_processors juce::juce_audio_utils juce::juce_core
    juce::juce_data_structures juce::juce_dsp juce::juce_events
    juce::juce_graphics juce::juce_gui_basics juce::juce_gui_extra
    juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

# Снимки окна плагина в PNG без показа на экране: IRLoaderSnapshot <папка>.
juce_add_console_app(IRLoaderSnapshot PRODUCT_NAME "IRLoaderSnapshot")
target_sources(IRLoaderSnapshot PRIVATE Snapshot.cpp ${IRLOADER_SOURCES})
target_include_directories(IRLoaderSnapshot PRIVATE ${CMAKE_SOURCE_DIR}/Source)
target_compile_definitions(IRLoaderSnapshot PRIVATE
    JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0 JUCE_STRICT_REFCOUNTEDPOINTER=1
    JucePlugin_Name="IRLoaderSnapshot" JucePlugin_Manufacturer="studio600")
target_link_libraries(IRLoaderSnapshot PRIVATE
    IRLoaderAssets
    juce::juce_audio_basics juce::juce_audio_devices juce::juce_audio_formats
    juce::juce_audio_processors juce::juce_audio_utils juce::juce_core
    juce::juce_data_structures juce::juce_dsp juce::juce_events
    juce::juce_graphics juce::juce_gui_basics juce::juce_gui_extra
    juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
